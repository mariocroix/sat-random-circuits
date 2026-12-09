// Demo program.
//
//   ./sat example                    a small hand-made example circuit
//   ./sat random <pins> <gates> <seed>   random circuit: can the output be 1?
//   ./sat equiv  <pins> <gates> <seed>   circuit vs rewritten copy (equivalent)
//   ./sat bug    <pins> <gates> <seed>   circuit vs copy with one changed gate
//
// For each instance: print/draw the circuit, encode it (Tseitin), write the
// DIMACS file, solve it with DPLL and CDCL, and check any model by simulation.

#include <cstdlib>
#include <iostream>
#include <string>

#include "circuit.h"
#include "encoder.h"
#include "miter.h"
#include "solver.h"

namespace {

void usage() {
    std::cout << "usage:\n"
                 "  ./sat example\n"
                 "  ./sat random <pins> <gates> <seed>\n"
                 "  ./sat equiv  <pins> <gates> <seed>\n"
                 "  ./sat bug    <pins> <gates> <seed>\n";
}

void printClauses(const CNF& f, size_t maxShown) {
    for (size_t i = 0; i < f.clauses.size() && i < maxShown; ++i) {
        std::cout << "  (";
        for (size_t k = 0; k < f.clauses[i].size(); ++k) {
            if (k > 0) std::cout << " v ";
            if (f.clauses[i][k] < 0) std::cout << "-";
            std::cout << std::abs(f.clauses[i][k]);
        }
        std::cout << ")\n";
    }
    if (f.clauses.size() > maxShown)
        std::cout << "  ... (" << f.clauses.size() - maxShown << " more)\n";
}

void printResult(const std::string& name, const Circuit& c, const CNF& f, const SolveResult& r) {
    std::cout << name << ": " << statusName(r.status) << " in " << r.stats.timeMs << " ms"
              << "  (decisions " << r.stats.decisions << ", propagations " << r.stats.propagations
              << ", conflicts " << r.stats.conflicts;
    if (name == "CDCL") std::cout << ", learned " << r.stats.learned;
    std::cout << ")\n";

    if (r.status == Status::SAT) {
        std::vector<bool> in(c.numInputs);
        std::cout << "  input found: ";
        for (int i = 0; i < c.numInputs; ++i) {
            in[i] = r.model[varOf(i)];
            std::cout << in[i];
        }
        bool ok = satisfies(f, r.model) && c.outputValue(in);
        std::cout << "   -> check by simulation: output = " << c.outputValue(in)
                  << (ok ? "  OK" : "  WRONG") << "\n";
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) { usage(); return 1; }
    std::string mode = argv[1];

    Circuit c;
    if (mode == "example") {
        c = exampleCircuit();
    } else if ((mode == "random" || mode == "equiv" || mode == "bug") && argc >= 5) {
        int pins = std::stoi(argv[2]);
        int gates = std::stoi(argv[3]);
        std::mt19937 rng(std::stoul(argv[4]));  // same seed -> same instance
        Circuit base = randomCircuit(pins, gates, rng);
        if (mode == "random") c = base;
        if (mode == "equiv") c = buildMiter(base, rewriteEquivalent(base, rng));
        if (mode == "bug") c = buildMiter(base, mutateOneGate(base, rng));
    } else {
        usage();
        return 1;
    }

    std::cout << "Circuit: " << c.numInputs << " pins, " << c.signals.size() - c.numInputs
              << " gates\n";
    if (c.signals.size() <= 40) c.print();
    c.writeDot("circuit.dot");

    CNF f = encode(c);
    std::cout << "\nCNF (Tseitin): " << f.numVars << " variables, " << f.clauses.size()
              << " clauses\n";
    printClauses(f, 12);
    writeDimacs(f, "circuit.cnf");
    std::cout << "Wrote circuit.dot (drawing) and circuit.cnf (DIMACS)\n\n";

    printResult("DPLL", c, f, solveDPLL(f, 30));
    printResult("CDCL", c, f, solveCDCL(f, 30));

    if (mode == "equiv" || mode == "bug")
        std::cout << "\nMiter: UNSAT = the two circuits are equivalent, "
                     "SAT = the input above is a counterexample\n";
    return 0;
}
