"""Make the result figures from the CSV files written by ./bench.

Usage:  python3 scripts/plot_results.py results figures
Needs:  pandas, matplotlib
"""
import os
import re
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

src = sys.argv[1] if len(sys.argv) > 1 else "results"
out = sys.argv[2] if len(sys.argv) > 2 else "figures"
os.makedirs(out, exist_ok=True)

COLOR = {"DPLL": "#257de0", "CDCL": "#f47230", "MiniSat": "#00b894"}
MARK = {"DPLL": "o", "CDCL": "s", "MiniSat": "^"}
LIMIT_MS = 10_000

plt.rcParams.update({
    "font.size": 10, "axes.spines.top": False, "axes.spines.right": False,
    "axes.edgecolor": "#888888", "axes.labelcolor": "#222222",
    "xtick.color": "#555555", "ytick.color": "#555555",
    "axes.grid": True, "grid.color": "#e6e6e6", "grid.linewidth": 0.8,
    "legend.frameon": False, "savefig.bbox": "tight",
})


def line(ax, x, y, solver, label_end=True):
    ax.plot(x, y, color=COLOR[solver], marker=MARK[solver], markersize=6,
            linewidth=2, label=solver)
    if label_end and len(x):
        ax.annotate(solver, (x.iloc[-1], y.iloc[-1]), xytext=(6, 0),
                    textcoords="offset points", va="center", color="#222222")


def median_time(df, key):
    """Median time per size; a size is dropped for a solver if any run timed out."""
    g = df.groupby(key)
    med = g["time_ms"].median()
    ok = g["status"].apply(lambda s: (s != "TIMEOUT").all())
    return med[ok]


# ---------------- A: random circuits ----------------
A = pd.read_csv(os.path.join(src, "expA_random.csv"))
fig, ax = plt.subplots(figsize=(6, 3.6))
for s in ["DPLL", "CDCL"]:
    m = median_time(A[A.solver == s], "gates_requested")
    line(ax, m.index.to_series(), m, s)
ax.set_xscale("log"); ax.set_yscale("log")
ax.set_xlabel("gates requested (log scale)")
ax.set_ylabel("median solving time, ms (log)")
ax.set_title("Random circuits, 'can the output be 1?' (30 instances per point)", fontsize=10)
ax.legend(loc="upper left")
fig.savefig(os.path.join(out, "fig_A_random.pdf"))

# ---------------- MiniSat results, parsed from file names ----------------
M = pd.read_csv(os.path.join(src, "minisat.csv"))
parts = M.file.str.extract(r"(B\d)_n(\d+)_m(\d+)_s(\d+)")
M["exp"], M["pins"], M["gates_requested"] = parts[0], parts[1].astype(int), parts[2].astype(int)

# ---------------- B1: equivalence miters, vary pins ----------------
B1 = pd.read_csv(os.path.join(src, "expB1_equivalence.csv"))
fig, ax = plt.subplots(figsize=(6, 3.6))
for s in ["DPLL", "CDCL"]:
    m = median_time(B1[B1.solver == s], "pins")
    line(ax, m.index.to_series(), m, s)
mm = M[M.exp == "B1"].groupby("pins")["time_ms"].median()
line(ax, mm.index.to_series(), mm, "MiniSat")
ax.axhline(LIMIT_MS, color="#999999", linestyle="--", linewidth=1)
ax.annotate("time limit 10 s", (4, LIMIT_MS), xytext=(0, 4), textcoords="offset points",
            color="#555555", fontsize=9)
ax.set_yscale("log")
ax.set_xlabel("number of input pins n (gates requested = 100)")
ax.set_ylabel("median solving time, ms (log)")
ax.set_title("Equivalence miters (UNSAT): effect of the number of pins", fontsize=10)
ax.legend(loc="center right")
fig.savefig(os.path.join(out, "fig_B1_pins.pdf"))

fig, ax = plt.subplots(figsize=(6, 3.4))
for s in ["DPLL", "CDCL"]:
    d = B1[B1.solver == s]
    ok = d.groupby("pins")["status"].apply(lambda x: (x != "TIMEOUT").all())
    c = d.groupby("pins")["conflicts"].median()[ok]
    line(ax, c.index.to_series(), c, s)
ax.set_yscale("log")
ax.set_xlabel("number of input pins n (gates requested = 100)")
ax.set_ylabel("median number of conflicts (log)")
ax.set_title("Search effort: conflicts (backtracks) per instance", fontsize=10)
ax.legend(loc="upper left")
fig.savefig(os.path.join(out, "fig_B1_conflicts.pdf"))

# ---------------- B2: equivalence miters, vary gates ----------------
B2 = pd.read_csv(os.path.join(src, "expB2_equivalence.csv"))
fig, ax = plt.subplots(figsize=(6, 3.6))
for s in ["DPLL", "CDCL"]:
    m = median_time(B2[B2.solver == s], "gates_requested")
    line(ax, m.index.to_series(), m, s)
mm = M[M.exp == "B2"].groupby("gates_requested")["time_ms"].median()
line(ax, mm.index.to_series(), mm, "MiniSat")
ax.set_xscale("log"); ax.set_yscale("log")
ax.set_xlabel("gates requested (log scale), n = 12 pins")
ax.set_ylabel("median solving time, ms (log)")
ax.set_title("Equivalence miters (UNSAT): effect of circuit size", fontsize=10)
ax.legend(loc="upper left")
fig.savefig(os.path.join(out, "fig_B2_gates.pdf"))

# ---------------- C: bug finding ----------------
C = pd.read_csv(os.path.join(src, "expC_bugs.csv"))
bugs = C[C.cdcl_status == "SAT"]  # bugs that really change the output
tests = bugs.random_tests_to_find
budget = [1, 3, 10, 30, 100, 300, 1000, 3000, 10_000, 30_000, 100_000]
frac = [((tests > 0) & (tests <= k)).mean() * 100 for k in budget]
fig, ax = plt.subplots(figsize=(6, 3.4))
ax.plot(budget, frac, color=COLOR["DPLL"], marker="o", markersize=6, linewidth=2)
ax.annotate("random testing", (budget[4], frac[4]), xytext=(8, -14),
            textcoords="offset points", color="#222222")
ax.axhline(100, color=COLOR["CDCL"], linewidth=2)
ax.annotate("SAT solver (CDCL)", (1, 100), xytext=(0, -14),
            textcoords="offset points", color="#222222")
ax.set_xscale("log")
ax.set_ylim(0, 105)
ax.set_xlabel("number of random input vectors simulated (log scale)")
ax.set_ylabel("% of bugs detected")
ax.set_title(f"Random testing on the {len(bugs)} bugs proved real by the SAT solver",
             fontsize=10)
fig.savefig(os.path.join(out, "fig_C_bugs.pdf"))

print("figures written to", out)
