#include "Value.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "runtime/Instance.h"

namespace gm {

static const std::string kEmpty;

Value::Value(std::string_view s) : t_(VT::String) {
    u_.s = new GMString{1, std::string(s)};
}

Value Value::fromString(GMString* s) {
    Value v;
    v.t_ = VT::String;
    v.u_.s = s;
    s->rc++;
    return v;
}

Value Value::newArray() {
    Value v;
    v.t_ = VT::Array;
    v.u_.a = new GMArray();
    v.u_.a->rc = 1;
    v.u_.a->owner = ArrayOwnership::current;
    return v;
}

Value Value::fromArray(GMArray* a) {
    Value v;
    v.t_ = VT::Array;
    v.u_.a = a;
    a->rc++;
    return v;
}

Value Value::fromObject(GMObject* o) {
    Value v;
    v.t_ = VT::Object;
    v.u_.o = o;
    o->rc++;
    return v;
}

Value Value::fromMethod(GMMethod* m) {
    Value v;
    v.t_ = VT::Method;
    v.u_.m = m;
    m->rc++;
    return v;
}

GMObject::~GMObject() {
    if (alive) *alive = false;
    delete inst;
}

static_assert(static_cast<int>(VT::String) == 1 && static_cast<int>(VT::Array) == 2 &&
                  static_cast<int>(VT::Object) == 8 && static_cast<int>(VT::Method) == 9,
              "Value::counted() assumes these type numbers");

void Value::retainCounted() const {
    switch (t_) {
        case VT::String: u_.s->rc++; break;
        case VT::Array: u_.a->rc++; break;
        case VT::Object: u_.o->rc++; break;
        case VT::Method: u_.m->rc++; break;
        default: break;
    }
}

void Value::releaseCounted() {
    switch (t_) {
        case VT::String:
            if (--u_.s->rc == 0) delete u_.s;
            break;
        case VT::Array:
            if (--u_.a->rc == 0) delete u_.a;
            break;
        case VT::Object:
            if (--u_.o->rc == 0) delete u_.o;
            break;
        case VT::Method:
            if (--u_.m->rc == 0) delete u_.m;
            break;
        default: break;
    }
    t_ = VT::Undefined;
}

int64_t Value::toInt64() const {
    switch (t_) {
        case VT::Real: {
            double d = u_.r;
            if (!std::isfinite(d)) return 0;
            // Snap values that are within float noise of an integer (e.g. 2.9999999) before truncating.
            double r = std::round(d);
            if (std::fabs(d - r) < 1e-7) return static_cast<int64_t>(r);
            return static_cast<int64_t>(d);
        }
        case VT::Int32: case VT::Int64: case VT::Bool: return u_.i;
        case VT::Ref: return static_cast<int32_t>(u_.i);
        case VT::Method: return static_cast<int64_t>(functionNumber());
        default: return 0;
    }
}

// GMS 2.3+: 100000 and up are the game's own functions, below are GameMaker's (by a number of our own).
double Value::functionNumber() const {
    if (!gRealBools || !isFunctionRef()) return 0;
    return u_.m->script >= 0 ? 100000.0 + u_.m->script : std::max(u_.m->builtin, 0);
}

const std::string& Value::str() const { return t_ == VT::String ? u_.s->s : kEmpty; }

std::string formatReal(double d) {
    if (std::isnan(d)) return "NaN";
    if (std::isinf(d)) return d > 0 ? "inf" : "-inf";
    char buf[400];  // 1e308 has 309 digits
    double r = std::round(d);
    // Whole numbers as such as far as an int64 goes (known of 2022 and later).
    bool whole = gRealBools ? r >= -9223372036854775808.0 && r < 9223372036854775808.0 : std::fabs(r) < 1e15;
    if (std::fabs(d - r) < 1e-9 && whole) {
        snprintf(buf, sizeof buf, "%.0f", r == 0 ? 0.0 : r);
    } else {
        snprintf(buf, sizeof buf, "%.2f", d);
        if (!gRealBools && std::string(buf) == "-0.00") return "0.00";
    }
    return buf;
}

std::string_view (*gVarNameForString)(int32_t id) = nullptr;
bool (*gStructToString)(GMObject* o, std::string& out) = nullptr;
std::string_view (*gRefName)(RefKind kind, int32_t id) = nullptr;
std::string_view (*gFunctionName)(const GMMethod& m) = nullptr;
std::string_view (*gCodeName)(const GMMethod& m) = nullptr;
void (*gSelfVars)(int32_t id, const std::function<void(int32_t, const Value&)>& f) = nullptr;
bool gRealBools = false;
bool gMoreBools = false;
bool gInstanceRefs = false;
bool gTypedRefs = false;
const char* const kRefKindNames[] = {
    "object", "sprite", "sound", "room", "path", "script", "font", "timeline", "shader", "sequence", "animcurve",
    "particle system", "tileset", "instance", "ds_list", "ds_map", "ds_grid", "ds_stack", "ds_queue", "ds_priority",
    "buffer", "layer", "tilemap", "surface", "particle type", "particle emitter", "flexpanel",
    "instance",
};

static std::string refString(RefKind kind, int32_t id) {
    if (!gTypedRefs) return "ref " + std::to_string(id);
    std::string_view name = gRefName ? gRefName(kind, id) : std::string_view();
    return std::string("ref ") + kRefKindNames[static_cast<size_t>(kind)] + " " +
           (name.empty() ? std::to_string(id) : std::string(name));
}

// GML text for a value inside an array or struct: strings are quoted there.
static std::string nestedString(const Value& v, int depth);

static std::string containerString(const Value& v, int depth) {
    if (depth > 16) return "...";
    if (GMArray* a = v.arr()) {
        std::string out = "[ ";
        if (!a->rows.empty()) {
            auto& row = a->rows[0];
            for (size_t i = 0; i < row.size(); i++) out += (i ? "," : "") + nestedString(row[i], depth + 1);
        }
        return out + " ]";
    }
    GMObject* o = v.obj();
    std::string out;
    if (o && gStructToString && gStructToString(o, out)) return out;
    out = "{ ";
    bool first = true;
    auto field = [&](int32_t id, const Value& x) {
        if (!first) out += ", ";
        first = false;
        out += gVarNameForString ? std::string(gVarNameForString(id)) : std::to_string(id);
        out += " : " + nestedString(x, depth + 1);
    };
    if (o) {
        o->inst->vars.forEachInOrder(field);
    } else if (gSelfVars) {  // self: an instance, which its own variables can lead back to
        static std::vector<int32_t> inside;
        if (std::find(inside.begin(), inside.end(), v.toInt()) != inside.end()) return "...";
        inside.push_back(v.toInt());
        gSelfVars(v.toInt(), field);
        inside.pop_back();
    }
    return out + " }";
}

static std::string nestedString(const Value& v, int depth) {
    if (v.isString()) return "\"" + v.str() + "\"";
    if (v.isArray() || v.isObject() || v.isSelf()) return containerString(v, depth);
    return v.toString();
}

std::string Value::toString() const {
    switch (t_) {
        case VT::Real: return formatReal(u_.r);
        case VT::String: return u_.s->s;
        case VT::Int32: case VT::Int64: case VT::Bool: return std::to_string(u_.i);
        case VT::Ref: return isSelf() ? containerString(*this, 0) : refString(refKind(), toInt());
        case VT::Undefined: return "undefined";
        case VT::Array: case VT::Object: return containerString(*this, 0);
        case VT::Method:
            if (!u_.m->isMethod) {
                if (!u_.m->isNumber()) return "ref script " + std::string(gFunctionName ? gFunctionName(*u_.m) : "");
                return formatReal(functionNumber());
            }
            if (std::string_view name = gCodeName ? gCodeName(*u_.m) : ""; !name.empty()) return "function " + std::string(name);
            return "function";
        case VT::Ptr: {
            if (!u_.p) return "null";
            char buf[32];
            snprintf(buf, sizeof buf, "%p", u_.p);
            return buf;
        }
    }
    return "";
}

std::string Value::repr() const {
    if (t_ == VT::String) return "\"" + u_.s->s + "\"";
    if (t_ == VT::Array) {
        std::string s = "[";
        if (!u_.a->rows.empty()) {
            auto& row = u_.a->rows[0];
            for (size_t i = 0; i < row.size() && i < 16; i++) s += (i ? "," : "") + row[i].repr();
            if (row.size() > 16) s += ",...";
        }
        return s + "]";
    }
    return toString();
}

GMArray* Value::writableArray() {
    if (t_ != VT::Array) {
        *this = newArray();
        return u_.a;
    }
    bool copy = false;
    switch (ArrayOwnership::mode) {
        case ArrayCopy::WhenShared: copy = u_.a->rc > 1; break;
        case ArrayCopy::OtherOwner: copy = u_.a->rc > 1 && u_.a->owner != ArrayOwnership::current; break;
        case ArrayCopy::Never: break;
    }
    if (copy) {
        GMArray* c = new GMArray();
        c->rc = 1;
        c->rows = u_.a->rows;
        u_.a->rc--;
        u_.a = c;
    }
    u_.a->owner = ArrayOwnership::current;
    return u_.a;
}

Value GMArray::get(int64_t index) const {
    if (index < 0) return Value();
    size_t row = static_cast<size_t>(index / kArrayRowStride);
    size_t col = static_cast<size_t>(index % kArrayRowStride);
    if (row >= rows.size() || col >= rows[row].size()) return Value();
    return rows[row][col];
}

Value& GMArray::at(int64_t index) {
    if (index < 0) index = 0;
    size_t row = static_cast<size_t>(index / kArrayRowStride);
    size_t col = static_cast<size_t>(index % kArrayRowStride);
    if (row >= rows.size()) rows.resize(row + 1);
    auto& r = rows[row];
    if (col >= r.size()) r.resize(col + 1, Value(0.0));
    return r[col];
}

void GMArray::set(int64_t index, Value v) {
    if (index < 0) return;
    size_t row = static_cast<size_t>(index / kArrayRowStride);
    size_t col = static_cast<size_t>(index % kArrayRowStride);
    if (row >= rows.size()) rows.resize(row + 1);
    auto& r = rows[row];
    if (col >= r.size()) r.resize(col + 1, Value(0.0));  // GML pads new array slots with 0
    r[col] = std::move(v);
}

}  // namespace gm
