#include "encoder.h"

#include <cstdlib>
#include <fstream>

CNF encode(const Circuit& c) {
    CNF f;
    f.numVars = static_cast<int>(c.signals.size());  // one variable per signal

    for (size_t i = 0; i < c.signals.size(); ++i) {
        const Gate& gate = c.signals[i];
        int g = varOf(static_cast<int>(i));  // the gate's own variable
        int a = varOf(gate.a);
        int b = varOf(gate.b);

        switch (gate.type) {
            case GateType::INPUT:
                break;  // a free choice: no clauses
            case GateType::NOT:  // g = NOT a
                f.clauses.push_back({-g, -a});
                f.clauses.push_back({g, a});
                break;
            case GateType::AND:  // g = a AND b
                f.clauses.push_back({-g, a});
                f.clauses.push_back({-g, b});
                f.clauses.push_back({-a, -b, g});
                break;
            case GateType::OR:   // g = a OR b
                f.clauses.push_back({g, -a});
                f.clauses.push_back({g, -b});
                f.clauses.push_back({-g, a, b});
                break;
            case GateType::XOR:  // g = a XOR b
                f.clauses.push_back({-g, a, b});
                f.clauses.push_back({-g, -a, -b});
                f.clauses.push_back({g, -a, b});
                f.clauses.push_back({g, a, -b});
                break;
        }
    }

    // The question: "can the output be 1?"
    f.clauses.push_back({varOf(c.output)});
    return f;
}

void writeDimacs(const CNF& f, const std::string& filename) {
    std::ofstream out(filename);
    out << "p cnf " << f.numVars << " " << f.clauses.size() << "\n";
    for (const Clause& cl : f.clauses) {
        for (int lit : cl) out << lit << " ";
        out << "0\n";
    }
}

bool satisfies(const CNF& f, const std::vector<bool>& value) {
    for (const Clause& cl : f.clauses) {
        bool clauseTrue = false;
        for (int lit : cl) {
            int v = std::abs(lit);
            bool litTrue = (lit > 0) ? value[v] : !value[v];
            if (litTrue) { clauseTrue = true; break; }
        }
        if (!clauseTrue) return false;  // one false clause is enough
    }
    return true;
}
