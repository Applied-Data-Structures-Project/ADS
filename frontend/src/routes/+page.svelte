<script lang="ts">
	import { onMount } from 'svelte';
	import { goto } from '$app/navigation';
	import { auth } from '#lib/auth/store.svelte.ts';
	import { roleHome } from '#lib/auth/roles.ts';

	onMount(async () => {
		await auth.init();
		if (auth.signedIn) {
			await goto(roleHome(auth.role), { replace: true });
		} else {
			await goto('/login', { replace: true });
		}
	});
</script>

<svelte:head>
	<title>AUC Exchange Matcher</title>
</svelte:head>

<main class="min-h-screen bg-canvas flex items-center justify-center p-6">
	<div class="flex items-center gap-3 text-sm text-ink-secondary">
		<div class="w-4 h-4 rounded-full border-2 border-navy border-t-transparent animate-spin"></div>
		<span>Loading AUC Exchange Matcher…</span>
	</div>
</main>
