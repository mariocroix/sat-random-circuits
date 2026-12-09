// Experiments: writes CSV files into the folder given as argument (default "results").
//
//   A  random circuits, "can the output be 1?"     (vary pins and gates)
//   B1 equivalence miters (UNSAT), vary pins        (gates fixed)
//   B2 equivalence miters (UNSAT), vary gates       (pins fixed)
//   C  bug finding: buggy miters, SAT solver vs random-input testing
//
// Each CNF of experiment B is also written to <folder>/cnf/ so that a
// reference solver (MiniSat) can be run on exactly the same instances.

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <string>

#include "circuit.h"
#include "encoder.h"
#include "miter.h"
#include "solver.h"

namespace fs = std::filesystem;

namespace {

const double TIME_LIMIT = 10.0;  // seconds per solver run

std::string header() {
    return "experiment,pins,gates_requested,gates,vars,clauses,seed,solver,status,"
           "time_ms,decisions,propagations,conflicts,learned";
}

void writeRow(std::ofstream& out, const std::string& exp, const Circuit& c, int mReq,
              const CNF& f, unsigned seed, const std::string& solver, const SolveResult& r,
              const std::string& extra = "") {
    out << exp << "," << c.numInputs << "," << mReq << ","
        << (c.signals.size() - c.numInputs) << "," << f.numVars << "," << f.clauses.size() << ","
        << seed << "," << solver << "," << statusName(r.status) << "," << r.stats.timeMs << ","
        << r.stats.decisions << "," << r.stats.propagations << "," << r.stats.conflicts << ","
        << r.stats.learned << extra << "\n";
}

// Fraction of random inputs that make the output 1 (estimated with `samples` tries).
double satisfyingFraction(const Circuit& c, std::mt19937& rng, int samples) {
    std::vector<bool> in(c.numInputs);
    int hits = 0;
    for (int s = 0; s < samples; ++s) {
        for (int i = 0; i < c.numInputs; ++i) in[i] = randomBool(rng);
        if (c.outputValue(in)) ++hits;
    }
    return static_cast<double>(hits) / samples;
}

}  // namespace

int main(int argc, char* argv[]) {
    fs::path dir = argc > 1 ? argv[1] : "results";
    fs::create_directories(dir / "cnf");

    // ------------------------------------------------------------------
    // A: random circuits
    // ------------------------------------------------------------------
    {
        std::ofstream out(dir / "expA_random.csv");
        out << header() << ",sat_fraction\n";
        for (int n : {16, 32, 64})
            for (int m : {50, 100, 200, 400, 800, 1600, 3200})
                for (unsigned seed = 1; seed <= 10; ++seed) {
                    std::mt19937 rng(seed * 7919 + n * 31 + m);
                    Circuit c = randomCircuit(n, m, rng);
                    CNF f = encode(c);
                    double frac = satisfyingFraction(c, rng, 2000);
                    for (int s = 0; s < 2; ++s) {
                        SolveResult r = s == 0 ? solveDPLL(f, TIME_LIMIT) : solveCDCL(f, TIME_LIMIT);
                        writeRow(out, "A", c, m, f, seed, s == 0 ? "DPLL" : "CDCL", r,
                                 "," + std::to_string(frac));
                    }
                }
        std::cout << "A done\n";
    }

    // ------------------------------------------------------------------
    // B: equivalence miters (always UNSAT)
    // ------------------------------------------------------------------
    auto runB = [&](const std::string& name, const std::vector<std::pair<int, int>>& sizes) {
        std::ofstream out(dir / ("exp" + name + "_equivalence.csv"));
        out << header() << "\n";
        std::map<std::string, bool> gaveUp;  // stop a solver after a size where it always timed out
        for (auto [n, m] : sizes) {
            int timeouts[2] = {0, 0};
            const unsigned seeds = 5;
            for (unsigned seed = 1; seed <= seeds; ++seed) {
                std::mt19937 rng(seed * 104729 + n * 131 + m);
                Circuit base = randomCircuit(n, m, rng);
                Circuit miter = buildMiter(base, rewriteEquivalent(base, rng));
                CNF f = encode(miter);
                writeDimacs(f, (dir / "cnf" / (name + "_n" + std::to_string(n) + "_m" +
                                                std::to_string(m) + "_s" + std::to_string(seed) +
                                                ".cnf")).string());
                for (int s = 0; s < 2; ++s) {
                    std::string solver = s == 0 ? "DPLL" : "CDCL";
                    if (gaveUp[solver]) continue;
                    SolveResult r = s == 0 ? solveDPLL(f, TIME_LIMIT) : solveCDCL(f, TIME_LIMIT);
                    if (r.status == Status::SAT) std::cerr << "ERROR: equivalence miter SAT\n";
                    if (r.status == Status::TIMEOUT) ++timeouts[s];
                    writeRow(out, name, miter, m, f, seed, solver, r);
                }
            }
            if (timeouts[0] == (int)seeds) gaveUp["DPLL"] = true;
            if (timeouts[1] == (int)seeds) gaveUp["CDCL"] = true;
            std::cout << name << " n=" << n << " m=" << m << " done\n";
        }
    };
    {
        std::vector<std::pair<int, int>> sizes;
        for (int n = 4; n <= 40; n += 2) sizes.push_back({n, 100});
        runB("B1", sizes);
    }
    {
        std::vector<std::pair<int, int>> sizes;
        for (int m : {25, 50, 100, 200, 400, 800, 1600, 3200, 6400}) sizes.push_back({12, m});
        runB("B2", sizes);
    }

    // ------------------------------------------------------------------
    // C: bug finding (buggy miters): SAT solver vs random-input testing
    // ------------------------------------------------------------------
    {
        std::ofstream out(dir / "expC_bugs.csv");
        out << "pins,gates_requested,seed,cdcl_status,cdcl_time_ms,random_tests_to_find,random_time_ms\n";
        const int RANDOM_BUDGET = 100000;
        for (int m : {50, 100, 200, 400, 800})
            for (unsigned seed = 1; seed <= 40; ++seed) {
                const int n = 32;
                std::mt19937 rng(seed * 15485863u + m);
                Circuit base = randomCircuit(n, m, rng);
                Circuit buggy = mutateOneGate(base, rng);
                Circuit miter = buildMiter(base, buggy);
                CNF f = encode(miter);
                SolveResult r = solveCDCL(f, TIME_LIMIT);

                // random testing: simulate random inputs until outputs differ
                auto t0 = std::chrono::steady_clock::now();
                std::vector<bool> in(n);
                int found = -1;
                for (int t = 1; t <= RANDOM_BUDGET; ++t) {
                    for (int i = 0; i < n; ++i) in[i] = randomBool(rng);
                    if (miter.outputValue(in)) { found = t; break; }
                }
                double rtime = std::chrono::duration<double, std::milli>(
                                   std::chrono::steady_clock::now() - t0).count();
                out << n << "," << m << "," << seed << "," << statusName(r.status) << ","
                    << r.stats.timeMs << "," << found << "," << rtime << "\n";
            }
        std::cout << "C done\n";
    }
}
