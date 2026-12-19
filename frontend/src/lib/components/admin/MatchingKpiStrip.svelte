<script lang="ts">
	import type { AdminSimulationResult } from '#lib/admin/types.ts';

	interface Props {
		simulation: AdminSimulationResult;
		finalizedCount?: number;
	}

	let { simulation, finalizedCount }: Props = $props();

	const lockedTotal = $derived(finalizedCount ?? simulation.finalizedCount ?? 0);
</script>

<section
	class="rounded-[12px] border border-[var(--ds-border-hairline)] bg-[var(--ds-bg-surface)] grid grid-cols-2 lg:grid-cols-4 divide-y lg:divide-y-0 lg:divide-x divide-[var(--ds-border-hairline)]"
	aria-label="Summary Metrics"
>
	<div class="px-5 py-4 min-w-0">
		<div class="text-[13px] font-medium text-[var(--ds-ink-muted)]">Placed Students</div>
		<div class="mt-1.5 flex items-baseline gap-2 flex-wrap">
			<span class="font-display text-[32px] sm:text-[34px] leading-none font-semibold tracking-[-0.03em] tnum text-[var(--ds-ink-primary)]">
				{simulation.placed}
			</span>
			<span class="font-data text-sm text-[var(--ds-ink-muted)]">/ {simulation.eligibleCount}</span>
		</div>
		{#if lockedTotal > 0}
			<div class="mt-1.5 font-data text-xs text-[var(--ds-ink-muted)]">
				<span class="text-[var(--ds-status-success)] font-medium">{lockedTotal} finalized</span>
				· {Math.max(0, simulation.placed - lockedTotal)} simulated
			</div>
		{/if}
	</div>

	<div class="px-5 py-4 min-w-0 border-l border-[var(--ds-border-hairline)] lg:border-l-0">
		<div class="text-[13px] font-medium text-[var(--ds-ink-muted)]">1st Choice Rate</div>
		<div class="mt-1.5 flex items-baseline gap-2">
			<span class="font-display text-[32px] sm:text-[34px] leading-none font-semibold tracking-[-0.03em] tnum text-[var(--ds-ink-primary)]">
				{simulation.firstChoicePct.toFixed(1)}%
			</span>
		</div>
	</div>

	<div class="px-5 py-4 min-w-0">
		<div class="text-[13px] font-medium text-[var(--ds-ink-muted)]">Avg Fit Score</div>
		<div class="mt-1.5 flex items-baseline gap-2">
			<span class="font-display text-[32px] sm:text-[34px] leading-none font-semibold tracking-[-0.03em] tnum text-[var(--ds-ink-primary)]">
				{simulation.avgWeight.toFixed(3)}
			</span>
		</div>
	</div>

	<div class="px-5 py-4 min-w-0 border-l border-[var(--ds-border-hairline)] lg:border-l-0">
		<div class="text-[13px] font-medium text-[var(--ds-ink-muted)]">Unplaced</div>
		<div class="mt-1.5 flex items-baseline gap-2">
			<span class="font-display text-[32px] sm:text-[34px] leading-none font-semibold tracking-[-0.03em] tnum text-[var(--ds-status-critical)]">
				{simulation.unplacedCount}
			</span>
		</div>
	</div>
</section>
