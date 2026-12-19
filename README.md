# AUC Exchange Matcher

Full-stack outgoing study-abroad matching, course-planning, and application portal for the American University in Cairo (AUC) International Programs and Study Abroad Office (IPSO).

Built with **custom C++17 data structures** (zero STL containers in `include/` and `src/`), a **Crow** REST API backed by **SQLite**, and a **SvelteKit 5 + Tailwind CSS v4** web application.

## Repository Layout

```text
include/          Custom C++17 data structures (.hpp/.tpp)
                    vector, hashmap, heap, queue, stack, trie, mergesort, bipartite
src/
  models/         Domain structs (application, student, university, course plan, admin)
  repo/           SQLite repositories (parameterized queries)
  services/       Business logic & matching engine (admin, allocator, scoring, recommender,
                    application, letters, discovery, search, course plans, university)
server/           Crow REST API (port 18080) and async Node email relay client
tests/            C++ unit tests (CTest) + no_stl_containers enforcement check
db/
  migrations/     SQLite schema migrations (002..007)
  seed/           Partner university SQL seed (universities.sql)
data/
  universities/   Canonical partner dataset (universities.json, csv, schema, coverage report)
experiments/      Matching weight recovery experiment, CSVs, and graphs
docs/
  api.md          Complete REST API reference (C++ backend + SvelteKit server routes)
frontend/         SvelteKit 5 + TypeScript + Tailwind v4 web app
  src/lib/        Stores, API helpers, pure domain modules, and UI components
  src/routes/
    (student)/    Explore, Saved, Compare, Course Planner, Apply, Status, Letters, Me, Profile
    (faculty)/    Faculty recommendation letter queue (/doctor)
    admin/        IPSO Admin Console (/admin)
    api/          SvelteKit server routes (Groq AI coach, Banner equivalencies, email relay)
    login/        Microsoft Entra ID / dev demo sign-in
    signup/       Student onboarding
    auth/callback/ Microsoft OAuth callback
```

## Prerequisites

- **C++17 compiler** + **CMake >= 3.20** (Crow, Asio, and SQLite amalgamation are fetched automatically via `FetchContent`)
- **Node.js >= 20** and **npm**

## Configuration

Copy `.env.example` to `.env` in the repo root and `frontend/.env.example` to `frontend/.env`, then fill in the values you need:

- **Backend:** `PORT` (default `18080`), `DB_PATH` (default `db/app.db`), `SITE_URL` (default `http://localhost:5173`), `UPLOAD_DIR` (default `uploads/`).
- **Email relay (optional):** `SMTP_USER`, `SMTP_PASS`, `SMTP_URL`, `SMTP_FROM`, `EMAIL_RELAY_URL`, `EMAIL_RELAY_SECRET`. When `SMTP_USER` is empty, emails print to the server terminal.
- **AI features (optional):** `GROQ_API_KEY`, `GROQ_MODEL`, `GROQ_EQUIV_MODEL`, `GROQ_URL`.
- **Auth:** `PUBLIC_MSAL_CLIENT_ID`, `PUBLIC_MSAL_TENANT_ID`, `PUBLIC_MSAL_REDIRECT_URI`, or `PUBLIC_DEMO_AUTH=true` for local demo logins.

## Build, Run & Test

### 1. Build and run the C++ backend

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/ads_server
```

On startup `ads_server` applies `db/migrations/*.sql`, seeds `db/seed/universities.sql` when the database is empty, loads all services into custom C++ data structures, and listens on `http://localhost:18080`.

### 2. Run the frontend

From the repo root (or inside `frontend/`):

```bash
npm --prefix frontend install
npm run dev
```

Vite forwards `/api/*` requests to `http://localhost:18080` while handling SvelteKit server routes (`/api/coach`, `/api/transfer-equivalencies*`, `/api/internal/email`).

### 3. Checks & tests

```bash
ctest --test-dir build --output-on-failure   # C++ unit tests + no_stl_containers
npm run check                                # SvelteKit sync + svelte-check
npm test                                     # Vitest frontend unit tests
npm run build                                # Production SvelteKit build
```

See [docs/api.md](docs/api.md) for the full API reference and [frontend/README.md](frontend/README.md) for frontend details.
