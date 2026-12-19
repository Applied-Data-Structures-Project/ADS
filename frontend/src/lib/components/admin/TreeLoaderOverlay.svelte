<script lang="ts">
	import { onDestroy } from 'svelte';

	interface Props {
		open: boolean;
		allowUnranked: boolean;
		onDone: () => void;
	}

	interface RootPoint {
		x: number;
		y: number;
	}

	interface GraphEdge {
		id: string;
		d: string;
		matched: boolean;
		contested: boolean;
		delayOffset: number;
	}

	interface GraphScene {
		uNodes: RootPoint[];
		fNodes: RootPoint[];
		sNodes: RootPoint[];
		vNodes: RootPoint[];
		trunks: { id: string; d: string; matched: boolean; delay: number }[];
		branches: GraphEdge[];
		uMatched: boolean[];
		vMatched: boolean[];
	}

	let { open, allowUnranked, onDone }: Props = $props();

	const BASE_Y = [42, 86, 130, 174, 218, 262];

	function smoothCurve(a: RootPoint, b: RootPoint): string {
		const dx = b.x - a.x;
		const c1x = Math.round(a.x + dx * 0.5);
		const c2x = Math.round(b.x - dx * 0.5);
		return `M ${a.x} ${a.y} C ${c1x} ${a.y}, ${c2x} ${b.y}, ${b.x} ${b.y}`;
	}

	function generateScene(unrankedEnabled: boolean): GraphScene {
		const perm = [0, 1, 2, 3, 4, 5];
		for (let pass = 0; pass < 2; pass++) {
			for (let i = 0; i < 5; i++) {
				if (Math.random() > 0.5) {
					[perm[i], perm[i + 1]] = [perm[i + 1], perm[i]];
				}
			}
		}

		const uNodes = BASE_Y.map((y) => ({ x: 56, y }));
		const vNodes = BASE_Y.map((y) => ({ x: 504, y }));
		const fNodes = BASE_Y.map((y, i) => ({
			x: 186 + Math.round((Math.random() - 0.5) * 14),
			y: Math.round(y * 0.78 + BASE_Y[perm[i]] * 0.22)
		}));
		const sNodes = BASE_Y.map((y, i) => ({
			x: 346 + Math.round((Math.random() - 0.5) * 14),
			y: Math.round(y * 0.32 + BASE_Y[perm[i]] * 0.68)
		}));

		const uMatched = BASE_Y.map((_, i) => i !== 4 || unrankedEnabled);
		const vMatched = Array(6).fill(false);

		const trunks = uNodes.map((u, i) => ({
			id: `tr-${i}`,
			d: smoothCurve(u, fNodes[i]),
			matched: uMatched[i],
			delay: i * 32
		}));

		const branches: GraphEdge[] = [];
		let seq = 0;
		for (let i = 0; i < 6; i++) {
			const vIdx = perm[i];
			const win = uMatched[i];
			if (win) vMatched[vIdx] = true;
			branches.push({
				id: `br-${seq++}`,
				d: smoothCurve(fNodes[i], sNodes[i]),
				matched: win,
				contested: !win || i % 2 === 1,
				delayOffset: 70 + i * 28
			});
			branches.push({
				id: `br-${seq++}`,
				d: smoothCurve(sNodes[i], vNodes[vIdx]),
				matched: win,
				contested: !win || i % 2 === 1,
				delayOffset: 95 + i * 28
			});
			const altS = i < 5 ? i + 1 : i - 1;
			branches.push({
				id: `br-${seq++}`,
				d: smoothCurve(fNodes[i], sNodes[altS]),
				matched: false,
				contested: i % 3 === 0,
				delayOffset: 110 + i * 25
			});
		}

		return { uNodes, fNodes, sNodes, vNodes, trunks, branches, uMatched, vMatched };
	}

	let scene = $state<GraphScene>(generateScene(true));
	let stage = $state<0 | 1 | 2 | 3 | 4>(0);
	let timers: ReturnType<typeof setTimeout>[] = [];

	function clearAllTimers() {
		for (const t of timers) clearTimeout(t);
		timers = [];
	}

	function dismiss() {
		clearAllTimers();
		onDone();
	}

	$effect(() => {
		if (!open) {
			clearAllTimers();
			stage = 0;
			return;
		}

		if (
			typeof window !== 'undefined' &&
			window.matchMedia &&
			window.matchMedia('(prefers-reduced-motion: reduce)').matches
		) {
			onDone();
			return;
		}

		clearAllTimers();
		scene = generateScene(allowUnranked);
		stage = 0;

		timers.push(setTimeout(() => (stage = 1), 30));
		timers.push(setTimeout(() => (stage = 2), 380));
		timers.push(setTimeout(() => (stage = 3), 680));
		timers.push(setTimeout(() => (stage = 4), 940));
		timers.push(
			setTimeout(() => {
				clearAllTimers();
				onDone();
			}, 1360)
		);

		return () => clearAllTimers();
	});

	onDestroy(clearAllTimers);

	function edgeStroke(matched: boolean, contested: boolean): string {
		if (stage === 4) return matched ? 'var(--ds-status-success)' : 'var(--ds-border-strong)';
		if (stage === 3 && contested) return 'var(--ds-accent-brass)';
		if (stage >= 2) return 'var(--ds-accent-navy)';
		return 'var(--ds-border-strong)';
	}

	function edgeWidth(matched: boolean, contested: boolean, baseWidth: number): number {
		if (stage === 4) return matched ? 2.8 : 1.1;
		if (stage === 3 && contested) return 2.3;
		if (stage >= 2) return 2.1;
		return baseWidth;
	}

	function edgeOpacity(matched: boolean): number {
		if (stage === 4) return matched ? 1 : 0.16;
		return 1;
	}
</script>

{#if open}
	<div
		role="dialog"
		aria-modal="true"
		aria-label="Running simulation"
		class="fixed inset-0 z-50 flex items-center justify-center p-4 bg-[var(--ds-backdrop)] backdrop-blur-[2px]"
	>
		<button
			type="button"
			onclick={dismiss}
			aria-label="Dismiss simulation animation"
			title="Click to dismiss"
			class="rounded-[14px] bg-[var(--ds-bg-floating)] border border-[var(--ds-border-strong)] p-5 sm:p-6 w-full max-w-xl cursor-pointer block"
			style="box-shadow: var(--ds-shadow-floating);"
		>
			<svg viewBox="0 0 560 300" class="w-full h-auto block select-none" aria-hidden="true">
				<line
					x1="186"
					y1="20"
					x2="186"
					y2="282"
					stroke="var(--ds-border-hairline)"
					stroke-dasharray="3 5"
				/>
				<line
					x1="346"
					y1="20"
					x2="346"
					y2="282"
					stroke="var(--ds-border-hairline)"
					stroke-dasharray="3 5"
				/>

				{#each scene.trunks as tr (tr.id)}
					<path
						class="tree-edge {stage >= 1 ? 'grown' : ''}"
						style="transition-delay: {stage === 1 ? tr.delay : 0}ms"
						stroke={edgeStroke(tr.matched, !tr.matched)}
						stroke-width={edgeWidth(tr.matched, !tr.matched, 2.1)}
						opacity={edgeOpacity(tr.matched)}
						d={tr.d}
					/>
				{/each}

				{#each scene.branches as br (br.id)}
					<path
						class="tree-edge {stage >= 1 ? 'grown' : ''}"
						style="transition-delay: {stage === 1 ? br.delayOffset : 0}ms"
						stroke={edgeStroke(br.matched, br.contested)}
						stroke-width={edgeWidth(br.matched, br.contested, 1.6)}
						opacity={edgeOpacity(br.matched)}
						d={br.d}
					/>
				{/each}

				{#each scene.fNodes as pt, i (`f-${i}`)}
					<circle
						cx={pt.x}
						cy={pt.y}
						r="3.8"
						class="tree-node"
						opacity={stage >= 1 ? (stage === 4 && !scene.uMatched[i] ? 0.35 : 1) : 0}
						fill={stage === 4
							? scene.uMatched[i]
								? 'var(--ds-status-success)'
								: 'var(--ds-border-strong)'
							: stage >= 2
								? 'var(--ds-accent-navy)'
								: 'var(--ds-border-strong)'}
					/>
				{/each}

				{#each scene.sNodes as pt, i (`s-${i}`)}
					<circle
						cx={pt.x}
						cy={pt.y}
						r="3.5"
						class="tree-node"
						opacity={stage >= 1 ? (stage === 4 && !scene.uMatched[i] ? 0.35 : 1) : 0}
						fill={stage === 4
							? scene.uMatched[i]
								? 'var(--ds-status-success)'
								: 'var(--ds-border-strong)'
							: stage >= 2
								? 'var(--ds-accent-navy)'
								: 'var(--ds-border-strong)'}
					/>
				{/each}

				{#each scene.uNodes as pt, i (`u-${i}`)}
					<circle
						cx={pt.x}
						cy={pt.y}
						r="7.5"
						class="tree-node"
						opacity={stage >= 1 ? 1 : 0}
						fill="var(--ds-bg-surface)"
						stroke={stage === 4
							? scene.uMatched[i]
								? 'var(--ds-status-success)'
								: 'var(--ds-status-warning)'
							: stage >= 2
								? 'var(--ds-accent-navy)'
								: 'var(--ds-border-strong)'}
						stroke-width="2.4"
					/>
				{/each}

				{#each scene.vNodes as pt, i (`v-${i}`)}
					<circle
						cx={pt.x}
						cy={pt.y}
						r="7.5"
						class="tree-node"
						opacity={stage >= 1 ? 1 : 0}
						fill="var(--ds-bg-surface)"
						stroke={stage === 4
							? scene.vMatched[i]
								? 'var(--ds-status-success)'
								: 'var(--ds-border-strong)'
							: stage >= 2
								? 'var(--ds-accent-navy)'
								: 'var(--ds-border-strong)'}
						stroke-width="2.4"
					/>
				{/each}
			</svg>
		</button>
	</div>
{/if}
