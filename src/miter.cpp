#include "miter.h"

#include <stdexcept>

namespace {

// Small helper to append gates to a circuit and get their signal numbers.
struct Builder {
    Circuit& c;
    int add(GateType t, int a, int b = -1) {
        c.signals.push_back({t, a, b});
        return static_cast<int>(c.signals.size()) - 1;
    }
};

}  // namespace

Circuit rewriteEquivalent(const Circuit& c, std::mt19937& rng) {
    Circuit out;
    out.numInputs = c.numInputs;
    Builder B{out};
    std::vector<int> map(c.signals.size(), -1);  // old signal -> new signal

    for (size_t i = 0; i < c.signals.size(); ++i) {
        const Gate& g = c.signals[i];
        if (g.type == GateType::INPUT) { map[i] = B.add(GateType::INPUT, -1); continue; }
        int a = map[g.a];
        int b = g.b >= 0 ? map[g.b] : -1;
        if (randomBool(rng) && b >= 0) std::swap(a, b);  // a AND b = b AND a, ...
        bool rewrite = randomBool(rng);

        // Note: every B.add(...) is its own statement. In f(B.add(..), B.add(..))
        // the compiler may evaluate the arguments in any order (g++ and clang
        // differ), which would number the gates differently on each platform.
        switch (g.type) {
            case GateType::AND:   // a AND b = NOT(NOT a OR NOT b)        (De Morgan)
                if (rewrite) {
                    int na = B.add(GateType::NOT, a);
                    int nb = B.add(GateType::NOT, b);
                    int o = B.add(GateType::OR, na, nb);
                    map[i] = B.add(GateType::NOT, o);
                } else {
                    map[i] = B.add(GateType::AND, a, b);
                }
                break;
            case GateType::OR:    // a OR b = NOT(NOT a AND NOT b)        (De Morgan)
                if (rewrite) {
                    int na = B.add(GateType::NOT, a);
                    int nb = B.add(GateType::NOT, b);
                    int x = B.add(GateType::AND, na, nb);
                    map[i] = B.add(GateType::NOT, x);
                } else {
                    map[i] = B.add(GateType::OR, a, b);
                }
                break;
            case GateType::XOR:   // a XOR b = (a OR b) AND NOT(a AND b)
                if (rewrite) {
                    int o = B.add(GateType::OR, a, b);
                    int x = B.add(GateType::AND, a, b);
                    int nx = B.add(GateType::NOT, x);
                    map[i] = B.add(GateType::AND, o, nx);
                } else {
                    map[i] = B.add(GateType::XOR, a, b);
                }
                break;
            case GateType::NOT:   // NOT a = NOT(NOT(NOT a))              (double negation)
                if (rewrite) {
                    int n1 = B.add(GateType::NOT, a);
                    int n2 = B.add(GateType::NOT, n1);
                    map[i] = B.add(GateType::NOT, n2);
                } else {
                    map[i] = B.add(GateType::NOT, a);
                }
                break;
            case GateType::INPUT:
                break;
        }
    }
    out.output = map[c.output];
    return out;
}

Circuit mutateOneGate(const Circuit& c, std::mt19937& rng) {
    std::vector<int> candidates;  // 2-input gates
    for (size_t i = 0; i < c.signals.size(); ++i) {
        GateType t = c.signals[i].type;
        if (t == GateType::AND || t == GateType::OR || t == GateType::XOR)
            candidates.push_back(static_cast<int>(i));
    }
    Circuit out = c;
    if (candidates.empty()) return out;
    Gate& g = out.signals[candidates[randomInt(rng, 0, static_cast<int>(candidates.size()) - 1)]];
    GateType options[3] = {GateType::AND, GateType::OR, GateType::XOR};
    GateType newType;
    do { newType = options[randomInt(rng, 0, 2)]; } while (newType == g.type);
    g.type = newType;
    return out;
}

Circuit buildMiter(const Circuit& a, const Circuit& b) {
    if (a.numInputs != b.numInputs) throw std::invalid_argument("circuits need the same pins");
    Circuit m;
    m.numInputs = a.numInputs;
    Builder B{m};
    for (int i = 0; i < a.numInputs; ++i) B.add(GateType::INPUT, -1);  // shared pins

    // copy the gates of one circuit, renumbering its signals
    auto copyGates = [&](const Circuit& c) {
        std::vector<int> map(c.signals.size(), -1);
        for (size_t i = 0; i < c.signals.size(); ++i) {
            const Gate& g = c.signals[i];
            if (g.type == GateType::INPUT) { map[i] = static_cast<int>(i); continue; }
            map[i] = B.add(g.type, map[g.a], g.b >= 0 ? map[g.b] : -1);
        }
        return map[c.output];
    };
    int outA = copyGates(a);
    int outB = copyGates(b);
    m.output = B.add(GateType::XOR, outA, outB);
    return m;
}
