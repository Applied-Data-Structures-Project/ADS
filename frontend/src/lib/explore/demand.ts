// Partner demand and seat competitiveness helpers (aggregate counts only, zero PII).

export type CompetitionLevel = 'high' | 'moderate' | 'open';

export interface PartnerDemand {
	slug: string;
	seats: number;
	seatsAssumed: boolean;
	firstChoiceDemand: number;
	totalDemand: number;
	competition: CompetitionLevel;
}

export function competitionLabel(level: CompetitionLevel): string {
	if (level === 'high') return 'High competition';
	if (level === 'moderate') return 'Moderate demand';
	return 'Open seats';
}

/** Calm semantic badge classes backed by --ds-status-* tokens (light & dark safe). */
export function competitionBadgeClass(level: CompetitionLevel): string {
	if (level === 'high') {
		return 'border border-status-critical/30 bg-status-critical/10 text-status-critical';
	}
	if (level === 'moderate') {
		return 'border border-status-warning/30 bg-status-warning/10 text-status-warning';
	}
	return 'border border-status-success/30 bg-status-success/10 text-status-success';
}

export function formatDemandSummary(d: PartnerDemand): string {
	if (d.seats <= 0) {
		return '0 seats · Closed';
	}
	const seatText = d.seats === 1 ? '1 seat' : `${d.seats} seats`;
	if (d.firstChoiceDemand > 0) {
		return `${seatText} · ${d.firstChoiceDemand} 1st-choice`;
	}
	if (d.totalDemand > 0) {
		return `${seatText} · ${d.totalDemand} total`;
	}
	return `${seatText} · Open`;
}

/** True only when all 3 preference slots are non-empty and every one is high competition. */
export function allChoicesHighCompetition(
	prefSlugs: readonly string[],
	demandBySlug: Record<string, PartnerDemand>
): boolean {
	if (prefSlugs.length !== 3) return false;
	return prefSlugs.every((raw) => {
		const slug = raw.trim();
		return slug.length > 0 && demandBySlug[slug]?.competition === 'high';
	});
}
