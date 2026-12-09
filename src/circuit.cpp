#include "circuit.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <utility>

int randomInt(std::mt19937& rng, int lo, int hi) {
    const uint32_t range = static_cast<uint32_t>(hi - lo) + 1;
    // Reject the top few values so every result is exactly equally likely.
    const uint32_t limit = UINT32_MAX - UINT32_MAX % range;
    uint32_t x;
    do { x = static_cast<uint32_t>(rng()); } while (x >= limit);
    return lo + static_cast<int>(x % range);
}

bool randomBool(std::mt19937& rng) { return (rng() >> 31) & 1u; }

std::string gateName(GateType t) {
    switch (t) {
        case GateType::INPUT: return "INPUT";
        case GateType::NOT:   return "NOT";
        case GateType::AND:   return "AND";
        case GateType::OR:    return "OR";
        case GateType::XOR:   return "XOR";
    }
    return "?";
}

// Picks a random gate type among NOT, AND, OR, XOR.
static GateType randomType(std::mt19937& rng, bool allowNot) {
    switch (randomInt(rng, allowNot ? 0 : 1, 3)) {
        case 0: return GateType::NOT;
        case 1: return GateType::AND;
        case 2: return GateType::OR;
        default: return GateType::XOR;
    }
}

// Removes the value x from v, if it is there.
static void removeValue(std::vector<int>& v, int x) {
    auto it = std::find(v.begin(), v.end(), x);
    if (it != v.end()) v.erase(it);
}

// Removes and returns a random element of v.
static int takeRandom(std::vector<int>& v, std::mt19937& rng) {
    size_t k = static_cast<size_t>(randomInt(rng, 0, static_cast<int>(v.size()) - 1));
    int x = v[k];
    v[k] = v.back();
    v.pop_back();
    return x;
}

Circuit randomCircuit(int numInputs, int numGates, std::mt19937& rng) {
    if (numInputs < 2) throw std::invalid_argument("need at least 2 input pins");

    Circuit c;
    c.numInputs = numInputs;

    // "unused" = signals that no gate reads yet.
    // We prefer to connect those, so no pin or gate is left dangling.
    std::vector<int> unused;

    // 1) The input pins are signals 0 .. numInputs-1.
    for (int i = 0; i < numInputs; ++i) {
        c.signals.push_back({GateType::INPUT});
        unused.push_back(i);
    }

    // 2) Each new gate reads only signals that already exist (smaller numbers).
    for (int g = 0; g < numGates; ++g) {
        int current = static_cast<int>(c.signals.size());  // number this gate will get

        Gate gate;
        gate.type = randomType(rng, /*allowNot=*/true);
        // First input: an unused signal if there is one, otherwise any signal.
        gate.a = unused.empty() ? randomInt(rng, 0, current - 1) : takeRandom(unused, rng);
        if (gate.type != GateType::NOT) {
            do { gate.b = randomInt(rng, 0, current - 1); } while (gate.b == gate.a);  // two different inputs
            removeValue(unused, gate.b);  // b is now read by this gate
        }
        c.signals.push_back(gate);
        unused.push_back(current);  // nobody reads the new gate yet
    }

    // 3) Combine whatever is still unused into one final output signal,
    //    so the output depends on every pin and every gate.
    //    (This can add a few gates on top of numGates.)
    while (unused.size() > 1) {
        Gate gate;
        gate.type = randomType(rng, /*allowNot=*/false);
        gate.a = takeRandom(unused, rng);
        gate.b = takeRandom(unused, rng);
        if (gate.a > gate.b) std::swap(gate.a, gate.b);
        unused.push_back(static_cast<int>(c.signals.size()));
        c.signals.push_back(gate);
    }

    c.output = unused[0];
    return c;
}

std::vector<bool> Circuit::evaluate(const std::vector<bool>& inputs) const {
    std::vector<bool> value(signals.size());
    for (size_t i = 0; i < signals.size(); ++i) {
        const Gate& g = signals[i];
        switch (g.type) {
            case GateType::INPUT: value[i] = inputs[i]; break;
            case GateType::NOT:   value[i] = !value[g.a]; break;
            case GateType::AND:   value[i] = value[g.a] && value[g.b]; break;
            case GateType::OR:    value[i] = value[g.a] || value[g.b]; break;
            case GateType::XOR:   value[i] = value[g.a] != value[g.b]; break;
        }
    }
    return value;
}

bool Circuit::outputValue(const std::vector<bool>& inputs) const {
    return evaluate(inputs)[output];
}

void Circuit::print() const {
    for (size_t i = 0; i < signals.size(); ++i) {
        const Gate& g = signals[i];
        std::cout << "s" << i << " = " << gateName(g.type);
        if (g.type == GateType::NOT) std::cout << "(s" << g.a << ")";
        else if (g.type != GateType::INPUT) std::cout << "(s" << g.a << ", s" << g.b << ")";
        if ((int)i == output) std::cout << "   <- output";
        std::cout << "\n";
    }
}

void Circuit::writeDot(const std::string& filename) const {
    std::ofstream out(filename);
    out << "digraph circuit {\n  rankdir=LR;\n";
    for (size_t i = 0; i < signals.size(); ++i) {
        const Gate& g = signals[i];
        if (g.type == GateType::INPUT)
            out << "  s" << i << " [shape=box, label=\"x" << i << "\"];\n";
        else
            out << "  s" << i << " [shape=" << ((int)i == output ? "doublecircle" : "ellipse")
                << ", label=\"" << gateName(g.type) << "\\ns" << i << "\"];\n";
        if (g.a >= 0) out << "  s" << g.a << " -> s" << i << ";\n";
        if (g.b >= 0) out << "  s" << g.b << " -> s" << i << ";\n";
    }
    out << "}\n";
}

Circuit exampleCircuit() {
    Circuit c;
    c.numInputs = 3;
    c.signals = {
        {GateType::INPUT},        // s0 = x1
        {GateType::INPUT},        // s1 = x2
        {GateType::INPUT},        // s2 = x3
        {GateType::AND, 0, 1},    // s3 = g1 = x1 AND x2
        {GateType::NOT, 2},       // s4 = g2 = NOT x3
        {GateType::OR, 3, 4},     // s5 = out = g1 OR g2
    };
    c.output = 5;
    return c;
}
