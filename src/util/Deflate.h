// A small zlib compressor: LZ77 matches with the fixed Huffman codes. Not the smallest result,
// but any zlib reader takes it.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gm {

class ZlibWriter {
public:
    static std::vector<uint8_t> compress(const uint8_t* p, size_t n) {
        ZlibWriter w;
        w.out_ = {0x78, 0x9C};
        w.bits(1, 1);  // the last block
        w.bits(1, 2);  // fixed codes
        std::vector<int64_t> head(kHashSize, -1), prev(n);
        for (size_t i = 0; i < n;) {
            size_t best = 0, dist = 0;
            if (i + 3 <= n) {
                int64_t at = head[hash(p + i)];
                for (int tries = 0; at >= 0 && i - static_cast<size_t>(at) <= 32768 && tries < 64; tries++, at = prev[static_cast<size_t>(at)]) {
                    size_t len = 0, most = std::min<size_t>(258, n - i);
                    while (len < most && p[static_cast<size_t>(at) + len] == p[i + len]) len++;
                    if (len > best) best = len, dist = i - static_cast<size_t>(at);
                    if (len == most) break;
                }
            }
            size_t step = best >= 3 ? best : 1;
            if (best >= 3) w.match(static_cast<int>(best), static_cast<int>(dist));
            else w.symbol(p[i]);
            for (size_t k = i; k < i + step && k + 3 <= n; k++) {
                int64_t& h = head[hash(p + k)];
                prev[k] = h;
                h = static_cast<int64_t>(k);
            }
            i += step;
        }
        w.symbol(256);  // end of block
        if (w.count_) w.bits(0, 8 - w.count_);
        uint32_t a = 1, b = 0;
        for (size_t k = 0; k < n; k++) {
            a = (a + p[k]) % 65521;
            b = (b + a) % 65521;
        }
        for (uint32_t v : {b >> 8, b, a >> 8, a}) w.out_.push_back(static_cast<uint8_t>(v));
        return std::move(w.out_);
    }

private:
    static constexpr size_t kHashSize = 1 << 15;
    static size_t hash(const uint8_t* p) { return ((p[0] << 10) ^ (p[1] << 5) ^ p[2]) & (kHashSize - 1); }

    void bits(uint32_t v, int n) {  // lowest bit first
        for (int i = 0; i < n; i++) {
            byte_ |= ((v >> i) & 1u) << count_;
            if (++count_ == 8) {
                out_.push_back(static_cast<uint8_t>(byte_));
                byte_ = 0;
                count_ = 0;
            }
        }
    }
    void code(uint32_t v, int n) {  // a Huffman code: highest bit first
        for (int i = n - 1; i >= 0; i--) bits(v >> i, 1);
    }
    void symbol(int s) {
        if (s < 144) code(static_cast<uint32_t>(0x30 + s), 8);
        else if (s < 256) code(static_cast<uint32_t>(0x190 + s - 144), 9);
        else if (s < 280) code(static_cast<uint32_t>(s - 256), 7);
        else code(static_cast<uint32_t>(0xC0 + s - 280), 8);
    }
    void match(int len, int dist) {
        // Codes 257..284 cover lengths 3..257 in steps that double every four codes; 285 is 258.
        if (len == 258) {
            symbol(285);
        } else {
            int v = len - 3, extra = 0;
            while ((v >> extra) >= 8) extra++;
            symbol(257 + extra * 4 + (v >> extra));
            bits(static_cast<uint32_t>(v & ((1 << extra) - 1)), extra);
        }
        int v = dist - 1, extra = 0;  // the same for distances, doubling every two codes
        while ((v >> extra) >= 4) extra++;
        code(static_cast<uint32_t>(extra * 2 + (v >> extra)), 5);
        bits(static_cast<uint32_t>(v & ((1 << extra) - 1)), extra);
    }

    std::vector<uint8_t> out_;
    uint32_t byte_ = 0;
    int count_ = 0;
};

}  // namespace gm
