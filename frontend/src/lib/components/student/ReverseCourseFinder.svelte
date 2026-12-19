<script lang="ts">
	// Reverse Course Finder: enter 1-5 AUC courses and scan partner universities
	// against live AUC Banner transfer equivalencies to find where those courses transfer.
	import Icon from '#lib/components/student/Icon.svelte';
	import { evaluateUniversityEligibility } from '#lib/explore/eligibility.ts';
	import type { UniversityRecord } from '#lib/explore/universities.ts';
	import type {
		ReverseCoursePartnerInput,
		ReverseCoursePartnerResult,
		TransferEquivalencyItem
	} from '#lib/server/transferEquivalence.ts';
	import { callServer, errorText } from '#lib/student/api.ts';
	import type { EligibilityProfile } from '#lib/student/eligibility.ts';

	interface Props {
		partners: UniversityRecord[];
		savedSlugs: string[];
		prefSlugs: string[];
		eligibilityProfile: EligibilityProfile | null;
		onOpenPartner: (slug: string, prefillCourses?: TransferEquivalencyItem[]) => void;
	}

	interface ReverseSearchResponse {
		source: string;
		bannerUrl: string;
		requestedCourses: string[];
		scannedCount: number;
		matchedPartnersCount: number;
		results: ReverseCoursePartnerResult[];
	}

	type ScanScope = 'saved_preferred' | 'eligible';

	const BANNER_URL =
		'https://generalssb-prod.ec.aucegypt.edu/BannerExtensibility/customPage/page/TransferEquivalence';
	const MAX_SCAN_PARTNERS = 25;
	const MAX_COURSES = 5;
	const COURSE_PLACEHOLDERS = ['CSCE 3201', 'ECON 2011', 'MACT 1121', 'MGMT 3001', 'POLS 2003'];

	let {
		partners,
		savedSlugs,
		prefSlugs,
		eligibilityProfile,
		onOpenPartner
	}: Props = $props();

	let courseInputs = $state<string[]>(['', '', '']);
	let scope = $state<ScanScope>('eligible');
	let userPickedScope = $state(false);
	let loading = $state(false);
	let scanningCount = $state(0);
	let scanningCourses = $state<string[]>([]);
	let error = $state('');
	let response = $state<ReverseSearchResponse | null>(null);
	let expandedSlugs = $state<Record<string, boolean>>({});
	let activeRequestSeq = 0;

	const partnerBySlug = $derived.by(() => {
		const map = new Map<string, UniversityRecord>();
		for (const p of partners) map.set(p.slug, p);
		return map;
	});

	const savedPreferredRecords = $derived.by((): UniversityRecord[] => {
		const seen = new Set<string>();
		const out: UniversityRecord[] = [];
		for (const slug of [...prefSlugs, ...savedSlugs]) {
			const clean = slug.trim();
			if (!clean || seen.has(clean)) continue;
			const rec = partnerBySlug.get(clean);
			if (rec) {
				seen.add(clean);
				out.push(rec);
			}
			if (out.length >= MAX_SCAN_PARTNERS) break;
		}
		return out;
	});

	const prioritySlugSet = $derived(new Set([...prefSlugs, ...savedSlugs].map((s) => s.trim())));

	const eligiblePoolInfo = $derived.by((): { records: UniversityRecord[]; totalEligible: number; fallbackAll: boolean } => {
		const sortRecords = (list: UniversityRecord[]) =>
			[...list].sort((a, b) => {
				const aPri = prioritySlugSet.has(a.slug) ? 0 : 1;
				const bPri = prioritySlugSet.has(b.slug) ? 0 : 1;
				if (aPri !== bPri) return aPri - bPri;
				return (a.official_name.value ?? a.slug).localeCompare(b.official_name.value ?? b.slug);
			});

		if (eligibilityProfile) {
			const eligible = partners.filter((p) => {
				const status = evaluateUniversityEligibility(p, eligibilityProfile).status;
				return status === 'eligible' || status === 'provisional';
			});
			if (eligible.length > 0) {
				const sorted = sortRecords(eligible);
				return {
					records: sorted.slice(0, MAX_SCAN_PARTNERS),
					totalEligible: sorted.length,
					fallbackAll: false
				};
			}
		}

		const sortedAll = sortRecords(partners);
		return {
			records: sortedAll.slice(0, MAX_SCAN_PARTNERS),
			totalEligible: sortedAll.length,
			fallbackAll: true
		};
	});

	// Default to "My Saved & Preferred Partners" whenever the student has at least one.
	$effect(() => {
		if (!userPickedScope) {
			scope = savedPreferredRecords.length > 0 ? 'saved_preferred' : 'eligible';
		}
	});

	const targetRecords = $derived(
		scope === 'saved_preferred' ? savedPreferredRecords : eligiblePoolInfo.records
	);

	const enteredCourses = $derived.by(() => {
		const seen = new Set<string>();
		const out: string[] = [];
		for (const raw of courseInputs) {
			const trimmed = raw.trim();
			if (trimmed.length < 2) continue;
			const key = trimmed.toLowerCase();
			if (seen.has(key)) continue;
			seen.add(key);
			out.push(trimmed);
		}
		return out;
	});

	const canSubmit = $derived(!loading && enteredCourses.length > 0 && targetRecords.length > 0);

	const partnerErrorCount = $derived(
		response ? response.results.filter((r) => Boolean(r.error)).length : 0
	);

	function addCourseInput() {
		if (courseInputs.length >= MAX_COURSES) return;
		courseInputs = [...courseInputs, ''];
	}

	function removeCourseInput(index: number) {
		if (courseInputs.length <= 1) return;
		courseInputs = courseInputs.filter((_, i) => i !== index);
	}

	function pickScope(next: ScanScope) {
		userPickedScope = true;
		scope = next;
	}

	function toPartnerInput(rec: UniversityRecord): ReverseCoursePartnerInput {
		return {
			slug: rec.slug,
			name: rec.official_name.value || rec.slug,
			country: rec.country.value ?? undefined,
			city: rec.city.value ?? undefined,
			region: rec.region.value ?? undefined
		};
	}

	function formatLocation(result: ReverseCoursePartnerResult): string {
		return [result.city, result.country].filter(Boolean).join(', ') || result.region || '';
	}

	function collectPrefillMatches(result: ReverseCoursePartnerResult): TransferEquivalencyItem[] {
		const seen = new Set<string>();
		const out: TransferEquivalencyItem[] = [];
		for (const qm of result.queryMatches) {
			const best = qm.matches[0];
			if (!best) continue;
			const key = `${best.hostCourseCode.trim().toLowerCase()}|${best.hostCourseTitle.trim().toLowerCase()}`;
			if (seen.has(key)) continue;
			seen.add(key);
			out.push(best);
		}
		return out;
	}

	function toggleExpanded(slug: string) {
		expandedSlugs = { ...expandedSlugs, [slug]: !expandedSlugs[slug] };
	}

	async function runSearch(e?: Event) {
		e?.preventDefault();
		if (!canSubmit) return;

		const reqSeq = ++activeRequestSeq;
		const payloadPartners = targetRecords.map(toPartnerInput);
		loading = true;
		scanningCount = payloadPartners.length;
		scanningCourses = [...enteredCourses];
		error = '';

		try {
			const res = await callServer<ReverseSearchResponse>(
				'POST',
				'/api/transfer-equivalencies/reverse-search',
				{
					courses: enteredCourses,
					partners: payloadPartners
				}
			);
			if (reqSeq !== activeRequestSeq) return;
			response = res;

			const autoExpand: Record<string, boolean> = {};
			let opened = 0;
			for (const row of res.results) {
				if (row.matchedCourseCount > 0 && opened < 3) {
					autoExpand[row.slug] = true;
					opened += 1;
				}
			}
			expandedSlugs = autoExpand;
		} catch (err) {
			if (reqSeq !== activeRequestSeq) return;
			error = errorText(err);
			response = null;
		} finally {
			if (reqSeq === activeRequestSeq) {
				loading = false;
			}
		}
	}
</script>

<div class="space-y-5">
	<!-- SEARCH FORM -->
	<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 shadow-sm space-y-5">
		<div class="flex flex-wrap items-start justify-between gap-2">
			<div>
				<h2 class="text-base font-bold text-[#0b1c30]">Find partners by AUC courses</h2>
				<p class="text-xs text-[#515f74] mt-0.5 leading-relaxed">
					Enter 1 to 5 AUC courses you need to take abroad. We scan partner universities against live AUC Banner transfer equivalencies and rank the best matches.
				</p>
			</div>
			<span class="rounded-lg bg-[#eff4ff] px-2.5 py-1 text-[11px] font-semibold text-[#314c76] shrink-0">
				Live · AUC Banner
			</span>
		</div>

		<form onsubmit={runSearch} class="space-y-4">
			<!-- UP TO 5 AUC COURSE INPUTS -->
			<div class="space-y-3">
				<div class="grid grid-cols-1 md:grid-cols-3 gap-3">
					{#each courseInputs as _, i (i)}
						<div>
							<div class="flex items-center justify-between gap-2 mb-1.5">
								<label for={`rev-course-${i}`} class="block text-xs font-semibold text-[#0b1c30]">
									AUC Course {i + 1}
									{#if i === 0}
										<span class="text-[#ba1a1a]">*</span>
									{:else}
										<span class="font-normal text-[#515f74]">(optional)</span>
									{/if}
								</label>
								{#if i >= 1 && courseInputs.length > 3}
									<button
										type="button"
										onclick={() => removeCourseInput(i)}
										aria-label={`Remove AUC Course ${i + 1}`}
										class="text-[11px] font-medium text-[#515f74] hover:text-[#ba1a1a] cursor-pointer inline-flex items-center gap-0.5"
									>
										<Icon name="x" class="w-3 h-3" /> Remove
									</button>
								{/if}
							</div>
							<input
								id={`rev-course-${i}`}
								type="text"
								bind:value={courseInputs[i]}
								maxlength="120"
								placeholder={COURSE_PLACEHOLDERS[i] ?? 'e.g. CSCE 3201'}
								class="w-full h-10 px-3 rounded-xl border border-[#c6c6cd]/60 bg-white text-sm text-[#0b1c30] focus:outline-none focus:border-black"
							/>
						</div>
					{/each}
				</div>

				{#if courseInputs.length < MAX_COURSES}
					<div>
						<button
							type="button"
							onclick={addCourseInput}
							class="h-8 px-3 rounded-lg border border-[#c6c6cd]/60 bg-white hover:bg-[#eff4ff] text-xs font-semibold text-[#0b1c30] inline-flex items-center gap-1.5 cursor-pointer"
						>
							<Icon name="plus" class="w-3.5 h-3.5" /> Add course ({courseInputs.length}/{MAX_COURSES})
						</button>
					</div>
				{/if}
			</div>

			<!-- SCOPE TOGGLE -->
			<div class="flex flex-col sm:flex-row sm:items-center justify-between gap-3 pt-1 border-t border-[#dce4f0]">
				<div class="space-y-1.5">
					<span class="block text-xs font-semibold text-[#515f74]">Partner universities to scan</span>
					<div class="inline-flex flex-wrap items-center gap-1 rounded-xl border border-[#c6c6cd]/50 bg-[#f8faff] p-1">
						<button
							type="button"
							onclick={() => pickScope('saved_preferred')}
							aria-pressed={scope === 'saved_preferred'}
							class="rounded-lg px-3 py-1.5 text-xs font-semibold transition-colors cursor-pointer {scope ===
							'saved_preferred'
								? 'bg-[#0b1c30] text-white'
								: 'text-[#515f74] hover:bg-[#eff4ff]'}"
						>
							My Saved &amp; Preferred Partners ({savedPreferredRecords.length})
						</button>
						<button
							type="button"
							onclick={() => pickScope('eligible')}
							aria-pressed={scope === 'eligible'}
							class="rounded-lg px-3 py-1.5 text-xs font-semibold transition-colors cursor-pointer {scope ===
							'eligible'
								? 'bg-[#0b1c30] text-white'
								: 'text-[#515f74] hover:bg-[#eff4ff]'}"
						>
							Top Eligible Partners (up to 25)
						</button>
					</div>
					<p class="text-[11px] text-[#657087]">
						{#if scope === 'saved_preferred'}
							{#if savedPreferredRecords.length === 0}
								No saved or preferred universities yet — switch to Top Eligible Partners or save universities on /explore.
							{:else}
								Will scan {savedPreferredRecords.length} saved/preferred partner{savedPreferredRecords.length === 1 ? '' : 's'} against live AUC Banner.
							{/if}
						{:else if eligiblePoolInfo.fallbackAll}
							Will scan the first {eligiblePoolInfo.records.length} of {eligiblePoolInfo.totalEligible} partner universities (saved &amp; preferred prioritized).
						{:else}
							Will scan the top {eligiblePoolInfo.records.length} of {eligiblePoolInfo.totalEligible} eligible partner universities (saved &amp; preferred prioritized).
						{/if}
					</p>
				</div>

				<button
					type="submit"
					disabled={!canSubmit}
					class="h-10 px-5 rounded-xl bg-[#131b2e] hover:bg-[#1e293b] text-white text-xs font-semibold inline-flex items-center justify-center gap-1.5 cursor-pointer disabled:opacity-50 disabled:cursor-not-allowed shrink-0"
				>
					<Icon name="search" class="w-3.5 h-3.5" />
					{loading ? `Scanning ${scanningCount} partners…` : 'Find Matching Universities'}
				</button>
			</div>
		</form>
	</section>

	<!-- LOADING STATE -->
	{#if loading}
		<section
			aria-live="polite"
			class="rounded-2xl border border-[#dce4f0] bg-white p-6 space-y-4 shadow-sm"
		>
			<div class="flex items-center gap-3">
				<div
					class="w-5 h-5 rounded-full border-2 border-[#dce4f0] border-t-[#131b2e] animate-spin shrink-0"
					aria-hidden="true"
				></div>
				<div>
					<h3 class="text-sm font-bold text-[#0b1c30]">
						Scanning {scanningCount} partner{scanningCount === 1 ? '' : 's'} against live AUC Banner…
					</h3>
					<p class="text-xs text-[#515f74] mt-0.5">
						Checking equivalents for {scanningCourses.join(', ')}. First-time lookups may take several seconds; cached catalogs respond instantly.
					</p>
				</div>
			</div>
			<div class="space-y-2.5">
				{#each [1, 2, 3] as i (i)}
					<div class="h-20 rounded-xl border border-[#c6c6cd]/40 bg-[#f8faff] animate-pulse"></div>
				{/each}
			</div>
		</section>
	{:else if error}
		<!-- ERROR FALLBACK (OPTION B) -->
		<div
			role="alert"
			class="rounded-2xl border border-red-200 bg-red-50 p-5 space-y-3 text-xs text-red-800"
		>
			<div class="space-y-1">
				<p class="text-sm font-bold">Reverse Banner lookup failed</p>
				<p class="leading-relaxed">{error}</p>
			</div>
			<div class="flex flex-wrap gap-2">
				<button
					type="button"
					onclick={() => runSearch()}
					disabled={!canSubmit}
					class="h-9 px-3.5 rounded-xl bg-red-700 hover:bg-red-800 text-white font-semibold cursor-pointer disabled:opacity-50"
				>
					Retry scan
				</button>
				<a
					href={BANNER_URL}
					target="_blank"
					rel="noopener noreferrer"
					class="h-9 px-3.5 rounded-xl border border-red-300 bg-white hover:bg-red-100 text-red-800 font-semibold inline-flex items-center gap-1"
				>
					Open Official AUC Banner Tool ↗
				</a>
			</div>
		</div>
	{:else if response}
		<!-- SUMMARY + RANKED RESULTS -->
		<section class="space-y-4">
			<div class="flex flex-wrap items-center justify-between gap-2 px-1">
				<div class="space-y-0.5">
					<h3 class="text-sm font-bold text-[#0b1c30]">
						{response.matchedPartnersCount} of {response.scannedCount} partner{response.scannedCount === 1 ? '' : 's'} matched at least one course
					</h3>
					<p class="text-xs text-[#515f74]">
						Searched for:
						<span class="font-semibold text-[#0b1c30]">{response.requestedCourses.join(' · ')}</span>
					</p>
				</div>
				<a
					href={response.bannerUrl || BANNER_URL}
					target="_blank"
					rel="noopener noreferrer"
					class="text-xs font-semibold text-[#003ea8] hover:underline inline-flex items-center gap-1"
				>
					Verify in Official Banner ↗
				</a>
			</div>

			{#if partnerErrorCount > 0}
				<div
					role="status"
					class="rounded-xl border border-amber-200 bg-amber-50 px-4 py-2.5 text-xs text-amber-900 flex flex-wrap items-center justify-between gap-2"
				>
					<span>
						{partnerErrorCount} partner{partnerErrorCount === 1 ? '' : 's'} returned a temporary Banner lookup error and could not be checked right now.
					</span>
					<button
						type="button"
						onclick={() => runSearch()}
						disabled={!canSubmit}
						class="font-semibold underline cursor-pointer shrink-0 disabled:opacity-50 disabled:cursor-not-allowed"
					>
						Retry scan
					</button>
				</div>
			{/if}

			<div class="space-y-3">
				{#each response.results as result (result.slug)}
					{@const totalRequested = response.requestedCourses.length}
					{@const location = formatLocation(result)}
					{@const prefill = collectPrefillMatches(result)}
					{@const isExpanded = Boolean(expandedSlugs[result.slug])}
					{@const matchedAll = result.matchedCourseCount === totalRequested && totalRequested > 0}
					<article class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-4 sm:p-5 shadow-sm space-y-3.5">
						<div class="flex flex-col lg:flex-row lg:items-start justify-between gap-3">
							<div class="min-w-0 space-y-1.5">
								<div class="flex flex-wrap items-center gap-2">
									<span
										class="rounded-lg border px-2 py-0.5 text-[11px] font-bold font-mono-num {matchedAll
											? 'bg-[#f0fdf4] border-[#bbf7d0] text-[#15803d]'
											: result.matchedCourseCount > 0
												? 'bg-[#eff4ff] border-[#b8cbe9] text-[#314c76]'
												: 'bg-[#f2f3f7] border-[#dce4f0] text-[#515f74]'}"
									>
										{result.matchedCourseCount} / {totalRequested} AUC course{totalRequested === 1 ? '' : 's'} matched
									</span>

									{#if result.bannerMapped}
										<span class="rounded-lg bg-[#eff4ff] px-2 py-0.5 text-[10px] font-semibold text-[#314c76]">
											Banner: {result.bannerInstName} ({result.bannerInstCode})
										</span>
									{:else}
										<span class="rounded-lg border border-amber-200 bg-amber-50 px-2 py-0.5 text-[10px] font-semibold text-[#b45309]">
											Not mapped in Banner
										</span>
									{/if}

									{#if result.totalMatches > 0}
										<span class="text-[11px] text-[#657087] font-mono-num">
											{result.totalMatches} equivalent{result.totalMatches === 1 ? '' : 's'}
										</span>
									{/if}
								</div>

								<h4 class="text-base font-bold text-[#0b1c30] leading-snug">
									{result.name}
								</h4>

								{#if location}
									<p class="text-xs text-[#515f74]">{location}</p>
								{/if}

								{#if result.error}
									<p class="text-xs text-red-800 bg-red-50 border border-red-200 rounded-lg px-2.5 py-1.5 inline-block">
										Banner lookup error: {result.error}
									</p>
								{/if}
							</div>

							<div class="flex flex-wrap items-center gap-2 shrink-0">
								{#if result.matchedCourseCount > 0 && prefill.length > 0}
									<button
										type="button"
										onclick={() => onOpenPartner(result.slug, prefill)}
										class="h-9 px-3.5 rounded-xl bg-[#131b2e] hover:bg-[#1e293b] text-white text-xs font-semibold inline-flex items-center gap-1.5 cursor-pointer"
									>
										<Icon name="plus" class="w-3.5 h-3.5" />
										Open &amp; Add Matched Courses
									</button>
								{/if}
								<button
									type="button"
									onclick={() => onOpenPartner(result.slug)}
									class="h-9 px-3.5 rounded-xl border border-[#c6c6cd]/60 bg-white hover:bg-[#eff4ff] text-[#0b1c30] text-xs font-semibold inline-flex items-center gap-1.5 cursor-pointer"
								>
									Open in Course Planner →
								</button>
							</div>
						</div>

						<!-- PER-COURSE MATCH SUMMARY -->
						{#if result.bannerMapped && !result.error}
							<div class="border-t border-[#dce4f0] pt-3 space-y-2.5">
								<div class="flex flex-wrap items-center justify-between gap-2">
									<div class="flex flex-wrap gap-1.5">
										{#each result.queryMatches as qm (qm.query)}
											<span
												class="rounded-lg border px-2 py-0.5 text-[11px] font-medium font-mono-num {qm.matchedCount >
												0
													? 'bg-[#f0fdf4] border-[#bbf7d0] text-[#15803d]'
													: 'bg-[#f8faff] border-[#dce4f0] text-[#657087]'}"
											>
												{qm.query}: {qm.matchedCount}
											</span>
										{/each}
									</div>
									{#if result.matchedCourseCount > 0}
										<button
											type="button"
											onclick={() => toggleExpanded(result.slug)}
											class="text-xs font-semibold text-[#003ea8] hover:underline cursor-pointer"
										>
											{isExpanded ? 'Hide matched courses' : 'Show matched courses'}
										</button>
									{/if}
								</div>

								{#if isExpanded && result.matchedCourseCount > 0}
									<div class="space-y-3 pt-1">
										{#each result.queryMatches as qm (qm.query)}
											{#if qm.matches.length > 0}
												<div class="space-y-1.5">
													<div class="text-[11px] font-bold text-[#0b1c30]">
														Matches for <span class="font-mono-num">{qm.query}</span>
														{#if qm.matchedCount > qm.matches.length}
															<span class="font-normal text-[#657087]">
																(showing top {qm.matches.length} of {qm.matchedCount})
															</span>
														{/if}
													</div>
													<div class="grid grid-cols-1 md:grid-cols-2 gap-2">
														{#each qm.matches as match (match.id)}
															<div class="rounded-xl border border-[#dce4f0] bg-[#f8faff] p-3 text-xs space-y-1 min-w-0">
																<div class="flex flex-wrap items-center gap-1.5">
																	{#if match.hostCourseCode}
																		<span class="rounded bg-[#0b1c30] text-white px-1.5 py-0.5 text-[10px] font-bold font-mono-num">
																			{match.hostCourseCode}
																		</span>
																	{/if}
																	<span class="text-[10px] text-[#657087]">
																		Eff. {match.effectiveTermLabel}
																	</span>
																</div>
																<div class="font-semibold text-[#0b1c30] leading-snug">
																	{match.hostCourseTitle}
																</div>
																<div class="text-[#15803d] leading-snug">
																	<span class="font-semibold text-[#515f74]">AUC:</span>
																	{match.aucEquivalent}
																</div>
															</div>
														{/each}
													</div>
												</div>
											{/if}
										{/each}
									</div>
								{/if}
							</div>
						{/if}
					</article>
				{/each}
			</div>
		</section>
	{:else}
		<div class="rounded-2xl border border-[#dce4f0] bg-[#f8faff] p-8 text-center space-y-1.5">
			<p class="text-sm font-semibold text-[#0b1c30]">Ready to scan AUC Banner</p>
			<p class="text-xs text-[#515f74] max-w-xl mx-auto">
				Enter at least one AUC course code or title above (for example, <span class="font-mono-num font-semibold text-[#0b1c30]">CSCE 3201</span> or <span class="font-mono-num font-semibold text-[#0b1c30]">ECON 2011</span>), choose a partner scope, and click <strong>Find Matching Universities</strong>.
			</p>
		</div>
	{/if}
</div>
