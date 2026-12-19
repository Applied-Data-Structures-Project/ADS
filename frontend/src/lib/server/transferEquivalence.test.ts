import { describe, expect, it } from 'vitest';
import {
	buildInstitutionSearchVariants,
	cleanBannerHtml,
	evaluatePartnerForAucCourses,
	extractAucDepartments,
	filterEquivalencies,
	formatBannerTerm,
	normalizeCourseRow,
	parseHostCourseGroup,
	parseRequestedAucCourses,
	rankReversePartnerResults,
	type ReverseCoursePartnerResult
} from './transferEquivalence.ts';

describe('transferEquivalence helpers', () => {
	it('strips Banner inline HTML and decodes entities', () => {
		expect(
			cleanBannerHtml(
				'MGMT 5202 Managing Org &amp; Teams, cr.hrs.: 2.5 <b><u>OR</u></b> PPAD 5199 Special Topics'
			)
		).toBe('MGMT 5202 Managing Org & Teams, cr.hrs.: 2.5 OR PPAD 5199 Special Topics');
	});

	it('parses host course code and title from COURSE_GROUP', () => {
		expect(parseHostCourseGroup('(FA 341 History of the Cinema)')).toEqual({
			code: 'FA 341',
			title: 'History of the Cinema',
			cleanRaw: '(FA 341 History of the Cinema)'
		});

		expect(parseHostCourseGroup('(ADV PLAN Adv Planning&Schedulng/Project)')).toEqual({
			code: 'ADV PLAN',
			title: 'Adv Planning&Schedulng/Project',
			cleanRaw: '(ADV PLAN Adv Planning&Schedulng/Project)'
		});
	});

	it('formats Banner term codes into readable semesters', () => {
		expect(formatBannerTerm('202510')).toBe('Fall 2025');
		expect(formatBannerTerm('202620')).toBe('Spring 2026');
		expect(formatBannerTerm('202530')).toBe('Summer 2025');
		expect(formatBannerTerm('')).toBe('Unspecified');
	});

	it('extracts unique AUC department prefixes and flags No equivalent course', () => {
		expect(
			extractAucDepartments(
				'MGMT 5202 Managing Org, cr.hrs.: 2.5 OR PPAD 5199 Special Topics OR CENG 5--- Elective'
			)
		).toEqual(['MGMT', 'PPAD', 'CENG']);

		const noEq = normalizeCourseRow(
			{
				SHBTATC_TERM_CODE_EFF_TRNS: '202320',
				SHBTATC_SBGI_CODE: '200063',
				COURSE_GROUP: '(COM 101 Public Speaking)',
				AUC_EQUIVALENT_COURSE: 'No equivalent course'
			},
			0
		);
		expect(noEq?.hasEquivalent).toBe(false);
		expect(noEq?.aucDepartments).toEqual([]);
	});

	it('builds sensible fallback search variants for partner names', () => {
		const variants = buildInstitutionSearchVariants(
			'Sciences Po (Institute d Etudes Politiques de Paris)'
		);
		expect(variants[0]).toContain('Sciences Po');
		expect(variants).toContain('Sciences Po');
	});

	it('filters equivalencies by AUC course code/title, host course, or both', () => {
		const rows = [
			normalizeCourseRow(
				{
					SHBTATC_TERM_CODE_EFF_TRNS: '202620',
					SHBTATC_SBGI_CODE: '201842',
					COURSE_GROUP: '(SOFT DSGN Software Design)',
					AUC_EQUIVALENT_COURSE: 'CSCE 4701 OO Analysis & Design, cr.hrs.: 3'
				},
				0
			)!,
			normalizeCourseRow(
				{
					SHBTATC_TERM_CODE_EFF_TRNS: '202510',
					SHBTATC_SBGI_CODE: '201842',
					COURSE_GROUP: '(MATH 103 Mathematics I)',
					AUC_EQUIVALENT_COURSE: 'MACT 1121 Calculus I, cr.hrs.: 3'
				},
				1
			)!
		];

		// Search by AUC course code (with or without space) and AUC course title
		expect(filterEquivalencies(rows, 'CSCE 4701', 'auc').map((r) => r.hostCourseCode)).toEqual([
			'SOFT DSGN'
		]);
		expect(filterEquivalencies(rows, 'csce4701', 'auc').map((r) => r.hostCourseCode)).toEqual([
			'SOFT DSGN'
		]);
		expect(filterEquivalencies(rows, 'Calculus', 'auc').map((r) => r.hostCourseCode)).toEqual([
			'MATH 103'
		]);

		// Host-only search does not match AUC-only title
		expect(filterEquivalencies(rows, 'Calculus', 'host')).toEqual([]);
		expect(filterEquivalencies(rows, 'Software Design', 'host').map((r) => r.hostCourseCode)).toEqual([
			'SOFT DSGN'
		]);

		// Both mode matches either side
		expect(filterEquivalencies(rows, 'Software Design', 'all')).toHaveLength(1);
		expect(filterEquivalencies(rows, 'MACT 1121', 'all')).toHaveLength(1);
	});
});

describe('reverse course finder helpers', () => {
	it('parses, deduplicates, filters short strings, caps length, and limits to 5 AUC courses', () => {
		expect(parseRequestedAucCourses(null)).toEqual([]);
		expect(parseRequestedAucCourses('CSCE 3201')).toEqual([]);
		expect(
			parseRequestedAucCourses([
				' ',
				'a',
				123,
				' CSCE 3201 ',
				'csce 3201',
				'ECON 2011',
				'MACT 1121',
				'MGMT 3001',
				'POLS 2003',
				'PHYS 1011'
			])
		).toEqual(['CSCE 3201', 'ECON 2011', 'MACT 1121', 'MGMT 3001', 'POLS 2003']);

		const veryLong = `CSCE ${'X'.repeat(150)}`;
		const parsed = parseRequestedAucCourses([veryLong]);
		expect(parsed).toHaveLength(1);
		expect(parsed[0].length).toBeLessThanOrEqual(120);
	});

	it('evaluates partner catalogs for partial/full matches, skips no-equivalent rows, and caps stored matches at 5', () => {
		const catalog = [
			...Array.from({ length: 7 }, (_, i) =>
				normalizeCourseRow(
					{
						SHBTATC_TERM_CODE_EFF_TRNS: '202620',
						SHBTATC_SBGI_CODE: '201842',
						COURSE_GROUP: `(CS ${300 + i} Algorithms Variant ${i})`,
						AUC_EQUIVALENT_COURSE: 'CSCE 3201 Analysis & Design of Algorithms, cr.hrs.: 3'
					},
					i
				)!
			),
			normalizeCourseRow(
				{
					SHBTATC_TERM_CODE_EFF_TRNS: '202510',
					SHBTATC_SBGI_CODE: '201842',
					COURSE_GROUP: '(ECON 101 Intro Econ)',
					AUC_EQUIVALENT_COURSE: 'No equivalent course'
				},
				99
			)!,
			normalizeCourseRow(
				{
					SHBTATC_TERM_CODE_EFF_TRNS: '202510',
					SHBTATC_SBGI_CODE: '201842',
					COURSE_GROUP: '(ECON 201 Micro)',
					AUC_EQUIVALENT_COURSE: 'ECON 2011 Intermediate Microeconomics, cr.hrs.: 3'
				},
				100
			)!
		];

		const partner = {
			slug: 'aarhus-university',
			name: 'Aarhus University',
			country: 'Denmark',
			city: 'Aarhus',
			region: 'Europe'
		};

		// Full match across 2 courses, with 7 matches capped at 5 stored while matchedCount stays 7
		const full = evaluatePartnerForAucCourses(
			partner,
			{ code: '201842', name: 'Aarhus University' },
			catalog,
			['CSCE 3201', 'ECON 2011']
		);
		expect(full.bannerMapped).toBe(true);
		expect(full.matchedCourseCount).toBe(2);
		expect(full.totalMatches).toBe(8);
		expect(full.queryMatches[0].matchedCount).toBe(7);
		expect(full.queryMatches[0].matches).toHaveLength(5);
		expect(full.queryMatches[1].matchedCount).toBe(1);
		expect(full.error).toBeUndefined();

		// Partial match ignores "No equivalent course"
		const noEqCatalog = [
			normalizeCourseRow(
				{
					SHBTATC_TERM_CODE_EFF_TRNS: '202510',
					SHBTATC_SBGI_CODE: '201842',
					COURSE_GROUP: '(ECON 101 Intro Econ)',
					AUC_EQUIVALENT_COURSE: 'No equivalent course'
				},
				0
			)!
		];
		const partial = evaluatePartnerForAucCourses(
			partner,
			{ code: '201842', name: 'Aarhus University' },
			noEqCatalog,
			['ECON 2011']
		);
		expect(partial.matchedCourseCount).toBe(0);
		expect(partial.totalMatches).toBe(0);

		// Unmapped partner
		const unmapped = evaluatePartnerForAucCourses(partner, null, [], ['CSCE 3201']);
		expect(unmapped.bannerMapped).toBe(false);
		expect(unmapped.bannerInstCode).toBe('');
		expect(unmapped.catalogSize).toBe(0);
		expect(unmapped.matchedCourseCount).toBe(0);
		expect(unmapped.queryMatches).toEqual([{ query: 'CSCE 3201', matchedCount: 0, matches: [] }]);

		// Error pass-through
		const errored = evaluatePartnerForAucCourses(
			partner,
			{ code: '201842', name: 'Aarhus University' },
			catalog,
			['CSCE 3201'],
			'Banner timeout'
		);
		expect(errored.error).toBe('Banner timeout');
		expect(errored.matchedCourseCount).toBe(0);
		expect(errored.totalMatches).toBe(0);
		expect(errored.bannerMapped).toBe(true);
	});

	it('ranks results by matchedCourseCount desc, totalMatches desc, bannerMapped desc, then name asc', () => {
		const mk = (overrides: Partial<ReverseCoursePartnerResult>): ReverseCoursePartnerResult => ({
			slug: 's',
			name: 'Zeta',
			country: '',
			city: '',
			region: '',
			bannerMapped: true,
			bannerInstCode: '1',
			bannerInstName: 'Zeta',
			catalogSize: 10,
			matchedCourseCount: 0,
			totalMatches: 0,
			queryMatches: [],
			...overrides
		});

		const input = [
			mk({ slug: 'unmapped', name: 'Alpha', bannerMapped: false }),
			mk({ slug: 'mapped-0-b', name: 'Beta', bannerMapped: true }),
			mk({ slug: 'mapped-0-a', name: 'Acme', bannerMapped: true }),
			mk({ slug: 'one-2', name: 'Delta', matchedCourseCount: 1, totalMatches: 2 }),
			mk({ slug: 'one-5', name: 'Epsilon', matchedCourseCount: 1, totalMatches: 5 }),
			mk({ slug: 'two-2', name: 'Gamma', matchedCourseCount: 2, totalMatches: 2 })
		];

		const ranked = rankReversePartnerResults(input);
		expect(ranked.map((r) => r.slug)).toEqual([
			'two-2',
			'one-5',
			'one-2',
			'mapped-0-a',
			'mapped-0-b',
			'unmapped'
		]);
		// Must not mutate original array
		expect(input[0].slug).toBe('unmapped');
	});
});
