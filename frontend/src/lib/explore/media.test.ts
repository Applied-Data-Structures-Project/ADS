import { existsSync, readFileSync, statSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { describe, expect, it } from 'vitest';
import {
	eligibilityPillTone,
	resolveCampusImage,
	resolveLogo,
	universityMonogram,
	type UniversityMedia
} from './media.ts';

const __filename = fileURLToPath(import.meta.url);
const __dirname = dirname(__filename);
const STATIC_DIR = resolve(__dirname, '../../../static');
const UNIVERSITIES_JSON_PATH = join(STATIC_DIR, '../../data/universities/universities.json');
const MEDIA_JSON_PATH = join(STATIC_DIR, 'data/university-media.json');

const MAX_SVG_BYTES = 2 * 1024 * 1024;
const ALLOWED_LOGO_EXTS = new Set(['svg', 'png', 'webp', 'jpg', 'jpeg']);

interface UniversitiesCatalogJson {
	record_count: number;
	universities: Array<{ slug: string }>;
}

interface MediaManifestJson {
	version: unknown;
	universities: Record<string, UniversityMedia>;
}

function hasMagicBytes(buf: Buffer, bytes: number[]): boolean {
	if (buf.length < bytes.length) return false;
	return bytes.every((b, idx) => buf[idx] === b);
}

function isValidWebp(buf: Buffer): boolean {
	return (
		buf.length >= 12 &&
		buf.subarray(0, 4).toString('ascii') === 'RIFF' &&
		buf.subarray(8, 12).toString('ascii') === 'WEBP'
	);
}

function isValidPng(buf: Buffer): boolean {
	return hasMagicBytes(buf, [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
}

function isValidJpeg(buf: Buffer): boolean {
	return hasMagicBytes(buf, [0xff, 0xd8, 0xff]);
}

function isValidSvg(buf: Buffer): boolean {
	if (buf.length === 0 || buf.length > MAX_SVG_BYTES) return false;
	const text = buf.toString('utf8');
	const lower = text.toLowerCase();
	if (lower.includes('<html') || lower.includes('<!doctype html')) return false;
	return /<svg[\s>]/i.test(text);
}

describe('resolveCampusImage and resolveLogo', () => {
	it('returns null when media or asset path is missing, empty, or whitespace', () => {
		expect(resolveCampusImage(undefined)).toBeNull();
		expect(resolveLogo(undefined)).toBeNull();

		expect(resolveCampusImage({})).toBeNull();
		expect(resolveLogo({})).toBeNull();

		expect(resolveCampusImage({ campusImage: '' })).toBeNull();
		expect(resolveCampusImage({ campusImage: '   \t\n  ' })).toBeNull();
		expect(resolveLogo({ logo: '' })).toBeNull();
		expect(resolveLogo({ logo: '   \t\n  ' })).toBeNull();
	});

	it('handles partial entries independently', () => {
		const campusOnly: UniversityMedia = {
			campusImage: '/media/universities/campuses/example.webp'
		};
		expect(resolveCampusImage(campusOnly)).toBe('/media/universities/campuses/example.webp');
		expect(resolveLogo(campusOnly)).toBeNull();

		const logoOnly: UniversityMedia = {
			logo: '/media/universities/logos/example.png'
		};
		expect(resolveCampusImage(logoOnly)).toBeNull();
		expect(resolveLogo(logoOnly)).toBe('/media/universities/logos/example.png');
	});

	it('trims surrounding whitespace on valid asset paths', () => {
		const media: UniversityMedia = {
			campusImage: '  /media/universities/campuses/aarhus-university.webp  ',
			logo: '  /media/universities/logos/aarhus-university.svg\n'
		};
		expect(resolveCampusImage(media)).toBe('/media/universities/campuses/aarhus-university.webp');
		expect(resolveLogo(media)).toBe('/media/universities/logos/aarhus-university.svg');
	});
});

describe('universityMonogram', () => {
	it.each([
		['Aarhus University', 'AU'],
		['Massachusetts Institute of Technology', 'MIT'],
		['University of California, Berkeley', null],
		['ETH Zurich', undefined],
		['Sorbonne', ''],
		['', 'ETH'],
		['   ', '   '],
		[null, null],
		[undefined, undefined],
		['---', '!!!']
	] as Array<[string | null | undefined, string | null | undefined]>)(
		'returns 1-3 uppercase characters for (%j, %j)',
		(officialName, shortName) => {
			const monogram = universityMonogram(officialName, shortName);
			expect(typeof monogram).toBe('string');
			expect(monogram.length).toBeGreaterThanOrEqual(1);
			expect(monogram.length).toBeLessThanOrEqual(3);
			expect(monogram).toBe(monogram.toUpperCase());
			expect(monogram.trim()).toBe(monogram);
		}
	);
});

describe('eligibilityPillTone', () => {
	it.each([
		['eligible', { textClass: 'uni-banner-pill-active', dotClass: 'bg-emerald-500' }],
		['provisional', { textClass: 'uni-banner-pill-warn', dotClass: 'bg-amber-500' }],
		['ineligible', { textClass: 'uni-banner-pill-danger', dotClass: 'bg-rose-500' }],
		['unknown', { textClass: 'uni-banner-pill-neutral', dotClass: 'bg-slate-400' }],
		['', { textClass: 'uni-banner-pill-neutral', dotClass: 'bg-slate-400' }]
	])('maps %j to expected pill tone classes', (status, expected) => {
		expect(eligibilityPillTone(status)).toEqual(expected);
	});
});

describe('university-media.json manifest and disk integrity', () => {
	const catalog = JSON.parse(readFileSync(UNIVERSITIES_JSON_PATH, 'utf8')) as UniversitiesCatalogJson;
	const manifest = JSON.parse(readFileSync(MEDIA_JSON_PATH, 'utf8')) as MediaManifestJson;
	const validSlugs = new Set(catalog.universities.map((u) => u.slug));

	it('has schema version 1 and a valid 155-university catalog', () => {
		expect(catalog.record_count).toBe(155);
		expect(catalog.universities).toHaveLength(155);
		expect(manifest.version).toBe(1);
		expect(manifest.universities).toBeTypeOf('object');
		expect(manifest.universities).not.toBeNull();
	});

	it('preserves the approved aarhus-university reference entry verbatim', () => {
		expect(manifest.universities['aarhus-university']).toEqual({
			campusImage: '/media/universities/campuses/aarhus-university.webp',
			campusAlt: 'Aarhus University main building seen from University Park',
			logo: '/media/universities/logos/aarhus-university.svg',
			credit: 'Wikimedia Commons'
		});
	});

	it('contains only known catalog slugs with at least one resolved asset path', () => {
		const entries = Object.entries(manifest.universities);
		expect(entries.length).toBeGreaterThan(0);

		for (const [slug, entry] of entries) {
			expect(validSlugs.has(slug), `Unknown slug in university-media.json: ${slug}`).toBe(true);
			const campus = resolveCampusImage(entry);
			const logo = resolveLogo(entry);
			expect(
				campus !== null || logo !== null,
				`Entry ${slug} must not be present without campusImage or logo`
			).toBe(true);
		}
	});

	it('verifies every referenced campusImage and logo exists on disk with valid format bytes', () => {
		for (const [slug, entry] of Object.entries(manifest.universities)) {
			const campusPath = resolveCampusImage(entry);
			if (campusPath !== null) {
				expect(campusPath, `Unexpected campusImage path for ${slug}`).toBe(
					`/media/universities/campuses/${slug}.webp`
				);
				const diskPath = join(STATIC_DIR, campusPath.slice(1));
				expect(existsSync(diskPath), `Missing campusImage on disk: ${diskPath}`).toBe(true);
				const stat = statSync(diskPath);
				expect(stat.size, `Empty campusImage on disk: ${diskPath}`).toBeGreaterThan(0);
				const buf = readFileSync(diskPath);
				expect(isValidWebp(buf), `Invalid WebP header for ${diskPath}`).toBe(true);
			}

			const logoPath = resolveLogo(entry);
			if (logoPath !== null) {
				const prefix = `/media/universities/logos/${slug}.`;
				expect(
					logoPath.startsWith(prefix),
					`Unexpected logo path for ${slug}: ${logoPath}`
				).toBe(true);
				const ext = logoPath.slice(prefix.length).toLowerCase();
				expect(
					ALLOWED_LOGO_EXTS.has(ext),
					`Disallowed logo extension '${ext}' for ${slug}`
				).toBe(true);

				const diskPath = join(STATIC_DIR, logoPath.slice(1));
				expect(existsSync(diskPath), `Missing logo on disk: ${diskPath}`).toBe(true);
				const stat = statSync(diskPath);
				expect(stat.size, `Empty logo on disk: ${diskPath}`).toBeGreaterThan(0);
				const buf = readFileSync(diskPath);

				if (ext === 'svg') {
					expect(isValidSvg(buf), `Invalid SVG content or size for ${diskPath}`).toBe(true);
				} else if (ext === 'png') {
					expect(isValidPng(buf), `Invalid PNG magic bytes for ${diskPath}`).toBe(true);
				} else if (ext === 'webp') {
					expect(isValidWebp(buf), `Invalid WebP magic bytes for ${diskPath}`).toBe(true);
				} else if (ext === 'jpg' || ext === 'jpeg') {
					expect(isValidJpeg(buf), `Invalid JPEG magic bytes for ${diskPath}`).toBe(true);
				}
			}
		}
	});
});
