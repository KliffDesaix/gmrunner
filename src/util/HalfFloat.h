// 16-bit floats, as buffer_f16 and the 16-bit float surfaces hold them.
#pragma once

#include <cstdint>
#include <cstring>

namespace gm {

inline uint16_t toHalf(float f) {
    uint32_t x;
    std::memcpy(&x, &f, 4);
    uint32_t sign = (x >> 16) & 0x8000, mant = x & 0x7FFFFF;
    int exp = static_cast<int>((x >> 23) & 0xFF) - 127 + 15;
    if (exp >= 31) return static_cast<uint16_t>(sign | 0x7C00 | (((x >> 23) & 0xFF) == 0xFF && mant ? 0x200 : 0));
    if (exp <= 0) {
        if (exp < -10) return static_cast<uint16_t>(sign);
        mant |= 0x800000;
        return static_cast<uint16_t>(sign | (mant >> (14 - exp)));
    }
    return static_cast<uint16_t>(sign | (exp << 10) | (mant >> 13));
}

inline float fromHalf(uint16_t h) {
    uint32_t sign = (h & 0x8000u) << 16, exp = (h >> 10) & 0x1F, mant = h & 0x3FF;
    uint32_t x;
    if (exp == 0) {
        if (!mant) x = sign;
        else {
            exp = 127 - 15 + 1;
            while (!(mant & 0x400)) {
                mant <<= 1;
                exp--;
            }
            x = sign | (exp << 23) | ((mant & 0x3FF) << 13);
        }
    } else if (exp == 31) {
        x = sign | 0x7F800000 | (mant << 13);
    } else {
        x = sign | ((exp + 127 - 15) << 23) | (mant << 13);
    }
    float f;
    std::memcpy(&f, &x, 4);
    return f;
}

}  // namespace gm
