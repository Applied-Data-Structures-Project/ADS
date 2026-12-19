import type {
	AdminRunDiffStudent,
	AdminSavedRunSummary,
	WeightConfig
} from './types.ts';

export type SavedRunStatusTab = 'all' | 'Published' | 'Draft' | 'Archived';
export type DiffChangeFilter = 'all' | 'shifted' | 'gained' | 'lost';

export interface ScoringDistributionPct {
	pref: number;
	gpa: number;
	stmt: number;
	eq: number;
}

export interface SavedRunsStats {
	total: number;
	published: number;
	drafts: number;
	archived: number;
	bestFirstChoicePct: number | null;
}

export function normalizeScoringDistribution(weights: WeightConfig): ScoringDistributionPct {
	const raw = [
		Math.max(0, Number.isFinite(weights.pref) ? weights.pref : 0),
		Math.max(0, Number.isFinite(weights.gpa) ? weights.gpa : 0),
		Math.max(0, Number.isFinite(weights.llm) ? weights.llm : 0),
		Math.max(0, Number.isFinite(weights.equity) ? weights.equity : 0)
	];
	const total = raw.reduce((acc, v) => acc + v, 0);

	if (total <= 0) {
		return { pref: 25, gpa: 25, stmt: 25, eq: 25 };
	}

	// Largest-remainder rounding keeps zero weights at 0% and total strictly equal to 100%.
	const exact = raw.map((v) => (v / total) * 100);
	const floors = exact.map((v) => Math.floor(v));
	const remainder = 100 - floors.reduce((acc, v) => acc + v, 0);
	const order = exact
		.map((val, idx) => ({ idx, frac: val - floors[idx], nonzero: raw[idx] > 0 }))
		.sort((a, b) => Number(b.nonzero) - Number(a.nonzero) || b.frac - a.frac);
	for (let i = 0; i < remainder; i++) {
		floors[order[i % 4].idx]++;
	}
	return { pref: floors[0], gpa: floors[1], stmt: floors[2], eq: floors[3] };
}

export function computeSavedRunsStats(runs: AdminSavedRunSummary[]): SavedRunsStats {
	let published = 0;
	let drafts = 0;
	let archived = 0;
	let bestFirstChoicePct: number | null = null;

	for (const run of runs) {
		if (run.status === 'Published') published++;
		else if (run.status === 'Draft') drafts++;
		else archived++;

		if (bestFirstChoicePct === null || run.firstChoicePct > bestFirstChoicePct) {
			bestFirstChoicePct = run.firstChoicePct;
		}
	}

	return {
		total: runs.length,
		published,
		drafts,
		archived,
		bestFirstChoicePct
	};
}

export function filterSavedRuns(
	runs: AdminSavedRunSummary[],
	opts: {
		statusTab: SavedRunStatusTab;
		cycleFilter: string;
		searchQuery: string;
	}
): AdminSavedRunSummary[] {
	const q = opts.searchQuery.trim().toLowerCase();
	return runs.filter((run) => {
		if (opts.statusTab !== 'all' && run.status !== opts.statusTab) return false;
		if (opts.cycleFilter !== 'all' && run.cycle !== opts.cycleFilter) return false;
		if (
			q &&
			!(
				run.runCode.toLowerCase().includes(q) ||
				run.title.toLowerCase().includes(q) ||
				run.createdBy.toLowerCase().includes(q) ||
				run.cycle.toLowerCase().includes(q)
			)
		) {
			return false;
		}
		return true;
	});
}

export function filterDiffChanges(
	changes: AdminRunDiffStudent[],
	opts: {
		changeFilter: DiffChangeFilter;
		searchQuery: string;
	}
): AdminRunDiffStudent[] {
	const q = opts.searchQuery.trim().toLowerCase();
	return changes.filter((c) => {
		if (opts.changeFilter !== 'all' && c.changeType !== opts.changeFilter) return false;
		if (
			q &&
			!(
				c.studentName.toLowerCase().includes(q) ||
				c.studentEmail.toLowerCase().includes(q) ||
				c.fromUniName.toLowerCase().includes(q) ||
				c.toUniName.toLowerCase().includes(q)
			)
		) {
			return false;
		}
		return true;
	});
}

export function runStatusDotClass(status: AdminSavedRunSummary['status']): string {
	switch (status) {
		case 'Published':
			return 'app-status-dot-verified';
		case 'Draft':
			return 'app-status-dot-review';
		case 'Archived':
		default:
			return 'app-status-dot-draft';
	}
}

export function diffChangeDotClass(changeType: string): string {
	switch (changeType) {
		case 'gained':
			return 'app-status-dot-verified';
		case 'shifted':
			return 'app-status-dot-review';
		case 'lost':
			return 'app-status-dot-ineligible';
		default:
			return 'app-status-dot-draft';
	}
}

export function diffChangeLabel(changeType: string): string {
	switch (changeType) {
		case 'gained':
			return 'Gained Seat';
		case 'shifted':
			return 'Shifted';
		case 'lost':
			return 'Lost Seat';
		default:
			return changeType;
	}
}
