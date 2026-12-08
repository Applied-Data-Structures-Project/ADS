<script lang="ts">
	// Ephemeral, advisory-only AI Catalog Search Guide.
	// Deliberately NEVER stores results in SQLite or localStorage and NEVER auto-adds courses
	// to the student's Draft List — serves only as a guided starting point for manual verification.
	import Icon from '#lib/components/student/Icon.svelte';
	import { auth } from '#lib/auth/store.svelte.ts';
	import type { UniversityRecord } from '#lib/explore/universities.ts';
	import type {
		AiCandidateCourse,
		AiEquivalencyResult,
		EvidenceQuality,
		MatchStrength
	} from '#lib/server/aiEquivalencyLogic.ts';

	interface Props {
		university: UniversityRecord;
		studyTerm: string;
		initialCourseQuery: string;
		bannerUnmapped?: boolean;
	}

	let {
		university,
		studyTerm,
		initialCourseQuery,
		bannerUnmapped = false
	}: Props = $props();

	let panelOpen = $state(false);
	let aucCourseInput = $state('');
	let aucSyllabusInput = $state('');
	let userEditedCourse = $state(false);
	let acknowledged = $state(false);
	let loading = $state(false);
	let error = $state('');
	let result = $state<AiEquivalencyResult | null>(null);
	let sourcesOpen = $state(false);

	let activeController: AbortController | null = null;
	let lastSlug = '';

	const universityName = $derived(university.official_name.value || university.slug);
	const catalogUrl = $derived(university.course_catalog_url.value || '');
	const fallbackUrl = $derived(
		university.course_catalog_url.value ||
			university.exchange_page_url.value ||
			university.official_website_url.value ||
			''
	);

	// Reset transient research state and abort in-flight calls whenever the student changes universities.
	$effect(() => {
		const slug = university.slug;
		if (slug !== lastSlug) {
			lastSlug = slug;
			activeController?.abort();
			activeController = null;
			loading = false;
			panelOpen = false;
			result = null;
			error = '';
			acknowledged = false;
			sourcesOpen = false;
			userEditedCourse = false;
			aucSyllabusInput = '';
			aucCourseInput = initialCourseQuery;
		}
	});

	// Keep AUC course pre-filled from the search box unless the user manually edited the field.
	$effect(() => {
		const q = initialCourseQuery;
		if (!userEditedCourse) {
			aucCourseInput = q;
		}
	});

	function strengthBadge(strength: MatchStrength): { label: string; classes: string } {
		if (strength === 'strong') {
			return {
				label: 'Strong syllabus overlap',
				classes: 'bg-[#f0fdf4] border-[#bbf7d0] text-[#15803d]'
			};
		}
		if (strength === 'moderate') {
			return {
				label: 'Moderate overlap',
				classes: 'bg-[#eff4ff] border-[#b8cbe9] text-[#314c76]'
			};
		}
		return {
			label: 'Partial lead',
			classes: 'bg-amber-50 border-amber-200 text-[#b45309]'
		};
	}

	function evidenceLabel(evidence: EvidenceQuality): string {
		if (evidence === 'full_syllabus') return 'Full syllabus read';
		if (evidence === 'catalog_description') return 'Catalog description only';
		return 'Limited public info';
	}

	function cancelSearch() {
		activeController?.abort();
		activeController = null;
		loading = false;
	}

	async function runAiSearch(e?: Event) {
		e?.preventDefault();
		const course = aucCourseInput.trim();
		if (!acknowledged || course.length < 2 || loading) return;

		activeController?.abort();
		const controller = new AbortController();
		activeController = controller;

		result = null;
		loading = true;
		error = '';

		try {
			const res = await fetch('/api/transfer-equivalencies/ai-search', {
				method: 'POST',
				headers: {
					'Content-Type': 'application/json',
					'X-User-Email': auth.email
				},
				signal: controller.signal,
				body: JSON.stringify({
					universitySlug: university.slug,
					universityName,
					country: university.country.value ?? undefined,
					studyTerm: studyTerm.trim() || 'Fall 2027',
					courseCatalogUrl: university.course_catalog_url.value ?? undefined,
					exchangePageUrl: university.exchange_page_url.value ?? undefined,
					officialWebsiteUrl: university.official_website_url.value ?? undefined,
					creditSystem: university.credit_system_and_load.value ?? undefined,
					instructionLanguages: university.instruction_languages.value ?? undefined,
					aucCourse: course,
					aucSyllabus: aucSyllabusInput.trim() || undefined,
					acknowledgedDisclaimer: acknowledged
				})
			});

			const rawText = await res.text();
			let data: unknown = null;
			try {
				data = rawText ? JSON.parse(rawText) : null;
			} catch {
				data = null;
			}

			if (!res.ok) {
				const msg = (data as { error?: string } | null)?.error;
				throw new Error(msg ?? `AI search failed (HTTP ${res.status}).`);
			}

			result = data as AiEquivalencyResult;
			sourcesOpen = false;
		} catch (err) {
			if (err instanceof DOMException && err.name === 'AbortError') return;
			error = err instanceof Error ? err.message : 'Could not run AI catalog search.';
		} finally {
			if (activeController === controller) {
				activeController = null;
				loading = false;
			}
		}
	}

	function candidateLinkLabel(c: AiCandidateCourse): string {
		return c.urlStatus === 'verified_visited'
			? 'Open Course Page to Verify ↗'
			: 'Open Official Host Catalog ↗';
	}
</script>

<div class="rounded-2xl border border-[#dce4f0] bg-[#f8faff] p-4 space-y-4">
	{#if !panelOpen}
		<div class="flex flex-col sm:flex-row sm:items-center justify-between gap-3">
			<div class="space-y-1">
				<div class="flex items-center gap-2 flex-wrap">
					<span class="rounded-md border border-amber-200 bg-amber-50 px-2 py-0.5 text-[10px] font-bold uppercase tracking-wider text-[#b45309]">
						Advisory Only · Not Approved
					</span>
					<h3 class="text-sm font-bold text-[#0b1c30]">
						{bannerUnmapped
							? 'No Banner TEC database available for this partner'
							: 'Course not found in AUC Banner TEC?'}
					</h3>
				</div>
				<p class="text-xs text-[#515f74] leading-relaxed">
					Use our optional AI Catalog Guide to scan <strong class="text-[#0b1c30]">{universityName}</strong>&apos;s
					latest public catalog by syllabus criteria and get starting leads to verify yourself.
				</p>
			</div>

			<div class="flex flex-wrap items-center gap-2 shrink-0">
				{#if catalogUrl}
					<a
						href={catalogUrl}
						target="_blank"
						rel="noopener noreferrer"
						class="h-9 px-3 rounded-xl border border-[#c6c6cd]/60 bg-white hover:bg-[#eff4ff] text-xs font-semibold text-[#0b1c30] inline-flex items-center gap-1"
					>
						Host catalog ↗
					</a>
				{/if}
				<button
					type="button"
					onclick={() => (panelOpen = true)}
					class="h-9 px-3.5 rounded-xl bg-[#131b2e] hover:bg-[#1e293b] text-white text-xs font-semibold inline-flex items-center gap-1.5 cursor-pointer"
				>
					<Icon name="globe" class="w-3.5 h-3.5" />
					Open AI Catalog Guide
				</button>
			</div>
		</div>
	{:else if loading}
		<!-- COMPACT LOADING STATE (INPUT FORM HIDDEN) -->
		<div class="space-y-3">
			<div class="flex items-start justify-between gap-3">
				<div class="space-y-1 min-w-0">
					<div class="flex items-center gap-2 flex-wrap">
						<h3 class="text-sm font-bold text-[#0b1c30]">Searching Host Catalog…</h3>
						<span class="rounded-md border border-amber-200 bg-amber-50 px-2 py-0.5 text-[10px] font-bold uppercase tracking-wider text-[#b45309]">
							Advisory Only
						</span>
					</div>
					<p class="text-xs text-[#515f74] leading-relaxed">
						Scanning <strong class="text-[#0b1c30]">{universityName}</strong>&apos;s latest public catalog and comparing syllabi for
						<strong class="text-[#0b1c30]">{aucCourseInput.trim()}</strong>…
					</p>
				</div>
				<button
					type="button"
					onclick={cancelSearch}
					class="h-8 px-3 rounded-lg border border-[#c6c6cd]/60 bg-white hover:bg-[#eff4ff] text-xs font-semibold text-[#0b1c30] cursor-pointer shrink-0"
				>
					Cancel
				</button>
			</div>

			<div class="space-y-2">
				<div class="h-16 rounded-xl border border-[#c6c6cd]/40 bg-white animate-pulse"></div>
				<div class="h-16 rounded-xl border border-[#c6c6cd]/40 bg-white animate-pulse"></div>
			</div>
		</div>
	{:else if result}
		<!-- TRANSIENT ADVISORY RESULTS (INPUT FORM HIDDEN) -->
		<div class="space-y-3">
			<div class="flex flex-wrap items-center justify-between gap-2">
				<div class="flex flex-wrap items-center gap-2">
					<h3 class="text-sm font-bold text-[#0b1c30]">AI Catalog Guide · Results</h3>
					<span class="rounded-lg border border-amber-200 bg-amber-50 px-2 py-0.5 text-[10px] font-bold text-[#b45309] inline-flex items-center gap-1">
						<Icon name="alert" class="w-3 h-3" />
						Unverified · Not Saved
					</span>
				</div>

				<div class="flex items-center gap-2 shrink-0">
					<button
						type="button"
						onclick={() => {
							result = null;
							error = '';
							sourcesOpen = false;
						}}
						class="h-8 px-3 rounded-lg border border-[#c6c6cd]/60 bg-white hover:bg-[#eff4ff] text-xs font-semibold text-[#0b1c30] cursor-pointer"
					>
						Edit / New Search
					</button>
					<button
						type="button"
						onclick={() => {
							cancelSearch();
							panelOpen = false;
						}}
						aria-label="Close AI Catalog Guide"
						class="text-xs font-semibold text-[#515f74] hover:text-[#0b1c30] inline-flex items-center gap-1 cursor-pointer"
					>
						<Icon name="x" class="w-3.5 h-3.5" /> Close
					</button>
				</div>
			</div>

			<!-- COMPACT ADVISORY REMINDER STRIP -->
			<div
				role="alert"
				class="rounded-xl border border-amber-200 bg-amber-50 px-3.5 py-2.5 text-xs text-amber-900 flex items-start gap-2 leading-relaxed"
			>
				<Icon name="alert" class="w-4 h-4 shrink-0 text-[#b45309] mt-0.5" />
				<span>
					<strong>NOT Approved by AUC Transfer Credit — Advisory Only.</strong> Fact-check official syllabi and confirm approval with your academic advisor and the Registrar before selecting courses.
				</span>
			</div>

			<div class="flex justify-end">
				<span class="text-[11px] text-[#657087] font-mono-num">
					{result.model}{result.cached ? ' · cached (20m)' : ''}
				</span>
			</div>

				<!-- AUC BASELINE + CATALOG ACCESS -->
				<div class="rounded-xl border border-[#dce4f0] bg-white p-3.5 space-y-2 text-xs">
					<div class="flex flex-wrap items-center justify-between gap-2">
						<span class="font-bold text-[#0b1c30]">AUC Course Criteria: {result.aucBaseline.courseLabel}</span>
						<span class="rounded bg-[#eff4ff] px-2 py-0.5 text-[10px] font-semibold text-[#314c76]">
							{result.aucBaseline.sourceType === 'student_syllabus'
								? 'Using your pasted syllabus'
								: result.aucBaseline.sourceType === 'auc_catalog'
									? 'Using catalog.aucegypt.edu'
									: 'Course title only'}
						</span>
					</div>
					<p class="text-[#515f74] leading-relaxed">{result.aucBaseline.summary}</p>
					{#if result.catalogAccessNote}
						<p class="text-[11px] text-[#515f74] border-t border-[#dce4f0] pt-2">
							<strong class="text-[#0b1c30]">Catalog Note:</strong> {result.catalogAccessNote}
						</p>
					{/if}
				</div>

				{#if result.candidates.length === 0}
					<div class="rounded-xl border border-[#dce4f0] bg-white p-4 text-center space-y-2">
						<p class="text-xs font-semibold text-[#0b1c30]">
							No credible public course match could be confirmed automatically
						</p>
						<p class="text-xs text-[#515f74]">
							This host catalog may be behind a login or organize courses differently. Check the official partner catalog link directly.
						</p>
						{#if fallbackUrl}
							<a
								href={fallbackUrl}
								target="_blank"
								rel="noopener noreferrer"
								class="inline-flex items-center gap-1 text-xs font-semibold text-[#003ea8] hover:underline"
							>
								Open {universityName} catalog ↗
							</a>
						{/if}
					</div>
				{:else}
					<div class="space-y-3">
						{#each result.candidates as candidate, idx (`${candidate.hostCourseCode}-${idx}`)}
							{@const badge = strengthBadge(candidate.matchStrength)}
							<article class="rounded-xl border border-[#dce4f0] bg-white p-4 space-y-3">
								<div class="flex flex-wrap items-start justify-between gap-2">
									<div class="space-y-1 min-w-0">
										<div class="flex items-center gap-1.5 flex-wrap">
											{#if candidate.hostCourseCode}
												<span class="rounded bg-[#0b1c30] text-white px-2 py-0.5 text-[11px] font-bold font-mono-num">
													{candidate.hostCourseCode}
												</span>
											{/if}
											<span class="rounded border px-2 py-0.5 text-[10px] font-bold {badge.classes}">
												{badge.label}
											</span>
											<span class="rounded border border-[#dce4f0] bg-[#f8faff] px-2 py-0.5 text-[10px] font-medium text-[#515f74]">
												{evidenceLabel(candidate.evidenceQuality)}
											</span>
										</div>
										<h4 class="text-sm font-bold text-[#0b1c30] leading-snug">
											{candidate.hostCourseTitle}
										</h4>
									</div>
								</div>

								<div class="flex flex-wrap gap-2 text-[11px] text-[#515f74]">
									<span><strong class="text-[#0b1c30]">Credits:</strong> {candidate.creditsOrEcts}</span>
									<span>·</span>
									<span><strong class="text-[#0b1c30]">Term:</strong> {candidate.termOffered}</span>
									<span>·</span>
									<span><strong class="text-[#0b1c30]">Language:</strong> {candidate.languageOfInstruction}</span>
								</div>

								{#if candidate.rationale}
									<p class="text-xs text-[#233853] leading-relaxed">{candidate.rationale}</p>
								{/if}

								<div class="grid grid-cols-1 md:grid-cols-2 gap-2.5 text-xs">
									<div class="rounded-lg border border-[#bbf7d0] bg-[#f0fdf4] p-2.5 space-y-1">
										<div class="font-bold text-[#15803d] text-[11px] uppercase tracking-wider">
											Syllabus Overlap
										</div>
										{#if candidate.overlapTopics.length > 0}
											<ul class="list-disc pl-4 space-y-0.5 text-[#0b1c30]">
												{#each candidate.overlapTopics as topic, tIdx (tIdx)}
													<li>{topic}</li>
												{/each}
											</ul>
										{:else}
											<p class="text-[#515f74]">Not detailed publicly — verify syllabus.</p>
										{/if}
									</div>

									<div class="rounded-lg border border-amber-200 bg-amber-50 p-2.5 space-y-1">
										<div class="font-bold text-[#b45309] text-[11px] uppercase tracking-wider">
											Gaps / Items to Verify
										</div>
										{#if candidate.gapTopics.length > 0}
											<ul class="list-disc pl-4 space-y-0.5 text-amber-900">
												{#each candidate.gapTopics as gap, gIdx (gIdx)}
													<li>{gap}</li>
												{/each}
											</ul>
										{:else}
											<p class="text-amber-900">Compare full weekly outline with your advisor.</p>
										{/if}
									</div>
								</div>

								{#if candidate.creditAndLevelNotes}
									<p class="text-[11px] text-[#515f74]">
										<strong class="text-[#0b1c30]">Credits &amp; Level Check:</strong>
										{candidate.creditAndLevelNotes}
									</p>
								{/if}

								<div class="flex flex-wrap items-center justify-between gap-2 pt-1 border-t border-[#dce4f0]">
									{#if candidate.sourceUrl}
										<a
											href={candidate.sourceUrl}
											target="_blank"
											rel="noopener noreferrer"
											class="text-xs font-semibold text-[#003ea8] hover:underline inline-flex items-center gap-1"
										>
											{candidateLinkLabel(candidate)}
										</a>
									{/if}
									<span class="text-[11px] text-[#657087]">
										{candidate.urlStatus === 'verified_visited'
											? 'URL inspected during search'
											: 'Verify course code directly in catalog'}
									</span>
								</div>
							</article>
						{/each}
					</div>
				{/if}

				{#if result.visitedSources.length > 0}
					<details bind:open={sourcesOpen} class="rounded-xl border border-[#dce4f0] bg-white px-3.5 py-2.5 text-xs">
						<summary class="cursor-pointer font-semibold text-[#0b1c30]">
							Sources inspected by AI ({result.visitedSources.length})
						</summary>
						<ul class="mt-2 space-y-1 list-disc pl-4 text-[#515f74]">
							{#each result.visitedSources as src (src.url)}
								<li class="break-all">
									<a
										href={src.url}
										target="_blank"
										rel="noopener noreferrer"
										class="text-[#003ea8] hover:underline"
									>
										{src.title || src.url}
									</a>
								</li>
							{/each}
						</ul>
					</details>
				{/if}

				<p class="text-[11px] text-[#515f74] leading-relaxed">
					Found a legitimate equivalent after verifying its official syllabus? Enter it manually in
					<strong class="text-[#0b1c30]">Section 3 (Draft List of Courses)</strong> on the right for
					advisor evaluation.
				</p>
			</div>
	{:else}
		<!-- PRE-SEARCH HEADER + WARNING + INPUT FORM -->
		<div class="flex items-start justify-between gap-3">
			<div class="space-y-1">
				<div class="flex items-center gap-2 flex-wrap">
					<h3 class="text-sm font-bold text-[#0b1c30]">AI Catalog Search Guide</h3>
					<span class="rounded-md border border-amber-200 bg-amber-50 px-2 py-0.5 text-[10px] font-bold uppercase tracking-wider text-[#b45309]">
						Not Stored · Unverified
					</span>
				</div>
				<p class="text-xs text-[#515f74]">
					Searches <strong class="text-[#0b1c30]">{universityName}</strong>&apos;s most recent public catalog
					for syllabus leads matching your AUC course.
				</p>
			</div>
			<button
				type="button"
				onclick={() => {
					cancelSearch();
					panelOpen = false;
				}}
				aria-label="Close AI Catalog Guide"
				class="text-xs font-semibold text-[#515f74] hover:text-[#0b1c30] inline-flex items-center gap-1 cursor-pointer shrink-0"
			>
				<Icon name="x" class="w-3.5 h-3.5" /> Close
			</button>
		</div>

		<!-- LARGE CLEAR TRANSFER CREDIT WARNING -->
		<div
			role="alert"
			class="rounded-xl border-2 border-amber-200 bg-amber-50 p-4 space-y-2 text-amber-900"
		>
			<div class="flex items-center gap-2">
				<Icon name="alert" class="w-5 h-5 shrink-0 text-[#b45309]" />
				<span class="text-xs sm:text-sm font-extrabold uppercase tracking-wide">
					NOT Approved by AUC Transfer Credit — Advisory Starting Point Only
				</span>
			</div>
			<ul class="text-xs leading-relaxed space-y-1 list-disc pl-5">
				<li>
					Results are generated by an AI agent browsing public websites and are
					<strong>not</strong> official Transfer Credit equivalencies.
				</li>
				<li>
					Public catalogs may be outdated or lack full weekly syllabi. You
					<strong>must fact-check</strong> the official syllabus and confirm prerequisites, credits,
					and level directly.
				</li>
				<li>
					These leads are <strong>never saved</strong> and cannot substitute for formal approval from
					your academic advisor and the Registrar&apos;s Transfer Credit Unit.
				</li>
			</ul>
		</div>

		<!-- INPUT FORM -->
		<form onsubmit={runAiSearch} class="space-y-3">
			<div>
				<label for="ai-auc-course" class="block text-xs font-semibold text-[#0b1c30] mb-1">
					AUC Course Code &amp; Title <span class="text-[#ba1a1a]">*</span>
				</label>
				<input
					id="ai-auc-course"
					type="text"
					bind:value={aucCourseInput}
					oninput={() => (userEditedCourse = true)}
					placeholder="e.g. CSCE 3201 Analysis and Design of Algorithms"
					maxlength="160"
					class="w-full h-10 px-3 rounded-xl border border-[#c6c6cd]/60 bg-white text-xs sm:text-sm text-[#0b1c30] focus:outline-none focus:border-black"
				/>
			</div>

			<div>
				<div class="flex items-center justify-between gap-2 mb-1">
					<label for="ai-auc-syllabus" class="text-xs font-semibold text-[#0b1c30]">
						AUC Course Syllabus / Topics &amp; Outcomes
						<span class="font-normal text-[#515f74]">(optional, recommended)</span>
					</label>
					<span class="text-[11px] font-mono-num text-[#657087]">
						{aucSyllabusInput.length} / 6000
					</span>
				</div>
				<textarea
					id="ai-auc-syllabus"
					bind:value={aucSyllabusInput}
					maxlength="6000"
					rows={4}
					placeholder="Paste key syllabus topics, learning outcomes, textbook coverage, or prerequisites for a much sharper syllabus-to-syllabus comparison. If left empty, the AI checks catalog.aucegypt.edu's public course description."
					class="w-full p-3 rounded-xl border border-[#c6c6cd]/60 bg-white text-xs text-[#0b1c30] leading-relaxed focus:outline-none focus:border-black"
				></textarea>
			</div>

			<label class="flex items-start gap-2.5 rounded-xl border border-[#dce4f0] bg-white p-3 text-xs text-[#0b1c30] cursor-pointer select-none">
				<input
					type="checkbox"
					bind:checked={acknowledged}
					class="mt-0.5 accent-[#131b2e] shrink-0"
				/>
				<span class="leading-relaxed">
					I understand that this AI search is <strong>NOT approved by AUC Transfer Credit</strong>,
					is strictly an advisory starting point, and that I must fact-check every course against
					official syllabi and consult my advisor.
				</span>
			</label>

			<div class="flex flex-wrap items-center gap-2">
				<button
					type="submit"
					disabled={!acknowledged || aucCourseInput.trim().length < 2 || loading}
					class="h-10 px-4 rounded-xl bg-[#0b1c30] hover:bg-[#233853] text-white text-xs font-semibold inline-flex items-center gap-1.5 cursor-pointer disabled:opacity-50 disabled:cursor-not-allowed"
				>
					<Icon name="search" class="w-3.5 h-3.5" />
					Search Host Catalog with AI
				</button>
			</div>
		</form>

		<!-- ERROR STATE -->
		{#if error}
			<div
				role="alert"
				class="rounded-xl border border-red-200 bg-red-50 px-3.5 py-2.5 text-xs text-red-800 flex flex-wrap items-center justify-between gap-2"
			>
				<span>{error}</span>
				{#if fallbackUrl}
					<a
						href={fallbackUrl}
						target="_blank"
						rel="noopener noreferrer"
						class="font-semibold underline shrink-0"
					>
						Open host website ↗
					</a>
				{/if}
			</div>
		{/if}
	{/if}
</div>
