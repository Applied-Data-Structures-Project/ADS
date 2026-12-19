---
name: auc-ui-overhaul
description: Design system and anti-vibecoding engineering rules for AUC Exchange Matcher frontend work. Load before creating, redesigning, or styling any SvelteKit page, dashboard, modal, drawer, or CSS token in frontend/.
---

# AUC Exchange Matcher — UI/UX Overhaul Skill

Before editing or creating any file in `frontend/`, read and enforce the full specification in `docs/UI_UX_GUIDELINES.md`.

## Mandatory Two-Pass Execution Protocol

### Pass 1: Token, Surface & Operate-Mode Contract
1. **Use Semantic Tokens Only:** Use `--ds-*` CSS custom properties and Tailwind v4 `@theme inline` classes (`bg-canvas`, `bg-sidebar`, `bg-surface`, `bg-floating`, `bg-subtle`, `border-hairline`, `text-ink`, `text-ink-secondary`, `text-ink-muted`, `text-navy`, `text-brass`).
2. **Enforce `Operate` Mode:** Dashboards and admin workflows prioritize scan speed, keyboard control, and immediate task execution. Express visual character solely through **Type**, **Palette**, **Density**, and **One Signature Move** (AUC Brass `1st Choice` / `Published` accents + live 100% normalized policy share bar). Keep onboarding non-blocking (slim `36px` lifecycle rail + collapsible `? Quick Guide` drawer).
3. **Three-Tier Typography:**
   - **Display Serif** (`Newsreader` / `Source Serif 4`): Page H1s, dossier titles, and hero KPI figures only.
   - **UI Grotesque** (`Plus Jakarta Sans` / `Geist`): Navigation, controls, body prose, and **normal-case `12.5px` table headers**.
   - **Data Mono** (`JetBrains Mono` / `Geist Mono` + `tabular-nums`): Strictly for numeric metrics, GPAs, fit scores, AUC IDs, seat quotas, run codes, and Under-the-Hood formulas.
4. **Human-First, Algorithm-Backed Language:** Present plain coordinator language and 1-line trade-off summaries on primary controls; route Big-O (`O(K³)`, `O(E√V)`), `HK Max ν`, and C++ timing details into an on-demand `Under the Hood` inspector.

### Pass 2: 15-Point Anti-Vibecoded Self-Audit (Run Before Shipping)
Verify none of these banned patterns exist in your diff:
1. **No hardcoded Stitch hex classes:** Zero `bg-[#eff4ff]`, `bg-[#dce9ff]`, `bg-[#f8f9ff]`, `border-[#c6c6cd]`, `text-[#0b1c30]`, or `.stitch-select`.
2. **No `.admin-dark` override bloat:** Zero `.admin-dark .bg-\[...\]` CSS patches; dark mode operates exclusively via token values.
3. **No nested card soup (`<= 2` boxes):** Never nest bordered/shadowed cards inside bordered cards; group with `4px`-scale spacing and `1px` full-bleed hairlines.
4. **Declare elevation ONCE:** Resting workspace panels use `1px` `border-hairline` with `box-shadow: none`. Reserve `--ds-shadow-floating` strictly for modals, drawers, and popovers.
5. **No saturated status pill soup:** Table status badges use `4px` corner radius, transparent background, and `1px` 24–32% alpha semantic borders paired with text labels.
6. **No `ALL-CAPS` eyebrow spam:** Do not put tracked-out `uppercase` micro-labels above headings, cards, or table columns.
7. **No violet/lavender gradients or gradient hero text.**
8. **No `border-l-4` colored left-stripe cards.**
9. **No `Math.random()` fake visualizations:** Any graph or chart must bind to real cohort/simulation state.
10. **Strict `tabular-nums` & alignment:** All numeric columns/KPIs use `tabular-nums`; numeric table columns right-align.
11. **Overflow & truncation safety:** Flex/grid text wrappers include `min-w-0` + `truncate` or `line-clamp-*`.
12. **Native `<select>` dark safety:** Explicitly set `background-color` and `color` on `<select>` and `<option>`.
13. **Interactive contrast & focus:** `:hover` increases contrast (never dims buttons); every focusable element uses `:focus-visible` rings.
14. **Explicit motion:** Never use `transition: all`; transition specific properties (`transform, opacity, background-color, border-color`) and honor `prefers-reduced-motion`.
15. **Micro-typography polish:** Use true minus `−`, true ellipsis `…`, `text-wrap: balance` on headings, and non-apologetic actionable error messages.

## Pre-Ship Verification Gate
After any UI change in `frontend/`:
- Run `cd frontend && npm run check` (and `npm run test` when logic helpers change).
- Inspect rendered UI in **both Light and Dark modes** across desktop (`1440px`, `1024px`) and mobile (`390px`) viewports to confirm zero horizontal overflow, clean wrapping, and APCA-legible contrast.
