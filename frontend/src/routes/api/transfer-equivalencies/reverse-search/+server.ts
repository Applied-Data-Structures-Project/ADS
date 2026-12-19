// Reverse Course Finder: scan up to 25 partner universities against live AUC Banner
// catalogs (sharing the 10-minute in-memory TTL cache via bannerClient.ts) for 1-5 AUC courses.
//
//   POST /api/transfer-equivalencies/reverse-search
//   Body: { courses: string[], partners: ReverseCoursePartnerInput[] }

import { json } from '@sveltejs/kit';
import type { RequestHandler } from './$types';
import {
	loadInstitutionCatalog,
	resolveBannerInstitutionForPartner
} from '#lib/server/bannerClient.ts';
import { isValidAucEmail } from '#lib/server/coachLogic.ts';
import {
	BANNER_TOOL_URL,
	evaluatePartnerForAucCourses,
	parseRequestedAucCourses,
	rankReversePartnerResults,
	type BannerInstitution,
	type ReverseCoursePartnerInput,
	type ReverseCoursePartnerResult
} from '#lib/server/transferEquivalence.ts';

const MAX_PARTNERS = 25;
const MAX_PARTNERS_PAYLOAD = 200;
const MAX_SLUG_LEN = 120;
const MAX_NAME_LEN = 200;
const MAX_META_LEN = 100;
const CONCURRENCY = 4;

function jsonError(status: number, error: string) {
	return json({ error, bannerUrl: BANNER_TOOL_URL }, { status });
}

function parsePartners(raw: unknown): ReverseCoursePartnerInput[] {
	if (!Array.isArray(raw) || raw.length > MAX_PARTNERS_PAYLOAD) return [];
	const seen = new Set<string>();
	const out: ReverseCoursePartnerInput[] = [];

	for (const item of raw) {
		if (!item || typeof item !== 'object') continue;
		const row = item as Record<string, unknown>;
		const slug = typeof row.slug === 'string' ? row.slug.trim() : '';
		const name = typeof row.name === 'string' ? row.name.trim() : '';
		if (
			!slug ||
			!name ||
			slug.length > MAX_SLUG_LEN ||
			name.length > MAX_NAME_LEN ||
			seen.has(slug)
		) {
			continue;
		}
		seen.add(slug);

		out.push({
			slug,
			name,
			country: typeof row.country === 'string' ? row.country.trim().slice(0, MAX_META_LEN) : undefined,
			city: typeof row.city === 'string' ? row.city.trim().slice(0, MAX_META_LEN) : undefined,
			region: typeof row.region === 'string' ? row.region.trim().slice(0, MAX_META_LEN) : undefined
		});

		if (out.length >= MAX_PARTNERS) break;
	}

	return out;
}

export const POST: RequestHandler = async ({ request }) => {
	if (!isValidAucEmail(request.headers.get('x-user-email'))) {
		return jsonError(401, 'Sign in with your AUC account.');
	}

	let body: unknown;
	try {
		body = await request.json();
	} catch {
		return jsonError(400, 'Request body must be valid JSON.');
	}

	if (!body || typeof body !== 'object' || Array.isArray(body)) {
		return jsonError(400, 'Request body must be a JSON object.');
	}

	const payload = body as Record<string, unknown>;
	const requestedCourses = parseRequestedAucCourses(payload.courses);
	if (requestedCourses.length === 0) {
		return jsonError(400, 'Enter at least one AUC course code or title (2+ characters).');
	}

	const partners = parsePartners(payload.partners);
	if (partners.length === 0) {
		return jsonError(400, 'Select at least one valid partner university to scan.');
	}

	const results = new Array<ReverseCoursePartnerResult>(partners.length);
	let nextIdx = 0;

	async function worker(): Promise<void> {
		while (nextIdx < partners.length) {
			const idx = nextIdx++;
			const partner = partners[idx];
			let bannerInst: BannerInstitution | null = null;
			try {
				bannerInst = await resolveBannerInstitutionForPartner(partner.name);
				if (!bannerInst) {
					results[idx] = evaluatePartnerForAucCourses(
						partner,
						null,
						[],
						requestedCourses
					);
					continue;
				}
				const { courses } = await loadInstitutionCatalog(bannerInst.code);
				results[idx] = evaluatePartnerForAucCourses(
					partner,
					bannerInst,
					courses,
					requestedCourses
				);
			} catch (err) {
				console.error(`Reverse Banner lookup failed for ${partner.slug}:`, err);
				results[idx] = evaluatePartnerForAucCourses(
					partner,
					bannerInst,
					[],
					requestedCourses,
					'Banner lookup timed out or failed for this partner.'
				);
			}
		}
	}

	const workerCount = Math.min(CONCURRENCY, partners.length);
	await Promise.all(Array.from({ length: workerCount }, () => worker()));

	const ranked = rankReversePartnerResults(results);
	const matchedPartnersCount = ranked.filter((r) => r.matchedCourseCount > 0).length;

	return json({
		source: 'auc-banner-live',
		bannerUrl: BANNER_TOOL_URL,
		requestedCourses,
		scannedCount: partners.length,
		matchedPartnersCount,
		results: ranked
	});
};
