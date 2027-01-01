// JSON: json_parse / json_stringify (GMS 2.3 structs and arrays) and json_decode / json_encode
// (ds_maps and ds_lists, with nested structures marked as GameMaker does).
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../Builtins.h"
#include "../Stores.h"

namespace gm {

void dsDestroyMap(Runner& rt, int id);
void dsDestroyList(Runner& rt, int id);

namespace {

// GameMaker reads and writes JSON with a library that changed over the years. Known in detail are
// 2022 (FEAT, without the PSEM of 2023.2) and 2024.14 on (everything with UILR is taken for it); the rest
// is Other: read leniently, and written in the form known of Studio 1 and 2.3.
enum class Json { Other, V2022, V2024 };

Json jsonRules(const Runner& rt) {
    if (rt.dw.hasChunk("UILR")) return Json::V2024;
    return rt.dw.hasChunk("FEAT") && !rt.dw.hasChunk("PSEM") ? Json::V2022 : Json::Other;
}

// Whether a real number holds this integer exactly.
bool fitsReal(int64_t v) {
    double d = static_cast<double>(v);
    return d < 9223372036854775808.0 && static_cast<int64_t>(d) == v;
}

// ---- reading

struct JsonReader {
    const std::string& s;
    Json rules;
    size_t p = 0;
    bool ok = true;

    void ws() {  // and comments
        while (p < s.size()) {
            if (isspace(static_cast<unsigned char>(s[p]))) p++;
            else if (s.compare(p, 2, "/*") == 0) p = std::min(s.find("*/", p + 2), s.size() - 2) + 2;
            else if (s.compare(p, 2, "//") == 0) p = std::min(s.find('\n', p), s.size());
            else break;
        }
    }
    bool atEnd() {
        ws();
        return p >= s.size();
    }
    bool eat(char c) {
        ws();
        if (p < s.size() && s[p] == c) {
            p++;
            return true;
        }
        return false;
    }
    static void utf8(std::string& out, uint32_t cp) {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    uint32_t hex4() {
        uint32_t v = 0;
        for (int i = 0; i < 4 && p < s.size(); i++, p++) {
            char c = s[p];
            if (rules != Json::Other && !isxdigit(static_cast<unsigned char>(c))) ok = false;
            v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
        }
        return v;
    }
    bool quote(char& q) {  // " or ', which strings may be in as well
        ws();
        if (p >= s.size() || (s[p] != '"' && s[p] != '\'')) return false;
        q = s[p++];
        return true;
    }
    std::string str(char q) {  // after the opening quote
        std::string out;
        while (p < s.size() && s[p] != q) {
            char c = s[p++];
            if (c != '\\' || p >= s.size()) {
                out += c;
                continue;
            }
            char e = s[p++];
            switch (e) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'u': {
                    uint32_t cp = hex4();
                    // 2022 writes both halves of a pair on their own.
                    if (rules != Json::V2022 && cp >= 0xD800 && cp < 0xDC00 && s.compare(p, 2, "\\u") == 0) {
                        p += 2;
                        uint32_t lo = hex4();
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    if (rules == Json::V2024 && cp >= 0xD800 && cp < 0xE000) cp = 0xFFFD;
                    utf8(out, cp);
                    break;
                }
                case '"': case '\\': case '/': out += e; break;
                default:
                    out += e;
                    if (rules != Json::Other) ok = false;
            }
        }
        if (p < s.size()) p++;
        else ok = false;
        return out.substr(0, out.find('\0'));  // GameMaker's strings end there
    }
    Value number() {
        if (rules != Json::Other) return strictNumber();
        const char* start = s.c_str() + p;
        char* end = nullptr;
        double d = strtod(start, &end);
        if (end == start) {
            ok = false;
            p++;
            return 0;
        }
        p += static_cast<size_t>(end - start);
        return Value(d);
    }
    // Everything that can be in a number is taken as one: 2022 leaves what doesn't fit ("1.2.3" is
    // 1.2), later versions don't take such numbers.
    Value strictNumber() {
        size_t from = p;
        if (p < s.size() && (isdigit(static_cast<unsigned char>(s[p])) || s[p] == '-'))
            while (p < s.size() && s[p] && strchr("0123456789.eE+-", s[p])) p++;
        std::string t = s.substr(from, p - from);
        bool whole = t.find_first_of(".eE") == std::string::npos;
        char* end = nullptr;
        long long i = whole ? strtoll(t.c_str(), &end, 10) : 0;  // the nearest when out of range
        double d = whole ? static_cast<double>(i) : strtod(t.c_str(), &end);
        bool exponent = *end == 'e' || *end == 'E';  // without digits
        if (end == t.c_str() || (rules == Json::V2022 ? exponent : *end && !exponent)) {
            ok = false;
            p++;
            return Value(0.0);
        }
        return rules == Json::V2024 && whole && !fitsReal(i) ? Value::i64(i) : Value(d);
    }
    bool word(const char* w) {
        size_t n = strlen(w);
        if (s.size() - p < n) return false;
        for (size_t i = 0; i < n; i++)
            if (tolower(static_cast<unsigned char>(s[p + i])) != w[i]) return false;
        p += n;
        return true;
    }
};

// "@ref sprite(spr_box)": a reference, as GameMaker 2024+ writes them. Assets go by name only (a
// number finds nothing); what doesn't exist is -1, and a type there isn't undefined.
Value refFromText(Runner& rt, const std::string& s) {
    constexpr size_t start = 5;  // after "@ref "
    size_t open = s.find('(', start);
    if (open == std::string::npos) return Value(s);
    std::string type = s.substr(start, open - start);
    std::string name = s.substr(open + 1, s.find(')', open) - open - 1);  // the ")" may be missing
    int kind = 0;
    while (kind < static_cast<int>(RefKind::Self) && type != kRefKindNames[kind]) kind++;
    if (kind == static_cast<int>(RefKind::Self)) return Value();
    RefKind k = static_cast<RefKind>(kind);
    auto find = [&](const auto& list) {
        for (size_t i = 0; i < list.size(); i++)
            if (list[i].name == name) return Value::ref(k, static_cast<int32_t>(i));
        return Value::ref(k, -1);
    };
    int id = atoi(name.c_str());
    auto store = [&](auto& s) { return Value::ref(k, s.get(id) ? id : -1); };
    switch (k) {
        case RefKind::Object: return find(rt.dw.objects);
        case RefKind::Sprite:
            // The last of that name, as in asset_get_index.
            for (size_t i = rt.dw.sprites.size(); i-- > 0;)
                if (rt.dw.sprites[i].name == name && !rt.dw.sprites[i].deleted) return Value::ref(k, static_cast<int32_t>(i));
            return Value::ref(k, -1);
        case RefKind::Sound: return find(rt.dw.sounds);
        case RefKind::Room: return find(rt.dw.rooms);
        case RefKind::Path: return find(rt.dw.paths);
        case RefKind::Script: {
            Value f = rt.vm.functionNamed(name);
            return f.isUndefined() ? Value::ref(k, -1) : f;
        }
        case RefKind::Font: return find(rt.dw.fonts);
        case RefKind::Timeline: return find(rt.dw.timelines);
        case RefKind::Shader: return find(rt.dw.shaders);
        case RefKind::Sequence: return find(rt.dw.sequences);
        case RefKind::AnimCurve: return find(rt.dw.animCurves);
        case RefKind::ParticleSystem: return find(rt.dw.psSystems);
        case RefKind::Tileset: return find(rt.dw.backgrounds);
        case RefKind::DsList: return store(rt.ds->lists);
        case RefKind::DsMap: return store(rt.ds->maps);
        case RefKind::DsGrid: return store(rt.ds->grids);
        case RefKind::DsStack: return store(rt.ds->stacks);
        case RefKind::DsQueue: return store(rt.ds->queues);
        case RefKind::DsPriority: return store(rt.ds->priorities);
        default: return Value::ref(k, id);
    }
}

// A string of the JSON text. GameMaker writes what JSON has no way to write as strings: large
// integers, and since 2024 more.
Value stringValue(Runner& rt, const std::string& s, Json rules) {
    if (rules == Json::Other || s[0] != '@') return Value(s);
    if (s.compare(0, 5, "@i64@") == 0) {
        bool whole = s.size() > 10 && s.compare(s.size() - 5, 5, "$i64$") == 0;
        if (whole) return Value::i64(static_cast<int64_t>(strtoull(s.c_str() + 5, nullptr, 16)));
        return rules == Json::V2024 ? Value(0.0) : Value(s);
    }
    if (rules == Json::V2022) return Value(s);
    if (s.compare(0, 5, "@ref ") == 0) return refFromText(rt, s);
    if (s == "@@nan$$") return Value(std::nan(""));
    if (s == "@@infinity$$") return Value(HUGE_VAL);
    if (s == "@@-infinity$$") return Value(-HUGE_VAL);
    return Value(s);
}

// Builds GML values (structs/arrays) or ds structures, depending on the reader mode.
struct JsonBuilder {
    Runner& rt;
    bool ds;  // json_decode: objects -> ds_map, arrays -> ds_list

    Value parse(JsonReader& r, uint8_t* mark) {
        r.ws();
        if (mark) *mark = DS_MARK_NONE;
        if (r.p >= r.s.size()) {
            r.ok = false;
            return Value();
        }
        char c = r.s[r.p], q = 0;
        if (c == '{') {
            r.p++;
            if (ds) {
                int id = rt.ds->maps.create();
                if (mark) *mark = DS_MARK_MAP;
                if (r.eat('}')) return Value(static_cast<double>(id));
                do {
                    if (r.eat('}')) return Value(static_cast<double>(id));  // trailing comma
                    if (!r.quote(q)) { r.ok = false; break; }
                    std::string key = r.str(q);
                    if (!r.eat(':')) { r.ok = false; break; }
                    uint8_t m = 0;
                    Value v = parse(r, &m);
                    DsMap* map = rt.ds->maps.get(id);
                    ValueKey k = ValueKey::of(Value(key));
                    if (!map->values.count(k)) map->order.push_back(k);
                    map->values[k] = v;
                    if (m) map->marks[k] = m;
                } while (r.ok && r.eat(','));
                if (!r.eat('}')) r.ok = false;
                return Value(static_cast<double>(id));
            }
            Value st = rt.vm.newStruct(nullptr);
            Instance* inst = st.obj()->inst;
            if (r.eat('}')) return st;
            // GameMaker's parser takes a comma before the closing brace or bracket, as the Windows
            // runner does (games ship such files).
            do {
                if (r.eat('}')) return st;
                if (!r.quote(q)) { r.ok = false; break; }
                std::string key = r.str(q);
                if (!r.eat(':')) { r.ok = false; break; }
                Value v = parse(r, nullptr);
                rt.vm.setInstanceVar(inst, rt.vm.varIdForName(key), v);
            } while (r.ok && r.eat(','));
            if (!r.eat('}')) r.ok = false;
            return st;
        }
        if (c == '[') {
            r.p++;
            if (ds) {
                int id = rt.ds->lists.create();
                if (mark) *mark = DS_MARK_LIST;
                if (r.eat(']')) return Value(static_cast<double>(id));
                do {
                    if (r.eat(']')) return Value(static_cast<double>(id));  // trailing comma
                    uint8_t m = 0;
                    Value v = parse(r, &m);
                    auto* l = rt.ds->lists.get(id);
                    if (m) rt.ds->listMarks[id][l->size()] = m;
                    l->push_back(v.type() == VT::Ptr ? Value() : v);  // null
                } while (r.ok && r.eat(','));
                if (!r.eat(']')) r.ok = false;
                return Value(static_cast<double>(id));
            }
            Value arr = Value::newArray();
            GMArray* a = arr.writableArray();
            a->rows.resize(1);
            if (r.eat(']')) return arr;
            do {
                if (r.eat(']')) return arr;  // trailing comma
                a->rows[0].push_back(parse(r, nullptr));
            } while (r.ok && r.eat(','));
            if (!r.eat(']')) r.ok = false;
            return arr;
        }
        if (r.quote(q)) return stringValue(rt, r.str(q), r.rules);
        // Structs keep booleans, ds_maps and ds_lists (and everything in 2022) hold 1 and 0.
        bool numbers = ds || r.rules == Json::V2022;
        if (r.word("true")) return numbers ? Value(1.0) : Value::boolean(true);
        if (r.word("false")) return numbers ? Value(0.0) : Value::boolean(false);
        if (r.word("null")) return r.rules == Json::V2022 ? Value::ptr(nullptr) : Value();
        if (r.rules == Json::V2024) {
            if (r.word("nan")) return Value(std::nan(""));
            if (r.word("infinity")) return Value(HUGE_VAL);
            if (r.word("-infinity")) return Value(-HUGE_VAL);
        }
        return r.number();
    }
};

// ---- writing

void escape(std::string& out, const std::string& s, Json rules) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '/': out += "\\/"; break;
            case '\f': out += rules == Json::V2022 ? "\\u000c" : "\\f"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

struct JsonWriter {
    Runner& rt;
    bool pretty;
    int depth = 0;
    Json rules = jsonRules(rt);
    // "{ "a": [ 1, 2 ] }", as before 2023.
    bool spaced = rules == Json::V2022 || !rt.dw.gen.gms2 || (rt.dw.gen.gms23 && !rt.dw.hasChunk("FEAT"));

    // 2022 writes up to 32 digits, 2024 17, both with ".0" for whole numbers; GameMaker: Studio 1
    // always wrote six decimals.
    void number(std::string& out, double d) {
        if (!std::isfinite(d)) {
            if (rules == Json::Other) out += '0';
            else if (rules == Json::V2022) out += std::isnan(d) ? "\"nan\"" : d > 0 ? "\"infinity\"" : "\"-infinity\"";
            else out += std::isnan(d) ? "\"@@nan$$\"" : d > 0 ? "\"@@infinity$$\"" : "\"@@-infinity$$\"";
            return;
        }
        char buf[400];
        if (rules != Json::Other) {
            snprintf(buf, sizeof buf, "%.*g", rules == Json::V2022 ? 32 : 17, d);
            out += buf;
            if (!strpbrk(buf, ".e")) out += ".0";
            return;
        }
        if (!rt.dw.gen.gms2) {
            snprintf(buf, sizeof buf, "%.6f", d);
        } else if (d == std::floor(d) && std::fabs(d) < 1e15) {
            snprintf(buf, sizeof buf, "%.0f", d);
        } else {
            // Shortest form that reads back as the same double.
            for (int prec = 15; prec <= 17; prec++) {
                snprintf(buf, sizeof buf, "%.*g", prec, d);
                if (strtod(buf, nullptr) == d) break;
            }
        }
        out += buf;
    }
    // Whole numbers of 32 bits are written as they are, others as reals if those can hold them.
    void integer(std::string& out, int64_t v) {
        if (rules == Json::Other || (v > INT32_MIN && v < INT32_MAX)) {
            out += std::to_string(v);
        } else if (fitsReal(v)) {
            number(out, static_cast<double>(v));
        } else {
            char buf[40];
            snprintf(buf, sizeof buf, "\"@i64@%llx$i64$\"", static_cast<unsigned long long>(v));
            out += buf;
        }
    }
    void open(std::string& out, char c) {
        out += c;
        depth++;
    }
    // Before each value of a list or struct.
    void next(std::string& out, bool& first) {
        if (!first) out += ',';
        first = false;
        newline(out);
    }
    void key(std::string& out, const std::string& name) {
        escape(out, name, rules);
        out += spaced ? ": " : ":";
    }
    void close(std::string& out, char c, bool empty) {
        depth--;
        if (!empty || spaced) newline(out);
        out += c;
    }
    void newline(std::string& out) {
        if (spaced) {
            out += ' ';
        } else if (pretty) {
            out += '\n';
            out.append(static_cast<size_t>(depth) * 2, ' ');
        }
    }
    void ref(std::string& out, RefKind kind, int32_t id, std::string_view name) {
        std::string s = "@ref " + std::string(kRefKindNames[static_cast<size_t>(kind)]) + "(";
        if (!name.empty()) s += name;
        else s += std::to_string(refAssetType(kind) >= 0 ? -1 : id);  // assets have no other way back
        escape(out, s + ")", rules);
    }
    void value(std::string& out, const Value& v) {
        if (v.isString()) escape(out, v.str(), rules);
        else if (v.type() == VT::Bool) out += v.truthy() ? "true" : "false";
        else if (v.isUndefined() || v.type() == VT::Ptr) out += "null";
        else if (v.type() == VT::Int64 || v.type() == VT::Int32) integer(out, v.toInt64());
        else if (v.isSelf()) self(out, v.toInt());
        else if (v.isRef() && !gTypedRefs) integer(out, v.toInt());
        else if (v.isRef()) ref(out, v.refKind(), v.toInt(), rt.vm.refName(v.refKind(), v.toInt()));
        else if (v.isFunctionRef() && !gTypedRefs) number(out, v.num());
        else if (v.isFunctionRef()) ref(out, RefKind::Script, -1, rt.vm.functionName(*v.method()));
        else if (v.isMethod() && rules != Json::Other) out += spaced ? "{ }" : "{}";  // a struct without fields
        else if (v.isNumeric()) number(out, v.num());
        else if (GMArray* a = v.arr()) {
            bool first = true;
            open(out, '[');
            if (!a->rows.empty())
                for (size_t i = 0; i < a->rows[0].size(); i++) {
                    next(out, first);
                    value(out, a->rows[0][i]);
                }
            close(out, ']', first);
        } else if (GMObject* o = v.obj()) {
            bool first = true;
            open(out, '{');
            o->inst->vars.forEachInOrder([&](int32_t id, const Value& x) { field(out, id, x, first); });
            close(out, '}', first);
        } else {
            out += "null";
        }
    }
    void field(std::string& out, int32_t id, const Value& x, bool& first) {
        if (x.isMethod() && !x.isFunctionRef()) return;
        next(out, first);
        key(out, std::string(rt.vm.varName(id)));
        value(out, x);
    }
    // An instance, by its own variables; one that is inside of itself is left empty there.
    std::vector<int32_t> inside = {};
    void self(std::string& out, int32_t instance) {
        bool first = true;
        open(out, '{');
        if (std::find(inside.begin(), inside.end(), instance) == inside.end()) {
            inside.push_back(instance);
            rt.vm.selfVars(instance, [&](int32_t id, const Value& x) { field(out, id, x, first); });
            inside.pop_back();
        }
        close(out, '}', first);
    }
    // json_encode: ds_map with marked nested lists/maps.
    void dsValue(std::string& out, const Value& v, uint8_t mark) {
        if (mark == DS_MARK_MAP) dsMap(out, v.toInt());
        else if (mark == DS_MARK_LIST) dsList(out, v.toInt());
        else value(out, v);
    }
    void dsMap(std::string& out, int id) {
        DsMap* m = rt.ds->maps.get(id);
        if (!m) {
            out += "null";
            return;
        }
        bool first = true;
        open(out, '{');
        for (auto& k : m->order) {
            auto it = m->values.find(k);
            if (it == m->values.end()) continue;
            next(out, first);
            key(out, k.v.toString());
            auto mk = m->marks.find(k);
            dsValue(out, it->second, mk == m->marks.end() ? DS_MARK_NONE : mk->second);
        }
        close(out, '}', first);
    }
    void dsList(std::string& out, int id) {
        auto* l = rt.ds->lists.get(id);
        if (!l) {
            out += "null";
            return;
        }
        auto marks = rt.ds->listMarks.find(id);
        bool first = true;
        open(out, '[');
        for (size_t i = 0; i < l->size(); i++) {
            next(out, first);
            uint8_t mark = DS_MARK_NONE;
            if (marks != rt.ds->listMarks.end()) {
                auto m = marks->second.find(i);
                if (m != marks->second.end()) mark = m->second;
            }
            dsValue(out, (*l)[i], mark);
        }
        close(out, ']', first);
    }
};

}  // namespace

Value jsonToValue(Runner& rt, const std::string& text, bool& ok) {
    JsonReader r{text, jsonRules(rt)};
    JsonBuilder b{rt, false};
    Value v = b.parse(r, nullptr);
    ok = r.ok;
    return v;
}

GMFN(json_parse) {
    std::string text = S(0);
    JsonReader r{text, jsonRules(rt)};
    JsonBuilder b{rt, false};
    Value v = b.parse(r, nullptr);
    // 2022 ignores what comes after the value, and takes null for no value.
    if (r.rules == Json::V2024 && !r.atEnd()) r.ok = false;
    if (!r.ok || v.type() == VT::Ptr) throw GMLError("JSON parse error");
    return v;
}
GMFN(json_stringify) {
    JsonWriter w{rt, B(1)};
    std::string out;
    w.value(out, ARG(0));
    return Value(out);
}
GMFN(json_decode) {
    std::string text = S(0);
    JsonReader r{text, jsonRules(rt)};
    JsonBuilder b{rt, true};
    uint8_t mark = 0;
    Value v = b.parse(r, &mark);
    if (r.rules == Json::V2022 && (!mark || !r.atEnd())) r.ok = false;
    if (r.rules == Json::V2024 && v.isUndefined()) r.ok = false;
    if (!r.ok) {
        if (mark == DS_MARK_MAP) dsDestroyMap(rt, v.toInt());
        else if (mark == DS_MARK_LIST) dsDestroyList(rt, v.toInt());
        bool failed = r.rules == Json::Other;
        if (r.rules == Json::V2022) {
            // What looks like JSON: with a quote in it, or in brackets.
            size_t from = text.find_first_not_of(" \t\r\n"), to = text.find_last_not_of(" \t\r\n");
            failed = text.find('"') != std::string::npos ||
                     (from != std::string::npos && text[from] == '[' && text[to] == ']');
        }
        if (failed) return Value(-1.0);
        v = Value(text);  // a map all the same, with the text
        mark = DS_MARK_NONE;
    }
    if (mark == DS_MARK_MAP) return refV(RefKind::DsMap, v.toInt());
    // A top-level array or value is wrapped in a map under "default", as GameMaker does.
    int id = rt.ds->maps.create();
    DsMap* m = rt.ds->maps.get(id);
    ValueKey k = ValueKey::of(Value("default"));
    m->order.push_back(k);
    m->values[k] = v;
    if (mark) m->marks[k] = mark;
    return refV(RefKind::DsMap, id);
}
GMFN(json_encode) {
    JsonWriter w{rt, B(1)};
    std::string out;
    if (rt.ds->maps.get(I(0))) w.dsMap(out, I(0));
    return Value(out);
}

void registerJsonBuiltins(Runner& rt) {
    GMREG(json_parse); GMREG(json_stringify); GMREG(json_decode); GMREG(json_encode);
}

}  // namespace gm
