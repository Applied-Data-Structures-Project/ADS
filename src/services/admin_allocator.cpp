// admin_allocator.cpp
// Runs the admin seat-matching algorithms (Hopcroft-Karp, Hungarian, and shortlist ranking)
// using our custom BipartiteGraph, Heap, HashMap, and mergeSort with cycle-scoped seat locks.

#include "services/admin_allocator.hpp"

#include "bipartite.hpp"
#include "heap.hpp"
#include "hashmap.hpp"
#include "mergesort.hpp"

namespace
{

// Adds every seat edge to the graph. The bonus is added to each score: 0 for option 1
// (it ignores scores anyway), a large number for option 2 (see runBestFit).
void addEdgesToGraph(const Vector<AdminSeatEdge> &edges, double bonus,
                     BipartiteGraph<int, int> &graph)
{
    for (int i = 0; i < edges.size(); ++i)
        graph.add_edge(edges[i].studentIndex, edges[i].seatIndex, edges[i].score + bonus);
}

// One flat list holding the score of every (student, university) pair, so a placed
// student's score can be found instantly.
Vector<double> buildScoreLookup(const Vector<PairResult> &pairs, int studentCount, int universityCount)
{
    Vector<double> scoreOf(studentCount * universityCount, 0.0);
    for (int i = 0; i < pairs.size(); ++i)
    {
        const PairResult &pair = pairs[i];
        if (pair.eligible())
            scoreOf[pair.studentIndex * universityCount + pair.universityIndex] = pair.score;
    }
    return scoreOf;
}

// For every (student, university) pair that is eligible, the position of that pair in the
// scorer's list. Pairs that are not eligible get -1.
Vector<int> buildPairLookup(const Vector<PairResult> &pairs, int studentCount, int universityCount)
{
    Vector<int> where(studentCount * universityCount, -1);
    for (int i = 0; i < pairs.size(); ++i)
    {
        const PairResult &pair = pairs[i];
        if (pair.eligible())
            where[pair.studentIndex * universityCount + pair.universityIndex] = i;
    }
    return where;
}

// Turns the matcher's answer (pairs of student number and seat number) plus any locked
// placements into the snapshot result: who is placed at each university, and who is not placed.
// Returns an invalid (empty) result if the answer is impossible.
template <typename LockedList>
AdminMatchResult buildResultWithLocks(const Vector<AdminStudent> &students,
                                      const Vector<AdminUniversity> &universities,
                                      const AdminSeatTable &seats,
                                      const AdminFitScorer &scorer,
                                      const LockedList &locks,
                                      const Vector<Pair<int, int>> &matched)
{
    AdminMatchResult result; // starts invalid and empty
    int universityCount = universities.size();

    // One section per university, even if nobody ends up there.
    for (int u = 0; u < universityCount; ++u)
    {
        AdminUniversityResult section;
        section.slug = universities[u].slug;
        section.name = universities[u].name;
        section.totalSeats = seats.universitySeats(u).totalSeats;
        section.seatsAssumed = seats.universitySeats(u).assumed;
        result.byUniversity.push_back(section);
    }

    Vector<double> scoreOf = buildScoreLookup(scorer.pairs(), students.size(), universityCount);
    Vector<bool> isPlaced(students.size(), false);
    Vector<int> placedSeats;

    // Emit finalized (locked) placements first so they keep their claimed seat slot and score.
    for (int i = 0; i < locks.size(); ++i)
    {
        int student = locks[i].studentIndex;
        int seat = locks[i].seatIndex;
        int university = locks[i].universityIndex;
        if (student < 0 || student >= students.size() || university < 0 || university >= universityCount ||
            seat < 0 || seat >= seats.seatCount() || isPlaced[student])
            return AdminMatchResult();

        AdminPlacedStudent placed;
        placed.student = students[student];
        placed.seatLabel = seats.slot(seat).label;
        placed.score = locks[i].score;
        placed.locked = true;
        result.byUniversity[university].placed.push_back(placed);

        isPlaced[student] = true;
        placedSeats.push_back(seat);
    }

    for (int i = 0; i < matched.size(); ++i)
    {
        int student = matched[i].first;
        int seat = matched[i].second;
        int university = seats.universityOfSeat(seat);
        if (student < 0 || student >= students.size() || university < 0 || isPlaced[student])
            return AdminMatchResult(); // impossible answer: report invalid

        AdminPlacedStudent placed;
        placed.student = students[student];
        placed.seatLabel = seats.slot(seat).label;
        placed.score = scoreOf[student * universityCount + university];
        placed.locked = false;
        result.byUniversity[university].placed.push_back(placed);

        isPlaced[student] = true;
        placedSeats.push_back(seat);
    }

    // Check that no seat used twice, and no university over its seat count.
    if (!seats.countSeatsLeft(placedSeats).valid)
        return AdminMatchResult();

    // Everyone who was not placed is pushed into the unplaced list.
    for (int s = 0; s < students.size(); ++s)
    {
        if (!isPlaced[s])
            result.unplaced.push_back(students[s]);
    }

    result.valid = true;
    return result;
}

template <typename LockedList>
void excludeLockedFromGraph(const LockedList &locks, BipartiteGraph<int, int> &graph)
{
    for (int i = 0; i < locks.size(); ++i)
    {
        graph.exclude_node_set1(locks[i].studentIndex);
        graph.exclude_node_set2(locks[i].seatIndex);
    }
}

// Runs the matcher exactly the way option 1, 2 or 4 does and returns its answer
// (pairs of student number and seat number). Same edges, same bonus, same locked
// nodes left out, and the same graph function as runMostPlaced / runBestFit / runHighestScore.
template <typename LockedList>
Vector<Pair<int, int>> runChosenMatcher(AllocationOption option,
                                        const AdminSeatTable &seats,
                                        const AdminFitScorer &scorer,
                                        int studentCount,
                                        const LockedList &locks)
{
    double bonus = 0.0;                          // option 1 and option 4: no bonus
    if (option == AllocationOption::BestFit)
        bonus = studentCount + 1.0;              // option 2: the same bonus as runBestFit

    BipartiteGraph<int, int> graph;
    addEdgesToGraph(seats.buildEdges(scorer.pairs()), bonus, graph);
    excludeLockedFromGraph(locks, graph);

    if (option == AllocationOption::MostPlaced)
        return graph.get_max_cardinality_matching();   // option 1: Hopcroft-Karp
    return graph.get_max_weight_matching();             // options 2 and 4: Hungarian
}

// Which of the student's choices this university is: 1, 2 or 3, or 4 if they did not rank it.
int choiceNumber(const AdminStudent &student, const std::string &slug)
{
    for (int k = 0; k < 3; ++k)
    {
        if (!student.prefs[k].empty() && student.prefs[k] == slug)
            return k + 1;
    }
    return 4;
}

// The order of a university's "could fill" list, used by mergeSort.
// 1. unplaced students first (moving them costs nobody a seat);
// 2. then the smallest drop in preference (choiceHere - currentChoice);
// 3. then the higher score at this university.
// A full tie returns false both ways, so mergeSort keeps the student order.
bool candidateComesBefore(const AdminMinimumCandidate &a, const AdminMinimumCandidate &b)
{
    bool aUnplaced = (a.currentChoice == 0);
    bool bUnplaced = (b.currentChoice == 0);
    if (aUnplaced != bUnplaced)
        return aUnplaced;

    int aDrop = a.choiceHere - a.currentChoice;
    int bDrop = b.choiceHere - b.currentChoice;
    if (aDrop != bDrop)
        return aDrop < bDrop;

    return a.scoreHere > b.scoreHere;
}

}

// Copies the lists first, then builds the scorer and the seat table FROM THE COPIES
// (the members are declared in this order, so students and universities exist before
// the scorer and seat table are built). Both therefore use the same university list ensuring correctness.
AdminAllocator::AdminAllocator(const Vector<AdminStudent> &studentList,
                               const Vector<AdminUniversity> &universityList,
                               const Vector<AdminSeatCount> &adminSeatCounts,
                               bool allowUnranked,
                               const ScoringWeights &weights,
                               int defaultSeats)
    : students(studentList),
      universities(universityList),
      scorer(students, universities, allowUnranked, weights),
      seats(universities, adminSeatCounts, defaultSeats),
      lockedStudent(students.size(), false),
      lockedSeat(seats.seatCount(), false)
{
}

bool AdminAllocator::valid() const
{
    return seats.valid() && scorer.weightsApplied();
}

// Passes the sliders to the scorer
bool AdminAllocator::setWeights(const ScoringWeights &weights)
{
    return scorer.setWeights(weights);
}

bool AdminAllocator::lockPlacement(int studentIndex,
                                   const std::string &universitySlug,
                                   double scoreOverride,
                                   const std::string &seatLabelOverride)
{
    if (!valid())
        return false;
    if (studentIndex < 0 || studentIndex >= students.size())
        return false;
    if (lockedStudent[studentIndex])
        return false;

    int universityIndex = -1;
    for (int u = 0; u < universities.size(); ++u)
    {
        if (universities[u].slug == universitySlug)
        {
            universityIndex = u;
            break;
        }
    }
    if (universityIndex < 0)
        return false;

    const AdminUniversitySeats &uniSeats = seats.universitySeats(universityIndex);
    if (uniSeats.totalSeats <= 0 || uniSeats.firstSeatIndex < 0)
        return false;

    int chosenSeat = -1;
    if (!seatLabelOverride.empty())
    {
        for (int k = 0; k < uniSeats.totalSeats; ++k)
        {
            int idx = uniSeats.firstSeatIndex + k;
            if (!lockedSeat[idx] && seats.slot(idx).label == seatLabelOverride)
            {
                chosenSeat = idx;
                break;
            }
        }
    }
    if (chosenSeat < 0)
    {
        for (int k = 0; k < uniSeats.totalSeats; ++k)
        {
            int idx = uniSeats.firstSeatIndex + k;
            if (!lockedSeat[idx])
            {
                chosenSeat = idx;
                break;
            }
        }
    }
    if (chosenSeat < 0)
        return false;

    double finalScore = scoreOverride;
    if (finalScore < 0.0)
    {
        finalScore = 0.0;
        const Vector<PairResult> &pairs = scorer.pairs();
        for (int i = 0; i < pairs.size(); ++i)
        {
            if (pairs[i].studentIndex == studentIndex && pairs[i].universityIndex == universityIndex)
            {
                finalScore = pairs[i].eligible() ? pairs[i].score : 0.0;
                break;
            }
        }
    }

    LockedSeat lock;
    lock.studentIndex = studentIndex;
    lock.universityIndex = universityIndex;
    lock.seatIndex = chosenSeat;
    lock.score = finalScore;
    lockedPlacements.push_back(lock);
    lockedStudent[studentIndex] = true;
    lockedSeat[chosenSeat] = true;
    return true;
}

bool AdminAllocator::unlockPlacement(int studentIndex)
{
    if (studentIndex < 0 || studentIndex >= lockedStudent.size() || !lockedStudent[studentIndex])
        return false;

    int found = -1;
    for (int i = 0; i < lockedPlacements.size(); ++i)
    {
        if (lockedPlacements[i].studentIndex == studentIndex)
        {
            found = i;
            break;
        }
    }
    if (found < 0)
        return false;

    lockedStudent[studentIndex] = false;
    lockedSeat[lockedPlacements[found].seatIndex] = false;

    Vector<LockedSeat> remaining;
    remaining.reserve(lockedPlacements.size() - 1);
    for (int i = 0; i < lockedPlacements.size(); ++i)
    {
        if (i != found)
            remaining.push_back(lockedPlacements[i]);
    }
    lockedPlacements = remaining;
    return true;
}

void AdminAllocator::clearLockedPlacements()
{
    lockedPlacements = Vector<LockedSeat>();
    lockedStudent.assign(students.size(), false);
    lockedSeat.assign(seats.seatCount(), false);
}

bool AdminAllocator::isStudentLocked(int studentIndex) const
{
    if (studentIndex < 0 || studentIndex >= lockedStudent.size())
        return false;
    return lockedStudent[studentIndex];
}

int AdminAllocator::lockedCount() const
{
    return lockedPlacements.size();
}

// Option 1: build the graph from the seat table's lines, exclude locked nodes, run Hopcroft-Karp then build the result.
AdminMatchResult AdminAllocator::runMostPlaced() const
{
    if (!valid())
        return AdminMatchResult();

    BipartiteGraph<int, int> graph;
    addEdgesToGraph(seats.buildEdges(scorer.pairs()), 0.0, graph);
    excludeLockedFromGraph(lockedPlacements, graph);
    Vector<Pair<int, int>> matched = graph.get_max_cardinality_matching();
    return buildResultWithLocks(students, universities, seats, scorer, lockedPlacements, matched);
}

// Option 2: Hungarian algorithm maximising the total score, with a bonus added to every
// score so that placing one more student always beats any gain in scores. Scores then only
// decide between ways of placing the same number of students. The bonus also keeps every
// edge weight above 0, which the Hungarian code needs to tell real edges from its padding.
AdminMatchResult AdminAllocator::runBestFit() const
{
    if (!valid())
        return AdminMatchResult();

    double bonus = students.size() + 1.0;
    BipartiteGraph<int, int> graph;
    addEdgesToGraph(seats.buildEdges(scorer.pairs()), bonus, graph);
    excludeLockedFromGraph(lockedPlacements, graph);
    Vector<Pair<int, int>> matched = graph.get_max_weight_matching();
    return buildResultWithLocks(students, universities, seats, scorer, lockedPlacements, matched);
}

// Option 3: the same as option 2 but with NO bonus, so the Hungarian algorithm maximises the
// total score and nothing else. This is quality first.
AdminMatchResult AdminAllocator::runHighestScore() const
{
    if (!valid())
        return AdminMatchResult();

    BipartiteGraph<int, int> graph;
    addEdgesToGraph(seats.buildEdges(scorer.pairs()), 0.0, graph);
    excludeLockedFromGraph(lockedPlacements, graph);
    Vector<Pair<int, int>> matched = graph.get_max_weight_matching();
    return buildResultWithLocks(students, universities, seats, scorer, lockedPlacements, matched);
}

// Minimum check: run option 1, 2 or 4 exactly as normal, then, for every university with a
// minimum, report whether it was met and who could fill it. The matching is never changed.
AdminMinimumReport AdminAllocator::runWithMinimumCheck(AllocationOption option,
                                                       const Vector<AdminSeatMinimum> &minimums) const
{
    if (!valid())
        return AdminMinimumReport();

    int universityCount = universities.size();

    // 1. The admin's minimums, by slug. If a slug repeats, the last one wins (like the seat table).
    HashMap<std::string, int> minimumBySlug;
    for (int i = 0; i < minimums.size(); ++i)
        minimumBySlug.insert(minimums[i].slug, minimums[i].minimum);

    // 2. One minimum per university, in list order (0 = no minimum). Slugs that are not in
    //    the university list are never looked up, so they are ignored. A minimum below 0 or
    //    above the university's seats makes the whole report invalid.
    Vector<int> minimumOf(universityCount, 0);
    for (int u = 0; u < universityCount; ++u)
    {
        const int *minimum = minimumBySlug.get(universities[u].slug);
        if (minimum == nullptr)
            continue;
        if (*minimum < 0 || *minimum > seats.universitySeats(u).totalSeats)
            return AdminMinimumReport();
        minimumOf[u] = *minimum;
    }

    // 3. The normal run, done exactly as the chosen option does it.
    Vector<Pair<int, int>> matched = runChosenMatcher(option, seats, scorer, students.size(), lockedPlacements);
    AdminMatchResult match = buildResultWithLocks(students, universities, seats, scorer, lockedPlacements, matched);
    if (!match.valid)
        return AdminMinimumReport();

    // 4. Where every student ended up: their university's position, or -1 if unplaced.
    //    (buildResultWithLocks has already checked that every number here is in range.)
    Vector<int> placedAt(students.size(), -1);
    for (int i = 0; i < lockedPlacements.size(); ++i)
        placedAt[lockedPlacements[i].studentIndex] = lockedPlacements[i].universityIndex;
    for (int i = 0; i < matched.size(); ++i)
        placedAt[matched[i].first] = seats.universityOfSeat(matched[i].second);

    Vector<double> scoreOf = buildScoreLookup(scorer.pairs(), students.size(), universityCount);
    Vector<int> pairOf = buildPairLookup(scorer.pairs(), students.size(), universityCount);

    AdminMinimumReport report;

    // 5. One check per university that has a minimum, in list order.
    for (int u = 0; u < universityCount; ++u)
    {
        if (minimumOf[u] <= 0)
            continue;

        AdminUniversityMinimum section;
        section.slug = universities[u].slug;
        section.name = universities[u].name;
        section.totalSeats = seats.universitySeats(u).totalSeats;
        section.minimum = minimumOf[u];
        section.filled = match.byUniversity[u].placed.size();   // locked students count too

        if (section.filled >= section.minimum)
        {
            section.status = MinimumStatus::Met;   // couldFill stays empty
            report.byUniversity.push_back(section);
            continue;
        }

        // Everyone who could be moved here: not already here, not locked, and eligible here.
        for (int s = 0; s < students.size(); ++s)
        {
            if (placedAt[s] == u || lockedStudent[s] || pairOf[s * universityCount + u] < 0)
                continue;

            AdminMinimumCandidate candidate;
            candidate.student = students[s];
            candidate.choiceHere = choiceNumber(students[s], universities[u].slug);
            candidate.scoreHere = scoreOf[s * universityCount + u];

            int now = placedAt[s];
            if (now >= 0)
            {
                candidate.currentSlug = universities[now].slug;
                candidate.currentChoice = choiceNumber(students[s], universities[now].slug);
                candidate.currentScore = scoreOf[s * universityCount + now];
            }
            // otherwise unplaced: currentSlug "", currentChoice 0, currentScore 0 (the defaults)

            section.couldFill.push_back(candidate);
        }

        mergeSort(section.couldFill, candidateComesBefore);

        if (section.filled + section.couldFill.size() < section.minimum)
            section.status = MinimumStatus::NotEnoughEligible;
        else
            section.status = MinimumStatus::NeedsMove;

        report.byUniversity.push_back(section);
    }

    // 6. The normal result, untouched.
    report.match = match;
    report.valid = true;
    return report;
}

// Option 3: one Heap per university holds that university's eligible students, ordered by
// fit score (highest on top).
AdminShortlistResult AdminAllocator::runTopCandidates(int maxPerUniversity) const
{
    if (!valid())
        return AdminShortlistResult();

    AdminShortlistResult result;
    int universityCount = universities.size();
    const Vector<PairResult> &pairs = scorer.pairs();

    // Fill the heaps: every eligible pair for unlocked students goes into its university's heap.
    Vector<int> lockedPerUni(universityCount, 0);
    for (int i = 0; i < lockedPlacements.size(); ++i)
        lockedPerUni[lockedPlacements[i].universityIndex]++;

    Vector<Heap<PriorityItem>> heaps(universityCount, Heap<PriorityItem>());
    for (int i = 0; i < pairs.size(); ++i)
    {
        const PairResult &pair = pairs[i];
        if (pair.eligible() && !lockedStudent[pair.studentIndex])
            heaps[pair.universityIndex].push(PriorityItem(pair.studentIndex, pair.score, pair.studentIndex));
    }

    Vector<int> pairOf = buildPairLookup(pairs, students.size(), universityCount);

    // Build one shortlist per university, even if nobody is eligible there.
    for (int u = 0; u < universityCount; ++u)
    {
        AdminUniversityShortlist section;
        section.slug = universities[u].slug;
        section.name = universities[u].name;
        section.totalSeats = seats.universitySeats(u).totalSeats;
        section.seatsAssumed = seats.universitySeats(u).assumed;
        section.lockedSeats = lockedPerUni[u];
        section.eligibleCount = heaps[u].size();

        // How many to list: everyone, or at most maxPerUniversity.
        int listed = heaps[u].size();
        if (maxPerUniversity > 0 && maxPerUniversity < listed)
            listed = maxPerUniversity;

        // Pop the best candidate again and again; each pop gives the next best.
        for (int rank = 1; rank <= listed; ++rank)
        {
            PriorityItem best;
            heaps[u].pop(best);
            const PairResult &pair = pairs[pairOf[best.id * universityCount + u]];

            AdminCandidate candidate;
            candidate.rank = rank;
            candidate.student = students[best.id];
            candidate.score = best.score;
            candidate.minGpaUnknown = pair.minGpaUnknown;
            candidate.statementMissing = pair.statementMissing;
            section.candidates.push_back(candidate);
        }
        result.byUniversity.push_back(section);
    }

    result.valid = true;
    return result;
}