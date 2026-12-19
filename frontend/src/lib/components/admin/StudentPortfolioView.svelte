<script lang="ts">
	import {
		REQUIRED_DOC_ITEMS,
		buildEligibilityChecks,
		buildFacultyRecommendations,
		clampStatementScore,
		countWords,
		statusDotClass,
		studentInitials
	} from '#lib/admin/applications.ts';
	import type {
		AdminApplicationDetail,
		AdminFinalizedPlacement,
		AdminPartnerSummary,
		AuditStatus
	} from '#lib/admin/types.ts';

	interface Props {
		student: AdminApplicationDetail;
		partners: AdminPartnerSummary[];
		saving: boolean;
		queueIndex: number;
		queueTotal: number;
		hasPrev: boolean;
		hasNext: boolean;
		onBack: () => void;
		onPrev: () => void;
		onNext: () => void;
		onOpenPartner: (slug: string) => void;
		onPreviewDoc?: (label: string) => void;
		onSaveReview: (
			email: string,
			payload: {
				status?: AuditStatus;
				goodStanding?: boolean | null;
				statementRating?: number | null;
				notes?: string;
			}
		) => Promise<void> | void;
		finalizedPlacement?: AdminFinalizedPlacement | null;
		finalizing?: boolean;
		onUnfinalizePlacement?: (email: string) => void;
	}

	let {
		student,
		partners,
		saving,
		queueIndex,
		queueTotal,
		hasPrev,
		hasNext,
		onBack,
		onPrev,
		onNext,
		onOpenPartner,
		onPreviewDoc,
		onSaveReview,
		finalizedPlacement = null,
		finalizing = false,
		onUnfinalizePlacement
	}: Props = $props();

	const SCORE_PRESETS = [6.0, 7.5, 8.5, 9.5] as const;

	let activeTab = $state<'overview' | 'statement' | 'documents' | 'personal'>('overview');
	let lastEmail = $state('');

	let hasRatingDraft = $state(false);
	let ratingDraft = $state(7.5);
	let goodStandingDraft = $state<'unchecked' | 'good' | 'hold'>('unchecked');
	let notesDraft = $state('');

	$effect.pre(() => {
		const isNewStudent = student.email !== lastEmail;
		if (isNewStudent) {
			lastEmail = student.email;
			activeTab = 'overview';
		}
		hasRatingDraft = student.hasStatementRating && student.statementRating !== null;
		const initialScore =
			student.hasStatementRating && student.statementRating !== null
				? clampStatementScore(student.statementRating)
				: 7.5;
		ratingDraft = initialScore;
		goodStandingDraft =
			student.goodStanding === true
				? 'good'
				: student.goodStanding === false
					? 'hold'
					: 'unchecked';
		notesDraft = student.adminNotes ?? '';
	});

	const uploadedCount = $derived(
		REQUIRED_DOC_ITEMS.filter((doc) => student.uploadedDocs.includes(doc.key)).length
	);

	const tabs = $derived([
		{ id: 'overview' as const, label: 'Overview & academics' },
		{ id: 'statement' as const, label: 'Statement & questionnaire' },
		{ id: 'documents' as const, label: `Documents & letters (${uploadedCount}/4)` },
		{ id: 'personal' as const, label: 'Personal & guardian info' }
	]);

	const partnerBySlug = $derived.by(() => {
		const map = new Map<string, AdminPartnerSummary>();
		for (const p of partners) {
			map.set(p.slug, p);
		}
		return map;
	});

	const eligibilityChecks = $derived(buildEligibilityChecks(student));
	const recommendations = $derived(buildFacultyRecommendations(student));

	const essayEntries = $derived([
		{ title: 'Academic goals statement', text: student.qGoals },
		{ title: 'Cultural adaptability', text: student.qAdaptability },
		{ title: 'Academic preparedness', text: student.qPreparedness },
		{ title: 'Finance plan', text: student.qFinance },
		{ title: 'Teamwork & collaboration', text: student.qTeamwork },
		{ title: 'Personal reflection', text: student.qReflection }
	]);

	const preferences = $derived(
		[0, 1, 2].map((idx) => {
			const slug = student.prefSlugs[idx] ?? '';
			const name = student.prefNames[idx] ?? '';
			const partner = slug ? partnerBySlug.get(slug) : undefined;
			const location = partner
				? [partner.city, partner.country].filter(Boolean).join(', ')
				: '';
			const seats = partner ? partner.seats : null;
			return {
				rank: idx + 1,
				slug,
				name: name || partner?.officialName || 'Not specified',
				location,
				seats
			};
		})
	);

	const goodStandingLabel = $derived(
		student.goodStanding === true
			? 'Good Standing'
			: student.goodStanding === false
				? 'Hold'
				: 'Unchecked'
	);

	const heroMetaLine = $derived(
		[
			`#${student.aucId}`,
			student.email,
			student.nationality,
			student.expectedGraduation ? `Class of ${student.expectedGraduation}` : ''
		]
			.filter(Boolean)
			.join(' · ')
	);

	const applicantFields = $derived([
		['Full name', student.name],
		['AUC ID', `#${student.aucId}`],
		['Email', student.email],
		['Phone', student.phone || '—'],
		['Date of birth', student.dateOfBirth || '—'],
		['Gender', student.gender || '—'],
		['Primary nationality', student.nationality || '—'],
		['Second nationality', student.secondNationality || '—'],
		['Expected graduation', student.expectedGraduation || '—'],
		['Travel experience', student.travelExperience || '—'],
		['Submitted at', student.submittedAt || 'Draft (not submitted)'],
		['Last updated', student.updatedAt || '—']
	]);

	function handleSliderInput(e: Event) {
		ratingDraft = clampStatementScore(Number((e.currentTarget as HTMLInputElement).value));
	}

	function applyPreset(score: number) {
		hasRatingDraft = true;
		ratingDraft = score;
	}

	function buildPayload(status?: AuditStatus) {
		const goodStanding =
			goodStandingDraft === 'good'
				? true
				: goodStandingDraft === 'hold'
					? false
					: null;
		const statementRating = hasRatingDraft ? clampStatementScore(ratingDraft) : null;
		return {
			...(status ? { status } : {}),
			goodStanding,
			statementRating,
			notes: notesDraft
		};
	}

	async function submitUpdate(status?: AuditStatus) {
		await onSaveReview(student.email, buildPayload(status));
	}

	function checkDotClass(state: 'pass' | 'warn' | 'fail' | 'neutral'): string {
		switch (state) {
			case 'pass':
				return 'app-status-dot-verified';
			case 'warn':
				return 'app-status-dot-review';
			case 'fail':
				return 'app-status-dot-ineligible';
			default:
				return 'app-status-dot-draft';
		}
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
	<!-- Top Back Link & Queue Stepper -->
	<div class="flex flex-wrap items-center justify-between gap-3">
		<button
			type="button"
			onclick={onBack}
			class="inline-flex items-center gap-2 text-[14.5px] font-semibold hover:underline cursor-pointer text-[var(--ds-accent-navy)]"
		>
			<span>&larr;</span>
			<span>Back to Student Applications</span>
		</button>

		<div class="flex items-center gap-2">
			<button
				type="button"
				disabled={!hasPrev}
				onclick={onPrev}
				class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold cursor-pointer disabled:opacity-40 disabled:cursor-not-allowed"
			>
				&larr; Prev
			</button>
			<span class="app-meta-pill font-data text-[13.5px]">
				{#if queueTotal > 0 && queueIndex >= 0}
					Student {queueIndex + 1} of {queueTotal}
				{:else}
					Direct view
				{/if}
			</span>
			<button
				type="button"
				disabled={!hasNext}
				onclick={onNext}
				class="uni-action-pill h-9 px-3.5 rounded-xl text-[13.5px] font-semibold cursor-pointer disabled:opacity-40 disabled:cursor-not-allowed"
			>
				Next &rarr;
			</button>
		</div>
	</div>

	<!-- Finalized Placement Banner -->
	{#if finalizedPlacement}
		<div class="rounded-[12px] border border-[color:color-mix(in_srgb,var(--ds-status-success)_32%,transparent)] bg-[var(--ds-bg-surface)] px-5 py-3.5 flex flex-wrap items-center justify-between gap-3">
			<div class="flex items-center gap-2.5 min-w-0">
				<svg class="w-4 h-4 text-[var(--ds-status-success)] shrink-0" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
					<rect x="4" y="11" width="16" height="9" rx="2" />
					<path d="M8 11V7a4 4 0 0 1 8 0v4" />
				</svg>
				<div class="min-w-0 text-[13.5px]">
					<span class="font-semibold text-[var(--ds-ink-primary)]">Placement Finalized:</span>
					<button
						type="button"
						onclick={() => onOpenPartner(finalizedPlacement.universitySlug)}
						class="focus-ring ml-1 font-medium text-[var(--ds-accent-navy)] hover:underline cursor-pointer"
					>
						{finalizedPlacement.universityName}
					</button>
					{#if finalizedPlacement.seatLabel}
						<span class="font-data text-xs text-[var(--ds-ink-muted)] ml-1">({finalizedPlacement.seatLabel})</span>
					{/if}
					<span class="text-xs text-[var(--ds-ink-muted)] block sm:inline sm:ml-2">
						Excluded from next simulation pool ({finalizedPlacement.cycle})
					</span>
				</div>
			</div>
			{#if onUnfinalizePlacement}
				<button
					type="button"
					disabled={finalizing}
					onclick={() => onUnfinalizePlacement(student.email)}
					class="focus-ring h-8 px-3 rounded-[7px] border border-[var(--ds-border-hairline)] hover:border-[var(--ds-border-strong)] text-xs font-medium text-[var(--ds-ink-primary)] shrink-0 cursor-pointer disabled:opacity-45"
				>
					{finalizing ? 'Undoing…' : 'Undo Finalization'}
				</button>
			{/if}
		</div>
	{/if}

	<!-- Identity Hero Banner -->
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

		<div class="relative z-10 flex flex-col lg:flex-row lg:items-center justify-between gap-6">
			<div class="flex items-start gap-4 sm:gap-5 min-w-0">
				<div
					class="app-crest-plate w-16 h-16 sm:w-[72px] sm:h-[72px] rounded-2xl flex items-center justify-center font-bold text-xl shrink-0 select-none"
					aria-hidden="true"
				>
					{studentInitials(student.name)}
				</div>

				<div class="min-w-0 space-y-2.5">
					<div class="flex flex-wrap items-center gap-1.5">
						<span class="uni-hero-pill inline-flex items-center gap-1.5 rounded-full px-3 py-1 text-[13px] font-semibold whitespace-nowrap">
							<span class="w-1.5 h-1.5 rounded-full shrink-0 {statusDotClass(student.status)}"></span>
							<span>{student.status}</span>
						</span>
						<span class="uni-hero-pill inline-flex items-center rounded-full px-3 py-1 text-[13px] font-semibold whitespace-nowrap">
							{student.level} &middot; {student.standing}
						</span>
						<span class="uni-hero-pill inline-flex items-center rounded-full px-3 py-1 text-[13px] font-semibold whitespace-nowrap">
							{student.prior ? 'Prior Abroad' : 'First-Time Abroad'}
						</span>
					</div>

					<h1 class="text-[26px] sm:text-[30px] font-bold tracking-tight leading-tight text-white">
						{student.name}
					</h1>

					<p class="text-[14px] font-data text-white/80 break-words">
						{heroMetaLine}
					</p>
				</div>
			</div>

			<div class="shrink-0 flex flex-col gap-2.5 lg:items-end">
				<div class="flex flex-wrap gap-2">
					<span class="uni-hero-pill inline-flex items-center rounded-full px-3 py-1 text-[13px] font-semibold font-data whitespace-nowrap">
						Statement: {hasRatingDraft ? `${clampStatementScore(ratingDraft).toFixed(1)} / 10` : 'Unrated'}
					</span>
					<span class="uni-hero-pill inline-flex items-center rounded-full px-3 py-1 text-[13px] font-semibold whitespace-nowrap">
						{goodStandingLabel}
					</span>
				</div>

				<div class="flex flex-wrap gap-2 lg:justify-end">
					<button
						type="button"
						disabled={saving}
						onclick={() => submitUpdate('Ineligible')}
						class="uni-hero-btn rounded-xl px-4 py-2 text-[13.5px] font-semibold cursor-pointer disabled:opacity-50"
					>
						Flag ineligible
					</button>
					<button
						type="button"
						disabled={saving}
						onclick={() => submitUpdate()}
						class="uni-hero-btn rounded-xl px-4 py-2 text-[13.5px] font-semibold cursor-pointer disabled:opacity-50"
					>
						Save notes
					</button>
					<button
						type="button"
						disabled={saving}
						onclick={() => submitUpdate('Verified')}
						class="uni-hero-btn-primary rounded-xl px-4 py-2 text-[13.5px] font-semibold cursor-pointer disabled:opacity-50"
					>
						{saving ? 'Saving…' : 'Mark verified ✓'}
					</button>
				</div>
			</div>
		</div>
	</div>

	<!-- 4-Tab Switcher Container -->
	<div
		class="app-surface-card flex gap-1 overflow-x-auto no-scrollbar rounded-xl p-1.5"
		role="tablist"
		aria-label="Student portfolio sections"
	>
		{#each tabs as tab}
			<button
				type="button"
				role="tab"
				aria-selected={activeTab === tab.id}
				onclick={() => (activeTab = tab.id)}
				class="uni-tab-btn shrink-0 rounded-lg px-4 py-2.5 text-[14px] font-semibold cursor-pointer {activeTab === tab.id
					? 'uni-primary-pill'
					: 'text-[var(--ds-ink-secondary)] hover:text-[var(--ds-ink-primary)]'}"
			>
				{tab.label}
			</button>
		{/each}
	</div>

	<!-- Main 2-Column Portfolio + Sticky Audit Workbench -->
	<div class="grid grid-cols-1 xl:grid-cols-[minmax(0,2fr)_minmax(340px,1fr)] gap-5 items-start">
		<!-- Left Column -->
		<div class="space-y-4 min-w-0">
			{#if activeTab === 'overview'}
				<!-- Card 1: Academic snapshot -->
				<section class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-4">
					<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
						Academic snapshot
					</h2>
					<div class="grid grid-cols-2 sm:grid-cols-4 gap-3">
						<div class="rounded-xl p-4 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
							<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Cumulative GPA</div>
							<div
								class="mt-1.5 text-2xl font-bold font-data {!student.firstSemesterNoGpa && student.gpa < (student.level === 'GR' ? 3.2 : 2.8)
									? 'text-[var(--ds-status-critical)]'
									: 'text-[var(--ds-ink-primary)]'}"
							>
								{student.firstSemesterNoGpa && student.gpa === 0
									? 'First Sem'
									: student.gpa.toFixed(2)}
							</div>
							<div class="mt-0.5 text-[13px] text-[var(--ds-ink-muted)]">of 4.00 scale</div>
						</div>

						<div class="rounded-xl p-4 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
							<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Credits &amp; major</div>
							<div class="mt-1.5 text-2xl font-bold font-data text-[var(--ds-ink-primary)]">
								{student.hasCredits ? `${student.credits} cr` : '—'}
							</div>
							<div class="mt-0.5 text-[13px] truncate text-[var(--ds-ink-muted)]">
								{student.level} &middot; {student.major || 'Undeclared'}
							</div>
						</div>

						<div class="rounded-xl p-4 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
							<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Semester budget</div>
							<div class="mt-1.5 text-2xl font-bold font-data text-[var(--ds-ink-primary)]">
								{student.budget > 0 ? `$${student.budget.toLocaleString()}` : '—'}
							</div>
							<div class="mt-0.5 text-[13px] truncate text-[var(--ds-ink-muted)]">
								{student.scholarship || 'Self-funded / none'}
							</div>
						</div>

						<div class="rounded-xl p-4 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
							<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Intl. equity</div>
							<div class="mt-1.5 text-base font-bold pt-1 text-[var(--ds-ink-primary)]">
								{student.prior ? 'Prior abroad' : 'First-time abroad'}
							</div>
							<div class="mt-0.5 text-[13px] text-[var(--ds-ink-muted)]">
								{student.prior ? 'Standard pool' : 'Priority equity'}
							</div>
						</div>
					</div>
				</section>

				<!-- Card 2: Eligibility rules checklist -->
				<section class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-4">
					<div class="flex items-center justify-between gap-2 flex-wrap">
						<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
							Eligibility rules checklist
						</h2>
						<span class="app-meta-pill font-data">
							{eligibilityChecks.filter((c) => c.state === 'pass').length} / {eligibilityChecks.length} passed
						</span>
					</div>

					<div class="grid grid-cols-1 sm:grid-cols-2 gap-2.5">
						{#each eligibilityChecks as check}
							<div class="rounded-xl px-4 py-3 flex items-center justify-between gap-2 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
								<span class="text-[14px] font-medium flex items-center gap-2 min-w-0 text-[var(--ds-ink-primary)]">
									<span class="w-1.5 h-1.5 rounded-full shrink-0 {checkDotClass(check.state)}"></span>
									<span class="truncate">{check.label}</span>
								</span>
								<span
									class="text-[13px] font-data shrink-0 text-right max-w-[18ch] truncate {check.state === 'fail'
										? 'text-[var(--ds-status-critical)]'
										: 'text-[var(--ds-ink-secondary)]'}"
									title={check.detail}
								>
									{check.detail}
								</span>
							</div>
						{/each}
					</div>

					{#if student.eligibilityReason}
						<div class="rounded-xl px-4 py-3 text-[13.5px] bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)] text-[var(--ds-ink-secondary)]">
							<strong class="text-[var(--ds-ink-primary)]">Note:</strong>
							{student.eligibilityReason}
						</div>
					{/if}
				</section>

				<!-- Card 3: Ranked top 3 preferences (NO Host min pill) -->
				<section class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-3">
					<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
						Ranked top 3 preferences
					</h2>
					<div class="space-y-2.5">
						{#each preferences as pref}
							<div class="rounded-xl p-4 flex flex-col sm:flex-row sm:items-center justify-between gap-3 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
								<div class="flex items-start gap-3 min-w-0">
									<span
										class="w-9 h-9 rounded-xl font-data text-[14px] font-bold flex items-center justify-center shrink-0 {pref.rank === 1
											? 'uni-primary-pill'
											: 'bg-[var(--ds-bg-surface)] border border-[var(--ds-border-hairline)] text-[var(--ds-ink-primary)]'}"
									>
										#{pref.rank}
									</span>
									<div class="min-w-0">
										<div class="font-semibold text-[15px] truncate text-[var(--ds-ink-primary)]">
											{pref.name}
										</div>
										{#if pref.location || pref.seats !== null}
											<div class="text-[13.5px] mt-0.5 text-[var(--ds-ink-muted)]">
												{#if pref.location}{pref.location}{/if}
												{#if pref.location && pref.seats !== null} &middot; {/if}
												{#if pref.seats !== null}
													<span class="font-data">{pref.seats} seats</span>
												{/if}
											</div>
										{/if}
									</div>
								</div>

								{#if pref.slug}
									<button
										type="button"
										onclick={() => onOpenPartner(pref.slug)}
										class="uni-action-pill h-9 px-3.5 rounded-lg text-[13.5px] font-semibold cursor-pointer whitespace-nowrap shrink-0 self-start sm:self-auto"
									>
										View university &nearr;
									</button>
								{/if}
							</div>
						{/each}
					</div>
				</section>
			{:else if activeTab === 'statement'}
				<section class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-5">
					<div class="flex items-center justify-between gap-2 flex-wrap">
						<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
							Personal statement &amp; questionnaire
						</h2>
						<span class="app-meta-pill font-data">
							{student.hasStatementRating && student.statementRating !== null
								? `Rated ${student.statementRating.toFixed(1)} / 10`
								: 'Unrated'}
						</span>
					</div>

					<div class="space-y-4">
						{#each essayEntries as entry}
							<article class="rounded-xl p-4 sm:p-5 space-y-2 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
								<div class="flex items-center justify-between gap-2">
									<h3 class="text-[15px] font-semibold text-[var(--ds-ink-primary)]">
										{entry.title}
									</h3>
									<span class="text-[13px] font-data text-[var(--ds-ink-muted)] shrink-0">
										{countWords(entry.text)} words
									</span>
								</div>
								{#if entry.text && entry.text.trim()}
									<p class="text-[15px] leading-relaxed max-w-[68ch] text-[var(--ds-ink-secondary)] whitespace-pre-line">
										{entry.text.trim()}
									</p>
								{:else}
									<p class="text-[15px] leading-relaxed text-[var(--ds-ink-muted)]">
										No response submitted yet.
									</p>
								{/if}
							</article>
						{/each}
					</div>
				</section>
			{:else if activeTab === 'documents'}
				<!-- Uploaded PDFs (Preview button when uploaded, calm Missing pill when absent) -->
				<section class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-4">
					<div class="flex items-center justify-between gap-2 flex-wrap">
						<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
							Uploaded PDFs
						</h2>
						<span class="app-meta-pill font-data">
							{uploadedCount} / {REQUIRED_DOC_ITEMS.length} complete
						</span>
					</div>

					<div class="grid grid-cols-1 sm:grid-cols-2 gap-3">
						{#each REQUIRED_DOC_ITEMS as doc}
							{@const uploaded = student.uploadedDocs.includes(doc.key)}
							<div class="rounded-xl p-4 flex items-center justify-between gap-3 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
								<span class="text-[14.5px] font-semibold truncate text-[var(--ds-ink-primary)]">
									{doc.label}
								</span>
								{#if uploaded}
									<button
										type="button"
										onclick={() => onPreviewDoc?.(doc.label)}
										class="uni-action-pill h-9 px-3.5 rounded-lg text-[13.5px] font-semibold cursor-pointer shrink-0"
									>
										Preview &nearr;
									</button>
								{:else}
									<span class="app-frosted-pill text-[var(--ds-ink-secondary)] shrink-0">
										<span class="w-1.5 h-1.5 rounded-full shrink-0 app-status-dot-draft"></span>
										<span>Missing</span>
									</span>
								{/if}
							</div>
						{/each}
					</div>
				</section>

				<!-- Faculty Recommendations & Program Details (individual cards, no counts or dates) -->
				<section class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-4">
					<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
						Faculty recommendations
					</h2>

					<div class="space-y-2.5">
						{#each recommendations as rec (`${rec.name}-${rec.status}`)}
							<div class="rounded-xl p-4 flex flex-col sm:flex-row sm:items-center justify-between gap-2 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
								<div class="min-w-0">
									<div class="text-[15px] font-semibold text-[var(--ds-ink-primary)] truncate">
										{rec.name}
									</div>
									<div class="text-[13.5px] text-[var(--ds-ink-muted)] truncate">
										{rec.department}
									</div>
								</div>
								<span class="app-frosted-pill text-[var(--ds-ink-primary)] shrink-0 self-start sm:self-auto">
									<span
										class="w-1.5 h-1.5 rounded-full shrink-0 {rec.status === 'Received'
											? 'app-status-dot-verified'
											: rec.status === 'Declined'
												? 'app-status-dot-ineligible'
												: 'app-status-dot-review'}"
									></span>
									<span>{rec.status}</span>
								</span>
							</div>
						{/each}
					</div>

					<div class="grid grid-cols-1 sm:grid-cols-3 gap-3 pt-4 border-t border-[var(--ds-border-hairline)]">
						<div class="rounded-xl p-4 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
							<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Program type</div>
							<div class="mt-1 text-[14.5px] font-semibold text-[var(--ds-ink-primary)]">
								{student.programType || '—'}
							</div>
						</div>
						<div class="rounded-xl p-4 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
							<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Scholarship</div>
							<div class="mt-1 text-[14.5px] font-semibold text-[var(--ds-ink-primary)]">
								{student.scholarship || 'None'}
							</div>
						</div>
						<div class="rounded-xl p-4 bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]">
							<div class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Host accommodation</div>
							<div class="mt-1 text-[14.5px] font-semibold text-[var(--ds-ink-primary)]">
								{student.accommodation ? 'Requested' : 'Not requested'}
							</div>
						</div>
					</div>
				</section>
			{:else if activeTab === 'personal'}
				<!-- Applicant profile -->
				<section class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-4">
					<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
						Applicant profile
					</h2>
					<dl class="grid grid-cols-1 sm:grid-cols-2 gap-4">
						{#each applicantFields as [label, value]}
							<div class="pb-3 border-b border-[var(--ds-border-hairline)]">
								<dt class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">{label}</dt>
								<dd class="mt-1 text-[15px] font-medium break-words text-[var(--ds-ink-primary)]">
									{value}
								</dd>
							</div>
						{/each}
					</dl>
				</section>

				<!-- Guardian & emergency contact -->
				<section class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-4">
					<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
						Guardian &amp; emergency contact
					</h2>
					<dl class="grid grid-cols-1 sm:grid-cols-2 gap-4">
						<div>
							<dt class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Guardian name</dt>
							<dd class="mt-1 text-[15px] font-semibold text-[var(--ds-ink-primary)]">
								{student.guardianName || '—'}
							</dd>
						</div>
						<div>
							<dt class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Relationship</dt>
							<dd class="mt-1 text-[15px] font-medium text-[var(--ds-ink-primary)]">
								{student.guardianRelation || '—'}
							</dd>
						</div>
						<div>
							<dt class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Phone</dt>
							<dd class="mt-1 text-[15px] font-data text-[var(--ds-ink-primary)]">
								{student.guardianPhone || '—'}
							</dd>
						</div>
						<div>
							<dt class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Email</dt>
							<dd class="mt-1 text-[15px] font-data break-all text-[var(--ds-ink-primary)]">
								{student.guardianEmail || '—'}
							</dd>
						</div>
						<div>
							<dt class="text-[13.5px] font-medium text-[var(--ds-ink-muted)]">Preferred language</dt>
							<dd class="mt-1 text-[15px] font-medium text-[var(--ds-ink-primary)]">
								{student.guardianLanguage || '—'}
							</dd>
						</div>
					</dl>
				</section>
			{/if}
		</div>

		<!-- Right Column: Sticky IPSO Audit & Rating Workbench -->
		<aside
			class="app-surface-card rounded-2xl p-5 sm:p-6 space-y-5 xl:sticky xl:top-[88px] min-w-0"
			aria-label="IPSO audit and rating workbench"
		>
			<div class="flex items-center justify-between gap-2">
				<h2 class="text-lg font-bold text-[var(--ds-ink-primary)]">
					IPSO audit &amp; rating
				</h2>
				<span class="app-frosted-pill font-data text-[var(--ds-ink-primary)]">
					{hasRatingDraft ? `${clampStatementScore(ratingDraft).toFixed(1)} / 10` : 'Unrated'}
				</span>
			</div>

			<label class="flex items-start gap-2.5 text-[14px] font-medium cursor-pointer text-[var(--ds-ink-primary)]">
				<input
					type="checkbox"
					bind:checked={hasRatingDraft}
					class="w-4 h-4 mt-0.5 rounded accent-[#1b365d] shrink-0 cursor-pointer"
				/>
				<span>Include statement score in matching fit calculation</span>
			</label>

			<div class="space-y-2.5">
				{#if hasRatingDraft}
					<input
						id="statement-score-slider"
						type="range"
						min="0"
						max="10"
						step="0.1"
						value={ratingDraft}
						oninput={handleSliderInput}
						class="app-range w-full"
						aria-label="Statement score slider"
					/>
				{:else}
					<p class="text-[13.5px] text-[var(--ds-ink-muted)]">
						Score excluded from matching fit until enabled.
					</p>
				{/if}

				<div class="grid grid-cols-4 gap-1.5">
					{#each SCORE_PRESETS as preset}
						{@const active = hasRatingDraft && Math.abs(ratingDraft - preset) < 0.05}
						<button
							type="button"
							onclick={() => applyPreset(preset)}
							class="h-9 rounded-lg font-data text-[13.5px] font-semibold cursor-pointer {active
								? 'uni-primary-pill'
								: 'uni-action-pill'}"
						>
							{preset.toFixed(1)}
						</button>
					{/each}
				</div>
			</div>

			<div class="space-y-2">
				<span class="text-[13.5px] font-medium block text-[var(--ds-ink-secondary)]">
					AUC Good Standing verification
				</span>
				<div
					class="grid grid-cols-3 gap-1 p-1 rounded-xl text-[13.5px] font-semibold bg-[var(--ds-bg-subtle)] border border-[var(--ds-border-hairline)]"
					role="group"
					aria-label="Good standing verification"
				>
					<button
						type="button"
						onclick={() => (goodStandingDraft = 'unchecked')}
						class="py-2 rounded-lg cursor-pointer border {goodStandingDraft === 'unchecked'
							? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-hairline)]'
							: 'text-[var(--ds-ink-secondary)] border-transparent hover:text-[var(--ds-ink-primary)]'}"
					>
						Unchecked
					</button>
					<button
						type="button"
						onclick={() => (goodStandingDraft = 'good')}
						class="py-2 rounded-lg cursor-pointer border {goodStandingDraft === 'good'
							? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-hairline)]'
							: 'text-[var(--ds-ink-secondary)] border-transparent hover:text-[var(--ds-ink-primary)]'}"
					>
						✓ Good
					</button>
					<button
						type="button"
						onclick={() => (goodStandingDraft = 'hold')}
						class="py-2 rounded-lg cursor-pointer border {goodStandingDraft === 'hold'
							? 'bg-[var(--ds-bg-surface)] text-[var(--ds-ink-primary)] border-[var(--ds-border-hairline)]'
							: 'text-[var(--ds-ink-secondary)] border-transparent hover:text-[var(--ds-ink-primary)]'}"
					>
						⚠ Hold
					</button>
				</div>
			</div>

			<div class="space-y-1.5">
				<label
					for="ipso-review-notes"
					class="text-[13.5px] font-medium block text-[var(--ds-ink-secondary)]"
				>
					IPSO review notes
				</label>
				<textarea
					id="ipso-review-notes"
					rows="4"
					bind:value={notesDraft}
					placeholder="Reviewer observations, missing document reminders, or committee notes…"
					class="app-input w-full p-3 rounded-xl text-[14.5px] leading-relaxed placeholder:text-[var(--ds-ink-muted)] resize-y"
				></textarea>
			</div>

			<div class="space-y-2 pt-3 border-t border-[var(--ds-border-hairline)]">
				<button
					type="button"
					disabled={saving}
					onclick={() => submitUpdate('Verified')}
					class="uni-primary-pill w-full h-10 rounded-xl text-[14.5px] font-semibold cursor-pointer disabled:opacity-50"
				>
					{saving ? 'Saving…' : 'Mark verified ✓'}
				</button>
				<div class="grid grid-cols-2 gap-2">
					<button
						type="button"
						disabled={saving}
						onclick={() => submitUpdate()}
						class="uni-action-pill h-10 rounded-xl text-[13.5px] font-semibold cursor-pointer disabled:opacity-50"
					>
						Save notes
					</button>
					<button
						type="button"
						disabled={saving}
						onclick={() => submitUpdate('Ineligible')}
						class="uni-action-pill h-10 rounded-xl text-[13.5px] font-semibold cursor-pointer text-[var(--ds-status-critical)] disabled:opacity-50"
					>
						Flag ineligible
					</button>
				</div>
			</div>
		</aside>
	</div>
</section>
