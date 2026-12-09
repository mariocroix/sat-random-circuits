#pragma once
#include <random>

#include "circuit.h"

// Equivalence checking tools.

// Returns a circuit that computes the SAME function as c but is built
// differently: each gate is randomly rewritten with a logic identity
// (De Morgan, XOR expansion, double negation) or kept as it is.
Circuit rewriteEquivalent(const Circuit& c, std::mt19937& rng);

// Returns a copy of c with one random 2-input gate changed to another
// type (AND/OR/XOR): a simulated design bug.
Circuit mutateOneGate(const Circuit& c, std::mt19937& rng);

// Miter of A and B (same number of pins): both circuits read the same pins
// and the output is  outA XOR outB.
//   miter UNSAT  <=>  A and B are equivalent
//   miter SAT    <=>  the model is an input where A and B differ
Circuit buildMiter(const Circuit& a, const Circuit& b);
