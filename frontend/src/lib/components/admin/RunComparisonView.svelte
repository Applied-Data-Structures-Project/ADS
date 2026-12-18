<script lang="ts">
	import { studentInitials } from '#lib/admin/applications.ts';
	import {
		diffChangeDotClass,
		diffChangeLabel,
		filterDiffChanges,
		normalizeScoringDistribution,
		type DiffChangeFilter
	} from '#lib/admin/savedRuns.ts';
	import type { AdminRunDiff, AdminSavedRunSummary } from '#lib/admin/types.ts';

	interface Props {
		runs: AdminSavedRunSummary[];
		selectedRunA: number;
		selectedRunB: number;
		diff: AdminRunDiff | null;
		loading: boolean;
		onSelectRuns: (runA: number, runB: number) => void;
		onLoadRun: (run: AdminSavedRunSummary) => void;
		onExportDiffCsv: (
			diff: AdminRunDiff,
			runA: AdminSavedRunSummary | null,
			runB: AdminSavedRunSummary | null
		) => void;
		onBack: () => void;
	}

	let {
		runs,
		selectedRunA,
		selectedRunB,
		diff,
		loading,
		onSelectRuns,
		onLoadRun,
		onExportDiffCsv,
		onBack
	}: Props = $props();

	let changeFilter = $state<DiffChangeFilter>('all');
	let diffSearch = $state('');

	$effect.pre(() => {
		void selectedRunA;
		void selectedRunB;
		changeFilter = 'all';
		diffSearch = '';
	});

	const runAObj = $derived(runs.find((r) => r.id === selectedRunA) ?? runs[0] ?? null);
	const runBObj = $derived(runs.find((r) => r.id === selectedRunB) ?? runs[1] ?? runs[0] ?? null);
	const distA = $derived(runAObj ? normalizeScoringDistribution(runAObj.weights) : null);
	const distB = $derived(runBObj ? normalizeScoringDistribution(runBObj.weights) : null);

	const filteredChanges = $derived(
		diff
			? filterDiffChanges(diff.changes, {
					changeFilter,
					searchQuery: diffSearch
				})
			: []
	);

	const displayedChanges = $derived(filteredChanges.slice(0, 200));

	const firstChoiceDeltaText = $derived.by(() => {
		if (runAObj && runBObj) {
			const deltaPct = runAObj.firstChoicePct - runBObj.firstChoicePct;
			return {
				text: `${deltaPct >= 0 ? '+' : ''}${deltaPct.toFixed(1)}%`,
				negative: deltaPct < 0
			};
		}
		if (diff) {
			return {
				text: `${diff.firstChoiceDelta >= 0 ? '+' : ''}${diff.firstChoiceDelta}`,
				negative: diff.firstChoiceDelta < 0
			};
		}
		return { text: '—', negative: false };
	});

	function swapRuns() {
		if (!runAObj || !runBObj || runAObj.id === runBObj.id) return;
		onSelectRuns(runBObj.id, runAObj.id);
	}
</script>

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

<section class="relative z-10 space-y-5 pb-10">
	<!-- Top Bar -->
	<div class="flex flex-wrap items-center justify-between gap-3">
		<button
			type="button"
			onclick={onBack}
			class="inline-flex items-center gap-2 text-[14.5px] font-semibold hover:underline cursor-pointer text-[var(--ds-accent-navy)]"
		>
			<span>&larr;</span>
			<span>Back to Saved Runs</span>
		</button>

		<button
			type="button"
			disabled={loading || !runAObj || !runBObj || runAObj.id === runBObj.id}
			onclick={swapRuns}
			class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold cursor-pointer disabled:opacity-45 disabled:cursor-not-allowed"
		>
			Swap Runs &#8644;
		</button>
	</div>

	<!-- Navy Frosted Comparison Hero Banner -->
	<div class="app-hero-banner relative overflow-hidden rounded-2xl px-6 py-7 sm:px-8 sm:py-8 text-white">
		<div
			aria-hidden="true"
			class="absolute -right-20 -top-24 w-72 h-72 rounded-full pointer-events-none"
			style="background-color: rgba(64, 93, 135, 0.24);"
		></div>
		<div
			aria-hidden="true"
			class="absolute right-28 -bottom-28 w-56 h-56 rounded-full pointer-events-none"
			style="background-color: rgba(212, 168, 83, 0.08);"
		></div>

		<div class="relative z-10 space-y-5">
			<div class="flex flex-wrap items-center justify-between gap-3">
				<div>
					<h1 class="text-[26px] sm:text-[30px] font-bold tracking-tight leading-tight text-white">
						Side-by-Side Run Comparison
					</h1>
					<p class="text-[14px] text-white/80 mt-1">
						Compare policy scoring distributions and inspect individual student placement shifts.
					</p>
				</div>

				{#if diff && diff.hasBaseline}
					<span class="uni-hero-pill inline-flex items-center rounded-full px-3 py-1 text-[13px] font-semibold font-data whitespace-nowrap">
						{diff.changes.length} student {diff.changes.length === 1 ? 'difference' : 'differences'}
					</span>
				{/if}
			</div>

			<div class="grid grid-cols-1 lg:grid-cols-2 gap-4">
				<!-- Target Run (A) -->
				<div
					class="rounded-xl p-4 space-y-3"
					style="background-color: rgba(15, 23, 42, 0.45); border: 1px solid rgba(255, 255, 255, 0.14);"
				>
					<div class="flex items-center justify-between gap-2">
						<label for="compare-run-a" class="text-[13px] font-semibold text-white/80">
							Target Run
						</label>
						{#if runAObj}
							<button
								type="button"
								onclick={() => onLoadRun(runAObj)}
								class="text-[13px] font-semibold text-white hover:underline cursor-pointer"
							>
								Load in Console &rarr;
							</button>
						{/if}
					</div>
					<select
						id="compare-run-a"
						value={selectedRunA}
						onchange={(e) =>
							onSelectRuns(Number((e.currentTarget as HTMLSelectElement).value), selectedRunB)}
						class="app-hero-select w-full h-10 px-3 rounded-xl text-[14px] font-medium cursor-pointer"
					>
						{#each runs as r (r.id)}
							<option value={r.id}>{r.runCode} &middot; {r.title}</option>
						{/each}
					</select>
					{#if distA}
						<div class="space-y-1.5">
							<div
								class="flex h-2.5 w-full rounded-full overflow-hidden gap-px"
								style="background-color: rgba(255, 255, 255, 0.12);"
							>
								<div style="width: {distA.pref}%; background-color: var(--ds-seg-pref);" title="Preference {distA.pref}%"></div>
								<div style="width: {distA.gpa}%; background-color: var(--ds-seg-gpa);" title="GPA {distA.gpa}%"></div>
								<div style="width: {distA.stmt}%; background-color: var(--ds-seg-stmt);" title="Statement {distA.stmt}%"></div>
								<div style="width: {distA.eq}%; background-color: var(--ds-seg-eq);" title="Equity {distA.eq}%"></div>
							</div>
							<div class="flex items-center justify-between text-[12px] font-data text-white/85">
								<span>P {distA.pref}%</span>
								<span>G {distA.gpa}%</span>
								<span>S {distA.stmt}%</span>
								<span>E {distA.eq}%</span>
							</div>
						</div>
					{/if}
				</div>

				<!-- Baseline Run (B) -->
				<div
					class="rounded-xl p-4 space-y-3"
					style="background-color: rgba(15, 23, 42, 0.45); border: 1px solid rgba(255, 255, 255, 0.14);"
				>
					<div class="flex items-center justify-between gap-2">
						<label for="compare-run-b" class="text-[13px] font-semibold text-white/80">
							Baseline Run
						</label>
						{#if runBObj}
							<button
								type="button"
								onclick={() => onLoadRun(runBObj)}
								class="text-[13px] font-semibold text-white hover:underline cursor-pointer"
							>
								Load in Console &rarr;
							</button>
						{/if}
					</div>
					<select
						id="compare-run-b"
						value={selectedRunB}
						onchange={(e) =>
							onSelectRuns(selectedRunA, Number((e.currentTarget as HTMLSelectElement).value))}
						class="app-hero-select w-full h-10 px-3 rounded-xl text-[14px] font-medium cursor-pointer"
					>
						{#each runs as r (r.id)}
							<option value={r.id}>{r.runCode} &middot; {r.title}</option>
						{/each}
					</select>
					{#if distB}
						<div class="space-y-1.5">
							<div
								class="flex h-2.5 w-full rounded-full overflow-hidden gap-px"
								style="background-color: rgba(255, 255, 255, 0.12);"
							>
								<div style="width: {distB.pref}%; background-color: var(--ds-seg-pref);" title="Preference {distB.pref}%"></div>
								<div style="width: {distB.gpa}%; background-color: var(--ds-seg-gpa);" title="GPA {distB.gpa}%"></div>
								<div style="width: {distB.stmt}%; background-color: var(--ds-seg-stmt);" title="Statement {distB.stmt}%"></div>
								<div style="width: {distB.eq}%; background-color: var(--ds-seg-eq);" title="Equity {distB.eq}%"></div>
							</div>
							<div class="flex items-center justify-between text-[12px] font-data text-white/85">
								<span>P {distB.pref}%</span>
								<span>G {distB.gpa}%</span>
								<span>S {distB.stmt}%</span>
								<span>E {distB.eq}%</span>
							</div>
						</div>
					{/if}
				</div>
			</div>
		</div>
	</div>

	{#if loading}
		<div class="app-surface-card rounded-2xl p-12 text-center space-y-3">
			<div
				class="inline-block w-6 h-6 rounded-full border-2 border-[var(--ds-border-hairline)] border-t-[var(--ds-accent-navy)] animate-spin"
			></div>
			<p class="text-[14.5px] text-[var(--ds-ink-secondary)]">Comparing saved runs…</p>
		</div>
	{:else if !diff || !diff.hasBaseline}
		<div class="app-surface-card rounded-2xl p-12 text-center">
			<p class="text-[15px] text-[var(--ds-ink-secondary)]">
				Select two saved runs above to compare student assignments.
			</p>
		</div>
	{:else}
		<!-- 4 Separate Minimal Delta KPI Cards -->
		<div class="grid grid-cols-2 lg:grid-cols-4 gap-3 sm:gap-4" aria-label="Comparison delta summary">
			<div class="app-surface-card rounded-2xl p-4 sm:p-5">
				<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Net Placed &Delta;</div>
				<div
					class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] {diff.placedDelta < 0
						? 'text-[var(--ds-status-critical)]'
						: 'text-[var(--ds-ink-primary)]'}"
				>
					{diff.placedDelta >= 0 ? `+${diff.placedDelta}` : diff.placedDelta}
				</div>
			</div>

			<div class="app-surface-card rounded-2xl p-4 sm:p-5">
				<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">1st Choice &Delta;</div>
				<div
					class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] {firstChoiceDeltaText.negative
						? 'text-[var(--ds-status-critical)]'
						: 'text-[var(--ds-ink-primary)]'}"
				>
					{firstChoiceDeltaText.text}
				</div>
			</div>

			<div class="app-surface-card rounded-2xl p-4 sm:p-5">
				<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Shifted Partner</div>
				<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
					{diff.shiftedCount}
				</div>
			</div>

			<div class="app-surface-card rounded-2xl p-4 sm:p-5">
				<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Gained / Lost</div>
				<div class="mt-2.5 text-[32px] sm:text-[34px] leading-none font-bold font-data tracking-[-0.025em] text-[var(--ds-ink-primary)]">
					+{diff.gainedCount} / &minus;{diff.lostCount}
				</div>
			</div>
		</div>

		<!-- Student Placement Diff Table Card -->
		<section class="app-surface-card rounded-2xl overflow-hidden">
			<div class="p-4 flex flex-col lg:flex-row lg:items-center justify-between gap-3 bg-[var(--ds-bg-subtle)] border-b border-[var(--ds-border-hairline)]">
				<div class="flex items-center gap-1 p-1 rounded-xl max-w-full overflow-x-auto no-scrollbar bg-[var(--ds-bg-hover)] border border-[var(--ds-border-hairline)]">
					{#each [
						['all', `All Changes (${diff.changes.length})`],
						['shifted', `Shifted (${diff.shiftedCount})`],
						['gained', `Gained Seat (${diff.gainedCount})`],
						['lost', `Lost Seat (${diff.lostCount})`]
					] as [key, label] (key)}
						<button
							type="button"
							onclick={() => (changeFilter = key as DiffChangeFilter)}
							class="h-10 px-3.5 rounded-lg text-[14px] font-semibold whitespace-nowrap shrink-0 cursor-pointer border {changeFilter === key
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
							id="diff-search"
							type="search"
							bind:value={diffSearch}
							placeholder="Search student or university…"
							class="app-input h-10 pl-9 pr-12 rounded-xl text-[14px] w-full sm:w-64 lg:w-72 placeholder:text-[var(--ds-ink-muted)]"
						/>
						<span class="hidden sm:inline-block absolute right-2.5 top-1/2 -translate-y-1/2 text-xs font-data px-1.5 py-0.5 rounded bg-[var(--ds-bg-subtle)] text-[var(--ds-ink-muted)] pointer-events-none">
							⌘K
						</span>
					</div>

					<button
						type="button"
						disabled={diff.changes.length === 0}
						onclick={() => onExportDiffCsv(diff, runAObj, runBObj)}
						class="uni-action-pill h-10 px-4 rounded-xl text-[14px] font-semibold cursor-pointer whitespace-nowrap disabled:opacity-45"
					>
						Export Diff CSV
					</button>
				</div>
			</div>

			<div class="overflow-auto max-h-[60vh] w-full">
				<table class="w-full text-left border-collapse">
					<thead>
						<tr class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">
							<th class="app-table-sticky-th py-4 px-5 font-medium">Student</th>
							<th class="app-table-sticky-th py-4 px-4 font-medium">Change</th>
							<th class="app-table-sticky-th py-4 px-4 font-medium">Previous Partner</th>
							<th class="app-table-sticky-th py-4 px-4 font-medium">New Partner</th>
							<th class="app-table-sticky-th py-4 px-5 text-right font-medium">Score &Delta;</th>
						</tr>
					</thead>
					<tbody>
						{#if displayedChanges.length === 0}
							<tr>
								<td colspan="5" class="py-14 text-center text-[15px] text-[var(--ds-ink-muted)]">
									No student placement changes match your filter.
								</td>
							</tr>
						{:else}
							{#each displayedChanges as c (`${c.studentEmail}-${c.changeType}`)}
								<tr class="app-row-transition border-b border-[var(--ds-border-hairline)] last:border-b-0 hover:bg-[var(--ds-bg-hover)]">
									<td class="py-[18px] px-5 align-middle">
										<div class="flex items-center gap-3 min-w-[220px]">
											<div
												class="w-10 h-10 rounded-xl flex items-center justify-center text-[13px] font-bold shrink-0 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)] text-[var(--ds-ink-primary)]"
												aria-hidden="true"
											>
												{studentInitials(c.studentName)}
											</div>
											<div class="min-w-0">
												<div class="font-semibold text-[15px] leading-snug truncate max-w-[240px] text-[var(--ds-ink-primary)]">
													{c.studentName}
												</div>
												<div class="text-[13px] font-data truncate max-w-[240px] text-[var(--ds-ink-muted)]">
													{c.studentEmail}
												</div>
											</div>
										</div>
									</td>
									<td class="py-[18px] px-4 align-middle whitespace-nowrap">
										<span class="app-frosted-pill text-[var(--ds-ink-primary)]">
											<span class="w-1.5 h-1.5 rounded-full shrink-0 {diffChangeDotClass(c.changeType)}"></span>
											<span>{diffChangeLabel(c.changeType)}</span>
										</span>
									</td>
									<td class="py-[18px] px-4 align-middle text-[14.5px] text-[var(--ds-ink-secondary)]">
										{c.fromUniName || 'Unplaced'}
									</td>
									<td class="py-[18px] px-4 align-middle text-[14.5px] font-semibold text-[var(--ds-ink-primary)]">
										{c.toUniName || 'Unplaced'}
									</td>
									<td
										class="py-[18px] px-5 align-middle text-right font-data font-bold text-[15px] whitespace-nowrap {c.scoreDelta < 0
											? 'text-[var(--ds-status-critical)]'
											: 'text-[var(--ds-ink-primary)]'}"
									>
										{c.scoreDelta >= 0 ? `+${c.scoreDelta.toFixed(3)}` : c.scoreDelta.toFixed(3)}
									</td>
								</tr>
							{/each}
						{/if}
					</tbody>
				</table>
			</div>

			{#if filteredChanges.length > displayedChanges.length}
				<div class="px-5 py-3 text-[13px] bg-[var(--ds-bg-subtle)] border-t border-[var(--ds-border-hairline)] text-[var(--ds-ink-muted)]">
					Showing first {displayedChanges.length} of {filteredChanges.length} changes. Export CSV for the full list.
				</div>
			{/if}
		</section>
	{/if}
</section>
