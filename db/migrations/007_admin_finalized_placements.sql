-- 007_admin_finalized_placements.sql
-- Persists coordinator-finalized student placements per academic cycle.
-- Strictly idempotent across restarts (CREATE TABLE/INDEX IF NOT EXISTS only).

CREATE TABLE IF NOT EXISTS admin_finalized_placements (
    cycle           TEXT NOT NULL,
    student_email   TEXT NOT NULL,
    university_slug TEXT NOT NULL,
    university_name TEXT NOT NULL,
    seat_label      TEXT NOT NULL DEFAULT '',
    pref_rank       INTEGER NOT NULL DEFAULT 0,
    score           REAL NOT NULL DEFAULT 0.0,
    finalized_by    TEXT NOT NULL DEFAULT '',
    finalized_at    TEXT NOT NULL DEFAULT '',
    PRIMARY KEY (cycle, student_email)
);

CREATE INDEX IF NOT EXISTS idx_admin_finalized_cycle
    ON admin_finalized_placements(cycle);
