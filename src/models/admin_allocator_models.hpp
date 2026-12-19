#pragma once


#include <string>
#include "vector.hpp"
#include "models/admin_models.hpp"

// One student who got a seat.
struct AdminPlacedStudent
{
    AdminStudent student;    // a COPY of the student
    std::string seatLabel;   // e.g. "uva #2"
    double score = 0.0;      // the fit score of this student at this university
    bool locked = false;     // true if finalized (excluded from the solver pool)
};

// Everything about one university in one run.
struct AdminUniversityResult
{
    std::string slug;            // e.g. "uva"
    std::string name;            // full display name
    int totalSeats = 0;
    bool seatsAssumed = false;   // true if totalSeats is the default, not set by the admin
    Vector<AdminPlacedStudent> placed;   // students placed here (seats left = totalSeats - placed.size())
};

// The result of one run of one matching option.
struct AdminMatchResult
{
    Vector<AdminUniversityResult> byUniversity;  // one entry per university, even with nobody placed
    Vector<AdminStudent> unplaced;               // students who got no seat
    bool valid = false;                          // false if the run could not be done
};

// One candidate in a university's shortlist (option 3).
struct AdminCandidate
{
    int rank = 0;                     // 1 = best fit at this university
    AdminStudent student;             // a COPY of the student
    double score = 0.0;               // the fit score of this student at this university
    bool minGpaUnknown = false;       // eligible, but the university's minimum GPA is unknown
    bool statementMissing = false;    // the student has no statement rating yet
};

// The shortlist for one university.
struct AdminUniversityShortlist
{
    std::string slug;            // e.g. "uva"
    std::string name;            // full display name
    int totalSeats = 0;          // so the admin can see where the seats run out
    bool seatsAssumed = false;   // true if totalSeats is the default, not set by the admin
    int lockedSeats = 0;         // seats already claimed by finalized placements
    int eligibleCount = 0;       // how many students are eligible here in total (the list may be shorter)
    Vector<AdminCandidate> candidates;   // best first
};

// The result of option 3: a ranked shortlist for every university.
struct AdminShortlistResult
{
    Vector<AdminUniversityShortlist> byUniversity;  // one entry per university, even with no candidates
    bool valid = false;                             // false if the allocator was not usable
};

// ---------------------------------------------------------------------------
// Minimum check: after a normal run, report whether each university reached
// the minimum number of students the admin asked for. Nobody is moved.
// ---------------------------------------------------------------------------

// One entry in the admin's list of minimums, e.g. {"uva", 2}.
struct AdminSeatMinimum
{
    std::string slug;  // which university
    int minimum = 0;   // the fewest students the admin wants placed there
};

// Which normal run the minimum check is done on (options 1, 2 and 4).
enum class AllocationOption
{
    MostPlaced,    // option 1
    BestFit,       // option 2
    HighestScore   // option 4
};

// The outcome of the minimum check at one university.
enum class MinimumStatus
{
    Met,                // enough students were placed there
    NotEnoughEligible,  // even moving every eligible student would not be enough
    NeedsMove           // enough eligible students exist, but some would have to move
};

// One student who could be moved to a university to help reach its minimum.
struct AdminMinimumCandidate
{
    AdminStudent student;       // a COPY of the student
    std::string currentSlug;    // where they are now, "" if unplaced
    int currentChoice = 0;      // 1, 2, 3 = which choice they are at now; 4 = placed at a university they did not rank; 0 = unplaced
    int choiceHere = 4;         // 1, 2, 3 if they ranked this university, 4 if not
    double currentScore = 0.0;  // their score where they are now, 0 if unplaced
    double scoreHere = 0.0;     // their score at this university
};

// The minimum check for one university.
struct AdminUniversityMinimum
{
    std::string slug;            // e.g. "uva"
    std::string name;            // full display name
    int totalSeats = 0;
    int minimum = 0;             // the minimum the admin asked for
    int filled = 0;              // students placed here by the run (locked ones count)
    MinimumStatus status = MinimumStatus::Met;
    Vector<AdminMinimumCandidate> couldFill;   // who could fill the gap, best first; empty when Met
};

// The result of a normal run plus the minimum check.
struct AdminMinimumReport
{
    AdminMatchResult match;                      // EXACTLY what the normal run returns
    Vector<AdminUniversityMinimum> byUniversity; // only universities with minimum > 0, in university-list order
    bool valid = false;                          // false if the run or the minimums were unusable
};