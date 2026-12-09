#include "solver.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>

std::string statusName(Status s) {
    switch (s) {
        case Status::SAT:     return "SAT";
        case Status::UNSAT:   return "UNSAT";
        case Status::TIMEOUT: return "TIMEOUT";
    }
    return "?";
}

namespace {

using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Value of a literal under assignment val (val[v] is -1 unassigned, 0 or 1):
// returns 1 (true), 0 (false) or -1 (unassigned).
int litValue(int lit, const std::vector<int>& val) {
    int v = val[std::abs(lit)];
    if (v < 0) return -1;
    return (lit > 0) ? v : 1 - v;
}

}  // namespace

// ===========================================================================
//  DPLL  (baseline)
// ===========================================================================
//
//  loop:
//    1. unit propagation: while some clause has all literals false except one
//       unassigned literal, that literal is forced to be true.
//       If a clause has ALL literals false -> conflict.
//    2. on conflict: backtrack to the most recent decision whose other value
//       was not tried yet, and flip it. If there is none -> UNSAT.
//    3. otherwise pick an unassigned variable and decide a value.
//       If every variable is assigned -> SAT.

namespace {

// Applies unit propagation until nothing changes.
// Returns false if a conflict (all-false clause) is found.
bool propagateNaive(const CNF& f, std::vector<int>& val, std::vector<int>& trail,
                    SolverStats& st) {
    bool changed = true;
    while (changed) {
        changed = false;
        for (const Clause& cl : f.clauses) {
            int unassignedCount = 0, lastUnassigned = 0;
            bool satisfied = false;
            for (int lit : cl) {
                int lv = litValue(lit, val);
                if (lv == 1) { satisfied = true; break; }
                if (lv == -1) { ++unassignedCount; lastUnassigned = lit; }
            }
            if (satisfied) continue;
            if (unassignedCount == 0) return false;  // every literal false: conflict
            if (unassignedCount == 1) {              // unit clause: forced value
                val[std::abs(lastUnassigned)] = lastUnassigned > 0 ? 1 : 0;
                trail.push_back(std::abs(lastUnassigned));
                ++st.propagations;
                changed = true;
            }
        }
    }
    return true;
}

}  // namespace

SolveResult solveDPLL(const CNF& f, double timeLimitSec) {
    auto start = Clock::now();
    SolveResult res;
    SolverStats& st = res.stats;

    std::vector<int> val(f.numVars + 1, -1);  // -1 = unassigned
    std::vector<int> trail;                   // assigned variables, in order

    // One entry per decision still "open" on the search path.
    struct Decision {
        size_t trailSize;  // size of the trail just before this decision
        int var;
        bool flipped;      // has the second value already been tried?
    };
    std::vector<Decision> decisions;

    long long iter = 0;
    while (true) {
        if ((++iter & 255) == 0 && msSince(start) > timeLimitSec * 1000) {
            res.status = Status::TIMEOUT;
            break;
        }

        // ---- 1. unit propagation ----
        if (!propagateNaive(f, val, trail, st)) {
            ++st.conflicts;
            // ---- 2. backtrack: drop decisions whose both values failed ----
            while (!decisions.empty() && decisions.back().flipped) decisions.pop_back();
            if (decisions.empty()) {  // every possibility was tried
                res.status = Status::UNSAT;
                break;
            }
            Decision& d = decisions.back();
            // undo everything assigned since (and including) this decision
            while (trail.size() > d.trailSize) {
                val[trail.back()] = -1;
                trail.pop_back();
            }
            // try the other value (we always try 0 first, so now 1)
            d.flipped = true;
            val[d.var] = 1;
            trail.push_back(d.var);
            continue;
        }

        // ---- 3. decide: first unassigned variable (pins come first) ----
        int next = 0;
        for (int v = 1; v <= f.numVars; ++v)
            if (val[v] < 0) { next = v; break; }
        if (next == 0) {  // everything assigned and no conflict
            res.status = Status::SAT;
            break;
        }
        ++st.decisions;
        decisions.push_back({trail.size(), next, false});
        val[next] = 0;
        trail.push_back(next);
    }

    if (res.status == Status::SAT) {
        res.model.assign(f.numVars + 1, false);
        for (int v = 1; v <= f.numVars; ++v) res.model[v] = (val[v] == 1);
    }
    st.timeMs = msSince(start);
    return res;
}

// ===========================================================================
//  CDCL  (extension)
// ===========================================================================

namespace {

class CDCL {
public:
    explicit CDCL(const CNF& f) : n(f.numVars) {
        val.assign(n + 1, -1);
        level.assign(n + 1, 0);
        reason.assign(n + 1, -1);
        activity.assign(n + 1, 0.0);
        savedPhase.assign(n + 1, 0);
        seen.assign(n + 1, 0);
        watches.resize(2 * (n + 1));

        for (const Clause& original : f.clauses) {
            // clean the clause: remove duplicate literals, skip tautologies (x v -x)
            Clause cl = original;
            std::sort(cl.begin(), cl.end());
            cl.erase(std::unique(cl.begin(), cl.end()), cl.end());
            bool tautology = false;
            for (size_t i = 0; i + 1 < cl.size(); ++i)
                for (size_t j = i + 1; j < cl.size(); ++j)
                    if (cl[i] == -cl[j]) tautology = true;
            if (tautology) continue;

            if (cl.empty()) { ok = false; return; }
            if (cl.size() == 1) {  // unit clause: set it at level 0
                int lv = value(cl[0]);
                if (lv == 0) { ok = false; return; }
                if (lv == -1) assign(cl[0], -1);
                continue;
            }
            addClause(cl);
        }
    }

    SolveResult solve(double timeLimitSec) {
        auto start = Clock::now();
        SolveResult res;
        st = &res.stats;

        long long conflictsUntilRestart = 100 * luby(1);
        int restartIndex = 1;

        if (!ok) {
            res.status = Status::UNSAT;
        } else {
            long long iter = 0;
            while (true) {
                if ((++iter & 255) == 0 && msSince(start) > timeLimitSec * 1000) {
                    res.status = Status::TIMEOUT;
                    break;
                }
                int confl = propagate();
                if (confl >= 0) {
                    // ---------------- conflict ----------------
                    ++st->conflicts;
                    if (decisionLevel() == 0) {  // conflict without any guess
                        res.status = Status::UNSAT;
                        break;
                    }
                    Clause learnt;
                    int backLevel = analyze(confl, learnt);
                    cancelUntil(backLevel);  // non-chronological backjump
                    if (learnt.size() == 1) {
                        assign(learnt[0], -1);
                    } else {
                        int ci = addClause(learnt);
                        assign(learnt[0], ci);
                    }
                    ++st->learned;
                    varInc /= 0.95;  // VSIDS decay: recent conflicts weigh more

                    if (--conflictsUntilRestart <= 0) {  // Luby restarts
                        ++st->restarts;
                        cancelUntil(0);
                        conflictsUntilRestart = 100 * luby(++restartIndex);
                    }
                } else {
                    // ---------------- no conflict: decide ----------------
                    int v = pickBranchVar();
                    if (v == 0) {
                        res.status = Status::SAT;
                        break;
                    }
                    ++st->decisions;
                    trailLim.push_back(static_cast<int>(trail.size()));  // new level
                    assign(savedPhase[v] ? v : -v, -1);
                }
            }
        }

        if (res.status == Status::SAT) {
            res.model.assign(n + 1, false);
            for (int v = 1; v <= n; ++v) res.model[v] = (val[v] == 1);
        }
        res.stats.timeMs = msSince(start);
        return res;
    }

private:
    int n;
    bool ok = true;
    std::vector<Clause> clauses;            // original + learned clauses
    std::vector<std::vector<int>> watches;  // watches[idx(lit)] = clauses watching lit
    std::vector<int> val;                   // -1 / 0 / 1
    std::vector<int> level;                 // decision level of each variable
    std::vector<int> reason;                // clause that forced it (-1 = decision)
    std::vector<int> trail;                 // assigned literals, in order
    std::vector<int> trailLim;              // trail size at the start of each level
    size_t qhead = 0;                       // next trail position to propagate
    std::vector<double> activity;           // VSIDS score per variable
    double varInc = 1.0;
    std::vector<int> savedPhase;            // last value of each variable
    std::vector<char> seen;                 // scratch for analyze()
    SolverStats* st = nullptr;

    static int idx(int lit) { return 2 * std::abs(lit) + (lit < 0 ? 1 : 0); }
    int value(int lit) const { return litValue(lit, val); }
    int decisionLevel() const { return static_cast<int>(trailLim.size()); }

    void assign(int lit, int reasonClause) {
        int v = std::abs(lit);
        val[v] = lit > 0 ? 1 : 0;
        level[v] = decisionLevel();
        reason[v] = reasonClause;
        trail.push_back(lit);
    }

    // Adds a clause (size >= 2) and watches its first two literals.
    int addClause(const Clause& cl) {
        int ci = static_cast<int>(clauses.size());
        clauses.push_back(cl);
        watches[idx(cl[0])].push_back(ci);
        watches[idx(cl[1])].push_back(ci);
        return ci;
    }

    // Two-watched-literal propagation.
    // A clause only needs attention when one of its two watched literals
    // becomes false. Returns the index of a conflicting clause, or -1.
    int propagate() {
        while (qhead < trail.size()) {
            int p = trail[qhead++];  // p just became true
            int falseLit = -p;       // so -p just became false
            std::vector<int>& ws = watches[idx(falseLit)];
            size_t i = 0, j = 0;
            while (i < ws.size()) {
                int ci = ws[i++];
                Clause& c = clauses[ci];
                if (c[0] == falseLit) std::swap(c[0], c[1]);  // keep the false one at c[1]
                if (value(c[0]) == 1) { ws[j++] = ci; continue; }  // already satisfied

                // look for a new literal to watch (not false)
                bool moved = false;
                for (size_t k = 2; k < c.size(); ++k) {
                    if (value(c[k]) != 0) {
                        std::swap(c[1], c[k]);
                        watches[idx(c[1])].push_back(ci);
                        moved = true;
                        break;
                    }
                }
                if (moved) continue;  // no longer watched by falseLit

                ws[j++] = ci;  // still watching falseLit
                if (value(c[0]) == 0) {  // both watches false: conflict
                    while (i < ws.size()) ws[j++] = ws[i++];
                    ws.resize(j);
                    return ci;
                }
                assign(c[0], ci);  // unit: c[0] is forced
                ++st->propagations;
            }
            ws.resize(j);
        }
        return -1;
    }

    // First-UIP conflict analysis: walk back along the trail, resolving the
    // conflict clause with the reasons of the current-level literals until a
    // single current-level literal (the UIP) remains. Returns the backjump level.
    int analyze(int confl, Clause& learnt) {
        learnt.assign(1, 0);  // slot 0 reserved for the UIP literal
        int counter = 0;      // current-level literals still to resolve
        int p = 0;
        int index = static_cast<int>(trail.size()) - 1;

        do {
            const Clause& c = clauses[confl];
            for (int q : c) {
                int v = std::abs(q);
                if (p != 0 && v == std::abs(p)) continue;
                if (!seen[v] && level[v] > 0) {
                    seen[v] = 1;
                    bump(v);
                    if (level[v] == decisionLevel()) ++counter;
                    else learnt.push_back(q);
                }
            }
            while (!seen[std::abs(trail[index])]) --index;
            p = trail[index--];
            confl = reason[std::abs(p)];
            seen[std::abs(p)] = 0;
            --counter;
        } while (counter > 0);
        learnt[0] = -p;

        for (size_t i = 1; i < learnt.size(); ++i) seen[std::abs(learnt[i])] = 0;

        // backjump to the second-highest level in the learned clause
        int backLevel = 0;
        if (learnt.size() > 1) {
            size_t maxI = 1;
            for (size_t i = 2; i < learnt.size(); ++i)
                if (level[std::abs(learnt[i])] > level[std::abs(learnt[maxI])]) maxI = i;
            std::swap(learnt[1], learnt[maxI]);  // watch it
            backLevel = level[std::abs(learnt[1])];
        }
        return backLevel;
    }

    // Undo all assignments above decision level lvl.
    void cancelUntil(int lvl) {
        if (decisionLevel() <= lvl) return;
        for (int i = static_cast<int>(trail.size()) - 1; i >= trailLim[lvl]; --i) {
            int v = std::abs(trail[i]);
            savedPhase[v] = val[v];  // phase saving
            val[v] = -1;
            reason[v] = -1;
        }
        trail.resize(trailLim[lvl]);
        trailLim.resize(lvl);
        qhead = trail.size();
    }

    void bump(int v) {
        activity[v] += varInc;
        if (activity[v] > 1e100) {  // rescale to avoid overflow
            for (double& a : activity) a *= 1e-100;
            varInc *= 1e-100;
        }
    }

    // VSIDS: the unassigned variable with the highest activity (0 if none).
    int pickBranchVar() const {
        int best = 0;
        for (int v = 1; v <= n; ++v)
            if (val[v] < 0 && (best == 0 || activity[v] > activity[best])) best = v;
        return best;
    }

    // Luby sequence 1,1,2,1,1,2,4,1,1,2,1,1,2,4,8,... (i starts at 1)
    static long long luby(int i) {
        for (int k = 1;; ++k) {
            if (i == (1 << k) - 1) return 1LL << (k - 1);
            if ((1 << (k - 1)) <= i && i < (1 << k) - 1) return luby(i - (1 << (k - 1)) + 1);
        }
    }
};

}  // namespace

SolveResult solveCDCL(const CNF& f, double timeLimitSec) {
    CDCL solver(f);
    return solver.solve(timeLimitSec);
}
