<script lang="ts">
	import {
		ALLOCATION_OBJECTIVES,
		computeNormalizedShares,
		detectActivePreset,
		POLICY_PRESETS,
		type PolicyPreset
	} from '#lib/admin/matchingScoring.ts';
	import { DEFAULT_WEIGHT_CONFIG, type WeightConfig } from '#lib/admin/types.ts';

	interface Props {
		weights: WeightConfig;
		shortlistLimit: number;
		onResetDefaults: () => void;
	}

	let {
		weights = $bindable(),
		shortlistLimit = $bindable(),
		onResetDefaults
	}: Props = $props();

	const activePreset = $derived(detectActivePreset(weights));
	const shares = $derived(computeNormalizedShares(weights));
	const activeObjective = $derived(
		ALLOCATION_OBJECTIVES.find((o) => o.value === weights.mode) ?? ALLOCATION_OBJECTIVES[0]
	);

	const isDefault = $derived(
		activePreset === 'balanced' &&
			weights.allowUnranked === DEFAULT_WEIGHT_CONFIG.allowUnranked &&
			weights.mode === DEFAULT_WEIGHT_CONFIG.mode
	);

	const activePresetLabel = $derived(
		activePreset === 'custom'
			? 'Custom'
			: (POLICY_PRESETS.find((p) => p.key === activePreset)?.name ?? 'Balanced')
	);

	function applyPreset(p: PolicyPreset) {
		weights = {
			...weights,
			pref: p.pref,
			gpa: p.gpa,
			llm: p.llm,
			equity: p.equity
		};
	}
</script>

<section
	class="rounded-[12px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] overflow-hidden"
	aria-label="Policy and Preferences"
>
	<div class="px-5 py-3.5 border-b border-[var(--ds-border-hairline)] flex flex-wrap items-center justify-between gap-3">
		<div class="flex items-center gap-2.5 min-w-0">
			<h2 class="text-base font-semibold text-[var(--ds-ink-primary)]">Policy &amp; Preferences</h2>
			<span class="flag-chip border border-[var(--ds-border-hairline)] text-[var(--ds-ink-secondary)]">
				{activePresetLabel}
			</span>
		</div>

		<div class="flex items-center gap-1.5 flex-wrap">
			<span class="text-[13px] text-[var(--ds-ink-muted)] mr-1 hidden sm:inline">Presets:</span>
			{#each POLICY_PRESETS as preset (preset.key)}
				{@const active = activePreset === preset.key}
				<button
					type="button"
					onclick={() => applyPreset(preset)}
					class="focus-ring h-8 px-3 rounded-[7px] border text-[13px] cursor-pointer {active
						? 'border-[var(--ds-border-strong)] bg-[var(--ds-bg-subtle)] font-semibold text-[var(--ds-ink-primary)]'
						: 'border-[var(--ds-border-hairline)] hover:border-[var(--ds-border-strong)] font-medium text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)]'}"
				>
					{preset.name}
				</button>
			{/each}
			{#if !isDefault}
				<button
					type="button"
					onclick={onResetDefaults}
					class="focus-ring h-8 px-2.5 text-[13px] font-medium text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] underline cursor-pointer"
				>
					Reset
				</button>
			{/if}
		</div>
	</div>

	<div class="p-5 space-y-5">
		<!-- Row 1: Objective + Unranked Fallback (+ Shortlist Limit when in shortlist mode) -->
		<div class="grid grid-cols-1 lg:grid-cols-12 gap-5 items-start">
			<div class="{weights.mode === 'shortlists' ? 'lg:col-span-5' : 'lg:col-span-6'} space-y-1.5 min-w-0">
				<label for="algo-mode" class="block text-[13px] font-medium text-[var(--ds-ink-secondary)]">
					Allocation Objective
				</label>
				<select
					id="algo-mode"
					bind:value={weights.mode}
					class="auc-select focus-ring w-full h-10 px-3 rounded-[8px] border text-sm font-medium cursor-pointer"
				>
					{#each ALLOCATION_OBJECTIVES as obj (obj.value)}
						<option value={obj.value}>{obj.label}</option>
					{/each}
				</select>
				<p class="text-[13px] text-[var(--ds-ink-muted)] leading-snug">
					{activeObjective.description}
				</p>
			</div>

			<div class="{weights.mode === 'shortlists' ? 'lg:col-span-4' : 'lg:col-span-6'} flex items-start lg:pt-6 min-w-0">
				<label class="flex items-start gap-2.5 cursor-pointer select-none min-h-[44px] sm:min-h-0">
					<input
						bind:checked={weights.allowUnranked}
						type="checkbox"
						class="mt-0.5 w-4 h-4 rounded border-[var(--ds-border-strong)] accent-[var(--ds-accent-navy)] cursor-pointer"
					/>
					<span class="text-[13px] leading-snug">
						<span class="font-medium text-[var(--ds-ink-primary)] block">
							Allow unranked fallback placement
						</span>
						<span class="text-[var(--ds-ink-muted)]">
							If all 3 ranked choices are full, place eligible students into open seats at 0.10 preference factor.
						</span>
					</span>
				</label>
			</div>

			{#if weights.mode === 'shortlists'}
				<div class="lg:col-span-3 space-y-1.5 min-w-0">
					<label for="shortlist-limit-select" class="block text-[13px] font-medium text-[var(--ds-ink-secondary)]">
						Shortlist Limit per Partner
					</label>
					<select
						id="shortlist-limit-select"
						bind:value={shortlistLimit}
						class="auc-select focus-ring w-full h-10 px-3 rounded-[8px] border text-[13px] font-medium cursor-pointer"
					>
						<option value={5}>Top 5 candidates</option>
						<option value={10}>Top 10 candidates</option>
						<option value={25}>Top 25 candidates</option>
						<option value={0}>All eligible candidates</option>
					</select>
				</div>
			{/if}
		</div>

		<!-- Row 2: Wide Horizontal Multicolored Scoring Distribution Bar -->
		<div class="pt-4 border-t border-[var(--ds-border-hairline)] space-y-2.5">
			<div class="flex flex-wrap items-center justify-between gap-2">
				<span class="text-[13.5px] font-semibold text-[var(--ds-ink-primary)]">
					Scoring Distribution
				</span>
				<div class="flex flex-wrap items-center gap-4 font-data text-[13px] text-[var(--ds-ink-secondary)]">
					<span class="inline-flex items-center gap-1.5">
						<span class="w-2.5 h-2.5 rounded-[2px] bg-[var(--ds-seg-pref)]"></span>
						Choice {shares.prefPct}%
					</span>
					<span class="inline-flex items-center gap-1.5">
						<span class="w-2.5 h-2.5 rounded-[2px] bg-[var(--ds-seg-gpa)]"></span>
						GPA {shares.gpaPct}%
					</span>
					<span class="inline-flex items-center gap-1.5">
						<span class="w-2.5 h-2.5 rounded-[2px] bg-[var(--ds-seg-stmt)]"></span>
						Statement {shares.stmtPct}%
					</span>
					<span class="inline-flex items-center gap-1.5">
						<span class="w-2.5 h-2.5 rounded-[2px] bg-[var(--ds-seg-eq)]"></span>
						First-Time {shares.equityPct}%
					</span>
				</div>
			</div>
			<div
				class="h-3 w-full rounded-[5px] overflow-hidden flex gap-0.5 bg-[var(--ds-bg-subtle)]"
				role="img"
				aria-label="Scoring distribution shares"
			>
				<div class="h-full bg-[var(--ds-seg-pref)] transition-[width] duration-150" style="width: {shares.prefPct}%"></div>
				<div class="h-full bg-[var(--ds-seg-gpa)] transition-[width] duration-150" style="width: {shares.gpaPct}%"></div>
				<div class="h-full bg-[var(--ds-seg-stmt)] transition-[width] duration-150" style="width: {shares.stmtPct}%"></div>
				<div class="h-full bg-[var(--ds-seg-eq)] transition-[width] duration-150" style="width: {shares.equityPct}%"></div>
			</div>
		</div>

		<!-- Row 3: 4 Horizontal Side-by-Side Sliders -->
		<div class="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-5 pt-1">
			<div class="space-y-1">
				<div class="flex items-center justify-between text-[13.5px]">
					<label for="slider-pref" class="font-medium text-[var(--ds-ink-primary)] flex items-center gap-1.5">
						<span class="w-2.5 h-2.5 rounded-[2px] bg-[var(--ds-seg-pref)]"></span>
						<span>Student Choice</span>
					</label>
					<span class="font-data text-[13px] text-[var(--ds-ink-secondary)]">{weights.pref.toFixed(2)} ({shares.prefPct}%)</span>
				</div>
				<input id="slider-pref" bind:value={weights.pref} type="range" min="0" max="1" step="0.05" class="auc-range w-full" />
			</div>

			<div class="space-y-1">
				<div class="flex items-center justify-between text-[13.5px]">
					<label for="slider-gpa" class="font-medium text-[var(--ds-ink-primary)] flex items-center gap-1.5">
						<span class="w-2.5 h-2.5 rounded-[2px] bg-[var(--ds-seg-gpa)]"></span>
						<span>Academic GPA</span>
					</label>
					<span class="font-data text-[13px] text-[var(--ds-ink-secondary)]">{weights.gpa.toFixed(2)} ({shares.gpaPct}%)</span>
				</div>
				<input id="slider-gpa" bind:value={weights.gpa} type="range" min="0" max="1" step="0.05" class="auc-range w-full" />
			</div>

			<div class="space-y-1">
				<div class="flex items-center justify-between text-[13.5px]">
					<label for="slider-stmt" class="font-medium text-[var(--ds-ink-primary)] flex items-center gap-1.5">
						<span class="w-2.5 h-2.5 rounded-[2px] bg-[var(--ds-seg-stmt)]"></span>
						<span>Statement Rating</span>
					</label>
					<span class="font-data text-[13px] text-[var(--ds-ink-secondary)]">{weights.llm.toFixed(2)} ({shares.stmtPct}%)</span>
				</div>
				<input id="slider-stmt" bind:value={weights.llm} type="range" min="0" max="1" step="0.05" class="auc-range w-full" />
			</div>

			<div class="space-y-1">
				<div class="flex items-center justify-between text-[13.5px]">
					<label for="slider-eq" class="font-medium text-[var(--ds-ink-primary)] flex items-center gap-1.5">
						<span class="w-2.5 h-2.5 rounded-[2px] bg-[var(--ds-seg-eq)]"></span>
						<span>First-Time Equity</span>
					</label>
					<span class="font-data text-[13px] text-[var(--ds-ink-secondary)]">{weights.equity.toFixed(2)} ({shares.equityPct}%)</span>
				</div>
				<input id="slider-eq" bind:value={weights.equity} type="range" min="0" max="1" step="0.05" class="auc-range w-full" />
			</div>
		</div>
	</div>
</section>
