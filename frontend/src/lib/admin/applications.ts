import type {
	AdminApplicationDetail,
	AdminApplicationSummary,
	AuditStatus
} from './types.ts';

export type StudentCohortTab = 'all' | 'eligible' | 'flagged';

export interface ApplicationFilterState {
	studentTab: StudentCohortTab;
	searchQuery: string;
	standingFilter: string;
	gpaMin: number;
	gpaMax: number;
	uniFilter: string;
	priorFilter: 'all' | 'first' | 'prior';
	majorFilter: string;
	statusFilter: string;
	onlyUnrated: boolean;
	onlyMissingDocsOrLetters: boolean;
}

export const DEFAULT_APPLICATION_FILTERS: ApplicationFilterState = {
	studentTab: 'all',
	searchQuery: '',
	standingFilter: 'all',
	gpaMin: 0,
	gpaMax: 4,
	uniFilter: 'all',
	priorFilter: 'all',
	majorFilter: '',
	statusFilter: 'all',
	onlyUnrated: false,
	onlyMissingDocsOrLetters: false
};

export const REQUIRED_DOC_ITEMS: ReadonlyArray<{ key: string; label: string }> = [
	{ key: 'courses', label: 'Proposed Courses / Study Plan' },
	{ key: 'transcript', label: 'AUC Unofficial Transcript' },
	{ key: 'cv', label: 'Curriculum Vitae (CV)' },
	{ key: 'passport', label: 'Passport Bio Page' }
];

const REQUIRED_DOC_KEYS = REQUIRED_DOC_ITEMS.map((item) => item.key);

export interface EligibilityCheckItem {
	label: string;
	detail: string;
	state: 'pass' | 'warn' | 'fail' | 'neutral';
}

export function statusDotClass(status: AuditStatus): string {
	switch (status) {
		case 'Verified':
			return 'app-status-dot-verified';
		case 'In Review':
			return 'app-status-dot-review';
		case 'Submitted':
			return 'app-status-dot-submitted';
		case 'Ineligible':
			return 'app-status-dot-ineligible';
		case 'Draft':
		default:
			return 'app-status-dot-draft';
	}
}

export function filterApplications(
	applications: AdminApplicationSummary[],
	f: ApplicationFilterState
): AdminApplicationSummary[] {
	const q = f.searchQuery.trim().toLowerCase();
	const maj = f.majorFilter.trim().toLowerCase();
	const minG = Number.isFinite(f.gpaMin) ? f.gpaMin : 0;
	const maxG = Number.isFinite(f.gpaMax) ? f.gpaMax : 4;

	return applications.filter((s) => {
		const minGpa = s.level === 'GR' ? 3.2 : 2.8;
		if (
			f.studentTab === 'eligible' &&
			(s.status === 'Ineligible' ||
				s.status === 'Draft' ||
				Boolean(s.eligibilityReason) ||
				s.gpa < minGpa)
		) {
			return false;
		}
		if (f.studentTab === 'flagged' && !s.flagged) return false;
		if (f.standingFilter !== 'all' && s.standing !== f.standingFilter) return false;
		if (s.gpa < minG || s.gpa > maxG) return false;
		if (f.uniFilter !== 'all' && !s.prefSlugs.includes(f.uniFilter)) return false;
		if (f.priorFilter === 'first' && s.prior) return false;
		if (f.priorFilter === 'prior' && !s.prior) return false;
		if (maj && !s.major.toLowerCase().includes(maj)) return false;
		if (f.statusFilter !== 'all' && s.status !== f.statusFilter) return false;
		if (f.onlyUnrated && s.hasStatementRating && s.statementRating !== null) return false;
		if (f.onlyMissingDocsOrLetters) {
			const missingDoc = REQUIRED_DOC_KEYS.some((key) => !s.uploadedDocs.includes(key));
			const missingLetter = s.letterReceivedCount < 2;
			if (!missingDoc && !missingLetter) return false;
		}
		if (
			q &&
			!(
				s.name.toLowerCase().includes(q) ||
				s.email.toLowerCase().includes(q) ||
				s.aucId.toLowerCase().includes(q) ||
				s.major.toLowerCase().includes(q) ||
				s.prefNames.join(' ').toLowerCase().includes(q)
			)
		) {
			return false;
		}
		return true;
	});
}

export function countActiveApplicationFilters(f: ApplicationFilterState): number {
	let count = 0;
	if (f.standingFilter !== 'all') count++;
	if (f.gpaMin > 0 || f.gpaMax < 4) count++;
	if (f.uniFilter !== 'all') count++;
	if (f.priorFilter !== 'all') count++;
	if (f.majorFilter.trim() !== '') count++;
	if (f.statusFilter !== 'all') count++;
	if (f.onlyUnrated) count++;
	if (f.onlyMissingDocsOrLetters) count++;
	return count;
}

export function studentInitials(name: string): string {
	const parts = name
		.trim()
		.split(/\s+/)
		.filter(Boolean);
	if (parts.length === 0) return 'ST';
	if (parts.length === 1) return parts[0].slice(0, 2).toUpperCase();
	return (parts[0][0] + parts[parts.length - 1][0]).toUpperCase();
}

export function clampStatementScore(value: number): number {
	if (!Number.isFinite(value)) return 0;
	const clamped = Math.min(10, Math.max(0, value));
	return Math.round(clamped * 10) / 10;
}

export function buildEligibilityChecks(student: AdminApplicationDetail): EligibilityCheckItem[] {
	const minGpa = student.level === 'GR' ? 3.2 : 2.8;
	const minGpaLabel = minGpa.toFixed(2);
	const gpaCheck: EligibilityCheckItem =
		student.firstSemesterNoGpa && student.gpa === 0
			? {
					label: `Cumulative GPA (≥ ${minGpaLabel})`,
					detail: 'First semester · no GPA yet',
					state: 'neutral'
				}
			: student.gpa >= minGpa
				? {
						label: `Cumulative GPA (≥ ${minGpaLabel})`,
						detail: `${student.gpa.toFixed(2)} · Meets minimum`,
						state: 'pass'
					}
				: {
						label: `Cumulative GPA (≥ ${minGpaLabel})`,
						detail: `${student.gpa.toFixed(2)} · Below ${minGpaLabel} minimum`,
						state: 'fail'
					};

	const rhetParts: string[] = [];
	if (student.rhet1020) rhetParts.push(`RHET 1020: ${student.rhet1020}`);
	if (student.rhet110) rhetParts.push('RHET 110');
	if (student.rhet120) rhetParts.push('RHET 120');
	const rhetSuffix = rhetParts.length > 0 ? ` (${rhetParts.join(', ')})` : '';

	return [
		gpaCheck,
		{
			label: 'Major Declared',
			detail: student.majorDeclared
				? `Declared${student.major ? ` · ${student.major}` : ''}`
				: 'Not declared',
			state: student.majorDeclared ? 'pass' : 'warn'
		},
		{
			label: 'English / RHET Requirement',
			detail: student.englishComplete ? `Complete${rhetSuffix}` : `Incomplete${rhetSuffix}`,
			state: student.englishComplete ? 'pass' : 'warn'
		},
		{
			label: 'Academic Probation',
			detail: student.academicProbation ? 'On academic probation' : 'Clear',
			state: student.academicProbation ? 'fail' : 'pass'
		},
		{
			label: 'Disciplinary Probation',
			detail: student.disciplinaryProbation ? 'Active disciplinary record' : 'Clear',
			state: student.disciplinaryProbation ? 'fail' : 'pass'
		},
		{
			label: 'Final Semester Check',
			detail: student.finalSemester ? 'Final semester · verify graduation rules' : 'Eligible term',
			state: student.finalSemester ? 'warn' : 'pass'
		},
		{
			label: 'Student Declaration Signed',
			detail: student.declaration ? 'Signed' : 'Not signed',
			state: student.declaration ? 'pass' : 'warn'
		}
	];
}

export function countWords(text: string): number {
	const trimmed = text.trim();
	if (!trimmed) return 0;
	return trimmed.split(/\s+/).length;
}

export interface FacultyRecommendationItem {
	name: string;
	department: string;
	status: 'Received' | 'Pending' | 'Declined';
}

const DEPARTMENT_BY_MAJOR: Record<string, string> = {
	CSCE: 'Computer Science & Engineering',
	'COMPUTER SCIENCE': 'Computer Science & Engineering',
	DSCI: 'Data Science',
	'DATA SCIENCE': 'Data Science',
	ECON: 'Economics',
	ECONOMICS: 'Economics',
	POLS: 'Political Science',
	'POLITICAL SCIENCE': 'Political Science',
	MECH: 'Mechanical Engineering',
	'MECHANICAL ENGINEERING': 'Mechanical Engineering',
	CENG: 'Construction Engineering',
	EENG: 'Electronics & Communications Engineering',
	ARCH: 'Architecture',
	ARCHITECTURE: 'Architecture',
	PSYC: 'Psychology',
	PSYCHOLOGY: 'Psychology',
	BUS: 'Management',
	BUSINESS: 'Management',
	ACCT: 'Accounting',
	FINC: 'Finance',
	FINANCE: 'Finance',
	JRMC: 'Journalism & Mass Communication',
	PPAD: 'Public Policy & Administration',
	BIOL: 'Biology',
	CHEM: 'Chemistry',
	PHYS: 'Physics',
	MATH: 'Mathematics & Actuarial Science',
	ENGL: 'English & Comparative Literature',
	HIST: 'History',
	ANTH: 'Sociology, Egyptology & Anthropology'
};

const FACULTY_POOL: ReadonlyArray<string> = [
	'Dr. Amr El-Masry',
	'Dr. Nadia Mansour',
	'Dr. Tarek Abdel-Rahman',
	'Dr. Mona El-Shazly',
	'Dr. Sherif Lotfy',
	'Dr. Hisham Kamel',
	'Dr. Samer Soliman',
	'Dr. Laila El-Baradei',
	'Dr. Rasha Abdulla',
	'Dr. Basil Kamel',
	'Dr. Magda Mostafa',
	'Dr. Cherif Salama',
	'Dr. Yasser El-Sonbaty',
	'Dr. Kate Ellis',
	'Dr. Ibrahim Eissa',
	'Dr. Medhat Hassanein',
	'Dr. Wessam El-Behaidy',
	'Dr. Ali Hadi',
	'Dr. Hamid Ali',
	'Dr. Firas Al-Khatib'
];

function hashString(input: string): number {
	let hash = 2166136261;
	for (let i = 0; i < input.length; i++) {
		hash ^= input.charCodeAt(i);
		hash = Math.imul(hash, 16777619);
	}
	return hash >>> 0;
}

function resolveDepartment(major: string): string {
	const cleaned = major.trim();
	if (!cleaned) return 'Undergraduate Studies';
	const upper = cleaned.toUpperCase();
	if (DEPARTMENT_BY_MAJOR[upper]) return DEPARTMENT_BY_MAJOR[upper];
	for (const [key, dept] of Object.entries(DEPARTMENT_BY_MAJOR)) {
		if (upper.includes(key)) return dept;
	}
	return cleaned;
}

export function buildFacultyRecommendations(
	student: Pick<
		AdminApplicationDetail,
		'email' | 'major' | 'letterReceivedCount' | 'letterPendingCount' | 'letterDeclinedCount'
	>
): FacultyRecommendationItem[] {
	const department = resolveDepartment(student.major);
	const received = Math.max(0, Math.floor(student.letterReceivedCount));
	const pending = Math.max(0, Math.floor(student.letterPendingCount));
	const declined = Math.max(0, Math.floor(student.letterDeclinedCount));

	const statuses: Array<'Received' | 'Pending' | 'Declined'> = [];
	for (let i = 0; i < received; i++) statuses.push('Received');
	for (let i = 0; i < pending; i++) statuses.push('Pending');
	for (let i = 0; i < declined; i++) statuses.push('Declined');

	if (statuses.length === 0) {
		statuses.push('Pending', 'Pending');
	}

	const seed = hashString(student.email.toLowerCase().trim() || student.major);
	const items: FacultyRecommendationItem[] = [];
	const usedIndices = new Set<number>();

	for (let i = 0; i < statuses.length; i++) {
		let idx = (seed + i * 7) % FACULTY_POOL.length;
		while (usedIndices.has(idx) && usedIndices.size < FACULTY_POOL.length) {
			idx = (idx + 1) % FACULTY_POOL.length;
		}
		usedIndices.add(idx);
		items.push({
			name: FACULTY_POOL[idx],
			department,
			status: statuses[i]
		});
	}

	return items;
}
