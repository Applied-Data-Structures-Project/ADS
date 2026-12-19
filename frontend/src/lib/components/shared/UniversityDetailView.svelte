<script lang="ts">
	import type { Snippet } from 'svelte';
	import Icon from '#lib/components/student/Icon.svelte';
	import PageHeader from '#lib/components/student/PageHeader.svelte';
	import { parseDetailLines, type UniversityDetailData } from '#lib/explore/detail.ts';
	import {
		resolveCampusImage,
		resolveLogo,
		universityMonogram,
		type UniversityMedia
	} from '#lib/explore/media.ts';
	import { qsDisplay, shown, statusLabel, type QsMatch } from '#lib/explore/universities.ts';

	interface Props {
		detail: UniversityDetailData;
		media?: UniversityMedia;
		qsMatch?: QsMatch;
		crumbs: string[];
		backLabel: string;
		backHref?: string;
		onBack?: () => void;
		heroActions: Snippet;
		sidebar: Snippet;
	}

	let {
		detail,
		media,
		qsMatch,
		crumbs,
		backLabel,
		backHref,
		onBack,
		heroActions,
		sidebar
	}: Props = $props();

	const tabs = [
		{ id: 'overview', label: 'Overview' },
		{ id: 'academics', label: 'Academics & requirements' },
		{ id: 'living', label: 'Living abroad' },
		{ id: 'resources', label: 'Links & resources' }
	] as const;

	let tab = $state<'overview' | 'academics' | 'living' | 'resources'>('overview');
	let campusLoadFailed = $state(false);
	let logoLoadFailed = $state(false);

	const campusSrc = $derived(resolveCampusImage(media));
	const logoSrc = $derived(resolveLogo(media));
	const showCampusImage = $derived(Boolean(campusSrc) && !campusLoadFailed);
	const showLogoImage = $derived(Boolean(logoSrc) && !logoLoadFailed);

	$effect.pre(() => {
		void detail.slug;
		campusLoadFailed = false;
		logoLoadFailed = false;
		tab = 'overview';
	});

	function formatList(items: string[]): string {
		return items.length > 0 ? items.join(', ') : 'Not available';
	}
</script>

{#snippet readableDetails(value: string | null | undefined)}
	<div class="mt-2 space-y-2">
		{#each parseDetailLines(value) as line}
			<div class="rounded-lg border border-[#dce4f0] bg-[#f8faff] px-3.5 py-3 text-sm leading-6">
				{#if line.label}
					<div class="mb-1 font-semibold text-[#0b1c30]">{line.label}</div>
				{/if}
				<div class="text-[#515f74] break-words">{line.text}</div>
			</div>
		{/each}
	</div>
{/snippet}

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
	{#if backHref}
		<a
			href={backHref}
			class="inline-flex items-center gap-2 text-sm font-semibold text-[#003ea8] hover:underline"
		>
			<Icon name="arrow-left" class="w-4 h-4" />
			{backLabel}
		</a>
	{:else if onBack}
		<button
			type="button"
			onclick={onBack}
			class="inline-flex items-center gap-2 text-sm font-semibold text-[#003ea8] hover:underline cursor-pointer"
		>
			<Icon name="arrow-left" class="w-4 h-4" />
			{backLabel}
		</button>
	{/if}

	<PageHeader
		{crumbs}
		title={detail.officialName}
		subtitle={`${shown(detail.city)}, ${detail.stateOrProvince ? `${detail.stateOrProvince}, ` : ''}${shown(detail.country)} · ${shown(detail.region)}`}
	/>

	<div
		class="relative overflow-hidden rounded-2xl border border-white/10 px-6 py-7 sm:px-8 sm:py-8 bg-[#0e1b30] text-white"
	>
		{#if showCampusImage && campusSrc}
			<img
				src={campusSrc}
				alt={media?.campusAlt ?? `${detail.officialName} campus`}
				onerror={() => (campusLoadFailed = true)}
				class="absolute inset-0 h-full w-full object-cover object-center scale-105 blur-[2px]"
			/>
		{:else}
			<div aria-hidden="true" class="uni-hero-backdrop-fallback absolute inset-0"></div>
		{/if}
		<div class="uni-hero-scrim absolute inset-0"></div>
		<div class="relative z-10 flex flex-col lg:flex-row lg:items-center lg:justify-between gap-6">
			<div class="flex items-start gap-4 sm:gap-5 min-w-0">
				<div
					class="uni-crest-plate w-16 h-16 sm:w-[72px] sm:h-[72px] rounded-2xl flex items-center justify-center p-2.5 shrink-0"
				>
					{#if showLogoImage && logoSrc}
						<img
							src={logoSrc}
							alt={`${detail.officialName} logo`}
							onerror={() => (logoLoadFailed = true)}
							class="w-full h-full object-contain"
						/>
					{:else}
						<span
							aria-hidden="true"
							class="uni-crest-monogram text-lg sm:text-xl font-bold tracking-tight select-none"
						>
							{universityMonogram(detail.officialName, detail.shortName)}
						</span>
					{/if}
				</div>
				<div class="min-w-0 space-y-2.5">
					<div class="flex flex-wrap items-center gap-1.5">
						<span
							class="uni-hero-pill inline-flex items-center gap-1.5 rounded-full px-2.5 py-1 text-[11px] font-semibold {detail.agreementStatus ===
							'active'
								? 'uni-hero-pill-active'
								: 'uni-hero-pill-warn'}"
						>
							<span
								class="w-1.5 h-1.5 rounded-full {detail.agreementStatus === 'active'
									? 'bg-emerald-400'
									: 'bg-amber-400'}"
							></span>
							{statusLabel(detail.agreementStatus)}
						</span>
						<span class="uni-hero-pill rounded-full px-2.5 py-1 text-[11px] font-medium">
							{shown(detail.region)}
						</span>
						<span class="uni-hero-pill rounded-full px-2.5 py-1 text-[11px] font-medium">
							{formatList(detail.studentLevels)}
						</span>
					</div>
					<p
						class="text-xl sm:text-[26px] font-bold tracking-tight leading-tight text-white drop-shadow-sm max-w-2xl break-words"
					>
						Study abroad at {detail.officialName}
					</p>
					<p class="text-sm text-white/80 break-words">
						{shown(detail.agreementScope)} · {shown(detail.city)}, {shown(detail.country)}
					</p>
				</div>
			</div>

			<div class="shrink-0 flex flex-col gap-2 lg:items-end">
				{@render heroActions()}
			</div>
		</div>
	</div>

	<section
		class="flex flex-wrap items-center justify-between gap-3 rounded-xl border border-[#b8cbe9] bg-[#eff4ff] p-4"
		aria-label="QS worldwide ranking"
	>
		<div>
			<p class="text-xs font-bold uppercase tracking-wide text-[#314c76]">Worldwide ranking</p>
			<h2 class="mt-1 text-lg sm:text-xl font-bold text-[#0b1c30]">
				QS World University Rankings 2027
			</h2>
		</div>
		<p class="text-lg sm:text-2xl font-bold text-[#0b1c30]">{qsDisplay(qsMatch)}</p>
		{#if !qsMatch}
			<p class="w-full text-xs text-[#515f74]">
				No confirmed entry among the top 1,500 in the supplied QS 2027 list. Some institutions may
				appear under another name or a parent university.
			</p>
		{/if}
	</section>

	<div
		class="flex gap-1 overflow-x-auto rounded-xl border border-[#c6c6cd]/50 bg-white p-1.5"
		aria-label="University information tabs"
	>
		{#each tabs as t (t.id)}
			<button
				type="button"
				onclick={() => (tab = t.id)}
				class="uni-tab-btn shrink-0 rounded-lg px-3 sm:px-4 py-2.5 text-xs sm:text-sm font-semibold transition-colors motion-reduce:transition-none cursor-pointer {tab ===
				t.id
					? 'uni-primary-pill'
					: 'text-[#515f74] hover:bg-[#eff4ff]'}"
				aria-current={tab === t.id ? 'page' : undefined}
			>
				{t.label}
			</button>
		{/each}
	</div>

	<div class="grid grid-cols-1 xl:grid-cols-[minmax(0,2fr)_minmax(260px,1fr)] gap-4">
		<div class="space-y-4 min-w-0">
			{#if tab === 'overview'}
				<section
					class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 sm:p-6 shadow-sm space-y-4"
				>
					<h2 class="font-bold text-lg">At a glance</h2>
					<dl class="grid sm:grid-cols-2 gap-5 text-sm">
						<div>
							<dt class="text-[#515f74] text-xs font-semibold">Country &amp; city</dt>
							<dd class="mt-1 font-medium">{shown(detail.city)}, {shown(detail.country)}</dd>
						</div>
						<div>
							<dt class="text-[#515f74] text-xs font-semibold">Student levels listed</dt>
							<dd class="mt-1 font-medium">{formatList(detail.studentLevels)}</dd>
						</div>
						<div>
							<dt class="text-[#515f74] text-xs font-semibold">Available semesters</dt>
							<dd class="mt-1 font-medium">{formatList(detail.availableTerms)}</dd>
						</div>
						<div>
							<dt class="text-[#515f74] text-xs font-semibold">Agreement type</dt>
							<dd class="mt-1 font-medium">{shown(detail.agreementScope)}</dd>
						</div>
						<div>
							<dt class="text-[#515f74] text-xs font-semibold">Teaching languages</dt>
							<dd class="mt-1 font-medium">{formatList(detail.instructionLanguages)}</dd>
						</div>
						<div>
							<dt class="text-[#515f74] text-xs font-semibold">Minimum host GPA</dt>
							<dd class="mt-1 font-medium">{detail.minGpa ?? 'Not verified in dataset'}</dd>
						</div>
					</dl>
				</section>
				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 sm:p-6 space-y-4">
					<h2 class="font-bold text-lg">Study experience</h2>
					<div class="space-y-3 text-sm">
						<div>
							<h3 class="font-semibold">Academic style</h3>
							{@render readableDetails(detail.academicStyle)}
						</div>
						{#if detail.campusType !== undefined}
							<div>
								<h3 class="font-semibold">Campus setting</h3>
								<p class="mt-1 text-[#515f74]">
									{detail.campusType === 'multi_campus'
										? 'Multiple campuses'
										: shown(detail.campusType)?.replaceAll('_', ' ')}
								</p>
							</div>
						{/if}
						<div>
							<h3 class="font-semibold">International student support</h3>
							{@render readableDetails(detail.internationalSupport)}
						</div>
					</div>
				</section>
			{:else if tab === 'academics'}
				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 sm:p-6 space-y-5">
					<h2 class="font-bold text-lg">Academic requirements</h2>
					<div class="grid sm:grid-cols-2 gap-4 text-sm">
						<div>
							<h3 class="text-xs font-semibold text-[#515f74]">AUC schools listed</h3>
							<p class="mt-1">{formatList(detail.eligibleAucSchools)}</p>
						</div>
						<div>
							<h3 class="text-xs font-semibold text-[#515f74]">Majors listed in agreement</h3>
							<p class="mt-1">{formatList(detail.eligibleMajors)}</p>
						</div>
						<div>
							<h3 class="text-xs font-semibold text-[#515f74]">Excluded majors</h3>
							<p class="mt-1">{formatList(detail.excludedMajors)}</p>
						</div>
						<div>
							<h3 class="text-xs font-semibold text-[#515f74]">Host minimum GPA</h3>
							<p class="mt-1">{detail.minGpa ?? 'Not verified in dataset'}</p>
						</div>
					</div>
					<div>
						<h3 class="font-semibold text-sm">Academic standing</h3>
						{@render readableDetails(detail.minStandingNote)}
					</div>
					<div>
						<h3 class="font-semibold text-sm">Course restrictions</h3>
						{@render readableDetails(detail.courseRestrictionsNote)}
					</div>
					<div>
						<h3 class="font-semibold text-sm">Credit system &amp; course load</h3>
						{@render readableDetails(detail.creditSystemAndLoad)}
					</div>
				</section>
				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 sm:p-6 space-y-4">
					<h2 class="font-bold text-lg">Language &amp; documents</h2>
					<div class="text-sm space-y-4">
						<div>
							<h3 class="font-semibold">Languages of instruction</h3>
							<p class="mt-1 text-[#515f74]">{formatList(detail.instructionLanguages)}</p>
						</div>
						<div>
							<h3 class="font-semibold">English proficiency</h3>
							{@render readableDetails(detail.englishProficiency)}
						</div>
						<div>
							<h3 class="font-semibold">Host language requirement</h3>
							{@render readableDetails(detail.hostLanguageRequirement)}
						</div>
						<div>
							<h3 class="font-semibold">Required application documents</h3>
							{@render readableDetails(
								detail.requiredDocs.length > 0 ? detail.requiredDocs.join('; ') : null
							)}
						</div>
					</div>
				</section>
			{:else if tab === 'living'}
				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 sm:p-6 space-y-5">
					<h2 class="font-bold text-lg">Costs, housing &amp; travel</h2>
					<div class="grid sm:grid-cols-2 gap-4 text-sm">
						<div class="rounded-xl bg-[#eff4ff] p-4">
							<h3 class="text-xs font-semibold text-[#515f74]">Estimated monthly living costs</h3>
							<p class="text-lg font-bold mt-2">
								{detail.estMonthlyLivingDisplay ?? 'Not available'}
							</p>
						</div>
						<div class="rounded-xl bg-[#eff4ff] p-4">
							<h3 class="text-xs font-semibold text-[#515f74]">Tuition model</h3>
							<p class="mt-2 font-semibold">{shown(detail.tuitionModel).replaceAll('_', ' ')}</p>
						</div>
					</div>
					<div class="space-y-4 text-sm">
						<div>
							<h3 class="font-semibold">Housing availability</h3>
							{@render readableDetails(detail.housingAvailability)}
						</div>
						<div>
							<h3 class="font-semibold">Housing details</h3>
							{@render readableDetails(detail.housingNotes)}
						</div>
						<div>
							<h3 class="font-semibold">Host fees and insurance</h3>
							{@render readableDetails(detail.mandatoryHostFees)}
						</div>
						<div>
							<h3 class="font-semibold">Scholarships, grants &amp; stipends</h3>
							{@render readableDetails(detail.hostGrants)}
						</div>
						<div>
							<h3 class="font-semibold">Visa &amp; financial proof</h3>
							{@render readableDetails(detail.visaNotes)}
						</div>
					</div>
				</section>
			{:else}
				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 sm:p-6 space-y-5">
					<h2 class="font-bold text-lg">Official university resources</h2>
					<p class="text-sm text-[#515f74]">
						Explore host university pages directly for the latest academic information.
					</p>
					<div class="space-y-3">
						{#if detail.officialWebsiteUrl}
							<a
								class="block rounded-xl border border-[#c6c6cd]/50 p-4 text-sm font-semibold text-[#003ea8] hover:bg-[#eff4ff]"
								href={detail.officialWebsiteUrl}
								target="_blank"
								rel="noopener noreferrer"
							>
								Official university website ↗
							</a>
						{/if}
						{#if detail.exchangePageUrl}
							<a
								class="block rounded-xl border border-[#c6c6cd]/50 p-4 text-sm font-semibold text-[#003ea8] hover:bg-[#eff4ff]"
								href={detail.exchangePageUrl}
								target="_blank"
								rel="noopener noreferrer"
							>
								Incoming exchange page ↗
							</a>
						{/if}
						{#if detail.courseCatalogUrl}
							<a
								class="block rounded-xl border border-[#c6c6cd]/50 p-4 text-sm font-semibold text-[#003ea8] hover:bg-[#eff4ff]"
								href={detail.courseCatalogUrl}
								target="_blank"
								rel="noopener noreferrer"
							>
								Course catalog ↗
							</a>
						{/if}
						{#if !detail.officialWebsiteUrl && !detail.exchangePageUrl && !detail.courseCatalogUrl}
							<p class="text-sm text-[#515f74]">No official links available.</p>
						{/if}
					</div>
					<section class="space-y-3 border-t border-[#dce4f0] pt-5">
						<h3 class="font-bold text-base">Nomination deadlines</h3>
						{@render readableDetails(detail.nominationDeadlines)}
					</section>
					<section class="space-y-3 border-t border-[#dce4f0] pt-5">
						<h3 class="font-bold text-base">Semester dates</h3>
						<div class="grid gap-3 lg:grid-cols-2">
							<div class="rounded-xl border border-[#dce4f0] p-4">
								<h4 class="font-bold text-sm">Fall semester record</h4>
								{@render readableDetails(detail.fallTermDates)}
							</div>
							<div class="rounded-xl border border-[#dce4f0] p-4">
								<h4 class="font-bold text-sm">Spring semester record</h4>
								{@render readableDetails(detail.springTermDates)}
							</div>
						</div>
						<p class="text-xs text-[#67748a]">
							Host universities may use different names for their academic terms. The descriptions
							above are preserved from the source dataset.
						</p>
					</section>
				</section>
			{/if}
		</div>

		<aside class="space-y-4 min-w-0">
			{@render sidebar()}
		</aside>
	</div>
</section>
