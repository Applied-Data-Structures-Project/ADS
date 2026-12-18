<script lang="ts">
	import {
		computeSavedRunsStats,
		filterSavedRuns,
		normalizeScoringDistribution,
		runStatusDotClass,
		type SavedRunStatusTab
	} from '#lib/admin/savedRuns.ts';
	import type { AdminRunDiff, AdminSavedRunSummary } from '#lib/admin/types.ts';
	import RunComparisonView from './RunComparisonView.svelte';

	interface Props {
		runs: AdminSavedRunSummary[];
		loadedRunId: number | null;
		exportingRunId: number | null;
		deletingRunId: number | null;
		comparingRuns: boolean;
		diffRunA: number;
		diffRunB: number;
		diffData: AdminRunDiff | null;
		loadingDiff: boolean;
		onGoToMatching: () => void;
		onLoadRun: (run: AdminSavedRunSummary, fromCompare?: boolean) => void;
		onOpenCompare: (runA: number, runB?: number) => void;
		onCloseCompare: () => void;
		onSelectDiffRuns: (runA: number, runB: number) => void;
		onExportRunCsv: (run: AdminSavedRunSummary) => void;
		onExportDiffCsv: (
			diff: AdminRunDiff,
			runA: AdminSavedRunSummary | null,
			runB: AdminSavedRunSummary | null
		) => void;
		onDeleteRun: (run: AdminSavedRunSummary) => Promise<void> | void;
	}

	let {
		runs,
		loadedRunId,
		exportingRunId,
		deletingRunId,
		comparingRuns,
		diffRunA,
		diffRunB,
		diffData,
		loadingDiff,
		onGoToMatching,
		onLoadRun,
		onOpenCompare,
		onCloseCompare,
		onSelectDiffRuns,
		onExportRunCsv,
		onExportDiffCsv,
		onDeleteRun
	}: Props = $props();

	let statusTab = $state<SavedRunStatusTab>('all');
	let cycleFilter = $state('all');
	let searchQuery = $state('');
	let selectedIds = $state<number[]>([]);
	let confirmDeleteId = $state<number | null>(null);
	let rowsPerPage = $state(8);
	let runPage = $state(1);

	const stats = $derived(computeSavedRunsStats(runs));
	const cycleOptions = $derived(Array.from(new Set(runs.map((r) => r.cycle).filter(Boolean))).sort());

	const filteredRuns = $derived(
		filterSavedRuns(runs, {
			statusTab,
			cycleFilter,
			searchQuery
		})
	);

	const totalPages = $derived(Math.max(1, Math.ceil(filteredRuns.length / rowsPerPage)));
	const clampedPage = $derived(Math.min(runPage, totalPages));
	const pageStart = $derived((clampedPage - 1) * rowsPerPage);
	const pagedRuns = $derived(filteredRuns.slice(pageStart, pageStart + rowsPerPage));

	const selectedRuns = $derived(
		selectedIds
			.map((id) => runs.find((r) => r.id === id))
			.filter((r): r is AdminSavedRunSummary => Boolean(r))
	);
	const canCompareSelected = $derived(selectedRuns.length === 2);

	$effect(() => {
		const validIds = new Set(runs.map((r) => r.id));
		if (selectedIds.some((id) => !validIds.has(id))) {
			selectedIds = selectedIds.filter((id) => validIds.has(id));
		}
		if (confirmDeleteId !== null && !validIds.has(confirmDeleteId)) {
			confirmDeleteId = null;
		}
	});

	function toggleSelectRun(id: number, checked: boolean) {
		if (checked) {
			if (selectedIds.includes(id)) return;
			selectedIds = selectedIds.length >= 2 ? [selectedIds[1], id] : [...selectedIds, id];
		} else {
			selectedIds = selectedIds.filter((item) => item !== id);
		}
	}

	function clearSelected() {
		selectedIds = [];
	}

	function onFilterChanged() {
		runPage = 1;
	}

	async function handleConfirmDelete(run: AdminSavedRunSummary) {
		await onDeleteRun(run);
		selectedIds = selectedIds.filter((id) => id !== run.id);
		if (confirmDeleteId === run.id) confirmDeleteId = null;
	}
</script>

{#if comparingRuns && runs.length >= 2}
	<RunComparisonView
		{runs}
		selectedRunA={diffRunA}
		selectedRunB={diffRunB}
		diff={diffData}
		loading={loadingDiff}
		onSelectRuns={onSelectDiffRuns}
		onLoadRun={(run) => onLoadRun(run, true)}
		{onExportDiffCsv}
		onBack={onCloseCompare}
	/>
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
					<span>Governance</span>
					<span class="hidden sm:inline">&rsaquo;</span>
					<span class="hidden sm:inline font-semibold text-[var(--ds-ink-primary)]">
						Saved Runs &amp; Audit History
					</span>
				</div>
				<h1 class="text-[28px] sm:text-[32px] font-bold tracking-tight leading-tight text-[var(--ds-ink-primary)]">
					Saved Matching Runs
				</h1>
				<p class="text-[14.5px] sm:text-[15px] max-w-[66ch] text-[var(--ds-ink-secondary)]">
					Load archived snapshots, compare scoring strategies side-by-side, and publish finalized cycle placements.
				</p>
			</div>

			<div class="flex items-center gap-2 flex-wrap shrink-0">
				<button
					type="button"
					onclick={onGoToMatching}
					class="uni-action-pill h-10 px-4 rounded-xl text-[13.5px] sm:text-sm font-semibold cursor-pointer whitespace-nowrap"
				>
					Go to Matching Console
				</button>
				{#if runs.length >= 2}
					<button
						type="button"
						onclick={() => onOpenCompare(runs[0].id, runs[1].id)}
						class="uni-primary-pill h-10 px-4 rounded-xl text-[13.5px] sm:text-sm font-semibold inline-flex items-center gap-2 cursor-pointer whitespace-nowrap"
					>
						<span>Compare Two Runs</span>
						<span aria-hidden="true">&rarr;</span>
					</button>
				{/if}
			</div>
		</div>

		{#if runs.length === 0}
			<div class="app-surface-card rounded-2xl p-10 text-center space-y-3">
				<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">No saved runs yet</h2>
				<p class="text-[14.5px] text-[var(--ds-ink-secondary)] max-w-[54ch] mx-auto">
					Run a simulation in the Matching Console and use <strong>Save Snapshot</strong> to archive policy runs and compare results side-by-side.
				</p>
				<div class="pt-1">
					<button
						type="button"
						onclick={onGoToMatching}
						class="uni-primary-pill h-10 px-5 rounded-xl text-[14px] font-semibold cursor-pointer"
					>
						Go to Matching Console
					</button>
				</div>
			</div>
		{:else}
			<!-- 4 Separate Minimal KPI Cards -->
			<div class="grid grid-cols-2 lg:grid-cols-4 gap-3 sm:gap-4" aria-label="Saved runs summary metrics">
				<div class="app-surface-card rounded-2xl p-4 sm:p-5 min-w-0">
					<div class="flex items-center justify-between gap-2">
						<span class="text-[13.5px] font-medium truncate text-[var(--ds-ink-muted)]">Saved runs</span>
						<svg class="w-4 h-4 shrink-0 text-[var(--ds-ink-muted)]" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75">
							<path d="M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8" />
							<path d="M3 3v5h5" />
						</svg>
					</div>
					<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
						{stats.total}
					</div>
				</div>

				<div class="app-surface-card rounded-2xl p-4 sm:p-5 min-w-0">
					<div class="flex items-center justify-between gap-2">
						<span class="text-[13.5px] font-medium truncate text-[var(--ds-ink-muted)]">Published</span>
						<svg class="w-4 h-4 shrink-0 text-[var(--ds-ink-muted)]" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75">
							<path d="M22 11.08V12a10 10 0 1 1-5.93-9.14" />
							<polyline points="22 4 12 14.01 9 11.01" />
						</svg>
					</div>
					<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
						{stats.published}
					</div>
				</div>

				<div class="app-surface-card rounded-2xl p-4 sm:p-5 min-w-0">
					<div class="flex items-center justify-between gap-2">
						<span class="text-[13.5px] font-medium truncate text-[var(--ds-ink-muted)]">Draft snapshots</span>
						<svg class="w-4 h-4 shrink-0 text-[var(--ds-ink-muted)]" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75">
							<path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z" />
							<polyline points="14 2 14 8 20 8" />
						</svg>
					</div>
					<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
						{stats.drafts}
					</div>
				</div>

				<div class="app-surface-card rounded-2xl p-4 sm:p-5 min-w-0">
					<div class="flex items-center justify-between gap-2">
						<span class="text-[13.5px] font-medium truncate text-[var(--ds-ink-muted)]">Best 1st choice</span>
						<svg class="w-4 h-4 shrink-0 text-[var(--ds-ink-muted)]" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75">
							<polyline points="23 6 13.5 15.5 8.5 10.5 1 18" />
							<polyline points="17 6 23 6 23 12" />
						</svg>
					</div>
					<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
						{stats.bestFirstChoicePct !== null ? `${stats.bestFirstChoicePct.toFixed(1)}%` : '—'}
					</div>
				</div>
			</div>

			<!-- Table Card -->
			<section class="app-surface-card rounded-2xl overflow-hidden flex flex-col">
				<!-- Toolbar -->
				<div class="p-4 flex flex-col lg:flex-row lg:items-center justify-between gap-3 bg-[var(--ds-bg-subtle)] border-b border-[var(--ds-border-hairline)]">
					<div class="flex items-center gap-1 p-1 rounded-xl max-w-full overflow-x-auto no-scrollbar bg-[var(--ds-bg-hover)] border border-[var(--ds-border-hairline)]">
						{#each [
							['all', `All Runs (${stats.total})`],
							['Published', `Published (${stats.published})`],
							['Draft', `Drafts (${stats.drafts})`],
							['Archived', `Archived (${stats.archived})`]
						] as [key, label] (key)}
							<button
								type="button"
								onclick={() => {
									statusTab = key as SavedRunStatusTab;
									onFilterChanged();
								}}
								class="h-10 px-3.5 rounded-lg text-[14px] font-semibold whitespace-nowrap shrink-0 cursor-pointer border {statusTab === key
									? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-hairline)]'
									: 'bg-transparent text-[var(--ds-ink-secondary)] border-transparent hover:text-[var(--ds-ink-primary)]'}"
							>
								{label}
							</button>
						{/each}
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
								id="run-search"
								type="search"
								bind:value={searchQuery}
								oninput={onFilterChanged}
								placeholder="Search run code, title, author…"
								class="app-input h-10 pl-9 pr-12 rounded-xl text-[14px] w-full sm:w-64 lg:w-72 placeholder:text-[var(--ds-ink-muted)]"
							/>
							<span class="hidden sm:inline-block absolute right-2.5 top-1/2 -translate-y-1/2 text-xs font-data px-1.5 py-0.5 rounded bg-[var(--ds-bg-subtle)] text-[var(--ds-ink-muted)] pointer-events-none">
								⌘K
							</span>
						</div>

						<select
							aria-label="Filter by academic cycle"
							bind:value={cycleFilter}
							onchange={onFilterChanged}
							class="app-select h-10 px-3 rounded-xl text-[14px] font-medium cursor-pointer"
						>
							<option value="all">All cycles</option>
							{#each cycleOptions as cycle (cycle)}
								<option value={cycle}>{cycle}</option>
							{/each}
						</select>
					</div>
				</div>

				<!-- Contextual 2-Run Compare Bar -->
				{#if selectedRuns.length > 0}
					<div class="px-4 py-3 flex flex-wrap items-center justify-between gap-2.5 bg-[var(--ds-bg-subtle)] border-b border-[var(--ds-border-hairline)]">
						<div class="text-[14px] font-semibold font-data text-[var(--ds-ink-primary)]">
							{#if canCompareSelected}
								Comparing {selectedRuns[0].runCode} vs {selectedRuns[1].runCode}
							{:else}
								{selectedRuns.length} selected &mdash; select 1 more run to compare
							{/if}
						</div>
						<div class="flex items-center gap-2">
							{#if canCompareSelected}
								<button
									type="button"
									onclick={() => onOpenCompare(selectedRuns[0].id, selectedRuns[1].id)}
									class="uni-primary-pill h-9 px-4 rounded-xl text-[13.5px] font-semibold cursor-pointer whitespace-nowrap"
								>
									Open Side-by-Side Comparison &rarr;
								</button>
							{/if}
							<button
								type="button"
								onclick={clearSelected}
								class="text-[13.5px] font-semibold hover:underline px-2 cursor-pointer text-[var(--ds-ink-secondary)]"
							>
								Clear
							</button>
						</div>
					</div>
				{/if}

				<!-- Desktop Sticky-Header Table -->
				<div class="hidden md:block overflow-auto max-h-[68vh] w-full">
					<table class="w-full text-left border-collapse">
						<thead>
							<tr class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">
								<th class="app-table-sticky-th py-4 px-4 w-12 text-center font-medium"></th>
								<th class="app-table-sticky-th py-4 px-4 font-medium">Run</th>
								<th class="app-table-sticky-th py-4 px-4 font-medium">Snapshot &amp; Metadata</th>
								<th class="app-table-sticky-th py-4 px-4 font-medium">Scoring Distribution</th>
								<th class="app-table-sticky-th py-4 px-4 text-right font-medium whitespace-nowrap">Placed / Cap</th>
								<th class="app-table-sticky-th py-4 px-4 text-right font-medium whitespace-nowrap">1st Choice</th>
								<th class="app-table-sticky-th py-4 px-4 font-medium">Status</th>
								<th class="app-table-sticky-th py-4 px-5 text-center font-medium">Actions</th>
							</tr>
						</thead>
						<tbody>
							{#if pagedRuns.length === 0}
								<tr>
									<td colspan="8" class="py-14 text-center text-[15px] text-[var(--ds-ink-muted)]">
										No saved runs match your filters.
									</td>
								</tr>
							{:else}
								{#each pagedRuns as run (run.id)}
									{@const isLoaded = loadedRunId === run.id}
									{@const isChecked = selectedIds.includes(run.id)}
									{@const isConfirming = confirmDeleteId === run.id}
									{@const dist = normalizeScoringDistribution(run.weights)}
									<tr class="app-row-transition border-b border-[var(--ds-border-hairline)] last:border-b-0 hover:bg-[var(--ds-bg-hover)]">
										<td class="py-[18px] px-4 text-center align-middle">
											<input
												type="checkbox"
												checked={isChecked}
												aria-label="Select {run.runCode} for comparison"
												onchange={(e) =>
													toggleSelectRun(
														run.id,
														(e.currentTarget as HTMLInputElement).checked
													)}
												class="w-4 h-4 rounded cursor-pointer accent-[#1b365d]"
											/>
										</td>

										<td class="py-[18px] px-4 align-middle whitespace-nowrap">
											<div class="font-data font-bold text-[14.5px] text-[var(--ds-ink-primary)]">
												{run.runCode}
											</div>
											<div
												class="text-[12.5px] leading-snug {isLoaded
													? 'font-semibold text-[var(--ds-accent-navy)]'
													: 'text-[var(--ds-ink-muted)]'}"
											>
												{isLoaded ? 'Loaded in console' : 'Snapshot'}
											</div>
										</td>

										<td class="py-[18px] px-4 align-middle">
											<div class="font-semibold text-[15px] leading-snug truncate max-w-[270px] text-[var(--ds-ink-primary)]">
												{run.title}
											</div>
											<div class="text-[13px] leading-snug truncate max-w-[270px] text-[var(--ds-ink-muted)]">
												{run.cycle} &middot; {run.createdBy} &middot; {run.createdAt}
											</div>
										</td>

										<td class="py-[18px] px-4 align-middle">
											<div class="space-y-1.5 min-w-[205px]">
												<div class="flex h-2 w-full rounded-full overflow-hidden gap-px bg-[var(--ds-bg-subtle)]">
													<div style="width: {dist.pref}%; background-color: var(--ds-seg-pref);" title="Preference {dist.pref}%"></div>
													<div style="width: {dist.gpa}%; background-color: var(--ds-seg-gpa);" title="GPA {dist.gpa}%"></div>
													<div style="width: {dist.stmt}%; background-color: var(--ds-seg-stmt);" title="Statement {dist.stmt}%"></div>
													<div style="width: {dist.eq}%; background-color: var(--ds-seg-eq);" title="Equity {dist.eq}%"></div>
												</div>
												<div class="flex items-center justify-between text-[12px] font-data text-[var(--ds-ink-muted)]">
													<span>P {dist.pref}%</span>
													<span>G {dist.gpa}%</span>
													<span>S {dist.stmt}%</span>
													<span>E {dist.eq}%</span>
												</div>
											</div>
										</td>

										<td class="py-[18px] px-4 align-middle text-right whitespace-nowrap font-data">
											<span class="font-bold text-[15px] text-[var(--ds-ink-primary)]">
												{run.placed}
											</span>
											<span class="text-[13px] text-[var(--ds-ink-muted)]"> / {run.hkMax}</span>
										</td>

										<td class="py-[18px] px-4 align-middle text-right whitespace-nowrap font-data font-bold text-[15px] text-[var(--ds-ink-primary)]">
											{run.firstChoicePct.toFixed(1)}%
										</td>

										<td class="py-[18px] px-4 align-middle whitespace-nowrap">
											<span class="app-frosted-pill text-[var(--ds-ink-primary)]">
												<span class="w-1.5 h-1.5 rounded-full shrink-0 {runStatusDotClass(run.status)}"></span>
												<span>{run.status}</span>
											</span>
										</td>

										<td class="py-[18px] px-5 align-middle text-center whitespace-nowrap">
											{#if isConfirming}
												<div class="inline-flex items-center justify-center gap-2">
													<span class="text-[13px] font-medium text-[var(--ds-status-critical)]">Delete?</span>
													<button
														type="button"
														disabled={deletingRunId === run.id}
														onclick={() => handleConfirmDelete(run)}
														class="h-9 px-3 rounded-xl text-[13px] font-semibold cursor-pointer text-white disabled:opacity-50"
														style="background-color: var(--ds-status-critical);"
													>
														{deletingRunId === run.id ? 'Deleting…' : 'Confirm'}
													</button>
													<button
														type="button"
														disabled={deletingRunId === run.id}
														onclick={() => (confirmDeleteId = null)}
														class="uni-action-pill h-9 px-3 rounded-xl text-[13px] font-semibold cursor-pointer"
													>
														Cancel
													</button>
												</div>
											{:else}
												<div class="inline-flex items-center justify-center gap-1.5">
													<button
														type="button"
														onclick={() => onLoadRun(run, false)}
														class="uni-primary-pill h-9 px-3.5 rounded-xl text-[13px] font-semibold cursor-pointer"
													>
														{isLoaded ? 'Open' : 'Load Run'}
													</button>
													{#if runs.length >= 2}
														<button
															type="button"
															onclick={() => onOpenCompare(run.id)}
															class="uni-action-pill h-9 px-3 rounded-xl text-[13px] font-semibold cursor-pointer"
														>
															Compare
														</button>
													{/if}
													<button
														type="button"
														disabled={exportingRunId === run.id}
														onclick={() => onExportRunCsv(run)}
														class="uni-action-pill h-9 px-3 rounded-xl text-[13px] font-semibold cursor-pointer disabled:opacity-50"
													>
														{exportingRunId === run.id ? '…' : 'CSV'}
													</button>
													<button
														type="button"
														aria-label="Delete {run.runCode}"
														title="Delete {run.runCode}"
														onclick={() => (confirmDeleteId = run.id)}
														class="p-1.5 bg-transparent border-0 inline-flex items-center justify-center cursor-pointer transition-opacity hover:opacity-75 focus-ring rounded-lg"
														style="color: #ef4444;"
													>
														<svg class="w-4 h-4" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
															<path d="M3 6h18" />
															<path d="M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6" />
															<path d="M8 6V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2" />
															<line x1="10" y1="11" x2="10" y2="17" />
															<line x1="14" y1="11" x2="14" y2="17" />
														</svg>
													</button>
												</div>
											{/if}
										</td>
									</tr>
								{/each}
							{/if}
						</tbody>
					</table>
				</div>

				<!-- Mobile Cards -->
				<div class="md:hidden p-3 space-y-3">
					{#if pagedRuns.length === 0}
						<div class="p-6 text-center text-[15px] text-[var(--ds-ink-muted)]">
							No saved runs match your filters.
						</div>
					{:else}
						{#each pagedRuns as run (run.id)}
							{@const isLoaded = loadedRunId === run.id}
							{@const isConfirming = confirmDeleteId === run.id}
							{@const dist = normalizeScoringDistribution(run.weights)}
							<div class="rounded-2xl p-4 space-y-3 bg-[var(--ds-bg-surface)] border border-[var(--ds-border-hairline)]">
								<div class="flex items-start justify-between gap-2">
									<div class="min-w-0">
										<div class="flex items-center gap-2 flex-wrap">
											<span class="font-data font-bold text-[15px] text-[var(--ds-ink-primary)]">
												{run.runCode}
											</span>
											{#if isLoaded}
												<span class="text-[12px] font-semibold text-[var(--ds-accent-navy)]">
													Loaded
												</span>
											{/if}
										</div>
										<div class="font-semibold text-[15px] mt-0.5 text-[var(--ds-ink-primary)]">
											{run.title}
										</div>
										<div class="text-[13px] text-[var(--ds-ink-muted)]">
											{run.cycle} &middot; {run.createdBy}
										</div>
									</div>
									<span class="app-frosted-pill text-[var(--ds-ink-primary)] shrink-0">
										<span class="w-1.5 h-1.5 rounded-full shrink-0 {runStatusDotClass(run.status)}"></span>
										<span>{run.status}</span>
									</span>
								</div>

								<div class="space-y-1.5">
									<div class="flex h-2 w-full rounded-full overflow-hidden gap-px bg-[var(--ds-bg-subtle)]">
										<div style="width: {dist.pref}%; background-color: var(--ds-seg-pref);"></div>
										<div style="width: {dist.gpa}%; background-color: var(--ds-seg-gpa);"></div>
										<div style="width: {dist.stmt}%; background-color: var(--ds-seg-stmt);"></div>
										<div style="width: {dist.eq}%; background-color: var(--ds-seg-eq);"></div>
									</div>
									<div class="flex items-center justify-between text-[12px] font-data text-[var(--ds-ink-muted)]">
										<span>P {dist.pref}%</span>
										<span>G {dist.gpa}%</span>
										<span>S {dist.stmt}%</span>
										<span>E {dist.eq}%</span>
									</div>
								</div>

								<div class="flex items-center justify-between text-[14px] pt-2 border-t border-[var(--ds-border-hairline)]">
									<span class="text-[var(--ds-ink-secondary)]">
										Placed <strong class="font-data text-[var(--ds-ink-primary)]">{run.placed}/{run.hkMax}</strong>
									</span>
									<span class="text-[var(--ds-ink-secondary)]">
										1st Choice <strong class="font-data text-[var(--ds-ink-primary)]">{run.firstChoicePct.toFixed(1)}%</strong>
									</span>
								</div>

								{#if isConfirming}
									<div class="flex flex-wrap items-center gap-2 pt-1">
										<span class="text-[13px] font-medium text-[var(--ds-status-critical)]">Delete {run.runCode}?</span>
										<button
											type="button"
											disabled={deletingRunId === run.id}
											onclick={() => handleConfirmDelete(run)}
											class="h-9 px-3 rounded-xl text-[13px] font-semibold cursor-pointer text-white disabled:opacity-50"
											style="background-color: var(--ds-status-critical);"
										>
											{deletingRunId === run.id ? 'Deleting…' : 'Confirm'}
										</button>
										<button
											type="button"
											disabled={deletingRunId === run.id}
											onclick={() => (confirmDeleteId = null)}
											class="uni-action-pill h-9 px-3 rounded-xl text-[13px] font-semibold cursor-pointer"
										>
											Cancel
										</button>
									</div>
								{:else}
									<div class="flex flex-wrap gap-2">
										<button
											type="button"
											onclick={() => onLoadRun(run, false)}
											class="uni-primary-pill h-9 px-3.5 rounded-xl text-[13px] font-semibold cursor-pointer"
										>
											{isLoaded ? 'Open Loaded' : 'Load Run'}
										</button>
										{#if runs.length >= 2}
											<button
												type="button"
												onclick={() => onOpenCompare(run.id)}
												class="uni-action-pill h-9 px-3 rounded-xl text-[13px] font-semibold cursor-pointer"
											>
												Compare
											</button>
										{/if}
										<button
											type="button"
											disabled={exportingRunId === run.id}
											onclick={() => onExportRunCsv(run)}
											class="uni-action-pill h-9 px-3 rounded-xl text-[13px] font-semibold cursor-pointer disabled:opacity-50"
										>
											{exportingRunId === run.id ? '…' : 'CSV'}
										</button>
										<button
											type="button"
											aria-label="Delete {run.runCode}"
											title="Delete {run.runCode}"
											onclick={() => (confirmDeleteId = run.id)}
											class="p-1.5 bg-transparent border-0 inline-flex items-center justify-center cursor-pointer transition-opacity hover:opacity-75 focus-ring rounded-lg"
											style="color: #ef4444;"
										>
											<svg class="w-4 h-4" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
												<path d="M3 6h18" />
												<path d="M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6" />
												<path d="M8 6V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2" />
												<line x1="10" y1="11" x2="10" y2="17" />
												<line x1="14" y1="11" x2="14" y2="17" />
											</svg>
										</button>
									</div>
								{/if}
							</div>
						{/each}
					{/if}
				</div>

				<!-- Pagination Footer -->
				<div class="px-4 py-3.5 flex flex-col sm:flex-row items-center justify-between gap-3 bg-[var(--ds-bg-subtle)] border-t border-[var(--ds-border-hairline)]">
					<div class="flex items-center gap-3 flex-wrap justify-center sm:justify-start">
						<span class="text-[14px] tnum text-[var(--ds-ink-secondary)]">
							Showing
							<strong class="font-data text-[var(--ds-ink-primary)]">
								{filteredRuns.length > 0
									? `${pageStart + 1}–${Math.min(pageStart + rowsPerPage, filteredRuns.length)}`
									: '0'}
							</strong>
							of
							<strong class="font-data text-[var(--ds-ink-primary)]">{filteredRuns.length}</strong>
							runs
						</span>
						<label class="flex items-center gap-2 text-[13.5px] font-medium text-[var(--ds-ink-secondary)]">
							<span>Rows:</span>
							<select
								bind:value={rowsPerPage}
								onchange={() => (runPage = 1)}
								class="app-select h-9 pl-3 pr-8 min-w-[74px] rounded-xl text-[13.5px] font-semibold font-data cursor-pointer"
							>
								<option value={8}>8</option>
								<option value={25}>25</option>
								<option value={50}>50</option>
							</select>
						</label>
					</div>

					<div class="flex items-center gap-2">
						<button
							type="button"
							disabled={clampedPage <= 1}
							onclick={() => (runPage = Math.max(1, clampedPage - 1))}
							class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold cursor-pointer disabled:opacity-45 disabled:cursor-not-allowed"
						>
							Previous
						</button>
						<span class="h-9 px-3.5 rounded-xl border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] font-data text-[13.5px] font-semibold inline-flex items-center justify-center whitespace-nowrap">
							{clampedPage} / {totalPages}
						</span>
						<button
							type="button"
							disabled={clampedPage >= totalPages}
							onclick={() => (runPage = Math.min(totalPages, clampedPage + 1))}
							class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold cursor-pointer disabled:opacity-45 disabled:cursor-not-allowed"
						>
							Next
						</button>
					</div>
				</div>
			</section>

			<!-- Compact Legend -->
			<div class="flex items-center gap-5 flex-wrap text-[13px] px-1 text-[var(--ds-ink-muted)]">
				<span class="font-medium text-[var(--ds-ink-secondary)]">Scoring Distribution:</span>
				<span class="inline-flex items-center gap-1.5">
					<span class="w-2.5 h-2.5 rounded-sm" style="background-color: var(--ds-seg-pref);"></span>
					Preference (P)
				</span>
				<span class="inline-flex items-center gap-1.5">
					<span class="w-2.5 h-2.5 rounded-sm" style="background-color: var(--ds-seg-gpa);"></span>
					GPA (G)
				</span>
				<span class="inline-flex items-center gap-1.5">
					<span class="w-2.5 h-2.5 rounded-sm" style="background-color: var(--ds-seg-stmt);"></span>
					Statement (S)
				</span>
				<span class="inline-flex items-center gap-1.5">
					<span class="w-2.5 h-2.5 rounded-sm" style="background-color: var(--ds-seg-eq);"></span>
					Equity (E)
				</span>
			</div>
		{/if}
	</section>
{/if}
