export interface UniversityMedia {
	campusImage?: string;
	campusAlt?: string;
	logo?: string;
	credit?: string;
}

export type UniversityMediaMap = Record<string, UniversityMedia>;

/** Return a trimmed campus backdrop path when present, or null for UI fallback. */
export function resolveCampusImage(media?: UniversityMedia): string | null {
	const path = typeof media?.campusImage === 'string' ? media.campusImage.trim() : '';
	return path.length > 0 ? path : null;
}

/** Return a trimmed university crest/logo path when present, or null for UI fallback. */
export function resolveLogo(media?: UniversityMedia): string | null {
	const path = typeof media?.logo === 'string' ? media.logo.trim() : '';
	return path.length > 0 ? path : null;
}

const MONOGRAM_STOPWORDS = new Set([
	'of',
	'the',
	'and',
	'in',
	'at',
	'for',
	'on',
	'to',
	'a',
	'an',
	'de',
	'la',
	'del',
	'di',
	'du',
	'des',
	'der',
	'und',
	'et',
	'y',
	'e'
]);

/** Derive a 1–3 character uppercase monogram for universities missing a crest logo. */
export function universityMonogram(
	officialName?: string | null,
	shortName?: string | null
): string {
	const shortClean =
		typeof shortName === 'string'
			? shortName.trim().replace(/[^\p{L}\p{N}]/gu, '')
			: '';
	if (shortClean.length >= 1 && shortClean.length <= 3) {
		return shortClean.toUpperCase();
	}

	if (typeof officialName === 'string' && officialName.trim().length > 0) {
		const withoutParens = officialName.replace(/\([^)]*\)/g, ' ').trim();
		const source = withoutParens.length > 0 ? withoutParens : officialName.trim();
		const rawTokens = source
			.split(/[\s\-–—/,&]+/)
			.map((token) => token.replace(/[^\p{L}\p{N}]/gu, ''))
			.filter(Boolean);
		const significant = rawTokens.filter(
			(token) => !MONOGRAM_STOPWORDS.has(token.toLowerCase())
		);
		const tokens = significant.length > 0 ? significant : rawTokens;

		if (tokens.length >= 2) {
			return tokens
				.slice(0, 3)
				.map((token) => Array.from(token)[0] ?? '')
				.join('')
				.toUpperCase();
		}
		if (tokens.length === 1) {
			return Array.from(tokens[0]).slice(0, 3).join('').toUpperCase();
		}
	}

	if (shortClean.length > 0) {
		return Array.from(shortClean).slice(0, 3).join('').toUpperCase();
	}

	return 'U';
}

/** Shared frosted eligibility badge tone + dot class used across card and detail views. */
export function eligibilityPillTone(status: string): { textClass: string; dotClass: string } {
	if (status === 'eligible') {
		return { textClass: 'uni-banner-pill-active', dotClass: 'bg-emerald-500' };
	}
	if (status === 'provisional') {
		return { textClass: 'uni-banner-pill-warn', dotClass: 'bg-amber-500' };
	}
	if (status === 'ineligible') {
		return { textClass: 'uni-banner-pill-danger', dotClass: 'bg-rose-500' };
	}
	return { textClass: 'uni-banner-pill-neutral', dotClass: 'bg-slate-400' };
}

/** Fetch optional per-university campus backdrop and logo assets from static data. */
export async function loadUniversityMedia(): Promise<UniversityMediaMap> {
	try {
		const response = await fetch('/data/university-media.json');
		if (!response.ok) return {};
		const body = (await response.json()) as { universities?: UniversityMediaMap };
		return body.universities ?? {};
	} catch {
		return {};
	}
}
