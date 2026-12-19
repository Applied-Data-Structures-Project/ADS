import type { AdminPartnerDetail } from '../admin/types.ts';
import { shown, type UniversityRecord } from './universities.ts';

export interface DetailLine {
	label: string | null;
	text: string;
}

export interface UniversityDetailData {
	slug: string;
	officialName: string;
	shortName: string | null;
	city: string | null;
	country: string | null;
	stateOrProvince?: string | null;
	region: string | null;
	agreementStatus: string | null;
	agreementScope: string | null;
	studentLevels: string[];
	availableTerms: string[];
	instructionLanguages: string[];
	minGpa: number | null;
	academicStyle: string | null;
	campusType?: string | null;
	internationalSupport: string | null;
	eligibleAucSchools: string[];
	eligibleMajors: string[];
	excludedMajors: string[];
	minStandingNote: string | null;
	courseRestrictionsNote: string | null;
	creditSystemAndLoad: string | null;
	englishProficiency: string | null;
	hostLanguageRequirement: string | null;
	requiredDocs: string[];
	estMonthlyLivingDisplay: string | null;
	tuitionModel: string | null;
	housingAvailability: string | null;
	housingNotes: string | null;
	mandatoryHostFees: string | null;
	hostGrants: string | null;
	visaNotes: string | null;
	officialWebsiteUrl: string | null;
	exchangePageUrl: string | null;
	courseCatalogUrl: string | null;
	nominationDeadlines: string | null;
	fallTermDates: string | null;
	springTermDates: string | null;
}

/** Present source notes as individual scan-friendly rows without editing the dataset. */
export function parseDetailLines(value: string | null | undefined): DetailLine[] {
	const raw = shown(value);
	return raw
		.split(/\s*;\s*|\n+/)
		.map((part) => part.trim())
		.filter(Boolean)
		.map((part) => {
			const labeled = part.match(/^([^:]{2,65}):\s+(.+)$/);
			return labeled ? { label: labeled[1], text: labeled[2] } : { label: null, text: part };
		});
}

function cleanStr(val: string | null | undefined): string | null {
	return typeof val === 'string' && val.trim().length > 0 ? val : null;
}

export function fromStudentUniversityRecord(uni: UniversityRecord): UniversityDetailData {
	const localLiving = uni.est_monthly_living_local.value;
	return {
		slug: uni.slug,
		officialName: uni.official_name.value ?? 'University',
		shortName: uni.short_name.value,
		city: uni.city.value,
		country: uni.country.value,
		region: uni.region.value,
		agreementStatus: uni.agreement_status.value,
		agreementScope: uni.agreement_scope_raw.value,
		studentLevels: uni.agreement_student_levels.value ?? [],
		availableTerms: uni.available_terms.value ?? [],
		instructionLanguages: uni.instruction_languages.value ?? [],
		minGpa: uni.min_gpa_host.value,
		academicStyle: uni.academic_style.value,
		campusType: uni.campus_type.value,
		internationalSupport: uni.international_support_services.value,
		eligibleAucSchools: uni.eligible_auc_schools.value ?? [],
		eligibleMajors: uni.eligible_majors.value ?? [],
		excludedMajors: uni.excluded_majors.value ?? [],
		minStandingNote: uni.min_standing_note.value,
		courseRestrictionsNote: uni.course_restrictions_note.value,
		creditSystemAndLoad: uni.credit_system_and_load.value,
		englishProficiency: uni.english_proficiency_and_rhet1020.value,
		hostLanguageRequirement: uni.host_language_requirement.value,
		requiredDocs: uni.required_application_docs.value ?? [],
		estMonthlyLivingDisplay: localLiving
			? `${localLiving.min.toLocaleString()}–${localLiving.max.toLocaleString()} ${localLiving.currency}`
			: null,
		tuitionModel: uni.tuition_model.value,
		housingAvailability: uni.housing_availability.value,
		housingNotes: uni.housing_notes.value,
		mandatoryHostFees: uni.mandatory_host_fees_and_insurance.value,
		hostGrants: uni.host_grants_or_stipends.value,
		visaNotes: uni.visa_lead_time_and_financial_proof.value,
		officialWebsiteUrl: uni.official_website_url.value,
		exchangePageUrl: uni.exchange_page_url.value,
		courseCatalogUrl: uni.course_catalog_url.value,
		nominationDeadlines: uni.nomination_deadlines.value,
		fallTermDates: uni.fall_term_dates.value,
		springTermDates: uni.spring_term_dates.value
	};
}

export function fromAdminPartnerDetail(partner: AdminPartnerDetail): UniversityDetailData {
	return {
		slug: partner.slug,
		officialName: partner.officialName || 'University',
		shortName: cleanStr(partner.shortName),
		city: cleanStr(partner.city),
		country: cleanStr(partner.country),
		stateOrProvince: cleanStr(partner.stateOrProvince),
		region: cleanStr(partner.region),
		agreementStatus: cleanStr(partner.agreementStatus),
		agreementScope: cleanStr(partner.agreementScope),
		studentLevels: partner.studentLevels ?? [],
		availableTerms: partner.availableTerms ?? [],
		instructionLanguages: partner.instructionLanguages ?? [],
		minGpa: partner.minGpa,
		academicStyle: cleanStr(partner.academicStyle),
		internationalSupport: cleanStr(partner.internationalSupport),
		eligibleAucSchools: partner.eligibleAucSchools ?? [],
		eligibleMajors: partner.eligibleMajors ?? [],
		excludedMajors: partner.excludedMajors ?? [],
		minStandingNote: cleanStr(partner.minStandingNote),
		courseRestrictionsNote: cleanStr(partner.courseRestrictionsNote),
		creditSystemAndLoad: cleanStr(partner.creditSystemAndLoad),
		englishProficiency: cleanStr(partner.englishProficiency),
		hostLanguageRequirement: cleanStr(partner.hostLanguageRequirement),
		requiredDocs: partner.requiredDocs ?? [],
		estMonthlyLivingDisplay: cleanStr(partner.estMonthlyLocal),
		tuitionModel: cleanStr(partner.tuitionModel),
		housingAvailability: cleanStr(partner.housingAvailability),
		housingNotes: cleanStr(partner.housingNotes),
		mandatoryHostFees: cleanStr(partner.mandatoryHostFees),
		hostGrants: cleanStr(partner.hostGrants),
		visaNotes: cleanStr(partner.visaNotes),
		officialWebsiteUrl: cleanStr(partner.officialWebsiteUrl),
		exchangePageUrl: cleanStr(partner.exchangePageUrl),
		courseCatalogUrl: cleanStr(partner.courseCatalogUrl),
		nominationDeadlines: cleanStr(partner.nominationDeadlines),
		fallTermDates: cleanStr(partner.fallTermDates),
		springTermDates: cleanStr(partner.springTermDates)
	};
}
