// Exhaustive test of the Tseitin encoder ("the solver can't cheat").
//
// For many small circuits, try EVERY combination of values for ALL CNF
// variables (pins and gates) and check:
//     CNF satisfied  <=>  every gate value is the true one AND output = 1
// "cheating" assignments (some gate value wrong) must always be rejected.

#include <iostream>

#include "circuit.h"
#include "encoder.h"

int main() {
    long long total = 0, bad = 0, accepted = 0, cheatsTried = 0;
    for (int seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        Circuit c = (seed == 0) ? exampleCircuit() : randomCircuit(2 + seed % 4, 3 + seed % 8, rng);
        CNF f = encode(c);
        int N = f.numVars;
        if (N > 20) continue;
        for (long long mask = 0; mask < (1LL << N); ++mask) {
            std::vector<bool> value(N + 1);
            for (int v = 1; v <= N; ++v) value[v] = (mask >> (v - 1)) & 1;
            std::vector<bool> in(c.numInputs);
            for (int i = 0; i < c.numInputs; ++i) in[i] = value[varOf(i)];
            std::vector<bool> truth = c.evaluate(in);
            bool honest = true;
            for (size_t s = 0; s < truth.size(); ++s) if (truth[s] != value[varOf((int)s)]) honest = false;
            bool shouldAccept = honest && truth[c.output];
            bool acc = satisfies(f, value);
            ++total; if (!honest) ++cheatsTried; if (acc) ++accepted;
            if (acc != shouldAccept) ++bad;
        }
    }
    std::cout << "assignments tried: " << total << "\ncheating ones (some gate value wrong): " << cheatsTried
              << "\naccepted by CNF: " << accepted << "\nmismatches: " << bad << "\n";
    std::cout << (bad == 0 ? "PASS\n" : "FAIL\n");
    return bad == 0 ? 0 : 1;
}
