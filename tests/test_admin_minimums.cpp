// Self-contained test for AdminAllocator::runWithMinimumCheck. No test framework.
// main() returns 0 when every check passes, and 1 when any check fails.
// Each failed check prints its name so you can see which one broke.
//
// Only our own Vector and std::string are used for data. Random numbers come from
// a tiny hand-written generator with a fixed seed, so every run is the same.

#include <cmath>
#include <iostream>
#include <string>

#include "vector.hpp"
#include "services/admin_allocator.hpp"

// ---------------------------------------------------------------------------
// Tiny test helpers
// ---------------------------------------------------------------------------

static int failures = 0;

// Records a failure (and prints its name) when the condition is false.
static void check(bool condition, const std::string &name)
{
    if (!condition)
    {
        std::cout << "FAIL: " << name << "\n";
        ++failures;
    }
}

// True when two numbers are equal within the given tolerance.
static bool near(double a, double b, double tolerance)
{
    return std::fabs(a - b) <= tolerance;
}

// A tiny linear congruential generator. Same seed, same numbers, every time.
class Lcg
{
public:
    explicit Lcg(unsigned long long seed) : state(seed) {}

    // A number from 0 to 2^31 - 1.
    unsigned int next()
    {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<unsigned int>(state >> 33);
    }

    // A whole number from low to high, both included.
    int nextInt(int low, int high)
    {
        return low + static_cast<int>(next() % static_cast<unsigned int>(high - low + 1));
    }

    // A number from low up to (almost) high.
    double nextDouble(double low, double high)
    {
        return low + (high - low) * (static_cast<double>(next()) / 2147483648.0);
    }

private:
    unsigned long long state;
};

static ScoringWeights makeWeights(double preference, double gpa, double statement, double fairness)
{
    ScoringWeights w;
    w.preference = preference;
    w.gpa = gpa;
    w.statement = statement;
    w.fairness = fairness;
    return w;
}

// The default weights from the worked example.
static ScoringWeights defaultWeights()
{
    return makeWeights(0.65, 0.45, 0.35, 0.20);
}

// A university with no restrictions (accepts every major).
static AdminUniversity makeUniversity(const std::string &slug)
{
    AdminUniversity u;
    u.slug = slug;
    u.name = slug;
    u.acceptedMajors.push_back("ALL");
    return u;
}

// A student with no choices yet. Callers fill in prefs[] themselves.
static AdminStudent makeStudent(const std::string &name, double gpa, double statement)
{
    AdminStudent s;
    s.id = 1;
    s.name = name;
    s.gpa = gpa;
    s.majorCode = "CSCE";
    s.semester = "Fall";
    s.statementRating = statement;
    s.hasStatementRating = true;
    return s;
}

// One admin seat-count entry.
static AdminSeatCount makeCount(const std::string &slug, int seats)
{
    AdminSeatCount c;
    c.slug = slug;
    c.seats = seats;
    return c;
}

// One admin minimum entry.
static AdminSeatMinimum makeMinimum(const std::string &slug, int minimum)
{
    AdminSeatMinimum m;
    m.slug = slug;
    m.minimum = minimum;
    return m;
}

// Position of a university in a minimum report, or -1 when it is not listed.
static int findMinimum(const AdminMinimumReport &report, const std::string &slug)
{
    for (int u = 0; u < report.byUniversity.size(); ++u)
    {
        if (report.byUniversity[u].slug == slug)
            return u;
    }
    return -1;
}

// Position of a university in a match result, or -1 when it is not there.
static int findUniversity(const AdminMatchResult &result, const std::string &slug)
{
    for (int u = 0; u < result.byUniversity.size(); ++u)
    {
        if (result.byUniversity[u].slug == slug)
            return u;
    }
    return -1;
}

// Position of a student (by name) in a "could fill" list, or -1.
static int findCandidate(const AdminUniversityMinimum &section, const std::string &name)
{
    for (int i = 0; i < section.couldFill.size(); ++i)
    {
        if (section.couldFill[i].student.name == name)
            return i;
    }
    return -1;
}

// True when two results say exactly the same thing (same people, seats and scores,
// university by university, and the same unplaced list).
static bool sameResult(const AdminMatchResult &a, const AdminMatchResult &b)
{
    if (a.valid != b.valid || a.byUniversity.size() != b.byUniversity.size() ||
        a.unplaced.size() != b.unplaced.size())
        return false;

    for (int u = 0; u < a.byUniversity.size(); ++u)
    {
        const AdminUniversityResult &x = a.byUniversity[u];
        const AdminUniversityResult &y = b.byUniversity[u];
        if (x.slug != y.slug || x.name != y.name || x.totalSeats != y.totalSeats ||
            x.seatsAssumed != y.seatsAssumed || x.placed.size() != y.placed.size())
            return false;
        for (int i = 0; i < x.placed.size(); ++i)
        {
            if (x.placed[i].student.name != y.placed[i].student.name ||
                x.placed[i].seatLabel != y.placed[i].seatLabel ||
                x.placed[i].locked != y.placed[i].locked ||
                !near(x.placed[i].score, y.placed[i].score, 1e-12))
                return false;
        }
    }

    for (int i = 0; i < a.unplaced.size(); ++i)
    {
        if (a.unplaced[i].name != b.unplaced[i].name)
            return false;
    }
    return true;
}

// The normal run for one option, so a report can be compared with it.
static AdminMatchResult normalRun(const AdminAllocator &allocator, AllocationOption option)
{
    if (option == AllocationOption::MostPlaced)
        return allocator.runMostPlaced();
    if (option == AllocationOption::BestFit)
        return allocator.runBestFit();
    return allocator.runHighestScore();
}

static std::string optionName(AllocationOption option)
{
    if (option == AllocationOption::MostPlaced)
        return "option 1";
    if (option == AllocationOption::BestFit)
        return "option 2";
    return "option 4";
}

// ---------------------------------------------------------------------------
// The "Amr" example, shared by several tests
// ---------------------------------------------------------------------------

// Universities x and y. Amr ranks y 1st and x 2nd. Seats: y = 1, x = xSeats.
static void fillAmrExample(Vector<AdminStudent> &students,
                           Vector<AdminUniversity> &universities,
                           Vector<AdminSeatCount> &counts,
                           int xSeats)
{
    AdminStudent amr = makeStudent("Amr", 3.5, 8.0);
    amr.prefs[0] = "y";
    amr.prefs[1] = "x";
    students.push_back(amr);

    universities.push_back(makeUniversity("x"));
    universities.push_back(makeUniversity("y"));

    counts.push_back(makeCount("x", xSeats));
    counts.push_back(makeCount("y", 1));
}

// ---------------------------------------------------------------------------
// a) A minimum that is met
// ---------------------------------------------------------------------------

static void testMet()
{
    // Lina ranks x 1st, Amr ranks y 1st and x 2nd. One seat at each.
    // Option 2 puts Lina at x and Amr at y, so both minimums of 1 are met.
    Vector<AdminStudent> students;
    Vector<AdminUniversity> universities;
    Vector<AdminSeatCount> counts;
    fillAmrExample(students, universities, counts, 1);
    AdminStudent lina = makeStudent("Lina", 3.6, 8.0);
    lina.prefs[0] = "x";
    students.push_back(lina);

    AdminAllocator allocator(students, universities, counts, false, defaultWeights());
    Vector<AdminSeatMinimum> minimums;
    minimums.push_back(makeMinimum("x", 1));
    minimums.push_back(makeMinimum("y", 1));

    AdminMinimumReport report = allocator.runWithMinimumCheck(AllocationOption::BestFit, minimums);
    check(report.valid, "met: report is valid");
    check(sameResult(report.match, allocator.runBestFit()), "met: the matching is the normal option 2 result");
    check(report.byUniversity.size() == 2, "met: both universities with a minimum are listed");
    if (report.byUniversity.size() != 2)
        return;

    const AdminUniversityMinimum &x = report.byUniversity[0];
    check(x.slug == "x" && x.name == "x", "met: x is listed first, with its name");
    check(x.totalSeats == 1 && x.minimum == 1 && x.filled == 1, "met: x has 1 seat, minimum 1, 1 filled");
    check(x.status == MinimumStatus::Met, "met: x status is Met");
    check(x.couldFill.size() == 0, "met: x has no 'could fill' list");

    const AdminUniversityMinimum &y = report.byUniversity[1];
    check(y.slug == "y", "met: y is listed second");
    check(y.filled == 1 && y.status == MinimumStatus::Met && y.couldFill.size() == 0,
          "met: y is Met with nobody listed");
}

// ---------------------------------------------------------------------------
// b) NeedsMove: the Amr case
// ---------------------------------------------------------------------------

static void testNeedsMove()
{
    Vector<AdminStudent> students;
    Vector<AdminUniversity> universities;
    Vector<AdminSeatCount> counts;
    fillAmrExample(students, universities, counts, 1);

    AdminAllocator allocator(students, universities, counts, false, defaultWeights());
    Vector<AdminSeatMinimum> minimums;
    minimums.push_back(makeMinimum("x", 1));

    AdminMinimumReport report = allocator.runWithMinimumCheck(AllocationOption::BestFit, minimums);
    check(report.valid, "needs move: report is valid");
    check(sameResult(report.match, allocator.runBestFit()), "needs move: the matching is the normal option 2 result");

    // Amr stays at y (his 1st choice): nobody is moved.
    int y = findUniversity(report.match, "y");
    check(y >= 0 && report.match.byUniversity[y].placed.size() == 1 &&
              report.match.byUniversity[y].placed[0].student.name == "Amr",
          "needs move: Amr is still placed at y");

    check(report.byUniversity.size() == 1, "needs move: only x is listed (y has no minimum)");
    if (report.byUniversity.size() != 1)
        return;

    const AdminUniversityMinimum &x = report.byUniversity[0];
    check(x.slug == "x" && x.minimum == 1 && x.totalSeats == 1, "needs move: x has minimum 1 and 1 seat");
    check(x.filled == 0, "needs move: x is not filled");
    check(x.status == MinimumStatus::NeedsMove, "needs move: x status is NeedsMove");
    check(x.couldFill.size() == 1, "needs move: exactly one student could fill x");
    if (x.couldFill.size() != 1)
        return;

    const AdminMinimumCandidate &amr = x.couldFill[0];
    check(amr.student.name == "Amr", "needs move: the candidate is Amr");
    check(amr.currentSlug == "y", "needs move: Amr is now at y");
    check(amr.currentChoice == 1, "needs move: y is Amr's 1st choice");
    check(amr.choiceHere == 2, "needs move: x is Amr's 2nd choice");
    check(near(amr.currentScore, report.match.byUniversity[y].placed[0].score, 1e-12),
          "needs move: currentScore is Amr's score at y");
    check(amr.scoreHere > 0.0 && amr.scoreHere < amr.currentScore,
          "needs move: Amr scores lower at x (his 2nd choice) than at y");
}

// ---------------------------------------------------------------------------
// c) NotEnoughEligible
// ---------------------------------------------------------------------------

static void testNotEnoughEligible()
{
    // Same as the Amr case, but x has 2 seats and minimum 2. Only Amr is eligible at x,
    // so even moving him would give 1, which is still below 2.
    Vector<AdminStudent> students;
    Vector<AdminUniversity> universities;
    Vector<AdminSeatCount> counts;
    fillAmrExample(students, universities, counts, 2);

    AdminAllocator allocator(students, universities, counts, false, defaultWeights());
    Vector<AdminSeatMinimum> minimums;
    minimums.push_back(makeMinimum("x", 2));

    AdminMinimumReport report = allocator.runWithMinimumCheck(AllocationOption::BestFit, minimums);
    check(report.valid, "not enough eligible: report is valid");
    check(sameResult(report.match, allocator.runBestFit()), "not enough eligible: the matching is unchanged");
    check(report.byUniversity.size() == 1, "not enough eligible: only x is listed");
    if (report.byUniversity.size() != 1)
        return;

    const AdminUniversityMinimum &x = report.byUniversity[0];
    check(x.totalSeats == 2 && x.minimum == 2 && x.filled == 0, "not enough eligible: x has 2 seats, minimum 2, 0 filled");
    check(x.status == MinimumStatus::NotEnoughEligible, "not enough eligible: x status is NotEnoughEligible");
    check(x.couldFill.size() == 1 && findCandidate(x, "Amr") == 0,
          "not enough eligible: Amr is still listed as someone who could help");
}

// ---------------------------------------------------------------------------
// d) The matching never changes (fixed-seed random cases)
// ---------------------------------------------------------------------------

// Which choice (1, 2, 3) the student gave this slug, or 4 if not ranked. Written again
// here on purpose, so the test does not rely on the code it is checking.
static int testChoiceOf(const AdminStudent &student, const std::string &slug)
{
    for (int k = 0; k < 3; ++k)
    {
        if (!student.prefs[k].empty() && student.prefs[k] == slug)
            return k + 1;
    }
    return 4;
}

// The expected order of a "could fill" list, written again here on purpose.
static bool testComesBefore(const AdminMinimumCandidate &a, const AdminMinimumCandidate &b)
{
    if ((a.currentChoice == 0) != (b.currentChoice == 0))
        return a.currentChoice == 0;
    int aDrop = a.choiceHere - a.currentChoice;
    int bDrop = b.choiceHere - b.currentChoice;
    if (aDrop != bDrop)
        return aDrop < bDrop;
    return a.scoreHere > b.scoreHere;
}

// Checks every fact about one report against the inputs and the normal run.
// Students' ids are their positions in the student list.
static void checkReport(const AdminMinimumReport &report,
                        const AdminAllocator &allocator,
                        AllocationOption option,
                        const Vector<AdminStudent> &students,
                        const Vector<AdminUniversity> &universities,
                        const Vector<int> &minimumOf,
                        const AdminFitScorer &scorer,
                        const std::string &tag)
{
    std::string label = tag + ", " + optionName(option);
    check(report.valid, label + ": report is valid");
    check(sameResult(report.match, normalRun(allocator, option)), label + ": the matching is the normal result");
    if (!report.valid)
        return;

    // Where each student is in the result (-1 = unplaced) and their score there.
    int universityCount = universities.size();
    Vector<int> placedAt(students.size(), -1);
    Vector<double> placedScore(students.size(), 0.0);
    for (int u = 0; u < report.match.byUniversity.size(); ++u)
    {
        for (int i = 0; i < report.match.byUniversity[u].placed.size(); ++i)
        {
            const AdminPlacedStudent &placed = report.match.byUniversity[u].placed[i];
            placedAt[placed.student.id] = u;
            placedScore[placed.student.id] = placed.score;
        }
    }

    // Universities with a minimum above 0, in list order, and nothing else.
    int next = 0;
    for (int u = 0; u < universityCount; ++u)
    {
        if (minimumOf[u] <= 0)
            continue;
        check(next < report.byUniversity.size() && report.byUniversity[next].slug == universities[u].slug,
              label + ": " + universities[u].slug + " is listed in university order");
        if (next >= report.byUniversity.size())
            return;

        const AdminUniversityMinimum &section = report.byUniversity[next];
        ++next;
        std::string at = label + ", " + section.slug;

        check(section.minimum == minimumOf[u], at + ": minimum is the admin's value");
        check(section.totalSeats == report.match.byUniversity[u].totalSeats, at + ": total seats match");
        check(section.filled == report.match.byUniversity[u].placed.size(), at + ": filled counts everyone placed there");

        if (section.filled >= section.minimum)
        {
            check(section.status == MinimumStatus::Met && section.couldFill.size() == 0,
                  at + ": Met with an empty list");
            continue;
        }

        // Every eligible, unlocked student who is not already here, exactly once each.
        Vector<int> timesListed(students.size(), 0);
        for (int i = 0; i < section.couldFill.size(); ++i)
        {
            const AdminMinimumCandidate &c = section.couldFill[i];
            int s = c.student.id;
            timesListed[s]++;
            check(placedAt[s] != u, at + ": a listed student is not already here");
            check(!allocator.isStudentLocked(s), at + ": a listed student is not locked");
            check(c.choiceHere == testChoiceOf(students[s], section.slug), at + ": choiceHere is right");
            check(near(c.scoreHere, scorer.pair(s * universityCount + u).score, 1e-12), at + ": scoreHere is right");
            if (placedAt[s] < 0)
            {
                check(c.currentSlug == "" && c.currentChoice == 0 && c.currentScore == 0.0,
                      at + ": an unplaced student has empty current fields");
            }
            else
            {
                check(c.currentSlug == universities[placedAt[s]].slug, at + ": currentSlug is where they are");
                check(c.currentChoice == testChoiceOf(students[s], c.currentSlug), at + ": currentChoice is right");
                check(near(c.currentScore, placedScore[s], 1e-12), at + ": currentScore is their placed score");
            }

            // The list is sorted, and ties keep student order.
            if (i > 0)
            {
                const AdminMinimumCandidate &before = section.couldFill[i - 1];
                check(!testComesBefore(c, before), at + ": the list is in the right order");
                if (!testComesBefore(before, c))
                    check(before.student.id < c.student.id, at + ": ties keep student order");
            }
        }
        for (int s = 0; s < students.size(); ++s)
        {
            const PairResult &pair = scorer.pair(s * universityCount + u);
            bool shouldBeListed = pair.eligible() && placedAt[s] != u && !allocator.isStudentLocked(s);
            check(timesListed[s] == (shouldBeListed ? 1 : 0), at + ": the list has exactly the right students");
        }

        MinimumStatus expected = (section.filled + section.couldFill.size() < section.minimum)
                                     ? MinimumStatus::NotEnoughEligible
                                     : MinimumStatus::NeedsMove;
        check(section.status == expected, at + ": status matches filled + list size against the minimum");
    }
    check(next == report.byUniversity.size(), label + ": no extra universities are listed");
}

static void testMatchingNeverChanges()
{
    Lcg rng(20261219ULL);

    for (int trial = 0; trial < 6; ++trial)
    {
        std::string tag = "random trial " + std::to_string(trial);
        int studentCount = 40;
        int universityCount = 8;

        // Universities with random seat counts (0 to 5), some knowing their minimum GPA.
        Vector<AdminUniversity> universities;
        Vector<AdminSeatCount> counts;
        Vector<int> seatsOf;
        for (int u = 0; u < universityCount; ++u)
        {
            std::string slug = "u" + std::to_string(u);
            AdminUniversity university = makeUniversity(slug);
            if (rng.nextInt(0, 2) == 0)
            {
                university.minGpaKnown = true;
                university.minGpa = rng.nextDouble(2.8, 3.6);
            }
            universities.push_back(university);
            int seats = rng.nextInt(0, 5);
            counts.push_back(makeCount(slug, seats));
            seatsOf.push_back(seats);
        }

        // Students with random GPA, choices (some empty), statement and history.
        // Each student's id is their position, so the checks can find them.
        Vector<AdminStudent> students;
        for (int s = 0; s < studentCount; ++s)
        {
            AdminStudent student = makeStudent("S" + std::to_string(s),
                                               rng.nextDouble(2.6, 4.0),
                                               rng.nextDouble(3.0, 10.0));
            student.id = s;
            Vector<bool> taken(universityCount, false);
            for (int rank = 0; rank < 3; ++rank)
            {
                if (rng.nextInt(0, 3) == 0)
                    continue;  // no choice for this rank
                int pick = rng.nextInt(0, universityCount - 1);
                if (taken[pick])
                    continue;  // a university is never ranked twice
                taken[pick] = true;
                student.prefs[rank] = "u" + std::to_string(pick);
            }
            student.studiedAbroadBefore = rng.nextInt(0, 1) == 1;
            students.push_back(student);
        }

        bool allowUnranked = (trial % 2 == 1);   // every other trial allows unranked matches
        ScoringWeights weights = makeWeights(0.1 + 0.9 * rng.nextDouble(0.0, 1.0),
                                             rng.nextDouble(0.0, 1.0),
                                             rng.nextDouble(0.0, 1.0),
                                             rng.nextDouble(0.0, 1.0));
        AdminAllocator allocator(students, universities, counts, allowUnranked, weights);
        AdminFitScorer scorer(students, universities, allowUnranked, weights);

        // From trial 2 on, lock a few students where they are eligible.
        if (trial >= 2)
        {
            for (int s = 0; s < studentCount; s += 9)
            {
                for (int u = 0; u < universityCount; ++u)
                {
                    if (scorer.pair(s * universityCount + u).eligible() &&
                        allocator.lockPlacement(s, universities[u].slug))
                        break;
                }
            }
        }

        // Minimums for a few universities, from 1 up to their seat count.
        Vector<AdminSeatMinimum> minimums;
        Vector<int> minimumOf(universityCount, 0);
        for (int u = 0; u < universityCount; ++u)
        {
            if (seatsOf[u] > 0 && rng.nextInt(0, 1) == 1)
            {
                minimumOf[u] = rng.nextInt(1, seatsOf[u]);
                minimums.push_back(makeMinimum(universities[u].slug, minimumOf[u]));
            }
        }

        AllocationOption options[3] = {AllocationOption::MostPlaced, AllocationOption::BestFit,
                                       AllocationOption::HighestScore};
        for (int k = 0; k < 3; ++k)
        {
            AdminMinimumReport report = allocator.runWithMinimumCheck(options[k], minimums);
            checkReport(report, allocator, options[k], students, universities, minimumOf, scorer, tag);
        }
    }
}

// ---------------------------------------------------------------------------
// e) Invalid input
// ---------------------------------------------------------------------------

static void testInvalidInput()
{
    Vector<AdminStudent> students;
    Vector<AdminUniversity> universities;
    Vector<AdminSeatCount> counts;
    fillAmrExample(students, universities, counts, 1);
    AdminAllocator allocator(students, universities, counts, false, defaultWeights());

    // A negative minimum: the whole report is invalid and empty.
    Vector<AdminSeatMinimum> negative;
    negative.push_back(makeMinimum("x", -1));
    AdminMinimumReport report = allocator.runWithMinimumCheck(AllocationOption::BestFit, negative);
    check(!report.valid, "invalid: a negative minimum makes the report invalid");
    check(!report.match.valid && report.match.byUniversity.size() == 0 && report.byUniversity.size() == 0,
          "invalid: an invalid report is empty");

    // A minimum above the seat count (x has 1 seat).
    Vector<AdminSeatMinimum> tooMany;
    tooMany.push_back(makeMinimum("x", 2));
    check(!allocator.runWithMinimumCheck(AllocationOption::BestFit, tooMany).valid,
          "invalid: a minimum above the seat count makes the report invalid");

    // Exactly the seat count is fine.
    Vector<AdminSeatMinimum> exact;
    exact.push_back(makeMinimum("x", 1));
    check(allocator.runWithMinimumCheck(AllocationOption::BestFit, exact).valid,
          "invalid: a minimum equal to the seat count is allowed");

    // An unknown slug is ignored and the report is still valid (with nothing listed).
    Vector<AdminSeatMinimum> unknown;
    unknown.push_back(makeMinimum("nowhere", 99));
    report = allocator.runWithMinimumCheck(AllocationOption::BestFit, unknown);
    check(report.valid, "invalid: an unknown slug is ignored and the report is valid");
    check(report.byUniversity.size() == 0, "invalid: an unknown slug lists nothing");
    check(sameResult(report.match, allocator.runBestFit()), "invalid: an unknown slug leaves the matching as normal");

    // A repeated slug: the last one wins, like the seat table.
    Vector<AdminSeatMinimum> lastFine;
    lastFine.push_back(makeMinimum("x", 5));
    lastFine.push_back(makeMinimum("x", 1));
    report = allocator.runWithMinimumCheck(AllocationOption::BestFit, lastFine);
    check(report.valid && report.byUniversity.size() == 1 && report.byUniversity[0].minimum == 1,
          "invalid: a repeated slug uses the last value (5 then 1 gives 1)");
    Vector<AdminSeatMinimum> lastBad;
    lastBad.push_back(makeMinimum("x", 1));
    lastBad.push_back(makeMinimum("x", 5));
    check(!allocator.runWithMinimumCheck(AllocationOption::BestFit, lastBad).valid,
          "invalid: a repeated slug uses the last value (1 then 5 is invalid)");

    // A minimum of 0, or no minimums at all: valid, nothing listed.
    Vector<AdminSeatMinimum> zero;
    zero.push_back(makeMinimum("x", 0));
    report = allocator.runWithMinimumCheck(AllocationOption::BestFit, zero);
    check(report.valid && report.byUniversity.size() == 0, "invalid: a minimum of 0 is valid and not listed");
    Vector<AdminSeatMinimum> none;
    report = allocator.runWithMinimumCheck(AllocationOption::BestFit, none);
    check(report.valid && report.byUniversity.size() == 0, "invalid: no minimums is valid and lists nothing");
    check(sameResult(report.match, allocator.runBestFit()), "invalid: no minimums leaves the matching as normal");

    // An allocator that is not usable (all sliders 0) gives an invalid report.
    AdminAllocator unusable(students, universities, counts, false, makeWeights(0, 0, 0, 0));
    check(!unusable.valid(), "invalid: all-zero sliders make the allocator invalid");
    check(!unusable.runWithMinimumCheck(AllocationOption::BestFit, exact).valid,
          "invalid: an invalid allocator gives an invalid report");
}

// ---------------------------------------------------------------------------
// f) Locks
// ---------------------------------------------------------------------------

static void testLocks()
{
    // x and y have 2 seats each; x needs 2.
    // Lina (x 1st) is locked at x. Omar (y 1st, x 2nd) is locked at y.
    // Amr (y 1st, x 2nd) is free.
    Vector<AdminStudent> students;
    AdminStudent lina = makeStudent("Lina", 3.6, 8.0);
    lina.prefs[0] = "x";
    AdminStudent omar = makeStudent("Omar", 3.7, 8.5);
    omar.prefs[0] = "y";
    omar.prefs[1] = "x";
    AdminStudent amr = makeStudent("Amr", 3.5, 8.0);
    amr.prefs[0] = "y";
    amr.prefs[1] = "x";
    students.push_back(lina);
    students.push_back(omar);
    students.push_back(amr);

    Vector<AdminUniversity> universities;
    universities.push_back(makeUniversity("x"));
    universities.push_back(makeUniversity("y"));
    Vector<AdminSeatCount> counts;
    counts.push_back(makeCount("x", 2));
    counts.push_back(makeCount("y", 2));

    AdminAllocator allocator(students, universities, counts, false, defaultWeights());
    check(allocator.lockPlacement(0, "x"), "locks: Lina is locked at x");
    check(allocator.lockPlacement(1, "y"), "locks: Omar is locked at y");

    Vector<AdminSeatMinimum> minimums;
    minimums.push_back(makeMinimum("x", 2));
    minimums.push_back(makeMinimum("y", 2));

    // Option 2: Amr goes to y (his 1st choice), so x has only Lina.
    AdminMinimumReport report = allocator.runWithMinimumCheck(AllocationOption::BestFit, minimums);
    check(report.valid, "locks: report is valid");
    check(sameResult(report.match, allocator.runBestFit()), "locks: the matching is the normal option 2 result");
    int xAt = findMinimum(report, "x");
    int yAt = findMinimum(report, "y");
    check(xAt == 0 && yAt == 1, "locks: x and y are listed in order");
    if (xAt != 0 || yAt != 1)
        return;

    const AdminUniversityMinimum &x = report.byUniversity[xAt];
    check(x.filled == 1, "locks: locked Lina counts toward x's filled");
    check(x.status == MinimumStatus::NeedsMove, "locks: x needs a move");
    check(x.couldFill.size() == 1 && findCandidate(x, "Amr") == 0, "locks: only Amr could fill x");
    check(findCandidate(x, "Omar") < 0, "locks: locked Omar is not listed at x");
    check(findCandidate(x, "Lina") < 0, "locks: Lina (already at x) is not listed");

    const AdminUniversityMinimum &y = report.byUniversity[yAt];
    check(y.filled == 2 && y.status == MinimumStatus::Met, "locks: y (locked Omar + Amr) is Met");

    // In every option: locked students count toward filled and are never listed.
    AllocationOption options[3] = {AllocationOption::MostPlaced, AllocationOption::BestFit,
                                   AllocationOption::HighestScore};
    for (int k = 0; k < 3; ++k)
    {
        std::string label = "locks, " + optionName(options[k]);
        AdminMinimumReport r = allocator.runWithMinimumCheck(options[k], minimums);
        check(r.valid && sameResult(r.match, normalRun(allocator, options[k])), label + ": matching unchanged");
        for (int u = 0; u < r.byUniversity.size(); ++u)
        {
            check(findCandidate(r.byUniversity[u], "Lina") < 0 && findCandidate(r.byUniversity[u], "Omar") < 0,
                  label + ": locked students never appear in a list");
            check(r.byUniversity[u].filled >= 1, label + ": the locked student counts toward filled");
        }
    }
}

// ---------------------------------------------------------------------------
// g) The order of the "could fill" list
// ---------------------------------------------------------------------------

static void testSortingOrder()
{
    // t needs 1 and has 1 seat. a, b, c, d have 1 seat each.
    // Everyone gets their 1st choice under option 2, so t stays empty.
    //   Bilal: b 1st, t 3rd  -> drop 2
    //   Amr:   a 1st, t 2nd  -> drop 1
    //   Dina:  d 1st, t 2nd  -> drop 1, exactly the same scores as Amr (a tie)
    //   Carim: c 1st, t 2nd  -> drop 1, higher GPA so a higher score at t
    // Expected order: Carim (drop 1, best score), Amr, Dina (tie: student order), Bilal (drop 2).
    Vector<AdminStudent> students;
    AdminStudent bilal = makeStudent("Bilal", 3.5, 8.0);
    bilal.prefs[0] = "b";
    bilal.prefs[2] = "t";
    AdminStudent amr = makeStudent("Amr", 3.5, 8.0);
    amr.prefs[0] = "a";
    amr.prefs[1] = "t";
    AdminStudent dina = makeStudent("Dina", 3.5, 8.0);
    dina.prefs[0] = "d";
    dina.prefs[1] = "t";
    AdminStudent carim = makeStudent("Carim", 3.9, 8.0);
    carim.prefs[0] = "c";
    carim.prefs[1] = "t";
    students.push_back(bilal);
    students.push_back(amr);
    students.push_back(dina);
    students.push_back(carim);

    Vector<AdminUniversity> universities;
    Vector<AdminSeatCount> counts;
    std::string slugs[5] = {"t", "a", "b", "c", "d"};
    for (int u = 0; u < 5; ++u)
    {
        universities.push_back(makeUniversity(slugs[u]));
        counts.push_back(makeCount(slugs[u], 1));
    }

    AdminAllocator allocator(students, universities, counts, false, defaultWeights());
    Vector<AdminSeatMinimum> minimums;
    minimums.push_back(makeMinimum("t", 1));

    AdminMinimumReport report = allocator.runWithMinimumCheck(AllocationOption::BestFit, minimums);
    check(report.valid, "sorting: report is valid");
    check(sameResult(report.match, allocator.runBestFit()), "sorting: the matching is unchanged");
    check(report.byUniversity.size() == 1, "sorting: only t is listed");
    if (report.byUniversity.size() != 1)
        return;

    const AdminUniversityMinimum &t = report.byUniversity[0];
    check(t.filled == 0 && t.status == MinimumStatus::NeedsMove, "sorting: t is empty and needs a move");
    check(t.couldFill.size() == 4, "sorting: all four students could fill t");
    if (t.couldFill.size() != 4)
        return;

    check(t.couldFill[0].student.name == "Carim", "sorting: 1st is Carim (drop 1, highest score at t)");
    check(t.couldFill[1].student.name == "Amr", "sorting: 2nd is Amr (drop 1, tie with Dina, earlier student)");
    check(t.couldFill[2].student.name == "Dina", "sorting: 3rd is Dina (drop 1, tie with Amr, later student)");
    check(t.couldFill[3].student.name == "Bilal", "sorting: 4th is Bilal (drop 2)");
    check(t.couldFill[0].scoreHere > t.couldFill[1].scoreHere, "sorting: Carim scores higher at t than Amr");
    check(near(t.couldFill[1].scoreHere, t.couldFill[2].scoreHere, 1e-12), "sorting: Amr and Dina tie at t");
    check(t.couldFill[3].currentChoice == 1 && t.couldFill[3].choiceHere == 3, "sorting: Bilal goes from 1st to 3rd");
}

// An unplaced student is listed with empty "current" fields.
// Under options 1 and 2 an eligible student is never left unplaced while a university
// below its minimum has a free seat (that would not be the most placed). Under option 4
// it happens for a student whose score is 0, because the Hungarian code ignores edges
// with weight 0. With only the GPA slider on, a student with GPA 2.8 scores 0 everywhere.
static void testUnplacedCandidate()
{
    Vector<AdminStudent> students;
    AdminStudent zeina = makeStudent("Zeina", 2.8, 8.0);
    zeina.prefs[2] = "t";   // t is her 3rd choice
    students.push_back(zeina);

    Vector<AdminUniversity> universities;
    universities.push_back(makeUniversity("t"));
    Vector<AdminSeatCount> counts;
    counts.push_back(makeCount("t", 1));

    AdminAllocator allocator(students, universities, counts, false, makeWeights(0, 1, 0, 0));
    Vector<AdminSeatMinimum> minimums;
    minimums.push_back(makeMinimum("t", 1));

    AdminMinimumReport report = allocator.runWithMinimumCheck(AllocationOption::HighestScore, minimums);
    check(report.valid, "unplaced: report is valid");
    check(sameResult(report.match, allocator.runHighestScore()), "unplaced: the matching is the normal option 4 result");
    check(report.match.unplaced.size() == 1 && report.match.unplaced[0].name == "Zeina",
          "unplaced: Zeina is unplaced in the normal option 4 result");
    check(report.byUniversity.size() == 1, "unplaced: t is listed");
    if (report.byUniversity.size() != 1)
        return;

    const AdminUniversityMinimum &t = report.byUniversity[0];
    check(t.filled == 0 && t.status == MinimumStatus::NeedsMove, "unplaced: t is empty and needs a move");
    check(t.couldFill.size() == 1, "unplaced: Zeina could fill t");
    if (t.couldFill.size() != 1)
        return;
    const AdminMinimumCandidate &c = t.couldFill[0];
    check(c.student.name == "Zeina", "unplaced: the candidate is Zeina");
    check(c.currentSlug == "" && c.currentChoice == 0 && c.currentScore == 0.0,
          "unplaced: currentSlug is empty, currentChoice 0, currentScore 0");
    check(c.choiceHere == 3, "unplaced: t is her 3rd choice");
}

// ---------------------------------------------------------------------------
// h) Option 1 (MostPlaced)
// ---------------------------------------------------------------------------

static void testMostPlaced()
{
    // Lina can only go to x, Amr can only go to y. Nobody can go to w.
    // Option 1 places Lina at x and Amr at y: x is Met, w can never be filled.
    Vector<AdminStudent> students;
    AdminStudent lina = makeStudent("Lina", 3.6, 8.0);
    lina.prefs[0] = "x";
    AdminStudent amr = makeStudent("Amr", 3.5, 8.0);
    amr.prefs[0] = "y";
    students.push_back(lina);
    students.push_back(amr);

    Vector<AdminUniversity> universities;
    universities.push_back(makeUniversity("x"));
    universities.push_back(makeUniversity("y"));
    universities.push_back(makeUniversity("w"));
    Vector<AdminSeatCount> counts;
    counts.push_back(makeCount("x", 1));
    counts.push_back(makeCount("y", 1));
    counts.push_back(makeCount("w", 1));

    AdminAllocator allocator(students, universities, counts, false, defaultWeights());
    Vector<AdminSeatMinimum> minimums;
    minimums.push_back(makeMinimum("w", 1));   // given out of list order on purpose
    minimums.push_back(makeMinimum("x", 1));

    AdminMinimumReport report = allocator.runWithMinimumCheck(AllocationOption::MostPlaced, minimums);
    check(report.valid, "option 1: report is valid");
    check(sameResult(report.match, allocator.runMostPlaced()), "option 1: the matching is the normal option 1 result");
    check(report.byUniversity.size() == 2, "option 1: x and w are listed");
    if (report.byUniversity.size() != 2)
        return;

    const AdminUniversityMinimum &x = report.byUniversity[0];
    check(x.slug == "x" && x.filled == 1 && x.status == MinimumStatus::Met && x.couldFill.size() == 0,
          "option 1: x is listed first (list order) and is Met");
    const AdminUniversityMinimum &w = report.byUniversity[1];
    check(w.slug == "w" && w.filled == 0 && w.couldFill.size() == 0, "option 1: w is empty and nobody could fill it");
    check(w.status == MinimumStatus::NotEnoughEligible, "option 1: w status is NotEnoughEligible");
}

int main()
{
    testMet();
    testNeedsMove();
    testNotEnoughEligible();
    testMatchingNeverChanges();
    testInvalidInput();
    testLocks();
    testSortingOrder();
    testUnplacedCandidate();
    testMostPlaced();

    if (failures == 0)
        std::cout << "All admin minimum checks passed\n";
    else
        std::cout << failures << " check(s) failed\n";
    return failures == 0 ? 0 : 1;
}
