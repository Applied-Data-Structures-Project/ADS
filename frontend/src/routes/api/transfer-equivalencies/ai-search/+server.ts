import { json } from '@sveltejs/kit';
import type { RequestHandler } from './$types';
import {
	buildAiSearchMessages,
	buildGroqBrowserSearchBody,
	buildGroqRepairFormatBody,
	extractVisitedSources,
	groundAndNormalizeResult,
	parseJsonObjectFromModelText,
	validateAiEquivalencyInput,
	type AiEquivalencyResult
} from '#lib/server/aiEquivalencyLogic.ts';
import { isValidAucEmail } from '#lib/server/coachLogic.ts';
import { getServerEnv, sha256Hex } from '#lib/server/env.ts';

const CACHE_TTL_MS = 20 * 60 * 1000;
const MAX_CACHE_ENTRIES = 100;
const USER_COOLDOWN_MS = 12_000;
const PRIMARY_TIMEOUT_MS = 45_000;
const REPAIR_TIMEOUT_MS = 20_000;

interface CacheEntry {
	expiresAt: number;
	value: AiEquivalencyResult;
}

const cache = new Map<string, CacheEntry>();
const lastRequestByUser = new Map<string, number>();

function getCached(key: string): AiEquivalencyResult | null {
	const entry = cache.get(key);
	if (!entry) return null;
	if (Date.now() > entry.expiresAt) {
		cache.delete(key);
		return null;
	}
	return entry.value;
}

function setCached(key: string, value: AiEquivalencyResult): void {
	if (cache.size >= MAX_CACHE_ENTRIES) {
		const oldest = cache.keys().next().value;
		if (oldest) cache.delete(oldest);
	}
	cache.set(key, { expiresAt: Date.now() + CACHE_TTL_MS, value });
}

function jsonError(status: number, error: string) {
	return json({ error }, { status });
}

function extractChoiceMessage(rawBody: string): {
	ok: boolean;
	content: string;
	rawMessage: unknown;
} {
	let parsed: unknown = null;
	try {
		parsed = JSON.parse(rawBody);
	} catch {
		parsed = null;
	}
	const obj = parsed && typeof parsed === 'object' ? (parsed as Record<string, unknown>) : null;
	const choices = obj && Array.isArray(obj.choices) ? obj.choices : null;
	if (!choices || choices.length === 0) {
		return { ok: false, content: '', rawMessage: null };
	}
	const first = choices[0] as Record<string, unknown> | undefined;
	const message =
		first && first.message && typeof first.message === 'object'
			? (first.message as Record<string, unknown>)
			: null;
	const content = message && typeof message.content === 'string' ? message.content : '';
	return { ok: Boolean(message), content, rawMessage: message };
}

export const POST: RequestHandler = async ({ request }) => {
	const userHeader = request.headers.get('x-user-email');
	if (!isValidAucEmail(userHeader)) {
		return jsonError(401, 'Sign in with your AUC account.');
	}
	const userKey = userHeader!.trim().toLowerCase();

	let body: unknown;
	try {
		body = await request.json();
	} catch {
		return jsonError(400, 'The request is not valid JSON.');
	}

	const validation = validateAiEquivalencyInput(body);
	if (!validation.ok) {
		return jsonError(validation.status, validation.error);
	}
	const input = validation.data;

	const apiKey = getServerEnv('GROQ_API_KEY');
	if (!apiKey) {
		return jsonError(503, 'The AI catalog guide is not configured on this server.');
	}

	const model = getServerEnv('GROQ_EQUIV_MODEL', 'openai/gpt-oss-20b');
	const repairModel = getServerEnv('GROQ_MODEL', 'openai/gpt-oss-20b');
	const groqUrl = getServerEnv('GROQ_URL', 'https://api.groq.com/openai/v1/chat/completions');

	const cacheKey = sha256Hex(
		JSON.stringify([
			model,
			input.universitySlug,
			input.aucCourse.toLowerCase(),
			(input.aucSyllabus ?? '').toLowerCase(),
			input.studyTerm ?? ''
		])
	);
	const cached = getCached(cacheKey);
	if (cached) {
		return json({ ...cached, cached: true }, { status: 200 });
	}

	const now = Date.now();
	const prevAt = lastRequestByUser.get(userKey) ?? 0;
	const elapsed = now - prevAt;
	if (elapsed < USER_COOLDOWN_MS) {
		const waitSec = Math.ceil((USER_COOLDOWN_MS - elapsed) / 1000);
		return jsonError(
			429,
			`Please wait ${waitSec} second${waitSec === 1 ? '' : 's'} before starting another AI catalog search.`
		);
	}
	lastRequestByUser.set(userKey, now);

	let res: Response;
	try {
		res = await fetch(groqUrl, {
			method: 'POST',
			headers: {
				'Content-Type': 'application/json',
				Authorization: `Bearer ${apiKey}`
			},
			body: JSON.stringify(buildGroqBrowserSearchBody(model, buildAiSearchMessages(input))),
			signal: AbortSignal.timeout(PRIMARY_TIMEOUT_MS)
		});
	} catch (err) {
		console.error('Groq AI equivalency request failed:', err);
		return jsonError(
			502,
			'The AI catalog guide timed out or could not be reached. Please try again or check the host catalog directly.'
		);
	}

	const rawAnswer = await res.text();
	if (res.status === 429) {
		return jsonError(
			502,
			'The AI catalog guide hit its rate limit. Please wait a minute and try again.'
		);
	}
	const primary = extractChoiceMessage(rawAnswer);
	if (res.status !== 200 || !primary.ok || primary.content.trim().length === 0) {
		console.error(`Groq browser_search answered ${res.status}: ${rawAnswer.slice(0, 300)}`);
		return jsonError(
			502,
			'The AI catalog guide is not available right now. Please try again or use the host catalog link.'
		);
	}

	const visitedSources = extractVisitedSources(primary.rawMessage);
	let parsedJson = parseJsonObjectFromModelText(primary.content);

	// Fallback repair pass (non-search structured JSON conversion) only when browser_search returned prose
	if (!parsedJson) {
		try {
			const repairRes = await fetch(groqUrl, {
				method: 'POST',
				headers: {
					'Content-Type': 'application/json',
					Authorization: `Bearer ${apiKey}`
				},
				body: JSON.stringify(
					buildGroqRepairFormatBody(repairModel, primary.content, visitedSources)
				),
				signal: AbortSignal.timeout(REPAIR_TIMEOUT_MS)
			});
			if (repairRes.status === 200) {
				const repairRaw = await repairRes.text();
				const repairMsg = extractChoiceMessage(repairRaw);
				if (repairMsg.ok && repairMsg.content) {
					parsedJson = parseJsonObjectFromModelText(repairMsg.content);
				}
			}
		} catch (err) {
			console.error('Groq JSON repair fallback failed:', err);
		}
	}

	if (!parsedJson) {
		return jsonError(
			502,
			'The AI guide returned an unreadable response. Please retry or check the host catalog link directly.'
		);
	}

	const result = groundAndNormalizeResult(parsedJson, visitedSources, input, {
		model,
		cached: false
	});
	setCached(cacheKey, result);
	return json(result, { status: 200 });
};
