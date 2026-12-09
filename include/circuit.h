#pragma once
#include <random>
#include <string>
#include <vector>

// The kinds of signals a circuit can contain.
enum class GateType { INPUT, NOT, AND, OR, XOR };

// One signal of the circuit: how it is computed.
// For INPUT, a and b are unused. For NOT, only a is used.
struct Gate {
    GateType type;
    int a = -1;  // number of the first signal this gate reads
    int b = -1;  // number of the second signal this gate reads
};

struct Circuit {
    int numInputs = 0;
    std::vector<Gate> signals;  // signals[i] describes signal i
    int output = -1;            // number of the output signal

    // Computes the value of every signal for the given input pins.
    std::vector<bool> evaluate(const std::vector<bool>& inputs) const;

    // Just the output value for the given input pins.
    bool outputValue(const std::vector<bool>& inputs) const;

    // Prints the circuit as text, one signal per line.
    void print() const;

    // Writes a Graphviz .dot file to draw the circuit.
    void writeDot(const std::string& filename) const;
};

// Portable random helpers.
// std::mt19937 produces the same numbers on every platform, but the standard
// distributions (uniform_int_distribution, bernoulli_distribution) do NOT:
// g++ on Linux and clang on macOS turn the same seed into different results.
// These helpers only use rng() itself, so a seed gives the same circuit everywhere.
int randomInt(std::mt19937& rng, int lo, int hi);  // uniform in [lo, hi]
bool randomBool(std::mt19937& rng);                // fair coin

// Builds a random circuit with numInputs pins and numGates gates.
Circuit randomCircuit(int numInputs, int numGates, std::mt19937& rng);

std::string gateName(GateType t);

// The small circuit from step 1:  out = (x1 AND x2) OR (NOT x3).
Circuit exampleCircuit();
