<script lang="ts">
	import { computeScoreBreakdown } from '#lib/admin/matchingScoring.ts';
	import {
		formatShortSeatLabel,
		type FillSortKey,
		type FillStatusFilter,
		type GroupedPartnerPlacements,
		type PlacementSortKey,
		type ShortlistQuotaFilter
	} from '#lib/admin/matchingFilters.ts';
	import type {
		AdminApplicationSummary,
		AdminFinalizedPlacement,
		AdminPartnerSummary,
		AdminPlacementRow,
		AdminShortlistRow,
		AdminSimulationResult,
		AdminUniversityFillRow,
		AdminUnplacedRow
	} from '#lib/admin/types.ts';

	export type MatchResultTab = 'matched' | 'unplaced' | 'unis' | 'shortlists';

	interface Props {
		simulation: AdminSimulationResult;
		applications: AdminApplicationSummary[];
		partners: AdminPartnerSummary[];
		matchTab: MatchResultTab;
		matchedLayout: 'grouped' | 'roster';
		matchPage: number;
		pageSizeGrouped: number;
		pageSizeFlat: number;

		// Matched filter bindings & data
		filteredPlacements: AdminPlacementRow[];
		groupedPlacements: GroupedPartnerPlacements[];
		matchSearch: string;
		matchRankFilter: 'all' | '1' | '2' | '3' | '0';
		matchLockFilter: 'all' | 'finalized' | 'simulated';
		matchPartnerSlug: string;
		matchMajorFilter: string;
		matchMinGpa: number;
		matchSortBy: PlacementSortKey;
		matchedPartnerOptions: { slug: string; name: string }[];
		matchedMajorOptions: string[];

		// Finalized pool state
		finalizedPlacements: AdminFinalizedPlacement[];
		finalizedEmailSet: Set<string>;
		finalizingEmail: string | null;
		clearingFinalized: boolean;

		// Unplaced filter bindings & data
		filteredUnplaced: AdminUnplacedRow[];
		unplacedSearch: string;
		unplacedBottleneck: string;
		unplacedMajor: string;
		unplacedSortBy: 'gpa_desc' | 'name_asc';
		unplacedBottleneckOptions: string[];
		unplacedMajorOptions: string[];

		// Fill rates filter bindings & data
		filteredUniversityFills: AdminUniversityFillRow[];
		fillSearch: string;
		fillRegion: string;
		fillStatusFilter: FillStatusFilter;
		fillSortBy: FillSortKey;
		fillRegionOptions: string[];

		// Shortlists filter bindings & data
		filteredShortlists: AdminShortlistRow[];
		shortlistSearch: string;
		shortlistPartnerSlug: string;
		shortlistMajor: string;
		shortlistQuotaFilter: ShortlistQuotaFilter;
		shortlistMinGpa: number;
		shortlistHideEmpty: boolean;
		shortlistMajorOptions: string[];

		// Callbacks
		onExportCsv: () => void;
		onViewInApplications: (email: string) => void;
		onInspectPartner: (slug: string) => void;
		onJumpToPartnerMatched: (slug: string) => void;
		onEnableFallbackAndRun: () => void;
		onResetFilters: (tab: MatchResultTab) => void;
		onFinalizePlacement: (row: AdminPlacementRow) => void;
		onUnfinalizePlacement: (email: string) => void;
		onClearAllFinalized: () => void;
	}

	let {
		simulation,
		applications,
		partners,
		matchTab = $bindable(),
		matchedLayout = $bindable(),
		matchPage = $bindable(),
		pageSizeGrouped,
		pageSizeFlat,

		filteredPlacements,
		groupedPlacements,
		matchSearch = $bindable(),
		matchRankFilter = $bindable(),
		matchLockFilter = $bindable(),
		matchPartnerSlug = $bindable(),
		matchMajorFilter = $bindable(),
		matchMinGpa = $bindable(),
		matchSortBy = $bindable(),
		matchedPartnerOptions,
		matchedMajorOptions,

		finalizedPlacements,
		finalizedEmailSet,
		finalizingEmail,
		clearingFinalized,

		filteredUnplaced,
		unplacedSearch = $bindable(),
		unplacedBottleneck = $bindable(),
		unplacedMajor = $bindable(),
		unplacedSortBy = $bindable(),
		unplacedBottleneckOptions,
		unplacedMajorOptions,

		filteredUniversityFills,
		fillSearch = $bindable(),
		fillRegion = $bindable(),
		fillStatusFilter = $bindable(),
		fillSortBy = $bindable(),
		fillRegionOptions,

		filteredShortlists,
		shortlistSearch = $bindable(),
		shortlistPartnerSlug = $bindable(),
		shortlistMajor = $bindable(),
		shortlistQuotaFilter = $bindable(),
		shortlistMinGpa = $bindable(),
		shortlistHideEmpty = $bindable(),
		shortlistMajorOptions,

		onExportCsv,
		onViewInApplications,
		onInspectPartner,
		onJumpToPartnerMatched,
		onEnableFallbackAndRun,
		onResetFilters,
		onFinalizePlacement,
		onUnfinalizePlacement,
		onClearAllFinalized
	}: Props = $props();

	let mobileFiltersOpen = $state(false);
	let expandedEmail = $state<string | null>(null);
	let finalizedDrawerOpen = $state(false);

	function isRowFinalized(row: AdminPlacementRow): boolean {
		return Boolean(row.finalized) || finalizedEmailSet.has(row.studentEmail);
	}

	const appByEmail = $derived.by(() => {
		const map = new Map<string, AdminApplicationSummary>();
		for (const a of applications) map.set(a.email, a);
		return map;
	});

	const partnerShortBySlug = $derived.by(() => {
		const map = new Map<string, string>();
		for (const p of partners) map.set(p.slug, p.shortName || p.officialName);
		return map;
	});

	const openSeatsRemaining = $derived(
		simulation.universityFills.reduce((sum, u) => sum + Math.max(0, u.leftSeats), 0)
	);

	const matchedActiveFilterCount = $derived(
		(matchSearch.trim() ? 1 : 0) +
			(matchRankFilter !== 'all' ? 1 : 0) +
			(matchLockFilter !== 'all' ? 1 : 0) +
			(matchPartnerSlug !== 'all' ? 1 : 0) +
			(matchMajorFilter !== 'all' ? 1 : 0) +
			(matchMinGpa > 0 ? 1 : 0)
	);

	const shortlistFilteredCandidatesCount = $derived(
		filteredShortlists.reduce((acc, sl) => acc + sl.candidates.length, 0)
	);

	const currentPageSize = $derived(
		matchTab === 'shortlists' || (matchTab === 'matched' && matchedLayout === 'grouped')
			? pageSizeGrouped
			: pageSizeFlat
	);

	const activeTotal = $derived.by(() => {
		if (matchTab === 'matched') {
			return matchedLayout === 'grouped' ? groupedPlacements.length : filteredPlacements.length;
		}
		if (matchTab === 'unplaced') return filteredUnplaced.length;
		if (matchTab === 'unis') return filteredUniversityFills.length;
		return filteredShortlists.length;
	});

	const totalPages = $derived(Math.max(1, Math.ceil(activeTotal / currentPageSize)));
	const clampedPage = $derived(Math.min(matchPage, totalPages));

	const pagedGroupedPartners = $derived(
		groupedPlacements.slice((clampedPage - 1) * pageSizeGrouped, clampedPage * pageSizeGrouped)
	);
	const pagedMatchedRows = $derived(
		filteredPlacements.slice((clampedPage - 1) * pageSizeFlat, clampedPage * pageSizeFlat)
	);
	const pagedUnplacedRows = $derived(
		filteredUnplaced.slice((clampedPage - 1) * pageSizeFlat, clampedPage * pageSizeFlat)
	);
	const pagedFillRows = $derived(
		filteredUniversityFills.slice((clampedPage - 1) * pageSizeFlat, clampedPage * pageSizeFlat)
	);
	const pagedShortlists = $derived(
		filteredShortlists.slice((clampedPage - 1) * pageSizeGrouped, clampedPage * pageSizeGrouped)
	);

	const availableTabs = $derived<MatchResultTab[]>(
		simulation.mode === 'shortlists' ? ['shortlists'] : ['matched', 'unplaced', 'unis']
	);

	function selectTab(tab: MatchResultTab) {
		matchTab = tab;
		matchPage = 1;
		expandedEmail = null;
	}

	function handleTabKeydown(e: KeyboardEvent, idx: number) {
		if (e.key !== 'ArrowLeft' && e.key !== 'ArrowRight') return;
		e.preventDefault();
		const nextIdx =
			e.key === 'ArrowRight'
				? (idx + 1) % availableTabs.length
				: (idx - 1 + availableTabs.length) % availableTabs.length;
		selectTab(availableTabs[nextIdx]);
	}

	function toggleExpand(email: string) {
		expandedEmail = expandedEmail === email ? null : email;
	}

	function preferenceFlagClass(prefRank: number): string {
		if (prefRank === 1) {
			return 'border-[color:color-mix(in_srgb,var(--ds-accent-brass)_38%,transparent)] text-[var(--ds-accent-brass)]';
		}
		if (prefRank === 0) {
			return 'border-[color:color-mix(in_srgb,var(--ds-status-warning)_36%,transparent)] text-[var(--ds-status-warning)]';
		}
		return 'border-[var(--ds-border-hairline)] text-[var(--ds-ink-secondary)]';
	}
</script>

<section
	class="rounded-[12px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] overflow-hidden"
	aria-label="Simulation Results"
>
	<!-- Tabs & Layout Switcher -->
	<div class="px-4 sm:px-5 py-3.5 border-b border-[var(--ds-border-hairline)] flex flex-wrap items-center justify-between gap-3">
		<div class="flex items-center gap-1.5 overflow-x-auto no-scrollbar" role="tablist" aria-label="Matching Result Views">
			{#if simulation.mode === 'shortlists'}
				<button
					type="button"
					role="tab"
					aria-selected={matchTab === 'shortlists'}
					onclick={() => selectTab('shortlists')}
					onkeydown={(e) => handleTabKeydown(e, 0)}
					class="focus-ring min-h-[40px] sm:min-h-0 h-9 px-3.5 rounded-[8px] text-[13.5px] font-semibold bg-[var(--ds-bg-subtle)] text-[var(--ds-ink-primary)] whitespace-nowrap cursor-pointer"
				>
					Ranked Shortlists ({filteredShortlists.length} / {simulation.shortlists.length})
				</button>
			{:else}
				<button
					type="button"
					role="tab"
					aria-selected={matchTab === 'matched'}
					onclick={() => selectTab('matched')}
					onkeydown={(e) => handleTabKeydown(e, 0)}
					class="focus-ring min-h-[40px] sm:min-h-0 h-9 px-3.5 rounded-[8px] text-[13.5px] whitespace-nowrap cursor-pointer {matchTab ===
					'matched'
						? 'bg-[var(--ds-bg-subtle)] text-[var(--ds-ink-primary)] font-semibold'
						: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] hover:bg-[var(--ds-bg-hover)] font-medium'}"
				>
					Matched ({filteredPlacements.length === simulation.placed
						? simulation.placed
						: `${filteredPlacements.length}/${simulation.placed}`})
				</button>

				<button
					type="button"
					role="tab"
					aria-selected={matchTab === 'unplaced'}
					onclick={() => selectTab('unplaced')}
					onkeydown={(e) => handleTabKeydown(e, 1)}
					class="focus-ring min-h-[40px] sm:min-h-0 h-9 px-3.5 rounded-[8px] text-[13.5px] whitespace-nowrap cursor-pointer {matchTab ===
					'unplaced'
						? 'bg-[var(--ds-bg-subtle)] text-[var(--ds-ink-primary)] font-semibold'
						: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] hover:bg-[var(--ds-bg-hover)] font-medium'}"
				>
					Unplaced ({filteredUnplaced.length === simulation.unplacedCount
						? simulation.unplacedCount
						: `${filteredUnplaced.length}/${simulation.unplacedCount}`})
				</button>

				<button
					type="button"
					role="tab"
					aria-selected={matchTab === 'unis'}
					onclick={() => selectTab('unis')}
					onkeydown={(e) => handleTabKeydown(e, 2)}
					class="focus-ring min-h-[40px] sm:min-h-0 h-9 px-3.5 rounded-[8px] text-[13.5px] whitespace-nowrap cursor-pointer {matchTab ===
					'unis'
						? 'bg-[var(--ds-bg-subtle)] text-[var(--ds-ink-primary)] font-semibold'
						: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] hover:bg-[var(--ds-bg-hover)] font-medium'}"
				>
					Fill Rates ({filteredUniversityFills.length})
				</button>
			{/if}
		</div>

		<div class="flex items-center gap-2.5 shrink-0 flex-wrap">
			{#if simulation.mode !== 'shortlists' && matchTab === 'matched'}
				<div class="inline-flex rounded-[8px] border border-[var(--ds-border-hairline)] p-0.5 bg-[var(--ds-bg-subtle)]">
					<button
						type="button"
						onclick={() => {
							matchedLayout = 'grouped';
							matchPage = 1;
						}}
						class="focus-ring h-8 px-3 rounded-[6px] text-[13px] cursor-pointer {matchedLayout === 'grouped'
							? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] font-semibold'
							: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] font-medium'}"
					>
						By University ({groupedPlacements.length})
					</button>
					<button
						type="button"
						onclick={() => {
							matchedLayout = 'roster';
							matchPage = 1;
						}}
						class="focus-ring h-8 px-3 rounded-[6px] text-[13px] cursor-pointer {matchedLayout === 'roster'
							? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] font-semibold'
							: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] font-medium'}"
					>
						Student Roster
					</button>
				</div>
			{/if}

			<button
				type="button"
				onclick={onExportCsv}
				class="focus-ring h-9 px-3.5 rounded-[8px] border border-[var(--ds-border-hairline)] hover:border-[var(--ds-border-strong)] text-[13px] font-medium text-[var(--ds-ink-primary)] whitespace-nowrap cursor-pointer"
			>
				Export CSV
			</button>
		</div>
	</div>

	<!-- Calm Neutral Tab Filtration Bar -->
	{#if finalizedPlacements.length > 0}
		<div class="border-b border-[var(--ds-border-hairline)] bg-[var(--ds-bg-subtle)]">
			<div class="px-4 sm:px-5 py-2.5 flex flex-wrap items-center justify-between gap-2 text-[13px]">
				<div class="flex items-center gap-2 min-w-0">
					<svg class="w-4 h-4 text-[var(--ds-status-success)] shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9">
						<rect x="4" y="11" width="16" height="9" rx="2" />
						<path d="M8 11V7a4 4 0 0 1 8 0v4" />
					</svg>
					<span class="text-[var(--ds-ink-primary)] font-medium truncate">
						<span class="font-data font-semibold">{finalizedPlacements.length}</span>
						{finalizedPlacements.length === 1 ? 'finalized placement' : 'finalized placements'}
					</span>
					<span class="hidden sm:inline text-[var(--ds-ink-muted)] truncate">
						excluded from next simulation pool
					</span>
				</div>
				<div class="flex items-center gap-2 shrink-0">
					<button
						type="button"
						aria-expanded={finalizedDrawerOpen}
						onclick={() => (finalizedDrawerOpen = !finalizedDrawerOpen)}
						class="focus-ring h-7 px-2.5 rounded-[6px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] hover:border-[var(--ds-border-strong)] text-xs font-medium text-[var(--ds-ink-primary)] cursor-pointer"
					>
						{finalizedDrawerOpen ? 'Hide list' : 'Manage'}
					</button>
					<button
						type="button"
						disabled={clearingFinalized}
						onclick={onClearAllFinalized}
						class="focus-ring h-7 px-2.5 rounded-[6px] border border-[color:color-mix(in_srgb,var(--ds-status-critical)_32%,transparent)] text-xs font-medium text-[var(--ds-status-critical)] hover:bg-[var(--ds-bg-hover)] cursor-pointer disabled:opacity-45"
					>
						{clearingFinalized ? 'Clearing…' : 'Clear all'}
					</button>
				</div>
			</div>
			{#if finalizedDrawerOpen}
				<div class="px-4 sm:px-5 pb-3 pt-1 divide-y divide-[var(--ds-border-hairline)] border-t border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] max-h-60 overflow-y-auto">
					{#each finalizedPlacements as fp (fp.studentEmail)}
						<div class="py-2 flex items-center justify-between gap-3 text-[13px]">
							<div class="min-w-0 flex items-center gap-2 flex-wrap">
								<button
									type="button"
									onclick={() => onViewInApplications(fp.studentEmail)}
									class="focus-ring font-medium text-[var(--ds-ink-primary)] hover:underline truncate cursor-pointer"
								>
									{fp.studentName || fp.studentEmail}
								</button>
								<span class="text-[var(--ds-ink-muted)]">&rarr;</span>
								<button
									type="button"
									onclick={() => onInspectPartner(fp.universitySlug)}
									class="focus-ring text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] hover:underline truncate cursor-pointer"
								>
									{fp.universityName}
								</button>
								{#if fp.seatLabel}
									<span class="font-data text-xs text-[var(--ds-ink-muted)]">({fp.seatLabel})</span>
								{/if}
							</div>
							<button
								type="button"
								disabled={finalizingEmail === fp.studentEmail}
								onclick={() => onUnfinalizePlacement(fp.studentEmail)}
								class="focus-ring h-7 px-2.5 rounded-[6px] border border-[var(--ds-border-hairline)] hover:border-[var(--ds-border-strong)] text-xs font-medium text-[var(--ds-ink-primary)] shrink-0 cursor-pointer disabled:opacity-45"
							>
								{finalizingEmail === fp.studentEmail ? 'Undoing…' : 'Undo'}
							</button>
						</div>
					{/each}
				</div>
			{/if}
		</div>
	{/if}

	<div class="px-4 sm:px-5 py-3.5 border-b border-[var(--ds-border-hairline)] bg-[var(--ds-bg-sidebar)] space-y-3">
		{#if simulation.mode === 'shortlists' || matchTab === 'shortlists'}
			<div class="flex flex-col sm:flex-row sm:items-center gap-2.5">
				<div class="relative flex-1 min-w-0">
					<svg class="w-4 h-4 text-[var(--ds-ink-muted)] absolute left-3 top-2.5 pointer-events-none" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
						<circle cx="11" cy="11" r="8" />
						<line x1="21" y1="21" x2="16.65" y2="16.65" />
					</svg>
					<input
						type="text"
						value={shortlistSearch}
						oninput={(e) => {
							shortlistSearch = (e.currentTarget as HTMLInputElement).value;
							matchPage = 1;
						}}
						placeholder="Search university, country, student, AUC ID, or major…"
						class="focus-ring w-full h-9 pl-9 pr-3 rounded-[8px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] focus:border-[var(--ds-border-strong)] text-[13.5px] text-[var(--ds-ink-primary)] placeholder:text-[var(--ds-ink-muted)]"
					/>
				</div>

				<div class="flex items-center gap-2 flex-wrap">
					<select
						aria-label="Filter shortlist partner"
						value={shortlistPartnerSlug}
						onchange={(e) => {
							shortlistPartnerSlug = (e.currentTarget as HTMLSelectElement).value;
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium max-w-[210px] truncate cursor-pointer"
					>
						<option value="all">All Partners ({simulation.shortlists.length})</option>
						{#each simulation.shortlists as sl (sl.slug)}
							<option value={sl.slug}>{sl.name}</option>
						{/each}
					</select>

					<select
						aria-label="Filter shortlist major"
						value={shortlistMajor}
						onchange={(e) => {
							shortlistMajor = (e.currentTarget as HTMLSelectElement).value;
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium max-w-[185px] truncate cursor-pointer"
					>
						<option value="all">All Majors</option>
						{#each shortlistMajorOptions as maj (maj)}
							<option value={maj}>{maj}</option>
						{/each}
					</select>

					<select
						aria-label="Filter shortlist minimum GPA"
						value={String(shortlistMinGpa)}
						onchange={(e) => {
							shortlistMinGpa = Number((e.currentTarget as HTMLSelectElement).value);
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium cursor-pointer"
					>
						<option value="0">Any GPA</option>
						<option value="3.7">GPA ≥ 3.70</option>
						<option value="3.5">GPA ≥ 3.50</option>
						<option value="3.2">GPA ≥ 3.20</option>
						<option value="3">GPA ≥ 3.00</option>
					</select>
				</div>
			</div>

			<div class="flex items-center justify-between flex-wrap gap-2">
				<div class="flex items-center gap-3 flex-wrap">
					<div class="flex items-center gap-1.5 flex-wrap">
						{#each [['all', 'All Ranked'], ['in_quota', 'In Quota Only'], ['waitlist', 'Waitlist Only']] as [key, label] (key)}
							<button
								type="button"
								onclick={() => {
									shortlistQuotaFilter = key as ShortlistQuotaFilter;
									matchPage = 1;
								}}
								class="focus-ring h-8 px-3 rounded-[6px] border text-[13px] cursor-pointer {shortlistQuotaFilter === key
									? 'font-semibold bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-strong)]'
									: 'font-medium border-transparent text-[var(--ds-ink-secondary)] hover:bg-[var(--ds-bg-hover)] hover:text-[var(--ds-ink-primary)]'}"
							>
								{label}
							</button>
						{/each}
					</div>
					<label class="inline-flex items-center gap-1.5 text-[13px] text-[var(--ds-ink-secondary)] cursor-pointer">
						<input
							type="checkbox"
							checked={shortlistHideEmpty}
							onchange={(e) => {
								shortlistHideEmpty = (e.currentTarget as HTMLInputElement).checked;
								matchPage = 1;
							}}
							class="w-4 h-4 rounded accent-[var(--ds-accent-navy)]"
						/>
						<span>Hide empty partners</span>
					</label>
				</div>

				<div class="flex items-center gap-3 text-[13px] text-[var(--ds-ink-muted)] font-data">
					<span>
						<strong class="text-[var(--ds-ink-primary)]">{filteredShortlists.length}</strong> partners,
						<strong class="text-[var(--ds-ink-primary)]">{shortlistFilteredCandidatesCount}</strong> candidates
					</span>
					{#if shortlistSearch || shortlistPartnerSlug !== 'all' || shortlistMajor !== 'all' || shortlistQuotaFilter !== 'all' || shortlistMinGpa > 0 || !shortlistHideEmpty}
						<button
							type="button"
							onclick={() => onResetFilters('shortlists')}
							class="focus-ring font-ui font-medium text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] underline cursor-pointer"
						>
							Reset
						</button>
					{/if}
				</div>
			</div>
		{:else if matchTab === 'matched'}
			<div class="flex items-center gap-2.5">
				<div class="relative flex-1 min-w-0">
					<svg class="w-4 h-4 text-[var(--ds-ink-muted)] absolute left-3 top-2.5 pointer-events-none" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
						<circle cx="11" cy="11" r="8" />
						<line x1="21" y1="21" x2="16.65" y2="16.65" />
					</svg>
					<input
						type="text"
						value={matchSearch}
						oninput={(e) => {
							matchSearch = (e.currentTarget as HTMLInputElement).value;
							matchPage = 1;
						}}
						placeholder="Search student, AUC ID, major, seat slot, or partner…"
						class="focus-ring w-full h-9 pl-9 pr-3 rounded-[8px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] focus:border-[var(--ds-border-strong)] text-[13.5px] text-[var(--ds-ink-primary)] placeholder:text-[var(--ds-ink-muted)]"
					/>
				</div>

				<button
					type="button"
					onclick={() => (mobileFiltersOpen = !mobileFiltersOpen)}
					class="md:hidden focus-ring h-9 px-3 rounded-[8px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] text-[13px] font-medium text-[var(--ds-ink-primary)] shrink-0 cursor-pointer"
				>
					Filters{matchedActiveFilterCount > 0 ? ` (${matchedActiveFilterCount})` : ''}
				</button>
			</div>

			<div class="{mobileFiltersOpen ? 'flex' : 'hidden md:flex'} flex-wrap items-center justify-between gap-2.5">
				<div class="flex items-center gap-1.5 flex-wrap">
					{#each [['all', 'All Ranks'], ['1', '1st Choice'], ['2', '2nd'], ['3', '3rd'], ['0', 'Fallback']] as [key, label] (key)}
						<button
							type="button"
							onclick={() => {
								matchRankFilter = key as 'all' | '1' | '2' | '3' | '0';
								matchPage = 1;
							}}
							class="focus-ring h-8 px-3 rounded-[6px] border text-[13px] whitespace-nowrap cursor-pointer {matchRankFilter === key
								? 'font-semibold bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-strong)]'
								: 'font-medium border-transparent text-[var(--ds-ink-secondary)] hover:bg-[var(--ds-bg-hover)] hover:text-[var(--ds-ink-primary)]'}"
						>
							{label}
						</button>
					{/each}
					{#if finalizedPlacements.length > 0}
						<span class="h-4 w-px bg-[var(--ds-border-hairline)] mx-1 hidden sm:inline-block"></span>
						{#each [['all', 'All Status'], ['finalized', 'Finalized'], ['simulated', 'Simulated']] as [key, label] (key)}
							<button
								type="button"
								onclick={() => {
									matchLockFilter = key as 'all' | 'finalized' | 'simulated';
									matchPage = 1;
								}}
								class="focus-ring h-8 px-2.5 rounded-[6px] border text-[13px] whitespace-nowrap cursor-pointer {matchLockFilter === key
									? 'font-semibold bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-strong)]'
									: 'font-medium border-transparent text-[var(--ds-ink-secondary)] hover:bg-[var(--ds-bg-hover)] hover:text-[var(--ds-ink-primary)]'}"
							>
								{label}
							</button>
						{/each}
					{/if}
				</div>

				<div class="flex items-center gap-2 flex-wrap">
					<select
						aria-label="Filter by partner university"
						value={matchPartnerSlug}
						onchange={(e) => {
							matchPartnerSlug = (e.currentTarget as HTMLSelectElement).value;
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium max-w-[200px] truncate cursor-pointer"
					>
						<option value="all">All Partners ({matchedPartnerOptions.length})</option>
						{#each matchedPartnerOptions as p (p.slug)}
							<option value={p.slug}>{p.name}</option>
						{/each}
					</select>

					<select
						aria-label="Filter by major"
						value={matchMajorFilter}
						onchange={(e) => {
							matchMajorFilter = (e.currentTarget as HTMLSelectElement).value;
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium max-w-[185px] truncate cursor-pointer"
					>
						<option value="all">All Majors</option>
						{#each matchedMajorOptions as maj (maj)}
							<option value={maj}>{maj}</option>
						{/each}
					</select>

					<select
						aria-label="Filter by minimum GPA"
						value={String(matchMinGpa)}
						onchange={(e) => {
							matchMinGpa = Number((e.currentTarget as HTMLSelectElement).value);
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium cursor-pointer"
					>
						<option value="0">Any GPA</option>
						<option value="3.7">GPA ≥ 3.70</option>
						<option value="3.5">GPA ≥ 3.50</option>
						<option value="3.2">GPA ≥ 3.20</option>
						<option value="3">GPA ≥ 3.00</option>
					</select>

					<select
						aria-label="Sort matched placements"
						value={matchSortBy}
						onchange={(e) => {
							matchSortBy = (e.currentTarget as HTMLSelectElement).value as PlacementSortKey;
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium cursor-pointer"
					>
						<option value="score_desc">Sort: Fit Score ↓</option>
						<option value="gpa_desc">Sort: GPA ↓</option>
						<option value="rank_asc">Sort: Pref Rank ↑</option>
						<option value="uni_asc">Sort: University A–Z</option>
						<option value="name_asc">Sort: Student A–Z</option>
					</select>

					{#if matchedActiveFilterCount > 0}
						<button
							type="button"
							onclick={() => onResetFilters('matched')}
							class="focus-ring text-[13px] font-medium text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] underline px-1 cursor-pointer"
						>
							Reset
						</button>
					{/if}
				</div>
			</div>
		{:else if matchTab === 'unplaced'}
			<div class="flex flex-col sm:flex-row sm:items-center gap-2.5">
				<div class="relative flex-1 min-w-0">
					<svg class="w-4 h-4 text-[var(--ds-ink-muted)] absolute left-3 top-2.5 pointer-events-none" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
						<circle cx="11" cy="11" r="8" />
						<line x1="21" y1="21" x2="16.65" y2="16.65" />
					</svg>
					<input
						type="text"
						value={unplacedSearch}
						oninput={(e) => {
							unplacedSearch = (e.currentTarget as HTMLInputElement).value;
							matchPage = 1;
						}}
						placeholder="Search unplaced student, AUC ID, preferences, or reason…"
						class="focus-ring w-full h-9 pl-9 pr-3 rounded-[8px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] text-[13.5px] text-[var(--ds-ink-primary)] placeholder:text-[var(--ds-ink-muted)]"
					/>
				</div>

				<div class="flex items-center gap-2 flex-wrap">
					<select
						aria-label="Filter unplaced by major"
						value={unplacedMajor}
						onchange={(e) => {
							unplacedMajor = (e.currentTarget as HTMLSelectElement).value;
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium max-w-[185px] truncate cursor-pointer"
					>
						<option value="all">All Majors</option>
						{#each unplacedMajorOptions as maj (maj)}
							<option value={maj}>{maj}</option>
						{/each}
					</select>

					<select
						aria-label="Sort unplaced applicants"
						value={unplacedSortBy}
						onchange={(e) => {
							unplacedSortBy = (e.currentTarget as HTMLSelectElement).value as 'gpa_desc' | 'name_asc';
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium cursor-pointer"
					>
						<option value="gpa_desc">Sort: GPA ↓</option>
						<option value="name_asc">Sort: Name A–Z</option>
					</select>
				</div>
			</div>

			<div class="flex items-center justify-between flex-wrap gap-2">
				<div class="flex items-center gap-1.5 flex-wrap">
					<button
						type="button"
						onclick={() => {
							unplacedBottleneck = 'all';
							matchPage = 1;
						}}
						class="focus-ring h-8 px-3 rounded-[6px] border text-[13px] cursor-pointer {unplacedBottleneck === 'all'
							? 'font-semibold bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-strong)]'
							: 'font-medium border-transparent text-[var(--ds-ink-secondary)] hover:bg-[var(--ds-bg-hover)] hover:text-[var(--ds-ink-primary)]'}"
					>
						All Bottlenecks
					</button>
					{#each unplacedBottleneckOptions as bn (bn)}
						<button
							type="button"
							onclick={() => {
								unplacedBottleneck = bn;
								matchPage = 1;
							}}
							class="focus-ring h-8 px-3 rounded-[6px] border text-[13px] cursor-pointer {unplacedBottleneck === bn
								? 'font-semibold bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-strong)]'
								: 'font-medium border-transparent text-[var(--ds-ink-secondary)] hover:bg-[var(--ds-bg-hover)] hover:text-[var(--ds-ink-primary)]'}"
						>
							{bn}
						</button>
					{/each}
				</div>
				{#if unplacedSearch || unplacedBottleneck !== 'all' || unplacedMajor !== 'all'}
					<button
						type="button"
						onclick={() => onResetFilters('unplaced')}
						class="focus-ring text-[13px] font-medium text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] underline cursor-pointer"
					>
						Reset
					</button>
				{/if}
			</div>
		{:else}
			<div class="flex flex-col sm:flex-row sm:items-center gap-2.5">
				<div class="relative flex-1 min-w-0">
					<svg class="w-4 h-4 text-[var(--ds-ink-muted)] absolute left-3 top-2.5 pointer-events-none" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
						<circle cx="11" cy="11" r="8" />
						<line x1="21" y1="21" x2="16.65" y2="16.65" />
					</svg>
					<input
						type="text"
						value={fillSearch}
						oninput={(e) => {
							fillSearch = (e.currentTarget as HTMLInputElement).value;
							matchPage = 1;
						}}
						placeholder="Search partner university, country, or region…"
						class="focus-ring w-full h-9 pl-9 pr-3 rounded-[8px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] text-[13.5px] text-[var(--ds-ink-primary)] placeholder:text-[var(--ds-ink-muted)]"
					/>
				</div>

				<div class="flex items-center gap-2 flex-wrap">
					<select
						aria-label="Filter fill rates by region"
						value={fillRegion}
						onchange={(e) => {
							fillRegion = (e.currentTarget as HTMLSelectElement).value;
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium cursor-pointer"
					>
						<option value="all">All Regions</option>
						{#each fillRegionOptions as reg (reg)}
							<option value={reg}>{reg}</option>
						{/each}
					</select>

					<select
						aria-label="Sort partner fill rates"
						value={fillSortBy}
						onchange={(e) => {
							fillSortBy = (e.currentTarget as HTMLSelectElement).value as FillSortKey;
							matchPage = 1;
						}}
						class="auc-select focus-ring h-9 px-3 rounded-[8px] border text-[13px] font-medium cursor-pointer"
					>
						<option value="demand_desc">Sort: Demand Ratio ↓</option>
						<option value="fill_desc">Sort: Fill % ↓</option>
						<option value="open_desc">Sort: Open Seats ↓</option>
						<option value="cutoff_desc">Sort: Cutoff Score ↓</option>
						<option value="name_asc">Sort: Name A–Z</option>
					</select>
				</div>
			</div>

			<div class="flex items-center justify-between flex-wrap gap-2">
				<div class="flex items-center gap-1.5 flex-wrap">
					{#each [['all', 'All Partners'], ['full', 'Full (100%)'], ['open', 'Open Seats'], ['high', 'High Demand (≥3×)'], ['empty', '0 Placed']] as [key, label] (key)}
						<button
							type="button"
							onclick={() => {
								fillStatusFilter = key as FillStatusFilter;
								matchPage = 1;
							}}
							class="focus-ring h-8 px-3 rounded-[6px] border text-[13px] cursor-pointer {fillStatusFilter === key
								? 'font-semibold bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-strong)]'
								: 'font-medium border-transparent text-[var(--ds-ink-secondary)] hover:bg-[var(--ds-bg-hover)] hover:text-[var(--ds-ink-primary)]'}"
						>
							{label}
						</button>
					{/each}
				</div>
				{#if fillSearch || fillRegion !== 'all' || fillStatusFilter !== 'all'}
					<button
						type="button"
						onclick={() => onResetFilters('unis')}
						class="focus-ring text-[13px] font-medium text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] underline cursor-pointer"
					>
						Reset
					</button>
				{/if}
			</div>
		{/if}
	</div>

	<!-- Results Content Body -->
	{#if simulation.mode === 'shortlists' || matchTab === 'shortlists'}
		<div class="p-4 sm:p-5 bg-[var(--ds-bg-canvas)]">
			{#if pagedShortlists.length === 0}
				<div class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] p-8 text-center text-sm text-[var(--ds-ink-secondary)]">
					No partner shortlists match your current filters.
				</div>
			{:else}
				<div class="grid grid-cols-1 lg:grid-cols-2 gap-4">
					{#each pagedShortlists as sl (sl.slug)}
						<article class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] overflow-hidden flex flex-col">
							<div class="px-4 py-3.5 border-b border-[var(--ds-border-hairline)] bg-[var(--ds-bg-sidebar)] flex items-center justify-between gap-2">
								<div class="min-w-0">
									<button
										type="button"
										onclick={() => onInspectPartner(sl.slug)}
										class="focus-ring font-semibold text-[15.5px] text-[var(--ds-ink-primary)] hover:underline text-left truncate block max-w-full cursor-pointer"
									>
										{sl.name}
									</button>
									<div class="text-[13px] text-[var(--ds-ink-secondary)] mt-0.5">
										{sl.country} · {sl.eligibleCount} eligible candidates
									</div>
								</div>
								<span class="flag-chip border border-[var(--ds-border-hairline)] font-data text-[var(--ds-ink-secondary)] shrink-0">
									{sl.totalSeats} seats
								</span>
							</div>

							<div class="divide-y divide-[var(--ds-border-hairline)] text-[13.5px]">
								{#each sl.candidates as c, idx (c.rank)}
									{@const prevInQuota = idx > 0 && sl.candidates[idx - 1].rank <= sl.totalSeats}
									{@const isWaitlistCutoff = c.rank > sl.totalSeats && prevInQuota}
									{@const inQuota = c.rank <= sl.totalSeats}
									{#if isWaitlistCutoff}
										<div class="px-4 py-2 bg-[var(--ds-bg-subtle)] text-xs font-medium text-[var(--ds-ink-muted)]">
											Waitlist Cutoff (Below Seat Quota {sl.totalSeats})
										</div>
									{/if}
									<button
										type="button"
										onclick={() => onViewInApplications(c.studentEmail)}
										class="focus-ring w-full text-left px-4 py-3 hover:bg-[var(--ds-bg-hover)] flex items-center justify-between gap-2.5 cursor-pointer"
									>
										<div class="min-w-0 flex items-center gap-2.5">
											<span
												class="w-7 h-7 rounded-full flex items-center justify-center font-data text-xs font-semibold shrink-0 bg-[var(--ds-bg-subtle)] {inQuota
													? 'text-[var(--ds-ink-primary)]'
													: 'text-[var(--ds-ink-muted)]'}"
											>
												{c.rank}
											</span>
											<div class="min-w-0">
												<div class="font-medium text-[14px] text-[var(--ds-ink-primary)] truncate flex items-center gap-1.5 flex-wrap">
													<span>{c.studentName}</span>
													{#if c.statementMissing}
														<span class="flag-chip border border-[var(--ds-border-hairline)] text-[var(--ds-ink-secondary)]">
															Unrated Stmt
														</span>
													{/if}
												</div>
												<div class="text-[13px] text-[var(--ds-ink-secondary)] truncate">
													{c.studentMajor}
													<span class="font-data text-[var(--ds-ink-primary)] ml-1">GPA {c.studentGpa.toFixed(2)}</span>
												</div>
											</div>
										</div>
										<div class="text-right shrink-0">
											<div class="font-data font-semibold text-[14px] text-[var(--ds-ink-primary)]">{c.score.toFixed(3)}</div>
											<div class="text-xs font-medium {inQuota ? 'text-[var(--ds-status-success)]' : 'text-[var(--ds-ink-muted)]'}">
												{inQuota ? 'In quota' : 'Waitlist'}
											</div>
										</div>
									</button>
								{:else}
									<div class="px-4 py-5 text-[13px] text-[var(--ds-ink-secondary)]">
										No eligible candidates for this partner under current filters.
									</div>
								{/each}
							</div>
						</article>
					{/each}
				</div>
			{/if}
		</div>
	{:else if matchTab === 'matched'}
		{#if matchedLayout === 'grouped'}
			<div class="p-4 sm:p-5 bg-[var(--ds-bg-canvas)]">
				{#if pagedGroupedPartners.length === 0}
					<div class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] p-8 text-center text-sm text-[var(--ds-ink-secondary)]">
						No matched placements match your current filters.
					</div>
				{:else}
					<div class="grid grid-cols-1 lg:grid-cols-2 gap-4">
						{#each pagedGroupedPartners as g (g.slug)}
							{@const fillPct = g.totalSeats > 0 ? Math.min(100, Math.round((g.totalPlacedAtPartner / g.totalSeats) * 100)) : 0}
							{@const full = g.openSeats === 0}
							<article class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] overflow-hidden flex flex-col">
								<div class="px-4 py-3.5 border-b border-[var(--ds-border-hairline)] bg-[var(--ds-bg-sidebar)] space-y-2.5">
									<div class="flex items-start justify-between gap-2.5">
										<div class="min-w-0">
											<button
												type="button"
												onclick={() => onInspectPartner(g.slug)}
												class="focus-ring text-left font-semibold text-[15.5px] text-[var(--ds-ink-primary)] hover:underline truncate block max-w-full cursor-pointer"
											>
												{g.name}
											</button>
											<div class="text-[13px] text-[var(--ds-ink-secondary)] mt-0.5 flex items-center gap-2.5 flex-wrap">
												{#if g.country}
													<span>{g.country}{g.region ? `, ${g.region}` : ''}</span>
												{/if}
												<span class="font-data text-[var(--ds-ink-muted)]">
													Cutoff {g.cutoffScore !== null ? g.cutoffScore.toFixed(3) : '—'}
												</span>
											</div>
										</div>
										<span class="flag-chip border border-[var(--ds-border-hairline)] text-[var(--ds-ink-secondary)] font-data shrink-0">
											{g.totalPlacedAtPartner}/{g.totalSeats} seats
										</span>
									</div>

									<div class="flex items-center gap-2.5">
										<div class="flex-1 h-1.5 rounded-full bg-[var(--ds-bg-subtle)] overflow-hidden">
											<div
												class="h-full rounded-full {full ? 'bg-[var(--ds-ink-primary)]/70' : 'bg-[var(--ds-ink-primary)]/35'}"
												style="width: {fillPct}%"
											></div>
										</div>
										<span class="font-data text-xs shrink-0 {full ? 'text-[var(--ds-ink-muted)]' : 'text-[var(--ds-ink-secondary)] font-medium'}">
											{full ? 'Full' : `${g.openSeats} open`}
										</span>
									</div>
								</div>

								<div class="divide-y divide-[var(--ds-border-hairline)]">
									{#each g.placements as r (r.studentEmail)}
										{@const expanded = expandedEmail === r.studentEmail}
										{@const locked = isRowFinalized(r)}
										{@const busy = finalizingEmail === r.studentEmail}
										{@const bd = expanded ? computeScoreBreakdown(r, appByEmail.get(r.studentEmail), simulation.weights) : null}
										<div>
											<div class="px-4 py-3 hover:bg-[var(--ds-bg-hover)] flex items-center justify-between gap-2.5 transition-[background-color] duration-150">
												<button
													type="button"
													aria-expanded={expanded}
													onclick={() => toggleExpand(r.studentEmail)}
													class="focus-ring flex-1 min-w-0 text-left flex items-center justify-between gap-3 cursor-pointer"
												>
													<div class="flex items-center gap-3 min-w-0">
														<span
															title={r.seatLabel}
															class="min-w-8 h-8 px-2 rounded-[6px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-subtle)] font-data text-xs font-semibold text-[var(--ds-ink-primary)] inline-flex items-center justify-center shrink-0"
														>
															{formatShortSeatLabel(r.seatLabel)}
														</span>
														<div class="min-w-0">
															<div class="flex items-center gap-2 flex-wrap">
																<span class="font-medium text-[14.5px] text-[var(--ds-ink-primary)] truncate">
																	{r.studentName}
																</span>
																<span class="flag-chip border {preferenceFlagClass(r.prefRank)}">
																	{r.rankLabel}
																</span>
																{#if locked}
																	<span class="flag-chip border border-[color:color-mix(in_srgb,var(--ds-status-success)_32%,transparent)] text-[var(--ds-status-success)] inline-flex items-center gap-1">
																		<svg class="w-3 h-3 shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
																			<rect x="4" y="11" width="16" height="9" rx="2" />
																			<path d="M8 11V7a4 4 0 0 1 8 0v4" />
																		</svg>
																		<span>Finalized</span>
																	</span>
																{/if}
															</div>
															<div class="text-[13px] text-[var(--ds-ink-secondary)] mt-0.5 truncate">
																{r.studentMajor}
																<span class="font-data text-[var(--ds-ink-primary)] ml-1.5">GPA {r.studentGpa.toFixed(2)}</span>
															</div>
														</div>
													</div>

													<div class="flex items-center gap-2 shrink-0">
														<span class="font-data text-[14px] font-semibold text-[var(--ds-ink-primary)]">
															{r.weight.toFixed(3)}
														</span>
														<svg
															class="w-4 h-4 text-[var(--ds-ink-muted)] transition-transform duration-150 {expanded ? 'rotate-90' : ''}"
															viewBox="0 0 24 24"
															fill="none"
															stroke="currentColor"
															stroke-width="2"
														>
															<polyline points="9 18 15 12 9 6" />
														</svg>
													</div>
												</button>

												<button
													type="button"
													disabled={busy}
													onclick={() => (locked ? onUnfinalizePlacement(r.studentEmail) : onFinalizePlacement(r))}
													title={locked ? 'Return student and seat to next simulation pool' : 'Lock this placement out of next simulation pool'}
													class="focus-ring h-7 px-2.5 rounded-[6px] border text-xs font-medium shrink-0 cursor-pointer transition-[background-color,border-color,color] duration-150 disabled:opacity-45 {locked
														? 'border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] hover:border-[var(--ds-border-strong)] text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)]'
														: 'border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] hover:border-[var(--ds-accent-navy)] text-[var(--ds-ink-primary)]'}"
												>
													{#if busy}
														…
													{:else if locked}
														Undo
													{:else}
														Finalize
													{/if}
												</button>
											</div>

											{#if expanded && bd}
												<div class="px-4 py-3.5 bg-[var(--ds-bg-subtle)] border-t border-[var(--ds-border-hairline)] space-y-2.5 text-[13px]">
													<div class="flex flex-wrap items-center justify-between gap-2">
														<span class="font-semibold text-[var(--ds-ink-primary)]">
															Why {r.studentName.split(' ')[0]} scored {r.weight.toFixed(3)} for {partnerShortBySlug.get(r.universitySlug) ?? r.universityName}
														</span>
														<button
															type="button"
															onclick={() => onViewInApplications(r.studentEmail)}
															class="focus-ring inline-flex items-center gap-1 font-medium text-[var(--ds-accent-navy)] hover:underline cursor-pointer"
														>
															<span>View in Applications</span>
															<svg class="w-3.5 h-3.5" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
																<polyline points="9 18 15 12 9 6" />
															</svg>
														</button>
													</div>
													<div class="h-2.5 w-full rounded-[4px] overflow-hidden flex gap-0.5 bg-[var(--ds-bg-surface)]">
														<div style="width: {bd.pctPref}%" class="bg-[var(--ds-seg-pref)]"></div>
														<div style="width: {bd.pctGpa}%" class="bg-[var(--ds-seg-gpa)]"></div>
														<div style="width: {bd.pctStmt}%" class="bg-[var(--ds-seg-stmt)]"></div>
														<div style="width: {bd.pctEq}%" class="bg-[var(--ds-seg-eq)]"></div>
													</div>
													<div class="flex flex-wrap items-center gap-x-4 gap-y-1 font-data text-xs text-[var(--ds-ink-secondary)]">
														<span>Choice <strong class="text-[var(--ds-ink-primary)]">+{bd.cPref.toFixed(3)}</strong></span>
														<span>GPA ({bd.gpa.toFixed(2)}) <strong class="text-[var(--ds-ink-primary)]">+{bd.cGpa.toFixed(3)}</strong></span>
														<span>
															Stmt ({bd.statementRating !== null ? `${bd.statementRating.toFixed(1)}/10` : 'Unrated'})
															<strong class="text-[var(--ds-ink-primary)]">+{bd.cStmt.toFixed(3)}</strong>
														</span>
														<span>Equity <strong class="text-[var(--ds-ink-primary)]">+{bd.cEq.toFixed(3)}</strong></span>
													</div>
												</div>
											{/if}
										</div>
									{/each}
								</div>
							</article>
						{/each}
					</div>
				{/if}
			</div>
		{:else}
			<!-- Student Roster View -->
			{#if pagedMatchedRows.length === 0}
				<div class="p-8 text-center text-sm text-[var(--ds-ink-secondary)]">
					No matched students match your current filters.
				</div>
			{:else}
				<div class="hidden md:block overflow-x-auto">
					<table class="w-full border-collapse text-left">
						<thead>
							<tr class="h-10 border-b border-[var(--ds-border-hairline)] text-[13px] font-medium text-[var(--ds-ink-muted)]">
								<th class="pl-5 pr-3 font-medium">Student</th>
								<th class="px-3 font-medium">Major</th>
								<th class="px-3 font-medium">Assigned Partner</th>
								<th class="px-3 font-medium">Preference</th>
								<th class="px-3 font-medium text-right">GPA</th>
								<th class="px-3 font-medium text-right">Fit Score</th>
								<th class="pl-3 pr-5 font-medium text-right">Placement</th>
							</tr>
						</thead>
						<tbody class="divide-y divide-[var(--ds-border-hairline)] text-[14.5px]">
							{#each pagedMatchedRows as r (r.studentEmail)}
								{@const expanded = expandedEmail === r.studentEmail}
								{@const locked = isRowFinalized(r)}
								{@const busy = finalizingEmail === r.studentEmail}
								{@const bd = expanded ? computeScoreBreakdown(r, appByEmail.get(r.studentEmail), simulation.weights) : null}
								<tr class="h-[54px] hover:bg-[var(--ds-bg-hover)]">
									<td class="pl-5 pr-3 py-2.5 min-w-0">
										<button
											type="button"
											aria-expanded={expanded}
											onclick={() => toggleExpand(r.studentEmail)}
											class="focus-ring w-full text-left flex items-start gap-2 cursor-pointer group"
										>
											<svg
												class="w-4 h-4 mt-0.5 text-[var(--ds-ink-muted)] shrink-0 transition-transform duration-150 {expanded ? 'rotate-90' : ''}"
												viewBox="0 0 24 24"
												fill="none"
												stroke="currentColor"
												stroke-width="2"
											>
												<polyline points="9 18 15 12 9 6" />
											</svg>
											<div class="min-w-0">
												<div class="font-medium text-[var(--ds-ink-primary)] truncate group-hover:underline">
													{r.studentName}
												</div>
												{#if r.studentAucId}
													<div class="font-data text-xs text-[var(--ds-ink-muted)]">#{r.studentAucId}</div>
												{/if}
											</div>
										</button>
									</td>
									<td class="px-3 py-2.5 text-[13.5px] text-[var(--ds-ink-secondary)] whitespace-nowrap">{r.studentMajor}</td>
									<td class="px-3 py-2.5 min-w-0">
										<button
											type="button"
											onclick={() => onInspectPartner(r.universitySlug)}
											class="focus-ring text-left font-medium text-[var(--ds-ink-primary)] hover:underline truncate block max-w-full cursor-pointer"
										>
											{r.universityName}
										</button>
									</td>
									<td class="px-3 py-2.5">
										<span class="flag-chip border {preferenceFlagClass(r.prefRank)}">
											{r.rankLabel}
										</span>
									</td>
									<td class="px-3 py-2.5 text-right font-data text-[var(--ds-ink-primary)]">{r.studentGpa.toFixed(2)}</td>
									<td class="px-3 py-2.5 text-right font-data font-semibold text-[var(--ds-ink-primary)]">{r.weight.toFixed(3)}</td>
									<td class="pl-3 pr-5 py-2.5 text-right whitespace-nowrap">
										{#if locked}
											<div class="inline-flex items-center justify-end gap-1.5">
												<span class="flag-chip border border-[color:color-mix(in_srgb,var(--ds-status-success)_32%,transparent)] text-[var(--ds-status-success)] inline-flex items-center gap-1">
													<svg class="w-3 h-3 shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
														<rect x="4" y="11" width="16" height="9" rx="2" />
														<path d="M8 11V7a4 4 0 0 1 8 0v4" />
													</svg>
													<span>Finalized</span>
												</span>
												<button
													type="button"
													disabled={busy}
													onclick={() => onUnfinalizePlacement(r.studentEmail)}
													class="focus-ring h-7 px-2 rounded-[6px] border border-[var(--ds-border-hairline)] hover:border-[var(--ds-border-strong)] text-xs font-medium text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] cursor-pointer disabled:opacity-45"
												>
													{busy ? '…' : 'Undo'}
												</button>
											</div>
										{:else}
											<button
												type="button"
												disabled={busy}
												onclick={() => onFinalizePlacement(r)}
												class="focus-ring h-7 px-2.5 rounded-[6px] border border-[var(--ds-border-hairline)] hover:border-[var(--ds-accent-navy)] text-xs font-medium text-[var(--ds-ink-primary)] cursor-pointer disabled:opacity-45"
											>
												{busy ? '…' : 'Finalize'}
											</button>
										{/if}
									</td>
								</tr>
								{#if expanded && bd}
									<tr>
										<td colspan="7" class="p-0">
											<div class="px-5 py-4 bg-[var(--ds-bg-subtle)] space-y-2.5 text-[13px]">
												<div class="flex flex-wrap items-center justify-between gap-2">
													<span class="font-semibold text-[var(--ds-ink-primary)]">
														Why {r.studentName.split(' ')[0]} scored {r.weight.toFixed(3)} for {partnerShortBySlug.get(r.universitySlug) ?? r.universityName}
													</span>
													<button
														type="button"
														onclick={() => onViewInApplications(r.studentEmail)}
														class="focus-ring inline-flex items-center gap-1 font-medium text-[var(--ds-accent-navy)] hover:underline cursor-pointer"
													>
														<span>View in Applications</span>
														<svg class="w-3.5 h-3.5" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
															<polyline points="9 18 15 12 9 6" />
														</svg>
													</button>
												</div>
												<div class="h-2.5 w-full max-w-lg rounded-[4px] overflow-hidden flex gap-0.5 bg-[var(--ds-bg-surface)]">
													<div style="width: {bd.pctPref}%" class="bg-[var(--ds-seg-pref)]"></div>
													<div style="width: {bd.pctGpa}%" class="bg-[var(--ds-seg-gpa)]"></div>
													<div style="width: {bd.pctStmt}%" class="bg-[var(--ds-seg-stmt)]"></div>
													<div style="width: {bd.pctEq}%" class="bg-[var(--ds-seg-eq)]"></div>
												</div>
												<div class="flex flex-wrap items-center gap-x-4 gap-y-1 font-data text-xs text-[var(--ds-ink-secondary)]">
													<span>Choice <strong class="text-[var(--ds-ink-primary)]">+{bd.cPref.toFixed(3)}</strong></span>
													<span>GPA ({bd.gpa.toFixed(2)}) <strong class="text-[var(--ds-ink-primary)]">+{bd.cGpa.toFixed(3)}</strong></span>
													<span>
														Stmt ({bd.statementRating !== null ? `${bd.statementRating.toFixed(1)}/10` : 'Unrated'})
														<strong class="text-[var(--ds-ink-primary)]">+{bd.cStmt.toFixed(3)}</strong>
													</span>
													<span>Equity <strong class="text-[var(--ds-ink-primary)]">+{bd.cEq.toFixed(3)}</strong></span>
												</div>
											</div>
										</td>
									</tr>
								{/if}
							{/each}
						</tbody>
					</table>
				</div>

				<!-- Mobile Roster Cards -->
				<div class="md:hidden p-3 space-y-2.5 bg-[var(--ds-bg-canvas)]">
					{#each pagedMatchedRows as r (r.studentEmail)}
						{@const expanded = expandedEmail === r.studentEmail}
						{@const locked = isRowFinalized(r)}
						{@const busy = finalizingEmail === r.studentEmail}
						{@const bd = expanded ? computeScoreBreakdown(r, appByEmail.get(r.studentEmail), simulation.weights) : null}
						<article class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] overflow-hidden">
							<button
								type="button"
								aria-expanded={expanded}
								onclick={() => toggleExpand(r.studentEmail)}
								class="focus-ring w-full text-left p-4 space-y-2 cursor-pointer"
							>
								<div class="flex items-start justify-between gap-2">
									<div class="min-w-0">
										<div class="font-semibold text-[15px] text-[var(--ds-ink-primary)] truncate">{r.studentName}</div>
										<div class="text-[13px] text-[var(--ds-ink-secondary)] truncate">{r.studentMajor}</div>
									</div>
									<span class="flag-chip border {preferenceFlagClass(r.prefRank)} shrink-0">{r.rankLabel}</span>
								</div>
								<div class="flex items-center justify-between text-[13px] text-[var(--ds-ink-secondary)]">
									<span class="truncate">{r.universityName}</span>
									<span class="font-data font-semibold text-[var(--ds-ink-primary)] shrink-0 ml-2">
										{r.weight.toFixed(3)}
									</span>
								</div>
							</button>
							<div class="px-4 py-2.5 border-t border-[var(--ds-border-hairline)] flex items-center justify-between gap-2 text-xs">
								{#if locked}
									<span class="flag-chip border border-[color:color-mix(in_srgb,var(--ds-status-success)_32%,transparent)] text-[var(--ds-status-success)]">
										Finalized
									</span>
									<button
										type="button"
										disabled={busy}
										onclick={() => onUnfinalizePlacement(r.studentEmail)}
										class="focus-ring h-8 px-3 rounded-[6px] border border-[var(--ds-border-hairline)] text-xs font-medium text-[var(--ds-ink-primary)] cursor-pointer disabled:opacity-45"
									>
										{busy ? 'Undoing…' : 'Undo'}
									</button>
								{:else}
									<span class="text-[var(--ds-ink-muted)]">Simulated</span>
									<button
										type="button"
										disabled={busy}
										onclick={() => onFinalizePlacement(r)}
										class="focus-ring h-8 px-3 rounded-[6px] border border-[var(--ds-border-hairline)] text-xs font-medium text-[var(--ds-ink-primary)] cursor-pointer disabled:opacity-45"
									>
										{busy ? 'Finalizing…' : 'Finalize'}
									</button>
								{/if}
							</div>
							{#if expanded && bd}
								<div class="px-4 py-3 bg-[var(--ds-bg-subtle)] border-t border-[var(--ds-border-hairline)] space-y-2 text-[13px]">
									<div class="flex justify-between items-center">
										<span class="font-data text-[var(--ds-ink-secondary)]">GPA {bd.gpa.toFixed(2)}</span>
										<button
											type="button"
											onclick={() => onViewInApplications(r.studentEmail)}
											class="inline-flex items-center gap-1 font-medium text-[var(--ds-accent-navy)] hover:underline cursor-pointer"
										>
											<span>View in Applications</span>
											<svg class="w-3.5 h-3.5" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
												<polyline points="9 18 15 12 9 6" />
											</svg>
										</button>
									</div>
								</div>
							{/if}
						</article>
					{/each}
				</div>
			{/if}
		{/if}
	{:else if matchTab === 'unplaced'}
		{#if !simulation.allowUnranked && openSeatsRemaining > 0 && filteredUnplaced.length > 0}
			<div class="px-4 sm:px-5 py-3.5 bg-[var(--ds-bg-subtle)] border-b border-[var(--ds-border-hairline)] flex flex-wrap items-center justify-between gap-2.5 text-[13px]">
				<span class="text-[var(--ds-ink-secondary)]">
					<strong class="text-[var(--ds-ink-primary)]">{openSeatsRemaining} open seats available:</strong>
					Ranked choices are full, but enabling unranked fallback can place more eligible students.
				</span>
				<button
					type="button"
					onclick={onEnableFallbackAndRun}
					class="focus-ring h-8 px-3.5 rounded-[7px] bg-[var(--ds-accent-navy)] hover:bg-[var(--ds-accent-navy-hover)] text-[var(--ds-accent-navy-ink)] text-[13px] font-semibold cursor-pointer"
				>
					Enable Fallback &amp; Run
				</button>
			</div>
		{/if}

		<div class="p-4 sm:p-5 bg-[var(--ds-bg-canvas)]">
			{#if pagedUnplacedRows.length === 0}
				<div class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] p-8 text-center text-sm text-[var(--ds-ink-secondary)]">
					No unplaced students match your current filters.
				</div>
			{:else}
				<div class="grid grid-cols-1 lg:grid-cols-2 gap-4">
					{#each pagedUnplacedRows as u (u.studentEmail)}
						<article class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] p-4 space-y-2.5">
							<div class="flex items-start justify-between gap-2">
								<div class="min-w-0">
									<button
										type="button"
										onclick={() => onViewInApplications(u.studentEmail)}
										class="focus-ring text-left font-semibold text-[15px] text-[var(--ds-ink-primary)] hover:underline truncate block max-w-full cursor-pointer"
									>
										{u.studentName}
									</button>
									<div class="text-[13px] text-[var(--ds-ink-secondary)] mt-0.5">
										{u.studentMajor}
										<span class="font-data ml-1.5 {u.gpa < 2.8 ? 'text-[var(--ds-status-critical)]' : 'text-[var(--ds-ink-primary)]'}">
											GPA {u.gpa.toFixed(2)}
										</span>
									</div>
								</div>
								<span class="flag-chip border border-[color:color-mix(in_srgb,var(--ds-status-critical)_35%,transparent)] text-[var(--ds-status-critical)] shrink-0">
									{u.bottleneck}
								</span>
							</div>

							{#if u.prefsLabel}
								<div class="px-3 py-2 rounded-[6px] bg-[var(--ds-bg-subtle)] text-[13px] text-[var(--ds-ink-primary)]">
									<span class="text-[var(--ds-ink-muted)] mr-1">Requested:</span>{u.prefsLabel}
								</div>
							{/if}

							<p class="text-[13px] text-[var(--ds-ink-secondary)] leading-relaxed">{u.reason}</p>
						</article>
					{/each}
				</div>
			{/if}
		</div>
	{:else}
		<div class="p-4 sm:p-5 bg-[var(--ds-bg-canvas)]">
			{#if pagedFillRows.length === 0}
				<div class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] p-8 text-center text-sm text-[var(--ds-ink-secondary)]">
					No partner fill rates match your current filters.
				</div>
			{:else}
				<div class="grid grid-cols-1 md:grid-cols-2 gap-4">
					{#each pagedFillRows as u (u.slug)}
						{@const pct = u.totalSeats > 0 ? Math.min(100, Math.round((u.filledSeats / u.totalSeats) * 100)) : 0}
						{@const full = u.leftSeats === 0 && u.totalSeats > 0}
						<article class="rounded-[10px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] p-4 space-y-3">
							<div class="flex items-start justify-between gap-2">
								<div class="min-w-0">
									<button
										type="button"
										onclick={() => onInspectPartner(u.slug)}
										class="focus-ring font-semibold text-[15px] text-[var(--ds-ink-primary)] hover:underline text-left truncate block max-w-full cursor-pointer"
									>
										{u.name}
									</button>
									<div class="text-[13px] text-[var(--ds-ink-secondary)]">{u.country}, {u.region}</div>
								</div>
								<span
									class="flag-chip border font-data shrink-0 {u.demandRatio >= 3
										? 'border-[color:color-mix(in_srgb,var(--ds-status-critical)_35%,transparent)] text-[var(--ds-status-critical)]'
										: 'border-[var(--ds-border-hairline)] text-[var(--ds-ink-secondary)]'}"
								>
									{u.demandRatio.toFixed(1)}× demand
								</span>
							</div>

							<div class="space-y-1.5">
								<div class="flex justify-between text-[13px] font-data text-[var(--ds-ink-secondary)]">
									<span>
										Seats Filled: <strong class="text-[var(--ds-ink-primary)]">{u.filledSeats} / {u.totalSeats}</strong> ({pct}%)
										{#if (u.finalizedSeats ?? 0) > 0}
											<span class="ml-1.5 text-[var(--ds-status-success)]">· {u.finalizedSeats} finalized</span>
										{/if}
									</span>
									<span>
										Cutoff: <strong class="text-[var(--ds-ink-primary)]">{u.cutoffScore !== null ? u.cutoffScore.toFixed(3) : '—'}</strong>
									</span>
								</div>
								<div class="h-1.5 rounded-full bg-[var(--ds-bg-subtle)] overflow-hidden">
									<div
										class="h-full rounded-full {full ? 'bg-[var(--ds-ink-primary)]/70' : 'bg-[var(--ds-ink-primary)]/35'}"
										style="width: {pct}%"
									></div>
								</div>
							</div>

							<div class="flex items-center justify-between pt-2.5 border-t border-[var(--ds-border-hairline)] text-[13px]">
								<span class="font-data text-[var(--ds-ink-muted)]">{u.demandCount} student preferences</span>
								{#if u.filledSeats > 0}
									<button
										type="button"
										onclick={() => onJumpToPartnerMatched(u.slug)}
										class="focus-ring inline-flex items-center gap-1 font-medium text-[var(--ds-accent-navy)] hover:underline whitespace-nowrap cursor-pointer"
									>
										<span>View {u.filledSeats} Placed</span>
										<svg class="w-3.5 h-3.5" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
											<polyline points="9 18 15 12 9 6" />
										</svg>
									</button>
								{:else}
									<span class="text-[var(--ds-ink-muted)]">0 allocated</span>
								{/if}
							</div>
						</article>
					{/each}
				</div>
			{/if}
		</div>
	{/if}

	<!-- Pagination Footer -->
	<div class="px-4 sm:px-5 py-3.5 border-t border-[var(--ds-border-hairline)] bg-[var(--ds-bg-sidebar)] flex flex-wrap items-center justify-between gap-3 text-[13px]">
		<span class="font-data text-[var(--ds-ink-secondary)]">
			{#if activeTotal === 0}
				0 records in view
			{:else}
				Showing
				<strong class="text-[var(--ds-ink-primary)]">
					{(clampedPage - 1) * currentPageSize + 1}–{Math.min(activeTotal, clampedPage * currentPageSize)}
				</strong>
				of
				<strong class="text-[var(--ds-ink-primary)]">{activeTotal}</strong>
			{/if}
		</span>

		<div class="flex items-center gap-2">
			<button
				type="button"
				disabled={clampedPage <= 1}
				onclick={() => (matchPage = Math.max(1, clampedPage - 1))}
				class="focus-ring h-9 px-3.5 rounded-[8px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] text-[13px] font-medium text-[var(--ds-ink-primary)] hover:border-[var(--ds-border-strong)] disabled:opacity-40 cursor-pointer disabled:cursor-default"
			>
				Previous
			</button>
			<span class="font-data h-9 px-3 rounded-[8px] bg-[var(--ds-bg-subtle)] text-[var(--ds-ink-primary)] font-semibold flex items-center">
				{clampedPage} / {totalPages}
			</span>
			<button
				type="button"
				disabled={clampedPage >= totalPages}
				onclick={() => (matchPage = Math.min(totalPages, clampedPage + 1))}
				class="focus-ring h-9 px-3.5 rounded-[8px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] text-[13px] font-medium text-[var(--ds-ink-primary)] hover:border-[var(--ds-border-strong)] disabled:opacity-40 cursor-pointer disabled:cursor-default"
			>
				Next
			</button>
		</div>
	</div>
</section>
