// Standalone Averaged Structured Perceptron weight recovery (C++17, stdlib only).
// Mirrors src/services/admin_scoring.cpp and src/services/admin_allocator.cpp.
// Build & run:
//   clang++ -std=c++17 -O2 -Wall -Wextra experiments/weight_recovery.cpp -o /tmp/weight_recovery
//   /tmp/weight_recovery experiments

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using Vec4 = std::array<double, 4>; // [preference, gpa, statement, fairness]

constexpr double PREF[4] = {1.0, 0.7, 0.4, 0.1}, MIN_GPA = 2.8, MAX_GPA = 4.0, MAX_STMT = 10.0;

struct Student { double gpa, stmt; bool prior; int prefs[3]; };
struct Uni { std::string slug, tier; int seats; double minGpa; }; // 0 = unknown
struct Cohort {
    int id = 0, placed = 0;
    bool allowUnranked = false;
    std::vector<Student> S;
    std::vector<Uni> U;
    std::vector<int> seatUni, targetUni;
    std::vector<double> targetScore;
    Vec4 targetPhi{};
};
struct Match { std::vector<int> uni; std::vector<double> score; Vec4 phi{}; int placed = 0; };
struct LearnResult { Vec4 finalW{}, snappedW{}; double ms = 0, trainPct = 0, heldoutPct = 0, snappedPct = 0; };
struct Scenario { std::string id; int nCohorts, nS, nU, seats; bool allowUnranked; Vec4 trueW, startW; double noise; int epochs; unsigned seed; };

static double clamp01(double x) { return std::max(0.0, std::min(1.0, x)); }

static int rankOf(const Student &s, int u) {
    for (int r = 0; r < 3; ++r) if (s.prefs[r] == u) return r;
    return -1;
}

static bool eligible(const Student &s, const Uni &u, int r, bool allowUnranked) {
    return s.gpa >= MIN_GPA && (u.minGpa == 0.0 || s.gpa >= u.minGpa) && (r >= 0 || allowUnranked);
}

static Vec4 factorsOf(const Student &s, int r) {
    return {r >= 0 ? PREF[r] : PREF[3], clamp01((s.gpa - MIN_GPA) / (MAX_GPA - MIN_GPA)),
            clamp01(s.stmt / MAX_STMT), s.prior ? 0.0 : 1.0};
}

static double blend(const Vec4 &f, const Vec4 &w) {
    double sum = w[0] + w[1] + w[2] + w[3];
    return sum > 0.0 ? (w[0] * f[0] + w[1] * f[1] + w[2] * f[2] + w[3] * f[3]) / sum : 0.0;
}

// 1. Cardinality-first exact Hungarian solver (Kuhn-Munkres)
static Match solveBestFit(const Cohort &c, const Vec4 &w, const std::vector<double> *noise = nullptr) {
    int nS = (int)c.S.size(), nU = (int)c.U.size(), nSeats = (int)c.seatUni.size();
    Match out{std::vector<int>(nS, -1), std::vector<double>(nS, 0.0), {}, 0};
    if (!nS || !nSeats) return out;

    double bonus = nS + 1.0, maxW = 0.0;
    std::vector<double> pairW(nS * nU), pairSc(nS * nU);
    std::vector<char> ok(nS * nU, 0);
    for (int s = 0; s < nS; ++s)
        for (int u = 0; u < nU; ++u) {
            int r = rankOf(c.S[s], u);
            if (!eligible(c.S[s], c.U[u], r, c.allowUnranked)) continue;
            double sc = blend(factorsOf(c.S[s], r), w);
            double ew = std::max(1e-6, bonus + sc + (noise ? (*noise)[s * nU + u] : 0.0));
            ok[s * nU + u] = 1; pairSc[s * nU + u] = sc; pairW[s * nU + u] = ew;
            maxW = std::max(maxW, ew);
        }
    if (maxW <= 0.0) return out;

    int K = std::max(nS, nSeats);
    std::vector<double> cost((size_t)K * K, maxW), uPot(K + 1), vPot(K + 1);
    std::vector<int> p(K + 1), way(K + 1);
    for (int s = 0; s < nS; ++s)
        for (int seat = 0; seat < nSeats; ++seat)
            if (int u = c.seatUni[seat]; ok[s * nU + u]) cost[(size_t)s * K + seat] = maxW - pairW[s * nU + u];

    const double INF = std::numeric_limits<double>::infinity();
    for (int i = 1; i <= K; ++i) {
        p[0] = i; int j0 = 0;
        std::vector<double> minv(K + 1, INF);
        std::vector<char> used(K + 1, 0);
        do {
            used[j0] = 1; int i0 = p[j0], j1 = 0; double delta = INF;
            const double *row = &cost[(size_t)(i0 - 1) * K];
            for (int j = 1; j <= K; ++j) if (!used[j]) {
                double cur = row[j - 1] - uPot[i0] - vPot[j];
                if (cur < minv[j]) { minv[j] = cur; way[j] = j0; }
                if (minv[j] < delta) { delta = minv[j]; j1 = j; }
            }
            for (int j = 0; j <= K; ++j) {
                if (used[j]) { uPot[p[j]] += delta; vPot[j] -= delta; }
                else minv[j] -= delta;
            }
            j0 = j1;
        } while (p[j0] != 0);
        do { int j1 = way[j0]; p[j0] = p[j1]; j0 = j1; } while (j0 != 0);
    }
    for (int j = 1; j <= nSeats; ++j) {
        int s = p[j] - 1, u = c.seatUni[j - 1];
        if (s < 0 || s >= nS || !ok[s * nU + u]) continue;
        Vec4 f = factorsOf(c.S[s], rankOf(c.S[s], u));
        out.uni[s] = u; out.score[s] = pairSc[s * nU + u]; out.placed++;
        for (int k = 0; k < 4; ++k) out.phi[k] += f[k];
    }
    return out;
}

// 2. Synthetic cohort generator
static Cohort generateCohort(int id, int nS, int nU, int seats, bool allowUnranked,
                             const Vec4 &trueW, std::mt19937 &rng, double noiseStd = 0.0) {
    Cohort c{id, 0, allowUnranked, {}, {}, {}, {}, {}, {}};
    std::uniform_real_distribution<double> u01(0.0, 1.0);
    int nFlagship = std::max(1, (nU * 3) / 10);
    for (int u = 0; u < nU; ++u) {
        std::ostringstream slug;
        slug << "partner-" << std::setw(nU >= 100 ? 3 : 2) << std::setfill('0') << (u + 1);
        double minGpa = u01(rng) < 0.30 ? std::round((3.00 + 0.50 * u01(rng)) * 100.0) / 100.0 : 0.0;
        c.U.push_back({slug.str(), u < nFlagship ? "flagship" : "standard", seats, minGpa});
        for (int k = 0; k < seats; ++k) c.seatUni.push_back(u);
    }
    for (int s = 0; s < nS; ++s) {
        Student st{std::round((2.80 + 1.20 * u01(rng)) * 100.0) / 100.0,
                   std::round((3.0 + 7.0 * u01(rng)) * 10.0) / 10.0, u01(rng) < 0.35, {-1, -1, -1}};
        for (int r = 0; r < 3; ++r)
            for (int t = 0; t < 40; ++t) {
                int cand = u01(rng) < 0.55 ? (int)(rng() % (unsigned)nFlagship) : (int)(rng() % (unsigned)nU);
                if (std::find(st.prefs, st.prefs + r, cand) == st.prefs + r) { st.prefs[r] = cand; break; }
            }
        c.S.push_back(st);
    }
    std::vector<double> noise;
    if (noiseStd > 0.0) {
        std::normal_distribution<double> nd(0.0, noiseStd);
        noise.resize((size_t)nS * nU);
        for (double &v : noise) v = nd(rng);
    }
    Match target = solveBestFit(c, trueW, noise.empty() ? nullptr : &noise);
    c.targetUni = std::move(target.uni); c.targetScore = std::move(target.score);
    c.targetPhi = target.phi; c.placed = target.placed;
    return c;
}

// 3. Averaged Structured Perceptron on the 3-simplex
static Vec4 projectSimplex(Vec4 x) {
    Vec4 u = x; std::sort(u.begin(), u.end(), std::greater<double>());
    double cssv = 0.0, theta = 0.0; int rho = 0;
    for (int i = 0; i < 4; ++i) { cssv += u[i]; if (u[i] - (cssv - 1.0) / (i + 1) > 0.0) rho = i; }
    for (int i = 0; i <= rho; ++i) theta += u[i];
    theta = (theta - 1.0) / (rho + 1);
    Vec4 out{}; double sum = 0.0;
    for (int i = 0; i < 4; ++i) { out[i] = std::max(0.0, x[i] - theta); sum += out[i]; }
    if (sum <= 1e-12) return {0.25, 0.25, 0.25, 0.25};
    for (double &v : out) v /= sum;
    return out;
}

static Vec4 snap05(const Vec4 &w) {
    std::array<int, 4> ticks{}, order{0, 1, 2, 3}; std::array<double, 4> rem{}; int used = 0;
    for (int i = 0; i < 4; ++i) {
        double raw = std::max(0.0, w[i]) / 0.05;
        ticks[i] = (int)std::floor(raw); rem[i] = raw - ticks[i]; used += ticks[i];
    }
    std::sort(order.begin(), order.end(), [&](int a, int b) { return rem[a] > rem[b]; });
    for (int i = 0; i < 20 - used; ++i) ticks[order[i % 4]]++;
    return {ticks[0] * 0.05, ticks[1] * 0.05, ticks[2] * 0.05, ticks[3] * 0.05};
}

static double l1Err(const Vec4 &a, const Vec4 &b) {
    return std::fabs(a[0]-b[0]) + std::fabs(a[1]-b[1]) + std::fabs(a[2]-b[2]) + std::fabs(a[3]-b[3]);
}
static double maxErr(const Vec4 &a, const Vec4 &b) {
    return std::max({std::fabs(a[0]-b[0]), std::fabs(a[1]-b[1]), std::fabs(a[2]-b[2]), std::fabs(a[3]-b[3])});
}
static double agreePct(const std::vector<Cohort> &cohorts, const Vec4 &w) {
    int ok = 0, total = 0;
    for (const Cohort &c : cohorts) {
        Match m = solveBestFit(c, w);
        for (size_t s = 0; s < c.S.size(); ++s) ok += (m.uni[s] == c.targetUni[s]);
        total += (int)c.S.size();
    }
    return total ? 100.0 * ok / total : 0.0;
}

static LearnResult learnWeights(const std::vector<Cohort> &train, const std::vector<Cohort> &test,
                                const Vec4 &trueW, const Vec4 &startW, int epochs,
                                std::ofstream *histCsv = nullptr) {
    Vec4 targetPhi{}, w = projectSimplex(startW), g2{1e-8, 1e-8, 1e-8, 1e-8}, avgSum{};
    int totalTrain = 0, avgCount = 0;
    for (const Cohort &c : train) {
        for (int k = 0; k < 4; ++k) targetPhi[k] += c.targetPhi[k];
        totalTrain += (int)c.S.size();
    }
    auto t0 = std::chrono::steady_clock::now();
    for (int ep = 0; ep < epochs; ++ep) {
        Vec4 predPhi{}, diff{}; int trainOk = 0; double norm2 = 0.0;
        for (const Cohort &c : train) {
            Match m = solveBestFit(c, w);
            for (int k = 0; k < 4; ++k) predPhi[k] += m.phi[k];
            for (size_t s = 0; s < c.S.size(); ++s) trainOk += (m.uni[s] == c.targetUni[s]);
        }
        for (int k = 0; k < 4; ++k) { diff[k] = targetPhi[k] - predPhi[k]; norm2 += diff[k] * diff[k]; }
        double norm = std::sqrt(norm2);
        Vec4 avg = avgCount ? projectSimplex({avgSum[0]/avgCount, avgSum[1]/avgCount, avgSum[2]/avgCount, avgSum[3]/avgCount}) : w;
        if (histCsv)
            *histCsv << ep << std::fixed << std::setprecision(5)
                     << "," << w[0] << "," << w[1] << "," << w[2] << "," << w[3]
                     << "," << avg[0] << "," << avg[1] << "," << avg[2] << "," << avg[3]
                     << "," << l1Err(trueW, avg) << "," << maxErr(trueW, avg) << std::setprecision(2)
                     << "," << (totalTrain ? 100.0 * trainOk / totalTrain : 0.0) << "," << agreePct(test, avg)
                     << std::setprecision(4) << "," << norm << "\n";
        if (norm < 1e-12) { for (int k = 0; k < 4; ++k) avgSum[k] += w[k]; avgCount++; break; }
        Vec4 nextW;
        for (int k = 0; k < 4; ++k) { double gk = diff[k] / norm; g2[k] += gk * gk; nextW[k] = w[k] + (0.25 / std::sqrt(g2[k])) * gk; }
        w = projectSimplex(nextW);
        if (ep >= epochs / 2) { for (int k = 0; k < 4; ++k) avgSum[k] += w[k]; avgCount++; }
    }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    Vec4 fw = avgCount ? projectSimplex({avgSum[0]/avgCount, avgSum[1]/avgCount, avgSum[2]/avgCount, avgSum[3]/avgCount}) : w;
    Vec4 sw = snap05(fw);
    return {fw, sw, ms, agreePct(train, fw), agreePct(test, fw), agreePct(test, sw)};
}

static std::string fmtVec(const Vec4 &v) {
    std::ostringstream o;
    o << std::fixed << std::setprecision(3) << "(" << v[0] << ", " << v[1] << ", " << v[2] << ", " << v[3] << ")";
    return o.str();
}

// 4. Experiment suite & CSV export
int main(int argc, char **argv) {
    fs::path outDir = argc > 1 ? fs::path(argv[1]) : fs::path("experiments");
    fs::create_directories(outDir);
    const Vec4 defW = {0.65 / 1.65, 0.45 / 1.65, 0.35 / 1.65, 0.20 / 1.65}, farW = {0.05, 0.05, 0.15, 0.75};
    const std::vector<Scenario> specs = {
        {"primary_5x100_exact",   5, 100,  20, 2, false, defW, farW, 0.00, 60,  42},
        {"single_1x100_exact",    1, 100,  20, 2, false, defW, farW, 0.00, 60, 101},
        {"large_1x500_app_scale", 1, 500, 155, 2, false, defW, farW, 0.00, 40, 202},
        {"alt_policy_gpa_heavy",  5, 100,  20, 2, false, {0.20, 0.50, 0.10, 0.20}, {0.70, 0.10, 0.10, 0.10}, 0.00, 60, 303},
        {"noisy_human_moderate",  5, 100,  20, 2, false, defW, farW, 0.05, 60, 404},
        {"noisy_human_heavy",     5, 100,  20, 2, false, defW, farW, 0.10, 60, 505},
        {"control_no_contention", 5,  60,  30, 3, true,  defW, farW, 0.00, 60, 606},
    };

    std::ofstream sumCsv(outDir / "scenario_summary.csv");
    sumCsv << "scenario,cohorts,students_per_cohort,placed_per_cohort,noise_std,true_p,true_g,true_s,true_f,"
           << "rec_p,rec_g,rec_s,rec_f,l1_error,max_abs_error,train_agreement_pct,heldout_agreement_pct,snapped_heldout_pct,runtime_ms\n";
    std::vector<Cohort> primaryTrain; Vec4 primaryRec{};

    for (size_t i = 0; i < specs.size(); ++i) {
        const Scenario &sp = specs[i];
        std::mt19937 rng(sp.seed);
        std::vector<Cohort> train, test; int placedSum = 0;
        for (int t = 0; t < sp.nCohorts; ++t) {
            train.push_back(generateCohort(t + 1, sp.nS, sp.nU, sp.seats, sp.allowUnranked, sp.trueW, rng, sp.noise));
            placedSum += train.back().placed;
        }
        for (int t = 0; t < 3; ++t)
            test.push_back(generateCohort(101 + t, sp.nS, sp.nU, sp.seats, sp.allowUnranked, sp.trueW, rng));

        std::ofstream histCsv;
        if (i == 0) {
            histCsv.open(outDir / "training_history.csv");
            histCsv << "iteration,w_pref,w_gpa,w_statement,w_fairness,avg_w_pref,avg_w_gpa,avg_w_statement,avg_w_fairness,"
                    << "l1_error,max_abs_error,train_agreement_pct,heldout_agreement_pct,grad_norm\n";
        }
        LearnResult r = learnWeights(train, test, sp.trueW, sp.startW, sp.epochs, i == 0 ? &histCsv : nullptr);
        double mx = maxErr(sp.trueW, r.finalW);
        sumCsv << sp.id << "," << sp.nCohorts << "," << sp.nS << std::fixed
               << std::setprecision(1) << "," << (double)placedSum / sp.nCohorts
               << std::setprecision(2) << "," << sp.noise << std::setprecision(4)
               << "," << sp.trueW[0] << "," << sp.trueW[1] << "," << sp.trueW[2] << "," << sp.trueW[3]
               << "," << r.finalW[0] << "," << r.finalW[1] << "," << r.finalW[2] << "," << r.finalW[3]
               << "," << l1Err(sp.trueW, r.finalW) << "," << mx << std::setprecision(2)
               << "," << r.trainPct << "," << r.heldoutPct << "," << r.snappedPct << std::setprecision(1) << "," << r.ms << "\n";
        std::cout << std::left << std::setw(23) << sp.id << " | Rec " << fmtVec(r.finalW)
                  << " | MaxErr " << std::fixed << std::setprecision(3) << mx
                  << " | HeldOut " << std::setprecision(1) << std::setw(5) << r.heldoutPct << "% | " << r.ms << " ms\n";
        if (i == 0) { primaryTrain = std::move(train); primaryRec = r.finalW; }
    }

    std::ofstream uniCsv(outDir / "synthetic_universities.csv");
    uniCsv << "cohort_id,university_slug,tier,seats,min_gpa_known,min_gpa\n" << std::fixed << std::setprecision(2);
    for (const Cohort &c : primaryTrain)
        for (const Uni &u : c.U)
            uniCsv << c.id << "," << u.slug << "," << u.tier << "," << u.seats << "," << (u.minGpa > 0.0) << "," << u.minGpa << "\n";

    std::ofstream stuCsv(outDir / "synthetic_students.csv");
    stuCsv << "cohort_id,student_id,gpa,gpa_factor,statement_rating,statement_factor,studied_abroad_before,fairness_factor,"
           << "pref_1,pref_2,pref_3,true_assigned_university,true_assigned_rank,true_fit_score,recovered_assigned_university,match_agrees\n";
    for (const Cohort &c : primaryTrain) {
        Match rec = solveBestFit(c, primaryRec);
        for (size_t s = 0; s < c.S.size(); ++s) {
            const Student &st = c.S[s]; int tU = c.targetUni[s], rU = rec.uni[s];
            int tRank = tU >= 0 ? rankOf(st, tU) + 1 : 0;
            Vec4 f = factorsOf(st, tU >= 0 ? rankOf(st, tU) : -1);
            stuCsv << c.id << "," << s + 1 << std::fixed << std::setprecision(2) << "," << st.gpa
                   << std::setprecision(4) << "," << f[1] << std::setprecision(1) << "," << st.stmt
                   << std::setprecision(4) << "," << f[2] << "," << st.prior << std::setprecision(1) << "," << f[3]
                   << "," << (st.prefs[0] >= 0 ? c.U[st.prefs[0]].slug : "")
                   << "," << (st.prefs[1] >= 0 ? c.U[st.prefs[1]].slug : "")
                   << "," << (st.prefs[2] >= 0 ? c.U[st.prefs[2]].slug : "")
                   << "," << (tU >= 0 ? c.U[tU].slug : "UNPLACED") << "," << tRank
                   << std::setprecision(4) << "," << (tU >= 0 ? c.targetScore[s] : 0.0)
                   << "," << (rU >= 0 ? c.U[rU].slug : "UNPLACED") << "," << (tU == rU) << "\n";
        }
    }

    std::mt19937 testRng(specs[0].seed + 999);
    std::vector<Cohort> robTest;
    for (int t = 0; t < 3; ++t) robTest.push_back(generateCohort(201 + t, 100, 20, 2, false, defW, testRng));
    const std::pair<const char *, Vec4> starts[] = {
        {"Fairness-heavy", {0.05, 0.05, 0.15, 0.75}}, {"Uniform", {0.25, 0.25, 0.25, 0.25}},
        {"Preference-only", {0.97, 0.01, 0.01, 0.01}}, {"GPA-only", {0.01, 0.97, 0.01, 0.01}},
        {"Statement-heavy", {0.10, 0.10, 0.75, 0.05}},
    };
    std::cout << "\nStart-point robustness (primary 5x100):\n";
    for (const auto &cfg : starts) {
        LearnResult r = learnWeights(primaryTrain, robTest, defW, cfg.second, 60);
        std::cout << "  " << std::left << std::setw(16) << cfg.first << " | Rec " << fmtVec(r.finalW)
                  << " | MaxErr " << std::fixed << std::setprecision(3) << maxErr(defW, r.finalW)
                  << " | HeldOut " << std::setprecision(1) << r.heldoutPct << "% | " << r.ms << " ms\n";
    }
    return 0;
}
