// Validation of the solvers.
//
// Part 1 (small instances, ground truth by brute force):
//   for each circuit, try all 2^n inputs by simulation -> true answer.
//   DPLL and CDCL must give the same answer, and every SAT model must
//   (a) satisfy every clause, (b) make the simulated output 1,
//   (c) give every gate variable its simulated value.
// Part 2 (medium instances, no brute force possible):
//   DPLL and CDCL must agree, and models are checked the same way.
//
// Instance kinds: random circuits, equivalence miters (expected UNSAT)
// and buggy miters (SAT = bug found, UNSAT = mutation had no effect).

#include <iostream>
#include <random>

#include "circuit.h"
#include "encoder.h"
#include "miter.h"
#include "solver.h"

namespace {

int failures = 0;

bool bruteForceSat(const Circuit& c) {
    std::vector<bool> in(c.numInputs);
    for (long long mask = 0; mask < (1LL << c.numInputs); ++mask) {
        for (int i = 0; i < c.numInputs; ++i) in[i] = (mask >> i) & 1;
        if (c.outputValue(in)) return true;
    }
    return false;
}

// Checks a SAT model against the CNF and against simulation.
bool modelIsCorrect(const Circuit& c, const CNF& f, const SolveResult& r) {
    if (!satisfies(f, r.model)) return false;
    std::vector<bool> in(c.numInputs);
    for (int i = 0; i < c.numInputs; ++i) in[i] = r.model[varOf(i)];
    std::vector<bool> sim = c.evaluate(in);
    if (!sim[c.output]) return false;
    for (size_t s = 0; s < sim.size(); ++s)
        if (sim[s] != r.model[varOf(static_cast<int>(s))]) return false;
    return true;
}

Circuit makeInstance(int kind, int n, int m, std::mt19937& rng) {
    Circuit base = randomCircuit(n, m, rng);
    if (kind == 0) return base;                                          // random circuit
    if (kind == 1) return buildMiter(base, rewriteEquivalent(base, rng));  // equivalent pair
    return buildMiter(base, mutateOneGate(base, rng));                    // buggy pair
}

const char* kindName[3] = {"random", "equiv-miter", "buggy-miter"};

}  // namespace

int main() {
    // ---------------- Part 1: brute force ground truth ----------------
    int count[3][2] = {};  // [kind][sat?]
    int checked = 0;
    for (int seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        int kind = seed % 3;
        int n = 2 + seed % 11;          // 2..12 pins
        int m = 1 + (seed * 7) % 40;    // 1..40 gates
        Circuit c = makeInstance(kind, n, m, rng);
        CNF f = encode(c);

        bool truth = bruteForceSat(c);
        SolveResult d = solveDPLL(f, 30);
        SolveResult k = solveCDCL(f, 30);
        Status expected = truth ? Status::SAT : Status::UNSAT;

        bool ok = d.status == expected && k.status == expected;
        if (truth) ok = ok && modelIsCorrect(c, f, d) && modelIsCorrect(c, f, k);
        if (!ok) {
            ++failures;
            std::cout << "FAIL part1 seed " << seed << " kind " << kindName[kind]
                      << " truth " << truth << " dpll " << statusName(d.status)
                      << " cdcl " << statusName(k.status) << "\n";
        }
        ++count[kind][truth ? 1 : 0];
        ++checked;
    }
    std::cout << "Part 1 (brute force): " << checked << " instances\n";
    for (int k = 0; k < 3; ++k)
        std::cout << "  " << kindName[k] << ": " << count[k][1] << " SAT, " << count[k][0]
                  << " UNSAT\n";

    // ---------------- Part 2: DPLL vs CDCL on medium instances ----------------
    int agreed = 0, compared = 0, skipped = 0;
    for (int seed = 0; seed < 150; ++seed) {
        std::mt19937 rng(100000 + seed);
        int kind = seed % 3;
        int n = 14 + seed % 17;        // 14..30 pins
        int m = 40 + (seed * 13) % 120;
        Circuit c = makeInstance(kind, n, m, rng);
        CNF f = encode(c);
        SolveResult d = solveDPLL(f, 2);
        SolveResult k = solveCDCL(f, 2);
        if (d.status == Status::TIMEOUT || k.status == Status::TIMEOUT) { ++skipped; continue; }
        ++compared;
        bool ok = d.status == k.status;
        if (ok && d.status == Status::SAT) ok = modelIsCorrect(c, f, d) && modelIsCorrect(c, f, k);
        if (kind == 1 && k.status != Status::UNSAT) ok = false;  // equivalent pair must be UNSAT
        if (ok) ++agreed;
        else {
            ++failures;
            std::cout << "FAIL part2 seed " << seed << " kind " << kindName[kind] << "\n";
        }
    }
    std::cout << "Part 2 (DPLL vs CDCL): " << agreed << "/" << compared << " agree"
              << " (" << skipped << " skipped: time limit)\n";

    std::cout << (failures == 0 ? "PASS\n" : "FAIL\n");
    return failures == 0 ? 0 : 1;
}
