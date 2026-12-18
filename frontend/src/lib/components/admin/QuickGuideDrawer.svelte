<script lang="ts">
	interface Props {
		open: boolean;
		onClose: () => void;
		onTryEquity: () => void;
		onToggleLayout: () => void;
		onOpenUnplaced: () => void;
	}

	let { open, onClose, onTryEquity, onToggleLayout, onOpenUnplaced }: Props = $props();

	function handleKeydown(e: KeyboardEvent) {
		if (e.key === 'Escape' && open) {
			onClose();
		}
	}
</script>

<svelte:window onkeydown={handleKeydown} />

{#if open}
	<aside
		aria-label="Coordinator Quick Guide"
		class="fixed bottom-18 md:bottom-4 right-4 z-40 w-[356px] max-w-[calc(100vw-2rem)] rounded-[12px] bg-[var(--ds-bg-floating)] border border-[var(--ds-border-strong)] overflow-hidden"
		style="box-shadow: var(--ds-shadow-floating);"
	>
		<div class="px-4 py-3.5 border-b border-[var(--ds-border-hairline)] flex items-center justify-between gap-2">
			<div class="min-w-0">
				<div class="text-sm font-semibold text-[var(--ds-ink-primary)]">Coordinator Quick Guide</div>
				<div class="text-[13px] text-[var(--ds-ink-muted)]">Explore common matching workflows</div>
			</div>
			<button
				type="button"
				aria-label="Dismiss guide"
				onclick={onClose}
				class="focus-ring h-8 w-8 rounded-[6px] text-[var(--ds-ink-muted)] hover:text-[var(--ds-ink-primary)] hover:bg-[var(--ds-bg-hover)] flex items-center justify-center cursor-pointer shrink-0"
			>
				<svg class="w-4 h-4" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">
					<path d="M18 6L6 18M6 6l12 12" stroke-linecap="round" />
				</svg>
			</button>
		</div>

		<div class="divide-y divide-[var(--ds-border-hairline)]">
			<button
				type="button"
				onclick={onTryEquity}
				class="focus-ring w-full px-4 py-3.5 text-left hover:bg-[var(--ds-bg-hover)] flex items-center justify-between gap-2 cursor-pointer"
			>
				<div class="min-w-0">
					<div class="text-sm font-medium text-[var(--ds-ink-primary)]">Test First-Time Equity policy</div>
					<div class="text-[13px] text-[var(--ds-ink-muted)]">Applies equity preset &amp; runs live simulation</div>
				</div>
				<svg class="w-4 h-4 text-[var(--ds-accent-navy)] shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
					<polyline points="9 18 15 12 9 6" />
				</svg>
			</button>

			<button
				type="button"
				onclick={onToggleLayout}
				class="focus-ring w-full px-4 py-3.5 text-left hover:bg-[var(--ds-bg-hover)] flex items-center justify-between gap-2 cursor-pointer"
			>
				<div class="min-w-0">
					<div class="text-sm font-medium text-[var(--ds-ink-primary)]">Compare By University vs Roster</div>
					<div class="text-[13px] text-[var(--ds-ink-muted)]">Switch views and expand any student score bar</div>
				</div>
				<svg class="w-4 h-4 text-[var(--ds-accent-navy)] shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
					<polyline points="9 18 15 12 9 6" />
				</svg>
			</button>

			<button
				type="button"
				onclick={onOpenUnplaced}
				class="focus-ring w-full px-4 py-3.5 text-left hover:bg-[var(--ds-bg-hover)] flex items-center justify-between gap-2 cursor-pointer"
			>
				<div class="min-w-0">
					<div class="text-sm font-medium text-[var(--ds-ink-primary)]">Diagnose unplaced bottlenecks</div>
					<div class="text-[13px] text-[var(--ds-ink-muted)]">Inspect cutoff gaps &amp; test unranked fallback</div>
				</div>
				<svg class="w-4 h-4 text-[var(--ds-accent-navy)] shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
					<polyline points="9 18 15 12 9 6" />
				</svg>
			</button>
		</div>
	</aside>
{/if}
