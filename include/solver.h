#pragma once
#include <string>
#include <vector>

#include "encoder.h"

// Counters that describe how much work a solver did.
struct SolverStats {
    long long decisions = 0;     // guesses ("let's try x = 1")
    long long propagations = 0;  // values forced by unit propagation
    long long conflicts = 0;     // times a clause became completely false
    long long learned = 0;       // clauses learned from conflicts (CDCL only)
    long long restarts = 0;      // restarts (CDCL only)
    double timeMs = 0;           // wall-clock time in milliseconds
};

enum class Status { SAT, UNSAT, TIMEOUT };

struct SolveResult {
    Status status = Status::TIMEOUT;
    std::vector<bool> model;  // if SAT: model[v] = value of variable v (index 0 unused)
    SolverStats stats;
};

// Baseline: classic DPLL (unit propagation + decisions + chronological
// backtracking). Propagation simply rescans all clauses: simple, not fast.
SolveResult solveDPLL(const CNF& f, double timeLimitSec = 10.0);

// Extension: CDCL (conflict-driven clause learning) with two watched
// literals, first-UIP clause learning, non-chronological backjumping,
// VSIDS variable choice, phase saving and Luby restarts.
SolveResult solveCDCL(const CNF& f, double timeLimitSec = 10.0);

std::string statusName(Status s);
