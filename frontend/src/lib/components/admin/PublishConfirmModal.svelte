<script lang="ts">
	import type { AdminSimulationResult } from '#lib/admin/types.ts';

	interface Props {
		open: boolean;
		publishing: boolean;
		cycle: string;
		simulation: AdminSimulationResult | null;
		loadedRunCode: string | null;
		onConfirm: () => void;
		onClose: () => void;
	}

	let { open, publishing, cycle, simulation, loadedRunCode, onConfirm, onClose }: Props = $props();

	function handleKeydown(e: KeyboardEvent) {
		if (e.key === 'Escape' && open) {
			onClose();
		}
	}
</script>

<svelte:window onkeydown={handleKeydown} />

{#if open}
	<div class="fixed inset-0 z-50 flex items-center justify-center p-4">
		<button
			type="button"
			aria-label="Close publish review"
			onclick={onClose}
			class="fixed inset-0 bg-[var(--ds-backdrop)] border-0 cursor-default"
		></button>
		<div
			role="dialog"
			aria-modal="true"
			aria-labelledby="publish-modal-title"
			class="relative w-full max-w-md rounded-[12px] bg-[var(--ds-bg-floating)] border border-[var(--ds-border-strong)] overflow-hidden z-10"
			style="box-shadow: var(--ds-shadow-floating);"
		>
			<div class="px-5 py-4 border-b border-[var(--ds-border-hairline)] flex items-center justify-between gap-3">
				<h2 id="publish-modal-title" class="font-display text-xl font-semibold text-[var(--ds-ink-primary)]">
					Review Before Publishing
				</h2>
				<button
					type="button"
					aria-label="Close publish review"
					onclick={onClose}
					class="focus-ring h-8 w-8 rounded-[8px] border border-[var(--ds-border-hairline)] hover:border-[var(--ds-border-strong)] flex items-center justify-center text-[var(--ds-ink-secondary)] cursor-pointer"
				>
					<svg class="w-4 h-4" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">
						<path d="M18 6L6 18M6 6l12 12" stroke-linecap="round" />
					</svg>
				</button>
			</div>

			<div class="p-5 space-y-4 text-sm text-[var(--ds-ink-secondary)]">
				<p class="leading-relaxed">
					Publishing locks seat offers for
					<strong class="text-[var(--ds-ink-primary)]">{cycle}</strong>
					{loadedRunCode ? ` (${loadedRunCode})` : ''} and notifies matched students.
				</p>

				{#if simulation}
					<div class="divide-y divide-[var(--ds-border-hairline)] border-t border-b border-[var(--ds-border-hairline)] text-[13.5px]">
						<div class="py-2.5 flex justify-between gap-2">
							<span>Matched placements</span>
							<strong class="font-data text-[var(--ds-ink-primary)]">
								{simulation.placed} / {simulation.eligibleCount}
							</strong>
						</div>
						<div class="py-2.5 flex justify-between gap-2">
							<span>1st choice placement rate</span>
							<strong class="font-data text-[var(--ds-ink-primary)]">
								{simulation.firstChoicePct.toFixed(1)}%
							</strong>
						</div>
						<div class="py-2.5 flex justify-between gap-2">
							<span>Unplaced applicants</span>
							<strong class="font-data text-[var(--ds-status-critical)]">
								{simulation.unplacedCount}
							</strong>
						</div>
					</div>
				{/if}
			</div>

			<div class="px-5 py-3.5 border-t border-[var(--ds-border-hairline)] flex items-center justify-end gap-2 bg-[var(--ds-bg-sidebar)]">
				<button
					type="button"
					onclick={onClose}
					class="focus-ring h-9 px-3.5 rounded-[8px] border border-[var(--ds-border-hairline)] text-[13px] font-medium text-[var(--ds-ink-primary)] cursor-pointer"
				>
					Cancel
				</button>
				<button
					type="button"
					disabled={publishing}
					onclick={onConfirm}
					class="focus-ring h-9 px-4 rounded-[8px] bg-[var(--ds-accent-navy)] hover:bg-[var(--ds-accent-navy-hover)] text-[var(--ds-accent-navy-ink)] text-[13px] font-semibold cursor-pointer disabled:opacity-50"
				>
					{publishing ? 'Publishing…' : 'Publish Offers'}
				</button>
			</div>
		</div>
	</div>
{/if}
