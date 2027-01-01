// Helpers for implementing GML built-in functions.
#pragma once

#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "Instance.h"
#include "Runner.h"
#include "vm/VM.h"

namespace gm {

void registerAllBuiltins(Runner& rt);
void registerCoreBuiltins(Runner& rt);
void registerDsBuiltins(Runner& rt);
void registerDsSaveBuiltins(Runner& rt);
void registerSaveStateBuiltins(Runner& rt);
void registerFlexBuiltins(Runner& rt);
void registerPlatformBuiltins(Runner& rt);
void registerInstanceBuiltins(Runner& rt);
void registerDrawBuiltins(Runner& rt);
void registerAudioBuiltins(Runner& rt);
void registerInputBuiltins(Runner& rt);
void registerFileBuiltins(Runner& rt);
void registerParticleBuiltins(Runner& rt);
void registerActionBuiltins(Runner& rt);
void registerD3dBuiltins(Runner& rt);
void registerStudio1Builtins(Runner& rt);

// Geometry helpers shared between libraries (Collision.cpp).
double pathLength(const Runner& rt, int32_t index);
bool pathPoint(const Runner& rt, int32_t index, double pos, double& x, double& y, double& speed);
void registerGms2Builtins(Runner& rt);
void registerJsonBuiltins(Runner& rt);
void registerBufferBuiltins(Runner& rt);
void registerLayerBuiltins(Runner& rt);
void registerMiscBuiltins(Runner& rt);
void registerSettingsBuiltins(Runner& rt);
void registerNetworkBuiltins(Runner& rt);
void registerPhysicsBuiltins(Runner& rt);
void registerArrayBuiltins(Runner& rt);
void registerTimeBuiltins(Runner& rt);
void registerVertexBuiltins(Runner& rt);
void registerSpriteBuiltins(Runner& rt);
void registerAnimCurveBuiltins(Runner& rt);
void registerSequenceBuiltins(Runner& rt);
// After VM::init(): the variable ids of the sequence structs' members.
void initSequenceNames(Runner& rt);
// AnimCurveLib, for sequences: a curve struct for curve data (embedded in a keyframe), a curve
// given as struct or asset id (undefined if none), and a channel's sample points (x 0..1, value)
// as the runner evaluates them.
Value animCurveFromData(Runner& rt, const AnimCurve& c);
Value animCurveArg(Runner& rt, const Value& v);
std::vector<std::pair<double, double>> animCurveSamples(Runner& rt, const Value& channel);
void registerDateBuiltins(Runner& rt);
void registerVideoBuiltins(Runner& rt);
void registerExtensionEmulation(Runner& rt);  // FMODGMS & co., before the extension stubs
bool extensionStubbed(Runner& rt, std::string_view name);  // a native function that only returns 0 or ""
// LayerLib: the fx struct for a room layer's effect (undefined if it has none).
Value roomLayerFx(Runner& rt, const RoomLayer& L);
// Texture handles (sprite_get_texture, surface_get_texture, ...) are pointers in GameMaker, and
// libraries check is_numeric / is_ptr on them, so they travel as ptr values holding handle + 1.
inline Value texValue(int handle) {
    return handle < 0 ? Value::ptr(nullptr) : Value::ptr(reinterpret_cast<void*>(static_cast<intptr_t>(handle) + 1));
}
inline double texArg(const Value& v) {
    if (v.type() == VT::Ptr) return v.rawPtr() ? static_cast<double>(reinterpret_cast<intptr_t>(v.rawPtr()) - 1) : -1.0;
    return v.isNumeric() ? v.num() : -1.0;
}
// BufferLib, for vertex buffers: a buffer's bytes (nullptr if it doesn't exist) and a new buffer.
std::vector<uint8_t>* bufferBytes(int id);
void bufferSeek(int id, size_t position);
// Writes data from `position` on, whole rows only (as buffer_get_surface does): a grow buffer grows, any
// other one takes what fits.
void bufferWriteRows(int id, size_t position, const std::vector<uint8_t>& data, size_t row);
int bufferCreateWith(std::vector<uint8_t> data, int type, int align);
void bufferDelete(int id);
// JsonLib: JSON text as GML values (structs and arrays), as json_parse.
Value jsonToValue(Runner& rt, const std::string& text, bool& ok);
// LayerLib: an fx struct's filter name and whether it affects only its own layer.
bool fxInfo(const Value& fx, std::string& name, bool& singleLayer);
// "{0}" placeholders (string(), string_ext); "{{" and "}}" are literal braces.
std::string formatPlaceholders(const std::string& fmt, Value* vals, int n);

#define GMFN(name) static Value fn_##name(Runner& rt, Instance* self, Instance* other, int argc, Value* args)
#define GMREG(name) rt.vm.registerBuiltin(#name, fn_##name)
#define GMALIAS(alias, name) rt.vm.registerBuiltin(#alias, fn_##name)
#define GM_UNUSED_FN_ARGS (void)rt, (void)self, (void)other, (void)argc, (void)args

inline const Value& argv(Value* args, int argc, int i) {
    static const Value undef;
    return i < argc ? args[i] : undef;
}
// GMS2 converts numeric strings passed to built-ins that expect numbers ("1" -> 1); 1.4 reads them as 0.
inline bool gStringArgsAsNumbers = false;
inline double argNum(const Value& v) {
    if (gStringArgsAsNumbers && v.isString()) {
        const std::string& s = v.str();
        char* end = nullptr;
        double d = strtod(s.c_str(), &end);
        return end != s.c_str() ? d : 0.0;
    }
    return v.num();
}
inline double argD(Value* args, int argc, int i, double def = 0) {
    return i < argc ? argNum(args[i]) : def;
}
inline int argI(Value* args, int argc, int i, int def = 0) {
    if (i >= argc) return def;
    if (gStringArgsAsNumbers && args[i].isString()) return Value(argNum(args[i])).toInt();
    return args[i].toInt();
}
inline bool argB(Value* args, int argc, int i, bool def = false) { return i < argc ? args[i].truthy() : def; }
inline std::string argS(Value* args, int argc, int i) { return i < argc ? args[i].toString() : std::string(); }
inline uint32_t argC(Value* args, int argc, int i, uint32_t def = 0xFFFFFF) {
    return i < argc ? static_cast<uint32_t>(args[i].toInt64()) & 0xFFFFFF : def;
}

// Calls another built-in, for functions that only put it differently.
inline Value callBuiltin(Runner& rt, Instance* self, Instance* other, const char* name, std::vector<Value> args) {
    BuiltinFn fn = rt.vm.findBuiltin(name);
    return fn ? fn(rt, self, other, static_cast<int>(args.size()), args.data()) : Value();
}

#define D(i) argD(args, argc, i)
#define I(i) argI(args, argc, i)
#define B(i) argB(args, argc, i)
#define S(i) argS(args, argc, i)
#define C(i) argC(args, argc, i)
#define ARG(i) argv(args, argc, i)

// A yes or no. Many functions return 1 or 0 in every version (boolV); others a boolean once
// GameMaker had them, from 2.3 on (yesNo). tests/gmtest shows which.
inline Value boolV(bool b) { return Value(b ? 1.0 : 0.0); }
// The asset_* number of a reference's kind (references came with GameMaker 2024, after the numbers
// had changed); -1 when it isn't an asset.
inline int refAssetType(RefKind kind) {
    switch (kind) {
        case RefKind::Object: return 0;
        case RefKind::Sprite: return 1;
        case RefKind::Sound: return 2;
        case RefKind::Room: return 3;
        case RefKind::Path: return 4;
        case RefKind::Script: return 5;
        case RefKind::Font: return 6;
        case RefKind::Timeline: return 7;
        case RefKind::Shader: return 8;
        case RefKind::Sequence: return 9;
        case RefKind::AnimCurve: return 10;
        case RefKind::ParticleSystem: return 11;
        case RefKind::Tileset: return 13;
        default: return -1;
    }
}
inline Value yesNo(bool b) { return gRealBools ? Value::boolean(b) : boolV(b); }
inline Value newerYesNo(bool b) { return gMoreBools ? Value::boolean(b) : boolV(b); }  // see gMoreBools

// GameMaker's order of two values (< 0, 0, > 0), for sorting and searching. Numbers in strings
// count as numbers ("5" is 5); any other string is "less" than a number, and a number less than it.
int compareValues(const Value& a, const Value& b);
// A stable sort for orders that contradict themselves, as compareValues' can: an insertion sort
// like GameMaker's while the list is short.
void sortValues(std::vector<Value>& v, const std::function<int(const Value&, const Value&)>& cmp);
// The elements of an array that an (offset, length) argument pair picks, from argument offsetArg on.
std::vector<Value> arrayPart(const Value& arr, Value* args, int argc, int offsetArg);

}  // namespace gm
