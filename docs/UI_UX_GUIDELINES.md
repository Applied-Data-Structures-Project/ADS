# AUC Exchange Matcher — UI/UX Overhaul Guidelines

**Design Direction:** *Editorial Institutional Precision* (`Operate` Mode)  
**Primary Benchmark References:** Mercury (`demo.mercury.com` `--ds-*` token & table discipline), Linear (LCH perceptual contrast & Inverted-L quiet chrome), Anthropic `frontend-design`, Vercel Web Interface Guidelines, Impeccable (`pbakaus/impeccable`), `anti-vibecoded-ui`, and `taste-skill`.  
**Scope:** Governs the overhaul of the **Matching Dashboard** (`frontend/src/routes/admin/+page.svelte` & `frontend/src/routes/layout.css`) first, then scales uniformly to the Student (`frontend/src/routes/(student)/`) and Faculty (`frontend/src/routes/(faculty)/`) portals.

---

## 1. Current-State Diagnosis: Why It Feels "Vibecoded" & Unexplanatory

An audit of the current frontend (`frontend/src/routes/layout.css`, `frontend/src/routes/admin/+page.svelte`, `frontend/src/lib/components/student/AppShell.svelte`, and `frontend/src/lib/components/BipartiteMatchModal.svelte`) identified six root causes behind the generic feel and high cognitive load for new exchange coordinators:

| Area | Current Implementation Defect | User & Visual Harm | Target Remedy |
| :--- | :--- | :--- | :--- |
| **Token & Theme Architecture** | `frontend/src/routes/layout.css` (lines 121–585) uses ~460 lines of `.admin-dark .bg-\[\#f8f9ff\]` class-override hacks patching hardcoded Tailwind arbitrary hex utilities (`bg-[#eff4ff]`, `border-[#c6c6cd]/40`, `.stitch-select`). | Brittle specificity wars; inconsistent dark-mode contrast; impossible to evolve surfaces systematically across portals. | Replace arbitrary hexes and `.admin-dark` hacks with Tailwind v4 `@theme` + semantic `--ds-*` tokens scoped cleanly to light/dark themes. |
| **Container & Surface Soup** | Every header bar, filter well, tab track, KPI block, and nested panel uses `#eff4ff` / `#dce9ff` with `rounded-xl`/`rounded-2xl`, `border`, and `shadow-sm` stacked 3–4 boxes deep. | "Carditis" visual fatigue; identical baby-blue wash obscures hierarchy between navigation, controls, and actual student/partner data. | Adopt Mercury/Linear surface discipline: warm limestone canvas, hairline `1px` alpha dividers (`box-shadow: none`), and a strict `<= 2` box nesting cap. |
| **Typography & Chrome Ornaments** | Flat `Inter`-only scale across headings, controls, and numbers; pervasive tracked-out `ALL-CAPS` eyebrows (`tracking-wider uppercase`) and saturated `rounded-full` status pill soup. | Reads like a generic AI-generated SaaS template rather than an authoritative university exchange governance tool. | Introduce a deliberate 3-tier pairing (Editorial Display Serif + Grotesque UI Sans + `tabular-nums` Data Mono), normal-case table headers, and `4px` calm alpha-bordered status flags. |
| **Unframed Algorithmic Jargon** | Primary UI controls expose raw CS terminology (`C++ Allocation Strategy`, `Hungarian O(K³)`, `Hopcroft-Karp O(E√V)`, `HK Max ν=412`, `SQLite applicants`) directly to non-technical IPSO officers. | Intimidates first-time coordinators who think in terms of placement rates, choice rank, fairness, and seat quotas—while still needing CS transparency for ADS evaluators. | Use **"Human-First, Algorithm-Backed"** progressive disclosure: plain-English coordinator labels + 1-line trade-off summaries on primary controls, with an on-demand `Under the Hood` inspector. |
| **Opaque Weight Sliders** | Four raw `0.00–1.00` range sliders (`Preference`, `GPA`, `Statement`, `Equity`) give no visual feedback on their normalized blend (`w_i / Σw`). | Coordinators cannot tell how much a `0.65` slider actually dominates when other sliders are moved, leading to trial-and-error tuning. | Render a live **100% Normalized Weight-Share Bar** (`w_i / Σw`) directly above the sliders alongside 1-click policy presets. |
| **Unexplained Outcomes & Dummy Graph** | Matched rows show only a single `0.874` scalar without factor attribution; `BipartiteMatchModal.svelte` animates `Math.random()` dummy nodes disconnected from real cohort data. | Users cannot audit *why* a student won/lost a seat, and the modal teaches nothing about real cohort bottlenecks. | Join existing in-memory `applications` + `placements` + `universityFills` client-side (zero backend overhaul) for inline attribution and real sampled bipartite visualization. |

---

## 2. Visual Direction: "Editorial Institutional Precision" (`Operate` Mode)

### Core Aesthetic Thesis
Combine **Mercury's warm financial clarity** (crisp neutral sheets, `tabular-nums` precision, calm status flags) with **Linear's quiet Inverted-L chrome** (perceptual luminance contrast, pixel-aligned hairline navigation, zero wasted frame weight) and subtle **AUC Cairo architectural warmth** (warm limestone canvas + deep Mediterranean navy + restrained antique brass reserved as our single signature accent).

### Operating Mode Contract (`Operate` First)
Per Impeccable's `Operate` mode specification:
- *"Someone who uses tools like this one should know where everything is before they notice the world."*
- The visual identity lends **exactly four things**: **Type**, **Palette**, **Density**, and **One Signature Move** (the AUC Brass preference/published seal and normalized policy share bar).
- **Zero thematic costume:** Never replace standard sortable tables, segmented controls, search inputs, or drawers with novelty layouts or blocking product tours.

### Perceptual Color & Surface Token Architecture

Inspired by Linear's LCH perceptual contrast model and Mercury's `--ds-*` surface layering, every color is a semantic variable. **Never use arbitrary hex Tailwind utilities (`bg-[#eff4ff]`) in Svelte templates.**

#### Surface & Ink Tokens

| Semantic Token | Light Mode ("Cairo Limestone & Deep Ink") | Dark Mode ("Obsidian Slate & Parchment") | Structural Role |
| :--- | :--- | :--- | :--- |
| `--ds-bg-canvas` | `#F4F3EF` | `#0E1017` | Outer workspace canvas behind main sheets |
| `--ds-bg-sidebar` | `#FAF9F6` | `#12151E` | Quiet Inverted-L top bar & left navigation rail |
| `--ds-bg-surface` | `#FFFFFF` | `#161A24` | Primary data sheets, KPI strip, Policy Studio, tables |
| `--ds-bg-floating` | `#FFFFFF` | `#1E2330` | Elevated drawers, modals, popovers, dropdown menus |
| `--ds-bg-subtle` | `rgba(20, 28, 46, 0.045)` | `rgba(226, 224, 216, 0.055)` | Active sidebar item pill, segmented control tracks, input rest fill |
| `--ds-bg-hover` | `rgba(20, 28, 46, 0.03)` | `rgba(226, 224, 216, 0.04)` | Table row hover, subtle button hover |
| `--ds-border-hairline` | `rgba(20, 28, 46, 0.10)` | `rgba(226, 224, 216, 0.10)` | Primary `1px` panel dividers & table row rules |
| `--ds-border-strong` | `rgba(20, 28, 46, 0.20)` | `rgba(226, 224, 216, 0.20)` | Input borders, focused controls, floating modal edges |
| `--ds-ink-primary` | `#141C2E` | `#F2F0EA` | Headings, primary data values, active nav labels |
| `--ds-ink-secondary` | `#4B5568` | `#A7ADB9` | Secondary descriptions, sub-labels, inactive tabs |
| `--ds-ink-muted` | `#6B7487` | `#7C8394` | Table column headers, helper captions, timestamps |

#### Institutional & Semantic State Accents

| Semantic Token | Light Mode | Dark Mode | Strict Usage Rule |
| :--- | :--- | :--- | :--- |
| `--ds-accent-navy` | `#1B365D` | `#6B93D6` | Primary CTAs (`Publish Results`, `Run Simulation`), active focus rings, policy bar segments |
| `--ds-accent-navy-hover` | `#132744` | `#84A7E0` | Must **increase** contrast/prominence on hover (never fade) |
| `--ds-accent-brass` | `#9A7029` | `#D4A853` | **Chanel Restraint Accent (1 place):** `1st Choice` match seal, `Published` run badge, active lifecycle step dot |
| `--ds-status-success` | `#0D6E47` | `#4CC38A` | Matched capacity, HK optimal status, positive `+Δ` delta |
| `--ds-status-warning` | `#945B10` | `#F0B45A` | Unranked fallback match, default/unconfirmed seat warning |
| `--ds-status-critical` | `#A62436` | `#F27D8E` | Unplaced applicant, quota full, ineligible flag, negative `−Δ` delta |

#### Tailwind v4 `@theme` Implementation Boilerplate (`frontend/src/routes/layout.css`)

```css
@import 'tailwindcss';

:root,
[data-theme='light'] {
  color-scheme: light;
  --ds-bg-canvas: #f4f3ef;
  --ds-bg-sidebar: #faf9f6;
  --ds-bg-surface: #ffffff;
  --ds-bg-floating: #ffffff;
  --ds-bg-subtle: rgba(20, 28, 46, 0.045);
  --ds-bg-hover: rgba(20, 28, 46, 0.03);
  --ds-border-hairline: rgba(20, 28, 46, 0.10);
  --ds-border-strong: rgba(20, 28, 46, 0.20);
  --ds-ink-primary: #141c2e;
  --ds-ink-secondary: #4b5568;
  --ds-ink-muted: #6b7487;
  --ds-accent-navy: #1b365d;
  --ds-accent-navy-hover: #132744;
  --ds-accent-brass: #9a7029;
  --ds-status-success: #0d6e47;
  --ds-status-warning: #945b10;
  --ds-status-critical: #a62436;
  --ds-shadow-floating:
    0 0 0 1px rgba(20, 28, 46, 0.08),
    0 8px 20px -4px rgba(20, 28, 46, 0.10),
    0 2px 6px -1px rgba(20, 28, 46, 0.05);
}

html.admin-dark,
[data-theme='dark'] {
  color-scheme: dark;
  --ds-bg-canvas: #0e1017;
  --ds-bg-sidebar: #12151e;
  --ds-bg-surface: #161a24;
  --ds-bg-floating: #1e2330;
  --ds-bg-subtle: rgba(226, 224, 216, 0.055);
  --ds-bg-hover: rgba(226, 224, 216, 0.04);
  --ds-border-hairline: rgba(226, 224, 216, 0.10);
  --ds-border-strong: rgba(226, 224, 216, 0.20);
  --ds-ink-primary: #f2f0ea;
  --ds-ink-secondary: #a7adb9;
  --ds-ink-muted: #7c8394;
  --ds-accent-navy: #6b93d6;
  --ds-accent-navy-hover: #84a7e0;
  --ds-accent-brass: #d4a853;
  --ds-status-success: #4cc38a;
  --ds-status-warning: #f0b45a;
  --ds-status-critical: #f27d8e;
  --ds-shadow-floating:
    0 0 0 1px rgba(226, 224, 216, 0.12),
    0 12px 28px -4px rgba(0, 0, 0, 0.45),
    0 4px 10px -2px rgba(0, 0, 0, 0.30);
}

@theme inline {
  --color-canvas: var(--ds-bg-canvas);
  --color-sidebar: var(--ds-bg-sidebar);
  --color-surface: var(--ds-bg-surface);
  --color-floating: var(--ds-bg-floating);
  --color-subtle: var(--ds-bg-subtle);
  --color-hover: var(--ds-bg-hover);
  --color-hairline: var(--ds-border-hairline);
  --color-border-strong: var(--ds-border-strong);
  --color-ink: var(--ds-ink-primary);
  --color-ink-secondary: var(--ds-ink-secondary);
  --color-ink-muted: var(--ds-ink-muted);
  --color-navy: var(--ds-accent-navy);
  --color-brass: var(--ds-accent-brass);
}
```

---

## 3. Three-Tier Typography & Micro-Typography System

Following Mercury's editorial authority + Linear's optical precision, typography is split across three deliberate functional roles:

| Tier | Font Stack | Sizes & Tracking | Strict Scope |
| :--- | :--- | :--- | :--- |
| **1. Display Serif** | `'Newsreader', 'Source Serif 4', 'Iowan Old Style', Georgia, serif` | Page H1: `26–28px / 1.15` (`-0.025em`)<br>KPI Figures: `28–32px / 1.1` (`-0.03em`, `tabular-nums`)<br>Dossier Titles: `20–22px / 1.2` | Page titles, student/partner dossier headers, and single-glance KPI numbers only. Never used on buttons, table rows, or form inputs. |
| **2. UI Grotesque** | `'Plus Jakarta Sans', 'Geist', -apple-system, BlinkMacSystemFont, sans-serif` | Nav & Body: `13.5–14px / 1.45`<br>Section Titles: `15–16px / 1.3` (`font-semibold`)<br>Table Headers: `12.5px / 1.3` (**normal-case**, `font-medium`) | Navigation, buttons, dropdowns, filters, prose explanations, and table headers/entity names. |
| **3. Data Monospace** | `'JetBrains Mono', 'Geist Mono', ui-monospace, monospace` | Metrics & IDs: `12–13px / 1.4` (`font-variant-numeric: tabular-nums`) | **Strictly data:** AUC IDs (`900214812`), GPAs (`3.88`), Fit Scores (`0.941`), seat ratios (`2 / 2`), run codes (`RUN-04`), and Under-the-Hood formulas. Never used as decorative tech labels. |

### Mandatory Micro-Typography Rules
1. **No Ubiquitous Tracked-Out `ALL-CAPS` Eyebrows:** Replace uppercase micro-labels above every card/input (`tracking-wider uppercase`) with crisp normal-case `12px–12.5px` medium-weight labels (`text-ink-muted`). Reserve uppercase exclusively for genuine 2–4 letter codes (`GPA`, `AUC`, `ID`, `HK`).
2. **Tabular Numerals Everywhere:** Every KPI, score, percentage, seat counter, and table numeric cell must apply `font-variant-numeric: tabular-nums`.
3. **Dark-Surface 3-Axis Optical Compensation:** In dark mode (`[data-theme='dark']`), thin fonts bloom or thin out. Apply slightly increased line-height (`+0.03`), `+0.005em` letter-spacing on body text, and avoid ultra-light (`< 400`) weights on dark surfaces.
4. **Punctuation & Rag Discipline (Vercel WIG):**
   - Use `text-wrap: balance` on headings and `text-wrap: pretty` on explanatory copy (`max-width: 72ch`).
   - Use true typographic minus `−` (U+2212, never hyphen `-`) for negative deltas (`−4 placed`), and true ellipsis `…` (`Saving…`, `Rename…`), never `...`.
   - Every flex/grid child wrapping text that can overflow (`studentName`, `universityName`, `major`) must carry `min-w-0` + `truncate`.

---

## 4. Surface Discipline, Elevation & Anti-Vibecoding Ban List

### Core Craft Rules
1. **Declare Elevation ONCE:** Workspace containers on the canvas (`Policy Studio`, `KPI Sheet`, `Results Table`) use a `1px solid var(--ds-border-hairline)` border and **`box-shadow: none`**. Multi-layer shadows (`--ds-shadow-floating`) are reserved **exclusively** for floating overlays (modals, drawers, dropdown menus, quick-guide popovers).
2. **Strict Nesting Cap (`<= 2` Boxes Deep):** Group controls and stats using a `4px` spacing rhythm (`4, 6, 8, 12, 16, 20, 24, 32px`) and full-bleed internal `1px` hairlines—never nest bordered cards inside bordered cards.
3. **Concentric Radius Hierarchy:**
   - `4px`: Calm status flags (`1st Choice`, `Fallback`, `Quota Full`) and inline code/run badges.
   - `8px`: Buttons, form inputs, `<select>`, segmented tabs, sidebar items.
   - `12px`: Top-level workspace sheets, floating drawers, modals.
   - `9999px` (pill): Reserved **only** for compact numeric count chips or primary floating action buttons—**never** for status tags in tables.
4. **Calm Alpha-Bordered Status Flags (Anti-Pill-Soup):** Following Mercury's `"Failed"` badge anatomy, status flags in tables use a **transparent background** (`bg-transparent`), `4px` corner radius, `1px solid` 24–32% alpha border of the semantic color, `2px 7px` tight padding, `12px` medium text, and an explicit text/icon cue (never color alone).

### Hard Ban vs. Enforce Matrix

| Dimension | BAN (Vibecoded / AI-Slop Tells) | ENFORCE (High-Craft Standard) |
| :--- | :--- | :--- |
| **Palette & Gradients** | Baby-blue `#eff4ff` / `#dce9ff` wash; unexplained violet/purple gradients; gradient hero text; 460-line `.admin-dark` override sheets. | Semantic `--ds-*` tokens; warm limestone light / obsidian dark neutrals; deep AUC Navy + restrained AUC Brass. |
| **Containers** | 4-card KPI grids floating above bordered filter boxes; card-in-card nesting (`> 2` levels); `1px` border + `shadow-sm` combined; `border-l-4` accent bars on rounded cards. | Single hairline-divided KPI sheet; full-bleed `1px` internal dividers; `box-shadow: none` on resting panels. |
| **Badges & Pills** | Saturated opaque `rounded-full` pills (`bg-[#f0fdf4]`, `bg-[#fef2f2]`) crowding every table row; `A · B · C` middle-dot strings everywhere. | `4px` transparent-fill alpha-bordered status flags; clean tabular columns separated by whitespace. |
| **Typography** | `Inter`-only flat hierarchy; tracked `ALL-CAPS` eyebrows above every block; single-word italic color highlights inside headlines; decorative monospace labels. | Display Serif + UI Grotesque + strict Data Mono; normal-case `12.5px` table headers; `tabular-nums` on all numbers. |
| **Controls & Motion** | `transition: all`; buttons fading opacity on hover; `outline: none` without `:focus-visible`; native `<select>` lacking dark `background-color` + `color`; disabled submit buttons hiding errors. | Explicit `transition-[background-color,border-color,color,transform] duration-150`; hover **increases** contrast; `:focus-visible` 2px navy ring; `prefers-reduced-motion`. |

### Concrete Before vs. After Refactor Pattern

```svelte
<!-- BEFORE (Current admin/+page.svelte vibecoded pattern: arbitrary hexes, card-in-card, pill soup) -->
<div class="bg-white rounded-2xl shadow-sm border border-[#c6c6cd]/40 overflow-hidden">
  <div class="px-4 py-3.5 bg-[#eff4ff] border-b border-[#c6c6cd]/30">
    <span class="px-3 py-1 rounded-full bg-[#f0fdf4] text-[#15803d] text-xs font-semibold">1st Choice</span>
  </div>
</div>

<!-- AFTER (Compliant Editorial Institutional Precision pattern) -->
<section class="rounded-xl border border-hairline bg-surface">
  <header class="flex items-center justify-between gap-4 border-b border-hairline px-5 py-3.5">
    <span class="inline-flex items-center gap-1.5 rounded-[4px] border border-[color:color-mix(in_srgb,var(--ds-accent-brass)_30%,transparent)] px-2 py-0.5 text-xs font-medium text-brass">
      1st Choice
    </span>
  </header>
</section>
```

---

## 5. Matching Dashboard UX Blueprint (`Operate-First` + Zero-Backend-Overhaul Explainability)

### Information Architecture & Allocation Lifecycle

```mermaid
flowchart LR
  S1["1. Audit Cohort"] --> S2["2. Confirm Partner Seats"]
  S2 --> S3["3. Tune Policy & Simulate"]
  S3 --> S4["4. Inspect Diffs & Publish"]
```

### Desktop Layout Wireframe (`1440px` Inverted-L Frame)

```text
+------------------------------------------------------------------------------------+
| [AUC] IPSO Exchange / Matching Console   [2026-27 Fall v]   [? Guide] [Theme] [Save Draft] [Publish] |
+------------------+-----------------------------------------------------------------+
| EXCHANGE OPS     | [1. Cohort: 412 ok] -> [2. Seats: 155 unis] -> [3. Policy] -> [4. Publish] (36px rail)
|  Applications    +-----------------------------------------------------------------+
| > Matching       | Matching Console                                 RUN-04 Draft   |
|  Partners        |                                                                 |
|                  | +-- Policy Studio (1px hairline, shadow: none) ---------------+ |
| GOVERNANCE       | | Objective: [Maximize Placed + Best Fit v]  [Under the Hood]   | |
|  Saved Runs      | | Presets: [Balanced] [Choice-First] [Merit] [First-Time Eq]    | |
|                  | | Share: [==== Choice 39% ====|== GPA 27% ==|= Stmt 21% =|12%] | |
|                  | | Sliders: Choice | GPA | Statement | First-Time   [Fallback]   | |
|                  | +---------------------------------------------------------------+ |
|                  | +-- Single-Sheet KPI Strip (4 hairline columns, NO 4 cards) ----+ |
|                  | | 385 / 412 Placed   | 68.4% 1st Choice | 0.874 Avg Fit | 27 Unplaced |
|                  | +---------------------------------------------------------------+ |
|                  | +-- Results Sheet: [Matched] [Unplaced] [Fill Rates] [Graph] ---+ |
|                  | | Search / Rank Filter / Partner Filter / Sort                  | |
|                  | | Student | Major | Assigned Partner | Pref | GPA | Fit Score   | |
|                  | | > Click any row -> Inline 4-factor score attribution bar      | |
|                  | +---------------------------------------------------------------+ |
+------------------+-----------------------------------------------------------------+
```

### 1. Zero-Clutter Onboarding (Balanced for Power Users & New Coordinators)
- **Slim `36px` Inline Lifecycle Rail:** Sits quietly at the top of the workspace showing live state across all 4 operational steps (`Audit Cohort → Confirm Partner Seats → Tune Policy → Compare & Publish`). Clicking steps 1, 2, or 4 navigates directly; step 3 highlights the active Matching Console. Zero banner height bloat.
- **On-Demand `? Quick Guide` Floating Drawer (Mercury Pattern):** Starts collapsed (`localStorage` key `auc-admin-guide:v1`) so experienced officers land directly in `Operate` mode. Clicking `? Quick Guide` opens a non-blocking floating card in the bottom-right with 3 interactive learning actions (apply a policy preset, inspect an unplaced bottleneck, open the Under-the-Hood math view) without dimming or locking the page.

### 2. "Human-First, Algorithm-Backed" Progressive Disclosure Copy Map

| Internal Backend Value | Primary UI Label (Coordinator-First) | 1-Line Plain-English Trade-Off Subtitle | `Under the Hood` Inspector Detail (CS Rigor) |
| :--- | :--- | :--- | :--- |
| `best_fit` | **Maximize Placed + Best Fit** | Fills as many partner seats as possible first, then maximizes student fit among ties. | Two-phase: Hopcroft–Karp cardinality ceiling + Hungarian `O(K³)` with cardinality bonus. |
| `highest_score` | **Highest Average Fit Score** | Prioritizes top-scoring matches even if total seats placed drops slightly. | Pure maximum-weight bipartite matching via Hungarian `O(K³)` without placement bonus. |
| `most_placed` | **Maximum Total Placements** | Treats all eligible preference edges equally to maximize headcount abroad. | Unweighted maximum cardinality via Hopcroft–Karp `O(E√V)`. |
| `shortlists` | **Partner Candidate Shortlists** | Ranks eligible applicants per partner university independently without locking global seats. | Per-university `Max-Heap` top-`k` extraction (`O(N log k)`). |
| `hkMax` (`ν`) | **Max Possible Placements** | Seat capacity ceiling given current eligibility and choices. | `HK Max ν = {hkMax} / {eligibleCount}` (Hopcroft–Karp theoretical upper bound). |

### 3. Normalized 100% Weight-Share Bar & Policy Presets
Compute live normalized shares purely client-side whenever any slider moves (`sum = wPref + wGpa + wLlm + wEquity`):
- Display a `10px`-tall segmented bar divided by `1px` gaps showing exact percentages (`Choice 39% · GPA 27% · Statement 21% · First-Time 13%`).
- Provide four instant presets above the sliders:
  - **Balanced Default** (`0.65 / 0.45 / 0.35 / 0.20`)
  - **Choice-First** (`1.00 / 0.30 / 0.25 / 0.15`)
  - **Academic Merit** (`0.40 / 1.00 / 0.40 / 0.10`)
  - **First-Time Equity** (`0.50 / 0.35 / 0.25 / 0.90`)

### 4. Client-Joined "Why Matched / Why Unplaced?" Attribution (Zero Backend Changes)
Inspecting `frontend/src/lib/admin/types.ts` confirms all required fields are already loaded in memory (`applications`, `simulation.placements`, `simulation.unplaced`, `simulation.universityFills`, and `simulation.weights`). Join them client-side with zero C++ API modifications:

```ts
// Pure client-side factor attribution matching src/services/admin_scoring.cpp
export function computeScoreBreakdown(
  placement: AdminPlacementRow,
  app: AdminApplicationSummary | undefined,
  weights: WeightConfig
) {
  const sumW = Math.max(0.0001, weights.pref + weights.gpa + weights.llm + weights.equity);
  const fPref = placement.prefRank === 1 ? 1.0 : placement.prefRank === 2 ? 0.7 : placement.prefRank === 3 ? 0.4 : 0.1;
  const fGpa = app ? Math.max(0, Math.min(1, (app.gpa - 2.8) / (4.0 - 2.8))) : 0;
  const fStmt = app && app.statementRating !== null ? Math.max(0, Math.min(1, app.statementRating / 10)) : 0;
  const fEq = app ? (app.prior ? 0 : 1) : 0;

  return {
    pref: (weights.pref * fPref) / sumW,
    gpa: (weights.gpa * fGpa) / sumW,
    stmt: (weights.llm * fStmt) / sumW,
    equity: (weights.equity * fEq) / sumW
  };
}
```
- **Matched Row Expansion:** Clicking any matched student row opens an inline hairline drawer showing the 4-part proportional contribution bar and plain-English breakdown (`1st Choice +0.39 · GPA 3.88 +0.24 · Statement 9/10 +0.19 · First-Time +0.12 = 0.94`).
- **Unplaced Diagnostics:** On the **Unplaced & Bottlenecks** tab, pair `unplaced.reason` and `unplaced.bottleneck` with the target partner's `universityFills.cutoffScore` (`e.g., "All 2 seats at TU Munich filled (lowest placed score 0.871 vs student 0.824)"`) and offer a direct **Enable Unranked Fallback** shortcut when capacity contention caused the miss.

### 5. Data-Honest Educational Bipartite Visualizer (`BipartiteMatchModal.svelte`)
Replace the `Math.random()` dummy coordinate generator in `frontend/src/lib/components/BipartiteMatchModal.svelte` with:
- A deterministic slice of **real** contested students & partner seat slots from the active simulation (6–8 students on the left, their ranked partners on the right).
- A **3-step interactive scrubber** (*1. Eligible Choices → 2. Contested Seat Resolution → 3. Optimal Seat Lock*) so coordinators can pause, step, and inspect real augmenting/contested paths instead of watching an unlabelled abstract animation.
- Minimum `12px` legible SVG text labels and dark-theme-aware token strokes.

---

## 6. High-Density Data Tables, Controls & Accessibility (Vercel WIG)

1. **Table Geometry & Alignment:**
   - Sticky `36px` header row (`12.5px` normal-case, `--ds-ink-muted`); `48–52px` interactive data rows separated solely by `1px solid var(--ds-border-hairline)`.
   - Left-align text/entity columns (`Student`, `Major`, `Assigned Partner`, `Preference`); **strictly right-align** numeric headers and cells (`GPA`, `Fit Score`, `Seats`, `Demand`) with `tabular-nums`.
2. **Interactive Contrast & Focus:**
   - `:hover` and `:active` states must **increase** surface or text contrast relative to rest—never reduce opacity on hover.
   - Keyboard focus uses `focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[var(--ds-accent-navy)]`. Sticky headers apply `scroll-margin-top` so keyboard-focused rows never hide underneath.
3. **Hit Targets & Forgiving Controls:**
   - Minimum `24×24px` clickable target on desktop (`44×44px` on touch/mobile), with `<label>` + checkbox/radio sharing one seamless hit area.
   - Native `<select>` elements must explicitly bind `background-color: var(--ds-bg-surface); color: var(--ds-ink-primary)` so `<option>` popups never render white-on-white in dark mode on Windows/macOS.
4. **URL State & Flicker-Free Loading:**
   - Persist active `tab`, `layout`, `search`, `partner`, and `page` in URL query params (`$app/state` / `replaceState`) so browser Back/Forward and shared links preserve view state.
   - Delay loading spinners/skeletons by `150ms` (minimum `300ms` visible duration) using geometry-matched skeletons to eliminate layout shift.
5. **Responsive Breakpoints (`1440 / 1024 / 768 / 390px`):**
   - Sidebar collapses cleanly (`[M]`) on tablet (`1024px`) and becomes a bottom nav + slide-over sheet on mobile (`390px`).
   - Tab bars use `overflow-x-auto whitespace-nowrap no-scrollbar`; secondary table filters collapse behind a single `Filters (n)` trigger below `md:`.

---

## 7. Phased Overhaul Roadmap & Monolith Decomposition

Future implementation turns on `study-abroad` will proceed in four disciplined stages:

1. **Phase 2 — Token Foundation & CSS Cleanup:** Rewrite `frontend/src/routes/layout.css` with Tailwind v4 `@theme` + `--ds-*` tokens, removing the ~460 lines of `.admin-dark .bg-\[\#...\]` overrides, and load the 3-tier font stacks in `frontend/src/app.html`.
2. **Phase 3 — Admin Shell & Matching Console Overhaul:** Extract the Matching Console out of the 4,977-line `frontend/src/routes/admin/+page.svelte` monolith into focused modules under `frontend/src/lib/components/admin/`:
   - `AdminShell.svelte` (Inverted-L chrome + `36px` Lifecycle Rail + `? Quick Guide` drawer)
   - `PolicyStudio.svelte` (Objective selector, `Under the Hood` inspector, presets, 100% share bar, sliders)
   - `MatchingKpiStrip.svelte` (Single hairline-divided KPI sheet + baseline diff strip)
   - `MatchingResultsTable.svelte` (Tabbed results + client-side attribution & bottleneck diagnostics)
   - `BipartiteMatchModal.svelte` (Data-honest 3-step educational graph)
3. **Phase 4 — Remaining Admin Views:** Apply identical hairline tables and calm status flags to *Student Applications*, *Partner Universities*, and *Saved Runs & Diffs*.
4. **Phase 5 — Student & Faculty Portal Alignment:** Migrate `AppShell.svelte` and `(student)/` + `(faculty)/` routes to the shared `--ds-*` tokens so the entire AUC Exchange Matcher reads as one cohesive institutional product.
