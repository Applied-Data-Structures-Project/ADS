# AUC Exchange Matcher — Frontend

SvelteKit 5 + TypeScript + Tailwind CSS v4 application connecting students, faculty referees, and IPSO coordinators to the C++ Crow backend (`http://localhost:18080`).

## Scripts

Run from `frontend/` (or from the repo root using `npm run ...`):

- `npm run dev` — Start the Vite dev server on `http://localhost:5173` (proxies C++ `/api/*` routes to port `18080`).
- `npm run check` — Run `svelte-kit sync` and `svelte-check`.
- `npm test` — Run all Vitest unit test suites (`lib/admin`, `lib/auth`, `lib/explore`, `lib/server`, `lib/student`, `lib/theme`).
- `npm run build` — Build the production bundle.
- `npm run preview` — Preview the production build locally.

Requires **Node.js >= 20** (enforced via `.npmrc` and `package.json` `engines`).

## Routes

- **`/`** — Redirects signed-in users to their role home (`/apply`, `/doctor`, or `/admin`) and signed-out users to `/login`.
- **Auth:** `/login`, `/signup`, `/auth/callback`.
- **Student portal `(student)/`:** `/explore`, `/explore/university/[slug]`, `/saved`, `/compare`, `/courses`, `/apply`, `/apply/status`, `/letters`, `/me`, `/profile`.
- **Faculty portal `(faculty)/`:** `/doctor` (FIFO recommendation letter queue backed by C++ `Queue`).
- **Admin portal `admin/`:** `/admin` (Applications audit, Matching Console with C++ Hopcroft–Karp / Hungarian solvers, Partner Universities & seat quotas, Saved Runs & Diff comparison).
- **SvelteKit server API routes `api/`:**
  - `POST /api/coach` — Groq essay feedback coach
  - `GET /api/transfer-equivalencies` — AUC Banner transfer equivalency lookup
  - `POST /api/transfer-equivalencies/ai-search` — AI-assisted catalog equivalency search
  - `POST /api/transfer-equivalencies/reverse-search` — Reverse multi-course partner finder
  - `POST /api/internal/email` — Loopback-only Nodemailer SMTP relay used by `ads_server`

## Environment Variables

Copy `frontend/.env.example` to `frontend/.env` for public MSAL / demo auth settings:

- `PUBLIC_MSAL_CLIENT_ID`, `PUBLIC_MSAL_TENANT_ID`, `PUBLIC_MSAL_REDIRECT_URI`
- `PUBLIC_DEMO_AUTH` (`true` for local demo logins; ignored in production builds)

Server-side secrets can live in the repo-root `.env` or `frontend/.env`:

- `GROQ_API_KEY`, `GROQ_MODEL`, `GROQ_EQUIV_MODEL`, `GROQ_URL`
- `SMTP_USER`, `SMTP_PASS`, `SMTP_URL`, `SMTP_FROM`, `EMAIL_RELAY_SECRET`

See [../docs/api.md](../docs/api.md) for the complete endpoint reference.
