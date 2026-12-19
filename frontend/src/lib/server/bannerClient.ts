// Shared AUC Banner Transfer Equivalency client with a 10-minute in-memory TTL cache.
// Used by both /api/transfer-equivalencies and /api/transfer-equivalencies/reverse-search
// so institution lookups and catalog downloads share one live cache.

import {
	BANNER_CATALOGUE_URL,
	BANNER_INSTITUTIONS_URL,
	buildInstitutionSearchVariants,
	normalizeCourseRow,
	normalizeInstitutionRow,
	type BannerInstitution,
	type TransferEquivalencyItem
} from './transferEquivalence.ts';

const CACHE_TTL_MS = 10 * 60 * 1000;
const REQUEST_TIMEOUT_MS = 15_000;
const BANNER_BATCH_SIZE = 500;
const MAX_CATALOG_ROWS = 2500;
const MAX_CACHE_ENTRIES = 250;

interface CacheEntry<T> {
	expiresAt: number;
	value: T;
}

const cache = new Map<string, CacheEntry<unknown>>();

function getCached<T>(key: string): T | null {
	const entry = cache.get(key);
	if (!entry) return null;
	if (Date.now() > entry.expiresAt) {
		cache.delete(key);
		return null;
	}
	return entry.value as T;
}

function setCached<T>(key: string, value: T): void {
	if (cache.size >= MAX_CACHE_ENTRIES) {
		const firstKey = cache.keys().next().value;
		if (firstKey) cache.delete(firstKey);
	}
	cache.set(key, { expiresAt: Date.now() + CACHE_TTL_MS, value });
}

export async function fetchBannerJson(url: string): Promise<unknown[]> {
	const res = await fetch(url, {
		method: 'GET',
		headers: {
			Accept: 'application/json',
			'User-Agent': 'AUC-Exchange-Portal/1.0'
		},
		signal: AbortSignal.timeout(REQUEST_TIMEOUT_MS)
	});
	if (!res.ok) {
		throw new Error(`Banner returned HTTP ${res.status}`);
	}
	const data = await res.json();
	if (!Array.isArray(data)) {
		throw new Error('Unexpected response format from AUC Banner');
	}
	return data;
}

export async function queryInstitutions(query: string, max: number): Promise<BannerInstitution[]> {
	const trimmed = query.trim();
	const cacheKey = `inst:${trimmed.toLowerCase()}:${max}`;
	const cached = getCached<BannerInstitution[]>(cacheKey);
	if (cached) return cached;

	const params = new URLSearchParams({
		offset: '0',
		max: String(max)
	});
	if (trimmed) params.set('search_inst', trimmed);

	const rawRows = await fetchBannerJson(`${BANNER_INSTITUTIONS_URL}?${params.toString()}`);
	const parsed = rawRows
		.map((r) => normalizeInstitutionRow(r))
		.filter((r): r is BannerInstitution => r !== null);

	setCached(cacheKey, parsed);
	return parsed;
}

function pickBestInstitutionMatch(
	institutions: BannerInstitution[],
	partnerName: string
): BannerInstitution {
	const target = partnerName.trim().toLowerCase();
	return (
		institutions.find((i) => i.name.toLowerCase() === target) ??
		institutions.find(
			(i) =>
				target.includes(i.name.toLowerCase()) || i.name.toLowerCase().includes(target)
		) ??
		institutions[0]
	);
}

/**
 * Resolve the best-matching Banner institution for a partner university name using
 * fallback keyword variants and exact -> substring -> first-result scoring.
 */
export async function resolveBannerInstitutionForPartner(
	partnerName: string
): Promise<BannerInstitution | null> {
	const trimmed = partnerName.trim();
	if (!trimmed) return null;

	const variants = buildInstitutionSearchVariants(trimmed);
	for (const variant of variants) {
		const institutions = await queryInstitutions(variant, 30);
		if (institutions.length > 0) {
			return pickBestInstitutionMatch(institutions, trimmed);
		}
	}
	return null;
}

/**
 * Load and cache the full equivalency catalog for a Banner institution (up to 2,500 rows
 * in 500-row batches) so searches across both AUC and host courses run instantly in memory.
 */
export async function loadInstitutionCatalog(
	instCode: string
): Promise<{ courses: TransferEquivalencyItem[]; cached: boolean }> {
	const cacheKey = `catalog-all:${instCode}`;
	const cached = getCached<TransferEquivalencyItem[]>(cacheKey);
	if (cached) return { courses: cached, cached: true };

	const all: TransferEquivalencyItem[] = [];
	for (let offset = 0; offset < MAX_CATALOG_ROWS; offset += BANNER_BATCH_SIZE) {
		const params = new URLSearchParams({
			inst_code: instCode,
			offset: String(offset),
			max: String(BANNER_BATCH_SIZE)
		});
		const rawRows = await fetchBannerJson(`${BANNER_CATALOGUE_URL}?${params.toString()}`);
		for (let idx = 0; idx < rawRows.length; idx++) {
			const normalized = normalizeCourseRow(rawRows[idx], offset + idx);
			if (normalized) all.push(normalized);
		}
		if (rawRows.length < BANNER_BATCH_SIZE) break;
	}

	setCached(cacheKey, all);
	return { courses: all, cached: false };
}
