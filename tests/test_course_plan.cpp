// test_course_plan.cpp
// Tests CoursePlanService + CoursePlanRepo (HashMap, Vector, mergeSort, SQLite persistence).

#include <iostream>
#include <string>

#include "test_helpers.hpp"
#include "repo/course_plan_repo.hpp"
#include "services/course_plan_service.hpp"

using namespace std;

static void check(bool condition, const string& label) {
    if (!condition) {
        cerr << "FAILED: " << label << "\n";
        exit(1);
    }
}

int main() {
    sqlite3* db = openTestDb();
    {
        ifstream migration(projectRoot() + "/db/migrations/006_course_plans.sql");
        stringstream sql;
        sql << migration.rdbuf();
        char* errMsg = nullptr;
        check(sqlite3_exec(db, sql.str().c_str(), nullptr, nullptr, &errMsg) == SQLITE_OK,
              string("run 006_course_plans.sql: ") + (errMsg ? errMsg : ""));
        sqlite3_free(errMsg);
    }

    CoursePlanRepo repo(db);
    CoursePlanService svc(repo);
    svc.loadAll();

    // 1. Save a plan for Aarhus with one empty row that should be stripped.
    CoursePlan p1;
    p1.studentEmail = "Salma@aucegypt.edu";
    p1.universitySlug = "aarhus-university";
    p1.universityName = "Aarhus University";
    p1.bannerInstCode = "201842";
    p1.bannerInstName = "Aarhus University";
    p1.studyTerm = "Fall 2027";

    PlannedCourse c1;
    c1.hostCourseCode = "ALG BIO";
    c1.hostCourseTitle = "Algorithms in Bioinformatics";
    c1.aucEquivalent = "BIOT 5206 Fundamentals of Bioinformatics, cr.hrs.: 3";
    c1.effectiveTerm = "Fall 2023";
    c1.source = "banner";
    p1.courses.push_back(c1);

    PlannedCourse blank;
    p1.courses.push_back(blank);

    PlannedCourse c2;
    c2.hostCourseCode = "CS 301";
    c2.hostCourseTitle = "Distributed Systems";
    c2.aucEquivalent = "Pending advisor review";
    c2.source = "manual";
    p1.courses.push_back(c2);

    string err;
    check(svc.savePlan(p1, "2026-11-23T10:00:00", err), "save first course plan: " + err);

    const CoursePlan* found = svc.find("salma@aucegypt.edu", "aarhus-university");
    check(found != nullptr, "case-insensitive email lookup works");
    check(found->courses.size() == 2, "blank course slot stripped");
    check(found->courses[0].hostCourseCode == "ALG BIO", "first course code preserved");
    check(found->courses[0].source == "banner", "banner source preserved");
    check(found->courses[1].source == "manual", "manual source preserved");

    // 2. Save a second, newer plan for Bocconi and verify mergeSort orders newest first.
    CoursePlan p2;
    p2.studentEmail = "salma@aucegypt.edu";
    p2.universitySlug = "bocconi-university";
    p2.universityName = "Bocconi University";
    p2.studyTerm = "Spring 2028";
    PlannedCourse c3;
    c3.hostCourseCode = "30201";
    c3.hostCourseTitle = "International Macroeconomics";
    c3.aucEquivalent = "ECON 3021";
    c3.source = "banner";
    p2.courses.push_back(c3);

    check(svc.savePlan(p2, "2026-11-23T12:30:00", err), "save second plan");
    Vector<CoursePlan> list = svc.plansOf("salma@aucegypt.edu");
    check(list.size() == 2, "student has 2 plans");
    check(list[0].universitySlug == "bocconi-university", "newest plan sorted first via mergeSort");
    check(list[1].universitySlug == "aarhus-university", "older plan sorted second");

    // 3. Enforce MAX_COURSES_PER_PLAN limit.
    CoursePlan tooMany = p2;
    for (int i = 0; i < CoursePlanService::MAX_COURSES_PER_PLAN + 1; i++) {
        PlannedCourse extra;
        extra.hostCourseCode = "C" + to_string(i);
        extra.hostCourseTitle = "Course " + to_string(i);
        tooMany.courses.push_back(extra);
    }
    check(!svc.savePlan(tooMany, "2026-11-23T13:00:00", err), "rejects >15 courses");

    // 4. Reload into a fresh CoursePlanService instance to verify SQLite persistence.
    CoursePlanService reloaded(repo);
    reloaded.loadAll();
    Vector<CoursePlan> reloadedList = reloaded.plansOf("salma@aucegypt.edu");
    check(reloadedList.size() == 2, "reloaded 2 plans from SQLite");
    check(reloadedList[0].universitySlug == "bocconi-university", "reloaded newest first");
    check(reloadedList[1].courses.size() == 2, "reloaded Aarhus plan items intact");

    // 5. Delete plan and verify removal both in memory and in SQLite.
    check(reloaded.deletePlan("salma@aucegypt.edu", "bocconi-university", err), "delete Bocconi plan");
    check(reloaded.find("salma@aucegypt.edu", "bocconi-university") == nullptr, "deleted plan gone from HashMap");
    check(reloaded.plansOf("salma@aucegypt.edu").size() == 1, "1 plan remains");
    check(reloaded.undoCount("salma@aucegypt.edu", "bocconi-university") == 0, "delete clears undo stack");
    check(reloaded.redoCount("salma@aucegypt.edu", "bocconi-university") == 0, "delete clears redo stack");

    // 6. Undo / Redo two-stack workflow (with SQLite persistence & bounded history)
    CoursePlanService hist(repo);
    hist.loadAll();
    const string histEmail = "history@aucegypt.edu";
    const string histSlug = "tu-munich";

    check(!hist.undo(histEmail, histSlug, "2026-11-24T09:00:00", err), "undo on empty stack fails");
    check(!hist.redo(histEmail, histSlug, "2026-11-24T09:00:00", err), "redo on empty stack fails");

    CoursePlan v1;
    v1.studentEmail = histEmail;
    v1.universitySlug = histSlug;
    v1.universityName = "TU Munich";
    v1.studyTerm = "Fall 2027";
    PlannedCourse hc1;
    hc1.hostCourseCode = "IN2003";
    hc1.hostCourseTitle = "Algorithms";
    hc1.aucEquivalent = "CSCE 3201";
    hc1.source = "banner";
    v1.courses.push_back(hc1);

    check(hist.savePlan(v1, "2026-11-24T10:00:00", err), "save v1");
    check(hist.undoCount(histEmail, histSlug) == 1, "first save pushes empty baseline to undo stack");
    check(hist.redoCount(histEmail, histSlug) == 0, "redo stack empty after save");

    // Saving identical content does NOT push a duplicate snapshot
    check(hist.savePlan(v1, "2026-11-24T10:01:00", err), "re-save identical v1");
    check(hist.undoCount(histEmail, histSlug) == 1, "identical save does not duplicate undo entry");

    CoursePlan v2 = v1;
    PlannedCourse hc2;
    hc2.hostCourseCode = "IN2028";
    hc2.hostCourseTitle = "Machine Learning";
    hc2.aucEquivalent = "CSCE 4602";
    hc2.source = "banner";
    v2.courses.push_back(hc2);

    check(hist.savePlan(v2, "2026-11-24T10:02:00", err), "save v2");
    check(hist.undoCount(histEmail, histSlug) == 2, "undo stack now has 2 snapshots");

    // Undo v2 -> v1 and verify SQLite persisted v1
    check(hist.undo(histEmail, histSlug, "2026-11-24T10:03:00", err), "undo v2 -> v1");
    check(hist.find(histEmail, histSlug)->courses.size() == 1, "v1 restored in memory");
    check(hist.undoCount(histEmail, histSlug) == 1 && hist.redoCount(histEmail, histSlug) == 1,
          "counts updated after undo");
    {
        CoursePlanService checkDb(repo);
        checkDb.loadAll();
        check(checkDb.find(histEmail, histSlug)->courses.size() == 1, "undo persisted to SQLite");
    }

    // Redo v1 -> v2
    check(hist.redo(histEmail, histSlug, "2026-11-24T10:04:00", err), "redo v1 -> v2");
    check(hist.find(histEmail, histSlug)->courses.size() == 2, "v2 re-applied");
    check(hist.undoCount(histEmail, histSlug) == 2 && hist.redoCount(histEmail, histSlug) == 0,
          "counts updated after redo");

    // Undo back to v1, then save a branching v3 -> must clear redo stack
    check(hist.undo(histEmail, histSlug, "2026-11-24T10:05:00", err), "undo before branch");
    check(hist.redoCount(histEmail, histSlug) == 1, "redo has v2 before branch");
    CoursePlan v3 = v1;
    v3.studyTerm = "Spring 2028";
    check(hist.savePlan(v3, "2026-11-24T10:06:00", err), "save branching v3");
    check(hist.redoCount(histEmail, histSlug) == 0, "new edit clears redo stack");

    // Undo all the way back to empty baseline
    check(hist.undo(histEmail, histSlug, "2026-11-24T10:07:00", err), "undo v3 -> v1");
    check(hist.undo(histEmail, histSlug, "2026-11-24T10:08:00", err), "undo v1 -> empty");
    check(hist.find(histEmail, histSlug)->courses.size() == 0, "empty baseline restored");
    check(!hist.undo(histEmail, histSlug, "2026-11-24T10:09:00", err), "cannot undo past empty baseline");

    // Bounded history cap (MAX_HISTORY_PER_PLAN = 20)
    CoursePlan capPlan = v1;
    for (int i = 0; i < CoursePlanService::MAX_HISTORY_PER_PLAN + 6; i++) {
        capPlan.studyTerm = "Term " + to_string(i);
        check(hist.savePlan(capPlan, "2026-11-24T11:00:00", err), "cap save " + to_string(i));
    }
    check(hist.undoCount(histEmail, histSlug) == CoursePlanService::MAX_HISTORY_PER_PLAN,
          "undo stack capped at MAX_HISTORY_PER_PLAN");
    check(hist.undo(histEmail, histSlug, "2026-11-24T11:01:00", err), "undo after cap");
    check(hist.find(histEmail, histSlug)->studyTerm == "Term 24", "newest snapshot popped after cap");

    sqlite3_close(db);
    cout << "All course plan tests passed.\n";
    return 0;
}
