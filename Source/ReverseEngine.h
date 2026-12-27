#pragma once
#include <cstdint>
namespace rc {
enum class ReverseMode { pattern = 0, all, alternate, random };
struct ReverseEngine {
    static uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; return x ^ (x >> 16); }
    // Determinista: el mismo ciclo y paso dan siempre el mismo resultado (reproducible al exportar).
    static bool resolve(ReverseMode m, bool stepReversed, int step, long long cycle) {
        switch (m) {
            case ReverseMode::all:       return true;
            case ReverseMode::alternate: return (step & 1) != 0;
            case ReverseMode::random:    return (hash((uint32_t)(cycle * 8 + step) + 77u) & 1u) != 0;
            default:                     return stepReversed;
        }
    }
};
}
