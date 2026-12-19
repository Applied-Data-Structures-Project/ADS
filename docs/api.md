# API Reference — AUC Exchange Matcher

The C++ server (Crow) listens on `http://localhost:18080`. In development the SvelteKit app calls
`/api/...` and Vite forwards backend routes there, while handling AI coach, Banner equivalency, and
internal SMTP relay routes inside SvelteKit.

**Who is calling:** authenticated endpoints expect the signed-in AUC email in a header:

```
X-User-Email: salma@aucegypt.edu
```

Without it (or with a non-`@aucegypt.edu` address) the answer is `401`. Public read endpoints
(`/api/health`, `/api/universities*`, `/api/search/autocomplete`) do not require the header.

**Errors** normally look like `{"error": "a sentence the page can show"}` (note: `/api/universities*`
uses `{"message": "..."}`).

| Code | Meaning |
|---|---|
| 200 / 201 | Success / created |
| 400 | The body is not valid JSON / the file is empty / bad parameter |
| 401 | No signed-in AUC email |
| 403 | Not eligible (GPA, credits, declared major) |
| 404 | Unknown resource or document type |
| 409 | A rule refused it: submitted already, deadline passed, missing items, same doctor twice... |
| 413 | File bigger than 5 MB |
| 415 | File is not a PDF |
| 500 | Internal / database error |

---

## Student Profile, Eligibility & Budget

### `GET /api/me`
The signed-in student's profile, eligibility intake fields, and per-semester budget.
`profile` is `null` until the student saves at least once.

```json
{
  "profile": {
    "email": "salma@aucegypt.edu",
    "name": "Salma Hassan",
    "aucId": "900214512",
    "phone": "+201001234567",
    "level": "UG",
    "major": "Computer Science",
    "gpa": 3.5,
    "credits": 60,
    "majorDeclared": true,
    "rhet110": true,
    "rhet120": true,
    "finalSemester": false,
    "academicProbation": false,
    "disciplinaryProbation": false,
    "englishComplete": false,
    "firstSemesterNoGpa": false,
    "eligibilitySaved": true,
    "budget": 5000,
    "hasBudget": true,
    "updatedAt": "2026-11-22T19:35:00"
  },
  "eligibility": { "eligible": true, "provisional": false, "reason": "" }
}
```

### `PUT /api/me`
Creates or partially updates the signed-in student's profile. Only fields included in the JSON body are updated (so `/signup`, `/profile`, and `/me` budget updates do not overwrite each other).
Answer: the same shape as `GET /api/me`. `400` on invalid GPA, credits, level, or incomplete eligibility submission.

---

## Saved Universities & Notifications

### `GET /api/saved` (optional `?sort=deadline|fit|cost`)
Without `?sort=`, returns the signed-in student's saved university slugs in the order they were saved:
```json
{ "saved": ["bocconi-university", "aarhus-university"] }
```
With `?sort=deadline`, `?sort=fit`, or `?sort=cost`, scores and orders the student's saved universities in C++ using `Heap` (`include/heap.hpp`, min-heap for `deadline`) or stable `mergeSort` (`include/mergesort.hpp`, for `fit` and `cost`):
```json
{
  "sort": "deadline",
  "algorithm": "cpp-min-heap",
  "saved": ["bocconi-university", "aarhus-university"],
  "items": [
    {
      "slug": "aarhus-university",
      "name": "Aarhus University",
      "country": "Denmark",
      "city": "Aarhus",
      "region": "Europe",
      "fitScore": 84,
      "eligible": true,
      "provisional": false,
      "eligibilityReason": "",
      "minGpaHost": 2.8,
      "estimatedSemesterCostUsd": 5400,
      "withinBudget": true,
      "deadline": "2026-10-15",
      "matchSummary": "Strong GPA match and within your budget"
    }
  ]
}
```

### `POST /api/saved/<slug>`
Saves a university slug (idempotent, `O(1)` membership check via `HashMap`).
Answer: `{ "saved": [...] }`. `400` on invalid slug.

### `DELETE /api/saved/<slug>`
Removes a saved university slug.
Answer: `{ "saved": [...] }`.

### `GET /api/notifications`
The signed-in student's notifications ordered oldest-first by C++ `mergeSort` (`include/mergesort.hpp`), plus `unreadCount` from the server's FIFO `Queue<int>` (`include/queue.hpp`). Seeds one welcome notification on first visit.
```json
{
  "notifications": [
    { "id": 1, "message": "Welcome to the AUC exchange portal...", "createdAt": "2026-11-22T20:00:00", "read": false }
  ],
  "unreadCount": 1
}
```

### `POST /api/notifications`
Body: `{ "message": "..." }`. Appends a notification to SQLite and pushes its ID onto the student's unread FIFO `Queue`. Answer `201`: `{ "id": 2, "notifications": [...], "unreadCount": 2 }`.

### `POST /api/notifications/read-oldest`
Dequeues the front (oldest unread) notification from the student's `Queue` and marks it read.
Answer: `{ "readId": 1, "notifications": [...], "unreadCount": 1 }`.

### `POST /api/notifications/read-all`
Marks all unread notifications for the student as read and empties the unread `Queue`.
Answer: `{ "notifications": [...], "unreadCount": 0 }`.

### `GET /api/recommendations?k=3`
Computes the top `k` (`1..20`, default `3`) unsaved partner universities for the signed-in student in C++ using our `Heap` (`include/heap.hpp`, `O(n)` `buildFromArray` + `O(k log n)` pops) over `UniversityService`, excluding saved slugs in `O(1)` via `DiscoveryService`.
```json
{
  "algorithm": "cpp-max-heap",
  "count": 3,
  "recommendations": [
    {
      "slug": "bocconi-university",
      "name": "Bocconi University",
      "country": "Italy",
      "city": "Milan",
      "region": "Europe",
      "fitScore": 92,
      "eligible": true,
      "provisional": false,
      "eligibilityReason": "",
      "minGpaHost": 3.0,
      "estimatedSemesterCostUsd": 5200,
      "withinBudget": true,
      "deadline": "2026-10-15",
      "matchSummary": "Direct major match and within your budget"
    }
  ]
}
```

### `GET /api/demand`
Returns aggregate partner seat quotas, application demand counts (`firstChoiceDemand`, `totalDemand`), and competitiveness tiers (`"high"`, `"moderate"`, `"open"`) across all partner universities. Contains zero student PII. Requires `X-User-Email` (`@aucegypt.edu`, else `401`).
```json
{
  "count": 155,
  "items": [
    {
      "slug": "aarhus-university",
      "seats": 2,
      "seatsAssumed": true,
      "firstChoiceDemand": 5,
      "totalDemand": 9,
      "competition": "high"
    }
  ]
}
```

Competition tier rules:
- `"high"`: `seats <= 0`, `firstChoiceDemand > seats`, or `totalDemand >= seats * 3 && totalDemand > 0`
- `"moderate"`: `firstChoiceDemand == seats` or `totalDemand > seats`
- `"open"`: otherwise

---

## Course Equivalencies & Draft Course Plans

### `GET /api/course-plans`
Returns all saved Draft Lists of Courses for the signed-in student, ordered most recently updated first via C++ `mergeSort` (`include/mergesort.hpp`) and backed by `CoursePlanService` (`HashMap` + `Vector` + `Stack` + SQLite `course_plans` / `course_plan_items`). Each plan includes `undoCount`, `redoCount`, `canUndo`, and `canRedo` reflecting the server's bounded LIFO Undo/Redo stacks (`MAX_HISTORY_PER_PLAN = 20`).

### `PUT /api/course-plans/<slug>`
Saves or replaces the signed-in student's Draft List of Courses for the given host university `<slug>` (max 15 courses per university). Pushes the previous state onto the plan's undo `Stack` and clears its redo `Stack` whenever the plan changed. Returns `{ "plan": {...}, "plans": [...] }`.

### `POST /api/course-plans/<slug>/undo`
Pops the previous snapshot from the plan's C++ undo `Stack<CoursePlan>`, pushes the current state onto the redo `Stack`, persists the restored plan to SQLite, and returns `{ "plan": {...}, "plans": [...] }`. Returns `409` if nothing is left to undo.

### `POST /api/course-plans/<slug>/redo`
Pops the next snapshot from the plan's C++ redo `Stack<CoursePlan>`, pushes the current state onto the undo `Stack`, persists the re-applied plan to SQLite, and returns `{ "plan": {...}, "plans": [...] }`. Returns `409` if nothing is left to redo.

### `DELETE /api/course-plans/<slug>`
Deletes the signed-in student's saved course plan for `<slug>` and clears its undo/redo stacks. Returns `{ "plans": [...] }`.

### `GET /api/transfer-equivalencies` (SvelteKit Node.js server route)
Live proxy to AUC Banner's public Transfer Equivalency Tool (with 10-minute in-memory caching via `frontend/src/lib/server/bannerClient.ts`):
- `?mode=institutions&q=<name>&fallback=1&max=30` — searches Banner institutions (`SORBTAG_SBGI_CODE`, `STVSBGI_DESC`).
- `?mode=courses&instCode=<code>&q=<title>&offset=0&max=100` — fetches, sanitizes, and parses Banner course equivalencies for an institution.

### `POST /api/transfer-equivalencies/reverse-search` (SvelteKit Node.js server route)
Reverse Course Finder sharing the same 10-minute in-memory Banner cache. Scans 1–25 partner universities (deduplicated by `slug`, bounded concurrency of 4) for 1–5 requested AUC course codes or titles and ranks partners by distinct matched courses, total matching equivalents, Banner-mapped status, and name. Requires `X-User-Email` (`@aucegypt.edu`, else `401`).

Request body:
```json
{
  "courses": ["CSCE 3201", "ECON 2011"],
  "partners": [
    { "slug": "aarhus-university", "name": "Aarhus University", "country": "Denmark", "city": "Aarhus", "region": "Europe" }
  ]
}
```
Response (`200`):
```json
{
  "source": "auc-banner-live",
  "bannerUrl": "https://generalssb-prod.ec.aucegypt.edu/BannerExtensibility/customPage/page/TransferEquivalence",
  "requestedCourses": ["CSCE 3201", "ECON 2011"],
  "scannedCount": 1,
  "matchedPartnersCount": 1,
  "results": [
    {
      "slug": "aarhus-university",
      "name": "Aarhus University",
      "country": "Denmark",
      "city": "Aarhus",
      "region": "Europe",
      "bannerMapped": true,
      "bannerInstCode": "201842",
      "bannerInstName": "Aarhus University",
      "catalogSize": 120,
      "matchedCourseCount": 1,
      "totalMatches": 2,
      "queryMatches": [
        { "query": "CSCE 3201", "matchedCount": 2, "matches": [] },
        { "query": "ECON 2011", "matchedCount": 0, "matches": [] }
      ]
    }
  ]
}
```
Returns `400` on invalid JSON, zero valid courses, or zero valid partners. Per-partner Banner lookup errors are captured on that partner's `error` field without failing the batch.

---

## Application

### `GET /api/application`
My application and what is still missing.

```json
{
  "application": { "studentEmail": "salma@aucegypt.edu", "firstName": "Salma", "...": "...",
                   "pref": ["aarhus-university", "kyoto-university", ""], "status": "Draft" },
  "documents": ["courses", "transcript"],
  "letterReceived": false,
  "missing": ["Upload your cv", "Upload your passport", "Receive a recommendation letter"]
}
```
`application` is `null` until the student saves once. `pref` holds university **slugs**
(`""` = not chosen). The field names are the same as `Application` in
`frontend/src/lib/student/types.ts`.

### `PUT /api/application`
Save my draft. Body: the application fields (same names as above). `status`, `prior`,
`goodStanding` and the dates are set by the server and ignored if sent.
Answer: the same shape as `GET /api/application`.
`409` once the application is submitted.

### `POST /api/application/eligibility`
Evaluates full IPSO eligibility directly from the student's saved `/api/me` record in `O(1)` (falls back to `{ "level", "declared", "credits", "gpa" }` in the request body only if no profile is saved yet).
Answer:
```json
{ "eligible": false, "provisional": false, "reason": "Your GPA is below the 2.8 minimum for UG students." }
```

### `POST /api/application/submit`
Body: `{}` (or legacy `{ "level", "declared", "credits", "gpa" }` if no `/api/me` profile exists). Checks full IPSO eligibility from `/api/me`, the deadline, every required field, the 4 PDFs and a received letter, then locks the application and puts the student in IPSO's review queue.
Answer: the same shape as `GET /api/application`, with `"status": "Submitted"`.
`403` not eligible, `409` with the first missing item or "deadline has passed".

### `PUT /api/application/documents/<type>`
`<type>` is `courses`, `transcript`, `cv` or `passport`. The request **body is the PDF file**
(`Content-Type: application/pdf`), at most 5 MB. Uploading again replaces the old file.
Answer: the same shape as `GET /api/application`.

```js
await fetch('/api/application/documents/cv', {
  method: 'PUT',
  headers: { 'X-User-Email': email, 'Content-Type': 'application/pdf' },
  body: file            // the File from <input type="file">
});
```

### `DELETE /api/application/documents/<type>`
Removes one PDF. `409` once submitted.

---

## Health, Universities & Search

- `GET /api/health` — Returns `{ "status": "ok", "db": "ok", "sqlite_version": "..." }`.
- `GET /api/universities` — Lists all seeded partner universities (supports optional query filters).
- `GET /api/universities/<slug>` — Full partner university record looked up via C++ `HashMap`.
- `GET /api/universities/<slug>/similar` — Similar universities ranked via C++ Max-Heap.
- `GET /api/search/autocomplete?q=<prefix>` — Prefix and fuzzy university autocomplete backed by C++ `Trie`.

---

## Letters (student)

### `GET /api/letters`
My requests (at most 2). The letter text itself is never sent to the student.
```json
[ { "id": 1, "studentEmail": "salma@aucegypt.edu", "doctorName": "Dr. Hany",
    "doctorEmail": "hany@aucegypt.edu", "status": "Pending",
    "requestedAt": "2026-11-21T09:00:00", "answeredAt": "", "queuePosition": 1 } ]
```
`status` is `Pending`, `Received` or `Declined`.

### `POST /api/letters`
```json
{ "doctorName": "Dr. Hany", "doctorEmail": "hany@aucegypt.edu" }
```
Answer `201`: `{ "id": 1 }`. The doctor gets an email with instructions.
`409`: not an `@aucegypt.edu` email, asking yourself, the same doctor twice, or a third request.

### `DELETE /api/letters/<id>`
Withdraw a pending recommendation letter request. Returns `{ "withdrawn": <id> }`.

---

## Letters (doctor)

### `GET /api/doctor/letters`
Requests waiting for the signed-in doctor, **oldest first** (the doctor's queue), with the
student's details:
```json
[ { "id": 1, "studentEmail": "salma@aucegypt.edu", "studentName": "Salma Ali",
    "studentMajor": "Computer Science", "studentGpa": 3.4, "status": "Pending", "...": "..." } ]
```

### `GET /api/doctor/letters/answered`
Requests already sent or declined by the signed-in doctor, newest first.

### `POST /api/doctor/letters/<id>`
```json
{ "send": true, "letterText": "Salma is a hard-working student..." }
```
or `{ "send": false }` to decline. Answer: `{ "ok": true }`. The student gets an email.
`409`: not your request, already answered, or an empty letter.

---

## Admin Portal (`/api/admin/*`)

Every admin endpoint is handled cleanly by `server/routes_admin.cpp` and backed by `AdminService` (`src/services/admin_service.*`), which orchestrates `AdminFitScorer`, `AdminSeatTable`, `AdminAllocator`, and `AdminRepo` with zero STL containers. Requires `X-User-Email` (`@aucegypt.edu`).

- `GET /api/admin/overview?cycle=...` — Cohort KPI counts, partner seat totals, review queue count, and Hopcroft–Karp feasibility upper bound (`hkMaxFeasible`).
- `GET /api/admin/applications` — Joined student applications (with `students`, `application_documents`, `letters`, and `admin_application_reviews`), filterable in C++ via `cohort`, `search`, `standing`, `level`, `gpaMin`, `gpaMax`, `uni`, `prior`, `major`, `status`.
- `GET /api/admin/applications/<email>` — Full applicant dossier including guardian info and all questionnaire essays.
- `PUT /api/admin/applications/<email>/review` — Update audit `status`, `goodStanding`, `statementRating` (`0.0..10.0` or `null`), and `notes`; syncs `ApplicationService` and emits student notification on `Verified` / `Ineligible`.
- `GET /api/admin/universities` — All 155 seeded partner universities with effective seat quotas (`Default` vs `Custom` override) and live applicant demand counts, filterable via `search`, `region`, `status`, `term`, `level`, `quota`.
- `GET /api/admin/universities/<slug>` — Complete partner university dossier (deadlines, term dates, eligibility rules, language, living cost, housing, visa, links, fact-sheet provenance).
- `PUT /api/admin/universities/<slug>/seats` — Body `{ "seats": 6 }`. Persists IPSO seat quota override (`admin_seat_overrides`).
- `POST /api/admin/matching/simulate` — Body `{ "cycle", "mode": "best_fit" | "highest_score" | "most_placed" | "shortlists", "weights": { "pref", "gpa", "llm", "equity", "allowUnranked" }, "shortlistLimit", "compareRunId" }`. Executes C++ `AdminAllocator` + unplaced diagnostics (`AdminFitScorer`) + optional baseline diff.
- `GET /api/admin/runs` — Lists saved matching run summaries.
- `GET /api/admin/runs/<id>` — Full saved run snapshot (summary + placed assignments + unplaced analyses).
- `POST /api/admin/runs` — Executes simulation and persists a named snapshot run (`Draft`) to SQLite.
- `POST /api/admin/runs/<id>/publish` — Marks the run `Published`, archives prior published runs, and sends placement notifications to non-demo matched students.
- `DELETE /api/admin/runs/<id>` — Deletes a saved matching run snapshot.
- `GET /api/admin/runs/diff?a=<id>&b=<id>` — Computes student-level placement diff (`gained`, `lost`, `shifted`, deltas) in C++.
- `GET /api/admin/finalized?cycle=...` — Lists cycle-scoped finalized (locked) placements.
- `POST /api/admin/finalized` — Finalizes/locks a student placement for a cycle.
- `DELETE /api/admin/finalized/<email>?cycle=...` — Unlocks a single finalized placement.
- `DELETE /api/admin/finalized?cycle=...` — Clears all finalized placements for a cycle.
- `POST /api/admin/demo/seed` — Transactionally seeds 500 realistic varied demo applicants (`is_demo = 1`) matching student-side schemas across real slugs from the 155 partners.
- `DELETE /api/admin/demo/seed` — Removes only `is_demo = 1` demo records while keeping real student applications intact.

---

## SvelteKit Server Routes (`frontend/src/routes/api/`)

- `POST /api/coach` — Essay feedback powered by Groq (`GROQ_API_KEY`).
- `GET /api/transfer-equivalencies` — AUC Banner transfer equivalency institution & course catalog lookup.
- `POST /api/transfer-equivalencies/ai-search` — AI-assisted partner course equivalency search (`GROQ_API_KEY`).
- `POST /api/transfer-equivalencies/reverse-search` — Multi-course reverse search across partner catalogs.
- `POST /api/internal/email` — Loopback-only Nodemailer SMTP relay invoked by `ads_server`.

