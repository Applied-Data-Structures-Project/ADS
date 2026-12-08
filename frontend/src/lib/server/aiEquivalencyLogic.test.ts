import { describe, expect, it } from 'vitest';
import {
	buildAiSearchMessages,
	buildGroqBrowserSearchBody,
	buildGroqRepairFormatBody,
	extractAnchorDomains,
	extractVisitedSources,
	groundAndNormalizeResult,
	parseJsonObjectFromModelText,
	sanitizePublicHttpUrl,
	validateAiEquivalencyInput
} from './aiEquivalencyLogic.ts';

describe('sanitizePublicHttpUrl', () => {
	it('keeps public http/https URLs and rejects local/private/invalid ones', () => {
		expect(sanitizePublicHttpUrl('https://kursuskatalog.au.dk/en/')).toBe(
			'https://kursuskatalog.au.dk/en/'
		);
		expect(sanitizePublicHttpUrl('http://web.aiu.ac.jp/en/academic/')).toBe(
			'http://web.aiu.ac.jp/en/academic/'
		);
		expect(sanitizePublicHttpUrl('javascript:alert(1)')).toBe('');
		expect(sanitizePublicHttpUrl('http://localhost:18080/api')).toBe('');
		expect(sanitizePublicHttpUrl('http://127.0.0.1/admin')).toBe('');
		expect(sanitizePublicHttpUrl('http://192.168.1.5/catalog')).toBe('');
		expect(sanitizePublicHttpUrl('https://user:pass@example.com')).toBe('');
		expect(sanitizePublicHttpUrl('not-a-url')).toBe('');
	});
});

describe('validateAiEquivalencyInput', () => {
	const basePayload = {
		universitySlug: 'aarhus-university',
		universityName: 'Aarhus University',
		country: 'Denmark',
		studyTerm: 'Fall 2027',
		courseCatalogUrl: 'https://kursuskatalog.au.dk/en/',
		exchangePageUrl: 'http://127.0.0.1/secret',
		officialWebsiteUrl: 'https://international.au.dk',
		aucCourse: 'CSCE 3201 Algorithms',
		aucSyllabus: 'Asymptotic notation, divide and conquer, dynamic programming, graph algorithms.',
		acknowledgedDisclaimer: true
	};

	it('requires disclaimer acknowledgment and valid required fields', () => {
		const noAck = validateAiEquivalencyInput({ ...basePayload, acknowledgedDisclaimer: false });
		expect(noAck.ok).toBe(false);
		if (!noAck.ok) expect(noAck.status).toBe(400);

		const badCourse = validateAiEquivalencyInput({ ...basePayload, aucCourse: 'A' });
		expect(badCourse.ok).toBe(false);

		const hugeSyllabus = validateAiEquivalencyInput({
			...basePayload,
			aucSyllabus: 'x'.repeat(6001)
		});
		expect(hugeSyllabus.ok).toBe(false);
		if (!hugeSyllabus.ok) expect(hugeSyllabus.status).toBe(413);
	});

	it('sanitizes URLs and preserves clean validated input', () => {
		const res = validateAiEquivalencyInput(basePayload);
		expect(res.ok).toBe(true);
		if (res.ok) {
			expect(res.data.courseCatalogUrl).toBe('https://kursuskatalog.au.dk/en/');
			expect(res.data.exchangePageUrl).toBeUndefined();
			expect(res.data.officialWebsiteUrl).toBe('https://international.au.dk/');
			expect(extractAnchorDomains(res.data)).toEqual([
				'kursuskatalog.au.dk',
				'international.au.dk'
			]);
		}
	});
});

describe('Groq request builders & prompting', () => {
	it('builds browser_search body without response_format conflict', () => {
		const messages = buildAiSearchMessages({
			universitySlug: 'aarhus-university',
			universityName: 'Aarhus University',
			courseCatalogUrl: 'https://kursuskatalog.au.dk/en/',
			aucCourse: 'CSCE 3201',
			aucSyllabus: 'Greedy, DP, NP-completeness',
			acknowledgedDisclaimer: true
		});
		expect(messages[1].content).toContain('<student_course_input>\nCSCE 3201\n</student_course_input>');
		expect(messages[1].content).toContain('<student_syllabus_excerpt>');

		const body = buildGroqBrowserSearchBody('openai/gpt-oss-20b', messages);
		expect(body.tools).toEqual([{ type: 'browser_search' }]);
		expect(body.tool_choice).toBe('required');
		expect(body.reasoning_effort).toBe('low');
		expect(body.max_completion_tokens).toBe(4096);
		expect('response_format' in body).toBe(false);
	});

	it('builds strict JSON repair fallback body without tools', () => {
		const repair = buildGroqRepairFormatBody('openai/gpt-oss-20b', 'Some findings...', [
			{ title: 'Aarhus Course', url: 'https://kursuskatalog.au.dk/en/course/123' }
		]);
		expect('tools' in repair).toBe(false);
		expect((repair.response_format as { type: string }).type).toBe('json_schema');
	});
});

describe('extractVisitedSources, parsing & URL grounding', () => {
	it('extracts unique public URLs from executed_tools search_results and JSON output', () => {
		const message = {
			executed_tools: [
				{
					type: 'browser_search',
					search_results: [
						{
							title: 'Algorithms and Data Structures - AU',
							url: 'https://kursuskatalog.au.dk/en/course/112233/Algorithms'
						},
						{
							title: 'Local Ignore',
							url: 'http://localhost:8080/internal'
						}
					]
				},
				{
					type: 'browser_search',
					output: JSON.stringify({
						url: 'https://catalog.aucegypt.edu/preview_course.php?catoid=36&coid=81000',
						title: 'AUC CSCE 3201'
					})
				}
			]
		};

		const sources = extractVisitedSources(message);
		expect(sources).toEqual([
			{
				title: 'Algorithms and Data Structures - AU',
				url: 'https://kursuskatalog.au.dk/en/course/112233/Algorithms'
			},
			{
				title: 'AUC CSCE 3201',
				url: 'https://catalog.aucegypt.edu/preview_course.php?catoid=36&coid=81000'
			}
		]);
	});

	it('parses fenced or prose-wrapped JSON cleanly', () => {
		const fenced = 'Here is what I found:\n```json\n{"aucBaseline":{"courseLabel":"CSCE 3201"},"candidates":[]}\n```';
		expect(parseJsonObjectFromModelText(fenced)).toEqual({
			aucBaseline: { courseLabel: 'CSCE 3201' },
			candidates: []
		});
		expect(parseJsonObjectFromModelText('plain non json response')).toBeNull();
	});

	it('marks visited URLs as verified_visited and replaces hallucinated deep links with fallback catalog URL', () => {
		const visited = [
			{ title: 'Verified Course', url: 'https://kursuskatalog.au.dk/en/course/112233/' }
		];
		const parsed = {
			aucBaseline: {
				courseLabel: 'CSCE 3201',
				sourceType: 'student_syllabus',
				summary: 'Core algorithm design & analysis.'
			},
			catalogAccessNote: 'Searched public Aarhus English catalog.',
			candidates: [
				{
					hostCourseCode: 'AU-ALG-1',
					hostCourseTitle: 'Algorithms & Data Structures',
					creditsOrEcts: '10 ECTS',
					termOffered: 'Fall',
					languageOfInstruction: 'English',
					matchStrength: 'strong',
					evidenceQuality: 'full_syllabus',
					overlapTopics: ['Dynamic programming', 'Shortest paths'],
					gapTopics: ['Verify NP-completeness proof depth'],
					creditAndLevelNotes: '10 ECTS (~6 US cr); undergraduate intermediate.',
					rationale: 'Covers core AUC syllabus modules.',
					sourceUrl: 'https://kursuskatalog.au.dk/en/course/112233'
				},
				{
					hostCourseCode: 'AU-FAKE-2',
					hostCourseTitle: 'Invented Course',
					matchStrength: 'partial',
					evidenceQuality: 'limited',
					overlapTopics: ['Graphs'],
					gapTopics: [],
					sourceUrl: 'https://kursuskatalog.au.dk/en/course/invented-404'
				}
			]
		};

		const result = groundAndNormalizeResult(
			parsed,
			visited,
			{
				universitySlug: 'aarhus-university',
				universityName: 'Aarhus University',
				courseCatalogUrl: 'https://kursuskatalog.au.dk/en/',
				aucCourse: 'CSCE 3201',
				aucSyllabus: 'DP and graphs',
				acknowledgedDisclaimer: true
			},
			{ model: 'openai/gpt-oss-20b', cached: false }
		);

		expect(result.advisoryOnly).toBe(true);
		expect(result.approvedByTransferCredit).toBe(false);
		expect(result.candidates).toHaveLength(2);
		expect(result.candidates[0].urlStatus).toBe('verified_visited');
		expect(result.candidates[0].sourceUrl).toBe('https://kursuskatalog.au.dk/en/course/112233');
		expect(result.candidates[1].urlStatus).toBe('fallback_catalog');
		expect(result.candidates[1].sourceUrl).toBe('https://kursuskatalog.au.dk/en/');
	});
});
