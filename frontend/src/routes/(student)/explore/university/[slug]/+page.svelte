<script lang="ts">
	import { onMount } from 'svelte';
	import { page } from '$app/state';
	import UniversityDetailView from '#lib/components/shared/UniversityDetailView.svelte';
	import Icon from '#lib/components/student/Icon.svelte';
	import { catalog } from '#lib/explore/catalog.svelte.ts';
	import { fromStudentUniversityRecord } from '#lib/explore/detail.ts';
	import { evaluateUniversityEligibility } from '#lib/explore/eligibility.ts';
	import {
		eligibilityPillTone,
		loadUniversityMedia,
		type UniversityMediaMap
	} from '#lib/explore/media.ts';
	import {
		daysLeft,
		demoMetrics,
		formatDeadline,
		formatUsd,
		SAMPLE_METRICS_NOTE
	} from '#lib/explore/metrics.ts';
	import {
		loadQsRankings,
		qsDisplay,
		rememberUniversity,
		loadSimilarUniversities,
		type QsMatches,
		type SimilarUniversity
	} from '#lib/explore/universities.ts';
	import { discovery } from '#lib/student/discovery.svelte.ts';
	import { store } from '#lib/student/store.svelte.ts';

	let rankings = $state<QsMatches>({});
    let similar = $state<SimilarUniversity[]>([]);
    let similarLoading = $state(false);
    let similarError = $state('');
	let universityMedia = $state<UniversityMediaMap>({});
	let extrasLoaded = $state(false);
	let error = $state('');

	const slug = $derived(page.params.slug ?? '');
	const uni = $derived(catalog.status === 'ready' ? (catalog.bySlug(slug) ?? null) : null);
	const loading = $derived(
		catalog.status === 'idle' ||
			catalog.status === 'loading' ||
			(!extrasLoaded && !error && catalog.status !== 'error')
	);

	const detail = $derived(uni ? fromStudentUniversityRecord(uni) : null);
	const metrics = $derived(
		uni ? demoMetrics(uni, store.eligibilityProfile, store.application.budget) : null
	);
	const eligibility = $derived(
		uni ? evaluateUniversityEligibility(uni, store.eligibilityProfile) : null
	);

	function toggleSave() {
		if (!uni) return;
		const saved = discovery.toggleSaved(uni.slug);
		store.showToast(saved ? 'Saved to your list.' : 'Removed from your list.');
	}

	function toggleCompare() {
		if (!uni) return;
		if (discovery.isCompared(uni.slug)) {
			discovery.toggleCompare(uni.slug);
			return;
		}
		if (!discovery.toggleCompare(uni.slug)) {
			store.showToast('You can compare up to three universities at a time.');
		}
	}

	$effect(() => {
		if (uni) rememberUniversity(uni.slug);
	});

	onMount(async () => {
		try {
			const [, qs, mediaMap] = await Promise.all([
				catalog.load(),
				loadQsRankings(),
				loadUniversityMedia().catch(() => ({}))
			]);
			rankings = qs;
			universityMedia = mediaMap;
			if (catalog.status === 'error' && catalog.error) {
				error = catalog.error;
			}
		} catch (err) {
			error = err instanceof Error ? err.message : 'Unable to load university';
		} finally {
			extrasLoaded = true;
		}
	});

// Load suggestions when the selected university changes.
$effect(() => {
    const currentSlug = slug;

    if (!uni) return;

    let cancelled = false;

    similar = [];
    similarError = '';
    similarLoading = true;

    loadSimilarUniversities(currentSlug)
        .then((results) => {
            if (!cancelled) similar = results;
        })
        .catch(() => {
            if (!cancelled) {
                similarError = 'Could not load suggestions';
            }
        })
        .finally(() => {
            if (!cancelled) similarLoading = false;
        });

    return () => {
        cancelled = true;
    };
});

</script>

<svelte:head>
	<title>{uni?.official_name.value ?? 'University Details'} · AUC Exchange</title>
</svelte:head>

{#if loading || error || !uni || !detail}
	<div aria-hidden="true" class="fixed inset-0 z-0 pointer-events-none overflow-hidden">
		<div
			class="absolute -top-28 -right-24 w-[420px] h-[420px] rounded-full uni-bubble-a uni-bubble-ring"
		></div>
		<div class="absolute top-20 right-36 w-[180px] h-[180px] rounded-full uni-bubble-b"></div>
		<div class="absolute top-[42%] -left-24 w-[320px] h-[320px] rounded-full uni-bubble-b"></div>
		<div
			class="absolute bottom-8 -left-10 md:left-[185px] w-[290px] h-[290px] rounded-full uni-bubble-a uni-bubble-ring"
		></div>
		<div
			class="absolute -bottom-36 right-[14%] w-[440px] h-[440px] rounded-full uni-bubble-c uni-bubble-ring"
		></div>
	</div>

	<section class="relative z-10 space-y-5 pb-10">
		<a
			href="/explore"
			class="inline-flex items-center gap-2 text-sm font-semibold text-[#003ea8] hover:underline"
		>
			<Icon name="arrow-left" class="w-4 h-4" />
			Back to Explore Universities
		</a>
		{#if loading}
			<div class="h-60 rounded-2xl bg-white border border-[#c6c6cd]/50 animate-pulse"></div>
		{:else if error}
			<div role="alert" class="rounded-xl border border-red-200 bg-red-50 p-4 text-red-800">
				{error}
			</div>
		{:else}
			<div class="rounded-xl bg-white border border-[#c6c6cd]/50 p-8">
				<h1 class="text-xl font-bold">University not found</h1>
				<p class="mt-2 text-[#515f74]">
					This university is not in the currently loaded partner dataset.
				</p>
			</div>
		{/if}
	</section>
{:else}
	<UniversityDetailView
		{detail}
		media={universityMedia[uni.slug]}
		qsMatch={rankings[uni.slug]}
		crumbs={['Discover', 'Explore Universities', 'University Details']}
		backLabel="Back to Explore Universities"
		backHref="/explore"
	>
		{#snippet heroActions()}
			<div class="flex flex-wrap gap-2">
				<button
					type="button"
					onclick={toggleSave}
					aria-pressed={discovery.isSaved(uni.slug)}
					class="rounded-xl px-4 py-2.5 text-xs font-semibold inline-flex items-center gap-1.5 cursor-pointer uni-hero-btn {discovery.isSaved(
						uni.slug
					)
						? 'uni-hero-btn-active'
						: ''}"
				>
					<Icon name="saved" class="w-3.5 h-3.5" />
					{discovery.isSaved(uni.slug) ? 'Saved' : 'Save'}
				</button>
				<button
					type="button"
					onclick={toggleCompare}
					aria-pressed={discovery.isCompared(uni.slug)}
					class="rounded-xl px-4 py-2.5 text-xs font-semibold inline-flex items-center gap-1.5 cursor-pointer uni-hero-btn {discovery.isCompared(
						uni.slug
					)
						? 'uni-hero-btn-active'
						: ''}"
				>
					<Icon name="compare" class="w-3.5 h-3.5" />
					{discovery.isCompared(uni.slug) ? 'In compare' : 'Compare'}
				</button>
			</div>
			<div class="flex flex-wrap gap-2 lg:justify-end">
				<a
					href={`/courses?university=${encodeURIComponent(uni.slug)}`}
					class="rounded-xl px-4 py-2.5 text-xs font-semibold inline-flex items-center gap-1.5 uni-hero-btn"
				>
					<Icon name="book" class="w-3.5 h-3.5" />
					Transferable courses
				</a>
				{#if uni.official_website_url.value}
					<a
						target="_blank"
						rel="noopener noreferrer"
						href={uni.official_website_url.value}
						class="shrink-0 rounded-xl px-4 py-2.5 text-xs font-semibold inline-flex items-center uni-hero-btn-primary"
					>
						Official website ↗
					</a>
				{/if}
			</div>
		{/snippet}

		{#snippet sidebar()}

<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 space-y-4">

    <h2 class="text-lg font-bold">
        Universities Like This One
    </h2>

    <p class="text-sm text-[#515f74]">
        Explore universities with similar exchange opportunities.
    </p>

    {#if similarLoading}
        <p class="text-sm">Finding similar universities...</p>

    {:else if similarError}
        <p class="text-sm text-red-600">{similarError}</p>

    {:else if similar.length === 0}
        <p class="text-sm">No similar universities found.</p>

    {:else}
        {#each similar as rec (rec.slug)}
            <a
                href={`/explore/university/${encodeURIComponent(rec.slug)}`}
                class="block rounded-xl border border-[#dce4f0] p-3 hover:bg-[#eff4ff]"
            >
                <div class="flex justify-between gap-3">
                    <div>
                        <h3 class="text-sm font-semibold">
                            {rec.name}
                        </h3>

                        <p class="text-xs text-[#515f74]">
                            {rec.city}, {rec.country}
                        </p>
                    </div>

                    <span class="shrink-0 text-sm font-bold text-[#003ea8]">
                        {Math.round(rec.score)}%
                    </span>
                </div>

                <p class="mt-2 text-xs text-[#515f74]">
                    {rec.reasons.slice(0, 2).join(' · ')}
                </p>

                {#if rec.comparedWeight < 70}
                    <p class="mt-1 text-xs text-amber-700">
                        Limited comparable information
                    </p>
                {/if}
            </a>
        {/each}
    {/if}

    <p class="text-xs text-[#657087]">
        Similarity does not guarantee exchange eligibility.
    </p>

</section>

			{#if eligibility}
				{@const eligTone = eligibilityPillTone(eligibility.status)}
				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 space-y-3">
					<div class="flex items-center justify-between gap-2">
						<h2 class="font-bold text-base text-[#0b1c30]">Your eligibility</h2>
						<span
							class="uni-banner-pill inline-flex items-center gap-1.5 rounded-full px-2.5 py-1 text-[11px] font-semibold {eligTone.textClass}"
						>
							<span class="w-1.5 h-1.5 rounded-full {eligTone.dotClass}"></span>
							{eligibility.label}
						</span>
					</div>
					{#if eligibility.reasons.length > 0}
						<ul class="space-y-1.5 text-xs text-[#ba1a1a]">
							{#each eligibility.reasons as reason (reason)}
								<li class="flex items-start gap-2">
									<Icon name="x" class="w-3.5 h-3.5 mt-0.5 shrink-0" strokeWidth={2.4} />
									<span>{reason}</span>
								</li>
							{/each}
						</ul>
					{:else}
						<p class="text-xs text-[#515f74] leading-relaxed">{eligibility.reason}</p>
					{/if}
					<a href="/profile" class="inline-block text-xs font-semibold text-[#003ea8] hover:underline">
						{store.hasEligibilityProfile ? 'Update eligibility profile' : 'Complete eligibility profile'}
					</a>
				</section>
			{/if}

			{#if metrics}
				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 space-y-3">
					<div class="flex items-center justify-between gap-2">
						<h2 class="font-bold text-base">Sample comparison data</h2>
					</div>
					<dl class="grid grid-cols-2 gap-2 text-xs">
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">Fit score</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">{metrics.fit}%</dd>
						</div>
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">Semester cost</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">
								{formatUsd(metrics.semesterCostUsd)}
							</dd>
						</div>
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">Deadline</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">
								{formatDeadline(metrics.deadline)}
							</dd>
							<dd class="text-[11px] text-[#515f74]">
								{daysLeft(metrics.deadline) < 0 ? 'Closed' : `${daysLeft(metrics.deadline)} days left`}
							</dd>
						</div>
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">Seats</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">{metrics.seats}</dd>
						</div>
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">GPA needed</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">
								{metrics.gpaRequired.toFixed(2)}
							</dd>
						</div>
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">IELTS</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">
								{metrics.ielts.toFixed(1)}
							</dd>
						</div>
					</dl>
					<p class="text-[11px] text-[#657087]">{SAMPLE_METRICS_NOTE}</p>
				</section>
			{/if}

			<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 space-y-4">
				<h2 class="font-bold text-base">Planning your exchange</h2>
				<p class="text-sm text-[#515f74]">
					Review the university information, then select your three preferences in the application form.
				</p>
				<a
					href="/apply?step=3"
					class="w-full inline-flex items-center justify-center gap-2 rounded-xl px-4 py-3 text-sm font-semibold uni-primary-pill"
				>
					Go to preferences
					<Icon name="arrow-right" class="w-4 h-4" />
				</a>
			</section>

			<section class="rounded-2xl border border-[#c6c6cd]/50 bg-[#eff4ff] p-5 space-y-2">
				<div class="font-bold text-sm flex items-center gap-2">
					<Icon name="alert" class="w-4 h-4" />
					Confirm details with IPSO
				</div>
				<p class="text-sm text-[#515f74]">
					Academic information and course restrictions are provided for reference. IPSO and the host
					university must confirm the latest requirements and seat availability.
				</p>
			</section>

			<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 space-y-2">
				<h2 class="font-bold text-sm">QS World University Ranking (2027)</h2>
				<p class="text-lg font-bold text-[#0b1c30]">{qsDisplay(rankings[uni.slug])}</p>
				<p class="text-xs text-[#515f74]">
					{rankings[uni.slug]
						? `QS 2027 source name: ${rankings[uni.slug].name}. Ranking taken from the supplied QS spreadsheet.`
						: 'No confirmed name match in the supplied QS 2027 top-1,500 list. This is not proof the institution is unranked; alternative or parent institution names may need review.'}
				</p>
				<a
					class="inline-block text-sm font-semibold text-[#003ea8] hover:underline"
					href="https://www.topuniversities.com/world-university-rankings"
					target="_blank"
					rel="noopener noreferrer"
				>
					View official QS rankings ↗
				</a>
			</section>
		{/snippet}
	</UniversityDetailView>
{/if}
