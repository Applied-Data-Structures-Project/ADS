// Shared IPSO rules and required document metadata for the student portal.

import type { DocType } from './types.ts';

/** IPSO rules from the Fall 2027 application form. */
export const RULES = {
	minGpa: { UG: 2.8, GR: 3.2 },
	minCredits: 24,
	maxLetters: 2,
	maxFileMb: 5,
	goalsWords: { min: 300, max: 500 },
	adaptabilityWords: { min: 300, max: 5000 },
	// Extended for the upcoming cycle showcase.
	deadline: '2027-06-30T15:00:00+02:00'
} as const;

export const DOCUMENTS: { type: DocType; label: string; hint: string; template?: string }[] = [
	{
		type: 'courses',
		label: 'Draft List of Intended Courses',
		hint: 'One list for each of your 3 universities. Plan it with your academic advisor first.',
		template: 'Draft List of Courses Template'
	},
	{ type: 'transcript', label: 'Unofficial AUC Transcript', hint: 'Download the PDF from AUC Banner Self Service.' },
	{ type: 'cv', label: 'Curriculum Vitae (CV)', hint: 'Include your extracurricular activities.' },
	{ type: 'passport', label: 'Copy of Your Passport', hint: 'Make sure your passport is valid.' }
];
