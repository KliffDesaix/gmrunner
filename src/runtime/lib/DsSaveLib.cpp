// ds_*_write and ds_*_read: data structures as text, in GameMaker's own format (so saves can be
// exchanged with it): hexadecimal digits for a format number, the size, and each value as a type
// number and its bytes, all little-endian (YoYo's yyVariable.js, variable_WriteValue).
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#include "runtime/Builtins.h"
#include "runtime/Stores.h"

namespace gm {
namespace {

enum Format : uint32_t { FMT_STACK = 103, FMT_QUEUE = 203, FMT_LIST = 303, FMT_MAP = 403, FMT_PRIORITY = 503, FMT_GRID = 603 };
enum SavedType : uint32_t { SV_REAL = 0, SV_STRING = 1, SV_ARRAY = 2, SV_PTR = 3, SV_UNDEFINED = 5, SV_STRUCT = 6, SV_INT32 = 7, SV_INT64 = 10, SV_BOOL = 13, SV_REF = 15 };

struct Writer {
    std::string out;
    void byte(uint8_t b) {
        static const char hex[] = "0123456789ABCDEF";
        out += hex[b >> 4];
        out += hex[b & 15];
    }
    template <typename T> void le(T v) {
        uint8_t b[sizeof(T)];
        std::memcpy(b, &v, sizeof v);
        for (uint8_t x : b) byte(x);
    }
    void u32(uint32_t v) { le(v); }
    void ref(uint32_t kind, int32_t id) {
        u32(SV_REF);
        le(id);
        u32(kind);
    }
    void value(const Value& v) {
        switch (v.type()) {
            case VT::String:
                u32(SV_STRING);
                u32(static_cast<uint32_t>(v.str().size()));
                for (char c : v.str()) byte(static_cast<uint8_t>(c));
                break;
            case VT::Bool: u32(SV_BOOL); le(v.num()); break;
            case VT::Int32: u32(SV_INT32); le(v.toInt()); break;
            case VT::Int64: u32(SV_INT64); le(v.toInt64()); break;
            case VT::Ptr: u32(SV_PTR); le(static_cast<int64_t>(reinterpret_cast<intptr_t>(v.rawPtr()))); break;
            case VT::Object: u32(SV_STRUCT); break;  // comes back as undefined
            case VT::Method:
                if (!v.isFunctionRef()) u32(SV_STRUCT);
                else if (gTypedRefs && v.method()->script >= 0) ref(0x01000005, v.method()->script);
                else u32(SV_REAL), le(v.num());
                break;
            case VT::Ref:
                if (v.isSelf()) u32(SV_STRUCT);
                else if (v.refKind() == RefKind::Instance) ref(gTypedRefs ? 0x04000001 : 0x7FF80000, v.toInt());
                else if (v.refKind() == RefKind::DsList) ref(0x02000001, v.toInt());
                else if (int asset = refAssetType(v.refKind()); asset >= 0) ref(0x01000000 | asset, v.toInt());
                else u32(SV_REAL), le(v.num());
                break;
            case VT::Real: u32(SV_REAL); le(v.num()); break;
            case VT::Array: {
                static const std::vector<Value> none;
                const GMArray* a = v.arr();
                const std::vector<Value>& row = a->rows.empty() ? none : a->rows[0];
                u32(SV_ARRAY);
                u32(static_cast<uint32_t>(row.size()));
                for (const Value& e : row) value(e);
                break;
            }
            default: u32(SV_UNDEFINED); break;
        }
    }
};

struct Saved {
    std::vector<uint8_t> data;
    size_t p = 0;
    bool ok = true;
    bool older = false;  // the format before this one: arrays with rows

    // Any other text (an older gmRunner's "GMRL..." included) leaves ok false.
    Saved(const std::string& hex, uint32_t format) {
        auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
        for (size_t i = 0; i + 1 < hex.size(); i += 2) {
            int hi = digit(hex[i]), lo = digit(hex[i + 1]);
            if (hi < 0 || lo < 0) break;
            data.push_back(static_cast<uint8_t>(hi * 16 + lo));
        }
        uint32_t got = u32();
        older = got == format - 1;
        ok = ok && (got == format || older);
    }
    template <typename T> T le() {
        T v{};
        if (p + sizeof v > data.size()) {
            ok = false;
            p = data.size();
            return v;
        }
        std::memcpy(&v, data.data() + p, sizeof v);
        p += sizeof v;
        return v;
    }
    uint32_t u32() { return le<uint32_t>(); }
    Value value(int depth = 0) {
        uint32_t type = u32();
        if (!ok || depth > 64) return Value();
        switch (type) {
            case SV_REAL: return Value(le<double>());
            case SV_BOOL: return gRealBools ? Value::boolean(le<double>() != 0) : Value(le<double>());
            case SV_INT32: return Value(static_cast<double>(le<int32_t>()));
            case SV_REF: {
                int32_t id = le<int32_t>();
                uint32_t kind = u32(), type = kind & 0xFFFFFF;
                if (kind == 0x7FF80000 || kind == 0x04000001) return refV(RefKind::Instance, id);
                if (kind == 0x02000001) return refV(RefKind::DsList, id);
                return kind >> 24 == 1 ? VM::assetRef(static_cast<int>(type), id) : Value(static_cast<double>(id));
            }
            case SV_INT64: case SV_PTR: return Value::i64(le<int64_t>());
            case SV_STRING: {
                size_t n = std::min<size_t>(u32(), data.size() - p);
                std::string s(reinterpret_cast<const char*>(data.data()) + p, n);
                p += n;
                return Value(s);
            }
            case SV_ARRAY: {
                Value arr = Value::newArray();
                GMArray* a = arr.writableArray();
                uint32_t rows = older ? u32() : 1;
                for (uint32_t r = 0; r < rows && ok; r++) {
                    a->rows.emplace_back();
                    uint32_t n = u32();
                    for (uint32_t i = 0; i < n && ok; i++) a->rows.back().push_back(value(depth + 1));
                }
                return arr;
            }
            default: return Value();
        }
    }
};

// ---- what gmRunner wrote up to 0.3.2: "GMRL", "GMRG" or "GMRM", sizes, and values as "r1.5;",
// "s3:abc" and "u;". Only read, for saves made with it.
struct OldSaved {
    const std::string& in;
    size_t p = 4;
    bool ok;
    OldSaved(const std::string& text, const char* tag) : in(text), ok(text.compare(0, 4, tag) == 0) {}
    long number(char end) {
        size_t e = in.find(end, p);
        if (!ok || e == std::string::npos) return ok = false, 0;
        long n = std::strtol(in.c_str() + p, nullptr, 10);
        p = e + 1;
        return n;
    }
    Value value() {
        if (!ok || p >= in.size()) return ok = false, Value();
        char t = in[p++];
        if (t == 's') {
            size_t n = static_cast<size_t>(number(':'));
            Value v(ok ? in.substr(p, n) : std::string());
            p += n;
            return v;
        }
        double d = std::strtod(in.c_str() + p, nullptr);
        number(';');
        return t == 'r' ? Value(d) : Value();
    }
};

void mapPut(DsMap* m, const Value& k, const Value& v) {
    m->set(k, v);
}

std::string mapToString(DsMap* m) {
    Writer w;
    w.u32(FMT_MAP);
    w.u32(static_cast<uint32_t>(m->order.size()));
    for (auto& k : m->order) {
        w.value(k.v);
        w.value(m->values[k]);
    }
    return w.out;
}

bool mapFromString(DsMap* m, const std::string& in) {
    Saved s(in, FMT_MAP);
    OldSaved old(in, "GMRM");
    if (!s.ok && !old.ok) return false;
    *m = DsMap();
    long n = s.ok ? static_cast<long>(s.u32()) : old.number(';');
    for (long i = 0; i < n; i++) {
        Value k = s.ok ? s.value() : old.value(), v = s.ok ? s.value() : old.value();
        if (!s.ok && !old.ok) break;
        mapPut(m, k, v);
    }
    return true;
}

template <typename C> std::string listToString(uint32_t format, const C& items) {
    Writer w;
    w.u32(format);
    w.u32(static_cast<uint32_t>(items.size()));
    if (format == FMT_QUEUE) {  // that was the end, now a queue's first position and how many follow
        w.u32(0);
        w.u32(static_cast<uint32_t>(items.size()));
    }
    for (const Value& v : items) w.value(v);
    return w.out;
}
template <typename C> bool listFromString(uint32_t format, C& items, const std::string& in) {
    Saved s(in, format);
    if (!s.ok) return false;
    uint32_t n = s.u32(), first = 0;
    if (format == FMT_QUEUE) first = s.u32(), s.u32();
    items.clear();
    for (uint32_t i = 0; i < n && s.ok; i++) {
        Value v = s.value();
        if (s.ok && i >= first) items.push_back(v);  // before that: already taken from the queue
    }
    return true;
}

}  // namespace

GMFN(ds_list_write) {
    auto* l = rt.ds->lists.get(I(0));
    return Value(l ? listToString(FMT_LIST, *l) : std::string());
}
GMFN(ds_list_read) {
    auto* l = rt.ds->lists.get(I(0));
    std::string in = S(1);
    if (!l || listFromString(FMT_LIST, *l, in)) return Value();
    OldSaved old(in, "GMRL");
    if (!old.ok) return Value();
    l->clear();
    for (long n = old.number(';'); n > 0; n--) {
        Value v = old.value();
        if (!old.ok) break;
        l->push_back(v);
    }
    return Value();
}
GMFN(ds_stack_write) {
    auto* s = rt.ds->stacks.get(I(0));
    return Value(s ? listToString(FMT_STACK, *s) : std::string());
}
GMFN(ds_stack_read) {
    if (auto* s = rt.ds->stacks.get(I(0))) listFromString(FMT_STACK, *s, S(1));
    return Value();
}
GMFN(ds_queue_write) {
    auto* q = rt.ds->queues.get(I(0));
    return Value(q ? listToString(FMT_QUEUE, *q) : std::string());
}
GMFN(ds_queue_read) {
    if (auto* q = rt.ds->queues.get(I(0))) listFromString(FMT_QUEUE, *q, S(1));
    return Value();
}
GMFN(ds_priority_write) {  // all the priorities, then all the values
    auto* p = rt.ds->priorities.get(I(0));
    if (!p) return Value("");
    Writer w;
    w.u32(FMT_PRIORITY);
    w.u32(static_cast<uint32_t>(p->size()));
    for (auto& e : *p) w.value(Value(e.second));
    for (auto& e : *p) w.value(e.first);
    return Value(w.out);
}
GMFN(ds_priority_read) {
    auto* p = rt.ds->priorities.get(I(0));
    Saved s(S(1), FMT_PRIORITY);
    if (!p || !s.ok) return Value();
    p->clear();
    uint32_t n = s.u32();
    for (uint32_t i = 0; i < n && s.ok; i++) p->push_back({Value(), s.value().num()});
    for (auto& e : *p) e.first = s.value();
    return Value();
}
GMFN(ds_grid_write) {  // column by column
    DsGrid* g = rt.ds->grids.get(I(0));
    if (!g) return Value("");
    Writer w;
    w.u32(FMT_GRID);
    w.u32(static_cast<uint32_t>(g->w));
    w.u32(static_cast<uint32_t>(g->h));
    for (int x = 0; x < g->w; x++)
        for (int y = 0; y < g->h; y++) w.value(g->cells[static_cast<size_t>(y) * g->w + x]);
    return Value(w.out);
}
GMFN(ds_grid_read) {
    DsGrid* g = rt.ds->grids.get(I(0));
    std::string in = S(1);
    Saved s(in, FMT_GRID);
    OldSaved old(in, "GMRG");
    if (!g || (!s.ok && !old.ok)) return Value();
    bool now = s.ok;
    long w = now ? static_cast<long>(s.u32()) : old.number(','), h = now ? static_cast<long>(s.u32()) : old.number(';');
    // Every cell takes at least a type, so a damaged size can't ask for more than there is.
    if (w < 0 || h < 0 || static_cast<uint64_t>(w) * static_cast<uint64_t>(h) > in.size()) return Value();
    g->w = static_cast<int>(w);
    g->h = static_cast<int>(h);
    g->cells.assign(static_cast<size_t>(w * h), Value(0.0));
    if (now) {
        for (int x = 0; x < g->w; x++)
            for (int y = 0; y < g->h && s.ok; y++) g->cells[static_cast<size_t>(y) * g->w + x] = s.value();
    } else {
        for (auto& cell : g->cells) {
            Value v = old.value();
            if (!old.ok) break;
            cell = v;
        }
    }
    return Value();
}
GMFN(ds_map_write) {
    DsMap* m = rt.ds->maps.get(I(0));
    return Value(m ? mapToString(m) : std::string());
}
GMFN(ds_map_read) {
    if (DsMap* m = rt.ds->maps.get(I(0))) mapFromString(m, S(1));
    return Value();
}
GMFN(ds_map_secure_save) {  // (not encrypted, unlike GameMaker's file)
    DsMap* m = rt.ds->maps.get(I(0));
    if (!m) return Value();
    std::ofstream f(rt.files->writePath(S(1)), std::ios::binary);
    f << mapToString(m);
    return Value();
}
GMFN(ds_map_secure_load) {
    std::ifstream f(rt.files->readPath(S(0)), std::ios::binary);
    if (!f) return Value(-1.0);
    std::stringstream ss;
    ss << f.rdbuf();
    int id = rt.ds->maps.create();
    mapFromString(rt.ds->maps.get(id), ss.str());
    return refV(RefKind::DsMap, id);
}

GMFN(ds_map_secure_save_buffer) {  // (map, buffer)
    DsMap* m = rt.ds->maps.get(I(0));
    std::vector<uint8_t>* b = bufferBytes(I(1));
    if (!m || !b) return Value(-1.0);
    std::string text = mapToString(m);
    b->assign(text.begin(), text.end());
    return Value(0.0);
}
GMFN(ds_map_secure_load_buffer) {
    std::vector<uint8_t>* b = bufferBytes(I(0));
    if (!b) return Value(-1.0);
    int id = rt.ds->maps.create();
    if (mapFromString(rt.ds->maps.get(id), std::string(b->begin(), b->end()))) return refV(RefKind::DsMap, id);
    rt.ds->maps.destroy(id);
    return Value(-1.0);
}

void registerDsSaveBuiltins(Runner& rt) {
    GMREG(ds_map_secure_save_buffer); GMREG(ds_map_secure_load_buffer);
    GMREG(ds_list_write); GMREG(ds_list_read); GMREG(ds_stack_write); GMREG(ds_stack_read);
    GMREG(ds_queue_write); GMREG(ds_queue_read); GMREG(ds_priority_write); GMREG(ds_priority_read);
    GMREG(ds_grid_write); GMREG(ds_grid_read); GMREG(ds_map_write); GMREG(ds_map_read);
    GMREG(ds_map_secure_save); GMREG(ds_map_secure_load);
}

}  // namespace gm
