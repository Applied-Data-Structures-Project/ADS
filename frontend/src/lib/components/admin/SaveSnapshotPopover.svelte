<script lang="ts">
	interface Props {
		title: string;
		saving: boolean;
		disabled: boolean;
		onSave: () => Promise<void> | void;
	}

	let { title = $bindable(), saving, disabled, onSave }: Props = $props();

	let open = $state(false);
	let inputEl = $state<HTMLInputElement | null>(null);

	function toggle() {
		open = !open;
		if (open) {
			queueMicrotask(() => inputEl?.focus());
		}
	}

	async function handleSubmit(e: Event) {
		e.preventDefault();
		await onSave();
		open = false;
	}

	function handleKeydown(e: KeyboardEvent) {
		if (e.key === 'Escape' && open) {
			open = false;
		}
	}
</script>

<svelte:window onkeydown={handleKeydown} />

<div class="relative shrink-0">
	<button
		type="button"
		onclick={toggle}
		{disabled}
		aria-expanded={open}
		class="focus-ring h-10 px-3.5 rounded-[8px] border border-[var(--ds-border-strong)] bg-[var(--ds-bg-surface)] hover:bg-[var(--ds-bg-subtle)] text-[13.5px] font-medium text-[var(--ds-ink-primary)] inline-flex items-center whitespace-nowrap cursor-pointer disabled:opacity-45"
	>
		{saving ? 'Saving…' : 'Save Snapshot…'}
	</button>

	{#if open}
		<button
			type="button"
			aria-label="Close save snapshot popover"
			onclick={() => (open = false)}
			class="fixed inset-0 z-40 cursor-default bg-transparent border-0"
		></button>
		<div
			role="dialog"
			aria-label="Save Policy Snapshot"
			class="absolute right-0 mt-2 w-80 rounded-[12px] bg-[var(--ds-bg-floating)] border border-[var(--ds-border-strong)] p-4 z-50"
			style="box-shadow: var(--ds-shadow-floating);"
		>
			<form onsubmit={handleSubmit} class="space-y-3.5">
				<div class="space-y-1.5">
					<label for="snapshot-title-input" class="block text-[13px] font-medium text-[var(--ds-ink-secondary)]">
						Snapshot Title
					</label>
					<input
						bind:this={inputEl}
						id="snapshot-title-input"
						type="text"
						bind:value={title}
						placeholder="e.g. Fall 2027 Balanced Policy"
						class="focus-ring w-full h-10 px-3 rounded-[8px] border border-[var(--ds-border-strong)] bg-[var(--ds-bg-surface)] text-sm text-[var(--ds-ink-primary)] placeholder:text-[var(--ds-ink-muted)]"
					/>
				</div>
				<div class="flex items-center justify-end gap-2">
					<button
						type="button"
						onclick={() => (open = false)}
						class="focus-ring h-9 px-3 rounded-[6px] text-[13px] font-medium text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)] cursor-pointer"
					>
						Cancel
					</button>
					<button
						type="submit"
						disabled={saving}
						class="focus-ring h-9 px-3.5 rounded-[6px] bg-[var(--ds-accent-navy)] hover:bg-[var(--ds-accent-navy-hover)] text-[var(--ds-accent-navy-ink)] text-[13px] font-semibold cursor-pointer disabled:opacity-50"
					>
						{saving ? 'Saving…' : 'Save Snapshot'}
					</button>
				</div>
			</form>
		</div>
	{/if}
</div>
