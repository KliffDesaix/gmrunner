// Runtime-owned resource pools: ds_* structures, files/ini, particle systems, time sources.
#pragma once
#include <algorithm>

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "vm/Value.h"

namespace gm {

class Runner;

// ---- ds_*

// The key of a map: strings by their text, numbers (ids and functions too) by their value, anything
// else as the thing it is.
struct ValueKey {
    Value v;
    static ValueKey of(const Value& v) { return {v}; }
    bool isNumber() const { return v.isNumeric() || v.isFunctionRef(); }
    bool operator==(const ValueKey& o) const {
        if (v.isString() || o.v.isString()) return v.isString() && o.v.isString() && v.str() == o.v.str();
        if (isNumber() && o.isNumber()) {
            if (v.num() != o.v.num()) return false;
            // An id matches its number, but not the same number as an id of something else.
            return v.isRef() && o.v.isRef() ? v.refKind() == o.v.refKind() : !v.isSelf() && !o.v.isSelf();
        }
        return v.type() == o.v.type() && (v.isUndefined() || v.rawPtr() == o.v.rawPtr());
    }
};
struct ValueKeyHash {
    size_t operator()(const ValueKey& k) const {
        if (k.v.isString()) return std::hash<std::string>()(k.v.str());
        if (k.isNumber()) return std::hash<double>()(k.v.num());
        return k.v.isUndefined() ? 0 : std::hash<void*>()(k.v.rawPtr());
    }
};

// Values in a map or list can be marked as nested ds_lists/ds_maps (ds_map_add_map,
// ds_list_mark_as_list, json_decode): json_encode writes them out and destroying the parent
// destroys them too.
enum DsMark : uint8_t { DS_MARK_NONE = 0, DS_MARK_LIST = 1, DS_MARK_MAP = 2 };

struct DsMap {
    std::unordered_map<ValueKey, Value, ValueKeyHash> values;
    std::vector<ValueKey> order;  // insertion order for ds_map_find_first/next
    std::unordered_map<ValueKey, uint8_t, ValueKeyHash> marks;
    bool set(const Value& k, const Value& v) {  // whether the key was there
        ValueKey key = ValueKey::of(k);
        auto [it, fresh] = values.try_emplace(key, v);
        if (fresh) {
            order.push_back(key);
            return false;
        }
        it->second = v;
        if (it->first.v.type() != k.type()) {  // the key is the new one from now on: an id for its number
            auto node = values.extract(it);
            if (!values.count(key)) {  // (unless a number is two ids at once)
                std::replace(order.begin(), order.end(), node.key(), key);
                node.key() = key;
            }
            values.insert(std::move(node));
        }
        return true;
    }
};

struct DsGrid {
    int w = 0, h = 0;
    std::vector<Value> cells;
};

struct DsStore {
    template <typename T> struct Pool {
        std::vector<std::unique_ptr<T>> items;
        std::set<int> freed;  // ids to use again, lowest first
        int create() {
            if (!freed.empty()) {
                int id = *freed.begin();
                freed.erase(freed.begin());
                items[id] = std::make_unique<T>();
                return id;
            }
            items.push_back(std::make_unique<T>());
            return static_cast<int>(items.size() - 1);
        }
        T* get(int id) { return id >= 0 && static_cast<size_t>(id) < items.size() ? items[id].get() : nullptr; }
        void destroy(int id) {
            if (get(id)) items[id].reset(), freed.insert(id);
        }
    };
    Pool<std::vector<Value>> lists;
    std::unordered_map<int, std::unordered_map<size_t, uint8_t>> listMarks;  // list id -> index -> mark
    Pool<DsMap> maps;
    Pool<std::deque<Value>> queues;
    Pool<std::vector<Value>> stacks;
    Pool<DsGrid> grids;
    Pool<std::vector<std::pair<Value, double>>> priorities;
};

// ---- files

// An ini file's sections and their keys, in the order they were added. GameMaker 2022 looks for the newest
// first, and keeps both when a file has the same section or key twice; for later versions the first counts.
template <typename T> struct IniList {
    std::vector<std::pair<std::string, T>> items;
    typename std::vector<std::pair<std::string, T>>::iterator at(const std::string& name, bool newest) {
        if (newest)
            for (auto it = items.end(); it != items.begin();)
                if ((--it)->first == name) return it;
        return newest ? items.end() : std::find_if(items.begin(), items.end(), [&](auto& i) { return i.first == name; });
    }
};
using IniSection = IniList<std::string>;
struct IniFile {
    std::string path;
    IniList<IniSection> sections;
    bool newestFirst = false;
    bool dirty = false;
    IniSection* section(const std::string& name) {
        auto it = sections.at(name, newestFirst);
        return it == sections.items.end() ? nullptr : &it->second;
    }
    std::string* find(const std::string& sec, const std::string& key) {
        IniSection* s = section(sec);
        if (!s) return nullptr;
        auto it = s->at(key, newestFirst);
        return it == s->items.end() ? nullptr : &it->second;
    }
    void set(const std::string& sec, const std::string& key, const std::string& value) {
        if (std::string* v = find(sec, key)) { *v = value; return; }
        IniSection* s = section(sec);
        if (!s) s = &sections.items.emplace_back(sec, IniSection()).second;
        s->items.emplace_back(key, value);
    }
};

struct TextFile {
    bool write = false;
    std::string path;
    std::vector<std::string> lines;  // read mode
    std::vector<std::string> ends;   // and the line break after each: "\n", "\r\n", or none after the last
    size_t line = 0, col = 0;
    std::string out;                 // write mode
};

struct FileStore {
    explicit FileStore(Runner& rt) : rt(rt) {}
    Runner& rt;
    std::unique_ptr<IniFile> ini;
    std::vector<std::unique_ptr<TextFile>> texts;

    // Resolves a GML path for reading: the save area first, then the game's own files.
    std::string readPath(const std::string& gmlPath) const;
    // Resolves a GML path for writing (always inside the save area).
    std::string writePath(const std::string& gmlPath) const;
    std::string relative(const std::string& gmlPath) const;
};

// ---- particles

// Particles follow YoYo's runner (yyParticle.js): types hold ranges, each particle draws its
// values once and then changes by the increments plus a deterministic wiggle.
struct ParticleType {
    bool live = true;
    int sprite = -1, spriteStart = 0;
    bool spriteAnim = true, spriteStretch = false, spriteRandom = false;
    int shape = 0;  // pt_shape_*
    double sizeMinX = 1, sizeMaxX = 1, sizeMinY = 1, sizeMaxY = 1;
    double sizeIncrX = 0, sizeIncrY = 0, sizeRandX = 0, sizeRandY = 0;
    double xscale = 1, yscale = 1;
    int lifeMin = 100, lifeMax = 100;
    int stepType = 0, stepNumber = 0, deathType = 0, deathNumber = 0;
    double spMin = 0, spMax = 0, spIncr = 0, spRand = 0;
    double dirMin = 0, dirMax = 0, dirIncr = 0, dirRand = 0;
    double angMin = 0, angMax = 0, angIncr = 0, angRand = 0;
    bool angDir = false;
    double grav = 0, gravDir = 270;
    int colMode = 0;  // one, two, three, rgb, hsv, mix
    double colPar[6] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0, 0, 0};
    double alphaStart = 1, alphaMiddle = 1, alphaEnd = 1;
    bool additive = false;
};

struct Particle {
    int type = 0;
    double age = 0, lifetime = 0;
    double x = 0, y = 0, speed = 0, dir = 0, ang = 0;
    int colMode = 0;
    double colPar[6] = {};
    uint32_t color = 0xFFFFFF;
    double alpha = 1, xsize = 1, ysize = 1;
    double spriteStart = 0, subimg = 0;
    double ran = 0;  // per-particle phase for the wiggles
};

struct ParticleEmitter {
    std::string name;
    bool created = true, zombie = false, enabled = true;
    bool burstMode = false;
    double number = 0;  // per step when streaming; negative = one particle with chance 1/-number
    bool relative = false;
    double delayMin = 0, delayMax = 0, delayCurrent = 0, intervalMin = 0, intervalMax = 0, intervalCurrent = 0;
    int delayUnit = 1, intervalUnit = 1;  // 0 seconds, 1 frames
    int partType = 0;
    double xmin = 0, xmax = 0, ymin = 0, ymax = 0;
    int shape = 0, distr = 0;  // ps_shape_*, ps_distr_*
    std::vector<Particle> particles;  // GameMaker 2023.2+: particles belong to their emitter
};

struct ParticleSystem {
    bool live = true;
    int asset = -1;  // the particle system asset it was made from
    double depth = 0, x = 0, y = 0;
    // Systems from assets: drawn relative to their origin, turned and scaled (room editor elements).
    double originX = 0, originY = 0, angle = 0, xscale = 1, yscale = 1;
    int32_t layer = -1, element = -1;  // the layer it's on, as an element of it; otherwise drawn at `depth`
    bool persistent = true;   // false: destroyed when the room ends (room editor elements)
    bool autoUpdate = true, autoDraw = true, oldToNew = true;
    bool globalSpace = false;  // particles stay where they were emitted when the system moves
    uint32_t color = 0xFFFFFF;
    double alpha = 1;
    std::vector<ParticleEmitter> emitters;
    std::vector<Particle> particles;  // before 2023.2 all of a system's particles share one list
    bool empty() const {
        if (!particles.empty()) return false;
        for (auto& e : emitters)
            if (!e.particles.empty()) return false;
        return true;
    }
};

struct ParticleStore {
    explicit ParticleStore(Runner& rt);
    Runner& rt;
    std::vector<ParticleType> types;
    std::vector<ParticleSystem> systems;
    bool emitterLists = false;  // GameMaker 2023.2+ (PSEM chunk)
    std::vector<int> assetTypes;  // the particle type made for each PSEM emitter

    ParticleType* type(int id) {
        return id >= 0 && static_cast<size_t>(id) < types.size() && types[id].live ? &types[id] : nullptr;
    }
    ParticleSystem* system(int id) {
        return id >= 0 && static_cast<size_t>(id) < systems.size() && systems[id].live ? &systems[id] : nullptr;
    }
    ParticleEmitter* emitter(int sys, int em) {
        ParticleSystem* s = system(sys);
        if (!s || em < 0 || static_cast<size_t>(em) >= s->emitters.size() || !s->emitters[em].created) return nullptr;
        return &s->emitters[em];
    }
    int createEmitter(int sys);
    // part_particles_create(_color): into the first enabled emitter (2023.2+) or the system's list.
    void create(int sys, double x, double y, int type, int number, bool colored = false, uint32_t color = 0);
    void burst(int sys, int em, int type, double number);
    // A new system from a particle system asset (PSYS); -1 if there is no such asset.
    int instantiate(int asset);
    void describe(int asset, ParticleSystem& s) const;  // its settings and emitters, nothing emitted yet
    std::vector<ParticleEmitter> addedEmitters;         // of assets made by particle_add
    void destroy(int sys) {
        if (ParticleSystem* s = system(sys)) *s = ParticleSystem(), s->live = false;
    }
    void updateSystem(int sys);
    void update();
    // `world` (row-vector 4x4) places the system's space, as a sequence track does; color and
    // alpha multiply the system's own.
    void draw(int sys, const float* world = nullptr, uint32_t color = 0xFFFFFF, double alpha = 1);
    void clearAll() {
        for (auto& s : systems) {
            s.particles.clear();
            for (auto& e : s.emitters) e.particles.clear();
        }
    }
    // Room end: room editor systems go, the rest lose their particles.
    void roomEnd() {
        for (auto& s : systems)
            if (s.live && !s.persistent) s = ParticleSystem(), s.live = false;
            else s.layer = s.element = -1;  // the next room draws it at its depth
        clearAll();
    }

private:
    // A new particle's place (and direction) in the system, or in the room in global space.
    void place(const ParticleSystem& s, double& x, double& y, double& turn) const;
    std::vector<Particle>& listFor(ParticleSystem& s, int em);
    void emit(int sys, int em, double x, double y, int type, int number, bool colored = false, uint32_t color = 0,
              double turn = 0);
    void burstRegion(int sys, int em, double x, double y, double w, double h, int shape, int distr, int type,
                     double number);
    void handle(int sys, int em);

public:
    double random(double range);  // [0, range), the particle system's own generator

private:
    double myRandom(double minv, double maxv, int distr);
    void computeColor(Particle& p);
};

// ---- time sources (GameMaker 2022+: time_source_*, call_later), a tree as in YoYo's runner.
// Ids 0 (time_source_global) and 1 (time_source_game) are built in; 2 is the hidden parent of
// call_later sources.

struct TimeSource {
    enum Type { Basic, Stateful, Configurable, SelfDestructing };
    enum State { Initial, Active, Paused, Stopped };
    int32_t id = 0, parent = -1;
    Type type = Basic;
    State state = Active;
    int units = 0;           // 0 seconds (period in microseconds), 1 frames
    int64_t period = 1, t = 0, dt = 0;
    int64_t repsRequested = 1, repsCompleted = 0, repsRemaining = 1;  // -1 repeats forever
    int expiryType = 1;      // 0 nearest, 1 after
    Value callback;
    std::vector<Value> args;
    bool locked = false, marked = false;
    std::vector<int32_t> children;
    bool configurable() const { return type == Configurable || type == SelfDestructing; }
    bool stateful() const { return type == Stateful || type == Configurable; }
    bool finished() const { return repsRemaining == 0; }
};

struct TimeSourceStore {
    explicit TimeSourceStore(Runner& rt);
    Runner& rt;
    std::map<int32_t, TimeSource> all;
    int32_t nextId = 3;

    TimeSource* get(int32_t id) {
        auto it = all.find(id);
        return it == all.end() ? nullptr : &it->second;
    }
    // Once per step, after timelines (YoYo's HandleTimeSources); frameMicros is the step's delta_time.
    void update(int64_t frameMicros);
    int32_t add(int32_t parent, TimeSource::Type type, double period, int units, const Value& callback,
                std::vector<Value> args, int64_t reps, int expiryType);
    void configure(TimeSource& ts, double period, int units, const Value& callback, std::vector<Value> args,
                   int64_t reps, int expiryType);
    void destroy(int32_t id);  // the source and its subtree
    void start(TimeSource& ts);
    void stop(TimeSource& ts);
    void pause(TimeSource& ts, bool pause);
    void reset(TimeSource& ts);
    void propagate(TimeSource& ts, TimeSource::State state);
    bool hasLockedSource(const TimeSource& ts);
    void markTree(TimeSource& ts);

private:
    void tick(TimeSource& ts, int64_t dt);
    void tickChildren(TimeSource& ts);
    void check(TimeSource& ts);
    void checkChildren(TimeSource& ts);
};

}  // namespace gm
