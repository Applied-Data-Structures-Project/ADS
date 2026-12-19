import { describe, expect, it } from 'vitest';
import {
	computeSavedRunsStats,
	diffChangeDotClass,
	diffChangeLabel,
	filterDiffChanges,
	filterSavedRuns,
	normalizeScoringDistribution,
	runStatusDotClass
} from './savedRuns.ts';
import type { AdminRunDiffStudent, AdminSavedRunSummary } from './types.ts';

function makeRun(overrides: Partial<AdminSavedRunSummary> = {}): AdminSavedRunSummary {
	return {
		id: 1,
		runCode: 'RUN-2026-06',
		cycle: '2026–27 · Fall Term',
		title: 'Fall Final — Equity Balanced',
		mode: 'best_fit',
		allowUnranked: false,
		weights: {
			pref: 0.65,
			gpa: 0.45,
			llm: 0.35,
			equity: 0.2,
			allowUnranked: false,
			mode: 'best_fit'
		},
		defaultSeats: 2,
		status: 'Published',
		placed: 312,
		eligibleCount: 340,
		hkMax: 315,
		firstChoiceCount: 231,
		secondChoiceCount: 55,
		thirdChoiceCount: 26,
		unrankedCount: 0,
		firstChoicePct: 74.2,
		avgScore: 0.892,
		createdBy: 'N. Abdelaziz',
		createdAt: '2026-12-18',
		...overrides
	};
}

describe('normalizeScoringDistribution', () => {
	it('normalizes positive weights to percentages summing to 100', () => {
		const res = normalizeScoringDistribution({
			pref: 0.65,
			gpa: 0.45,
			llm: 0.35,
			equity: 0.2,
			allowUnranked: false,
			mode: 'best_fit'
		});
		expect(res.pref).toBe(40);
		expect(res.gpa).toBe(27);
		expect(res.stmt).toBe(21);
		expect(res.eq).toBe(12);
		expect(res.pref + res.gpa + res.stmt + res.eq).toBe(100);
	});

	it('keeps zero-weight factors at 0% and sums strictly to 100', () => {
		const res = normalizeScoringDistribution({
			pref: 1,
			gpa: 1,
			llm: 1,
			equity: 0,
			allowUnranked: false,
			mode: 'best_fit'
		});
		expect(res.eq).toBe(0);
		expect(res.pref + res.gpa + res.stmt + res.eq).toBe(100);
	});

	it('returns even 25% splits when all weights are zero', () => {
		const res = normalizeScoringDistribution({
			pref: 0,
			gpa: 0,
			llm: 0,
			equity: 0,
			allowUnranked: false,
			mode: 'best_fit'
		});
		expect(res).toEqual({ pref: 25, gpa: 25, stmt: 25, eq: 25 });
	});
});

describe('computeSavedRunsStats', () => {
	it('handles empty list gracefully', () => {
		expect(computeSavedRunsStats([])).toEqual({
			total: 0,
			published: 0,
			drafts: 0,
			archived: 0,
			bestFirstChoicePct: null
		});
	});

	it('counts statuses and finds best 1st choice rate', () => {
		const stats = computeSavedRunsStats([
			makeRun({ id: 1, status: 'Published', firstChoicePct: 74.2 }),
			makeRun({ id: 2, status: 'Draft', firstChoicePct: 78.6 }),
			makeRun({ id: 3, status: 'Archived', firstChoicePct: 65.1 })
		]);
		expect(stats).toEqual({
			total: 3,
			published: 1,
			drafts: 1,
			archived: 1,
			bestFirstChoicePct: 78.6
		});
	});
});

describe('filterSavedRuns', () => {
	const runs = [
		makeRun({ id: 1, runCode: 'RUN-2026-06', status: 'Published', cycle: '2026–27 · Fall Term', title: 'Equity Balanced', createdBy: 'N. Abdelaziz' }),
		makeRun({ id: 2, runCode: 'RUN-2026-05', status: 'Draft', cycle: '2026–27 · Fall Term', title: 'Academic Merit', createdBy: 'K. Mansour' }),
		makeRun({ id: 3, runCode: 'RUN-2026-02', status: 'Archived', cycle: '2026–27 · Spring Term', title: 'Holistic Review', createdBy: 'S. Farouk' })
	];

	it('filters by status tab, cycle, and search query', () => {
		expect(
			filterSavedRuns(runs, { statusTab: 'Draft', cycleFilter: 'all', searchQuery: '' }).map((r) => r.id)
		).toEqual([2]);

		expect(
			filterSavedRuns(runs, { statusTab: 'all', cycleFilter: '2026–27 · Spring Term', searchQuery: '' }).map((r) => r.id)
		).toEqual([3]);

		expect(
			filterSavedRuns(runs, { statusTab: 'all', cycleFilter: 'all', searchQuery: 'mansour' }).map((r) => r.id)
		).toEqual([2]);
	});
});

describe('filterDiffChanges & helpers', () => {
	const changes: AdminRunDiffStudent[] = [
		{ studentEmail: 'salma@aucegypt.edu', studentName: 'Salma Hassan', changeType: 'shifted', fromUniSlug: 'tum', fromUniName: 'TU Munich', toUniSlug: 'aarhus', toUniName: 'Aarhus University', scoreDelta: 0.04 },
		{ studentEmail: 'omar@aucegypt.edu', studentName: 'Omar Farouk', changeType: 'gained', fromUniSlug: '', fromUniName: '', toUniSlug: 'bocconi', toUniName: 'Bocconi University', scoreDelta: 0.81 },
		{ studentEmail: 'ziad@aucegypt.edu', studentName: 'Ziad Mahmoud', changeType: 'lost', fromUniSlug: 'kul', fromUniName: 'KU Leuven', toUniSlug: '', toUniName: '', scoreDelta: -0.74 }
	];

	it('filters diff rows by change type and search query', () => {
		expect(filterDiffChanges(changes, { changeFilter: 'shifted', searchQuery: '' })).toHaveLength(1);
		expect(filterDiffChanges(changes, { changeFilter: 'all', searchQuery: 'bocconi' }).map((c) => c.studentName)).toEqual(['Omar Farouk']);
	});

	it('returns expected status dot classes and labels', () => {
		expect(runStatusDotClass('Published')).toBe('app-status-dot-verified');
		expect(runStatusDotClass('Draft')).toBe('app-status-dot-review');
		expect(runStatusDotClass('Archived')).toBe('app-status-dot-draft');

		expect(diffChangeDotClass('gained')).toBe('app-status-dot-verified');
		expect(diffChangeDotClass('shifted')).toBe('app-status-dot-review');
		expect(diffChangeDotClass('lost')).toBe('app-status-dot-ineligible');

		expect(diffChangeLabel('gained')).toBe('Gained Seat');
		expect(diffChangeLabel('shifted')).toBe('Shifted');
		expect(diffChangeLabel('lost')).toBe('Lost Seat');
	});
});
