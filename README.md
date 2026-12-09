# Circuit-SAT on random circuits (C++17)

Advanced Algorithms project (M1 AI, UFAR, 2026-2027).

Encode random combinational circuits as SAT instances, solve them with a
self-written solver, test on random inputs and analyse solver efficiency.

## Status
- [x] Random circuit generator (DAG, no dead logic), Graphviz export
- [x] Tseitin encoder to CNF + DIMACS export
- [x] Encoder validation (simulation cross-check + exhaustive test)
- [x] DPLL solver (baseline)
- [x] CDCL solver: watched literals, 1-UIP learning, backjumping, VSIDS, phase saving, Luby restarts
- [x] Equivalence checking with miters (rewritten copy = UNSAT, mutated copy = bug search)
- [x] Validation: brute force, DPLL vs CDCL, MiniSat
- [x] Experiments and plots

## Build and run
```bash
cmake -S . -B build && cmake --build build
./build/sat example                # the small example circuit
./build/sat random 4 6 7           # random circuit: 4 pins, 6 gates, seed 7
./build/sat equiv 10 30 3          # circuit vs equivalent rewrite (UNSAT)
./build/sat bug 16 60 5            # circuit vs copy with one changed gate
./build/test_encoder               # exhaustive encoder test
./build/test_solver                # solvers vs brute force (about 1.5 min)
./build/bench results              # experiments -> results/*.csv (about 5 min)
python3 scripts/minisat_compare.py results    # optional, needs: pip install python-sat
python3 scripts/plot_results.py results figures
dot -Tpng circuit.dot -o circuit.png   # draw the circuit (Graphviz)
```

## Project layout
```
include/   headers
  circuit.h    circuit data structure, random generator, simulation, Graphviz export
  encoder.h    Tseitin encoding to CNF, DIMACS writer, clause checker
  solver.h     DPLL (baseline) and CDCL (extension) SAT solvers
  miter.h      equivalent rewriting, gate mutation, miter construction
src/       implementation of the headers above
apps/
  main.cpp     demo program (./sat)
  bench.cpp    experiments A, B1, B2, C -> CSV
tests/
  test_encoder.cpp   exhaustive correctness test of the encoder
  test_solver.cpp    solver validation (brute force, cross-check, model check)
scripts/   Python: MiniSat comparison and plotting
results/   CSV results of the experiments
```

Without CMake, the demo can also be built directly:
```bash
g++ -std=c++17 -O2 -Iinclude src/*.cpp apps/main.cpp -o sat
```
