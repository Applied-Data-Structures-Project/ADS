// Saved schools, the compare tray and notifications for Group 2's pages.
//
// Saved universities and notifications live on the C++ server (DiscoveryService's
// HashMaps and FIFO Queue, persisted in SQLite). localStorage holds the 3-slot
// compare tray and acts as an offline cache if the C++ server is not running.

import { catalog } from '../explore/catalog.svelte.ts';
import type { PartnerDemand } from '../explore/demand.ts';
import type { UniversityRecord } from '../explore/universities.ts';
import { callServer, ServerError } from './api.ts';

export interface StudentNotification {
	id: number;
	message: string;
	createdAt: string;
	read: boolean;
}

export type SavedSortBy = 'deadline' | 'fit' | 'cost';

export interface ServerRecommendation {
	slug: string;
	name: string;
	country: string;
	city: string;
	region: string;
	fitScore: number;
	eligible: boolean;
	provisional: boolean;
	eligibilityReason: string;
	minGpaHost: number | null;
	estimatedSemesterCostUsd: number;
	withinBudget: boolean;
	deadline: string;
	matchSummary: string;
}

interface StoredDiscovery {
	saved: string[];
	compare: string[];
	notifications: StudentNotification[];
}

interface ServerSavedResponse {
	saved: string[];
}

interface ServerSortedSavedResponse {
	saved: string[];
	sort: string;
	algorithm: string;
	items: ServerRecommendation[];
}

interface ServerNotificationsResponse {
	notifications: StudentNotification[];
	unreadCount: number;
}

interface ServerRecommendationsResponse {
	algorithm: string;
	count: number;
	recommendations: ServerRecommendation[];
}

interface ServerDemandResponse {
	count: number;
	items: PartnerDemand[];
}

/** Real slugs, one per region, used only if the C++ backend is offline on a first visit. */
const OFFLINE_SEED_SAVED = [
	'bocconi-university',
	'sciences-po-institute-d-etudes-politiques-de-paris',
	'aarhus-university',
	'akita-international-university',
	'auburn-university'
];

const MAX_COMPARE = 3;

function storageKey(accountId: string): string {
	return `auc-discovery-v1:${accountId}`;
}

function isNotification(value: unknown): value is StudentNotification {
	const item = value as Partial<StudentNotification> | null;
	return (
		!!item &&
		typeof item.id === 'number' &&
		typeof item.message === 'string' &&
		typeof item.createdAt === 'string' &&
		typeof item.read === 'boolean'
	);
}

function readStored(accountId: string): StoredDiscovery | null {
	if (typeof localStorage === 'undefined') return null;
	try {
		const raw = localStorage.getItem(storageKey(accountId));
		if (!raw) return null;
		const parsed = JSON.parse(raw) as Partial<StoredDiscovery> | null;
		if (!parsed || !Array.isArray(parsed.saved)) return null;

		const saved = parsed.saved.filter((slug): slug is string => typeof slug === 'string');
		const compare = Array.isArray(parsed.compare)
			? parsed.compare
					.filter((slug): slug is string => typeof slug === 'string')
					.slice(0, MAX_COMPARE)
			: [];
		const notifications = Array.isArray(parsed.notifications)
			? parsed.notifications.filter(isNotification)
			: [];

		return { saved, compare, notifications };
	} catch {
		return null;
	}
}

function seedOfflineNotifications(): StudentNotification[] {
	const now = Date.now();
	const hour = 3_600_000;
	return [
		{
			id: 1,
			message: 'Welcome to the AUC exchange portal. Start by exploring partner universities.',
			createdAt: new Date(now - 48 * hour).toISOString(),
			read: true
		},
		{
			id: 2,
			message: 'Review your saved universities before the application deadline.',
			createdAt: new Date(now - 4 * hour).toISOString(),
			read: false
		}
	];
}

class DiscoveryStore {
	savedSlugs = $state<string[]>([]);
	compareSlugs = $state<string[]>([]);
	notifications = $state<StudentNotification[]>([]);
	savedSort = $state<SavedSortBy>('deadline');
	sortedSaved = $state<ServerRecommendation[]>([]);
	savedAlgorithm = $state('cpp-min-heap');
	savedFromServer = $state(false);
	savedLoading = $state(false);
	recommendations = $state<ServerRecommendation[]>([]);
	recommendationsFromServer = $state(false);
	demandBySlug = $state<Record<string, PartnerDemand>>({});
	demandLoaded = $state(false);
	initialized = $state(false);
	serverConnected = $state(false);

	private accountId = '';
	private savedSortSeq = 0;
	private demandPromise: Promise<boolean> | null = null;

	/** The saved schools, in the order they were saved. */
	saved = $derived(catalog.bySlugs(this.savedSlugs));

	/** The schools in the compare tray, in selection order. */
	compare = $derived(catalog.bySlugs(this.compareSlugs));

	unreadCount = $derived(this.notifications.filter((item) => !item.read).length);

	/** Load cached local state (including the compare tray) once per account. */
	init(accountId: string): void {
		if (!accountId) return;
		if (this.initialized && this.accountId === accountId) return;

		this.accountId = accountId;
		const stored = readStored(accountId);
		if (stored) {
			this.savedSlugs = stored.saved;
			this.compareSlugs = stored.compare;
			this.notifications = stored.notifications;
		} else {
			this.savedSlugs = [];
			this.compareSlugs = [];
			this.notifications = [];
		}
		this.initialized = true;
	}

	/** Load saved universities and FIFO notifications from the C++ server. */
	async loadFromServer(accountId: string): Promise<boolean> {
		this.init(accountId);
		try {
			const [savedRes, notifRes] = await Promise.all([
				callServer<ServerSavedResponse>('GET', '/api/saved'),
				callServer<ServerNotificationsResponse>('GET', '/api/notifications')
			]);
			this.savedSlugs = Array.isArray(savedRes.saved) ? savedRes.saved : [];
			this.notifications = Array.isArray(notifRes.notifications) ? notifRes.notifications : [];
			this.serverConnected = true;
			this.persist();
			void this.loadDemand();
			return true;
		} catch {
			// Offline fallback: if nothing was cached yet, populate demo defaults so UI stays usable.
			this.serverConnected = false;
			if (readStored(accountId) === null && this.savedSlugs.length === 0) {
				this.savedSlugs = [...OFFLINE_SEED_SAVED];
				this.notifications = seedOfflineNotifications();
				this.persist();
			}
			return false;
		}
	}

	/** Fetch saved universities sorted in C++ (Min-Heap for deadline, mergeSort for fit/cost). */
	async loadSortedSaved(sort: SavedSortBy = this.savedSort): Promise<boolean> {
		this.savedSort = sort;
		const seq = ++this.savedSortSeq;
		if (!this.savedFromServer) this.savedLoading = true;
		try {
			const res = await callServer<ServerSortedSavedResponse>(
				'GET',
				`/api/saved?sort=${encodeURIComponent(sort)}`
			);
			if (seq !== this.savedSortSeq) return false;
			if (Array.isArray(res.saved)) {
				this.savedSlugs = res.saved;
				this.persist();
			}
			if (Array.isArray(res.items)) {
				this.sortedSaved = res.items;
				this.savedAlgorithm = res.algorithm || 'cpp-min-heap';
				this.savedFromServer = true;
				this.serverConnected = true;
				return true;
			}
			return false;
		} catch {
			if (seq === this.savedSortSeq) {
				this.savedFromServer = false;
			}
			return false;
		} finally {
			if (seq === this.savedSortSeq) {
				this.savedLoading = false;
			}
		}
	}

	/** Fetch top-K unsaved recommendations computed by the C++ Max-Heap (GET /api/recommendations). */
	async loadRecommendations(k = 3): Promise<boolean> {
		try {
			const res = await callServer<ServerRecommendationsResponse>(
				'GET',
				`/api/recommendations?k=${k}`
			);
			if (Array.isArray(res.recommendations)) {
				this.recommendations = res.recommendations;
				this.recommendationsFromServer = true;
				this.serverConnected = true;
				return true;
			}
			return false;
		} catch {
			this.recommendationsFromServer = false;
			return false;
		}
	}

	/** Fetch aggregate partner demand & competitiveness tiers (GET /api/demand). */
	async loadDemand(): Promise<boolean> {
		if (this.demandPromise) return this.demandPromise;
		this.demandPromise = (async () => {
			try {
				const res = await callServer<ServerDemandResponse>('GET', '/api/demand');
				if (Array.isArray(res.items)) {
					const map: Record<string, PartnerDemand> = {};
					for (const item of res.items) {
						if (item && typeof item.slug === 'string') {
							map[item.slug] = item;
						}
					}
					this.demandBySlug = map;
					this.demandLoaded = true;
					this.serverConnected = true;
					return true;
				}
				return false;
			} catch {
				return false;
			} finally {
				this.demandPromise = null;
			}
		})();
		return this.demandPromise;
	}

	demandOf(slug: string): PartnerDemand | null {
		return this.demandBySlug[slug] ?? null;
	}

	/** Re-fetch notifications from GET /api/notifications after backend events (submit, letters, profile). */
	async refreshNotifications(): Promise<void> {
		try {
			const res = await callServer<ServerNotificationsResponse>('GET', '/api/notifications');
			if (Array.isArray(res.notifications)) {
				this.notifications = res.notifications;
				this.serverConnected = true;
				this.persist();
			}
		} catch {
			// Offline: keep current list.
		}
	}

	isSaved(slug: string): boolean {
		return this.savedSlugs.includes(slug);
	}

	/** Returns true when the school is saved after the toggle. Syncs with POST/DELETE /api/saved/<slug>. */
	toggleSaved(slug: string): boolean {
		if (!slug) return false;
		const before = [...this.savedSlugs];
		const beforeSorted = [...this.sortedSaved];
		const wasSaved = before.includes(slug);
		this.savedSlugs = wasSaved ? before.filter((item) => item !== slug) : [...before, slug];
		if (wasSaved) {
			this.sortedSaved = this.sortedSaved.filter((item) => item.slug !== slug);
		}
		this.persist();

		const method = wasSaved ? 'DELETE' : 'POST';
		void callServer<ServerSavedResponse>(method, `/api/saved/${encodeURIComponent(slug)}`)
			.then((res) => {
				if (Array.isArray(res.saved)) {
					this.savedSlugs = res.saved;
					this.serverConnected = true;
					this.persist();
					void this.loadSortedSaved(this.savedSort);
					void this.loadRecommendations();
				}
			})
			.catch((e) => {
				// Roll back only on an explicit server refusal (not when offline with status 0).
				if (e instanceof ServerError && e.status > 0) {
					this.savedSlugs = before;
					this.sortedSaved = beforeSorted;
					this.persist();
				}
			});

		return !wasSaved;
	}

	isCompared(slug: string): boolean {
		return this.compareSlugs.includes(slug);
	}

	/**
	 * Returns true when the school is in the tray after the toggle.
	 * Returns false when it was removed, or when the tray is already full.
	 */
	toggleCompare(slug: string): boolean {
		if (!slug) return false;
		if (this.compareSlugs.includes(slug)) {
			this.compareSlugs = this.compareSlugs.filter((item) => item !== slug);
			this.persist();
			return false;
		}
		if (this.compareSlugs.length >= MAX_COMPARE) return false;
		this.compareSlugs = [...this.compareSlugs, slug];
		this.persist();
		return true;
	}

	clearCompare(): void {
		this.compareSlugs = [];
		this.persist();
	}

	notify(message: string): void {
		const trimmed = message.trim();
		if (!trimmed) return;
		const id = Math.max(0, ...this.notifications.map((item) => item.id)) + 1;
		this.notifications = [
			...this.notifications,
			{ id, message: trimmed, createdAt: new Date().toISOString(), read: false }
		];
		this.persist();

		void callServer<ServerNotificationsResponse>('POST', '/api/notifications', { message: trimmed })
			.then((res) => {
				if (Array.isArray(res.notifications)) {
					this.notifications = res.notifications;
					this.serverConnected = true;
					this.persist();
				}
			})
			.catch(() => {
				// Keep optimistic local notification when offline.
			});
	}

	markAllRead(): void {
		const before = this.notifications;
		this.notifications = this.notifications.map((item) => ({ ...item, read: true }));
		this.persist();

		void callServer<ServerNotificationsResponse>('POST', '/api/notifications/read-all')
			.then((res) => {
				if (Array.isArray(res.notifications)) {
					this.notifications = res.notifications;
					this.serverConnected = true;
					this.persist();
				}
			})
			.catch((e) => {
				if (e instanceof ServerError && e.status > 0) {
					this.notifications = before;
					this.persist();
				}
			});
	}

	/** Marks the first unread notification, the one at the front of the queue. */
	markOldestRead(): void {
		const index = this.notifications.findIndex((item) => !item.read);
		if (index < 0) return;
		const before = this.notifications;
		this.notifications = this.notifications.map((item, i) =>
			i === index ? { ...item, read: true } : item
		);
		this.persist();

		void callServer<ServerNotificationsResponse>('POST', '/api/notifications/read-oldest')
			.then((res) => {
				if (Array.isArray(res.notifications)) {
					this.notifications = res.notifications;
					this.serverConnected = true;
					this.persist();
				}
			})
			.catch((e) => {
				if (e instanceof ServerError && e.status > 0) {
					this.notifications = before;
					this.persist();
				}
			});
	}

	private persist(): void {
		if (!this.accountId || typeof localStorage === 'undefined') return;
		try {
			localStorage.setItem(
				storageKey(this.accountId),
				JSON.stringify({
					saved: this.savedSlugs,
					compare: this.compareSlugs,
					notifications: this.notifications
				})
			);
		} catch {
			// Storage blocked or full: the lists still work for this visit.
		}
	}
}

export const discovery = new DiscoveryStore();

export type { UniversityRecord };
