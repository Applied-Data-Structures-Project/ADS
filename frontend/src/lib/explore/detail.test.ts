import { describe, expect, it } from 'vitest';
import type { AdminPartnerDetail } from '../admin/types.ts';
import type { Sourced, UniversityRecord } from './universities.ts';
import {
	fromAdminPartnerDetail,
	fromStudentUniversityRecord,
	parseDetailLines
} from './detail.ts';

function sourced<T>(value: T | null): Sourced<T> {
	return {
		value,
		status: value === null ? 'unknown' : 'verified',
		source_type: value === null ? 'unknown' : 'fact_sheet',
		source_ref: null,
		notes: null
	};
}

function unknownSourced<T>(): Sourced<T> {
	return sourced<T>(null);
}

describe('parseDetailLines', () => {
	it('splits semicolon- and newline-separated notes and extracts labels', () => {
		const lines = parseDetailLines('Fall: March 15; Spring: October 1\nBring passport copy');
		expect(lines).toEqual([
			{ label: 'Fall', text: 'March 15' },
			{ label: 'Spring', text: 'October 1' },
			{ label: null, text: 'Bring passport copy' }
		]);
	});

	it('falls back to "Not available" for null or empty input', () => {
		expect(parseDetailLines(null)).toEqual([{ label: null, text: 'Not available' }]);
		expect(parseDetailLines('   ')).toEqual([{ label: null, text: 'Not available' }]);
	});

	it('does not treat URLs or very short prefixes as labels', () => {
		const lines = parseDetailLines('A: too short; https://example.edu/exchange');
		expect(lines).toEqual([
			{ label: null, text: 'A: too short' },
			{ label: null, text: 'https://example.edu/exchange' }
		]);
	});
});

describe('fromStudentUniversityRecord', () => {
	it('maps sourced fields and formats monthly living costs', () => {
		const record: UniversityRecord = {
			slug: 'aarhus-university',
			official_name: sourced('Aarhus University'),
			short_name: sourced('AU'),
			country: sourced('Denmark'),
			city: sourced('Aarhus'),
			region: sourced('Europe'),
			agreement_status: sourced('active'),
			academic_style: sourced('Seminar-based'),
			campus_type: sourced('multi_campus'),
			international_support_services: sourced('Orientation week'),
			host_grants_or_stipends: sourced('None'),
			min_standing_note: sourced('Sophomore'),
			fall_term_dates: sourced('Sep–Jan'),
			spring_term_dates: sourced('Feb–Jun'),
			mandatory_host_fees_and_insurance: sourced('None'),
			credit_system_and_load: sourced('30 ECTS'),
			eligible_auc_schools: sourced(['HUSS']),
			agreement_student_levels: sourced(['UG', 'GR']),
			agreement_scope_raw: sourced('University-wide'),
			eligible_majors: sourced(['All']),
			excluded_majors: sourced([]),
			min_gpa_host: sourced(3.0),
			instruction_languages: sourced(['English']),
			english_proficiency_and_rhet1020: sourced('RHET 1020'),
			host_language_requirement: unknownSourced(),
			available_terms: sourced(['Fall', 'Spring']),
			tuition_model: sourced('tuition_waiver'),
			est_monthly_living_local: sourced({ currency: 'DKK', min: 7000, max: 9500 }),
			housing_availability: sourced('available'),
			housing_notes: sourced('Apply early'),
			visa_lead_time_and_financial_proof: sourced('3 months'),
			required_application_docs: sourced(['Transcript', 'CV']),
			official_website_url: sourced('https://www.au.dk/en/'),
			exchange_page_url: sourced('https://international.au.dk/'),
			course_catalog_url: sourced('https://kursuskatalog.au.dk/'),
			course_restrictions_note: sourced('Limited medicine courses'),
			nomination_deadlines: sourced('Fall: April 1')
		};

		const mapped = fromStudentUniversityRecord(record);
		expect(mapped.slug).toBe('aarhus-university');
		expect(mapped.officialName).toBe('Aarhus University');
		expect(mapped.campusType).toBe('multi_campus');
		expect(mapped.studentLevels).toEqual(['UG', 'GR']);
		expect(mapped.requiredDocs).toEqual(['Transcript', 'CV']);
		expect(mapped.estMonthlyLivingDisplay).toBe(
			`${(7000).toLocaleString()}–${(9500).toLocaleString()} DKK`
		);
		expect(mapped.minGpa).toBe(3.0);
		expect(mapped.hostLanguageRequirement).toBeNull();
	});

	it('handles missing names and living estimates gracefully', () => {
		const record: UniversityRecord = {
			slug: 'empty-uni',
			official_name: unknownSourced(),
			short_name: unknownSourced(),
			country: unknownSourced(),
			city: unknownSourced(),
			region: unknownSourced(),
			agreement_status: unknownSourced(),
			academic_style: unknownSourced(),
			campus_type: unknownSourced(),
			international_support_services: unknownSourced(),
			host_grants_or_stipends: unknownSourced(),
			min_standing_note: unknownSourced(),
			fall_term_dates: unknownSourced(),
			spring_term_dates: unknownSourced(),
			mandatory_host_fees_and_insurance: unknownSourced(),
			credit_system_and_load: unknownSourced(),
			eligible_auc_schools: unknownSourced(),
			agreement_student_levels: unknownSourced(),
			agreement_scope_raw: unknownSourced(),
			eligible_majors: unknownSourced(),
			excluded_majors: unknownSourced(),
			min_gpa_host: unknownSourced(),
			instruction_languages: unknownSourced(),
			english_proficiency_and_rhet1020: unknownSourced(),
			host_language_requirement: unknownSourced(),
			available_terms: unknownSourced(),
			tuition_model: unknownSourced(),
			est_monthly_living_local: unknownSourced(),
			housing_availability: unknownSourced(),
			housing_notes: unknownSourced(),
			visa_lead_time_and_financial_proof: unknownSourced(),
			required_application_docs: unknownSourced(),
			official_website_url: unknownSourced(),
			exchange_page_url: unknownSourced(),
			course_catalog_url: unknownSourced(),
			course_restrictions_note: unknownSourced(),
			nomination_deadlines: unknownSourced()
		};

		const mapped = fromStudentUniversityRecord(record);
		expect(mapped.officialName).toBe('University');
		expect(mapped.estMonthlyLivingDisplay).toBeNull();
		expect(mapped.studentLevels).toEqual([]);
	});
});

describe('fromAdminPartnerDetail', () => {
	it('maps admin partner fields cleanly and omits campusType', () => {
		const partner: AdminPartnerDetail = {
			slug: 'aarhus-university',
			officialName: 'Aarhus University',
			shortName: 'AU',
			country: 'Denmark',
			stateOrProvince: '',
			city: 'Aarhus',
			region: 'Europe',
			agreementStatus: 'active',
			agreementScope: 'University-wide',
			studentLevels: ['UG', 'GR'],
			eligibleAucSchools: ['HUSS'],
			eligibleMajors: ['All'],
			excludedMajors: [],
			availableTerms: ['Spring', 'Academic Year'],
			minGpa: 3.0,
			seats: 3,
			seatsAssumed: false,
			livingCostUsd: 1200,
			estMonthlyLocal: '7,000–9,500 DKK',
			tuitionModel: 'tuition_waiver',
			housingAvailability: 'available',
			factSheetStatus: 'matched',
			factSheetFilesCount: 2,
			firstChoiceDemand: 4,
			totalDemand: 9,
			minStandingNote: 'Sophomore',
			instructionLanguages: ['English'],
			englishCourseAvailability: 'High',
			englishProficiency: 'RHET 1020',
			hostLanguageRequirement: '',
			fallTermDates: 'Sep–Jan',
			springTermDates: 'Feb–Jun',
			nominationDeadlines: 'Fall: April 1',
			finalSemesterAllowed: false,
			creditSystemAndLoad: '30 ECTS',
			courseRestrictionsNote: 'Limited medicine',
			requiredDocs: ['Transcript'],
			mandatoryHostFees: 'None',
			housingNotes: 'Apply early',
			hostGrants: '',
			citizenshipRestrictions: 'None',
			visaNotes: '3 months',
			academicStyle: 'Seminar',
			internationalSupport: 'Orientation',
			officialWebsiteUrl: 'https://www.au.dk/en/',
			exchangePageUrl: '',
			courseCatalogUrl: 'https://kursuskatalog.au.dk/',
			englishCourseListUrl: ''
		};

		const mapped = fromAdminPartnerDetail(partner);
		expect(mapped.slug).toBe('aarhus-university');
		expect(mapped.officialName).toBe('Aarhus University');
		expect(mapped.campusType).toBeUndefined();
		expect(mapped.stateOrProvince).toBeNull();
		expect(mapped.exchangePageUrl).toBeNull();
		expect(mapped.hostGrants).toBeNull();
		expect(mapped.estMonthlyLivingDisplay).toBe('7,000–9,500 DKK');
		expect(mapped.courseCatalogUrl).toBe('https://kursuskatalog.au.dk/');
	});
});
