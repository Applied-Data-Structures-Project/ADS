<script lang="ts">
	import type { Snippet } from 'svelte';
	import {
		resolveCampusImage,
		resolveLogo,
		universityMonogram,
		type UniversityMedia
	} from '#lib/explore/media.ts';
	import { qsDisplay, shown, statusLabel, type QsMatch } from '#lib/explore/universities.ts';

	interface Props {
		slug: string;
		officialName: string;
		shortName?: string | null;
		city?: string | null;
		country?: string | null;
		region?: string | null;
		agreementStatus?: string | null;
		studentLevels: string[];
		availableTerms: string[];
		agreementScope?: string | null;
		media?: UniversityMedia;
		qsMatch?: QsMatch;
		statusPill?: Snippet;
		afterPills?: Snippet;
		footer: Snippet;
	}

	let {
		slug,
		officialName,
		shortName = null,
		city = null,
		country = null,
		region = null,
		agreementStatus = null,
		studentLevels,
		availableTerms,
		agreementScope = null,
		media,
		qsMatch,
		statusPill,
		afterPills,
		footer
	}: Props = $props();

	let campusLoadFailed = $state(false);
	let logoLoadFailed = $state(false);

	const campusSrc = $derived(resolveCampusImage(media));
	const logoSrc = $derived(resolveLogo(media));
	const showCampusImage = $derived(Boolean(campusSrc) && !campusLoadFailed);
	const showLogoImage = $derived(Boolean(logoSrc) && !logoLoadFailed);

	$effect.pre(() => {
		void slug;
		void campusSrc;
		campusLoadFailed = false;
	});

	$effect.pre(() => {
		void slug;
		void logoSrc;
		logoLoadFailed = false;
	});

	function formatList(items: string[]): string {
		return items.length > 0 ? items.join(', ') : 'Not available';
	}
</script>

<article
	class="group relative flex flex-col rounded-2xl border border-[#c6c6cd]/50 bg-white overflow-hidden shadow-sm hover:border-[#a4b3d0] hover:shadow-md transition-[border-color,box-shadow] motion-reduce:transition-none min-h-[300px]"
>
	<div class="pointer-events-none absolute inset-x-0 top-0 h-[272px] overflow-hidden">
		{#if showCampusImage && campusSrc}
			<img
				src={campusSrc}
				alt={media?.campusAlt ?? `${officialName || 'University'} campus`}
				loading="lazy"
				onerror={() => (campusLoadFailed = true)}
				class="h-full w-full object-cover object-center scale-105 blur-[1.5px] transition-transform duration-500 ease-out group-hover:scale-110 motion-reduce:transition-none"
			/>
		{:else}
			<div aria-hidden="true" class="uni-card-backdrop-fallback h-full w-full"></div>
		{/if}
		<div class="uni-card-backdrop-scrim absolute inset-0"></div>
	</div>

	<div class="relative z-10 h-[116px] w-full">
		<span
			class="uni-banner-pill absolute top-3 right-3 inline-flex items-center gap-1.5 rounded-full px-2.5 py-1 text-[11px] font-semibold shadow-sm {agreementStatus ===
			'active'
				? 'uni-banner-pill-active'
				: 'uni-banner-pill-warn'}"
		>
			<span
				class="w-1.5 h-1.5 rounded-full {agreementStatus === 'active'
					? 'bg-emerald-500'
					: 'bg-amber-500'}"
			></span>
			{statusLabel(agreementStatus)}
		</span>
	</div>

	<div class="relative z-10 flex flex-col flex-1 min-w-0 px-5 pb-5">
		<div
			class="uni-crest-plate relative z-10 -mt-8 mb-3 w-14 h-14 rounded-xl flex items-center justify-center p-2 shrink-0"
		>
			{#if showLogoImage && logoSrc}
				<img
					src={logoSrc}
					alt={`${officialName || 'University'} logo`}
					loading="lazy"
					onerror={() => (logoLoadFailed = true)}
					class="w-full h-full object-contain"
				/>
			{:else}
				<span
					aria-hidden="true"
					class="uni-crest-monogram text-sm font-bold tracking-tight select-none"
				>
					{universityMonogram(officialName, shortName)}
				</span>
			{/if}
		</div>

		<div class="min-w-0">
			<h3 class="text-[16px] font-bold leading-snug text-[#0b1c30] break-words">
				{officialName}
			</h3>
			<p class="mt-1.5 text-sm text-[#515f74] break-words">
				{shown(city)}, {shown(country)}
			</p>
		</div>

		<div class="mt-4 flex flex-wrap gap-1.5">
			<span class="uni-meta-pill rounded-full px-2.5 py-1 text-[11px] font-medium">
				{formatList(studentLevels)}
			</span>
			<span class="uni-meta-pill rounded-full px-2.5 py-1 text-[11px] font-medium">
				{shown(region)}
			</span>
			{@render statusPill?.()}
		</div>

		{@render afterPills?.()}

		<div class="mt-3 text-xs text-[#515f74] space-y-1 min-w-0">
			<p>
				<strong class="text-[#0b1c30]">Terms:</strong>
				{formatList(availableTerms)}
			</p>
			<p class="line-clamp-2">
				<strong class="text-[#0b1c30]">Agreement:</strong>
				{shown(agreementScope)}
			</p>
		</div>

		<div
			class="mt-3 rounded-xl border border-[#d9e3f5] bg-[#f3f7ff] px-3 py-2.5 flex items-center justify-between gap-3 min-w-0"
		>
			<span class="text-xs font-semibold text-[#314c76] min-w-0">
				QS World University Ranking 2027
			</span>
			<span class="text-sm font-bold text-[#0b1c30] text-right shrink-0">
				{qsDisplay(qsMatch)}
			</span>
		</div>
		{#if !qsMatch}
			<p class="mt-1 text-[11px] text-[#657087]">
				No confirmed QS entry; name differences may require checking.
			</p>
		{/if}

		<div class="mt-auto pt-4 space-y-2">
			{@render footer()}
		</div>
	</div>
</article>
