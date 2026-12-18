<script lang="ts">
	import Icon from '#lib/components/student/Icon.svelte';
	import PageHeader from '#lib/components/student/PageHeader.svelte';
	import UniversityCard from '#lib/components/shared/UniversityCard.svelte';
	import UniversityDetailView from '#lib/components/shared/UniversityDetailView.svelte';
	import type {
		AdminPartnerDetail,
		AdminPartnerStats,
		AdminPartnerSummary
	} from '#lib/admin/types.ts';
	import { fromAdminPartnerDetail } from '#lib/explore/detail.ts';
	import type { UniversityMediaMap } from '#lib/explore/media.ts';
	import { qsDisplay, qsSortKey, type QsMatches } from '#lib/explore/universities.ts';

	interface Props {
		partners: AdminPartnerSummary[];
		stats: AdminPartnerStats;
		qsRankings: QsMatches;
		universityMedia: UniversityMediaMap;
		savingSeatSlug: string | null;
		viewingPartnerSlug: string | null;
		viewingPartnerDetail: AdminPartnerDetail | null;
		loadingViewingPartner: boolean;
		placedCountBySlug: Record<string, number>;
		canViewPlacedStudents: boolean;
		onAdjustSeats: (slug: string, nextSeats: number) => void;
		onOpenPartner: (slug: string) => void;
		onClosePartner: () => void;
		onViewPlacedStudents?: (slug: string) => void;
		onExportCsv: (filtered: AdminPartnerSummary[]) => void;
	}

	let {
		partners,
		stats,
		qsRankings,
		universityMedia,
		savingSeatSlug,
		viewingPartnerSlug,
		viewingPartnerDetail,
		loadingViewingPartner,
		placedCountBySlug,
		canViewPlacedStudents,
		onAdjustSeats,
		onOpenPartner,
		onClosePartner,
		onViewPlacedStudents,
		onExportCsv
	}: Props = $props();

	let query = $state('');
	let country = $state('All countries');
	let region = $state('All regions');
	let level = $state('All levels');
	let term = $state('Any term');
	let status = $state('all');
	let quotaState = $state('all');
	let sortBy = $state('name');
	let showCount = $state(18);
	let seatDraft = $state(2);

	$effect(() => {
		if (viewingPartnerDetail) {
			seatDraft = viewingPartnerDetail.seats;
		}
	});

	const countries = $derived([
		'All countries',
		...Array.from(new Set(partners.map((u) => u.country).filter(Boolean))).sort()
	]);
	const regions = $derived([
		'All regions',
		...Array.from(new Set(partners.map((u) => u.region).filter(Boolean))).sort()
	]);

	const filtered = $derived.by(() => {
		const needle = query.trim().toLowerCase();
		const matches = partners.filter((u) => {
			const searchable = [
				u.officialName,
				u.shortName,
				u.country,
				u.city,
				u.region,
				u.agreementScope,
				u.slug
			]
				.filter(Boolean)
				.join(' ')
				.toLowerCase();
			if (needle && !searchable.includes(needle)) return false;
			if (country !== 'All countries' && u.country !== country) return false;
			if (region !== 'All regions' && u.region !== region) return false;
			if (level !== 'All levels' && !u.studentLevels.includes(level)) return false;
			if (term !== 'Any term') {
				const termsJoined = u.availableTerms.join(' ').toLowerCase();
				const matchesTerm =
					termsJoined.includes(term.toLowerCase()) ||
					((term === 'Fall' || term === 'Spring') &&
						termsJoined.includes('academic year'));
				if (!matchesTerm) return false;
			}
			if (status !== 'all' && u.agreementStatus !== status) return false;
			if (quotaState === 'custom' && u.seatsAssumed) return false;
			if (quotaState === 'default' && !u.seatsAssumed) return false;
			if (quotaState === 'demanded' && u.totalDemand === 0) return false;
			return true;
		});

		matches.sort((a, b) => {
			if (sortBy === 'demand') {
				return (
					b.firstChoiceDemand - a.firstChoiceDemand ||
					b.totalDemand - a.totalDemand ||
					a.officialName.localeCompare(b.officialName)
				);
			}
			if (sortBy === 'seats') {
				return b.seats - a.seats || a.officialName.localeCompare(b.officialName);
			}
			if (sortBy === 'qs') {
				const aRank = qsSortKey(qsRankings[a.slug]?.rank);
				const bRank = qsSortKey(qsRankings[b.slug]?.rank);
				return (
					(aRank === bRank ? 0 : aRank < bRank ? -1 : 1) ||
					a.officialName.localeCompare(b.officialName)
				);
			}
			if (sortBy === 'country') {
				return `${a.country} ${a.officialName}`.localeCompare(`${b.country} ${b.officialName}`);
			}
			if (sortBy === 'city') {
				return `${a.city} ${a.officialName}`.localeCompare(`${b.city} ${b.officialName}`);
			}
			return a.officialName.localeCompare(b.officialName);
		});

		return matches;
	});

	const activeFilters = $derived(
		query.trim() !== '' ||
			country !== 'All countries' ||
			region !== 'All regions' ||
			level !== 'All levels' ||
			term !== 'Any term' ||
			status !== 'all' ||
			quotaState !== 'all'
	);

	function resetFilters() {
		query = '';
		country = 'All countries';
		region = 'All regions';
		level = 'All levels';
		term = 'Any term';
		status = 'all';
		quotaState = 'all';
		showCount = 18;
	}

	function resetCount() {
		showCount = 18;
	}

	function clampSeats(value: number): number {
		if (!Number.isFinite(value)) return 0;
		return Math.max(0, Math.min(100, Math.round(value)));
	}

	function handleDraftChange(slug: string) {
		const next = clampSeats(seatDraft);
		seatDraft = next;
		onAdjustSeats(slug, next);
	}
</script>

{#if viewingPartnerSlug}
	{#if loadingViewingPartner && !viewingPartnerDetail}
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
			<button
				type="button"
				onclick={onClosePartner}
				class="inline-flex items-center gap-2 text-sm font-semibold text-[#003ea8] hover:underline cursor-pointer"
			>
				<Icon name="arrow-left" class="w-4 h-4" />
				Back to Partner Universities
			</button>
			<div class="h-60 rounded-2xl bg-white border border-[#c6c6cd]/50 animate-pulse"></div>
		</section>
	{:else if viewingPartnerDetail}
		{@const partner = viewingPartnerDetail}
		{@const detail = fromAdminPartnerDetail(partner)}
		{@const placedCount = placedCountBySlug[partner.slug] ?? 0}
		{@const isSavingThis = savingSeatSlug === partner.slug}
		{@const demandRatio = partner.seats > 0 ? `${(partner.totalDemand / partner.seats).toFixed(1)}×` : '∞'}
		<UniversityDetailView
			{detail}
			media={universityMedia[partner.slug]}
			qsMatch={qsRankings[partner.slug]}
			crumbs={['Partner Registry', 'Partner Universities', 'University Details']}
			backLabel="Back to Partner Universities"
			onBack={onClosePartner}
		>
			{#snippet heroActions()}
				<div class="flex flex-wrap items-center gap-2 lg:justify-end">
					<div class="uni-hero-seat-box inline-flex items-center rounded-xl overflow-hidden">
						<button
							type="button"
							disabled={isSavingThis || partner.seats <= 0}
							onclick={() => onAdjustSeats(partner.slug, partner.seats - 1)}
							aria-label={`Decrease seats for ${partner.officialName}`}
							class="uni-hero-seat-btn w-9 h-9 text-base font-bold cursor-pointer disabled:opacity-40"
						>
							−
						</button>
						<label class="inline-flex items-center px-1.5 h-9 border-x border-white/15">
							<span class="sr-only">Seat quota for {partner.officialName}</span>
							<input
								type="number"
								min="0"
								max="100"
								disabled={isSavingThis}
								bind:value={seatDraft}
								onchange={() => handleDraftChange(partner.slug)}
								class="w-11 bg-transparent text-center font-mono-num text-sm font-bold text-white border-0 p-0 focus:ring-0 focus:outline-none disabled:opacity-50"
							/>
						</label>
						<button
							type="button"
							disabled={isSavingThis}
							onclick={() => onAdjustSeats(partner.slug, partner.seats + 1)}
							aria-label={`Increase seats for ${partner.officialName}`}
							class="uni-hero-seat-btn w-9 h-9 text-base font-bold cursor-pointer disabled:opacity-40"
						>
							+
						</button>
					</div>
					<span
						class="uni-hero-pill inline-flex items-center gap-1.5 rounded-full px-2.5 py-1 text-[11px] font-semibold {partner.seatsAssumed
							? 'uni-hero-pill-warn'
							: 'uni-hero-pill-active'}"
					>
						<span
							class="w-1.5 h-1.5 rounded-full {partner.seatsAssumed
								? 'bg-amber-400'
								: 'bg-emerald-400'}"
						></span>
						{partner.seatsAssumed ? 'Default (2)' : 'Confirmed'}
					</span>
				</div>
				<div class="flex flex-wrap gap-2 lg:justify-end">
					{#if canViewPlacedStudents && onViewPlacedStudents}
						<button
							type="button"
							onclick={() => onViewPlacedStudents(partner.slug)}
							class="rounded-xl px-4 py-2.5 text-xs font-semibold inline-flex items-center gap-1.5 cursor-pointer uni-hero-btn"
						>
							View placed students
						</button>
					{/if}
					{#if partner.officialWebsiteUrl}
						<a
							target="_blank"
							rel="noopener noreferrer"
							href={partner.officialWebsiteUrl}
							class="shrink-0 rounded-xl px-4 py-2.5 text-xs font-semibold inline-flex items-center uni-hero-btn-primary"
						>
							Official website ↗
						</a>
					{/if}
				</div>
			{/snippet}

			{#snippet sidebar()}
				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 space-y-4">
					<div class="flex items-center justify-between gap-2 flex-wrap">
						<h2 class="font-bold text-base text-[#0b1c30]">Exchange seat quota</h2>
						<span
							class="uni-banner-pill inline-flex items-center gap-1.5 rounded-full px-2.5 py-1 text-[11px] font-semibold {partner.seatsAssumed
								? 'uni-banner-pill-warn'
								: 'uni-banner-pill-active'}"
						>
							<span
								class="w-1.5 h-1.5 rounded-full {partner.seatsAssumed
									? 'bg-amber-500'
									: 'bg-emerald-500'}"
							></span>
							{partner.seatsAssumed ? 'Default (Assumed 2)' : 'IPSO Confirmed'}
						</span>
					</div>

					<div class="uni-seat-bar rounded-xl p-2 flex items-center justify-between gap-2">
						<span class="text-xs font-semibold text-[#515f74] pl-1.5">Active seats</span>
						<div class="inline-flex items-center gap-1.5">
							<button
								type="button"
								disabled={isSavingThis || partner.seats <= 0}
								onclick={() => onAdjustSeats(partner.slug, partner.seats - 1)}
								aria-label={`Decrease seats for ${partner.officialName}`}
								class="uni-seat-step-btn w-8 h-8 rounded-lg font-bold text-sm flex items-center justify-center cursor-pointer disabled:opacity-40"
							>
								−
							</button>
							<input
								type="number"
								min="0"
								max="100"
								disabled={isSavingThis}
								bind:value={seatDraft}
								onchange={() => handleDraftChange(partner.slug)}
								aria-label={`Seat quota for ${partner.officialName}`}
								class="w-12 h-8 text-center font-mono-num font-bold text-sm text-[#0b1c30] bg-transparent border-0 p-0 focus:ring-0 focus:outline-none disabled:opacity-50"
							/>
							<button
								type="button"
								disabled={isSavingThis}
								onclick={() => onAdjustSeats(partner.slug, partner.seats + 1)}
								aria-label={`Increase seats for ${partner.officialName}`}
								class="uni-seat-step-btn w-8 h-8 rounded-lg font-bold text-sm flex items-center justify-center cursor-pointer disabled:opacity-40"
							>
								+
							</button>
						</div>
					</div>

					<dl class="grid grid-cols-2 gap-2 text-xs">
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">1st-choice</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">
								{partner.firstChoiceDemand}
							</dd>
						</div>
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">Total prefs</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">{partner.totalDemand}</dd>
						</div>
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">Demand ratio</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">{demandRatio}</dd>
						</div>
						<div class="rounded-lg bg-[#f8faff] border border-[#dce4f0] px-3 py-2">
							<dt class="text-[#515f74]">Placed in run</dt>
							<dd class="mt-0.5 font-bold text-[#0b1c30] font-mono-num">{placedCount}</dd>
						</div>
					</dl>

					<p class="text-[11px] text-[#657087]">
						Changes save to SQLite immediately and update matching seat capacity.
					</p>

					{#if canViewPlacedStudents && onViewPlacedStudents}
						<button
							type="button"
							onclick={() => onViewPlacedStudents(partner.slug)}
							class="w-full inline-flex items-center justify-center gap-2 rounded-xl px-4 py-2.5 text-sm font-semibold cursor-pointer uni-primary-pill"
						>
							View placed students
							<Icon name="arrow-right" class="w-4 h-4" />
						</button>
					{/if}
				</section>

				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 space-y-3">
					<h2 class="font-bold text-base text-[#0b1c30]">Agreement &amp; verification</h2>
					<dl class="space-y-2.5 text-xs">
						<div class="flex items-center justify-between gap-2">
							<dt class="text-[#515f74]">Fact sheets</dt>
							<dd class="font-semibold text-[#0b1c30] capitalize">
								{partner.factSheetStatus} ({partner.factSheetFilesCount})
							</dd>
						</div>
						<div class="flex items-center justify-between gap-2">
							<dt class="text-[#515f74]">Est. semester cost</dt>
							<dd class="font-semibold text-[#0b1c30] font-mono-num">
								{partner.livingCostUsd !== null
									? `$${Math.round(partner.livingCostUsd).toLocaleString()}`
									: 'N/A'}
							</dd>
						</div>
						<div class="flex items-center justify-between gap-2">
							<dt class="text-[#515f74]">Host min GPA</dt>
							<dd class="font-semibold text-[#0b1c30] font-mono-num">
								{partner.minGpa !== null ? partner.minGpa.toFixed(2) : '2.80* (AUC fallback)'}
							</dd>
						</div>
						{#if partner.finalSemesterAllowed !== null}
							<div class="flex items-center justify-between gap-2">
								<dt class="text-[#515f74]">Final semester</dt>
								<dd class="font-semibold text-[#0b1c30]">
									{partner.finalSemesterAllowed ? 'Allowed' : 'Not permitted'}
								</dd>
							</div>
						{/if}
						{#if partner.citizenshipRestrictions}
							<div class="pt-2 border-t border-[#dce4f0]">
								<dt class="text-[#515f74] font-semibold mb-0.5">Citizenship restrictions</dt>
								<dd class="text-[#0b1c30] leading-relaxed">{partner.citizenshipRestrictions}</dd>
							</div>
						{/if}
						<div class="pt-2 border-t border-[#dce4f0]">
							<dt class="text-[#515f74] font-semibold mb-0.5">Record slug</dt>
							<dd class="font-mono-num text-[#0b1c30] break-all">{partner.slug}</dd>
						</div>
					</dl>
				</section>

				<section class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-5 space-y-2">
					<h2 class="font-bold text-sm">QS World University Ranking (2027)</h2>
					<p class="text-lg font-bold text-[#0b1c30]">{qsDisplay(qsRankings[partner.slug])}</p>
					<p class="text-xs text-[#515f74]">
						{qsRankings[partner.slug]
							? `QS 2027 source name: ${qsRankings[partner.slug].name}. Ranking taken from the supplied QS spreadsheet.`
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
	{:else}
		<section class="space-y-5 pb-10">
			<button
				type="button"
				onclick={onClosePartner}
				class="inline-flex items-center gap-2 text-sm font-semibold text-[#003ea8] hover:underline cursor-pointer"
			>
				<Icon name="arrow-left" class="w-4 h-4" />
				Back to Partner Universities
			</button>
			<div class="rounded-xl bg-white border border-[#c6c6cd]/50 p-8">
				<h1 class="text-xl font-bold">Partner not found</h1>
				<p class="mt-2 text-[#515f74]">Could not load details for this partner university.</p>
			</div>
		</section>
	{/if}
{:else}
	<section class="space-y-6 pb-16">
		<PageHeader
			crumbs={['Partner Registry', 'Partner Universities']}
			title="Partner Universities & Seat Quotas"
			subtitle="Browse all AUC exchange partners, inspect agreement details, and update live seat quotas for matching."
		>
			{#snippet actions()}
				<button
					type="button"
					onclick={() => onExportCsv(filtered)}
					class="h-10 sm:h-11 px-4 sm:px-5 bg-white hover:bg-[#eff4ff] text-[#0b1c30] border border-[#c6c6cd]/50 text-xs sm:text-sm font-semibold rounded-xl shadow-sm inline-flex items-center gap-2 cursor-pointer shrink-0"
				>
					<svg class="w-4 h-4" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75">
						<path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4" />
						<polyline points="7 10 12 15 17 10" />
						<line x1="12" y1="15" x2="12" y2="3" />
					</svg>
					<span>Export Partners CSV</span>
				</button>
			{/snippet}
		</PageHeader>

		<div class="rounded-2xl bg-[#0b1c30] px-5 py-6 sm:px-7 sm:py-7 text-white relative overflow-hidden">
			<div
				class="absolute -right-16 -top-24 w-72 h-72 rounded-full bg-[#3b5787]/30 pointer-events-none"
			></div>
			<div class="relative max-w-3xl space-y-2">
				<div
					class="inline-flex items-center gap-2 text-xs font-semibold text-[#cad9f4] uppercase tracking-wider"
				>
					<Icon name="globe" class="w-4 h-4" />
					AUC IPSO Partner Registry
				</div>
				<h2 class="text-xl sm:text-2xl font-bold tracking-tight">
					Manage seat capacity across every exchange destination.
				</h2>
				<p class="text-sm text-[#d0daea] leading-relaxed">
					Seat changes persist directly to SQLite and immediately update Hopcroft–Karp and Hungarian
					matching capacity. Open any card to inspect full eligibility, deadlines, and host logistics.
				</p>
				<div class="flex flex-wrap gap-2 pt-2 text-xs font-semibold font-mono-num">
					<span class="rounded-lg bg-white/15 px-3 py-2">
						{stats.totalPartners || partners.length} partners ({stats.activePartners} active)
					</span>
					<span class="rounded-lg bg-white/15 px-3 py-2">
						{stats.totalConfiguredSeats} total seats ({stats.customQuotaCount} confirmed)
					</span>
					<span class="rounded-lg bg-white/15 px-3 py-2">
						{stats.highDemandCount} contested (≥ 2× demand)
					</span>
					<span class="rounded-lg bg-white/15 px-3 py-2">
						{stats.factSheetMatchedCount} verified fact sheets
					</span>
				</div>
			</div>
		</div>

		<section
			class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-4 sm:p-5 shadow-sm space-y-4"
			aria-label="Partner university search and filters"
		>
			<div class="relative">
				<span class="absolute left-3.5 top-1/2 -translate-y-1/2 text-[#515f74]">
					<Icon name="search" class="w-[18px] h-[18px]" />
				</span>
				<input
					aria-label="Search partner universities"
					bind:value={query}
					oninput={resetCount}
					placeholder="Search university, short code, country, city, or academic scope..."
					class="w-full h-12 rounded-xl border border-[#c6c6cd]/60 bg-white pl-11 pr-4 text-sm text-[#0b1c30] placeholder:text-[#78869a] focus:border-[#0b1c30] focus:ring-0"
				/>
			</div>

			<div class="grid grid-cols-2 lg:grid-cols-4 xl:grid-cols-7 gap-3">
				<label class="space-y-1.5">
					<span class="block text-[11px] font-bold tracking-wide text-[#515f74]">COUNTRY</span>
					<select
						bind:value={country}
						onchange={resetCount}
						class="w-full h-10 rounded-xl border-[#c6c6cd]/60 text-xs sm:text-sm bg-white text-[#0b1c30]"
					>
						{#each countries as c (c)}
							<option value={c}>{c}</option>
						{/each}
					</select>
				</label>

				<label class="space-y-1.5">
					<span class="block text-[11px] font-bold tracking-wide text-[#515f74]">REGION</span>
					<select
						bind:value={region}
						onchange={resetCount}
						class="w-full h-10 rounded-xl border-[#c6c6cd]/60 text-xs sm:text-sm bg-white text-[#0b1c30]"
					>
						{#each regions as r (r)}
							<option value={r}>{r}</option>
						{/each}
					</select>
				</label>

				<label class="space-y-1.5">
					<span class="block text-[11px] font-bold tracking-wide text-[#515f74]">
						STUDENT LEVEL
					</span>
					<select
						bind:value={level}
						onchange={resetCount}
						class="w-full h-10 rounded-xl border-[#c6c6cd]/60 text-xs sm:text-sm bg-white text-[#0b1c30]"
					>
						<option value="All levels">All levels</option>
						<option value="UG">Undergraduate</option>
						<option value="GR">Graduate</option>
					</select>
				</label>

				<label class="space-y-1.5">
					<span class="block text-[11px] font-bold tracking-wide text-[#515f74]">TERM</span>
					<select
						bind:value={term}
						onchange={resetCount}
						class="w-full h-10 rounded-xl border-[#c6c6cd]/60 text-xs sm:text-sm bg-white text-[#0b1c30]"
					>
						<option>Any term</option>
						<option>Fall</option>
						<option>Spring</option>
						<option>Summer</option>
						<option>Academic Year</option>
					</select>
				</label>

				<label class="space-y-1.5">
					<span class="block text-[11px] font-bold tracking-wide text-[#515f74]">AGREEMENT</span>
					<select
						bind:value={status}
						onchange={resetCount}
						class="w-full h-10 rounded-xl border-[#c6c6cd]/60 text-xs sm:text-sm bg-white text-[#0b1c30]"
					>
						<option value="all">All statuses</option>
						<option value="active">Active partner</option>
						<option value="check_slots">Check slots</option>
						<option value="letter_of_intent">Letter of intent</option>
					</select>
				</label>

				<label class="space-y-1.5">
					<span class="block text-[11px] font-bold tracking-wide text-[#515f74]">
						QUOTA &amp; DEMAND
					</span>
					<select
						bind:value={quotaState}
						onchange={resetCount}
						class="w-full h-10 rounded-xl border-[#c6c6cd]/60 text-xs sm:text-sm bg-white text-[#0b1c30]"
					>
						<option value="all">All quotas</option>
						<option value="custom">Confirmed only</option>
						<option value="default">Default (2) only</option>
						<option value="demanded">With demand</option>
					</select>
				</label>

				<label class="space-y-1.5">
					<span class="block text-[11px] font-bold tracking-wide text-[#515f74]">SORT BY</span>
					<select
						bind:value={sortBy}
						class="w-full h-10 rounded-xl border-[#c6c6cd]/60 text-xs sm:text-sm bg-white text-[#0b1c30]"
					>
						<option value="name">University name</option>
						<option value="demand">Most demanded</option>
						<option value="seats">Seat quota (high–low)</option>
						<option value="qs">QS 2027 ranking</option>
						<option value="country">Country</option>
						<option value="city">City</option>
					</select>
				</label>
			</div>

			{#if activeFilters}
				<div class="flex justify-end pt-1">
					<button
						type="button"
						onclick={resetFilters}
						class="text-xs font-bold text-[#003ea8] hover:underline cursor-pointer"
					>
						Clear all filters
					</button>
				</div>
			{/if}
		</section>

		<div class="flex flex-wrap justify-between items-end gap-3">
			<div>
				<h2 class="font-bold text-xl text-[#0b1c30]">Partner universities</h2>
				<p class="text-sm text-[#515f74] mt-1">{filtered.length} universities found</p>
			</div>
			<span class="rounded-lg border border-[#c6c6cd]/50 bg-white px-3 py-2 text-xs text-[#515f74]">
				Seat changes persist immediately to matching capacity
			</span>
		</div>

		{#if filtered.length === 0}
			<div class="rounded-2xl border border-[#c6c6cd]/50 bg-white p-10 text-center space-y-3">
				<div class="flex justify-center text-[#515f74]">
					<Icon name="search" class="w-9 h-9" />
				</div>
				<h3 class="text-lg font-bold">No universities found</h3>
				<p class="text-sm text-[#515f74]">Try another search or remove some filters.</p>
				<button
					type="button"
					onclick={resetFilters}
					class="rounded-xl bg-[#0b1c30] text-white px-5 py-2.5 font-semibold text-sm cursor-pointer"
				>
					Clear filters
				</button>
			</div>
		{:else}
			<div class="grid grid-cols-1 md:grid-cols-2 xl:grid-cols-3 gap-4">
				{#each filtered.slice(0, showCount) as u (u.slug)}
					{@const isSavingThis = savingSeatSlug === u.slug}
					<UniversityCard
						slug={u.slug}
						officialName={u.officialName}
						shortName={u.shortName}
						city={u.city}
						country={u.country}
						region={u.region}
						agreementStatus={u.agreementStatus}
						studentLevels={u.studentLevels}
						availableTerms={u.availableTerms}
						agreementScope={u.agreementScope}
						media={universityMedia[u.slug]}
						qsMatch={qsRankings[u.slug]}
					>
						{#snippet statusPill()}
							<span
								class="uni-banner-pill inline-flex items-center gap-1.5 rounded-full px-2.5 py-1 text-[11px] font-semibold font-mono-num {u.seatsAssumed
									? 'uni-banner-pill-neutral'
									: 'uni-banner-pill-active'}"
							>
								<span
									class="w-1.5 h-1.5 rounded-full {u.seatsAssumed
										? 'bg-slate-400'
										: 'bg-emerald-500'}"
								></span>
								{u.seats} {u.seats === 1 ? 'seat' : 'seats'}
							</span>
							{#if u.totalDemand > 0}
								<span
									class="uni-meta-pill rounded-full px-2.5 py-1 text-[11px] font-medium font-mono-num"
								>
									{u.firstChoiceDemand} 1st · {u.totalDemand} prefs
								</span>
							{/if}
						{/snippet}

						{#snippet footer()}
							<div class="uni-seat-bar rounded-xl px-3 py-1.5 flex items-center justify-between gap-2">
								<div class="min-w-0 leading-tight">
									<div class="text-[11px] font-semibold text-[#0b1c30]">Seat quota</div>
									<div class="text-[10px] text-[#515f74]">
										{u.seatsAssumed ? 'Default (2)' : 'Confirmed'}
									</div>
								</div>
								<div class="inline-flex items-center gap-1.5 shrink-0">
									<button
										type="button"
										disabled={isSavingThis || u.seats <= 0}
										onclick={() => onAdjustSeats(u.slug, u.seats - 1)}
										aria-label={`Decrease seats for ${u.officialName}`}
										class="uni-seat-step-btn w-8 h-8 rounded-lg font-bold text-sm flex items-center justify-center cursor-pointer disabled:opacity-40"
									>
										−
									</button>
									<span class="w-7 text-center font-mono-num font-bold text-sm text-[#0b1c30]">
										{u.seats}
									</span>
									<button
										type="button"
										disabled={isSavingThis}
										onclick={() => onAdjustSeats(u.slug, u.seats + 1)}
										aria-label={`Increase seats for ${u.officialName}`}
										class="uni-seat-step-btn w-8 h-8 rounded-lg font-bold text-sm flex items-center justify-center cursor-pointer disabled:opacity-40"
									>
										+
									</button>
								</div>
							</div>
							<button
								type="button"
								onclick={() => onOpenPartner(u.slug)}
								class="w-full inline-flex justify-center items-center gap-2 rounded-xl py-2.5 text-sm font-semibold cursor-pointer uni-primary-pill"
							>
								View university
								<Icon name="arrow-right" class="w-4 h-4" />
							</button>
						{/snippet}
					</UniversityCard>
				{/each}
			</div>

			{#if filtered.length > showCount}
				<div class="text-center">
					<button
						type="button"
						onclick={() => (showCount += 18)}
						class="rounded-xl bg-white border border-[#c6c6cd]/60 px-6 py-3 text-[#0b1c30] text-sm font-semibold hover:bg-[#eff4ff] cursor-pointer"
					>
						Load more universities ({filtered.length - showCount} remaining)
					</button>
				</div>
			{/if}
		{/if}
	</section>
{/if}
