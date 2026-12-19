import { describe, expect, it } from 'vitest';
import {
	allChoicesHighCompetition,
	competitionBadgeClass,
	competitionLabel,
	formatDemandSummary,
	type PartnerDemand
} from './demand.ts';

function makeDemand(overrides: Partial<PartnerDemand> = {}): PartnerDemand {
	return {
		slug: 'aarhus-university',
		seats: 2,
		seatsAssumed: true,
		firstChoiceDemand: 0,
		totalDemand: 0,
		competition: 'open',
		...overrides
	};
}

describe('competitionLabel', () => {
	it('maps every competition tier to human-readable copy', () => {
		expect(competitionLabel('high')).toBe('High competition');
		expect(competitionLabel('moderate')).toBe('Moderate demand');
		expect(competitionLabel('open')).toBe('Open seats');
	});
});

describe('competitionBadgeClass', () => {
	it('returns distinct semantic token classes for each tier', () => {
		const high = competitionBadgeClass('high');
		const moderate = competitionBadgeClass('moderate');
		const open = competitionBadgeClass('open');

		expect(high).toContain('status-critical');
		expect(moderate).toContain('status-warning');
		expect(open).toContain('status-success');
		expect(new Set([high, moderate, open]).size).toBe(3);
	});
});

describe('formatDemandSummary', () => {
	it('formats plural seats with open state when first-choice demand is zero', () => {
		expect(formatDemandSummary(makeDemand({ seats: 2, firstChoiceDemand: 0 }))).toBe(
			'2 seats · Open'
		);
	});

	it('formats singular seat cleanly', () => {
		expect(formatDemandSummary(makeDemand({ seats: 1, firstChoiceDemand: 0 }))).toBe(
			'1 seat · Open'
		);
		expect(formatDemandSummary(makeDemand({ seats: 1, firstChoiceDemand: 3 }))).toBe(
			'1 seat · 3 1st-choice'
		);
	});

	it('formats zero seats as closed regardless of demand', () => {
		expect(
			formatDemandSummary(makeDemand({ seats: 0, firstChoiceDemand: 0, totalDemand: 0, competition: 'high' }))
		).toBe('0 seats · Closed');
		expect(
			formatDemandSummary(makeDemand({ seats: 0, firstChoiceDemand: 2, totalDemand: 4, competition: 'high' }))
		).toBe('0 seats · Closed');
		expect(
			formatDemandSummary(makeDemand({ seats: -1, firstChoiceDemand: 0, totalDemand: 0, competition: 'high' }))
		).toBe('0 seats · Closed');
	});

	it('formats total demand when first-choice demand is zero', () => {
		expect(
			formatDemandSummary(
				makeDemand({ seats: 2, firstChoiceDemand: 0, totalDemand: 6, competition: 'high' })
			)
		).toBe('2 seats · 6 total');
		expect(
			formatDemandSummary(
				makeDemand({ seats: 1, firstChoiceDemand: 0, totalDemand: 2, competition: 'moderate' })
			)
		).toBe('1 seat · 2 total');
	});

	it('formats plural seats with first-choice demand', () => {
		expect(
			formatDemandSummary(makeDemand({ seats: 2, firstChoiceDemand: 5, competition: 'high' }))
		).toBe('2 seats · 5 1st-choice');
	});
});

describe('allChoicesHighCompetition', () => {
	const demandMap: Record<string, PartnerDemand> = {
		'uni-high-1': makeDemand({ slug: 'uni-high-1', competition: 'high' }),
		'uni-high-2': makeDemand({ slug: 'uni-high-2', competition: 'high' }),
		'uni-high-3': makeDemand({ slug: 'uni-high-3', competition: 'high' }),
		'uni-mod': makeDemand({ slug: 'uni-mod', competition: 'moderate' }),
		'uni-open': makeDemand({ slug: 'uni-open', competition: 'open' })
	};

	it('returns true when all 3 preference slots are high competition', () => {
		expect(allChoicesHighCompetition(['uni-high-1', 'uni-high-2', 'uni-high-3'], demandMap)).toBe(
			true
		);
	});

	it('returns false when any slot is empty or whitespace', () => {
		expect(allChoicesHighCompetition(['uni-high-1', 'uni-high-2', ''], demandMap)).toBe(false);
		expect(allChoicesHighCompetition(['uni-high-1', '   ', 'uni-high-3'], demandMap)).toBe(false);
	});

	it('returns false when fewer or more than 3 slots are provided', () => {
		expect(allChoicesHighCompetition([], demandMap)).toBe(false);
		expect(allChoicesHighCompetition(['uni-high-1', 'uni-high-2'], demandMap)).toBe(false);
		expect(
			allChoicesHighCompetition(['uni-high-1', 'uni-high-2', 'uni-high-3', 'uni-open'], demandMap)
		).toBe(false);
	});

	it('returns false when any choice is moderate, open, or missing demand data', () => {
		expect(allChoicesHighCompetition(['uni-high-1', 'uni-high-2', 'uni-mod'], demandMap)).toBe(
			false
		);
		expect(allChoicesHighCompetition(['uni-high-1', 'uni-high-2', 'uni-open'], demandMap)).toBe(
			false
		);
		expect(allChoicesHighCompetition(['uni-high-1', 'uni-high-2', 'unknown-uni'], demandMap)).toBe(
			false
		);
	});
});
