#!/usr/bin/env python3
"""Batch fetch real campus photos and university logos/crests for all partner universities.

Uses Python 3 standard library only, shelling out to:
- /usr/bin/curl
- /usr/bin/sips
- /opt/homebrew/bin/cwebp

Resolution order (preserving aarhus-university verbatim):
1. Wikipedia / Wikidata / Wikimedia Commons (with polite shared throttling & 429/503 backoff)
2. Official university website (official_website_url) fallback for any still-missing asset

Supports:
  --verify-only   Verify university-media.json and all referenced files on disk (exit 0/1)
  --limit N       Process at most N non-aarhus universities
  --slug SLUG     Process only a specific university slug
  --force         Re-fetch even if valid assets already exist on disk (still preserves aarhus-university)
  --delay SEC     Minimum delay in seconds between Wikimedia/Wikipedia requests (default: 0.3)
"""

from __future__ import annotations

import argparse
import html
from html.parser import HTMLParser
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unicodedata
import urllib.parse
import xml.etree.ElementTree as ET


REPO_ROOT = Path(__file__).resolve().parent.parent
UNIVERSITIES_JSON = REPO_ROOT / "frontend/static/data/universities.json"
MEDIA_JSON = REPO_ROOT / "frontend/static/data/university-media.json"
STATIC_DIR = REPO_ROOT / "frontend/static"
CAMPUSES_DIR = STATIC_DIR / "media/universities/campuses"
LOGOS_DIR = STATIC_DIR / "media/universities/logos"

CURL_BIN = "/usr/bin/curl"
SIPS_BIN = "/usr/bin/sips"
CWEBP_BIN = "/opt/homebrew/bin/cwebp"

USER_AGENT = "AUCExchangeMatcher-MediaFetcher/1.0 (https://aucegypt.edu; study-abroad-catalog)"
MAX_SVG_BYTES = 2 * 1024 * 1024
ALLOWED_LOGO_EXTS = {"svg", "png", "webp", "jpg", "jpeg"}

AARHUS_SLUG = "aarhus-university"
AARHUS_ENTRY = {
    "campusImage": "/media/universities/campuses/aarhus-university.webp",
    "campusAlt": "Aarhus University main building seen from University Park",
    "logo": "/media/universities/logos/aarhus-university.svg",
    "credit": "Wikimedia Commons",
}

WIKIMEDIA_DOMAINS = (
    "wikipedia.org",
    "wikimedia.org",
    "wikidata.org",
)

BAD_WIKI_IMAGE_TOKENS = (
    "commons-logo",
    "wiki_letter",
    "wiktionary",
    "wikisource",
    "wikiquote",
    "wikinews",
    "wikibooks",
    "wikiversity",
    "wikivoyage",
    "wikidata-logo",
    "ambox",
    "edit-clear",
    "question_book",
    "crystal_clear",
    "nuvola_",
    "oojs_ui",
    "portal-puzzle",
    "folder_hexagonal",
    "text_document",
    "padlock",
    "lock-green",
    "disambig",
    "red_pog",
    "blue_pog",
    "green_pog",
    "location_map",
    "locator_map",
    "blank_map",
    "relief_map",
    "flag_of_",
    "symbol_",
    "gnome-",
    "gtk-",
    "increase2.svg",
    "decrease2.svg",
    "steady2.svg",
    "speakerlink",
    "loudspeaker",
    "star_full",
    "star_half",
    "star_empty",
    "cscr-featured",
    "semi-protection",
    "merge-arrow",
    "split-arrows",
)

BAD_CAMPUS_TOKENS = (
    "logo",
    "seal",
    "crest",
    "coat_of_arms",
    "coat-of-arms",
    "wappen",
    "escudo",
    "blason",
    "emblem",
    "wordmark",
    "insignia",
    "shield",
    "flag",
    "map",
    "locator",
    "diagram",
    "chart",
    "graph",
    "signature",
    "autograph",
    "icon",
    "favicon",
    "avatar",
    "portrait",
    "headshot",
    "placeholder",
    "blank",
    "1x1",
    "pixel",
    "spinner",
    "social",
    "facebook",
    "twitter",
    "instagram",
    "youtube",
    "linkedin",
)

CAMPUS_POSITIVE_TOKENS = (
    "campus",
    "university",
    "college",
    "building",
    "hall",
    "library",
    "facade",
    "aerial",
    "quad",
    "main",
    "gate",
    "tower",
    "park",
    "courtyard",
    "view",
    "panorama",
    "hero",
    "banner",
    "fachbereich",
    "gebaeude",
    "gebäude",
    "universit",
    "facultad",
    "rectorado",
    "palazzo",
    "chateau",
    "pavilion",
    "center",
    "centre",
    "school",
    "institute",
)

LOGO_POSITIVE_TOKENS = (
    "seal",
    "crest",
    "coat_of_arms",
    "coat-of-arms",
    "coat of arms",
    "wappen",
    "escudo",
    "blason",
    "emblem",
    "shield",
    "insignia",
    "logo",
    "wordmark",
    "sigil",
    "arms",
    "brand",
)

STOPWORDS = {
    "the",
    "of",
    "and",
    "in",
    "at",
    "for",
    "de",
    "du",
    "des",
    "degli",
    "delle",
    "dell",
    "studi",
    "la",
    "le",
    "las",
    "los",
    "del",
    "di",
    "da",
    "und",
    "der",
    "die",
    "das",
    "fur",
    "für",
    "university",
    "universitat",
    "universität",
    "universite",
    "université",
    "universidade",
    "universidad",
    "universita",
    "università",
    "college",
    "school",
    "institute",
    "polytechnic",
    "politecnico",
    "ecole",
    "école",
    "hochschule",
    "fachhochschule",
    "sciences",
    "applied",
    "international",
    "business",
}


class RateLimiter:
    """Shared polite throttle for all Wikimedia/Wikipedia/Wikidata HTTP calls."""

    def __init__(self, delay: float) -> None:
        self.delay = max(0.0, delay)
        self.last_wikimedia_ts = 0.0

    @staticmethod
    def is_wikimedia_url(url: str) -> bool:
        host = urllib.parse.urlparse(url).netloc.lower()
        return any(host == d or host.endswith("." + d) for d in WIKIMEDIA_DOMAINS)

    def wait_if_needed(self, url: str) -> None:
        if not self.is_wikimedia_url(url) or self.delay <= 0:
            return
        now = time.monotonic()
        elapsed = now - self.last_wikimedia_ts
        if elapsed < self.delay:
            time.sleep(self.delay - elapsed)
        self.last_wikimedia_ts = time.monotonic()


def parse_retry_after(headers_text: str) -> float | None:
    for line in headers_text.splitlines():
        if line.lower().startswith("retry-after:"):
            val = line.split(":", 1)[1].strip()
            if val.isdigit():
                return float(max(1, min(30, int(val))))
    return None


def curl_fetch(
    url: str,
    dest_path: Path,
    limiter: RateLimiter,
    timeout: int = 15,
    max_retries: int = 3,
    accept_header: str | None = None,
) -> tuple[int, str, str, bytes]:
    """Fetch URL to dest_path using /usr/bin/curl.

    Returns (http_code, effective_url, content_type, body_bytes_if_ok_else_empty).
    """
    is_wiki = limiter.is_wikimedia_url(url)
    attempts = max_retries if is_wiki else 1

    with tempfile.NamedTemporaryFile(delete=False) as hdr_tmp:
        hdr_path = Path(hdr_tmp.name)

    try:
        for attempt in range(attempts):
            limiter.wait_if_needed(url)
            cmd = [
                CURL_BIN,
                "-sS",
                "-L",
                "--connect-timeout",
                "6",
                "--max-time",
                str(timeout),
                "-A",
                USER_AGENT,
                "-D",
                str(hdr_path),
                "-o",
                str(dest_path),
                "-w",
                "%{http_code}\t%{url_effective}\t%{content_type}",
            ]
            if accept_header:
                cmd.extend(["-H", f"Accept: {accept_header}"])
            cmd.append(url)

            proc = subprocess.run(cmd, capture_output=True, text=True)
            if proc.returncode != 0:
                if is_wiki and attempt + 1 < attempts:
                    time.sleep(min(10.0, (2 ** attempt) * max(0.5, limiter.delay * 2)))
                    continue
                return 0, url, "", b""

            parts = proc.stdout.strip().split("\t")
            http_code = int(parts[0]) if parts and parts[0].isdigit() else 0
            effective_url = parts[1] if len(parts) > 1 else url
            content_type = parts[2] if len(parts) > 2 else ""

            if http_code in (429, 503) and is_wiki and attempt + 1 < attempts:
                hdr_text = hdr_path.read_text(encoding="utf-8", errors="ignore")
                ra = parse_retry_after(hdr_text)
                backoff = ra if ra is not None else min(25.0, (2 ** attempt) * max(1.0, limiter.delay * 3))
                time.sleep(backoff)
                continue

            if 200 <= http_code < 300 and dest_path.exists():
                data = dest_path.read_bytes()
                return http_code, effective_url, content_type, data
            return http_code, effective_url, content_type, b""

        return 0, url, "", b""
    finally:
        hdr_path.unlink(missing_ok=True)


def fetch_json(url: str, limiter: RateLimiter, tmp_dir: Path, timeout: int = 15) -> dict | None:
    tmp_file = tmp_dir / f"api_{time.monotonic_ns()}.json"
    code, _, _, data = curl_fetch(
        url,
        tmp_file,
        limiter,
        timeout=timeout,
        accept_header="application/json",
    )
    if not (200 <= code < 300) or not data:
        return None
    try:
        return json.loads(data.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError):
        return None


def sips_info(path: Path) -> tuple[str, int, int] | None:
    """Return (format, width, height) using /usr/bin/sips, or None if invalid."""
    if not path.exists() or path.stat().st_size == 0:
        return None
    proc = subprocess.run(
        [SIPS_BIN, "-g", "format", "-g", "pixelWidth", "-g", "pixelHeight", str(path)],
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0:
        return None
    fmt = None
    width = None
    height = None
    for line in proc.stdout.splitlines():
        line = line.strip()
        if line.startswith("format:"):
            fmt = line.split(":", 1)[1].strip().lower()
        elif line.startswith("pixelWidth:"):
            val = line.split(":", 1)[1].strip()
            if val.isdigit():
                width = int(val)
        elif line.startswith("pixelHeight:"):
            val = line.split(":", 1)[1].strip()
            if val.isdigit():
                height = int(val)
    if not fmt or not width or not height or width <= 0 or height <= 0:
        return None
    return fmt, width, height


def is_html_bytes(data: bytes) -> bool:
    head = data[:2048].lstrip().lower()
    return head.startswith(b"<!doctype html") or head.startswith(b"<html") or b"<html" in head[:512]


def validate_svg_file(path: Path) -> bool:
    if not path.exists():
        return False
    size = path.stat().st_size
    if size <= 0 or size > MAX_SVG_BYTES:
        return False
    raw = path.read_bytes()
    low = raw.lower()
    if b"<html" in low or b"<!doctype html" in low:
        return False
    try:
        root = ET.fromstring(raw)
    except ET.ParseError:
        return False
    local_tag = root.tag.rsplit("}", 1)[-1].lower()
    return local_tag == "svg"


def validate_webp_magic(path: Path) -> bool:
    if not path.exists() or path.stat().st_size < 16:
        return False
    with path.open("rb") as f:
        hdr = f.read(12)
    return hdr[:4] == b"RIFF" and hdr[8:12] == b"WEBP"


def validate_campus_file(path: Path) -> tuple[bool, str]:
    if not path.exists():
        return False, "missing file"
    if path.stat().st_size == 0:
        return False, "empty file"
    if not validate_webp_magic(path):
        return False, "invalid WebP header"
    info = sips_info(path)
    if info is None:
        return False, "sips failed"
    fmt, w, h = info
    if fmt != "webp":
        return False, f"unexpected sips format {fmt}"
    if w < 400 or w > 900 or h < 220:
        return False, f"dimensions out of bounds: {w}x{h}"
    if (w / h) > 4.0:
        return False, f"aspect ratio too wide: {w}x{h}"
    return True, f"{w}x{h}"


def validate_logo_file(path: Path) -> tuple[bool, str]:
    if not path.exists():
        return False, "missing file"
    if path.stat().st_size == 0:
        return False, "empty file"
    ext = path.suffix.lstrip(".").lower()
    if ext not in ALLOWED_LOGO_EXTS:
        return False, f"unsupported extension .{ext}"
    if ext == "svg":
        if not validate_svg_file(path):
            return False, "invalid SVG"
        return True, "svg"
    raw = path.read_bytes()
    if is_html_bytes(raw):
        return False, "HTML payload instead of image"
    info = sips_info(path)
    if info is None:
        return False, "sips failed"
    _, w, h = info
    if w < 32 or h < 32:
        return False, f"logo too small: {w}x{h}"
    return True, f"{w}x{h}"


def find_existing_logo(slug: str) -> Path | None:
    for ext in ("svg", "png", "webp", "jpg", "jpeg"):
        p = LOGOS_DIR / f"{slug}.{ext}"
        if p.exists():
            return p
    return None


def remove_other_logos(slug: str, keep_path: Path | None = None) -> None:
    for ext in ALLOWED_LOGO_EXTS:
        p = LOGOS_DIR / f"{slug}.{ext}"
        if p.exists() and (keep_path is None or p != keep_path):
            p.unlink(missing_ok=True)


def convert_to_campus_webp(src_path: Path, dest_webp: Path, tmp_dir: Path) -> bool:
    """Convert downloaded image into compressed landscape WebP (width <= 900, >= 400, h >= 220)."""
    if not src_path.exists() or src_path.stat().st_size == 0:
        return False
    raw = src_path.read_bytes()
    if is_html_bytes(raw):
        return False
    head = raw[:512].lstrip().lower()
    if head.startswith(b"<svg") or (head.startswith(b"<?xml") and b"<svg" in raw[:1024].lower()):
        return False

    info = sips_info(src_path)
    if info is None:
        return False
    fmt, w, h = info
    if fmt == "svg":
        return False
    if w < 400 or h < 220:
        return False
    if (w / h) > 4.0:
        return False
    # Reject strongly vertical portraits for landscape campus cards
    if w < h:
        return False

    work_path = tmp_dir / f"campus_work_{time.monotonic_ns()}.png"
    need_sips_png = fmt in ("webp", "gif", "avif", "bmp", "tiff", "ico", "heic") or w > 900
    if need_sips_png:
        cmd = [SIPS_BIN]
        if fmt != "png":
            cmd.extend(["-s", "format", "png"])
        if w > 900:
            cmd.extend(["--resampleWidth", "900"])
        cmd.extend([str(src_path), "--out", str(work_path)])
        proc = subprocess.run(cmd, capture_output=True, text=True)
        if proc.returncode != 0 or not work_path.exists():
            return False
        cwebp_input = work_path
    else:
        # sips already validated jpeg/png <= 900px
        cwebp_input = src_path

    tmp_webp = tmp_dir / f"campus_out_{time.monotonic_ns()}.webp"
    proc = subprocess.run(
        [CWEBP_BIN, "-quiet", "-q", "82", str(cwebp_input), "-o", str(tmp_webp)],
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0 or not tmp_webp.exists():
        return False

    ok, _ = validate_campus_file(tmp_webp)
    if not ok:
        return False

    dest_webp.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(tmp_webp, dest_webp)
    ok_final, _ = validate_campus_file(dest_webp)
    if not ok_final:
        dest_webp.unlink(missing_ok=True)
        return False
    return True


def convert_and_save_logo(
    src_path: Path,
    slug: str,
    url_hint: str,
    content_type: str,
    tmp_dir: Path,
) -> Path | None:
    """Validate and save logo as logos/<slug>.<ext>. Returns saved Path or None."""
    if not src_path.exists() or src_path.stat().st_size == 0:
        return None
    raw = src_path.read_bytes()
    if is_html_bytes(raw):
        return None

    parsed_ext = Path(urllib.parse.urlparse(url_hint).path).suffix.lstrip(".").lower()
    ct = content_type.split(";")[0].strip().lower()
    head = raw[:512].lstrip().lower()
    looks_svg = (
        parsed_ext == "svg"
        or ct == "image/svg+xml"
        or head.startswith(b"<svg")
        or (head.startswith(b"<?xml") and b"<svg" in raw[:1024].lower())
    )

    if looks_svg:
        tmp_svg = tmp_dir / f"logo_{time.monotonic_ns()}.svg"
        tmp_svg.write_bytes(raw)
        if not validate_svg_file(tmp_svg):
            return None
        dest = LOGOS_DIR / f"{slug}.svg"
        dest.parent.mkdir(parents=True, exist_ok=True)
        remove_other_logos(slug, keep_path=dest)
        shutil.copyfile(tmp_svg, dest)
        return dest

    info = sips_info(src_path)
    if info is None:
        return None
    fmt, w, h = info
    if w < 32 or h < 32:
        return None
    # Reject extreme 1px dividers / giant banners if absurdly stretched
    ratio = max(w / h, h / w)
    if ratio > 8.0:
        return None

    if fmt in ("png", "webp", "jpeg"):
        ext = "jpg" if fmt == "jpeg" else fmt
        dest = LOGOS_DIR / f"{slug}.{ext}"
        dest.parent.mkdir(parents=True, exist_ok=True)
        remove_other_logos(slug, keep_path=dest)
        shutil.copyfile(src_path, dest)
        ok, _ = validate_logo_file(dest)
        if not ok:
            dest.unlink(missing_ok=True)
            return None
        return dest

    # Convert ico, gif, bmp, tiff, avif, heic -> png via sips
    tmp_png = tmp_dir / f"logo_{time.monotonic_ns()}.png"
    proc = subprocess.run(
        [SIPS_BIN, "-s", "format", "png", str(src_path), "--out", str(tmp_png)],
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0 or not tmp_png.exists():
        return None
    ok_tmp, _ = validate_logo_file(tmp_png)
    if not ok_tmp:
        return None
    dest = LOGOS_DIR / f"{slug}.png"
    dest.parent.mkdir(parents=True, exist_ok=True)
    remove_other_logos(slug, keep_path=dest)
    shutil.copyfile(tmp_png, dest)
    return dest


def fold_accents(text: str) -> str:
    nfkd = unicodedata.normalize("NFKD", text)
    return "".join(ch for ch in nfkd if not unicodedata.combining(ch))


def normalize_tokens(text: str) -> list[str]:
    cleaned = re.sub(r"[^\w\s]", " ", fold_accents(text).lower(), flags=re.UNICODE)
    return [t for t in cleaned.split() if len(t) >= 2 and t not in STOPWORDS]


def strip_parentheticals(name: str) -> str:
    return re.sub(r"\s*\([^)]*\)", "", name).strip()


def extract_parentheticals(name: str) -> list[str]:
    return [m.strip() for m in re.findall(r"\(([^)]+)\)", name) if len(m.strip()) >= 5]


def build_wiki_queries(uni: dict) -> list[str]:
    official = (uni.get("official_name") or {}).get("value") or ""
    short = (uni.get("short_name") or {}).get("value") or ""
    city = (uni.get("city") or {}).get("value") or ""
    country = (uni.get("country") or {}).get("value") or ""

    queries: list[str] = []
    base = strip_parentheticals(official)
    for q in (official, base):
        if q and q not in queries:
            queries.append(q)
    for p in extract_parentheticals(official):
        if p not in queries:
            queries.append(p)
    if "," in base:
        head = base.split(",", 1)[0].strip()
        if head and head not in queries:
            queries.append(head)
    content_tokens = normalize_tokens(base)
    if content_tokens:
        q_content = " ".join(content_tokens) + (f" {city}" if city and city.lower() != "multiple" else "")
        if q_content not in queries:
            queries.append(q_content)
    if city and base:
        q_city = f"{base} {city}"
        if q_city not in queries:
            queries.append(q_city)
    if short and city and len(short) >= 2:
        q_short = f"{short} {city} university"
        if q_short not in queries:
            queries.append(q_short)
    elif short and country and len(short) >= 3:
        q_short = f"{short} {country}"
        if q_short not in queries:
            queries.append(q_short)
    return queries[:6]


def score_wiki_hit(title: str, snippet_html: str, uni: dict) -> float:
    official = (uni.get("official_name") or {}).get("value") or ""
    short = (uni.get("short_name") or {}).get("value") or ""
    city = (uni.get("city") or {}).get("value") or ""
    country = (uni.get("country") or {}).get("value") or ""

    t_low = fold_accents(title.lower())
    s_low = fold_accents(re.sub(r"<[^>]+>", " ", html.unescape(snippet_html)).lower())
    combined = f"{t_low} {s_low}"

    if t_low.startswith("list of ") or "(disambiguation)" in t_low or "may refer to" in s_low:
        return -100.0

    score = 0.0
    base_tokens = set(normalize_tokens(strip_parentheticals(official)))
    token_groups = [base_tokens] if base_tokens else []
    for p in extract_parentheticals(official):
        pt = set(normalize_tokens(p))
        if pt:
            token_groups.append(pt)
    if "," in strip_parentheticals(official):
        head_tokens = set(normalize_tokens(strip_parentheticals(official).split(",", 1)[0]))
        if head_tokens:
            token_groups.append(head_tokens)

    title_tokens = set(normalize_tokens(title))
    best_overlap = max(
        (len(g & title_tokens) / len(g) for g in token_groups if g),
        default=0.0,
    )
    short_folded = fold_accents(short.lower()) if short else ""
    short_match = bool(short_folded and len(short_folded) >= 2 and short_folded in re.findall(r"\b\w+\b", t_low))

    if best_overlap < 0.34 and not short_match:
        return -100.0

    score += best_overlap * 55.0
    if fold_accents(strip_parentheticals(official).lower()) == t_low:
        score += 40.0
    if short_match:
        score += 18.0
    elif short_folded and short_folded in re.findall(r"\b\w+\b", combined):
        score += 8.0

    for loc in (city, country):
        if loc and loc.lower() != "multiple":
            for tok in normalize_tokens(loc):
                if tok in combined:
                    score += 8.0

    edu_words = ("university", "college", "school", "institute", "polytechnic", "academy", "business", "campus", "founded")
    for w in edu_words:
        if w in combined:
            score += 4.0

    # Penalize sports seasons / alumni lists / unrelated people
    bad_title_words = ("season", "men's", "women's", "basketball", "football", "athletics", "alumni", "president of", "chancellor")
    for w in bad_title_words:
        if w in t_low:
            score -= 35.0

    return score


def is_valid_wiki_file_title(title: str) -> bool:
    low = title.lower()
    if any(tok in low for tok in BAD_WIKI_IMAGE_TOKENS):
        return False
    ext = Path(low).suffix.lstrip(".")
    return ext in ("jpg", "jpeg", "png", "svg", "webp", "tif", "tiff", "gif")


def score_wiki_filename_campus(title: str) -> float:
    low = title.lower()
    if not is_valid_wiki_file_title(title):
        return -100.0
    ext = Path(low).suffix.lstrip(".")
    if ext == "svg":
        return -100.0
    if any(tok in low for tok in BAD_CAMPUS_TOKENS):
        return -50.0
    score = 10.0
    for tok in CAMPUS_POSITIVE_TOKENS:
        if tok in low:
            score += 12.0
    if ext in ("jpg", "jpeg"):
        score += 5.0
    return score


def score_wiki_filename_logo(title: str, short_name: str = "") -> float:
    low = title.lower()
    if not is_valid_wiki_file_title(title):
        return -100.0
    ext = Path(low).suffix.lstrip(".")
    score = 0.0
    matched_pos = False
    for tok in LOGO_POSITIVE_TOKENS:
        if tok in low:
            matched_pos = True
            if tok in ("seal", "crest", "coat_of_arms", "coat-of-arms", "coat of arms", "wappen", "escudo", "blason", "emblem", "shield", "sigil"):
                score += 25.0
            elif tok == "wordmark":
                score += 6.0
            else:
                score += 15.0
    if not matched_pos and short_name and len(short_name.strip()) >= 3:
        sn = short_name.strip().lower()
        stem = Path(low).stem
        if stem == f"file:{sn}" or stem == sn or f":{sn}_" in stem or f":{sn}-" in stem:
            matched_pos = True
            score += 10.0
    if not matched_pos:
        return -50.0
    if ext == "svg":
        score += 18.0
    elif ext == "png":
        score += 12.0
    return score


def wikidata_is_rejected_entity(entity: dict) -> bool:
    claims = entity.get("claims") or {}
    p31_ids = set()
    for c in claims.get("P31", []):
        val = (((c.get("mainsnak") or {}).get("datavalue") or {}).get("value"))
        if isinstance(val, dict) and val.get("id"):
            p31_ids.add(val["id"])
    return bool(
        p31_ids & {"Q5", "Q515", "Q6256", "Q3957", "Q1549591", "Q1637706", "Q486972", "Q11424", "Q5398426", "Q13442814"}
    )


def wikidata_extract_filenames(entity: dict) -> tuple[list[str], list[str]]:
    """Return (campus_file_titles, logo_file_titles) from Wikidata claims."""
    if wikidata_is_rejected_entity(entity):
        return [], []
    claims = entity.get("claims") or {}

    def get_files(prop: str) -> list[str]:
        out: list[str] = []
        for c in claims.get(prop, []):
            val = (((c.get("mainsnak") or {}).get("datavalue") or {}).get("value"))
            if isinstance(val, str) and val.strip():
                out.append("File:" + val.strip().replace(" ", "_"))
        return out

    campus_files: list[str] = []
    for prop in ("P18", "P3451", "P8517"):
        for f in get_files(prop):
            if is_valid_wiki_file_title(f) and not f.lower().endswith(".svg") and f not in campus_files:
                campus_files.append(f)

    # Prefer seals/coats of arms/shields (usually square-friendly), alongside logo P154
    logo_files: list[str] = []
    for prop in ("P158", "P94", "P154"):
        for f in get_files(prop):
            if is_valid_wiki_file_title(f) and f not in logo_files:
                logo_files.append(f)

    return campus_files, logo_files


def fetch_imageinfo(
    file_titles: list[str],
    limiter: RateLimiter,
    tmp_dir: Path,
    thumb_width: int = 1200,
) -> dict[str, dict]:
    """Resolve File:... metadata & URLs via en.wikipedia.org (resolves both Commons & local fair-use)."""
    if not file_titles:
        return {}
    results: dict[str, dict] = {}
    # Batch up to 15 titles per request
    for i in range(0, len(file_titles), 15):
        batch = file_titles[i : i + 15]
        params = urllib.parse.urlencode(
            {
                "action": "query",
                "titles": "|".join(batch),
                "prop": "imageinfo",
                "iiprop": "url|size|mime",
                "iiurlwidth": str(thumb_width),
                "format": "json",
            }
        )
        url = f"https://en.wikipedia.org/w/api.php?{params}"
        data = fetch_json(url, limiter, tmp_dir)
        if not data:
            continue
        query = data.get("query") or {}
        norm_map = {n["to"]: n["from"] for n in query.get("normalized", []) if "from" in n and "to" in n}
        for page in (query.get("pages") or {}).values():
            title = page.get("title") or ""
            infos = page.get("imageinfo") or []
            if not infos:
                continue
            info = infos[0]
            results[title] = info
            if title in norm_map:
                results[norm_map[title]] = info
    return results


def search_wikipedia_and_commons(
    uni: dict,
    need_campus: bool,
    need_logo: bool,
    limiter: RateLimiter,
    tmp_dir: Path,
) -> tuple[list[tuple[str, str]], list[tuple[str, str]]]:
    """Return (campus_candidates, logo_candidates) as lists of (url, source_label)."""
    campus_urls: list[tuple[str, str]] = []
    logo_urls: list[tuple[str, str]] = []

    best_page_title: str | None = None
    best_score = -1.0

    official_name = (uni.get("official_name") or {}).get("value") or ""
    short_name = (uni.get("short_name") or {}).get("value") or ""
    direct_candidates = []
    for cand in (official_name, strip_parentheticals(official_name), *extract_parentheticals(official_name)):
        if cand and cand not in direct_candidates:
            direct_candidates.append(cand)
        if cand:
            norm_case = re.sub(
                r"\b(De|Di|Del|Des|Du|Degli|Delle|Da|La|Le|Of|In|At|And|For)\b",
                lambda m: m.group(1).lower(),
                cand,
            )
            if norm_case and norm_case not in direct_candidates:
                direct_candidates.append(norm_case)
    if direct_candidates:
        params = urllib.parse.urlencode(
            {
                "action": "query",
                "titles": "|".join(direct_candidates[:4]),
                "prop": "pageprops",
                "redirects": "1",
                "format": "json",
            }
        )
        direct_data = fetch_json(f"https://en.wikipedia.org/w/api.php?{params}", limiter, tmp_dir)
        for pg in ((direct_data or {}).get("query") or {}).get("pages", {}).values():
            pprops = pg.get("pageprops") or {}
            if "missing" not in pg and "disambiguation" not in pprops and pg.get("title"):
                best_page_title = pg["title"]
                best_score = 100.0
                break

    if best_page_title is None:
        for q in build_wiki_queries(uni):
            params = urllib.parse.urlencode(
                {
                    "action": "query",
                    "list": "search",
                    "srsearch": q,
                    "srlimit": "5",
                    "format": "json",
                }
            )
            data = fetch_json(f"https://en.wikipedia.org/w/api.php?{params}", limiter, tmp_dir)
            if not data:
                continue
            hits = (data.get("query") or {}).get("search") or []
            for hit in hits:
                title = hit.get("title") or ""
                sc = score_wiki_hit(title, hit.get("snippet") or "", uni)
                if sc > best_score:
                    best_score = sc
                    best_page_title = title
            if best_score >= 45.0:
                break

    campus_file_titles: list[str] = []
    logo_file_titles: list[str] = []

    if best_page_title and best_score >= 28.0:
        params = urllib.parse.urlencode(
            {
                "action": "query",
                "titles": best_page_title,
                "prop": "pageprops|pageimages|images",
                "piprop": "original|thumbnail|name",
                "pithumbsize": "1200",
                "imlimit": "50",
                "redirects": "1",
                "format": "json",
            }
        )
        page_data = fetch_json(f"https://en.wikipedia.org/w/api.php?{params}", limiter, tmp_dir)
        pages = ((page_data or {}).get("query") or {}).get("pages") or {}
        for page in pages.values():
            if "missing" in page:
                continue
            qid = (page.get("pageprops") or {}).get("wikibase_item")
            if qid:
                wd_params = urllib.parse.urlencode(
                    {
                        "action": "wbgetentities",
                        "ids": qid,
                        "props": "claims",
                        "format": "json",
                    }
                )
                wd_data = fetch_json(f"https://www.wikidata.org/w/api.php?{wd_params}", limiter, tmp_dir)
                entity = ((wd_data or {}).get("entities") or {}).get(qid)
                if entity:
                    if wikidata_is_rejected_entity(entity):
                        continue
                    wd_campus, wd_logos = wikidata_extract_filenames(entity)
                    for f in wd_campus:
                        if f not in campus_file_titles:
                            campus_file_titles.append(f)
                    for f in wd_logos:
                        if f not in logo_file_titles:
                            logo_file_titles.append(f)

            # Page main image
            pageimage = page.get("pageimage")
            if isinstance(pageimage, str) and pageimage.strip():
                f = "File:" + pageimage.strip().replace(" ", "_")
                if score_wiki_filename_campus(f) > 0 and f not in campus_file_titles:
                    campus_file_titles.append(f)

            # All images on the Wikipedia page, scored & sorted
            page_imgs = [img.get("title") for img in (page.get("images") or []) if img.get("title")]
            scored_campus = sorted(
                ((score_wiki_filename_campus(t), t) for t in page_imgs),
                reverse=True,
            )
            for sc, t in scored_campus:
                if sc >= 10.0 and t not in campus_file_titles:
                    campus_file_titles.append(t)

            scored_logos = sorted(
                ((score_wiki_filename_logo(t, short_name), t) for t in page_imgs),
                reverse=True,
            )
            for sc, t in scored_logos:
                if sc >= 10.0 and t not in logo_file_titles:
                    logo_file_titles.append(t)

    # Commons search fallback if still missing candidates
    clean_name = strip_parentheticals((uni.get("official_name") or {}).get("value") or "")
    name_tokens = set(normalize_tokens(clean_name))

    def commons_search_files(query_str: str) -> list[str]:
        params = urllib.parse.urlencode(
            {
                "action": "query",
                "list": "search",
                "srnamespace": "6",
                "srlimit": "8",
                "srsearch": query_str,
                "format": "json",
            }
        )
        cdata = fetch_json(f"https://commons.wikimedia.org/w/api.php?{params}", limiter, tmp_dir)
        hits = ((cdata or {}).get("query") or {}).get("search") or []
        out: list[str] = []
        for h in hits:
            ft = h.get("title") or ""
            if not is_valid_wiki_file_title(ft):
                continue
            ft_tokens = set(normalize_tokens(ft))
            if not name_tokens:
                continue
            overlap = len(name_tokens & ft_tokens)
            if len(name_tokens) >= 2 and overlap < 2:
                # Allow 1 distinctive token match only if university/campus/city/country also appears
                ft_low = ft.lower()
                if overlap == 0 or not any(
                    w in ft_low for w in ("university", "universit", "college", "school", "institute", "campus")
                ):
                    continue
            elif len(name_tokens) == 1 and overlap == 0:
                continue
            out.append(ft)
        return out

    if need_campus and len(campus_file_titles) < 2:
        for ft in commons_search_files(f'"{clean_name}" campus OR building OR university'):
            if score_wiki_filename_campus(ft) > 0 and ft not in campus_file_titles:
                campus_file_titles.append(ft)

    if need_logo and len(logo_file_titles) < 2:
        for ft in commons_search_files(f'"{clean_name}" logo OR seal OR crest OR "coat of arms"'):
            if score_wiki_filename_logo(ft) > 0 and ft not in logo_file_titles:
                logo_file_titles.append(ft)

    # Resolve imageinfo for campus & logo titles
    if need_campus and campus_file_titles:
        infos = fetch_imageinfo(campus_file_titles[:12], limiter, tmp_dir, thumb_width=1200)
        for ft in campus_file_titles[:12]:
            info = infos.get(ft)
            if not info:
                continue
            w = info.get("width") or 0
            h = info.get("height") or 0
            mime = (info.get("mime") or "").lower()
            if "svg" in mime or "pdf" in mime:
                continue
            if w < 400 or h < 220 or w < h or (w / max(1, h)) > 4.0:
                continue
            # Use ~1200px thumb when original is large, else original url
            dl_url = info.get("thumburl") if (w > 1200 and info.get("thumburl")) else info.get("url")
            if dl_url:
                src_label = "Wikipedia" if "en.wikipedia" in dl_url else "Wikimedia Commons"
                campus_urls.append((dl_url, src_label))

    if need_logo and logo_file_titles:
        infos = fetch_imageinfo(logo_file_titles[:12], limiter, tmp_dir, thumb_width=512)
        compact_logos: list[tuple[str, str]] = []
        wide_logos: list[tuple[str, str]] = []
        for ft in logo_file_titles[:12]:
            info = infos.get(ft)
            if not info:
                continue
            w = info.get("width") or 0
            h = info.get("height") or 0
            size_bytes = info.get("size") or 0
            mime = (info.get("mime") or "").lower()
            url = info.get("url") or ""
            thumburl = info.get("thumburl") or ""
            if not url:
                continue

            # For SVGs > 2 MB, fall back to Wikimedia PNG thumbnail
            if "svg" in mime or url.lower().endswith(".svg"):
                if size_bytes > MAX_SVG_BYTES:
                    chosen_url = thumburl
                else:
                    chosen_url = url
            else:
                if w < 32 or h < 32:
                    continue
                chosen_url = thumburl if (w > 1024 and thumburl) else url

            if not chosen_url:
                continue

            src_label = "Wikipedia" if "en.wikipedia" in chosen_url else "Wikimedia Commons"
            ratio = (w / h) if (w > 0 and h > 0) else 1.0
            if ratio <= 2.3 and ratio >= 0.45:
                compact_logos.append((chosen_url, src_label))
            else:
                wide_logos.append((chosen_url, src_label))

        logo_urls.extend(compact_logos)
        logo_urls.extend(wide_logos)

    return campus_urls, logo_urls


class WebsiteMediaParser(HTMLParser):
    """Extract og:image, twitter:image, icons, and candidate logo/hero images from HTML."""

    def __init__(self) -> None:
        super().__init__(convert_charrefs=True)
        self.og_images: list[str] = []
        self.icons: list[tuple[int, str]] = []
        self.logo_imgs: list[tuple[int, str]] = []
        self.campus_imgs: list[tuple[int, str]] = []
        self.in_header = 0

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        t = tag.lower()
        attr_map = {k.lower(): (v or "") for k, v in attrs}

        if t in ("header", "nav"):
            self.in_header += 1

        if t == "meta":
            prop = attr_map.get("property", "").lower()
            name = attr_map.get("name", "").lower()
            content = attr_map.get("content", "").strip()
            if content and prop in ("og:image", "og:image:secure_url", "og:image:url"):
                self.og_images.append(content)
            elif content and name in ("twitter:image", "twitter:image:src"):
                self.og_images.append(content)

        elif t == "link":
            rel = attr_map.get("rel", "").lower()
            href = attr_map.get("href", "").strip()
            if not href:
                return
            if "icon" in rel:
                sizes = attr_map.get("sizes", "").lower()
                px = 0
                m = re.search(r"(\d+)x(\d+)", sizes)
                if m:
                    px = int(m.group(1))
                elif "apple-touch-icon" in rel:
                    px = 180
                elif href.lower().endswith(".svg"):
                    px = 256
                elif href.lower().endswith(".png"):
                    px = 64
                else:
                    px = 32
                self.icons.append((px, href))

        elif t == "img":
            src = (
                attr_map.get("src")
                or attr_map.get("data-src")
                or attr_map.get("data-lazy-src")
                or ""
            ).strip()
            if not src:
                return
            alt = attr_map.get("alt", "").lower()
            cls = attr_map.get("class", "").lower()
            img_id = attr_map.get("id", "").lower()
            meta_str = f"{src.lower()} {alt} {cls} {img_id}"

            if any(tok in meta_str for tok in ("logo", "crest", "seal", "emblem", "brand", "wordmark")):
                score = 20 if self.in_header > 0 else 10
                if ".svg" in src.lower():
                    score += 10
                elif ".png" in src.lower():
                    score += 5
                self.logo_imgs.append((score, src))
            elif self.in_header > 0 and (".svg" in src.lower() or ".png" in src.lower()):
                self.logo_imgs.append((5, src))

            if not any(tok in meta_str for tok in BAD_CAMPUS_TOKENS):
                c_score = 0
                if any(tok in meta_str for tok in ("campus", "hero", "banner", "slide", "featured", "building", "cover", "university")):
                    c_score += 15
                if ".jpg" in src.lower() or ".jpeg" in src.lower() or ".webp" in src.lower():
                    c_score += 5
                if c_score > 0:
                    self.campus_imgs.append((c_score, src))

    def handle_endtag(self, tag: str) -> None:
        if tag.lower() in ("header", "nav") and self.in_header > 0:
            self.in_header -= 1


def resolve_candidate_url(base_url: str, raw: str) -> str | None:
    raw = raw.strip()
    if not raw or raw.lower().startswith("data:") or raw.lower().startswith("javascript:"):
        return None
    joined = urllib.parse.urljoin(base_url, raw)
    parsed = urllib.parse.urlparse(joined)
    if parsed.scheme not in ("http", "https") or not parsed.netloc:
        return None
    return joined


def fetch_official_website_candidates(
    website_url: str,
    need_campus: bool,
    need_logo: bool,
    limiter: RateLimiter,
    tmp_dir: Path,
) -> tuple[list[tuple[str, str]], list[tuple[str, str]]]:
    """Fetch official_website_url HTML and extract campus/logo candidate URLs."""
    html_file = tmp_dir / f"site_{time.monotonic_ns()}.html"
    code, eff_url, ct, data = curl_fetch(
        website_url,
        html_file,
        limiter,
        timeout=12,
        max_retries=1,
        accept_header="text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8",
    )
    if not (200 <= code < 300) or not data:
        return [], []
    if ct and "html" not in ct.lower() and "xml" not in ct.lower():
        return [], []

    text = data[:1_500_000].decode("utf-8", errors="ignore")
    parser = WebsiteMediaParser()
    try:
        parser.feed(text)
    except Exception:
        pass

    campus_urls: list[tuple[str, str]] = []
    logo_urls: list[tuple[str, str]] = []
    seen_campus: set[str] = set()
    seen_logo: set[str] = set()

    if need_campus:
        for raw in parser.og_images:
            u = resolve_candidate_url(eff_url, raw)
            if u and u not in seen_campus and not any(b in u.lower() for b in ("favicon", "16x16", "32x32")):
                seen_campus.add(u)
                campus_urls.append((u, "Official university website"))
        for _, raw in sorted(parser.campus_imgs, reverse=True):
            u = resolve_candidate_url(eff_url, raw)
            if u and u not in seen_campus:
                seen_campus.add(u)
                campus_urls.append((u, "Official university website"))

    if need_logo:
        for _, raw in sorted(parser.logo_imgs, reverse=True):
            u = resolve_candidate_url(eff_url, raw)
            if u and u not in seen_logo:
                seen_logo.add(u)
                logo_urls.append((u, "Official university website"))
        for _, raw in sorted(parser.icons, reverse=True):
            u = resolve_candidate_url(eff_url, raw)
            if u and u not in seen_logo:
                seen_logo.add(u)
                logo_urls.append((u, "Official university website"))
        # Also probe /favicon.ico as very last resort if no icon tags existed
        parsed = urllib.parse.urlparse(eff_url)
        fav = f"{parsed.scheme}://{parsed.netloc}/favicon.ico"
        if fav not in seen_logo:
            logo_urls.append((fav, "Official university website"))

    return campus_urls[:8], logo_urls[:8]


def try_download_campus(
    candidates: list[tuple[str, str]],
    slug: str,
    limiter: RateLimiter,
    tmp_dir: Path,
) -> str | None:
    """Try candidate URLs until one converts cleanly to campuses/<slug>.webp. Returns credit or None."""
    dest_webp = CAMPUSES_DIR / f"{slug}.webp"
    for idx, (url, credit) in enumerate(candidates[:8]):
        dl_path = tmp_dir / f"campus_dl_{idx}_{time.monotonic_ns()}"
        timeout = 15 if limiter.is_wikimedia_url(url) else 12
        code, eff_url, _, data = curl_fetch(url, dl_path, limiter, timeout=timeout)
        if not (200 <= code < 300) or not data:
            continue
        if convert_to_campus_webp(dl_path, dest_webp, tmp_dir):
            return credit
    return None


def try_download_logo(
    candidates: list[tuple[str, str]],
    slug: str,
    limiter: RateLimiter,
    tmp_dir: Path,
) -> tuple[Path, str] | None:
    """Try candidate URLs until one validates & saves to logos/<slug>.<ext>. Returns (path, credit) or None."""
    for idx, (url, credit) in enumerate(candidates[:8]):
        dl_path = tmp_dir / f"logo_dl_{idx}_{time.monotonic_ns()}"
        timeout = 15 if limiter.is_wikimedia_url(url) else 12
        code, eff_url, ct, data = curl_fetch(url, dl_path, limiter, timeout=timeout)
        if not (200 <= code < 300) or not data:
            continue
        saved = convert_and_save_logo(dl_path, slug, eff_url or url, ct, tmp_dir)
        if saved is not None:
            return saved, credit
    return None


def load_universities() -> list[dict]:
    with UNIVERSITIES_JSON.open("r", encoding="utf-8") as f:
        data = json.load(f)
    return data["universities"]


def load_manifest() -> dict:
    if not MEDIA_JSON.exists():
        return {"version": 1, "universities": {AARHUS_SLUG: dict(AARHUS_ENTRY)}}
    with MEDIA_JSON.open("r", encoding="utf-8") as f:
        data = json.load(f)
    if not isinstance(data, dict):
        data = {"version": 1, "universities": {}}
    data.setdefault("version", 1)
    data.setdefault("universities", {})
    return data


def save_manifest_atomic(manifest: dict) -> None:
    manifest["version"] = 1
    unis = manifest.get("universities", {})
    unis[AARHUS_SLUG] = dict(AARHUS_ENTRY)
    ordered = {k: unis[k] for k in sorted(unis.keys())}
    payload = {"version": 1, "universities": ordered}

    MEDIA_JSON.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp_name = tempfile.mkstemp(prefix=".university-media.", suffix=".json", dir=str(MEDIA_JSON.parent))
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as f:
            json.dump(payload, f, indent="\t", ensure_ascii=False)
            f.write("\n")
        os.replace(tmp_name, MEDIA_JSON)
    except Exception:
        Path(tmp_name).unlink(missing_ok=True)
        raise


def verify_manifest() -> int:
    """Validate university-media.json schema, reference entry, and all referenced files on disk."""
    errors: list[str] = []

    if not UNIVERSITIES_JSON.exists():
        print(f"ERROR: missing {UNIVERSITIES_JSON}", file=sys.stderr)
        return 1
    if not MEDIA_JSON.exists():
        print(f"ERROR: missing {MEDIA_JSON}", file=sys.stderr)
        return 1

    valid_slugs = {u["slug"] for u in load_universities()}
    manifest = load_manifest()

    if manifest.get("version") != 1:
        errors.append(f"Invalid manifest version: {manifest.get('version')!r}")

    unis = manifest.get("universities")
    if not isinstance(unis, dict):
        errors.append("manifest['universities'] is not an object")
        unis = {}

    if unis.get(AARHUS_SLUG) != AARHUS_ENTRY:
        errors.append(f"{AARHUS_SLUG} entry does not match approved reference verbatim")

    campus_count = 0
    logo_count = 0

    for slug, entry in sorted(unis.items()):
        if slug not in valid_slugs:
            errors.append(f"Unknown slug in manifest: {slug}")
            continue
        if not isinstance(entry, dict):
            errors.append(f"{slug}: entry is not an object")
            continue

        campus_rel = entry.get("campusImage")
        logo_rel = entry.get("logo")
        if not campus_rel and not logo_rel:
            errors.append(f"{slug}: entry has neither campusImage nor logo")
            continue

        if campus_rel is not None:
            if not isinstance(campus_rel, str) or not campus_rel.startswith("/media/universities/campuses/"):
                errors.append(f"{slug}: invalid campusImage path {campus_rel!r}")
            else:
                campus_file = STATIC_DIR / campus_rel.lstrip("/")
                ok, detail = validate_campus_file(campus_file)
                if not ok:
                    errors.append(f"{slug}: campusImage {campus_rel} invalid ({detail})")
                else:
                    campus_count += 1

        if logo_rel is not None:
            if not isinstance(logo_rel, str) or not logo_rel.startswith("/media/universities/logos/"):
                errors.append(f"{slug}: invalid logo path {logo_rel!r}")
            else:
                logo_file = STATIC_DIR / logo_rel.lstrip("/")
                ok, detail = validate_logo_file(logo_file)
                if not ok:
                    errors.append(f"{slug}: logo {logo_rel} invalid ({detail})")
                else:
                    logo_count += 1

    if errors:
        for err in errors:
            print(f"FAIL: {err}", file=sys.stderr)
        print(f"Verification failed with {len(errors)} error(s).", file=sys.stderr)
        return 1

    print(
        f"OK: {len(unis)}/{len(valid_slugs)} universities in manifest "
        f"({campus_count} campus photos, {logo_count} logos) verified on disk."
    )
    return 0


def process_university(
    uni: dict,
    manifest: dict,
    limiter: RateLimiter,
    force: bool,
) -> tuple[bool, bool, str]:
    slug = uni["slug"]
    official_name = (uni.get("official_name") or {}).get("value") or slug
    website_url = (uni.get("official_website_url") or {}).get("value") or ""

    if slug == AARHUS_SLUG:
        manifest["universities"][AARHUS_SLUG] = dict(AARHUS_ENTRY)
        return True, True, "preserved"

    CAMPUSES_DIR.mkdir(parents=True, exist_ok=True)
    LOGOS_DIR.mkdir(parents=True, exist_ok=True)

    campus_dest = CAMPUSES_DIR / f"{slug}.webp"
    existing_entry = manifest["universities"].get(slug) or {}

    have_campus = False
    if not force and campus_dest.exists():
        ok_c, _ = validate_campus_file(campus_dest)
        if ok_c:
            have_campus = True
        else:
            campus_dest.unlink(missing_ok=True)

    existing_logo = find_existing_logo(slug)
    have_logo = False
    if not force and existing_logo is not None:
        ok_l, _ = validate_logo_file(existing_logo)
        if ok_l:
            have_logo = True
        else:
            existing_logo.unlink(missing_ok=True)
            existing_logo = None

    if have_campus and have_logo:
        # Ensure manifest matches disk
        entry = {
            "campusImage": f"/media/universities/campuses/{slug}.webp",
            "campusAlt": existing_entry.get("campusAlt") or f"{official_name} campus",
            "logo": f"/media/universities/logos/{existing_logo.name}",
            "credit": existing_entry.get("credit") or "Wikimedia Commons",
        }
        manifest["universities"][slug] = entry
        return True, True, "cached"

    campus_credit = existing_entry.get("credit") if have_campus else None
    logo_credit = existing_entry.get("credit") if have_logo else None
    saved_logo_path = existing_logo if have_logo else None

    with tempfile.TemporaryDirectory(prefix=f"media_{slug}_") as tmp_str:
        tmp_dir = Path(tmp_str)

        need_campus = not have_campus
        need_logo = not have_logo

        # Step A: Wikipedia / Wikidata / Wikimedia Commons
        if need_campus or need_logo:
            wiki_campus, wiki_logos = search_wikipedia_and_commons(
                uni,
                need_campus=need_campus,
                need_logo=need_logo,
                limiter=limiter,
                tmp_dir=tmp_dir,
            )
            if need_campus and wiki_campus:
                c_cred = try_download_campus(wiki_campus, slug, limiter, tmp_dir)
                if c_cred:
                    have_campus = True
                    campus_credit = c_cred
                    need_campus = False

            if need_logo and wiki_logos:
                res = try_download_logo(wiki_logos, slug, limiter, tmp_dir)
                if res:
                    saved_logo_path, l_cred = res
                    have_logo = True
                    logo_credit = l_cred
                    need_logo = False

        # Step B: Official website fallback for still-missing assets
        if (need_campus or need_logo) and website_url:
            site_campus, site_logos = fetch_official_website_candidates(
                website_url,
                need_campus=need_campus,
                need_logo=need_logo,
                limiter=limiter,
                tmp_dir=tmp_dir,
            )
            if need_campus and site_campus:
                c_cred = try_download_campus(site_campus, slug, limiter, tmp_dir)
                if c_cred:
                    have_campus = True
                    campus_credit = c_cred
                    need_campus = False

            if need_logo and site_logos:
                res = try_download_logo(site_logos, slug, limiter, tmp_dir)
                if res:
                    saved_logo_path, l_cred = res
                    have_logo = True
                    logo_credit = l_cred
                    need_logo = False

    # Update manifest entry strictly reflecting valid files on disk
    new_entry: dict[str, str] = {}
    if have_campus and validate_campus_file(campus_dest)[0]:
        new_entry["campusImage"] = f"/media/universities/campuses/{slug}.webp"
        new_entry["campusAlt"] = f"{official_name} campus"
    else:
        campus_dest.unlink(missing_ok=True)
        have_campus = False

    if have_logo and saved_logo_path is not None and validate_logo_file(saved_logo_path)[0]:
        new_entry["logo"] = f"/media/universities/logos/{saved_logo_path.name}"
    else:
        remove_other_logos(slug, keep_path=None)
        have_logo = False

    if new_entry:
        credits = [c for c in (campus_credit, logo_credit) if c]
        uniq_credits: list[str] = []
        for c in credits:
            if c not in uniq_credits:
                uniq_credits.append(c)
        new_entry["credit"] = " / ".join(uniq_credits) if uniq_credits else "Wikimedia Commons"
        manifest["universities"][slug] = new_entry
    else:
        manifest["universities"].pop(slug, None)

    status = f"campus={'OK' if have_campus else 'MISS'} logo={'OK' if have_logo else 'MISS'}"
    return have_campus, have_logo, status


def main() -> int:
    parser = argparse.ArgumentParser(description="Fetch university campus & logo media assets.")
    parser.add_argument("--verify-only", action="store_true", help="Verify manifest and disk files only.")
    parser.add_argument("--limit", type=int, default=None, help="Process at most N non-aarhus universities.")
    parser.add_argument("--slug", type=str, default=None, help="Process only the specified university slug.")
    parser.add_argument("--force", action="store_true", help="Re-fetch assets even if already on disk.")
    parser.add_argument("--delay", type=float, default=0.3, help="Min seconds between Wikimedia requests.")
    args = parser.parse_args()

    if args.verify_only:
        return verify_manifest()

    universities = load_universities()
    manifest = load_manifest()
    manifest["universities"][AARHUS_SLUG] = dict(AARHUS_ENTRY)

    targets = [u for u in universities if u["slug"] != AARHUS_SLUG]
    if args.slug:
        if args.slug == AARHUS_SLUG:
            print(f"Preserving approved reference entry {AARHUS_SLUG} untouched.")
            save_manifest_atomic(manifest)
            return verify_manifest()
        targets = [u for u in targets if u["slug"] == args.slug]
        if not targets:
            print(f"ERROR: slug {args.slug!r} not found in {UNIVERSITIES_JSON}", file=sys.stderr)
            return 1

    if args.limit is not None:
        targets = targets[: max(0, args.limit)]

    limiter = RateLimiter(delay=args.delay)
    total = len(targets)
    campus_hits = 0
    logo_hits = 0

    for idx, uni in enumerate(targets, 1):
        slug = uni["slug"]
        has_c, has_l, note = process_university(uni, manifest, limiter, force=args.force)
        if has_c:
            campus_hits += 1
        if has_l:
            logo_hits += 1
        save_manifest_atomic(manifest)
        print(f"[{idx}/{total}] {slug}: {note}", flush=True)

    print(
        f"Batch complete ({total} processed): campus={campus_hits}/{total}, logo={logo_hits}/{total}.",
        flush=True,
    )
    return verify_manifest()


if __name__ == "__main__":
    sys.exit(main())
