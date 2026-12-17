// The game's random number generator (FUN_00472e40 seed / FUN_00472f30 next): a 32-bit LCG.
// Galaxies are generated from a seed, so this must match the original bit for bit.
#pragma once
#include <cstdint>
#include <vector>

namespace pax {

class Rng {
public:
    void seed(uint32_t s) { state_ = s; }
    uint32_t state() const { return state_; }
    // FUN_00472f30(n): ((state = state * 1103515245 + 12345) >> 16 & 0x7fff) % n
    uint32_t next(uint32_t n) {
        ++calls_;
        if (trace) trace->push_back(n);
        state_ = state_ * 0x41c64e6du + 0x3039u;
        return ((state_ >> 16) & 0x7fff) % n;
    }
    uint32_t calls() const { return calls_; }
    std::vector<uint32_t>* trace = nullptr;  // records n of every call (verification tools)

private:
    uint32_t state_ = 0;
    uint32_t calls_ = 0;
};

// The single global generator the original uses everywhere (DAT_004da4f8).
Rng& GameRng();

}  // namespace pax
