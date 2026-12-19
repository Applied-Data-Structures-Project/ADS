#pragma once
// Admin allocator: runs the matching options and returns who got which university.


#include "vector.hpp"
#include "models/admin_models.hpp"
#include "models/admin_seat_models.hpp"
#include "models/admin_allocator_models.hpp"
#include "services/admin_scoring.hpp"
#include "services/admin_seats.hpp"

class AdminAllocator
{
public:
    // Copies the students and universities, then builds the scorer and the seat
    // table from those copies. If the sliders are invalid, or a seat count is
    // negative, the allocator is built but valid() is false and every run returns
    // an invalid (empty) result.
    AdminAllocator(const Vector<AdminStudent> &studentList,
                   const Vector<AdminUniversity> &universityList,
                   const Vector<AdminSeatCount> &adminSeatCounts,
                   bool allowUnranked,
                   const ScoringWeights &weights,
                   int defaultSeats = DEFAULT_SEATS_PER_UNIVERSITY);

    // True when the seat table is usable and valid sliders have been applied.
    bool valid() const;

    // Moves the sliders. Only the scores are recalculated (the checks are not redone).
    // Returns false and changes nothing if the sliders are invalid.
    bool setWeights(const ScoringWeights &weights);

    // Locks a student into a specific university seat so subsequent runs exclude both
    // the student (Set 1) and that seat (Set 2) from the matching pool while keeping
    // the locked placement in the returned result (with locked = true).
    // If seatLabelOverride matches an unclaimed seat at that university, it claims that slot;
    // otherwise it claims the first unclaimed seat. If scoreOverride >= 0, preserves that score.
    bool lockPlacement(int studentIndex,
                       const std::string &universitySlug,
                       double scoreOverride = -1.0,
                       const std::string &seatLabelOverride = "");

    // Unlocks a previously locked student and frees their claimed seat back into the pool.
    bool unlockPlacement(int studentIndex);
    void clearLockedPlacements();
    bool isStudentLocked(int studentIndex) const;
    int lockedCount() const;

    // Option 1: the most students placed. Scores are ignored.
    AdminMatchResult runMostPlaced() const;

    // Option 2: the most students placed, then the best total fit.
    AdminMatchResult runBestFit() const;

    // Option 4: the highest total score, even if fewer students are placed.
    // (Compare option 2, which places the most students first.)
    AdminMatchResult runHighestScore() const;

    // Option 3: a ranked shortlist of eligible students for every university.
    // maxPerUniversity limits how many are listed per university (0 or less = everyone).
    AdminShortlistResult runTopCandidates(int maxPerUniversity) const;

    // Minimum check: does the normal run of the chosen option (1, 2 or 4) and returns its
    // result UNCHANGED, plus, for every university with a minimum above 0, whether the
    // minimum was met and, if not, which students could fill it and what it would cost them.
    // Nobody is moved. Unknown slugs are ignored; a minimum below 0 or above the
    // university's seat count makes the whole report invalid.
    AdminMinimumReport runWithMinimumCheck(AllocationOption option,
                                           const Vector<AdminSeatMinimum> &minimums) const;

private:
    struct LockedSeat
    {
        int studentIndex = -1;
        int universityIndex = -1;
        int seatIndex = -1;
        double score = 0.0;
    };

    Vector<AdminStudent> students;          // our own copy, so positions can never shift
    Vector<AdminUniversity> universities;   // our own copy, so positions can never shift
    AdminFitScorer scorer;                  // built from the copies above
    AdminSeatTable seats;                   // built from the same universities copy
    Vector<LockedSeat> lockedPlacements;    // finalized placements excluded from solver pool
    Vector<bool> lockedStudent;             // true if student index is currently locked
    Vector<bool> lockedSeat;                // true if seat index is currently claimed by a lock
};