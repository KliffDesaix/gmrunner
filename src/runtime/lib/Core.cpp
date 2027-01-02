// Math, strings, random numbers, colours, types and miscellaneous core functions.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "runtime/Builtins.h"
#include "runtime/LetterCase.h"
#include "util/Utf8.h"

namespace gm {

static double deg(double r) { return r * 180.0 / M_PI; }
static double rad(double d) { return d * M_PI / 180.0; }

// ---- type conversion
// A whole number as GameMaker 2024 reads one from text: 0x1F, 0b101 or digits, with _ anywhere between.
static bool wholeNumber(const char* p, uint64_t& out) {
    int base = p[0] == '0' && p[1] == 'x' ? 16 : p[0] == '0' && p[1] == 'b' ? 2 : 10;
    std::string digits;
    for (p += base == 10 ? 0 : 2; *p; p++)
        if (*p != '_') digits += *p;
    if (digits.empty() || !std::isxdigit(static_cast<unsigned char>(digits[0])) || digits.find_first_of("xX") != std::string::npos) return false;
    char* end = nullptr;
    out = std::strtoull(digits.c_str(), &end, base);
    return !*end;
}
GMFN(real) {
    const Value& v = ARG(0);
    if (!v.isString()) return Value(v.num());
    const std::string& s = v.str();
    const char* p = s.c_str();
    while (*p == ' ' || *p == '\t') p++;
    if (rt.dw.gen.gms2) {
        double x = 0;
        if (rt.dw.gen.before2024) {  // as much of it as is a number
            char* end = nullptr;
            x = std::strtod(p, &end);
            if (end != p) return Value(x);
        } else if (p[0] == '0' && (p[1] == 'x' || p[1] == 'b')) {
            uint64_t whole;
            if (wholeNumber(p, whole)) return Value(static_cast<double>(whole));
        } else {
            char* end = nullptr;
            x = std::strtod(p, &end);
            if (end != p && !*end) return Value(x);
        }
        rt.vm.error("unable to convert string \"" + s + "\" to number");
        return Value(std::strtod(p, nullptr));
    }
    // GameMaker also reads hexadecimal ("0x1F", "$1F").
    if ((p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) || p[0] == '$') {
        const char* h = p[0] == '$' ? p + 1 : p + 2;
        char* end = nullptr;
        unsigned long long x = std::strtoull(h, &end, 16);
        if (end != h) return Value(static_cast<double>(x));
    }
    char* end = nullptr;
    double d = std::strtod(p, &end);
    bool number = end != p;
    if (!number || *end) rt.vm.error("unable to convert string \"" + s + "\" to number");
    return Value(number ? d : 0.0);  // as much of it as is a number where that isn't fatal
}
// GameMaker 2023: string("x = {0}", x) fills placeholders from the extra arguments.
GMFN(string) {
    if (argc > 1 && ARG(0).isString()) return Value(formatPlaceholders(S(0), args + 1, argc - 1));
    return Value(ARG(0).toString());
}
GMFN(int64) {
    if (!ARG(0).isString()) return Value::i64(ARG(0).toInt64());
    const std::string& s = ARG(0).str();
    if (!rt.dw.gen.gms2) return Value::i64(std::strtoll(s.c_str(), nullptr, 0));
    const char* p = s.c_str();
    while (std::isspace(static_cast<unsigned char>(*p))) p++;
    char* end = nullptr;
    int64_t decimal = std::strtoll(p, &end, 10);
    if (rt.dw.gen.before2024) {  // as much of it as is a number
        if (end != p) return Value::i64(decimal);
    } else {
        bool negative = *p == '-';
        const char* q = negative || *p == '+' ? p + 1 : p;
        uint64_t whole;
        if ((q == p || (q[0] != '0' || (q[1] != 'x' && q[1] != 'b'))) && wholeNumber(q, whole))
            return Value::i64(static_cast<int64_t>(negative ? 0 - whole : whole));
    }
    rt.vm.error("unable to convert string \"" + s + "\" to int64");
    return Value::i64(decimal);
}
GMFN(is_string) { return newerYesNo(ARG(0).isString()); }
// (Whole number literals are plain numbers in variables; int32s come from buffer_read.)
GMFN(is_real) {
    return newerYesNo(ARG(0).isReal() || (gRealBools && ARG(0).isMethod() && ARG(0).method()->isNumber()));
}
GMFN(is_array) { return newerYesNo(ARG(0).isArray()); }
GMFN(is_undefined) { return newerYesNo(ARG(0).isUndefined()); }
GMFN(is_bool) { return newerYesNo(ARG(0).type() == VT::Bool); }
GMFN(is_int32) { return newerYesNo(ARG(0).type() == VT::Int32); }
GMFN(is_int64) { return newerYesNo(ARG(0).type() == VT::Int64); }
GMFN(is_ptr) { return newerYesNo(ARG(0).type() == VT::Ptr); }

// ---- strings (indices are 1-based code points)
static std::u32string u32(const Value& v) { return utf8Decode(v.toString()); }

GMFN(string_length) { return Value(static_cast<double>(u32(ARG(0)).size())); }
GMFN(string_byte_length) { return Value(static_cast<double>(S(0).size())); }
GMFN(string_char_at) {
    auto s = u32(ARG(0));
    int i = I(1);
    if (i < 1) i = 1;  // GameMaker clamps index 0 to the first character
    if (static_cast<size_t>(i) > s.size()) return Value("");
    return Value(utf8Encode(s[i - 1]));
}
GMFN(string_byte_at) {
    std::string s = S(0);
    if (s.empty()) return Value(0.0);
    int i = std::clamp(I(1), 1, static_cast<int>(s.size()));
    return Value(static_cast<double>(static_cast<unsigned char>(s[i - 1])));
}
GMFN(string_ord_at) {  // the character code at a position (1-based, clamped like string_char_at)
    auto s = u32(ARG(0));
    int i = std::max(1, I(1));
    if (static_cast<size_t>(i) > s.size()) return Value(rt.dw.gen.gms2 ? 0.0 : -1.0);
    return Value(static_cast<double>(s[i - 1]));
}
GMFN(string_set_byte_at) {  // (string, position, byte): a copy with that byte replaced
    std::string s = S(0);
    int i = I(1);
    if (i >= 1 && static_cast<size_t>(i) <= s.size()) s[i - 1] = static_cast<char>(I(2) & 0xFF);
    return Value(s);
}
GMFN(string_copy) {
    auto s = u32(ARG(0));
    int idx = std::max(1, I(1)), cnt = I(2);
    if (cnt <= 0 || static_cast<size_t>(idx) > s.size()) return Value("");
    return Value(utf8Encode(s.substr(idx - 1, cnt)));
}
GMFN(string_delete) {
    auto s = u32(ARG(0));
    int64_t n = static_cast<int64_t>(s.size()), i = I(1), count = I(2);
    if (rt.dw.gen.before2024 && (i < 1 || count < 0)) return Value(utf8Encode(s));
    if (rt.dw.gen.gms2) {
        // A negative position counts from the end, a negative number deletes backwards from it.
        if (i < -n || i > n) return Value(utf8Encode(s));
        if (i < 0) i = n + i + 1;
        if (count < 0) {
            i += count + 1;
            count = -count;
            if (i < 1) count += i - 1;
        }
    }
    i = std::max<int64_t>(1, i);  // position 0 is the first character
    if (i > n || count <= 0) return Value(utf8Encode(s));
    s.erase(static_cast<size_t>(i - 1), static_cast<size_t>(count));
    return Value(utf8Encode(s));
}
GMFN(string_insert) {
    auto sub = u32(ARG(0)), s = u32(ARG(1));
    int idx = std::max(1, I(2));
    if (static_cast<size_t>(idx) > s.size() + 1) idx = static_cast<int>(s.size()) + 1;
    s.insert(idx - 1, sub);
    return Value(utf8Encode(s));
}
GMFN(string_pos) {
    auto sub = u32(ARG(0)), s = u32(ARG(1));
    if (sub.empty()) return Value(rt.dw.gen.gms2 ? 1.0 : 0.0);
    size_t p = s.find(sub);
    return Value(p == std::u32string::npos ? 0.0 : static_cast<double>(p + 1));
}
GMFN(string_last_pos) {
    auto sub = u32(ARG(0)), s = u32(ARG(1));
    if (sub.empty()) return Value(static_cast<double>(s.size()));
    size_t p = s.rfind(sub);
    return Value(p == std::u32string::npos ? 0.0 : static_cast<double>(p + 1));
}
GMFN(string_count) {  // overlapping ones count too: "aa" is in "aaaa" three times
    std::u32string sub = u32(ARG(0)), s = u32(ARG(1));
    if (sub.empty()) return Value(static_cast<double>(s.size()));
    int n = 0;
    for (size_t p = s.find(sub); p != std::u32string::npos; p = s.find(sub, p + 1)) n++;
    return Value(static_cast<double>(n));
}
static std::string replace(const std::string& s, const std::string& from, const std::string& to, bool all) {
    if (from.empty()) return s;
    std::string out;
    size_t p = 0;
    while (true) {
        size_t q = s.find(from, p);
        if (q == std::string::npos) break;
        out += s.substr(p, q - p) + to;
        p = q + from.size();
        if (!all) break;
    }
    return out + s.substr(p);
}
GMFN(string_replace_all) { return Value(replace(S(0), S(1), S(2), true)); }
GMFN(string_replace) { return Value(replace(S(0), S(1), S(2), false)); }
// A letter in the other case, going by LetterCase.h.
template <size_t N> static Value changeCase(const Value& v, const CaseRun (&runs)[N], bool all) {
    std::u32string s = u32(v);
    for (char32_t& c : s) {
        if (!all && c >= 128) continue;
        for (const CaseRun& r : runs) {
            if (c < r.first) break;
            if (c <= r.last && (c - r.first) % r.step == 0) {
                c = static_cast<char32_t>(static_cast<int64_t>(c) + r.add);
                break;
            }
        }
    }
    return Value(utf8Encode(s));
}
GMFN(string_upper) { return changeCase(ARG(0), kUpperCase, rt.dw.gen.allLetters); }
GMFN(string_lower) { return changeCase(ARG(0), kLowerCase, rt.dw.gen.allLetters); }
template <typename Pred> static std::string filter(const std::string& s, Pred p) {
    std::string out;
    for (char c : s)
        if (p(c)) out += c;
    return out;
}
GMFN(string_letters) {
    return Value(filter(S(0), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }));
}
GMFN(string_digits) { return Value(filter(S(0), [](char c) { return c >= '0' && c <= '9'; })); }
GMFN(string_lettersdigits) {
    return Value(filter(S(0), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    }));
}
GMFN(string_repeat) {
    std::string s = S(0), out;
    for (int i = 0; i < I(1); i++) out += s;
    return Value(out);
}
GMFN(string_format) {
    double v = D(0);
    int tot = std::max(0, I(1)), dec = std::max(0, I(2));
    char buf[128];
    snprintf(buf, sizeof buf, "%*.*f", tot + (dec > 0 ? dec + 1 : 0), dec, v);
    return Value(std::string(buf));
}
GMFN(ord) {
    auto s = u32(ARG(0));
    return Value(s.empty() ? 0.0 : static_cast<double>(s[0]));
}
GMFN(chr) { return Value(utf8Encode(static_cast<char32_t>(I(0)))); }
GMFN(ansi_char) { return Value(std::string(1, static_cast<char>(I(0)))); }

// ---- math
GMFN(abs) { return Value(std::fabs(D(0))); }
GMFN(sign) { double d = D(0); return Value(d > 0 ? 1.0 : (d < 0 ? -1.0 : 0.0)); }
GMFN(floor) { return Value(std::floor(D(0))); }
GMFN(ceil) { return Value(std::ceil(D(0))); }
GMFN(round) {
    // GameMaker rounds halves to even, like the CPU default.
    return Value(std::nearbyint(D(0)) + 0.0);  // + 0.0: never -0
}
GMFN(frac) { double d = D(0); return Value(d - std::trunc(d)); }
GMFN(sqr) { double d = D(0); return Value(d * d); }
GMFN(sqrt) {
    double d = D(0);
    if (d < 0) rt.vm.error("cannot take the square root of a negative number");
    return Value(std::sqrt(std::max(0.0, d)));
}
GMFN(power) { return Value(std::pow(D(0), D(1))); }
GMFN(exp) { return Value(std::exp(D(0))); }
GMFN(ln) { return Value(std::log(D(0))); }
GMFN(log2) { return Value(std::log2(D(0))); }
GMFN(log10) { return Value(std::log10(D(0))); }
GMFN(logn) { return Value(std::log(D(1)) / std::log(D(0))); }
GMFN(sin) { return Value(std::sin(D(0))); }
GMFN(cos) { return Value(std::cos(D(0))); }
GMFN(tan) { return Value(std::tan(D(0))); }
// The arc sine and cosine of a number outside -1 to 1 stop the game in GameMaker.
static double arcArg(Runner& rt, double d) {
    if (d < -1 || d > 1) rt.vm.error("arcsin or arccos of a number outside -1 to 1");
    return d;
}
GMFN(arcsin) { return Value(std::asin(arcArg(rt, D(0)))); }
GMFN(arccos) { return Value(std::acos(arcArg(rt, D(0)))); }
GMFN(arctan) { return Value(std::atan(D(0))); }
GMFN(arctan2) { return Value(std::atan2(D(0), D(1))); }
GMFN(dsin) { return Value(std::sin(rad(D(0)))); }
GMFN(dcos) { return Value(std::cos(rad(D(0)))); }
GMFN(dtan) { return Value(std::tan(rad(D(0)))); }
GMFN(darcsin) { return Value(deg(std::asin(arcArg(rt, D(0))))); }
GMFN(darccos) { return Value(deg(std::acos(arcArg(rt, D(0))))); }
GMFN(darctan) { return Value(deg(std::atan(D(0)))); }
GMFN(darctan2) { return Value(deg(std::atan2(D(0), D(1)))); }
GMFN(degtorad) { return Value(rad(D(0))); }
GMFN(radtodeg) { return Value(deg(D(0))); }
// min, max, median: strings that aren't numbers stop the game in GameMaker.
static void wantNumbers(Runner& rt, Value* args, int argc) {
    for (int i = 0; i < argc; i++) {
        if (!args[i].isString()) continue;
        char* end = nullptr;
        const std::string& s = args[i].str();
        std::strtod(s.c_str(), &end);
        if (end == s.c_str()) rt.vm.error("unable to convert string \"" + s + "\" to number");
    }
}
GMFN(min) {
    if (argc == 0) return Value(0.0);
    wantNumbers(rt, args, argc);
    int m = 0;
    for (int i = 1; i < argc; i++)
        if (D(i) < D(m)) m = i;
    return ARG(m).isRef() ? ARG(m) : Value(D(m));  // an id stays one
}
GMFN(max) {
    if (argc == 0) return Value(0.0);
    wantNumbers(rt, args, argc);
    int m = 0;
    for (int i = 1; i < argc; i++)
        if (D(i) > D(m)) m = i;
    return ARG(m).isRef() ? ARG(m) : Value(D(m));
}
GMFN(mean) {
    if (argc == 0) return Value(0.0);
    double s = 0;
    for (int i = 0; i < argc; i++) s += D(i);
    return Value(s / argc);
}
GMFN(median) {  // of an even count: the upper of the two in the middle
    if (argc == 0) return Value(0.0);
    std::vector<double> v;
    for (int i = 0; i < argc; i++) v.push_back(D(i));
    std::sort(v.begin(), v.end());
    return Value(v[v.size() / 2]);
}
GMFN(clamp) { return Value(std::min(D(2), std::max(D(1), D(0)))); }  // limits the wrong way round: the upper one
GMFN(lerp) { return Value(D(0) + (D(1) - D(0)) * D(2)); }
GMFN(lengthdir_x) { return Value(D(0) * std::cos(rad(D(1)))); }
GMFN(lengthdir_y) { return Value(-D(0) * std::sin(rad(D(1)))); }
GMFN(point_direction) {
    double d = deg(std::atan2(-(D(3) - D(1)), D(2) - D(0)));
    if (d < 0) d += 360;
    return Value(d + 0.0);  // never -0
}
GMFN(point_distance) { return Value(std::hypot(D(2) - D(0), D(3) - D(1))); }
GMFN(angle_difference) {
    double d = std::fmod(D(0) - D(1) + 540.0, 360.0);
    if (d < 0) d += 360;
    return Value(d - 180.0);
}
GMFN(dot_product) { return Value(D(0) * D(2) + D(1) * D(3)); }
GMFN(dot_product_3d) { return Value(D(0) * D(3) + D(1) * D(4) + D(2) * D(5)); }
GMFN(dot_product_normalised) {
    double l1 = std::hypot(D(0), D(1)), l2 = std::hypot(D(2), D(3));
    return Value(l1 > 0 && l2 > 0 ? (D(0) * D(2) + D(1) * D(3)) / (l1 * l2) : 0.0);
}
GMFN(dot_product_3d_normalised) {
    double l1 = std::sqrt(D(0) * D(0) + D(1) * D(1) + D(2) * D(2)), l2 = std::sqrt(D(3) * D(3) + D(4) * D(4) + D(5) * D(5));
    return Value(l1 > 0 && l2 > 0 ? (D(0) * D(3) + D(1) * D(4) + D(2) * D(5)) / (l1 * l2) : 0.0);
}
GMFN(lin_to_db) { return Value(D(0) > 0 ? 20 * std::log10(D(0)) : -INFINITY); }
GMFN(db_to_lin) { return Value(std::pow(10.0, D(0) / 20)); }

// ---- random
// GameMaker's own formulas, irandom's two draws included, so seeded sequences match (as
// tests/gmtest shows; YoYo's HTML5 runner differs from the others here).
GMFN(random) { return Value(rt.rng.next() * D(0)); }
GMFN(random_range) {
    double a = D(0), b = D(1);
    if (a == b) return Value(a);
    if (a > b) std::swap(a, b);
    return Value(a + rt.rng.next() * (b - a));
}
GMFN(irandom) {
    int64_t n = ARG(0).isString() ? I(0) : ARG(0).toInt64();
    return Value(static_cast<double>(n < 0 ? -rt.rng.below(-n + 1) : rt.rng.below(n + 1)));
}
GMFN(irandom_range) {
    int64_t a = ARG(0).isString() ? I(0) : ARG(0).toInt64(), b = ARG(1).isString() ? I(1) : ARG(1).toInt64();
    if (a > b) std::swap(a, b);
    return Value(static_cast<double>(a + rt.rng.below(b - a + 1)));
}
GMFN(choose) {
    if (argc == 0) return Value(0.0);
    return args[rt.rng.bits() % static_cast<uint32_t>(argc)];
}
GMFN(randomize) {
    int32_t s = rt.fixedSeed >= 0 ? static_cast<int32_t>(rt.fixedSeed) : static_cast<int32_t>(std::random_device{}());
    rt.rng.seed(s);
    return Value(static_cast<double>(s));
}
GMFN(random_set_seed) {
    rt.rng.seed(static_cast<int32_t>(ARG(0).toInt64()));
    return Value();
}
GMFN(random_get_seed) { return Value(static_cast<double>(rt.rng.currentSeed())); }

// ---- colours (GameMaker colours are 0xBBGGRR)
GMFN(make_color_rgb) {
    return Value(static_cast<double>((I(0) & 0xFF) | ((I(1) & 0xFF) << 8) | ((I(2) & 0xFF) << 16)));
}
GMFN(color_get_red) { return Value(static_cast<double>(C(0) & 0xFF)); }
GMFN(color_get_green) { return Value(static_cast<double>((C(0) >> 8) & 0xFF)); }
GMFN(color_get_blue) { return Value(static_cast<double>((C(0) >> 16) & 0xFF)); }
GMFN(merge_color) {
    uint32_t a = C(0), b = C(1);
    double t = D(2);  // not limited to 0..1: each channel then wraps around
    uint32_t out = 0;
    for (int sh = 0; sh < 24; sh += 8) {
        double ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
        out |= (static_cast<uint32_t>(static_cast<int64_t>(std::nearbyint(ca + (cb - ca) * t))) & 0xFF) << sh;
    }
    return Value(static_cast<double>(out));
}
static void rgbToHsv(uint32_t c, double& h, double& s, double& v) {
    double r = (c & 0xFF) / 255.0, g = ((c >> 8) & 0xFF) / 255.0, b = ((c >> 16) & 0xFF) / 255.0;
    double mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    v = mx;
    s = mx > 0 ? d / mx : 0;
    if (d == 0) h = 0;
    else if (mx == r) h = std::fmod((g - b) / d, 6.0);
    else if (mx == g) h = (b - r) / d + 2;
    else h = (r - g) / d + 4;
    h *= 60;
    if (h < 0) h += 360;
}
GMFN(make_color_hsv) {
    double h = D(0) / 255.0 * 360.0, s = D(1) / 255.0, v = D(2) / 255.0;
    double c = v * s, x = c * (1 - std::fabs(std::fmod(h / 60.0, 2.0) - 1)), m = v - c;
    double r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; }
    else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; }
    else { r = c; b = x; }
    auto to8 = [](double f) { return static_cast<uint32_t>(std::lround(std::max(0.0, std::min(1.0, f)) * 255)); };
    return Value(static_cast<double>(to8(r + m) | (to8(g + m) << 8) | (to8(b + m) << 16)));
}
GMFN(color_get_hue) { double h, s, v; rgbToHsv(C(0), h, s, v); return Value(h / 360.0 * 255.0); }
GMFN(color_get_saturation) { double h, s, v; rgbToHsv(C(0), h, s, v); return Value(s * 255.0); }
GMFN(color_get_value) { double h, s, v; rgbToHsv(C(0), h, s, v); return Value(v * 255.0); }

// ---- arrays
GMFN(array_length_1d) {
    GMArray* a = ARG(0).arr();
    if (!a && rt.dw.gen.before2024) return Value();
    return Value(a ? static_cast<double>(a->length1d()) : 0.0);
}
GMFN(array_height_2d) {
    GMArray* a = ARG(0).arr();
    // GMS 2.3+ arrays of arrays: as many rows as the outer array has elements.
    if (a && rt.dw.gen.gms23) return Value(static_cast<double>(a->length1d()));
    return Value(a ? static_cast<double>(a->rows.size()) : 0.0);
}
GMFN(array_length_2d) {
    GMArray* a = ARG(0).arr();
    int r = I(1);
    if (a && rt.dw.gen.gms23) {
        Value inner = a->get(r);
        return Value(inner.isArray() ? static_cast<double>(inner.arr()->length1d()) : 0.0);
    }
    if (!a || r < 0 || static_cast<size_t>(r) >= a->rows.size()) return Value(0.0);
    return Value(static_cast<double>(a->rows[r].size()));
}
GMFN(array_create) {
    Value v = Value::newArray();
    int n = I(0);
    GMArray* a = v.writableArray();
    a->rows.resize(1);
    a->rows[0].assign(std::max(0, n), argc > 1 ? args[1] : Value(0.0));
    return v;
}

// ---- debugging / scripts / variables
GMFN(show_debug_message) {
    // stderr, with the runner's own messages, so stdout stays clean for reports (--check/--smoke).
    fprintf(stderr, "%s\n", ARG(0).toString().c_str());
    return Value();
}
GMFN(show_message) {
    rt.log("[show_message] %s", ARG(0).toString().c_str());
    rt.platform.showMessage(ARG(0).toString(), false);
    return Value();
}
GMFN(show_error) {
    if (rt.vm.catching()) throw GMLError(ARG(0).toString());
    rt.log("[show_error] %s", ARG(0).toString().c_str());
    if (B(1)) rt.gameEnded = true;
    return Value();
}
GMFN(get_timer) { return Value(std::floor(rt.currentTimeMs() * 1000.0)); }
// A script argument: its asset index or, in GMS 2.3+, the function itself.
static int scriptArg(const Value& v) {
    if (GMMethod* m = v.method()) return m->script;
    return gRealBools && v.toInt() >= 100000 ? v.toInt() - 100000 : v.toInt();
}
GMFN(script_exists) {
    if (GMMethod* m = ARG(0).method()) return boolV(m->isMethod ? !gTypedRefs : m->script >= 0 || m->builtin >= 0);
    int s = scriptArg(ARG(0));
    return boolV(s >= 0 && static_cast<size_t>(s) < rt.dw.scripts.size());
}
GMFN(script_get_name) {
    if (GMMethod* m = ARG(0).method()) {
        std::string_view name = m->isMethod ? gCodeName(*m) : rt.vm.functionName(*m);  // a method's has the prefix
        if (!name.empty()) return Value(name);
        if (m->isMethod) return Value();
    }
    int s = scriptArg(ARG(0));
    if (s < 0 || static_cast<size_t>(s) >= rt.dw.scripts.size()) return Value("<undefined>");
    std::string name(rt.dw.scripts[s].name);
    if (name.compare(0, 11, "gml_Script_") == 0) name.erase(0, 11);  // GMS 2.3+ functions
    return Value(name);
}
GMFN(script_execute) {
    int code = rt.vm.scriptCode(I(0));
    if (code < 0) throw GMLError("script_execute: invalid script " + ARG(0).toString());
    return rt.vm.call(code, self, other, argc - 1, args + 1);
}
GMFN(variable_global_get) {
    Value* v = rt.vm.findGlobal(rt.vm.varIdForName(S(0)));
    return v ? *v : Value();
}
GMFN(variable_global_set) {
    rt.vm.globalVar(rt.vm.varIdForName(S(0))) = ARG(1);
    return Value();
}
GMFN(variable_global_exists) {
    Value* v = rt.vm.findGlobal(rt.vm.varIdForName(S(0)));
    return yesNo(v && !v->isUndefined());
}
static Instance* instArg(Runner& rt, Instance* self, Instance* other, const Value& v) {
    int t = v.toInt();
    if (t == INST_SELF) return self;
    if (t == INST_OTHER) return other;
    if (t == INST_GLOBAL) return &rt.globalSelf;
    if (t >= 100000) return rt.findById(t);
    return rt.firstOf(t);
}
GMFN(variable_instance_get) {
    Instance* i = instArg(rt, self, other, ARG(0));
    return i ? rt.vm.memberGet(i, rt.vm.varIdForName(S(1))) : Value();
}
GMFN(variable_instance_set) {
    Instance* i = instArg(rt, self, other, ARG(0));
    if (i) rt.vm.memberSet(i, rt.vm.varIdForName(S(1)), ARG(2));
    return Value();
}
GMFN(variable_instance_exists) {
    Instance* i = instArg(rt, self, other, ARG(0));
    return yesNo(i && rt.vm.memberExists(i, rt.vm.varIdForName(S(1))));
}
GMFN(game_end) {
    rt.gameEnded = true;
    return Value();
}
GMFN(game_restart) {
    rt.gameRestartPending = true;
    return Value();
}
GMFN(code_is_compiled) { return boolV(false); }
GMFN(debug_get_callstack) { return Value(rt.vm.currentCodeName()); }
GMFN(environment_get_variable) {
    const char* v = getenv(S(0).c_str());
    return Value(v ? v : "");
}
GMFN(parameter_count) { return Value(static_cast<double>(rt.parameters.empty() ? 0 : rt.parameters.size() - 1)); }
GMFN(parameter_string) {
    int i = I(0);
    return i >= 0 && static_cast<size_t>(i) < rt.parameters.size() ? Value(rt.parameters[i]) : Value("");
}
// game_change(working directory, parameters): ends this game; the runner then starts the game in
// that directory (relative to this game's), with "-game <file>" naming its data file.
GMFN(game_change) {
    rt.gameChangeRequested = true;
    rt.gameChangeDir = S(0);
    rt.gameChangeParams = S(1);
    rt.gameEnded = true;
    return Value();
}

void registerCoreBuiltins(Runner& rt) {
    GMREG(real); GMREG(string); GMREG(int64); GMREG(is_string); GMREG(is_real); GMREG(is_array);
    GMREG(is_undefined); GMREG(is_bool); GMREG(is_int32); GMREG(is_int64); GMREG(is_ptr);
    GMREG(string_ord_at); GMREG(string_set_byte_at); GMREG(dot_product_3d); GMREG(dot_product_normalised);
    GMALIAS(dot_product_normalized, dot_product_normalised); GMREG(dot_product_3d_normalised);
    GMALIAS(dot_product_3d_normalized, dot_product_3d_normalised); GMREG(lin_to_db); GMREG(db_to_lin);
    GMREG(string_length); GMREG(string_byte_length); GMREG(string_char_at); GMREG(string_byte_at);
    GMREG(string_copy); GMREG(string_delete); GMREG(string_insert); GMREG(string_pos); GMREG(string_last_pos);
    GMREG(string_count); GMREG(string_replace_all); GMREG(string_replace); GMREG(string_upper);
    GMREG(string_lower); GMREG(string_letters); GMREG(string_digits); GMREG(string_lettersdigits);
    GMREG(string_repeat); GMREG(string_format); GMREG(ord); GMREG(chr); GMREG(ansi_char);
    GMREG(abs); GMREG(sign); GMREG(floor); GMREG(ceil); GMREG(round); GMREG(frac); GMREG(sqr); GMREG(sqrt);
    GMREG(power); GMREG(exp); GMREG(ln); GMREG(log2); GMREG(log10); GMREG(logn); GMREG(sin); GMREG(cos);
    GMREG(tan); GMREG(arcsin); GMREG(arccos); GMREG(arctan); GMREG(arctan2); GMREG(dsin); GMREG(dcos);
    GMREG(dtan); GMREG(darcsin); GMREG(darccos); GMREG(darctan); GMREG(darctan2); GMREG(degtorad);
    GMREG(radtodeg); GMREG(min); GMREG(max); GMREG(mean); GMREG(median); GMREG(clamp); GMREG(lerp);
    GMREG(lengthdir_x); GMREG(lengthdir_y); GMREG(point_direction); GMREG(point_distance);
    GMREG(angle_difference); GMREG(dot_product);
    GMREG(random); GMREG(random_range); GMREG(irandom); GMREG(irandom_range); GMREG(choose); GMREG(randomize); GMALIAS(randomise, randomize);
    GMREG(random_set_seed); GMREG(random_get_seed);
    GMREG(make_color_rgb); GMALIAS(make_colour_rgb, make_color_rgb); GMREG(color_get_red);
    GMALIAS(colour_get_red, color_get_red); GMREG(color_get_green); GMALIAS(colour_get_green, color_get_green);
    GMREG(color_get_blue); GMALIAS(colour_get_blue, color_get_blue); GMREG(merge_color);
    GMALIAS(merge_colour, merge_color); GMREG(make_color_hsv); GMALIAS(make_colour_hsv, make_color_hsv);
    GMREG(color_get_hue); GMALIAS(colour_get_hue, color_get_hue); GMREG(color_get_saturation);
    GMALIAS(colour_get_saturation, color_get_saturation); GMREG(color_get_value);
    GMALIAS(colour_get_value, color_get_value);
    GMREG(array_length_1d); GMREG(array_height_2d); GMREG(array_length_2d); GMREG(array_create);
    GMREG(show_debug_message); GMREG(show_message); GMREG(show_error); GMREG(get_timer); GMREG(script_exists);
    GMREG(script_get_name); GMREG(script_execute); GMREG(variable_global_get); GMREG(variable_global_set);
    GMREG(variable_global_exists); GMREG(variable_instance_get); GMREG(variable_instance_set);
    GMREG(variable_instance_exists); GMREG(game_end); GMREG(game_restart); GMREG(code_is_compiled);
    GMREG(debug_get_callstack); GMREG(environment_get_variable); GMREG(parameter_count); GMREG(game_change);
    GMREG(parameter_string);
}

// Extension (DLL) functions without native code here behave as if their library were missing:
// they return 0, or "" for string functions.
GMFN(extension_missing_real) { GM_UNUSED_FN_ARGS; return Value(0.0); }
GMFN(extension_missing_string) { GM_UNUSED_FN_ARGS; return Value(""); }

void registerAllBuiltins(Runner& rt) {
    registerCoreBuiltins(rt);
    registerDsBuiltins(rt);
    registerInstanceBuiltins(rt);
    registerDrawBuiltins(rt);
    registerAudioBuiltins(rt);
    registerInputBuiltins(rt);
    registerFileBuiltins(rt);
    registerParticleBuiltins(rt);
    registerJsonBuiltins(rt);
    registerSkeletonBuiltins(rt);
#ifdef GMR_SKELETON_MODULE
    rt.log("[runner] built with local modules");  // tools/release.sh refuses builds with this text
#endif
    registerBufferBuiltins(rt);
    registerLayerBuiltins(rt);
    registerMiscBuiltins(rt);
    registerArrayBuiltins(rt);
    registerTimeBuiltins(rt);
    registerVertexBuiltins(rt);
    registerSpriteBuiltins(rt);
    registerAnimCurveBuiltins(rt);
    registerSequenceBuiltins(rt);
    registerDateBuiltins(rt);
    registerVideoBuiltins(rt);
    registerExtensionEmulation(rt);
    registerNetworkBuiltins(rt);
    registerPhysicsBuiltins(rt);
    registerSettingsBuiltins(rt);  // replaces some that did nothing
    registerGms2Builtins(rt);  // overrides some 1.4 versions (script_execute)
    registerD3dBuiltins(rt);
    registerActionBuiltins(rt);
    registerStudio1Builtins(rt);
    for (const auto& f : rt.dw.extensionFunctions)
        if (!rt.vm.hasBuiltin(f.name))
            rt.vm.registerBuiltin(std::string(f.name).c_str(),
                                  f.returnType == 1 ? fn_extension_missing_string : fn_extension_missing_real);
    // What the IDE compiles an extension call to on a platform the extension doesn't support.
    // (Also extensionStubbed below.)
    rt.vm.registerBuiltin("extension_stubfunc_real", fn_extension_missing_real);
    rt.vm.registerBuiltin("extension_stubfunc_string", fn_extension_missing_string);
}

bool extensionStubbed(Runner& rt, std::string_view name) {
    BuiltinFn f = rt.vm.findBuiltin(name);
    return f == fn_extension_missing_real || f == fn_extension_missing_string;
}

}  // namespace gm
