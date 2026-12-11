#!/usr/bin/env bash
# Live demo: builds the program, then runs three examples one at a time.
# Press Enter to start each step, so you can talk between them.
#
#   ./scripts/demo.sh
set -e
cd "$(dirname "$0")/.."

bold=$(tput bold 2>/dev/null || true)
dim=$(tput dim 2>/dev/null || true)
reset=$(tput sgr0 2>/dev/null || true)

# Prints a step title and what to expect, then waits for Enter.
step() {
  echo
  echo "${bold}=== $1 ===${reset}"
  echo "$2"
  read -r -p "${dim}Press Enter to run: $3${reset} " _
  echo
}

echo "${bold}Building the program...${reset}"
g++ -std=c++17 -O2 -Iinclude src/*.cpp apps/main.cpp -o sat
echo "Done."

step "1. A small circuit" \
     "out = (x1 AND x2) OR (NOT x3). Can the output be 1?" \
     "./sat example"
./sat example
# On a Mac with Graphviz installed (brew install graphviz), also show the drawing.
if [ "$(uname)" = "Darwin" ] && command -v dot >/dev/null 2>&1; then
  dot -Tpng circuit.dot -o circuit.png && open circuit.png || true
fi

step "2. Equivalence check" \
     "A random circuit vs. a rewritten copy. Expected: UNSAT = the two are proven identical." \
     "./sat equiv 10 30 3"
./sat equiv 10 30 3

step "3. Bug finding" \
     "The same kind of circuit vs. a copy with ONE changed gate. Expected: SAT + the input that shows the bug." \
     "./sat bug 16 60 5"
./sat bug 16 60 5

echo
echo "${bold}End of demo.${reset}"
