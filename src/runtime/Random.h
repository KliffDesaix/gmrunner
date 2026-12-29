// GameMaker's random number generator (WELL512 with GameMaker's seeding), so seeded sequences
// match the real runner and are identical on every platform the runner is built for.
// The algorithm is in YoYo's HTML5 runner (InitRandom / randReal in Function_Maths.js), but the
// other runners use unsigned numbers and all 32 bits (checked against GameMaker: tests/gmtest).
#pragma once

#include <cstdint>

namespace gm {

class GMRandom {
public:
    explicit GMRandom(int32_t s = 0) { seed(s); }

    void seed(int32_t s) {
        seed_ = s;
        uint32_t v = static_cast<uint32_t>(s);
        for (int i = 0; i < 16; i++) {
            v = ((v * 214013u + 2531011u) >> 16) & 0x7fffffffu;
            state_[i] = v;
        }
        index_ = 0;
    }
    int32_t currentSeed() const { return seed_; }

    // The next 32 random bits.
    uint32_t bits() {
        uint32_t a = state_[index_];
        uint32_t c = state_[(index_ + 13) & 15];
        uint32_t b = a ^ c ^ (a << 16) ^ (c << 15);
        c = state_[(index_ + 9) & 15];
        c ^= c >> 11;
        a = state_[index_] = b ^ c;
        uint32_t d = a ^ ((a << 5) & 0xDA442D24u);
        index_ = (index_ + 15) & 15;
        a = state_[index_];
        return state_[index_] = a ^ b ^ d ^ (a << 2) ^ (b << 18) ^ (c << 28);
    }
    // A value in [0, 1).
    double next() { return bits() / 4294967296.0; }
    // A whole number from 0 to n - 1 (n > 0), from two draws as GameMaker's irandom.
    int64_t below(int64_t n) {
        uint64_t low = bits();
        uint64_t high = bits();
        return static_cast<int64_t>(((high << 32) | low) & 0x7fffffffffffffffull) % n;
    }

private:
    uint32_t state_[16];
    int index_ = 0;
    int32_t seed_ = 0;
};

}  // namespace gm
