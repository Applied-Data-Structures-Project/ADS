import { describe, expect, it } from 'vitest';
import {
	buildBaselineDiffMap,
	computeNormalizedShares,
	computeScoreBreakdown,
	detectActivePreset,
	POLICY_PRESETS,
	weightsDiffer
} from './matchingScoring.ts';
import { DEFAULT_WEIGHT_CONFIG, type AdminApplicationSummary, type AdminPlacementRow } from './types.ts';

describe('matchingScoring', () => {
	it('computes normalized shares summing to 100 and handles all-zero fallback', () => {
		const balanced = computeNormalizedShares(DEFAULT_WEIGHT_CONFIG);
		expect(balanced.prefPct + balanced.gpaPct + balanced.stmtPct + balanced.equityPct).toBe(100);
		expect(balanced.prefPct).toBe(40);
		expect(balanced.gpaPct).toBe(27);
		expect(balanced.stmtPct).toBe(21);
		expect(balanced.equityPct).toBe(12);

		const zeroed = computeNormalizedShares({ pref: 0, gpa: 0, llm: 0, equity: 0 });
		expect(zeroed).toEqual({ prefPct: 25, gpaPct: 25, stmtPct: 25, equityPct: 25 });
	});

	it('detects matching policy presets and custom configurations', () => {
		expect(detectActivePreset(DEFAULT_WEIGHT_CONFIG)).toBe('balanced');
		expect(detectActivePreset(POLICY_PRESETS[3])).toBe('equity');
		expect(detectActivePreset({ pref: 0.9, gpa: 0.2, llm: 0.1, equity: 0.1 })).toBe('custom');
	});

	it('detects staged weight differences across sliders, fallback, and mode', () => {
		const a = { ...DEFAULT_WEIGHT_CONFIG };
		const b = { ...DEFAULT_WEIGHT_CONFIG };
		expect(weightsDiffer(a, b)).toBe(false);
		expect(weightsDiffer(a, { ...b, equity: 0.9 })).toBe(true);
		expect(weightsDiffer(a, { ...b, allowUnranked: true })).toBe(true);
		expect(weightsDiffer(a, { ...b, mode: 'highest_score' })).toBe(true);
	});

	it('computes client-joined 4-factor score breakdown matching AdminFitScorer formula', () => {
		const placement: AdminPlacementRow = {
			studentEmail: 'nour@aucegypt.edu',
			studentName: 'Nour Hassan',
			studentAucId: '900214812',
			studentMajor: 'Computer Science',
			studentGpa: 3.4,
			universitySlug: 'tum',
			universityName: 'TU Munich',
			seatLabel: 'tum#1',
			prefRank: 1,
			rankLabel: '1st Choice',
			weight: 0.72
		};
		const app = {
			gpa: 3.4, // fGpa = (3.4 - 2.8) / 1.2 = 0.5
			statementRating: 8, // fStmt = 0.8
			prior: false // fEq = 1.0
		} as AdminApplicationSummary;

		const breakdown = computeScoreBreakdown(placement, app, {
			pref: 0.5,
			gpa: 0.2,
			llm: 0.2,
			equity: 0.1
		});
		expect(breakdown.cPref).toBeCloseTo(0.5, 5);
		expect(breakdown.cGpa).toBeCloseTo(0.1, 5);
		expect(breakdown.cStmt).toBeCloseTo(0.16, 5);
		expect(breakdown.cEq).toBeCloseTo(0.1, 5);
		expect(breakdown.computedTotal).toBeCloseTo(0.86, 5);
		expect(breakdown.pctPref + breakdown.pctGpa + breakdown.pctStmt + breakdown.pctEq).toBe(100);
	});

	it('builds student baseline diff map from AdminRunDiff changes', () => {
		const map = buildBaselineDiffMap({
			hasBaseline: true,
			baselineRunId: 3,
			baselineRunCode: 'RUN-03',
			baselineTitle: 'Balanced',
			placedDelta: 1,
			firstChoiceDelta: 0,
			gainedCount: 1,
			lostCount: 1,
			shiftedCount: 1,
			changes: [
				{
					studentEmail: 'a@aucegypt.edu',
					studentName: 'A',
					changeType: 'gained',
					fromUniSlug: '',
					fromUniName: '',
					toUniSlug: 'tum',
					toUniName: 'TU Munich',
					scoreDelta: 0.8
				},
				{
					studentEmail: 'b@aucegypt.edu',
					studentName: 'B',
					changeType: 'shifted',
					fromUniSlug: 'lund',
					fromUniName: 'Lund',
					toUniSlug: 'tum',
					toUniName: 'TU Munich',
					scoreDelta: 0.05
				},
				{
					studentEmail: 'c@aucegypt.edu',
					studentName: 'C',
					changeType: 'lost',
					fromUniSlug: 'bu',
					fromUniName: 'Boston Univ.',
					toUniSlug: '',
					toUniName: '',
					scoreDelta: -0.7
				}
			]
		});

		expect(map.get('a@aucegypt.edu')).toEqual({ type: 'gained', label: 'Gained seat' });
		expect(map.get('b@aucegypt.edu')).toEqual({ type: 'shifted', label: 'From Lund' });
		expect(map.get('c@aucegypt.edu')).toEqual({ type: 'lost', label: 'Was at Boston Univ.' });
	});
});
