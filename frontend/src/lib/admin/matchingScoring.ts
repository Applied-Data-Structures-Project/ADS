import type {
	AdminApplicationSummary,
	AdminPlacementRow,
	AdminRunDiff,
	AllocationStrategy,
	WeightConfig
} from './types.ts';

export type PolicyPresetKey = 'balanced' | 'choice' | 'merit' | 'equity';

export interface PolicyPreset {
	key: PolicyPresetKey;
	name: string;
	pref: number;
	gpa: number;
	llm: number;
	equity: number;
}

export const POLICY_PRESETS: readonly PolicyPreset[] = [
	{ key: 'balanced', name: 'Balanced', pref: 0.65, gpa: 0.45, llm: 0.35, equity: 0.2 },
	{ key: 'choice', name: 'Choice-First', pref: 1.0, gpa: 0.3, llm: 0.25, equity: 0.15 },
	{ key: 'merit', name: 'Academic Merit', pref: 0.4, gpa: 1.0, llm: 0.4, equity: 0.1 },
	{ key: 'equity', name: 'First-Time Equity', pref: 0.5, gpa: 0.35, llm: 0.25, equity: 0.9 }
];

export const ALLOCATION_OBJECTIVES: readonly {
	value: AllocationStrategy;
	label: string;
	description: string;
}[] = [
	{
		value: 'best_fit',
		label: 'Maximize Placed + Best Fit (Recommended)',
		description: 'Fills as many partner seats as possible first, then maximizes student fit among ties.'
	},
	{
		value: 'highest_score',
		label: 'Highest Average Fit Score',
		description: 'Maximizes average student-partner fit score even if total seats placed drops slightly.'
	},
	{
		value: 'most_placed',
		label: 'Maximum Total Placements',
		description: 'Treats every eligible preference edge equally to maximize total students abroad.'
	},
	{
		value: 'shortlists',
		label: 'Partner Candidate Shortlists',
		description: 'Ranks eligible applicants per partner university independently without locking global seats.'
	}
];

export interface NormalizedShares {
	prefPct: number;
	gpaPct: number;
	stmtPct: number;
	equityPct: number;
}

/** Converts raw slider weights into whole-number percentages summing to 100. */
export function computeNormalizedShares(weights: Pick<WeightConfig, 'pref' | 'gpa' | 'llm' | 'equity'>): NormalizedShares {
	const raw = [
		Math.max(0, weights.pref),
		Math.max(0, weights.gpa),
		Math.max(0, weights.llm),
		Math.max(0, weights.equity)
	];
	const sum = raw.reduce((acc, v) => acc + v, 0);
	if (sum <= 0.0001) {
		return { prefPct: 25, gpaPct: 25, stmtPct: 25, equityPct: 25 };
	}

	const exact = raw.map((v) => (v / sum) * 100);
	const floors = exact.map((v) => Math.floor(v));
	let remainder = 100 - floors.reduce((acc, v) => acc + v, 0);

	// Largest-remainder distribution keeps total strictly equal to 100.
	const order = exact
		.map((val, idx) => ({ idx, frac: val - floors[idx] }))
		.sort((a, b) => b.frac - a.frac);
	for (let i = 0; i < remainder; i++) {
		floors[order[i % 4].idx]++;
	}

	return {
		prefPct: floors[0],
		gpaPct: floors[1],
		stmtPct: floors[2],
		equityPct: floors[3]
	};
}

export interface ScoreBreakdown {
	cPref: number;
	cGpa: number;
	cStmt: number;
	cEq: number;
	computedTotal: number;
	pctPref: number;
	pctGpa: number;
	pctStmt: number;
	pctEq: number;
	gpa: number;
	statementRating: number | null;
	prior: boolean;
	hasAppData: boolean;
}

/**
 * Mirrors C++ `AdminFitScorer` factor math client-side using loaded cohort &
 * simulation payloads so coordinators can inspect why each placement scored as it did.
 */
export function computeScoreBreakdown(
	placement: AdminPlacementRow,
	app: AdminApplicationSummary | undefined,
	weights: Pick<WeightConfig, 'pref' | 'gpa' | 'llm' | 'equity'>
): ScoreBreakdown {
	const fPref =
		placement.prefRank === 1
			? 1.0
			: placement.prefRank === 2
				? 0.7
				: placement.prefRank === 3
					? 0.4
					: 0.1;
	const gpa = app ? app.gpa : placement.studentGpa;
	const fGpa = Math.max(0, Math.min(1, (gpa - 2.8) / (4.0 - 2.8)));
	const statementRating = app ? app.statementRating : null;
	const fStmt =
		statementRating !== null ? Math.max(0, Math.min(1, statementRating / 10)) : 0;
	const prior = app ? app.prior : false;
	const fEq = app ? (prior ? 0 : 1) : 0;

	const sumW = Math.max(0.0001, weights.pref + weights.gpa + weights.llm + weights.equity);
	const cPref = (weights.pref * fPref) / sumW;
	const cGpa = (weights.gpa * fGpa) / sumW;
	const cStmt = (weights.llm * fStmt) / sumW;
	const cEq = (weights.equity * fEq) / sumW;
	const computedTotal = cPref + cGpa + cStmt + cEq;

	const shares = computeNormalizedShares({
		pref: cPref,
		gpa: cGpa,
		llm: cStmt,
		equity: cEq
	});

	return {
		cPref,
		cGpa,
		cStmt,
		cEq,
		computedTotal,
		pctPref: computedTotal > 0.0001 ? shares.prefPct : 25,
		pctGpa: computedTotal > 0.0001 ? shares.gpaPct : 25,
		pctStmt: computedTotal > 0.0001 ? shares.stmtPct : 25,
		pctEq: computedTotal > 0.0001 ? shares.equityPct : 25,
		gpa,
		statementRating,
		prior,
		hasAppData: Boolean(app)
	};
}

export function detectActivePreset(
	weights: Pick<WeightConfig, 'pref' | 'gpa' | 'llm' | 'equity'>
): PolicyPresetKey | 'custom' {
	for (const p of POLICY_PRESETS) {
		if (
			Math.abs(weights.pref - p.pref) < 0.001 &&
			Math.abs(weights.gpa - p.gpa) < 0.001 &&
			Math.abs(weights.llm - p.llm) < 0.001 &&
			Math.abs(weights.equity - p.equity) < 0.001
		) {
			return p.key;
		}
	}
	return 'custom';
}

export function weightsDiffer(a: WeightConfig, b: WeightConfig): boolean {
	return (
		Math.abs(a.pref - b.pref) > 0.001 ||
		Math.abs(a.gpa - b.gpa) > 0.001 ||
		Math.abs(a.llm - b.llm) > 0.001 ||
		Math.abs(a.equity - b.equity) > 0.001 ||
		a.allowUnranked !== b.allowUnranked ||
		a.mode !== b.mode
	);
}

export interface StudentDiffBadge {
	type: 'gained' | 'shifted' | 'lost';
	label: string;
}

export function buildBaselineDiffMap(diff: AdminRunDiff | undefined): Map<string, StudentDiffBadge> {
	const map = new Map<string, StudentDiffBadge>();
	if (!diff || !diff.hasBaseline) return map;

	for (const c of diff.changes) {
		if (c.changeType === 'gained') {
			map.set(c.studentEmail, { type: 'gained', label: 'Gained seat' });
		} else if (c.changeType === 'shifted') {
			const fromLabel = c.fromUniName || c.fromUniSlug || 'prior host';
			map.set(c.studentEmail, { type: 'shifted', label: `From ${fromLabel}` });
		} else if (c.changeType === 'lost') {
			const fromLabel = c.fromUniName || c.fromUniSlug || 'prior host';
			map.set(c.studentEmail, { type: 'lost', label: `Was at ${fromLabel}` });
		}
	}
	return map;
}
