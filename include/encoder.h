#pragma once
#include <string>
#include <vector>

#include "circuit.h"

// A clause is a list of literals, like in DIMACS:
//   5 means "variable 5 is true", -5 means "variable 5 is false".
using Clause = std::vector<int>;

// A CNF formula: an AND of clauses.
struct CNF {
    int numVars = 0;
    std::vector<Clause> clauses;
};

// Signal i of the circuit becomes CNF variable i+1 (DIMACS can't use 0).
inline int varOf(int signal) { return signal + 1; }

// Tseitin encoding of the circuit, plus the clause (output) that asks
// "can the output be 1?".
CNF encode(const Circuit& c);

// Writes the formula in DIMACS format.
void writeDimacs(const CNF& f, const std::string& filename);

// True if every clause has at least one true literal.
// value[v] is the value of variable v (index 0 is unused).
bool satisfies(const CNF& f, const std::vector<bool>& value);
