// Live proxy to AUC Banner's public Transfer Equivalency Tool (Option B: live + short memory cache).
//
//   GET /api/transfer-equivalencies?mode=institutions&q=<query>&max=25
//   GET /api/transfer-equivalencies?mode=courses&instCode=<code>&q=<query>&searchBy=auc|host|all&offset=0&max=100

import { json } from '@sveltejs/kit';
import type { RequestHandler } from './$types';
import { loadInstitutionCatalog, queryInstitutions } from '#lib/server/bannerClient.ts';
import { isValidAucEmail } from '#lib/server/coachLogic.ts';
import {
	BANNER_TOOL_URL,
	buildInstitutionSearchVariants,
	filterEquivalencies,
	type BannerInstitution,
	type EquivalencySearchBy
} from '#lib/server/transferEquivalence.ts';

function jsonError(status: number, error: string) {
	return json({ error, bannerUrl: BANNER_TOOL_URL }, { status });
}

export const GET: RequestHandler = async ({ request, url }) => {
	if (!isValidAucEmail(request.headers.get('x-user-email'))) {
		return jsonError(401, 'Sign in with your AUC account.');
	}

	const mode = (url.searchParams.get('mode') || 'institutions').trim();

	if (mode === 'institutions') {
		const q = (url.searchParams.get('q') || '').trim().slice(0, 120);
		const autoFallback = url.searchParams.get('fallback') === '1';
		const maxRaw = Number(url.searchParams.get('max') || '30');
		const max = Number.isFinite(maxRaw) ? Math.min(Math.max(Math.round(maxRaw), 1), 100) : 30;

		try {
			const variants = autoFallback && q ? buildInstitutionSearchVariants(q) : [q];
			let institutions: BannerInstitution[] = [];
			let matchedQuery = q;

			for (const variant of variants) {
				institutions = await queryInstitutions(variant, max);
				matchedQuery = variant;
				if (institutions.length > 0) break;
			}

			return json({
				source: 'auc-banner-live',
				bannerUrl: BANNER_TOOL_URL,
				query: matchedQuery,
				count: institutions.length,
				institutions
			});
		} catch (err) {
			console.error('AUC Banner institutions lookup failed:', err);
			return jsonError(
				502,
				'Could not reach the AUC Banner Transfer Equivalency service right now. You can retry or open the official Banner tool directly.'
			);
		}
	}

	if (mode === 'courses') {
		const instCode = (url.searchParams.get('instCode') || '').trim();
		if (!instCode || instCode.length > 32) {
			return jsonError(400, 'Select a Banner institution code first.');
		}
		const q = (url.searchParams.get('q') || '').trim().slice(0, 120);
		const rawSearchBy = (url.searchParams.get('searchBy') || 'all').trim().toLowerCase();
		const searchBy: EquivalencySearchBy =
			rawSearchBy === 'auc' || rawSearchBy === 'host' ? rawSearchBy : 'all';

		const offsetRaw = Number(url.searchParams.get('offset') || '0');
		const maxRaw = Number(url.searchParams.get('max') || '100');
		const offset = Number.isFinite(offsetRaw) ? Math.max(0, Math.round(offsetRaw)) : 0;
		const max = Number.isFinite(maxRaw) ? Math.min(Math.max(Math.round(maxRaw), 1), 250) : 100;

		try {
			const { courses: fullCatalog, cached } = await loadInstitutionCatalog(instCode);

			const deptSet = new Set<string>();
			for (const item of fullCatalog) {
				for (const d of item.aucDepartments) deptSet.add(d);
			}
			const departments = [...deptSet].sort();

			const matched = filterEquivalencies(fullCatalog, q, searchBy);
			const pageSlice = matched.slice(offset, offset + max);

			return json({
				source: 'auc-banner-live',
				cached,
				bannerUrl: BANNER_TOOL_URL,
				instCode,
				searchBy,
				totalCatalogCount: fullCatalog.length,
				totalMatchedCount: matched.length,
				count: pageSlice.length,
				hasMore: offset + pageSlice.length < matched.length,
				departments,
				courses: pageSlice
			});
		} catch (err) {
			console.error('AUC Banner courses lookup failed:', err);
			return jsonError(
				502,
				'Could not load course equivalencies from AUC Banner right now. Please retry or open the official Banner tool directly.'
			);
		}
	}

	return jsonError(400, 'Unknown mode. Expected "institutions" or "courses".');
};
