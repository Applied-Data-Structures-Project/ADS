<script lang="ts">
	import { onDestroy, onMount } from "svelte";
	import { auth } from "#lib/auth/store.svelte.ts";
	import { theme } from "#lib/theme.svelte.ts";
	import { adminApi, AdminApiError } from "#lib/admin/api.ts";
	import {
		filterAndSortPlacements,
		filterAndSortUniversityFills,
		filterAndSortUnplaced,
		filterShortlists,
		groupPlacementsByPartner,
		type FillSortKey,
		type FillStatusFilter,
		type PlacementSortKey,
		type ShortlistQuotaFilter,
	} from "#lib/admin/matchingFilters.ts";
	import {
		DEFAULT_WEIGHT_CONFIG,
		type AdminApplicationDetail,
		type AdminApplicationSummary,
		type AdminFinalizedPlacement,
		type AdminOverviewStats,
		type AdminPartnerDetail,
		type AdminPartnerStats,
		type AdminPartnerSummary,
		type AdminPlacementRow,
		type AdminRunDiff,
		type AdminSavedRunSummary,
		type AdminSimulationResult,
		type AllocationStrategy,
		type AuditStatus,
		type WeightConfig,
	} from "#lib/admin/types.ts";
	import {
		POLICY_PRESETS,
		weightsDiffer,
	} from "#lib/admin/matchingScoring.ts";
	import {
		loadUniversityMedia,
		type UniversityMediaMap,
	} from "#lib/explore/media.ts";
	import {
		loadQsRankings,
		type QsMatches,
	} from "#lib/explore/universities.ts";
	import AdminApplicationsSection from "#lib/components/admin/AdminApplicationsSection.svelte";
	import AdminPartnersSection from "#lib/components/admin/AdminPartnersSection.svelte";
	import AdminSavedRunsSection from "#lib/components/admin/AdminSavedRunsSection.svelte";
	import MatchingKpiStrip from "#lib/components/admin/MatchingKpiStrip.svelte";
	import MatchingPolicyPanel from "#lib/components/admin/MatchingPolicyPanel.svelte";
	import MatchingResultsSection, {
		type MatchResultTab,
	} from "#lib/components/admin/MatchingResultsSection.svelte";
	import PartnerDossierDrawer from "#lib/components/admin/PartnerDossierDrawer.svelte";
	import PublishConfirmModal from "#lib/components/admin/PublishConfirmModal.svelte";
	import QuickGuideDrawer from "#lib/components/admin/QuickGuideDrawer.svelte";
	import SaveSnapshotPopover from "#lib/components/admin/SaveSnapshotPopover.svelte";
	import TreeLoaderOverlay from "#lib/components/admin/TreeLoaderOverlay.svelte";

	type AdminPageId = "applications" | "matching" | "universities" | "runs";

	const ACADEMIC_CYCLES = [
		"2026–27 · Fall Term",
		"2026–27 · Spring Term",
		"2025–26 · Spring Term",
		"2025–26 · Fall Term",
	] as const;

	const NAV_GROUPS = [
		{
			section: "Exchange Operations",
			items: [
				{
					id: "applications" as AdminPageId,
					label: "Student Applications",
					shortLabel: "Apps",
				},
				{
					id: "matching" as AdminPageId,
					label: "Matching Console",
					shortLabel: "Matching",
				},
				{
					id: "universities" as AdminPageId,
					label: "Partner Universities",
					shortLabel: "Partners",
				},
			],
		},
		{
			section: "Governance & Controls",
			items: [
				{
					id: "runs" as AdminPageId,
					label: "Saved Runs & Diffs",
					shortLabel: "Runs",
				},
			],
		},
	];
	const MOBILE_TABS = NAV_GROUPS.flatMap((g) => g.items);

	// Shell & global state
	let selectedCycle = $state<string>(ACADEMIC_CYCLES[0]);
	let activePage = $state<AdminPageId>("applications");
	let sidebarCollapsed = $state(false);
	const darkMode = $derived(theme.dark);

	// Backend data state
	let loadingInitial = $state(true);
	let backendError = $state<string | null>(null);
	let demoBusy = $state(false);
	let demoMenuOpen = $state(false);
	let overview = $state<AdminOverviewStats>({
		totalApplicants: 0,
		eligibleCount: 0,
		firstTimeAbroadCount: 0,
		flaggedCount: 0,
		lowGpaFlaggedCount: 0,
		reviewQueueWaiting: 0,
		demoApplicantCount: 0,
		totalPartners: 0,
		totalConfiguredSeats: 0,
		customQuotaCount: 0,
		hkMaxFeasible: 0,
	});

	// View 1: Applications state
	let applications = $state<AdminApplicationSummary[]>([]);
	let viewingStudentEmail = $state<string | null>(null);
	let viewingStudentDetail = $state<AdminApplicationDetail | null>(null);
	let loadingViewingStudent = $state(false);
	let savingReview = $state(false);
	let bulkUpdatingStudents = $state(false);

	// View 3: Partner Universities state
	let partners = $state<AdminPartnerSummary[]>([]);
	let partnerStats = $state<AdminPartnerStats>({
		totalPartners: 0,
		activePartners: 0,
		checkSlotsPartners: 0,
		loiPartners: 0,
		totalConfiguredSeats: 0,
		customQuotaCount: 0,
		highDemandCount: 0,
		factSheetMatchedCount: 0,
		knownMinGpaCount: 0,
	});
	let savingSeatSlug = $state<string | null>(null);
	let inspectedPartner = $state<AdminPartnerDetail | null>(null);
	let loadingPartner = $state(false);
	let qsRankings = $state<QsMatches>({});
	let universityMedia = $state<UniversityMediaMap>({});
	let viewingPartnerSlug = $state<string | null>(null);
	let viewingPartnerDetail = $state<AdminPartnerDetail | null>(null);
	let loadingViewingPartner = $state(false);

	// View 2: Matching Console state
	let weights = $state<WeightConfig>({ ...DEFAULT_WEIGHT_CONFIG });
	let matchTab = $state<MatchResultTab>("matched");
	let matchedLayout = $state<"grouped" | "roster">("grouped");
	let animOpen = $state(false);
	let runningSim = $state(false);
	let savingRun = $state(false);
	let publishingRun = $state(false);
	let simulation = $state<AdminSimulationResult | null>(null);
	let loadedRunSummary = $state<AdminSavedRunSummary | null>(null);
	let shortlistLimit = $state(10);
	let runTitleDraft = $state("");
	let quickGuideOpen = $state(false);
	let publishModalOpen = $state(false);
	let publishTargetRunId = $state<number | undefined>(undefined);
	let matchPage = $state(1);
	const MATCH_PAGE_SIZE = 8;
	const MATCH_GROUP_PAGE_SIZE = 8;

	// Matching results filtration state (matched / unplaced / fill rates / shortlists)
	let matchSearch = $state("");
	let matchRankFilter = $state<"all" | "1" | "2" | "3" | "0">("all");
	let matchLockFilter = $state<"all" | "finalized" | "simulated">("all");
	let matchPartnerSlug = $state("all");
	let matchMajorFilter = $state("all");
	let matchMinGpa = $state(0);
	let matchSortBy = $state<PlacementSortKey>("score_desc");

	// Finalized placements (cycle-scoped locks excluded from next simulation pool)
	let finalizedPlacements = $state<AdminFinalizedPlacement[]>([]);
	let finalizingEmail = $state<string | null>(null);
	let clearingFinalized = $state(false);
	let hasPendingLockChanges = $state(false);

	let unplacedSearch = $state("");
	let unplacedBottleneck = $state("all");
	let unplacedMajor = $state("all");
	let unplacedSortBy = $state<"gpa_desc" | "name_asc">("gpa_desc");

	let fillSearch = $state("");
	let fillRegion = $state("all");
	let fillStatusFilter = $state<FillStatusFilter>("all");
	let fillSortBy = $state<FillSortKey>("demand_desc");

	let shortlistSearch = $state("");
	let shortlistPartnerSlug = $state("all");
	let shortlistMajor = $state("all");
	let shortlistQuotaFilter = $state<ShortlistQuotaFilter>("all");
	let shortlistMinGpa = $state(0);
	let shortlistHideEmpty = $state(true);

	// View 4: Saved Runs & Diff Modal state
	interface AdminReturnPoint {
		label: string;
		kind: "modal" | "page";
		page: AdminPageId;
		matchTab?: MatchResultTab;
		matchedLayout?: "grouped" | "roster";
		matchPartnerSlug?: string;
		matchPage?: number;
		studentEmail?: string | null;
		partnerSlug?: string | null;
		diffPair?: { a: number; b: number } | null;
	}

	let savedRuns = $state<AdminSavedRunSummary[]>([]);
	let comparingRuns = $state(false);
	let diffRunA = $state(0);
	let diffRunB = $state(0);
	let diffData = $state<AdminRunDiff | null>(null);
	let loadingDiff = $state(false);
	let exportingRunId = $state<number | null>(null);
	let deletingRunId = $state<number | null>(null);
	let returnStack = $state<AdminReturnPoint[]>([]);

	// Toast
	let toastMessage = $state<string | null>(null);
	let toastTimer: ReturnType<typeof setTimeout> | null = null;

	function showToast(msg: string) {
		toastMessage = msg;
		if (toastTimer) clearTimeout(toastTimer);
		toastTimer = setTimeout(() => {
			toastMessage = null;
		}, 3200);
	}

	function msgOf(e: unknown): string {
		return e instanceof Error ? e.message : "Request failed.";
	}

	onDestroy(() => {
		if (toastTimer) clearTimeout(toastTimer);
	});

	onMount(async () => {
		theme.init();
		void loadQsRankings()
			.then((matches) => (qsRankings = matches))
			.catch(() => (qsRankings = {}));
		void loadUniversityMedia()
			.then((media) => (universityMedia = media))
			.catch(() => (universityMedia = {}));
		await refreshAllData();
	});

	async function refreshAllData() {
		loadingInitial = true;
		backendError = null;
		try {
			const [ov, appRes, uniRes, runRes, finRes] = await Promise.all([
				adminApi.getOverview(selectedCycle),
				adminApi.getApplications(),
				adminApi.getUniversities(),
				adminApi.getRuns(),
				adminApi.getFinalized(selectedCycle),
			]);
			overview = ov;
			applications = appRes.applications;
			partners = uniRes.universities;
			partnerStats = uniRes.stats;
			savedRuns = runRes.runs;
			finalizedPlacements = finRes.finalized;
			hasPendingLockChanges = false;
		} catch (e) {
			backendError = msgOf(e);
		} finally {
			loadingInitial = false;
		}
	}

	async function handleCycleChange() {
		showToast(`Switched active cycle to ${selectedCycle}.`);
		try {
			const [ov, finRes] = await Promise.all([
				adminApi.getOverview(selectedCycle),
				adminApi.getFinalized(selectedCycle),
			]);
			overview = ov;
			finalizedPlacements = finRes.finalized;
			hasPendingLockChanges = false;
			if (simulation) {
				await executeSimulation(false);
			}
		} catch (e) {
			showToast(msgOf(e));
		}
	}

	function toggleDarkMode() {
		const next = theme.toggle();
		showToast(next ? "Switched to Dark Mode." : "Switched to Light Mode.");
	}

	const modalReturnPoint = $derived(
		returnStack.length > 0 &&
			returnStack[returnStack.length - 1].kind === "modal"
			? returnStack[returnStack.length - 1]
			: null,
	);
	const pageReturnPoint = $derived.by(() => {
		for (let i = returnStack.length - 1; i >= 0; i--) {
			if (returnStack[i].kind === "page") return returnStack[i];
		}
		return null;
	});

	function pushReturnPoint(entry: AdminReturnPoint) {
		const top = returnStack[returnStack.length - 1];
		if (
			top &&
			top.kind === entry.kind &&
			top.page === entry.page &&
			top.label === entry.label &&
			top.studentEmail === entry.studentEmail &&
			top.partnerSlug === entry.partnerSlug
		) {
			return;
		}
		returnStack = [...returnStack.slice(-11), entry];
	}

	function clearModalReturns() {
		if (returnStack.length === 0) return;
		let end = returnStack.length;
		while (end > 0 && returnStack[end - 1].kind === "modal") {
			end--;
		}
		if (end !== returnStack.length) {
			returnStack = returnStack.slice(0, end);
		}
	}

	async function goBackOneStep() {
		if (returnStack.length === 0) return;
		const entry = returnStack[returnStack.length - 1];
		returnStack = returnStack.slice(0, -1);

		if (entry.studentEmail) {
			inspectedPartner = null;
			loadingPartner = false;
			viewingPartnerSlug = null;
			viewingPartnerDetail = null;
			loadingViewingPartner = false;
			activePage = entry.page;
			await openStudentPortfolio(entry.studentEmail);
			return;
		}
		if (entry.partnerSlug) {
			closeStudentPortfolio();
			activePage = entry.page;
			if (entry.matchTab) matchTab = entry.matchTab;
			if (entry.matchedLayout) matchedLayout = entry.matchedLayout;
			if (entry.matchPartnerSlug !== undefined)
				matchPartnerSlug = entry.matchPartnerSlug;
			if (entry.matchPage !== undefined) matchPage = entry.matchPage;
			await inspectPartnerDossier(entry.partnerSlug);
			return;
		}
		if (entry.diffPair) {
			closeStudentPortfolio();
			inspectedPartner = null;
			activePage = entry.page;
			await openDiffComparison(entry.diffPair.a, entry.diffPair.b);
			return;
		}

		closeStudentPortfolio();
		inspectedPartner = null;
		viewingPartnerSlug = null;
		viewingPartnerDetail = null;
		loadingViewingPartner = false;
		comparingRuns = false;
		activePage = entry.page;
		if (entry.matchTab) matchTab = entry.matchTab;
		if (entry.matchedLayout) matchedLayout = entry.matchedLayout;
		if (entry.matchPartnerSlug !== undefined)
			matchPartnerSlug = entry.matchPartnerSlug;
		if (entry.matchPage !== undefined) matchPage = entry.matchPage;
	}

	async function navigate(page: AdminPageId, clearHistory = false) {
		demoMenuOpen = false;
		if (clearHistory) {
			returnStack = [];
		}
		activePage = page;
		comparingRuns = false;
		viewingStudentEmail = null;
		viewingStudentDetail = null;
		loadingViewingStudent = false;
		viewingPartnerSlug = null;
		viewingPartnerDetail = null;
		loadingViewingPartner = false;
		if (
			page === "matching" &&
			!simulation &&
			matchableApplicantsCount > 0 &&
			!runningSim
		) {
			await executeSimulation(false);
		}
	}

	function openMatchingFromApplications() {
		pushReturnPoint({
			label: "Student Applications",
			kind: "page",
			page: "applications",
		});
		navigate("matching");
	}

	const matchableApplicantsCount = $derived(
		applications.filter((a) => a.status !== "Draft").length,
	);
	const realApplicantCount = $derived(
		Math.max(0, overview.totalApplicants - overview.demoApplicantCount),
	);

	// ---- Demo cohort controls (only shown when auth.demoEnabled) ----
	async function handleSeedDemo() {
		demoMenuOpen = false;
		demoBusy = true;
		try {
			const res = await adminApi.seedDemoCohort();
			await refreshAllData();
			simulation = null;
			loadedRunSummary = null;
			closeStudentPortfolio();
			resetMatchResultsFilters();
			showToast(
				`Loaded ${res.seeded} realistic sample applicants across ${partners.length} partner universities.`,
			);
			if (activePage === "matching") {
				await executeSimulation(false);
			}
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			demoBusy = false;
		}
	}

	async function handleClearDemo() {
		demoMenuOpen = false;
		demoBusy = true;
		try {
			const res = await adminApi.clearDemoCohort();
			await refreshAllData();
			simulation = null;
			loadedRunSummary = null;
			closeStudentPortfolio();
			resetMatchResultsFilters();
			const remainingReal = Math.max(
				0,
				overview.totalApplicants - overview.demoApplicantCount,
			);
			showToast(
				`Cleared ${res.removed} demo applicants (${remainingReal} real preserved). Reinstate anytime via Demo controls.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			demoBusy = false;
		}
	}

	// ---- Full-Page Student Portfolio ----
	async function openStudentPortfolio(email: string) {
		viewingStudentEmail = email;
		viewingStudentDetail = null;
		loadingViewingStudent = true;
		if (typeof window !== "undefined") {
			window.scrollTo({ top: 0, behavior: "auto" });
		}
		try {
			viewingStudentDetail = await adminApi.getApplicationDetail(email);
		} catch (e) {
			if (
				e instanceof AdminApiError &&
				e.status === 404 &&
				auth.demoEnabled &&
				overview.demoApplicantCount === 0
			) {
				viewingStudentEmail = null;
				showToast(
					"Applicant record was from cleared demo data. Reinstate the 500 demo cohort from the Demo menu to inspect details.",
				);
			} else {
				showToast(msgOf(e));
			}
		} finally {
			loadingViewingStudent = false;
		}
	}

	function closeStudentPortfolio() {
		viewingStudentEmail = null;
		viewingStudentDetail = null;
		loadingViewingStudent = false;
	}

	async function handleBulkUpdateStudents(
		emails: string[],
		status: AuditStatus,
	) {
		if (emails.length === 0) return;
		bulkUpdatingStudents = true;
		try {
			const results = await Promise.all(
				emails.map((email) => adminApi.updateReview(email, { status })),
			);
			const updatedViewing = results.find(
				(r) => r.email === viewingStudentEmail,
			);
			if (updatedViewing) {
				viewingStudentDetail = updatedViewing;
			}
			const [ov, appRes] = await Promise.all([
				adminApi.getOverview(selectedCycle),
				adminApi.getApplications(),
			]);
			overview = ov;
			applications = appRes.applications;
			showToast(
				`Updated ${emails.length} ${emails.length === 1 ? "applicant" : "applicants"} to ${status}.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			bulkUpdatingStudents = false;
		}
	}

	async function openPartnerFromStudent(slug: string) {
		pushReturnPoint({
			label: viewingStudentDetail?.name ?? "Student Portfolio",
			kind: "page",
			page: "applications",
			studentEmail: viewingStudentEmail ?? undefined,
		});
		inspectedPartner = null;
		loadingPartner = false;
		activePage = "universities";
		await openPartnerPage(slug);
	}

	async function openPartnerFromMatching(slug: string) {
		pushReturnPoint({
			label: "Matching Console",
			kind: "page",
			page: "matching",
			matchTab,
			matchedLayout,
			matchPartnerSlug,
			matchPage,
		});
		inspectedPartner = null;
		loadingPartner = false;
		activePage = "universities";
		await openPartnerPage(slug);
	}

	async function handleSaveReview(
		email: string,
		payload: {
			status?: AuditStatus;
			goodStanding?: boolean | null;
			statementRating?: number | null;
			notes?: string;
		},
	) {
		savingReview = true;
		try {
			const updated = await adminApi.updateReview(email, payload);
			if (viewingStudentEmail === email) {
				viewingStudentDetail = updated;
			}
			const [ov, appRes] = await Promise.all([
				adminApi.getOverview(selectedCycle),
				adminApi.getApplications(),
			]);
			overview = ov;
			applications = appRes.applications;
			showToast(
				`Saved audit review for ${updated.name} (${updated.status}).`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			savingReview = false;
		}
	}

	// ---- View 3: Partner Universities dossier & seat quotas ----
	async function inspectPartnerDossier(slug: string) {
		loadingPartner = true;
		inspectedPartner = null;
		try {
			inspectedPartner = await adminApi.getUniversityDetail(slug);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			loadingPartner = false;
		}
	}

	async function openPartnerPage(slug: string) {
		viewingPartnerSlug = slug;
		viewingPartnerDetail = null;
		loadingViewingPartner = true;
		if (typeof window !== "undefined") {
			window.scrollTo({ top: 0, behavior: "auto" });
		}
		try {
			viewingPartnerDetail = await adminApi.getUniversityDetail(slug);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			loadingViewingPartner = false;
		}
	}

	function closePartnerPage() {
		viewingPartnerSlug = null;
		viewingPartnerDetail = null;
		loadingViewingPartner = false;
	}

	async function updatePartnerSeatQuota(slug: string, nextSeats: number) {
		const clamped = Math.max(0, Math.min(100, Math.round(nextSeats)));
		savingSeatSlug = slug;
		try {
			const updated = await adminApi.setUniversitySeats(slug, clamped);
			partners = partners.map((p) => (p.slug === slug ? updated : p));
			if (inspectedPartner && inspectedPartner.slug === slug) {
				inspectedPartner = {
					...inspectedPartner,
					seats: updated.seats,
					seatsAssumed: updated.seatsAssumed,
				};
			}
			if (viewingPartnerDetail && viewingPartnerDetail.slug === slug) {
				viewingPartnerDetail = {
					...viewingPartnerDetail,
					seats: updated.seats,
					seatsAssumed: updated.seatsAssumed,
				};
			}
			const [uniRes, ov] = await Promise.all([
				adminApi.getUniversities(),
				adminApi.getOverview(selectedCycle),
			]);
			partnerStats = uniRes.stats;
			overview = ov;
			showToast(
				`Seat quota for ${updated.officialName} saved as ${updated.seats}.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			savingSeatSlug = null;
		}
	}

	// ---- View 2: Bipartite Matching Console ----
	let pendingSimPromise: Promise<AdminSimulationResult | null> | null = null;

	function strategyLabel(mode: AllocationStrategy): string {
		if (mode === "best_fit") return "Cardinality + Best Fit (Hungarian)";
		if (mode === "highest_score") return "Pure Max Score (Hungarian)";
		if (mode === "most_placed") return "Max Placed Only (Hopcroft–Karp)";
		return "Ranked Shortlists (Heap)";
	}

	function resetMatchResultsFilters(tab?: MatchResultTab) {
		if (!tab || tab === "matched") {
			matchSearch = "";
			matchRankFilter = "all";
			matchLockFilter = "all";
			matchPartnerSlug = "all";
			matchMajorFilter = "all";
			matchMinGpa = 0;
			matchSortBy = "score_desc";
		}
		if (!tab || tab === "unplaced") {
			unplacedSearch = "";
			unplacedBottleneck = "all";
			unplacedMajor = "all";
			unplacedSortBy = "gpa_desc";
		}
		if (!tab || tab === "unis") {
			fillSearch = "";
			fillRegion = "all";
			fillStatusFilter = "all";
			fillSortBy = "demand_desc";
		}
		if (!tab || tab === "shortlists") {
			shortlistSearch = "";
			shortlistPartnerSlug = "all";
			shortlistMajor = "all";
			shortlistQuotaFilter = "all";
			shortlistMinGpa = 0;
			shortlistHideEmpty = true;
		}
		matchPage = 1;
	}

	function jumpToPartnerMatched(slug: string, recordReturn = false) {
		if (!simulation || simulation.mode === "shortlists") {
			void openPartnerFromMatching(slug);
			return;
		}
		if (recordReturn) {
			pushReturnPoint({
				label: "Fill Rates",
				kind: "page",
				page: "matching",
				matchTab: "unis",
				matchedLayout,
				matchPartnerSlug,
				matchPage,
			});
		}
		resetMatchResultsFilters("matched");
		matchPartnerSlug = slug;
		matchedLayout = "grouped";
		matchTab = "matched";
		matchPage = 1;
		activePage = "matching";
		const partnerName =
			partners.find((p) => p.slug === slug)?.officialName ??
			simulation.universityFills.find((u) => u.slug === slug)?.name ??
			slug;
		showToast(`Filtered Matched Allocations to ${partnerName}.`);
	}

	async function executeSimulation(
		withAnimation: boolean,
	): Promise<AdminSimulationResult | null> {
		if (overview.totalApplicants === 0) {
			showToast(
				"No applicants in SQLite yet. Load demo applicants or await student submissions.",
			);
			return null;
		}
		if (matchableApplicantsCount === 0) {
			showToast(
				"No submitted applicants are ready for matching (only Draft records exist). Reinstate demo data or verify a submission.",
			);
			return null;
		}

		loadedRunSummary = null;
		runningSim = true;
		if (withAnimation) {
			animOpen = true;
		}

		const req = {
			cycle: selectedCycle,
			weights: { ...weights },
			shortlistLimit,
			compareRunId: 0,
		};

		const promise = adminApi
			.simulate(req)
			.then((res) => {
				simulation = res;
				hasPendingLockChanges = false;
				matchPage = 1;
				if (res.mode === "shortlists") {
					matchTab = "shortlists";
				} else if (matchTab === "shortlists") {
					matchTab = "matched";
				}
				return res;
			})
			.catch((e) => {
				showToast(msgOf(e));
				return null;
			})
			.finally(() => {
				runningSim = false;
			});

		pendingSimPromise = promise;
		if (!animOpen) {
			const res = await promise;
			return res;
		}
		return null;
	}

	async function handleAnimationDone() {
		animOpen = false;
		const res = pendingSimPromise ? await pendingSimPromise : simulation;
		if (res) {
			if (res.mode === "shortlists") {
				showToast(
					`Generated ranked shortlists for ${res.shortlists.length} partners in ${res.solveTimeMs.toFixed(1)} ms.`,
				);
			} else {
				showToast(
					`Matching complete: ${res.placed}/${res.eligibleCount} placed in ${res.solveTimeMs.toFixed(1)} ms.`,
				);
			}
		}
	}

	function resetWeights() {
		weights = { ...DEFAULT_WEIGHT_CONFIG };
		loadedRunSummary = null;
		showToast("Policy weights reset to Balanced defaults.");
	}

	async function openStudentInApplications(email: string) {
		pushReturnPoint({
			label: "Matching Console",
			kind: "page",
			page: "matching",
			matchTab,
			matchedLayout,
			matchPartnerSlug,
			matchPage,
		});
		activePage = "applications";
		await openStudentPortfolio(email);
	}

	async function handleEnableFallbackAndRun() {
		weights = { ...weights, allowUnranked: true };
		await executeSimulation(true);
	}

	function syncFinalizedIntoSimulation() {
		if (!simulation) return;
		const byEmail = new Map(
			finalizedPlacements.map((f) => [f.studentEmail, f]),
		);
		let lockedCount = 0;
		const nextPlacements = simulation.placements.map((p) => {
			const fp = byEmail.get(p.studentEmail);
			if (fp) {
				lockedCount++;
				return {
					...p,
					finalized: true,
					finalizedBy: fp.finalizedBy,
					finalizedAt: fp.finalizedAt,
				};
			}
			return { ...p, finalized: false, finalizedBy: "", finalizedAt: "" };
		});
		const lockedPerSlug = new Map<string, number>();
		for (const fp of finalizedPlacements) {
			lockedPerSlug.set(
				fp.universitySlug,
				(lockedPerSlug.get(fp.universitySlug) ?? 0) + 1,
			);
		}
		const nextFills = simulation.universityFills.map((u) => ({
			...u,
			finalizedSeats: lockedPerSlug.get(u.slug) ?? 0,
		}));
		simulation = {
			...simulation,
			finalizedCount: lockedCount,
			placements: nextPlacements,
			universityFills: nextFills,
		};
	}

	async function handleFinalizePlacement(row: AdminPlacementRow) {
		finalizingEmail = row.studentEmail;
		try {
			const created = await adminApi.finalizePlacement({
				cycle: selectedCycle,
				studentEmail: row.studentEmail,
				universitySlug: row.universitySlug,
				seatLabel: row.seatLabel,
				prefRank: row.prefRank,
				score: row.weight,
			});
			finalizedPlacements = [
				created,
				...finalizedPlacements.filter(
					(f) => f.studentEmail !== created.studentEmail,
				),
			];
			syncFinalizedIntoSimulation();
			hasPendingLockChanges = true;
			void adminApi
				.getOverview(selectedCycle)
				.then((ov) => (overview = ov))
				.catch(() => {});
			showToast(
				`Finalized ${created.studentName || created.studentEmail} at ${created.universityName}. Excluded from next simulation.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			finalizingEmail = null;
		}
	}

	async function handleUnfinalizePlacement(email: string) {
		finalizingEmail = email;
		try {
			const target = finalizedPlacements.find(
				(f) => f.studentEmail === email,
			);
			await adminApi.unfinalizePlacement(email, selectedCycle);
			finalizedPlacements = finalizedPlacements.filter(
				(f) => f.studentEmail !== email,
			);
			syncFinalizedIntoSimulation();
			hasPendingLockChanges = true;
			if (finalizedPlacements.length === 0 && matchLockFilter !== "all") {
				matchLockFilter = "all";
			}
			void adminApi
				.getOverview(selectedCycle)
				.then((ov) => (overview = ov))
				.catch(() => {});
			showToast(
				`Removed finalization for ${target?.studentName || email}. Returned to next simulation pool.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			finalizingEmail = null;
		}
	}

	async function handleClearAllFinalized() {
		if (finalizedPlacements.length === 0) return;
		clearingFinalized = true;
		try {
			const res = await adminApi.clearFinalized(selectedCycle);
			finalizedPlacements = [];
			matchLockFilter = "all";
			syncFinalizedIntoSimulation();
			hasPendingLockChanges = true;
			void adminApi
				.getOverview(selectedCycle)
				.then((ov) => (overview = ov))
				.catch(() => {});
			showToast(
				`Cleared ${res.removed} finalized ${res.removed === 1 ? "placement" : "placements"}. All returned to simulation pool.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			clearingFinalized = false;
		}
	}

	function openPublishReview(targetRunId?: number) {
		publishTargetRunId = targetRunId;
		publishModalOpen = true;
	}

	async function confirmPublishFromModal() {
		publishModalOpen = false;
		await publishCurrentOrSelectedRun(publishTargetRunId);
	}

	async function saveDraftRun() {
		if (weights.mode === "shortlists") {
			showToast(
				"Shortlists is an inspection mode. Switch to an allocation mode to save a run.",
			);
			return;
		}
		savingRun = true;
		try {
			const title =
				runTitleDraft.trim() ||
				`${strategyLabel(weights.mode)} · λ=${weights.pref.toFixed(2)}`;
			const created = await adminApi.saveRun({
				title,
				cycle: selectedCycle,
				weights: { ...weights },
			});
			savedRuns = [created, ...savedRuns];
			loadedRunSummary = created;
			runTitleDraft = created.title;
			if (simulation && simulation.mode === created.mode) {
				simulation = {
					...simulation,
					placements: created.placements,
					unplaced: created.unplaced,
					universityFills:
						created.universityFills ?? simulation.universityFills,
				};
			}
			showToast(`${created.runCode} saved to SQLite Run History.`);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			savingRun = false;
		}
	}

	async function publishCurrentOrSelectedRun(targetRunId?: number) {
		publishingRun = true;
		try {
			let runId = targetRunId;
			if (!runId) {
				if (weights.mode === "shortlists") {
					showToast(
						"Switch to an allocation strategy before publishing nominations.",
					);
					return;
				}
				const title =
					runTitleDraft.trim() ||
					`${strategyLabel(weights.mode)} · Final Publish`;
				const created = await adminApi.saveRun({
					title,
					cycle: selectedCycle,
					weights: { ...weights },
				});
				runId = created.id;
			}
			const published = await adminApi.publishRun(runId);
			const runRes = await adminApi.getRuns();
			savedRuns = runRes.runs;
			if (loadedRunSummary && loadedRunSummary.id === published.id) {
				loadedRunSummary = published;
			}
			showToast(
				`${published.runCode} published! Matched students notified.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			publishingRun = false;
		}
	}

	async function loadSavedRun(
		run: AdminSavedRunSummary,
		returnEntry?: AdminReturnPoint,
	) {
		try {
			const detail = await adminApi.getRunDetail(run.id);
			if (returnEntry) {
				pushReturnPoint(returnEntry);
			}
			weights = { ...detail.weights };
			loadedRunSummary = detail;
			runTitleDraft = detail.title;
			simulation = {
				mode: detail.mode,
				cycle: detail.cycle,
				allowUnranked: detail.allowUnranked,
				weights: detail.weights,
				placed: detail.placed,
				eligibleCount: detail.eligibleCount,
				unplacedCount: detail.unplaced.length,
				hkMax: detail.hkMax,
				firstChoiceCount: detail.firstChoiceCount,
				secondChoiceCount: detail.secondChoiceCount,
				thirdChoiceCount: detail.thirdChoiceCount,
				unrankedCount: detail.unrankedCount,
				firstChoicePct: detail.firstChoicePct,
				avgWeight: detail.avgScore,
				solveTimeMs: 0,
				placements: detail.placements,
				unplaced: detail.unplaced,
				universityFills: detail.universityFills ?? [],
				shortlists: [],
				diff: {
					hasBaseline: false,
					baselineRunId: 0,
					baselineRunCode: "",
					baselineTitle: "",
					placedDelta: 0,
					firstChoiceDelta: 0,
					gainedCount: 0,
					lostCount: 0,
					shiftedCount: 0,
					changes: [],
				},
			};
			selectedCycle = detail.cycle;
			resetMatchResultsFilters();
			matchTab = "matched";
			matchPage = 1;
			activePage = "matching";
			showToast(
				`Loaded ${detail.runCode} (${detail.title}) into Matching Console.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		}
	}

	async function handleDeleteRun(run: AdminSavedRunSummary) {
		deletingRunId = run.id;
		try {
			await adminApi.deleteRun(run.id);
			savedRuns = savedRuns.filter((r) => r.id !== run.id);
			if (loadedRunSummary?.id === run.id) {
				loadedRunSummary = null;
				simulation = null;
			}
			if (comparingRuns && (diffRunA === run.id || diffRunB === run.id)) {
				comparingRuns = false;
			}
			showToast(`Deleted ${run.runCode} (${run.title}).`);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			deletingRunId = null;
		}
	}

	async function openDiffComparison(runA: number, runB?: number) {
		if (savedRuns.length < 2) {
			showToast(
				"Save at least two runs to compare assignments side by side.",
			);
			return;
		}
		const fallbackB = savedRuns.find((r) => r.id !== runA)?.id ?? runA;
		const b = runB && runB !== runA ? runB : fallbackB;
		diffRunA = runA;
		diffRunB = b;
		activePage = "runs";
		comparingRuns = true;
		if (typeof window !== "undefined") {
			window.scrollTo({ top: 0, behavior: "auto" });
		}
		await fetchDiff(runA, b);
	}

	async function fetchDiff(runA: number, runB: number) {
		diffRunA = runA;
		diffRunB = runB;
		loadingDiff = true;
		try {
			diffData = await adminApi.diffRuns(runA, runB);
		} catch (e) {
			showToast(msgOf(e));
			diffData = null;
		} finally {
			loadingDiff = false;
		}
	}

	// ---- CSV Exports ----
	function csvCell(val: unknown): string {
		const s = String(val ?? "");
		if (/[",\n\r]/.test(s)) return `"${s.replace(/"/g, '""')}"`;
		return s;
	}

	function downloadCsv(
		filename: string,
		headers: string[],
		rows: unknown[][],
	) {
		const lines = [
			headers.map(csvCell).join(","),
			...rows.map((r) => r.map(csvCell).join(",")),
		];
		const blob = new Blob([lines.join("\n")], {
			type: "text/csv;charset=utf-8;",
		});
		const url = URL.createObjectURL(blob);
		const a = document.createElement("a");
		a.href = url;
		a.download = filename;
		document.body.appendChild(a);
		a.click();
		document.body.removeChild(a);
		URL.revokeObjectURL(url);
	}

	function exportApplicationsCsv(rows: AdminApplicationSummary[]) {
		downloadCsv(
			`auc_exchange_applicants_${rows.length}.csv`,
			[
				"AUC ID",
				"Name",
				"Email",
				"Level",
				"Standing",
				"Major",
				"GPA",
				"Choice 1",
				"Choice 2",
				"Choice 3",
				"Statement Rating",
				"Prior Abroad",
				"Status",
			],
			rows.map((s) => [
				s.aucId,
				s.name,
				s.email,
				s.level,
				s.standing,
				s.major,
				s.gpa.toFixed(2),
				s.prefNames[0],
				s.prefNames[1],
				s.prefNames[2],
				s.hasStatementRating && s.statementRating !== null
					? s.statementRating.toFixed(1)
					: "Unrated",
				s.prior ? "Prior Abroad" : "First-Time",
				s.status,
			]),
		);
		showToast(`Exported ${rows.length} filtered applicants to CSV.`);
	}

	function exportPartnersCsv(rows: AdminPartnerSummary[]) {
		downloadCsv(
			`auc_partner_universities_${rows.length}.csv`,
			[
				"Slug",
				"University",
				"Short",
				"Country",
				"City",
				"Region",
				"Status",
				"Levels",
				"Host Min GPA",
				"Seats",
				"Seat Source",
				"1st Choice Demand",
				"Total Demand",
				"Terms",
			],
			rows.map((p) => [
				p.slug,
				p.officialName,
				p.shortName,
				p.country,
				p.city,
				p.region,
				p.agreementStatus,
				p.studentLevels.join("/"),
				p.minGpa !== null ? p.minGpa.toFixed(2) : "AUC 2.80*",
				p.seats,
				p.seatsAssumed ? "Default (2)" : "Confirmed",
				p.firstChoiceDemand,
				p.totalDemand,
				p.availableTerms.join("/"),
			]),
		);
		showToast(`Exported ${rows.length} partner universities to CSV.`);
	}

	function exportActiveSimulationCsv() {
		if (!simulation) return;
		const runTag = (
			loadedRunSummary?.runCode ?? `live_${simulation.mode}`
		).toLowerCase();

		if (simulation.mode === "shortlists" || matchTab === "shortlists") {
			const rows: unknown[][] = [];
			for (const sl of filteredShortlists) {
				for (const c of sl.candidates) {
					rows.push([
						sl.name,
						sl.slug,
						sl.country,
						sl.totalSeats,
						c.rank,
						c.rank <= sl.totalSeats ? "In Quota" : "Waitlist",
						c.studentName,
						c.studentAucId,
						c.studentEmail,
						c.studentMajor,
						c.studentGpa.toFixed(2),
						c.score.toFixed(4),
					]);
				}
			}
			downloadCsv(
				`auc_matching_shortlists_${rows.length}.csv`,
				[
					"Partner",
					"Slug",
					"Country",
					"Seats",
					"Rank",
					"Tier",
					"Student",
					"AUC ID",
					"Email",
					"Major",
					"GPA",
					"Fit Score",
				],
				rows,
			);
			showToast(`Exported ${rows.length} shortlist entries to CSV.`);
			return;
		}

		if (matchTab === "unplaced") {
			downloadCsv(
				`auc_${runTag}_unplaced_${filteredUnplaced.length}.csv`,
				[
					"Student Name",
					"AUC ID",
					"Email",
					"Major",
					"GPA",
					"Preferences",
					"Bottleneck",
					"Reason",
				],
				filteredUnplaced.map((u) => [
					u.studentName,
					u.studentAucId,
					u.studentEmail,
					u.studentMajor,
					u.gpa.toFixed(2),
					u.prefsLabel,
					u.bottleneck,
					u.reason,
				]),
			);
			showToast(
				`Exported ${filteredUnplaced.length} unplaced records to CSV.`,
			);
			return;
		}

		if (matchTab === "unis") {
			downloadCsv(
				`auc_${runTag}_fill_rates_${filteredUniversityFills.length}.csv`,
				[
					"University",
					"Slug",
					"Country",
					"Region",
					"Filled Seats",
					"Total Seats",
					"Open Seats",
					"Total Demand",
					"Demand Ratio",
					"Cutoff Score",
				],
				filteredUniversityFills.map((u) => [
					u.name,
					u.slug,
					u.country,
					u.region,
					u.filledSeats,
					u.totalSeats,
					u.leftSeats,
					u.demandCount,
					u.demandRatio.toFixed(2),
					u.cutoffScore !== null ? u.cutoffScore.toFixed(4) : "",
				]),
			);
			showToast(
				`Exported ${filteredUniversityFills.length} university fill rates to CSV.`,
			);
			return;
		}

		downloadCsv(
			`auc_${runTag}_matched_${filteredPlacements.length}.csv`,
			[
				"Run",
				"Cycle",
				"Strategy",
				"Student Name",
				"AUC ID",
				"Email",
				"Major",
				"GPA",
				"Assigned University",
				"University Slug",
				"Seat Slot",
				"Choice Rank",
				"Fit Score",
				"Placement Status",
			],
			filteredPlacements.map((r) => [
				loadedRunSummary?.runCode ?? "LIVE-SIM",
				simulation!.cycle,
				strategyLabel(simulation!.mode),
				r.studentName,
				r.studentAucId,
				r.studentEmail,
				r.studentMajor,
				r.studentGpa.toFixed(2),
				r.universityName,
				r.universitySlug,
				r.seatLabel,
				r.rankLabel,
				r.weight.toFixed(4),
				r.finalized || finalizedEmailSet.has(r.studentEmail)
					? "Finalized"
					: "Simulated",
			]),
		);
		showToast(
			`Exported ${filteredPlacements.length} matched placements to CSV.`,
		);
	}

	async function exportSavedRunCsv(run: AdminSavedRunSummary) {
		exportingRunId = run.id;
		try {
			const detail = await adminApi.getRunDetail(run.id);
			downloadCsv(
				`${detail.runCode.toLowerCase()}_matched_placements.csv`,
				[
					"Run Code",
					"Run Title",
					"Cycle",
					"Strategy",
					"Status",
					"Student Name",
					"AUC ID",
					"Email",
					"Major",
					"GPA",
					"Assigned University",
					"University Slug",
					"Seat Slot",
					"Choice Rank",
					"Fit Score",
				],
				detail.placements.map((r) => [
					detail.runCode,
					detail.title,
					detail.cycle,
					strategyLabel(detail.mode),
					detail.status,
					r.studentName,
					r.studentAucId,
					r.studentEmail,
					r.studentMajor,
					r.studentGpa.toFixed(2),
					r.universityName,
					r.universitySlug,
					r.seatLabel,
					r.rankLabel,
					r.weight.toFixed(4),
				]),
			);
			showToast(
				`Exported ${detail.placements.length} matched placements from ${detail.runCode} to CSV.`,
			);
		} catch (e) {
			showToast(msgOf(e));
		} finally {
			exportingRunId = null;
		}
	}

	function exportDiffCsv(
		diff: AdminRunDiff,
		runA: AdminSavedRunSummary | null,
		runB: AdminSavedRunSummary | null,
	) {
		const tagA = (runA?.runCode ?? `run_${diffRunA}`).toLowerCase();
		const tagB = (runB?.runCode ?? `run_${diffRunB}`).toLowerCase();
		downloadCsv(
			`diff_${tagA}_vs_${tagB}.csv`,
			[
				"Student",
				"Email",
				"Change",
				"Previous Partner",
				"New Partner",
				"Score Delta",
			],
			diff.changes.map((c) => [
				c.studentName,
				c.studentEmail,
				c.changeType,
				c.fromUniName || "Unplaced",
				c.toUniName || "Unplaced",
				c.scoreDelta.toFixed(4),
			]),
		);
		showToast(
			`Exported ${diff.changes.length} placement differences to CSV.`,
		);
	}

	// ---- UI Helpers ----
	function statusBadgeClass(status: string) {
		if (status === "Verified") return "bg-[#f0fdf4] text-[#15803d]";
		if (status === "Ineligible") return "bg-[#fef2f2] text-[#ba1a1a]";
		if (status === "Draft") return "bg-[#eff4ff] text-[#515f74]";
		return "bg-[#fffbeb] text-[#b45309]";
	}

	// Filtered & grouped matching results (pure TS helpers in matchingFilters.ts)
	const hasPendingPolicyChanges = $derived(
		simulation ? weightsDiffer(weights, simulation.weights) : false,
	);

	const finalizedByEmail = $derived.by(() => {
		const map = new Map<string, AdminFinalizedPlacement>();
		for (const f of finalizedPlacements) map.set(f.studentEmail, f);
		return map;
	});
	const finalizedEmailSet = $derived(
		new Set(finalizedPlacements.map((f) => f.studentEmail)),
	);

	const filteredPlacements = $derived.by(() => {
		if (!simulation) return [];
		return filterAndSortPlacements(simulation.placements, {
			search: matchSearch,
			prefRank: matchRankFilter,
			lockFilter: matchLockFilter,
			partnerSlug: matchPartnerSlug,
			major: matchMajorFilter,
			minGpa: matchMinGpa,
			sort: matchSortBy,
		});
	});

	const groupedPlacements = $derived.by(() => {
		if (!simulation) return [];
		return groupPlacementsByPartner(
			filteredPlacements,
			simulation.placements,
			simulation.universityFills,
			partners,
			matchSortBy,
		);
	});

	const filteredUnplaced = $derived.by(() => {
		if (!simulation) return [];
		return filterAndSortUnplaced(simulation.unplaced, {
			search: unplacedSearch,
			bottleneck: unplacedBottleneck,
			major: unplacedMajor,
			sort: unplacedSortBy,
		});
	});

	const filteredUniversityFills = $derived.by(() => {
		if (!simulation) return [];
		return filterAndSortUniversityFills(simulation.universityFills, {
			search: fillSearch,
			region: fillRegion,
			status: fillStatusFilter,
			sort: fillSortBy,
		});
	});

	const filteredShortlists = $derived.by(() => {
		if (!simulation) return [];
		return filterShortlists(simulation.shortlists, {
			search: shortlistSearch,
			partnerSlug: shortlistPartnerSlug,
			major: shortlistMajor,
			quota: shortlistQuotaFilter,
			minGpa: shortlistMinGpa,
			hideEmpty: shortlistHideEmpty,
		});
	});

	// Dynamic filter dropdown / chip options derived from current simulation data
	const matchedPartnerOptions = $derived.by(() => {
		if (!simulation) return [];
		const map = new Map<string, string>();
		for (const p of simulation.placements) {
			if (!map.has(p.universitySlug))
				map.set(p.universitySlug, p.universityName);
		}
		return Array.from(map.entries())
			.map(([slug, name]) => ({ slug, name }))
			.sort((a, b) => a.name.localeCompare(b.name));
	});

	const matchedMajorOptions = $derived.by(() => {
		if (!simulation) return [];
		const set = new Set<string>();
		for (const p of simulation.placements) {
			if (p.studentMajor) set.add(p.studentMajor);
		}
		return Array.from(set).sort();
	});

	const unplacedBottleneckOptions = $derived.by(() => {
		if (!simulation) return [];
		const set = new Set<string>();
		for (const u of simulation.unplaced) {
			if (u.bottleneck) set.add(u.bottleneck);
		}
		return Array.from(set).sort();
	});

	const unplacedMajorOptions = $derived.by(() => {
		if (!simulation) return [];
		const set = new Set<string>();
		for (const u of simulation.unplaced) {
			if (u.studentMajor) set.add(u.studentMajor);
		}
		return Array.from(set).sort();
	});

	const fillRegionOptions = $derived.by(() => {
		if (!simulation) return [];
		const set = new Set<string>();
		for (const u of simulation.universityFills) {
			if (u.region) set.add(u.region);
		}
		return Array.from(set).sort();
	});

	const shortlistMajorOptions = $derived.by(() => {
		if (!simulation) return [];
		const set = new Set<string>();
		for (const sl of simulation.shortlists) {
			for (const c of sl.candidates) {
				if (c.studentMajor) set.add(c.studentMajor);
			}
		}
		return Array.from(set).sort();
	});

	// Active modal cross-links
	const placedCountBySlug = $derived.by(() => {
		const counts: Record<string, number> = {};
		if (!simulation || simulation.mode === "shortlists") return counts;
		for (const p of simulation.placements) {
			counts[p.universitySlug] = (counts[p.universitySlug] ?? 0) + 1;
		}
		return counts;
	});
	const inspectedPartnerPlacedCount = $derived.by(() => {
		if (!inspectedPartner) return 0;
		return placedCountBySlug[inspectedPartner.slug] ?? 0;
	});

	function handleWindowKeydown(e: KeyboardEvent) {
		if (e.key === "Escape" && demoMenuOpen) {
			demoMenuOpen = false;
		}
		if (e.altKey && e.key === "ArrowLeft" && returnStack.length > 0) {
			e.preventDefault();
			goBackOneStep();
			return;
		}
		const tag = (e.target as HTMLElement | null)?.tagName ?? "";
		const inField = ["INPUT", "TEXTAREA", "SELECT"].includes(tag);
		if (
			(e.key === "m" || e.key === "M") &&
			!inField &&
			!e.metaKey &&
			!e.ctrlKey
		) {
			sidebarCollapsed = !sidebarCollapsed;
		}
		if (
			(e.key === "d" || e.key === "D") &&
			!inField &&
			!e.metaKey &&
			!e.ctrlKey
		) {
			toggleDarkMode();
		}
		if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === "k") {
			const input = (document.getElementById("student-search") ??
				document.getElementById("run-search") ??
				document.getElementById(
					"diff-search",
				)) as HTMLInputElement | null;
			if (input) {
				e.preventDefault();
				input.focus();
			}
		}
	}
</script>

<svelte:window onkeydown={handleWindowKeydown} />

<div
	class="min-h-screen bg-canvas text-ink overflow-x-hidden transition-[background-color,color] duration-150 {darkMode
		? 'admin-dark'
		: ''}"
>
	<!-- TOP NAVBAR -->
	<header
		class="fixed top-0 left-0 right-0 h-16 md:h-[72px] bg-sidebar border-b border-hairline z-40 grid grid-cols-[auto_1fr_auto] md:grid-cols-[1fr_auto_1fr] items-center px-3 sm:px-5 md:px-7 gap-2 sm:gap-3 md:gap-4"
	>
		<!-- Left: AUC Logo + Context -->
		<div class="flex items-center gap-2.5 md:gap-3.5 min-w-0">
			<img
				src="/auc-logo.png"
				alt="The American University in Cairo"
				class="h-6 sm:h-7 md:h-9 w-auto max-w-[112px] sm:max-w-none object-contain shrink-0 transition-all {darkMode
					? 'brightness-0 invert opacity-95'
					: ''}"
			/>
			<div class="hidden xl:block h-6 w-px bg-[#c6c6cd] shrink-0"></div>
			<span
				class="hidden xl:inline-block text-[15px] font-semibold text-[#0b1c30] tracking-tight truncate"
			>
				IPSO Exchange
				<span class="text-[#515f74] font-normal">
					/ {NAV_GROUPS.flatMap((g) => g.items).find(
						(i) => i.id === activePage,
					)?.label ?? "Admin"}
				</span>
			</span>
		</div>

		<!-- Center: Interactive Academic Year & Term Dropdown -->
		<div class="flex justify-center min-w-0">
			<div class="relative flex items-center max-w-full">
				<svg
					class="hidden sm:block w-4 h-4 text-[#0b1c30] absolute left-3.5 pointer-events-none"
					viewBox="0 0 24 24"
					fill="none"
					stroke="currentColor"
					stroke-width="1.8"
				>
					<rect x="3" y="4" width="18" height="18" rx="2" />
					<line x1="16" y1="2" x2="16" y2="6" />
					<line x1="8" y1="2" x2="8" y2="6" />
					<line x1="3" y1="10" x2="21" y2="10" />
				</svg>
				<select
					aria-label="Academic Year and Term"
					bind:value={selectedCycle}
					onchange={handleCycleChange}
					class="stitch-select h-9 sm:h-10 md:h-11 max-w-full pl-2.5 sm:pl-10 pr-7 sm:pr-9 bg-[#eff4ff] hover:bg-[#e5eeff] border border-[#c6c6cd]/60 rounded-xl text-xs sm:text-sm font-semibold text-[#0b1c30] shadow-sm focus:outline-none focus:border-black focus:ring-0 cursor-pointer truncate"
				>
					{#each ACADEMIC_CYCLES as cycle (cycle)}
						<option value={cycle}>{cycle}</option>
					{/each}
				</select>
				<svg
					class="w-4 h-4 text-[#515f74] absolute right-2 sm:right-3 pointer-events-none"
					viewBox="0 0 24 24"
					fill="none"
					stroke="currentColor"
					stroke-width="2"
				>
					<polyline points="6 9 12 15 18 9" />
				</svg>
			</div>
		</div>

		<!-- Right: Interactive Demo Controls + Dark Mode Toggle + Profile + Sign Out -->
		<div class="flex items-center justify-end gap-2 sm:gap-2.5 shrink-0">
			{#if auth.demoEnabled}
				<div class="relative shrink-0">
					<button
						type="button"
						onclick={() => (demoMenuOpen = !demoMenuOpen)}
						aria-expanded={demoMenuOpen}
						aria-label="Demo cohort controls"
						title="Manage demo applicant cohort"
						class="h-9 sm:h-10 px-2.5 sm:px-3 rounded-xl border text-xs font-semibold inline-flex items-center gap-1.5 whitespace-nowrap shrink-0 cursor-pointer transition-colors {overview.demoApplicantCount >
						0
							? 'bg-[#fffbeb] border-[#c6c6cd]/50 text-[#b45309]'
							: 'bg-[#fef2f2] border-[#c6c6cd]/50 text-[#ba1a1a]'}"
					>
						<svg
							class="w-3.5 h-3.5 shrink-0"
							viewBox="0 0 24 24"
							fill="none"
							stroke="currentColor"
							stroke-width="2"
						>
							<path d="M12 9v4" />
							<path d="M12 17h.01" />
							<path
								d="M10.29 3.86 1.82 18a2 2 0 0 0 1.71 3h16.94a2 2 0 0 0 1.71-3L13.71 3.86a2 2 0 0 0-3.42 0Z"
							/>
						</svg>
						<span class="hidden lg:inline">
							{overview.demoApplicantCount > 0
								? "Demo (500)"
								: "Demo Cleared"}
						</span>
						<svg
							class="w-3.5 h-3.5 opacity-75"
							viewBox="0 0 24 24"
							fill="none"
							stroke="currentColor"
							stroke-width="2"
						>
							<polyline points="6 9 12 15 18 9" />
						</svg>
					</button>

					{#if demoMenuOpen}
						<button
							type="button"
							aria-label="Close demo controls menu"
							onclick={() => (demoMenuOpen = false)}
							class="fixed inset-0 z-40 cursor-default"
						></button>
						<div
							class="absolute right-0 mt-2 w-72 rounded-2xl bg-white border border-[#c6c6cd]/60 shadow-2xl p-4 space-y-3 z-50"
						>
							<div
								class="flex items-center justify-between gap-2"
							>
								<span
									class="text-xs font-bold uppercase tracking-wider text-[#0b1c30]"
								>
									Demo Stress Cohort
								</span>
								<span
									class="px-2.5 py-0.5 rounded-full text-xs font-semibold whitespace-nowrap {overview.demoApplicantCount >
									0
										? 'bg-[#f0fdf4] text-[#15803d]'
										: 'bg-[#fffbeb] text-[#b45309]'}"
								>
									{overview.demoApplicantCount > 0
										? "Active"
										: "Cleared"}
								</span>
							</div>

							<div
								class="px-3 py-2 rounded-xl bg-[#eff4ff] text-xs text-[#515f74] font-mono-num flex justify-between"
							>
								<span>
									Demo: <strong class="text-[#0b1c30]">
										{overview.demoApplicantCount}
									</strong>
								</span>
								<span>
									Real: <strong class="text-[#0b1c30]">
										{realApplicantCount}
									</strong>
								</span>
							</div>

							<p class="text-xs text-[#515f74] leading-relaxed">
								{overview.demoApplicantCount > 0
									? "Clearing removes only flagged demo rows and preserves real student submissions & saved runs."
									: "Demo cohort is currently cleared. You can reinstate all 500 realistic applicants at any time."}
							</p>

							<div class="flex flex-col gap-2 pt-1">
								{#if overview.demoApplicantCount === 0}
									<button
										type="button"
										disabled={demoBusy}
										onclick={handleSeedDemo}
										class="h-9 px-3.5 rounded-xl bg-[#131b2e] hover:bg-[#1e293b] text-white text-xs font-semibold whitespace-nowrap cursor-pointer disabled:opacity-50"
									>
										{demoBusy
											? "Seeding 500 Applicants…"
											: "Reinstate 500 Demo Applicants"}
									</button>
								{:else}
									<button
										type="button"
										disabled={demoBusy}
										onclick={handleSeedDemo}
										class="h-9 px-3.5 rounded-xl bg-[#eff4ff] hover:bg-[#dce9ff] text-[#0b1c30] text-xs font-semibold whitespace-nowrap cursor-pointer disabled:opacity-50"
									>
										{demoBusy
											? "Working…"
											: "Reset 500 Demo Applicants"}
									</button>
									<button
										type="button"
										disabled={demoBusy}
										onclick={handleClearDemo}
										class="h-9 px-3.5 rounded-xl bg-[#fef2f2] hover:bg-[#fee2e2] text-[#ba1a1a] text-xs font-semibold whitespace-nowrap cursor-pointer disabled:opacity-50"
									>
										Clear Demo Data Only
									</button>
								{/if}
							</div>
						</div>
					{/if}
				</div>
			{/if}

			<button
				type="button"
				onclick={toggleDarkMode}
				aria-label={darkMode
					? "Switch to light mode"
					: "Switch to dark mode"}
				title="Toggle Dark Mode [D]"
				class="h-9 sm:h-10 px-2.5 sm:px-3.5 rounded-xl bg-[#eff4ff] hover:bg-[#e5eeff] border border-[#c6c6cd]/50 text-[#0b1c30] flex items-center gap-2 text-xs sm:text-sm font-semibold cursor-pointer transition-colors shrink-0"
			>
				{#if darkMode}
					<svg
						class="w-4 h-4 text-[#fbbf24]"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="2"
					>
						<circle cx="12" cy="12" r="4" />
						<line x1="12" y1="2" x2="12" y2="4" />
						<line x1="12" y1="20" x2="12" y2="22" />
						<line x1="4.93" y1="4.93" x2="6.34" y2="6.34" />
						<line x1="17.66" y1="17.66" x2="19.07" y2="19.07" />
						<line x1="2" y1="12" x2="4" y2="12" />
						<line x1="20" y1="12" x2="22" y2="12" />
						<line x1="6.34" y1="17.66" x2="4.93" y2="19.07" />
						<line x1="19.07" y1="4.93" x2="17.66" y2="6.34" />
					</svg>
					<span class="hidden lg:inline">Light</span>
				{:else}
					<svg
						class="w-4 h-4 text-[#0b1c30]"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="2"
					>
						<path
							d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"
						/>
					</svg>
					<span class="hidden lg:inline">Dark</span>
				{/if}
			</button>

			<div
				class="flex items-center gap-3 py-1.5 px-1.5 sm:px-3.5 rounded-xl sm:bg-[#f8f9ff] sm:border sm:border-[#c6c6cd]/50"
			>
				<div
					class="w-9 h-9 md:w-10 md:h-10 rounded-full bg-[#dce9ff] border border-[#c6c6cd] flex items-center justify-center text-xs md:text-sm font-bold text-[#0b1c30] shrink-0"
				>
					{auth.initials || "NH"}
				</div>
				<div class="hidden md:flex flex-col text-left">
					<span
						class="text-sm font-semibold text-[#0b1c30] leading-tight"
					>
						{auth.displayName || "Nadia Hassan"}
					</span>
					<span
						class="text-xs font-medium text-[#515f74] leading-tight"
					>
						IPSO Coordinator
					</span>
				</div>
			</div>

			<button
				type="button"
				onclick={() => auth.signOut()}
				aria-label="Sign out"
				title="Sign out"
				class="h-9 sm:h-10 w-9 sm:w-10 rounded-xl bg-[#eff4ff] hover:bg-[#e5eeff] border border-[#c6c6cd]/50 text-[#0b1c30] flex items-center justify-center cursor-pointer transition-colors shrink-0"
			>
				<svg
					class="w-4 h-4"
					viewBox="0 0 24 24"
					fill="none"
					stroke="currentColor"
					stroke-width="2"
				>
					<path d="M9 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h4" />
					<polyline points="16 17 21 12 16 7" />
					<line x1="21" y1="12" x2="9" y2="12" />
				</svg>
			</button>
		</div>
	</header>

	<!-- DESKTOP LEFT SIDEBAR -->
	<aside
		class="hidden md:flex fixed left-0 top-[72px] bottom-0 {sidebarCollapsed
			? 'w-[72px]'
			: 'w-64'} bg-sidebar border-r border-hairline z-30 flex-col justify-between transition-[width] duration-150"
	>
		<div class="py-5 px-3 overflow-y-auto space-y-6">
			{#each NAV_GROUPS as group (group.section)}
				<div>
					{#if !sidebarCollapsed}
						<div
							class="px-3 pb-2 text-xs font-medium text-ink-muted"
						>
							{group.section}
						</div>
					{/if}
					<nav class="flex flex-col gap-1.5">
						{#each group.items as item (item.id)}
							{@const active = activePage === item.id}
							<button
								type="button"
								onclick={() => navigate(item.id, true)}
								title={item.label}
								class="focus-ring w-full flex items-center {sidebarCollapsed
									? 'justify-center px-0 py-2.5'
									: 'gap-3 px-3 py-2.5'} rounded-[8px] text-left transition-[background-color,color] duration-150 cursor-pointer {active
									? 'bg-subtle text-ink font-semibold'
									: 'text-ink-secondary hover:bg-hover hover:text-ink font-medium'}"
							>
								<span
									class="w-8 h-8 rounded-[6px] flex items-center justify-center shrink-0 transition-colors {active
										? 'bg-navy text-navy-ink'
										: 'bg-subtle text-ink'}"
								>
									{#if item.id === "applications"}
										<svg
											class="w-[18px] h-[18px]"
											viewBox="0 0 24 24"
											fill="none"
											stroke="currentColor"
											stroke-width="1.75"
										>
											<path
												d="M17 21v-2a4 4 0 0 0-4-4H5a4 4 0 0 0-4 4v2"
											/>
											<circle cx="9" cy="7" r="4" />
											<path
												d="M23 21v-2a4 4 0 0 0-3-3.87"
											/>
											<path
												d="M16 3.13a4 4 0 0 1 0 7.75"
											/>
										</svg>
									{:else if item.id === "matching"}
										<svg
											class="w-[18px] h-[18px]"
											viewBox="0 0 24 24"
											fill="none"
											stroke="currentColor"
											stroke-width="1.75"
										>
											<circle cx="18" cy="18" r="3" />
											<circle cx="6" cy="6" r="3" />
											<path d="M13 6h3a2 2 0 0 1 2 2v7" />
											<path
												d="M11 18H8a2 2 0 0 1-2-2V9"
											/>
										</svg>
									{:else if item.id === "universities"}
										<svg
											class="w-[18px] h-[18px]"
											viewBox="0 0 24 24"
											fill="none"
											stroke="currentColor"
											stroke-width="1.75"
										>
											<path d="M3 21h18" />
											<path d="M5 21V7l7-4 7 4v14" />
											<path d="M9 21v-6h6v6" />
										</svg>
									{:else}
										<svg
											class="w-[18px] h-[18px]"
											viewBox="0 0 24 24"
											fill="none"
											stroke="currentColor"
											stroke-width="1.75"
										>
											<path
												d="M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8"
											/>
											<path d="M3 3v5h5" />
											<path d="M12 7v5l4 2" />
										</svg>
									{/if}
								</span>

								{#if !sidebarCollapsed}
									<span class="text-[14px] truncate flex-1">
										{item.label}
									</span>
									{#if active}
										<span
											class="w-1.5 h-1.5 rounded-full bg-brass shrink-0"
										></span>
									{/if}
								{/if}
							</button>
						{/each}
					</nav>
				</div>
			{/each}
		</div>

		<div class="p-2.5 border-t border-hairline bg-sidebar">
			<button
				type="button"
				onclick={() => (sidebarCollapsed = !sidebarCollapsed)}
				class="focus-ring w-full flex items-center {sidebarCollapsed
					? 'justify-center px-0'
					: 'justify-between px-3'} h-10 text-ink-secondary hover:bg-hover hover:text-ink rounded-[8px] transition-colors cursor-pointer"
				title="Toggle Sidebar [M]"
			>
				<span class="flex items-center gap-2.5 text-xs font-medium">
					<svg
						class="w-4 h-4 shrink-0 transition-transform {sidebarCollapsed
							? 'rotate-180'
							: ''}"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width="1.8"
					>
						<polyline points="11 17 6 12 11 7" />
						<polyline points="18 17 13 12 18 7" />
					</svg>
					{#if !sidebarCollapsed}
						<span>Collapse Sidebar</span>
					{/if}
				</span>
				{#if !sidebarCollapsed}
					<span class="font-data text-xs text-ink-muted">[M]</span>
				{/if}
			</button>
		</div>
	</aside>

	<!-- MAIN WORKSPACE -->
	<div
		class="pt-16 md:pt-[72px] pb-20 md:pb-8 {sidebarCollapsed
			? 'md:pl-[72px]'
			: 'md:pl-64'} transition-[padding-left] duration-150"
	>
		<main
			class="min-h-[calc(100vh-4.5rem)] bg-canvas px-4 sm:px-6 lg:px-8 pb-8 pt-5 md:pt-6 max-w-[1440px]"
		>
			{#if pageReturnPoint && !inspectedPartner}
				<div
					class="mb-4 px-4 py-2.5 rounded-xl bg-[#e5eeff] border border-[#c6c6cd]/50 flex items-center justify-between gap-2 shadow-sm"
				>
					<button
						type="button"
						onclick={goBackOneStep}
						class="inline-flex items-center gap-2 text-xs sm:text-sm font-semibold text-[#003ea8] hover:underline whitespace-nowrap cursor-pointer"
					>
						<span>&larr;</span>
						<span>Back to {pageReturnPoint.label}</span>
						{#if returnStack.length > 1}
							<span
								class="px-2 py-0.5 rounded-full bg-white text-[#0b1c30] text-xs font-mono-num"
							>
								{returnStack.length} steps
							</span>
						{/if}
					</button>
					<div class="flex items-center gap-2.5 shrink-0">
						<span
							class="hidden sm:inline text-xs font-mono-num text-[#515f74]"
						>
							Alt + &larr;
						</span>
						<button
							type="button"
							onclick={() => (returnStack = [])}
							aria-label="Dismiss return bar"
							class="h-7 w-7 rounded-lg bg-white text-[#515f74] hover:text-[#0b1c30] flex items-center justify-center cursor-pointer text-sm"
						>
							&times;
						</button>
					</div>
				</div>
			{/if}

			{#if backendError}
				<div
					class="mb-5 p-4 rounded-xl bg-[#fef2f2] border border-[#c6c6cd]/40 flex flex-wrap items-center justify-between gap-3"
				>
					<div class="text-xs sm:text-sm font-medium text-[#ba1a1a]">
						Backend Connection Notice: {backendError}
					</div>
					<button
						type="button"
						onclick={refreshAllData}
						class="h-9 px-3.5 rounded-lg bg-white border border-[#c6c6cd]/50 text-xs font-semibold text-[#0b1c30] cursor-pointer"
					>
						Retry Sync
					</button>
				</div>
			{/if}

			<!-- ========================================================= -->
			<!-- VIEW 1: STUDENT APPLICATIONS & ELIGIBILITY                -->
			<!-- ========================================================= -->
			{#if activePage === "applications"}
				<AdminApplicationsSection
					{applications}
					{overview}
					{partners}
					{loadingInitial}
					demoEnabled={auth.demoEnabled}
					{demoBusy}
					{viewingStudentEmail}
					{viewingStudentDetail}
					{loadingViewingStudent}
					{savingReview}
					bulkUpdating={bulkUpdatingStudents}
					onOpenStudent={openStudentPortfolio}
					onCloseStudent={closeStudentPortfolio}
					onSaveReview={handleSaveReview}
					{finalizedByEmail}
					{finalizingEmail}
					onUnfinalizePlacement={handleUnfinalizePlacement}
					onBulkUpdateStatus={handleBulkUpdateStudents}
					onOpenPartner={openPartnerFromStudent}
					onOpenMatching={openMatchingFromApplications}
					onPreviewDoc={(label) =>
						showToast(`Previewing ${label} PDF (demo preview).`)}
					onSeedDemo={handleSeedDemo}
					onClearDemo={handleClearDemo}
					onExportCsv={exportApplicationsCsv}
				/>
			{/if}

			<!-- ========================================================= -->
			<!-- VIEW 2: MATCHING CONSOLE                                  -->
			<!-- ========================================================= -->
			{#if activePage === "matching"}
				<section class="space-y-5">
					<div
						class="flex flex-col lg:flex-row lg:items-end justify-between gap-3.5"
					>
						<div class="min-w-0 space-y-1">
							<h1
								class="font-display text-[28px] sm:text-[32px] leading-tight tracking-[-0.025em] font-semibold text-ink"
								style="text-wrap: balance;"
							>
								Matching Console
							</h1>
							<p
								class="text-sm text-ink-secondary max-w-[68ch]"
								style="text-wrap: pretty;"
							>
								Tune placement priorities, run simulations
								across active partner quotas, and inspect
								student-level rationale before publishing
								offers.
							</p>
						</div>

						<div
							class="flex items-center gap-2.5 flex-wrap shrink-0"
						>
							<button
								type="button"
								aria-expanded={quickGuideOpen}
								onclick={() =>
									(quickGuideOpen = !quickGuideOpen)}
								class="focus-ring h-10 px-3.5 rounded-[8px] border border-hairline bg-surface hover:border-border-strong text-[13px] font-medium text-ink inline-flex items-center gap-2 cursor-pointer"
							>
								<svg
									class="w-4 h-4 text-brass"
									viewBox="0 0 24 24"
									fill="none"
									stroke="currentColor"
									stroke-width="2"
								>
									<circle cx="12" cy="12" r="9" />
									<path
										d="M9.5 9.5a2.5 2.5 0 0 1 5 .5c0 1.5-2.5 2-2.5 3.5"
									/>
									<circle
										cx="12"
										cy="17"
										r="0.6"
										fill="currentColor"
									/>
								</svg>
								<span>Quick Guide</span>
							</button>

							<SaveSnapshotPopover
								bind:title={runTitleDraft}
								saving={savingRun}
								disabled={matchableApplicantsCount === 0}
								onSave={saveDraftRun}
							/>

							<button
								type="button"
								disabled={publishingRun ||
									matchableApplicantsCount === 0}
								onclick={() =>
									openPublishReview(loadedRunSummary?.id)}
								class="focus-ring h-10 px-3.5 rounded-[8px] border border-navy text-navy hover:bg-navy hover:text-navy-ink text-[13px] font-semibold inline-flex items-center transition-[background-color,color] duration-150 whitespace-nowrap cursor-pointer disabled:opacity-45"
							>
								{publishingRun ? "Publishing…" : "Publish…"}
							</button>

							<button
								type="button"
								disabled={runningSim ||
									matchableApplicantsCount === 0}
								onclick={() => executeSimulation(true)}
								class="focus-ring h-10 px-4.5 rounded-[8px] bg-navy hover:bg-navy-hover text-navy-ink text-[13px] font-semibold inline-flex items-center gap-2 whitespace-nowrap cursor-pointer disabled:opacity-45"
							>
								<svg
									class="w-4 h-4"
									viewBox="0 0 24 24"
									fill="currentColor"
								>
									<polygon points="6 4 20 12 6 20 6 4" />
								</svg>
								<span>
									{runningSim ? "Running…" : "Run Simulation"}
								</span>
								{#if hasPendingPolicyChanges || hasPendingLockChanges}
									<span
										class="w-2 h-2 rounded-full bg-brass"
										title="Staged policy or finalization changes not yet simulated"
									></span>
								{/if}
							</button>
						</div>
					</div>

					<MatchingPolicyPanel
						bind:weights
						bind:shortlistLimit
						onResetDefaults={resetWeights}
					/>

					{#if !simulation}
						<div
							class="rounded-[12px] border border-hairline bg-surface p-8 text-center space-y-3.5"
						>
							<h2
								class="font-display text-lg font-semibold text-ink"
							>
								{#if overview.totalApplicants === 0}
									No Applicants Available for Simulation
								{:else if matchableApplicantsCount === 0}
									No Submitted Applicants Ready for Matching ({overview.totalApplicants}
									Draft Only)
								{:else}
									Configure Policy &amp; Run Simulation
								{/if}
							</h2>
							<p
								class="text-xs sm:text-sm text-ink-secondary max-w-xl mx-auto"
							>
								{#if overview.totalApplicants === 0}
									{auth.demoEnabled
										? "Load the 500-applicant demo cohort to benchmark matching, or submit real applications via the Student Portal."
										: "Applicants submitted via the Student Portal will appear here automatically for matching."}
								{:else if matchableApplicantsCount === 0}
									Draft applications do not enter matching
									until submitted. {auth.demoEnabled &&
									overview.demoApplicantCount === 0
										? "You can reinstate the 500-applicant demo cohort anytime or load a previously saved snapshot above."
										: "Have an applicant submit via /apply or load a saved run above."}
								{:else}
									Click Run Simulation above to match active
									applicants against partner seat quotas.
								{/if}
							</p>
							<div
								class="flex flex-wrap items-center justify-center gap-2.5 pt-1"
							>
								{#if auth.demoEnabled && overview.demoApplicantCount === 0}
									<button
										type="button"
										disabled={demoBusy}
										onclick={handleSeedDemo}
										class="focus-ring h-9 px-4 bg-navy hover:bg-navy-hover text-navy-ink rounded-[8px] text-xs sm:text-sm font-semibold whitespace-nowrap cursor-pointer disabled:opacity-50"
									>
										{demoBusy
											? "Seeding 500 Applicants…"
											: overview.totalApplicants === 0
												? "Load 500 Demo Applicants"
												: "Reinstate 500 Demo Applicants"}
									</button>
								{/if}
								{#if matchableApplicantsCount > 0}
									<button
										type="button"
										disabled={runningSim}
										onclick={() => executeSimulation(true)}
										class="focus-ring h-9 px-4 border border-border-strong bg-surface hover:bg-subtle text-ink rounded-[8px] text-xs sm:text-sm font-semibold whitespace-nowrap cursor-pointer disabled:opacity-50"
									>
										Run Simulation ({matchableApplicantsCount}
										active)
									</button>
								{/if}
							</div>
						</div>
					{:else}
						{#if simulation.mode !== "shortlists"}
							<MatchingKpiStrip
								{simulation}
								finalizedCount={finalizedPlacements.length}
							/>
						{/if}

						<MatchingResultsSection
							{simulation}
							{applications}
							{partners}
							bind:matchTab
							bind:matchedLayout
							bind:matchPage
							pageSizeGrouped={MATCH_GROUP_PAGE_SIZE}
							pageSizeFlat={MATCH_PAGE_SIZE}
							{filteredPlacements}
							{groupedPlacements}
							bind:matchSearch
							bind:matchRankFilter
							bind:matchLockFilter
							bind:matchPartnerSlug
							bind:matchMajorFilter
							bind:matchMinGpa
							bind:matchSortBy
							{matchedPartnerOptions}
							{matchedMajorOptions}
							{finalizedPlacements}
							{finalizedEmailSet}
							{finalizingEmail}
							{clearingFinalized}
							{filteredUnplaced}
							bind:unplacedSearch
							bind:unplacedBottleneck
							bind:unplacedMajor
							bind:unplacedSortBy
							{unplacedBottleneckOptions}
							{unplacedMajorOptions}
							{filteredUniversityFills}
							bind:fillSearch
							bind:fillRegion
							bind:fillStatusFilter
							bind:fillSortBy
							{fillRegionOptions}
							{filteredShortlists}
							bind:shortlistSearch
							bind:shortlistPartnerSlug
							bind:shortlistMajor
							bind:shortlistQuotaFilter
							bind:shortlistMinGpa
							bind:shortlistHideEmpty
							{shortlistMajorOptions}
							onExportCsv={exportActiveSimulationCsv}
							onViewInApplications={openStudentInApplications}
							onInspectPartner={(slug) =>
								openPartnerFromMatching(slug)}
							onJumpToPartnerMatched={(slug) =>
								jumpToPartnerMatched(slug, true)}
							onEnableFallbackAndRun={handleEnableFallbackAndRun}
							onResetFilters={(tab) =>
								resetMatchResultsFilters(tab)}
							onFinalizePlacement={handleFinalizePlacement}
							onUnfinalizePlacement={handleUnfinalizePlacement}
							onClearAllFinalized={handleClearAllFinalized}
						/>
					{/if}
				</section>
			{/if}

			<!-- ========================================================= -->
			<!-- VIEW 3: PARTNER UNIVERSITIES & SEAT QUOTAS (155 PARTNERS) -->
			<!-- ========================================================= -->
			{#if activePage === "universities"}
				<AdminPartnersSection
					{partners}
					stats={partnerStats}
					{qsRankings}
					{universityMedia}
					{savingSeatSlug}
					{viewingPartnerSlug}
					{viewingPartnerDetail}
					{loadingViewingPartner}
					{placedCountBySlug}
					canViewPlacedStudents={Boolean(
						simulation && simulation.mode !== "shortlists",
					)}
					onAdjustSeats={updatePartnerSeatQuota}
					onOpenPartner={openPartnerPage}
					onClosePartner={closePartnerPage}
					onViewPlacedStudents={(slug) => {
						pushReturnPoint({
							label: "Partner Universities",
							kind: "page",
							page: "universities",
						});
						closePartnerPage();
						jumpToPartnerMatched(slug, false);
					}}
					onExportCsv={exportPartnersCsv}
				/>
			{/if}

			<!-- ========================================================= -->
			<!-- VIEW 4: SAVED RUNS & AUDIT HISTORY                        -->
			<!-- ========================================================= -->
			{#if activePage === "runs"}
				<AdminSavedRunsSection
					runs={savedRuns}
					loadedRunId={loadedRunSummary?.id ?? null}
					{exportingRunId}
					{deletingRunId}
					{comparingRuns}
					{diffRunA}
					{diffRunB}
					{diffData}
					{loadingDiff}
					onGoToMatching={() => navigate("matching")}
					onLoadRun={(run, fromCompare) =>
						loadSavedRun(
							run,
							fromCompare
								? {
										label: "Run Comparison",
										kind: "page",
										page: "runs",
										diffPair: { a: diffRunA, b: diffRunB },
									}
								: {
										label: "Saved Runs",
										kind: "page",
										page: "runs",
									},
						)}
					onOpenCompare={openDiffComparison}
					onCloseCompare={() => (comparingRuns = false)}
					onSelectDiffRuns={fetchDiff}
					onExportRunCsv={exportSavedRunCsv}
					onExportDiffCsv={exportDiffCsv}
					onDeleteRun={handleDeleteRun}
				/>
			{/if}
		</main>
	</div>

	<!-- MOBILE STICKY BOTTOM NAV -->
	<nav
		class="md:hidden fixed bottom-0 left-0 right-0 h-15 bg-white border-t border-[#c6c6cd]/70 flex items-center justify-around px-2 z-30 shadow-lg"
	>
		{#each MOBILE_TABS as tab (tab.id)}
			{@const active = activePage === tab.id}
			<button
				type="button"
				onclick={() => navigate(tab.id, true)}
				class="flex flex-col items-center justify-center gap-0.5 px-3 py-1 cursor-pointer {active
					? 'text-[#0b1c30] font-semibold'
					: 'text-[#515f74]'}"
			>
				{#if tab.id === "applications"}
					<svg
						class="w-5 h-5"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width={active ? "2" : "1.6"}
					>
						<path d="M17 21v-2a4 4 0 0 0-4-4H5a4 4 0 0 0-4 4v2" />
						<circle cx="9" cy="7" r="4" />
					</svg>
				{:else if tab.id === "matching"}
					<svg
						class="w-5 h-5"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width={active ? "2" : "1.6"}
					>
						<circle cx="18" cy="18" r="3" />
						<circle cx="6" cy="6" r="3" />
						<path d="M13 6h3a2 2 0 0 1 2 2v7" />
						<path d="M11 18H8a2 2 0 0 1-2-2V9" />
					</svg>
				{:else if tab.id === "universities"}
					<svg
						class="w-5 h-5"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width={active ? "2" : "1.6"}
					>
						<path d="M3 21h18" />
						<path d="M5 21V7l7-4 7 4v14" />
					</svg>
				{:else}
					<svg
						class="w-5 h-5"
						viewBox="0 0 24 24"
						fill="none"
						stroke="currentColor"
						stroke-width={active ? "2" : "1.6"}
					>
						<path
							d="M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8"
						/>
						<path d="M3 3v5h5" />
					</svg>
				{/if}
				<span class="text-[11px]">{tab.shortLabel}</span>
			</button>
		{/each}
	</nav>

	<!-- CENTERED PARTNER UNIVERSITY DOSSIER MODAL -->
	<PartnerDossierDrawer
		partner={inspectedPartner}
		loading={loadingPartner}
		savingSeats={savingSeatSlug !== null}
		placedCount={inspectedPartnerPlacedCount}
		backLabel={modalReturnPoint?.label ?? null}
		onBack={goBackOneStep}
		onClose={() => {
			inspectedPartner = null;
			loadingPartner = false;
			clearModalReturns();
		}}
		onAdjustSeats={updatePartnerSeatQuota}
		onViewPlacedStudents={simulation && simulation.mode !== "shortlists"
			? (slug) => {
					if (inspectedPartner) {
						pushReturnPoint({
							label: `${inspectedPartner.shortName || inspectedPartner.officialName} Dossier`,
							kind: "page",
							page: activePage,
							matchTab,
							matchedLayout,
							matchPartnerSlug,
							matchPage,
							partnerSlug: inspectedPartner.slug,
						});
					}
					inspectedPartner = null;
					loadingPartner = false;
					jumpToPartnerMatched(slug, false);
				}
			: undefined}
	/>

	<!-- QUICK GUIDE FLOATING DRAWER -->
	<QuickGuideDrawer
		open={quickGuideOpen}
		onClose={() => (quickGuideOpen = false)}
		onTryEquity={() => {
			const equityPreset = POLICY_PRESETS.find((p) => p.key === "equity");
			if (equityPreset) {
				weights = {
					...weights,
					pref: equityPreset.pref,
					gpa: equityPreset.gpa,
					llm: equityPreset.llm,
					equity: equityPreset.equity,
				};
			}
			activePage = "matching";
			executeSimulation(true);
		}}
		onToggleLayout={() => {
			activePage = "matching";
			matchTab = "matched";
			matchedLayout = matchedLayout === "grouped" ? "roster" : "grouped";
			matchPage = 1;
		}}
		onOpenUnplaced={() => {
			activePage = "matching";
			matchTab = "unplaced";
			matchPage = 1;
		}}
	/>

	<!-- PUBLISH REVIEW CONFIRMATION MODAL -->
	<PublishConfirmModal
		open={publishModalOpen}
		publishing={publishingRun}
		cycle={selectedCycle}
		{simulation}
		loadedRunCode={loadedRunSummary?.runCode ?? null}
		onConfirm={confirmPublishFromModal}
		onClose={() => (publishModalOpen = false)}
	/>

	<!-- CENTERED ROOT-TREE SIMULATION OVERLAY -->
	<TreeLoaderOverlay
		open={animOpen}
		allowUnranked={weights.allowUnranked}
		onDone={handleAnimationDone}
	/>

	<!-- NON-INTRUSIVE TOAST -->
	{#if toastMessage}
		<div
			role="status"
			aria-live="polite"
			class="fixed bottom-18 md:bottom-5 left-4 right-4 md:left-auto md:right-5 bg-ink text-surface px-4 py-2.5 rounded-[8px] text-xs sm:text-sm font-medium z-50 text-center md:text-left"
			style="box-shadow: var(--ds-shadow-floating);"
		>
			{toastMessage}
		</div>
	{/if}
</div>
