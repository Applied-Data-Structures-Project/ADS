import { describe, expect, it } from 'vitest';
import {
	DEFAULT_APPLICATION_FILTERS,
	buildEligibilityChecks,
	buildFacultyRecommendations,
	clampStatementScore,
	countActiveApplicationFilters,
	countWords,
	filterApplications,
	studentInitials
} from './applications.ts';
import type { AdminApplicationDetail, AdminApplicationSummary } from './types.ts';

function makeStudent(overrides: Partial<AdminApplicationSummary> = {}): AdminApplicationSummary {
	return {
		email: 'nadia.hassan@aucegypt.edu',
		firstName: 'Nadia',
		surname: 'Hassan',
		name: 'Nadia Hassan',
		aucId: '900210001',
		level: 'UG',
		standing: 'Junior',
		major: 'Computer Science',
		gpa: 3.65,
		credits: 75,
		hasCredits: true,
		majorDeclared: true,
		rhet110: true,
		rhet120: true,
		rhet1020: 'Completed',
		expectedGraduation: 'Spring 2027',
		finalSemester: false,
		academicProbation: false,
		disciplinaryProbation: false,
		englishComplete: true,
		firstSemesterNoGpa: false,
		eligibilitySaved: true,
		nationality: 'Egyptian',
		secondNationality: '',
		gender: 'Female',
		phone: '+201000000000',
		dateOfBirth: '2004-05-12',
		programType: 'Exchange',
		scholarship: '',
		accommodation: true,
		budget: 4500,
		prior: false,
		travelExperience: 'Limited',
		status: 'Verified',
		goodStanding: true,
		declaration: true,
		submittedAt: '2026-10-01',
		updatedAt: '2026-10-02',
		prefSlugs: ['aarhus', 'eth-zurich', 'tu-delft'],
		prefNames: ['Aarhus University', 'ETH Zurich', 'TU Delft'],
		uploadedDocs: ['courses', 'transcript', 'cv', 'passport'],
		letterReceivedCount: 2,
		letterPendingCount: 0,
		letterDeclinedCount: 0,
		hasStatementRating: true,
		statementRating: 8.6,
		adminNotes: '',
		isDemo: true,
		flagged: false,
		eligibilityReason: '',
		...overrides
	};
}

function makeDetail(overrides: Partial<AdminApplicationDetail> = {}): AdminApplicationDetail {
	return {
		...makeStudent(),
		guardianName: 'Tariq Hassan',
		guardianRelation: 'Father',
		guardianPhone: '+201011111111',
		guardianEmail: 'tariq@example.com',
		guardianLanguage: 'Arabic / English',
		qPreparedness: 'Prepared through core CS coursework.',
		qGoals: 'Study distributed systems abroad.',
		qAdaptability: 'Comfortable adapting to new teams.',
		qTeamwork: 'Led lab groups.',
		qReflection: 'Excited for cross-cultural exchange.',
		qFinance: 'Family savings and budget plan.',
		...overrides
	};
}

describe('filterApplications', () => {
	const cohort = [
		makeStudent({ email: 'a@aucegypt.edu', name: 'Nadia Hassan', gpa: 3.7, standing: 'Junior', status: 'Verified', prefSlugs: ['aarhus', 'epfl', 'kth'] }),
		makeStudent({
			email: 'b@aucegypt.edu',
			name: 'Omar Ali',
			aucId: '900210002',
			major: 'Economics',
			gpa: 2.55,
			standing: 'Sophomore',
			status: 'Ineligible',
			flagged: true,
			prior: true,
			hasStatementRating: false,
			statementRating: null,
			uploadedDocs: ['transcript', 'cv'],
			letterReceivedCount: 1,
			prefSlugs: ['sciences-po', 'aarhus', 'uva'],
			prefNames: ['Sciences Po', 'Aarhus University', 'UvA']
		}),
		makeStudent({
			email: 'c@aucegypt.edu',
			name: 'Salma Nour',
			aucId: '900210003',
			major: 'Architecture',
			gpa: 3.1,
			standing: 'Senior',
			status: 'Submitted',
			hasStatementRating: false,
			statementRating: null,
			uploadedDocs: ['courses', 'transcript', 'cv', 'passport'],
			letterReceivedCount: 2,
			prefSlugs: ['tu-delft', 'polimi', 'kth'],
			prefNames: ['TU Delft', 'Politecnico di Milano', 'KTH']
		})
	];

	it('returns all applicants with default filters', () => {
		expect(filterApplications(cohort, DEFAULT_APPLICATION_FILTERS)).toHaveLength(3);
	});

	it('filters eligible and flagged cohort tabs', () => {
		const eligible = filterApplications(cohort, {
			...DEFAULT_APPLICATION_FILTERS,
			studentTab: 'eligible'
		});
		expect(eligible.map((s) => s.email)).toEqual(['a@aucegypt.edu', 'c@aucegypt.edu']);

		const flagged = filterApplications(cohort, {
			...DEFAULT_APPLICATION_FILTERS,
			studentTab: 'flagged'
		});
		expect(flagged.map((s) => s.email)).toEqual(['b@aucegypt.edu']);
	});

	it('filters by GPA range, university slug, prior exchange, major, and search query', () => {
		expect(
			filterApplications(cohort, {
				...DEFAULT_APPLICATION_FILTERS,
				gpaMin: 3.0,
				gpaMax: 3.5
			}).map((s) => s.email)
		).toEqual(['c@aucegypt.edu']);

		expect(
			filterApplications(cohort, {
				...DEFAULT_APPLICATION_FILTERS,
				uniFilter: 'aarhus',
				priorFilter: 'first'
			}).map((s) => s.email)
		).toEqual(['a@aucegypt.edu']);

		expect(
			filterApplications(cohort, {
				...DEFAULT_APPLICATION_FILTERS,
				majorFilter: 'econ'
			}).map((s) => s.email)
		).toEqual(['b@aucegypt.edu']);

		expect(
			filterApplications(cohort, {
				...DEFAULT_APPLICATION_FILTERS,
				searchQuery: '900210003'
			}).map((s) => s.email)
		).toEqual(['c@aucegypt.edu']);
	});

	it('filters unrated statements and missing documents or letters', () => {
		expect(
			filterApplications(cohort, {
				...DEFAULT_APPLICATION_FILTERS,
				onlyUnrated: true
			}).map((s) => s.email)
		).toEqual(['b@aucegypt.edu', 'c@aucegypt.edu']);

		expect(
			filterApplications(cohort, {
				...DEFAULT_APPLICATION_FILTERS,
				onlyMissingDocsOrLetters: true
			}).map((s) => s.email)
		).toEqual(['b@aucegypt.edu']);
	});
});

describe('countActiveApplicationFilters', () => {
	it('returns 0 for defaults and counts each enabled filter', () => {
		expect(countActiveApplicationFilters(DEFAULT_APPLICATION_FILTERS)).toBe(0);
		expect(
			countActiveApplicationFilters({
				...DEFAULT_APPLICATION_FILTERS,
				standingFilter: 'Junior',
				gpaMin: 2.8,
				uniFilter: 'aarhus',
				priorFilter: 'first',
				majorFilter: 'CS',
				statusFilter: 'Verified',
				onlyUnrated: true,
				onlyMissingDocsOrLetters: true
			})
		).toBe(8);
	});
});

describe('studentInitials & clampStatementScore & countWords', () => {
	it('computes initials cleanly', () => {
		expect(studentInitials('Nadia Hassan')).toBe('NH');
		expect(studentInitials('Nadia Mohamed Hassan')).toBe('NH');
		expect(studentInitials('Omar')).toBe('OM');
		expect(studentInitials('   ')).toBe('ST');
	});

	it('clamps statement score to [0, 10] at 0.1 precision', () => {
		expect(clampStatementScore(-2)).toBe(0);
		expect(clampStatementScore(12.4)).toBe(10);
		expect(clampStatementScore(8.46)).toBe(8.5);
		expect(clampStatementScore(Number.NaN)).toBe(0);
	});

	it('counts words safely', () => {
		expect(countWords('')).toBe(0);
		expect(countWords('   ')).toBe(0);
		expect(countWords('Hello   world\nfrom AUC')).toBe(4);
	});
});

describe('buildEligibilityChecks', () => {
	it('marks all checks passing for an eligible student', () => {
		const checks = buildEligibilityChecks(makeDetail());
		expect(checks).toHaveLength(7);
		expect(checks.every((c) => c.state === 'pass')).toBe(true);
	});

	it('flags low GPA, probation, missing declaration, and final semester', () => {
		const checks = buildEligibilityChecks(
			makeDetail({
				gpa: 2.4,
				majorDeclared: false,
				englishComplete: false,
				academicProbation: true,
				disciplinaryProbation: true,
				finalSemester: true,
				declaration: false
			})
		);
		expect(checks[0].state).toBe('fail');
		expect(checks[1].state).toBe('warn');
		expect(checks[2].state).toBe('warn');
		expect(checks[3].state).toBe('fail');
		expect(checks[4].state).toBe('fail');
		expect(checks[5].state).toBe('warn');
		expect(checks[6].state).toBe('warn');
	});

	it('treats first-semester zero GPA as neutral', () => {
		const checks = buildEligibilityChecks(makeDetail({ firstSemesterNoGpa: true, gpa: 0 }));
		expect(checks[0].state).toBe('neutral');
	});
});

describe('buildFacultyRecommendations', () => {
	it('builds exact counts matching received, pending, and declined letters', () => {
		const recs = buildFacultyRecommendations({
			email: 'salma.hassan@aucegypt.edu',
			major: 'CSCE',
			letterReceivedCount: 1,
			letterPendingCount: 1,
			letterDeclinedCount: 1
		});
		expect(recs).toHaveLength(3);
		expect(recs.map((r) => r.status)).toEqual(['Received', 'Pending', 'Declined']);
		expect(recs.every((r) => r.department === 'Computer Science & Engineering')).toBe(true);
		expect(new Set(recs.map((r) => r.name)).size).toBe(3);
	});

	it('returns deterministic names for the same student email', () => {
		const input = {
			email: 'omar.farouk@aucegypt.edu',
			major: 'ECON',
			letterReceivedCount: 2,
			letterPendingCount: 0,
			letterDeclinedCount: 0
		};
		expect(buildFacultyRecommendations(input)).toEqual(buildFacultyRecommendations(input));
	});

	it('falls back to 2 pending placeholders when all counts are zero', () => {
		const recs = buildFacultyRecommendations({
			email: 'new.student@aucegypt.edu',
			major: 'Mechanical Engineering',
			letterReceivedCount: 0,
			letterPendingCount: 0,
			letterDeclinedCount: 0
		});
		expect(recs).toHaveLength(2);
		expect(recs.map((r) => r.status)).toEqual(['Pending', 'Pending']);
		expect(recs[0].department).toBe('Mechanical Engineering');
	});
});
