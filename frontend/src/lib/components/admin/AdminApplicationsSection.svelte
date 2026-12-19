<script lang="ts">
	import {
		DEFAULT_APPLICATION_FILTERS,
		filterApplications,
		statusDotClass,
		studentInitials,
		type ApplicationFilterState
	} from '#lib/admin/applications.ts';
	import type {
		AdminApplicationDetail,
		AdminApplicationSummary,
		AdminFinalizedPlacement,
		AdminOverviewStats,
		AdminPartnerSummary,
		AuditStatus
	} from '#lib/admin/types.ts';
	import StudentPortfolioView from './StudentPortfolioView.svelte';

	interface Props {
		applications: AdminApplicationSummary[];
		overview: AdminOverviewStats;
		partners: AdminPartnerSummary[];
		loadingInitial: boolean;
		demoEnabled: boolean;
		demoBusy: boolean;
		viewingStudentEmail: string | null;
		viewingStudentDetail: AdminApplicationDetail | null;
		loadingViewingStudent: boolean;
		savingReview: boolean;
		bulkUpdating: boolean;
		onOpenStudent: (email: string) => void;
		onCloseStudent: () => void;
		onSaveReview: (
			email: string,
			payload: {
				status?: AuditStatus;
				goodStanding?: boolean | null;
				statementRating?: number | null;
				notes?: string;
			}
		) => Promise<void> | void;
		finalizedByEmail?: Map<string, AdminFinalizedPlacement>;
		finalizingEmail?: string | null;
		onUnfinalizePlacement?: (email: string) => void;
		onBulkUpdateStatus: (emails: string[], status: AuditStatus) => Promise<void> | void;
		onOpenPartner: (slug: string) => void;
		onOpenMatching: () => void;
		onPreviewDoc?: (label: string) => void;
		onSeedDemo: () => void;
		onClearDemo: () => void;
		onExportCsv: (filtered: AdminApplicationSummary[]) => void;
	}

	let {
		applications,
		overview,
		partners,
		loadingInitial,
		demoEnabled,
		demoBusy,
		viewingStudentEmail,
		viewingStudentDetail,
		loadingViewingStudent,
		savingReview,
		bulkUpdating,
		onOpenStudent,
		onCloseStudent,
		onSaveReview,
		finalizedByEmail,
		finalizingEmail = null,
		onUnfinalizePlacement,
		onBulkUpdateStatus,
		onOpenPartner,
		onOpenMatching,
		onPreviewDoc,
		onSeedDemo,
		onClearDemo,
		onExportCsv
	}: Props = $props();

	let filterPanelOpen = $state(true);
	let filters = $state<ApplicationFilterState>({ ...DEFAULT_APPLICATION_FILTERS });
	let rowsPerPage = $state(8);
	let appPage = $state(1);
	let selectedMap = $state<Record<string, boolean>>({});

	const filteredStudents = $derived(filterApplications(applications, filters));

	const appTotalPages = $derived(Math.max(1, Math.ceil(filteredStudents.length / rowsPerPage)));
	const clampedAppPage = $derived(Math.min(appPage, appTotalPages));
	const pagedStudents = $derived(
		filteredStudents.slice((clampedAppPage - 1) * rowsPerPage, clampedAppPage * rowsPerPage)
	);

	const universityFilterOptions = $derived.by(() => {
		return [...partners].sort(
			(a, b) => b.totalDemand - a.totalDemand || a.officialName.localeCompare(b.officialName)
		);
	});

	const selectedEmails = $derived(
		Object.entries(selectedMap)
			.filter(([, checked]) => checked)
			.map(([email]) => email)
	);

	const pageAllSelected = $derived(
		pagedStudents.length > 0 && pagedStudents.every((s) => !!selectedMap[s.email])
	);

	const gpaQuickActive = $derived(filters.gpaMin >= 2.8);

	const viewingQueueIndex = $derived(
		viewingStudentEmail
			? filteredStudents.findIndex((s) => s.email === viewingStudentEmail)
			: -1
	);
	const hasPrevStudent = $derived(viewingQueueIndex > 0);
	const hasNextStudent = $derived(
		viewingQueueIndex >= 0 && viewingQueueIndex < filteredStudents.length - 1
	);

	function togglePageStudents(checked: boolean) {
		const next = { ...selectedMap };
		for (const s of pagedStudents) {
			if (checked) {
				next[s.email] = true;
			} else {
				delete next[s.email];
			}
		}
		selectedMap = next;
	}

	function toggleSingleStudent(email: string, checked: boolean) {
		const next = { ...selectedMap };
		if (checked) {
			next[email] = true;
		} else {
			delete next[email];
		}
		selectedMap = next;
	}

	function clearSelection() {
		selectedMap = {};
	}

	function resetAppFilters() {
		filters = { ...DEFAULT_APPLICATION_FILTERS };
		appPage = 1;
	}

	function onFilterChanged() {
		appPage = 1;
	}

	async function runBulkStatus(status: AuditStatus) {
		if (selectedEmails.length === 0) return;
		await onBulkUpdateStatus(selectedEmails, status);
		selectedMap = {};
	}

	function openPrevStudent() {
		if (hasPrevStudent) {
			onOpenStudent(filteredStudents[viewingQueueIndex - 1].email);
		}
	}

	function openNextStudent() {
		if (hasNextStudent) {
			onOpenStudent(filteredStudents[viewingQueueIndex + 1].email);
		}
	}

	function handleSeedClick() {
		selectedMap = {};
		onSeedDemo();
	}

	function handleClearClick() {
		selectedMap = {};
		onClearDemo();
	}
</script>

{#if viewingStudentEmail !== null}
	{#if loadingViewingStudent && !viewingStudentDetail}
		<div aria-hidden="true" class="fixed inset-0 z-0 pointer-events-none overflow-hidden">
			<div
				class="absolute -top-28 -right-24 w-[420px] h-[420px] rounded-full app-ambient-a app-ambient-ring"
			></div>
			<div class="absolute top-20 right-36 w-[180px] h-[180px] rounded-full app-ambient-b"></div>
			<div class="absolute top-[42%] -left-24 w-[320px] h-[320px] rounded-full app-ambient-b"></div>
			<div
				class="absolute bottom-8 -left-10 md:left-[185px] w-[290px] h-[290px] rounded-full app-ambient-a app-ambient-ring"
			></div>
			<div
				class="absolute -bottom-36 right-[14%] w-[440px] h-[440px] rounded-full app-ambient-c app-ambient-ring"
			></div>
		</div>
		<section class="relative z-10 space-y-5">
			<button
				type="button"
				onclick={onCloseStudent}
				class="uni-action-pill h-9 px-3.5 rounded-xl inline-flex items-center gap-2 text-xs sm:text-sm font-semibold cursor-pointer"
			>
				<span>&larr;</span>
				<span>Back to Student Applications</span>
			</button>
			<div class="app-surface-card rounded-2xl p-10 text-center space-y-3">
				<div
					class="inline-block w-6 h-6 rounded-full border-2 border-[var(--ds-border-hairline)] border-t-[var(--ds-accent-navy)] animate-spin"
				></div>
				<p class="text-sm text-[var(--ds-ink-secondary)]">Loading student portfolio…</p>
			</div>
		</section>
	{:else if viewingStudentDetail}
		<StudentPortfolioView
			student={viewingStudentDetail}
			{partners}
			saving={savingReview}
			queueIndex={viewingQueueIndex}
			queueTotal={filteredStudents.length}
			hasPrev={hasPrevStudent}
			hasNext={hasNextStudent}
			onBack={onCloseStudent}
			onPrev={openPrevStudent}
			onNext={openNextStudent}
			{onOpenPartner}
			{onSaveReview}
			{onPreviewDoc}
			finalizedPlacement={finalizedByEmail?.get(viewingStudentDetail.email) ?? null}
			finalizing={finalizingEmail === viewingStudentDetail.email}
			{onUnfinalizePlacement}
		/>
	{:else}
		<section class="relative z-10 space-y-5">
			<button
				type="button"
				onclick={onCloseStudent}
				class="uni-action-pill h-9 px-3.5 rounded-xl inline-flex items-center gap-2 text-xs sm:text-sm font-semibold cursor-pointer"
			>
				<span>&larr;</span>
				<span>Back to Student Applications</span>
			</button>
			<div class="app-surface-card rounded-2xl p-10 text-center space-y-2">
				<h2 class="text-base font-bold text-[var(--ds-ink-primary)]">
					Student portfolio unavailable
				</h2>
				<p class="text-sm text-[var(--ds-ink-secondary)]">
					This applicant record could not be loaded. Return to the directory to choose another student.
				</p>
			</div>
		</section>
	{/if}
{:else}
	<!-- Subtle 5-Bubble Canvas Backdrop -->
	<div aria-hidden="true" class="fixed inset-0 z-0 pointer-events-none overflow-hidden">
		<div
			class="absolute -top-28 -right-24 w-[420px] h-[420px] rounded-full app-ambient-a app-ambient-ring"
		></div>
		<div class="absolute top-20 right-36 w-[180px] h-[180px] rounded-full app-ambient-b"></div>
		<div class="absolute top-[42%] -left-24 w-[320px] h-[320px] rounded-full app-ambient-b"></div>
		<div
			class="absolute bottom-8 -left-10 md:left-[185px] w-[290px] h-[290px] rounded-full app-ambient-a app-ambient-ring"
		></div>
		<div
			class="absolute -bottom-36 right-[14%] w-[440px] h-[440px] rounded-full app-ambient-c app-ambient-ring"
		></div>
	</div>

	<section class="relative z-10 space-y-5">
		<!-- Page Header -->
		<div class="flex flex-col sm:flex-row sm:items-end justify-between gap-4">
			<div class="space-y-1.5 min-w-0">
				<div class="flex items-center gap-1.5 text-[13.5px] font-medium flex-wrap text-[var(--ds-ink-muted)]">
					<span>AUC IPSO</span>
					<span>&rsaquo;</span>
					<span>Outgoing Exchange</span>
					<span class="hidden sm:inline">&rsaquo;</span>
					<span class="hidden sm:inline font-semibold text-[var(--ds-ink-primary)]">
						Student Applications &amp; Eligibility
					</span>
				</div>
				<h1
					class="text-[28px] sm:text-[32px] font-bold tracking-tight leading-tight text-[var(--ds-ink-primary)]"
					style="text-wrap: balance;"
				>
					Student Applications &amp; Eligibility
				</h1>
				<p class="text-[14.5px] sm:text-[15px] max-w-[66ch] text-[var(--ds-ink-secondary)]">
					Review eligibility rules, rate statements, verify good standing, and inspect full student portfolios before running allocation.
				</p>
			</div>

			<div class="flex items-center gap-2 flex-wrap shrink-0">
				{#if demoEnabled}
					{#if overview.demoApplicantCount > 0}
						<button
							type="button"
							disabled={demoBusy}
							onclick={handleSeedClick}
							class="uni-action-pill h-10 px-4 rounded-xl text-[13.5px] sm:text-sm font-semibold cursor-pointer whitespace-nowrap shrink-0 disabled:opacity-50"
						>
							{demoBusy ? 'Working…' : 'Reset 500 Demo'}
						</button>
						<button
							type="button"
							disabled={demoBusy}
							onclick={handleClearClick}
							class="uni-action-pill h-10 px-4 rounded-xl text-[13.5px] sm:text-sm font-semibold cursor-pointer whitespace-nowrap shrink-0 text-[var(--ds-status-critical)] disabled:opacity-50"
						>
							Clear Demo
						</button>
					{:else}
						<button
							type="button"
							disabled={demoBusy}
							onclick={handleSeedClick}
							class="uni-action-pill h-10 px-4 rounded-xl text-[13.5px] sm:text-sm font-semibold cursor-pointer whitespace-nowrap shrink-0 disabled:opacity-50"
						>
							{demoBusy ? 'Seeding 500…' : 'Reinstate 500 Demo'}
						</button>
					{/if}
				{/if}

				<button
					type="button"
					onclick={onOpenMatching}
					class="uni-primary-pill h-10 px-4 rounded-xl text-[13.5px] sm:text-sm font-semibold inline-flex items-center gap-2 cursor-pointer whitespace-nowrap shrink-0"
				>
					<span>Open Matching Console</span>
					<span aria-hidden="true">&rarr;</span>
				</button>
			</div>
		</div>

		<!-- 4 Separate Minimal KPI Cards -->
		<div class="grid grid-cols-2 lg:grid-cols-4 gap-3 sm:gap-4" aria-label="Application summary metrics">
			<div class="app-surface-card rounded-2xl p-4 sm:p-5 min-w-0">
				<div class="flex items-center justify-between gap-2">
					<span class="text-[13.5px] font-medium truncate text-[var(--ds-ink-muted)]">
						Total applicants
					</span>
					<svg
						class="w-4 h-4 shrink-0 text-[var(--ds-ink-muted)]"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="1.75"
					>
						<path d="M17 21v-2a4 4 0 0 0-4-4H5a4 4 0 0 0-4 4v2" />
						<circle cx="9" cy="7" r="4" />
					</svg>
				</div>
				<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
					{overview.totalApplicants}
				</div>
			</div>

			<div class="app-surface-card rounded-2xl p-4 sm:p-5 min-w-0">
				<div class="flex items-center justify-between gap-2">
					<span class="text-[13.5px] font-medium truncate text-[var(--ds-ink-muted)]">
						Eligible cohort
					</span>
					<svg
						class="w-4 h-4 shrink-0 text-[var(--ds-ink-muted)]"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="1.75"
					>
						<path d="M22 11.08V12a10 10 0 1 1-5.93-9.14" />
						<polyline points="22 4 12 14.01 9 11.01" />
					</svg>
				</div>
				<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
					{overview.eligibleCount}
				</div>
			</div>

			<div class="app-surface-card rounded-2xl p-4 sm:p-5 min-w-0">
				<div class="flex items-center justify-between gap-2">
					<span class="text-[13.5px] font-medium truncate text-[var(--ds-ink-muted)]">
						Available seats
					</span>
					<svg
						class="w-4 h-4 shrink-0 text-[var(--ds-ink-muted)]"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="1.75"
					>
						<path d="M3 21h18" />
						<path d="M5 21V7l7-4 7 4v14" />
					</svg>
				</div>
				<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
					{overview.totalConfiguredSeats}
				</div>
			</div>

			<div class="app-surface-card rounded-2xl p-4 sm:p-5 min-w-0">
				<div class="flex items-center justify-between gap-2">
					<span
						class="text-[13.5px] font-medium truncate {overview.flaggedCount > 0
							? 'text-[var(--ds-status-critical)]'
							: 'text-[var(--ds-ink-muted)]'}"
					>
						Flagged / review
					</span>
					<svg
						class="w-4 h-4 shrink-0 {overview.flaggedCount > 0
							? 'text-[var(--ds-status-critical)]'
							: 'text-[var(--ds-ink-muted)]'}"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="1.75"
					>
						<circle cx="12" cy="12" r="10" />
						<line x1="12" y1="8" x2="12" y2="12" />
						<line x1="12" y1="16" x2="12.01" y2="16" />
					</svg>
				</div>
				<div
					class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] {overview.flaggedCount > 0
						? 'text-[var(--ds-status-critical)]'
						: 'text-[var(--ds-ink-primary)]'}"
				>
					{overview.flaggedCount}
				</div>
			</div>
		</div>

		<!-- Demo Cleared Notice -->
		{#if demoEnabled && !loadingInitial && overview.demoApplicantCount === 0}
			<div class="app-surface-card rounded-2xl px-5 py-4 flex flex-col sm:flex-row sm:items-center justify-between gap-3">
				<div class="space-y-0.5 min-w-0">
					<div class="text-[15px] font-semibold text-[var(--ds-ink-primary)]">
						Demo cohort is currently cleared
					</div>
					<p class="text-[14px] text-[var(--ds-ink-secondary)]">
						Only real student submissions are shown. Reinstate the 500 demo applicants at any time to test filtering and matching.
					</p>
				</div>
				<button
					type="button"
					disabled={demoBusy}
					onclick={handleSeedClick}
					class="uni-action-pill h-10 px-4 rounded-xl text-[13.5px] font-semibold whitespace-nowrap shrink-0 self-start sm:self-auto cursor-pointer disabled:opacity-50"
				>
					{demoBusy ? 'Seeding 500…' : 'Reinstate 500 Demo'}
				</button>
			</div>
		{/if}

		<!-- Collapsible Advanced Application Filtration Panel -->
		<section class="app-surface-card rounded-2xl overflow-hidden" aria-label="Advanced application filtration">
			<div
				role="button"
				tabindex="0"
				aria-expanded={filterPanelOpen}
				onclick={() => (filterPanelOpen = !filterPanelOpen)}
				onkeydown={(e) => {
					if (e.key === 'Enter' || e.key === ' ') {
						e.preventDefault();
						filterPanelOpen = !filterPanelOpen;
					}
				}}
				class="px-4 sm:px-5 py-3.5 flex items-center justify-between gap-3 cursor-pointer select-none bg-[var(--ds-bg-subtle)]"
			>
				<div class="flex items-center gap-2.5 min-w-0">
					<svg
						class="w-4 h-4 shrink-0 text-[var(--ds-ink-primary)]"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="1.8"
					>
						<line x1="4" y1="21" x2="4" y2="14" />
						<line x1="4" y1="10" x2="4" y2="3" />
						<line x1="12" y1="21" x2="12" y2="12" />
						<line x1="12" y1="8" x2="12" y2="3" />
						<line x1="20" y1="21" x2="20" y2="16" />
						<line x1="20" y1="12" x2="20" y2="3" />
						<line x1="1" y1="14" x2="7" y2="14" />
						<line x1="9" y1="8" x2="15" y2="8" />
						<line x1="17" y1="16" x2="23" y2="16" />
					</svg>
					<span class="text-[15px] sm:text-base font-semibold truncate text-[var(--ds-ink-primary)]">
						Advanced Application Filtration
					</span>
				</div>

				<div class="flex items-center gap-3 shrink-0">
					<button
						type="button"
						onclick={(e) => {
							e.stopPropagation();
							resetAppFilters();
						}}
						class="text-[13.5px] font-semibold text-[var(--ds-ink-secondary)] hover:underline cursor-pointer"
					>
						Reset all
					</button>
					<svg
						class="w-4 h-4 transition-transform duration-150 text-[var(--ds-ink-muted)] {filterPanelOpen
							? 'rotate-180'
							: ''}"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="2"
					>
						<polyline points="6 9 12 15 18 9" />
					</svg>
				</div>
			</div>

			{#if filterPanelOpen}
				<div class="p-4 sm:p-5 space-y-4 border-t border-[var(--ds-border-hairline)]">
					<!-- Quick Filter Chips -->
					<div class="flex items-center gap-2 overflow-x-auto no-scrollbar sm:flex-wrap pb-0.5">
						<span class="text-[13.5px] font-medium shrink-0 text-[var(--ds-ink-muted)]">
							Quick filters:
						</span>

						<button
							type="button"
							onclick={() => {
								filters.gpaMin = gpaQuickActive ? 0 : 2.8;
								onFilterChanged();
							}}
							class="app-frosted-pill cursor-pointer {gpaQuickActive
								? 'uni-primary-pill'
								: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)]'}"
						>
							<span>GPA &ge; 2.80</span>
							{#if gpaQuickActive}<span>&times;</span>{/if}
						</button>

						<button
							type="button"
							onclick={() => {
								filters.priorFilter = filters.priorFilter === 'first' ? 'all' : 'first';
								onFilterChanged();
							}}
							class="app-frosted-pill cursor-pointer {filters.priorFilter === 'first'
								? 'uni-primary-pill'
								: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)]'}"
						>
							<span>First-Time Abroad</span>
							{#if filters.priorFilter === 'first'}<span>&times;</span>{/if}
						</button>

						<button
							type="button"
							onclick={() => {
								filters.standingFilter = filters.standingFilter === 'Junior' ? 'all' : 'Junior';
								onFilterChanged();
							}}
							class="app-frosted-pill cursor-pointer {filters.standingFilter === 'Junior'
								? 'uni-primary-pill'
								: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)]'}"
						>
							<span>Junior Standing</span>
							{#if filters.standingFilter === 'Junior'}<span>&times;</span>{/if}
						</button>

						<button
							type="button"
							onclick={() => {
								filters.onlyUnrated = !filters.onlyUnrated;
								onFilterChanged();
							}}
							class="app-frosted-pill cursor-pointer {filters.onlyUnrated
								? 'uni-primary-pill'
								: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)]'}"
						>
							<span>Unrated Statements</span>
							{#if filters.onlyUnrated}<span>&times;</span>{/if}
						</button>

						<button
							type="button"
							onclick={() => {
								filters.onlyMissingDocsOrLetters = !filters.onlyMissingDocsOrLetters;
								onFilterChanged();
							}}
							class="app-frosted-pill cursor-pointer {filters.onlyMissingDocsOrLetters
								? 'uni-primary-pill'
								: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)]'}"
						>
							<span>Missing Docs / Letters</span>
							{#if filters.onlyMissingDocsOrLetters}<span>&times;</span>{/if}
						</button>

						{#if filters.uniFilter !== 'all'}
							<button
								type="button"
								onclick={() => {
									filters.uniFilter = 'all';
									onFilterChanged();
								}}
								class="app-frosted-pill uni-primary-pill cursor-pointer"
							>
								<span>Uni: {filters.uniFilter}</span>
								<span>&times;</span>
							</button>
						{/if}

						{#if filters.statusFilter !== 'all'}
							<button
								type="button"
								onclick={() => {
									filters.statusFilter = 'all';
									onFilterChanged();
								}}
								class="app-frosted-pill uni-primary-pill cursor-pointer"
							>
								<span>Status: {filters.statusFilter}</span>
								<span>&times;</span>
							</button>
						{/if}
					</div>

					<!-- 6-Column Filter Grid -->
					<div class="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-6 gap-3">
						<label class="flex flex-col gap-1.5 min-w-0">
							<span class="text-[13.5px] font-medium text-[var(--ds-ink-secondary)]">
								Class standing
							</span>
							<select
								id="filter-standing"
								bind:value={filters.standingFilter}
								onchange={onFilterChanged}
								class="app-select h-10 px-3 rounded-xl text-[14px] w-full"
							>
								<option value="all">All standings</option>
								<option value="Sophomore">Sophomore</option>
								<option value="Junior">Junior</option>
								<option value="Senior">Senior</option>
								<option value="Graduate">Graduate (GR)</option>
							</select>
						</label>

						<div class="flex flex-col gap-1.5 min-w-0">
							<span class="text-[13.5px] font-medium text-[var(--ds-ink-secondary)]">
								GPA range
							</span>
							<div class="flex items-center gap-1.5 min-w-0">
								<input
									type="number"
									min="0"
									max="4"
									step="0.05"
									aria-label="Minimum GPA"
									bind:value={filters.gpaMin}
									oninput={onFilterChanged}
									class="app-input min-w-0 flex-1 h-10 px-2.5 rounded-xl text-[14px] font-data"
								/>
								<span class="text-[13.5px] shrink-0 text-[var(--ds-ink-muted)]">&ndash;</span>
								<input
									type="number"
									min="0"
									max="4"
									step="0.05"
									aria-label="Maximum GPA"
									bind:value={filters.gpaMax}
									oninput={onFilterChanged}
									class="app-input min-w-0 flex-1 h-10 px-2.5 rounded-xl text-[14px] font-data"
								/>
							</div>
						</div>

						<label class="flex flex-col gap-1.5 min-w-0">
							<span class="text-[13.5px] font-medium text-[var(--ds-ink-secondary)]">
								Preferred university
							</span>
							<select
								id="filter-uni"
								bind:value={filters.uniFilter}
								onchange={onFilterChanged}
								class="app-select h-10 px-3 rounded-xl text-[14px] w-full"
							>
								<option value="all">All partner unis ({partners.length})</option>
								{#each universityFilterOptions as uni}
									<option value={uni.slug}>
										{uni.shortName || uni.officialName} ({uni.totalDemand})
									</option>
								{/each}
							</select>
						</label>

						<label class="flex flex-col gap-1.5 min-w-0">
							<span class="text-[13.5px] font-medium text-[var(--ds-ink-secondary)]">
								Prior exchange
							</span>
							<select
								id="filter-prior"
								bind:value={filters.priorFilter}
								onchange={onFilterChanged}
								class="app-select h-10 px-3 rounded-xl text-[14px] w-full"
							>
								<option value="all">All applicants</option>
								<option value="first">First-time (Priority)</option>
								<option value="prior">Prior abroad</option>
							</select>
						</label>

						<label class="flex flex-col gap-1.5 min-w-0">
							<span class="text-[13.5px] font-medium text-[var(--ds-ink-secondary)]">
								AUC major
							</span>
							<input
								id="filter-major"
								type="text"
								placeholder="CSCE, ECON…"
								bind:value={filters.majorFilter}
								oninput={onFilterChanged}
								class="app-input h-10 px-3 rounded-xl text-[14px] w-full placeholder:text-[var(--ds-ink-muted)]"
							/>
						</label>

						<label class="flex flex-col gap-1.5 min-w-0">
							<span class="text-[13.5px] font-medium text-[var(--ds-ink-secondary)]">
								Audit status
							</span>
							<select
								id="filter-status"
								bind:value={filters.statusFilter}
								onchange={onFilterChanged}
								class="app-select h-10 px-3 rounded-xl text-[14px] w-full"
							>
								<option value="all">All statuses</option>
								<option value="Verified">Verified</option>
								<option value="Submitted">Submitted</option>
								<option value="In Review">In Review</option>
								<option value="Ineligible">Ineligible</option>
								<option value="Draft">Draft</option>
							</select>
						</label>
					</div>
				</div>
			{/if}
		</section>

		<!-- Table Card -->
		<section class="app-surface-card rounded-2xl overflow-hidden flex flex-col">
			<!-- Toolbar: Recessed Cohort Tabs + Search (⌘K) + Export CSV -->
			<div class="p-4 flex flex-col lg:flex-row lg:items-center justify-between gap-3 bg-[var(--ds-bg-subtle)] border-b border-[var(--ds-border-hairline)]">
				<div class="flex items-center gap-1 p-1 rounded-xl max-w-full overflow-x-auto no-scrollbar bg-[var(--ds-bg-hover)] border border-[var(--ds-border-hairline)]">
					<button
						type="button"
						onclick={() => {
							filters.studentTab = 'all';
							onFilterChanged();
						}}
						class="h-10 px-3.5 rounded-lg text-[14px] font-semibold whitespace-nowrap shrink-0 cursor-pointer border {filters.studentTab === 'all'
							? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-hairline)]'
							: 'bg-transparent text-[var(--ds-ink-secondary)] border-transparent hover:text-[var(--ds-ink-primary)]'}"
					>
						All Applicants ({applications.length})
					</button>
					<button
						type="button"
						onclick={() => {
							filters.studentTab = 'eligible';
							onFilterChanged();
						}}
						class="h-10 px-3.5 rounded-lg text-[14px] font-semibold whitespace-nowrap shrink-0 cursor-pointer border {filters.studentTab === 'eligible'
							? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-hairline)]'
							: 'bg-transparent text-[var(--ds-ink-secondary)] border-transparent hover:text-[var(--ds-ink-primary)]'}"
					>
						Eligible ({overview.eligibleCount})
					</button>
					<button
						type="button"
						onclick={() => {
							filters.studentTab = 'flagged';
							onFilterChanged();
						}}
						class="h-10 px-3.5 rounded-lg text-[14px] font-semibold whitespace-nowrap shrink-0 cursor-pointer border {filters.studentTab === 'flagged'
							? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-hairline)]'
							: 'bg-transparent text-[var(--ds-ink-secondary)] border-transparent hover:text-[var(--ds-ink-primary)]'}"
					>
						Flagged / Review ({overview.flaggedCount})
					</button>
				</div>

				<div class="flex items-center gap-2.5 flex-wrap">
					<div class="relative flex-1 sm:flex-initial min-w-0">
						<svg
							class="w-4 h-4 absolute left-3 top-1/2 -translate-y-1/2 pointer-events-none text-[var(--ds-ink-muted)]"
							viewBox="0 0 24 24"
							fill="none"
							stroke="currentColor"
							stroke-width="1.8"
						>
							<circle cx="11" cy="11" r="8" />
							<line x1="21" y1="21" x2="16.65" y2="16.65" />
						</svg>
						<input
							id="student-search"
							type="search"
							bind:value={filters.searchQuery}
							oninput={onFilterChanged}
							placeholder="Search name, AUC ID, email…"
							class="app-input h-10 pl-9 pr-12 rounded-xl text-[14px] w-full sm:w-64 lg:w-72 placeholder:text-[var(--ds-ink-muted)]"
						/>
						<span class="hidden sm:inline-block absolute right-2.5 top-1/2 -translate-y-1/2 text-xs font-data px-1.5 py-0.5 rounded bg-[var(--ds-bg-subtle)] text-[var(--ds-ink-muted)] pointer-events-none">
							⌘K
						</span>
					</div>

					<button
						type="button"
						onclick={() => onExportCsv(filteredStudents)}
						class="uni-action-pill h-10 px-4 rounded-xl text-[14px] font-semibold inline-flex items-center gap-2 cursor-pointer shrink-0 whitespace-nowrap"
					>
						<svg
							class="w-4 h-4"
							viewBox="0 0 24 24"
							fill="none"
							stroke="currentColor"
							stroke-width="1.8"
						>
							<path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4" />
							<polyline points="7 10 12 15 17 10" />
							<line x1="12" y1="15" x2="12" y2="3" />
						</svg>
						<span>Export CSV</span>
					</button>
				</div>
			</div>

			<!-- Contextual Bulk Action Bar -->
			{#if selectedEmails.length > 0}
				<div class="px-4 py-2.5 flex flex-wrap items-center justify-between gap-2 bg-[var(--ds-bg-subtle)] border-b border-[var(--ds-border-hairline)]">
					<span class="text-[14px] font-semibold font-data text-[var(--ds-ink-primary)]">
						{selectedEmails.length} selected
					</span>
					<div class="flex items-center gap-2 flex-wrap">
						<button
							type="button"
							disabled={bulkUpdating}
							onclick={() => runBulkStatus('Verified')}
							class="uni-primary-pill h-8 px-3 rounded-lg text-[13px] font-semibold cursor-pointer disabled:opacity-50"
						>
							{bulkUpdating ? 'Updating…' : 'Mark Verified'}
						</button>
						<button
							type="button"
							disabled={bulkUpdating}
							onclick={() => runBulkStatus('In Review')}
							class="uni-action-pill h-8 px-3 rounded-lg text-[13px] font-semibold cursor-pointer disabled:opacity-50"
						>
							Set In Review
						</button>
						<button
							type="button"
							disabled={bulkUpdating}
							onclick={() => runBulkStatus('Ineligible')}
							class="uni-action-pill h-8 px-3 rounded-lg text-[13px] font-semibold cursor-pointer text-[var(--ds-status-critical)] disabled:opacity-50"
						>
							Flag Ineligible
						</button>
						<button
							type="button"
							disabled={bulkUpdating}
							onclick={clearSelection}
							class="text-[13px] font-semibold hover:underline px-2 cursor-pointer text-[var(--ds-ink-secondary)]"
						>
							Clear
						</button>
					</div>
				</div>
			{/if}

			<!-- Desktop Data Table -->
			<div class="hidden md:block overflow-auto max-h-[68vh] w-full">
				<table class="w-full text-left border-collapse">
					<thead>
						<tr class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">
							<th class="app-table-sticky-th py-4 px-4 w-12 text-center">
								<input
									type="checkbox"
									aria-label="Select all applicants on this page"
									checked={pageAllSelected}
									onchange={(e) => togglePageStudents((e.currentTarget as HTMLInputElement).checked)}
									class="w-4 h-4 rounded cursor-pointer accent-[#1b365d]"
								/>
							</th>
							<th class="app-table-sticky-th py-4 px-4 font-medium">Applicant</th>
							<th class="app-table-sticky-th py-4 px-4 font-medium">Standing &amp; Major</th>
							<th class="app-table-sticky-th py-4 px-4 text-right font-medium">GPA</th>
							<th class="app-table-sticky-th py-4 px-4 font-medium">Ranked Top 3 Preferences</th>
							<th class="app-table-sticky-th py-4 px-4 text-right font-medium">Statement</th>
							<th class="app-table-sticky-th py-4 px-4 font-medium">Intl. Equity</th>
							<th class="app-table-sticky-th py-4 px-4 font-medium">Audit Status</th>
							<th class="app-table-sticky-th py-4 px-5 text-right font-medium">Portfolio</th>
						</tr>
					</thead>

					<tbody>
						{#if pagedStudents.length === 0}
							<tr>
								<td colspan="9" class="py-14 text-center text-[15px] text-[var(--ds-ink-muted)]">
									{loadingInitial
										? 'Loading student applications…'
										: 'No student applications match the current filters.'}
								</td>
							</tr>
						{:else}
							{#each pagedStudents as s (s.email)}
								<tr
									onclick={() => onOpenStudent(s.email)}
									class="cursor-pointer app-row-transition border-b border-[var(--ds-border-hairline)] last:border-b-0 hover:bg-[var(--ds-bg-hover)]"
								>
									<td
										class="py-[18px] px-4 text-center align-middle"
										onclick={(e) => e.stopPropagation()}
									>
										<input
											type="checkbox"
											aria-label="Select {s.name}"
											checked={!!selectedMap[s.email]}
											onchange={(e) =>
												toggleSingleStudent(
													s.email,
													(e.currentTarget as HTMLInputElement).checked
												)}
											class="w-4 h-4 rounded cursor-pointer accent-[#1b365d]"
										/>
									</td>

									<td class="py-[18px] px-4 align-middle">
										<div class="flex items-center gap-3 min-w-[220px]">
											<div
												class="w-10 h-10 rounded-xl flex items-center justify-center text-[13px] font-bold shrink-0 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)] text-[var(--ds-ink-primary)]"
												aria-hidden="true"
											>
												{studentInitials(s.name)}
											</div>
											<div class="min-w-0">
												<div class="font-semibold text-[15px] leading-snug truncate max-w-[230px] text-[var(--ds-ink-primary)]">
													{s.name}
												</div>
												<div class="text-[13px] leading-snug font-data truncate max-w-[230px] text-[var(--ds-ink-muted)]">
													#{s.aucId} &middot; {s.email}
												</div>
											</div>
										</div>
									</td>

									<td class="py-[18px] px-4 align-middle whitespace-nowrap">
										<div class="text-[14.5px] leading-snug font-medium text-[var(--ds-ink-primary)]">
											{s.level} &middot; {s.standing}
										</div>
										<div class="text-[13px] leading-snug font-data text-[var(--ds-ink-muted)] truncate max-w-[165px]">
											{s.major || 'Undeclared'}
										</div>
									</td>

									<td class="py-[18px] px-4 align-middle text-right whitespace-nowrap">
										<span
											class="font-data font-bold text-[15px] {!s.firstSemesterNoGpa && s.gpa < (s.level === 'GR' ? 3.2 : 2.8)
												? 'text-[var(--ds-status-critical)]'
												: 'text-[var(--ds-ink-primary)]'}"
										>
											{s.firstSemesterNoGpa && s.gpa === 0 ? 'First Sem' : s.gpa.toFixed(2)}
										</span>
									</td>

									<td class="py-[18px] px-4 align-middle">
										<div class="space-y-1.5 w-[270px]">
											<div class="h-[26px] flex items-center">
												{#if s.prefNames[0]}
													<span
														class="inline-flex items-center gap-1 rounded-full px-2.5 py-0.5 text-[13px] leading-[18px] font-semibold max-w-[265px] truncate bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-strong)] text-[var(--ds-ink-primary)]"
														title="#1: {s.prefNames[0]}"
													>
														<span class="font-data opacity-75 shrink-0">#1</span>
														<span class="truncate">{s.prefNames[0]}</span>
													</span>
												{:else}
													<span class="text-[13px] text-[var(--ds-ink-muted)]">&mdash;</span>
												{/if}
											</div>
											<div class="h-[26px] flex items-center gap-1.5 flex-nowrap overflow-hidden">
												{#if s.prefNames[1]}
													<span
														class="app-meta-pill min-w-0 max-w-[130px] truncate"
														title="#2: {s.prefNames[1]}"
													>
														<span class="font-data opacity-75 shrink-0">#2</span>
														<span class="truncate">{s.prefNames[1]}</span>
													</span>
												{/if}
												{#if s.prefNames[2]}
													<span
														class="app-meta-pill min-w-0 max-w-[130px] truncate"
														title="#3: {s.prefNames[2]}"
													>
														<span class="font-data opacity-75 shrink-0">#3</span>
														<span class="truncate">{s.prefNames[2]}</span>
													</span>
												{/if}
											</div>
										</div>
									</td>

									<td class="py-[18px] px-4 align-middle text-right whitespace-nowrap font-data">
										{#if s.hasStatementRating && s.statementRating !== null}
											<span class="font-semibold text-[14.5px] text-[var(--ds-ink-primary)]">
												{s.statementRating.toFixed(1)}
											</span>
											<span class="text-[13px] text-[var(--ds-ink-muted)]"> / 10</span>
										{:else}
											<span class="app-meta-pill">Unrated</span>
										{/if}
									</td>

									<td class="py-[18px] px-4 align-middle whitespace-nowrap">
										<span class="app-meta-pill">
											{s.prior ? 'Prior Abroad' : 'First-Time'}
										</span>
									</td>

									<td class="py-[18px] px-4 align-middle whitespace-nowrap">
										<div class="flex flex-col items-start gap-1">
											<span class="app-frosted-pill text-[var(--ds-ink-primary)]">
												<span class="w-1.5 h-1.5 rounded-full shrink-0 {statusDotClass(s.status)}"></span>
												<span>{s.status}</span>
											</span>
											{#if finalizedByEmail?.has(s.email)}
												{@const fp = finalizedByEmail.get(s.email)!}
												<span
													title="Finalized at {fp.universityName}{fp.seatLabel ? ` (${fp.seatLabel})` : ''}"
													class="flag-chip border border-[color:color-mix(in_srgb,var(--ds-status-success)_32%,transparent)] text-[var(--ds-status-success)] inline-flex items-center gap-1 max-w-[175px] truncate"
												>
													<svg class="w-3 h-3 shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
														<rect x="4" y="11" width="16" height="9" rx="2" />
														<path d="M8 11V7a4 4 0 0 1 8 0v4" />
													</svg>
													<span class="truncate">Finalized · {fp.universityName}</span>
												</span>
											{/if}
										</div>
									</td>

									<td
										class="py-[18px] px-5 align-middle text-right whitespace-nowrap"
										onclick={(e) => e.stopPropagation()}
									>
										<button
											type="button"
											onclick={() => onOpenStudent(s.email)}
											class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold inline-flex items-center gap-1 cursor-pointer"
										>
											<span>Open</span>
											<span aria-hidden="true">&rarr;</span>
										</button>
									</td>
								</tr>
							{/each}
						{/if}
					</tbody>
				</table>
			</div>

			<!-- Mobile Card List -->
			<div class="md:hidden p-3 space-y-3">
				{#if pagedStudents.length === 0}
					<div class="p-6 text-center text-[15px] text-[var(--ds-ink-muted)]">
						{loadingInitial
							? 'Loading student applications…'
							: 'No matching applicants.'}
					</div>
				{:else}
					{#each pagedStudents as s (s.email)}
						<div
							role="button"
							tabindex="0"
							onclick={() => onOpenStudent(s.email)}
							onkeydown={(e) => {
								if (e.key === 'Enter' || e.key === ' ') {
									e.preventDefault();
									onOpenStudent(s.email);
								}
							}}
							class="rounded-2xl p-4 space-y-3 cursor-pointer bg-[var(--ds-bg-surface)] border border-[var(--ds-border-hairline)]"
						>
							<div class="flex items-start justify-between gap-2">
								<div class="flex items-center gap-2.5 min-w-0">
									<input
										type="checkbox"
										aria-label="Select {s.name}"
										checked={!!selectedMap[s.email]}
										onclick={(e) => e.stopPropagation()}
										onchange={(e) =>
											toggleSingleStudent(
												s.email,
												(e.currentTarget as HTMLInputElement).checked
											)}
										class="w-4 h-4 rounded cursor-pointer accent-[#1b365d] shrink-0"
									/>
									<div
										class="w-10 h-10 rounded-xl flex items-center justify-center text-[13px] font-bold shrink-0 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)] text-[var(--ds-ink-primary)]"
										aria-hidden="true"
									>
										{studentInitials(s.name)}
									</div>
									<div class="min-w-0">
										<div class="font-semibold text-[15px] truncate text-[var(--ds-ink-primary)]">
											{s.name}
										</div>
										<div class="text-[13px] font-data truncate text-[var(--ds-ink-muted)]">
											#{s.aucId} &middot; {s.major || 'Undeclared'}
										</div>
									</div>
								</div>

								<div class="text-right shrink-0">
									<div
										class="font-data font-bold text-[15px] {!s.firstSemesterNoGpa && s.gpa < (s.level === 'GR' ? 3.2 : 2.8)
											? 'text-[var(--ds-status-critical)]'
											: 'text-[var(--ds-ink-primary)]'}"
									>
										{s.firstSemesterNoGpa && s.gpa === 0 ? 'First Sem' : s.gpa.toFixed(2)}
									</div>
									<div class="text-[13px] text-[var(--ds-ink-muted)]">{s.standing}</div>
								</div>
							</div>

							<div class="flex flex-wrap gap-1.5">
								<span class="app-frosted-pill text-[var(--ds-ink-primary)]">
									<span class="w-1.5 h-1.5 rounded-full shrink-0 {statusDotClass(s.status)}"></span>
									<span>{s.status}</span>
								</span>
								{#if finalizedByEmail?.has(s.email)}
									{@const fp = finalizedByEmail.get(s.email)!}
									<span class="flag-chip border border-[color:color-mix(in_srgb,var(--ds-status-success)_32%,transparent)] text-[var(--ds-status-success)] truncate max-w-full">
										Finalized · {fp.universityName}
									</span>
								{/if}
								<span class="app-meta-pill">
									{s.prior ? 'Prior Abroad' : 'First-Time'}
								</span>
								<span class="app-meta-pill font-data">
									{s.hasStatementRating && s.statementRating !== null
										? `${s.statementRating.toFixed(1)}/10`
										: 'Unrated'}
								</span>
							</div>

							<div class="pt-2.5 flex items-center justify-between gap-2 border-t border-[var(--ds-border-hairline)]">
								<span class="text-[13.5px] truncate text-[var(--ds-ink-secondary)]">
									#1 {s.prefNames[0] || 'None'}
								</span>
								<button
									type="button"
									onclick={(e) => {
										e.stopPropagation();
										onOpenStudent(s.email);
									}}
									class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold shrink-0 cursor-pointer"
								>
									Open &rarr;
								</button>
							</div>
						</div>
					{/each}
				{/if}
			</div>

			<!-- Pagination Footer -->
			<div class="px-4 py-3.5 flex flex-col sm:flex-row items-center justify-between gap-3 bg-[var(--ds-bg-subtle)] border-t border-[var(--ds-border-hairline)]">
				<div class="flex items-center gap-3 flex-wrap justify-center sm:justify-start">
					<span class="text-[14px] tnum text-[var(--ds-ink-secondary)]">
						{#if filteredStudents.length > 0}
							Showing
							<strong class="font-data text-[var(--ds-ink-primary)]">
								{(clampedAppPage - 1) * rowsPerPage + 1}&ndash;{Math.min(
									clampedAppPage * rowsPerPage,
									filteredStudents.length
								)}
							</strong>
							of
							<strong class="font-data text-[var(--ds-ink-primary)]">
								{filteredStudents.length}
							</strong>
							matching ({applications.length} total)
						{:else}
							Showing <strong class="font-data text-[var(--ds-ink-primary)]">0</strong> of {applications.length}
						{/if}
					</span>

					<label class="flex items-center gap-2 text-[13.5px] font-medium text-[var(--ds-ink-secondary)]">
						<span>Rows:</span>
						<select
							id="rows-per-page"
							bind:value={rowsPerPage}
							onchange={() => (appPage = 1)}
							class="app-select h-9 pl-3 pr-8 min-w-[74px] rounded-xl text-[13.5px] font-semibold font-data cursor-pointer"
						>
							<option value={8}>8</option>
							<option value={25}>25</option>
							<option value={50}>50</option>
							<option value={100}>100</option>
						</select>
					</label>
				</div>

				<div class="flex items-center gap-2">
					<button
						type="button"
						disabled={clampedAppPage <= 1}
						onclick={() => (appPage = Math.max(1, clampedAppPage - 1))}
						class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold cursor-pointer disabled:opacity-45 disabled:cursor-not-allowed"
					>
						Previous
					</button>
					<span class="h-9 px-3.5 rounded-xl border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] font-data text-[13.5px] font-semibold inline-flex items-center justify-center whitespace-nowrap">
						{clampedAppPage} / {appTotalPages}
					</span>
					<button
						type="button"
						disabled={clampedAppPage >= appTotalPages}
						onclick={() => (appPage = Math.min(appTotalPages, clampedAppPage + 1))}
						class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold cursor-pointer disabled:opacity-45 disabled:cursor-not-allowed"
					>
						Next
					</button>
				</div>
			</div>
		</section>
	</section>
{/if}
