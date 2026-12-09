"""Run MiniSat (through the PySAT library) on the CNF files written by ./bench.

Usage:  pip install python-sat
        python3 scripts/minisat_compare.py results
Writes results/minisat.csv  (file, status, time_ms)
"""
import csv
import os
import sys
import time

from pysat.formula import CNF
from pysat.solvers import Minisat22

folder = sys.argv[1] if len(sys.argv) > 1 else "results"
cnf_dir = os.path.join(folder, "cnf")
rows = []
for name in sorted(os.listdir(cnf_dir)):
    formula = CNF(from_file=os.path.join(cnf_dir, name))
    with Minisat22(bootstrap_with=formula.clauses) as solver:
        start = time.perf_counter()
        sat = solver.solve()
        elapsed = (time.perf_counter() - start) * 1000
    rows.append((name, "SAT" if sat else "UNSAT", f"{elapsed:.4f}"))

with open(os.path.join(folder, "minisat.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["file", "status", "time_ms"])
    w.writerows(rows)
print(f"{len(rows)} instances, {sum(r[1] == 'UNSAT' for r in rows)} UNSAT")
