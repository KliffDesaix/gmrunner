#include "Runner.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <map>
#include <unordered_map>
#include <unordered_set>

#include "Audio.h"
#include "Builtins.h"
#include "Graphics.h"
#include "Physics.h"
#include "Sequences.h"
#include "Stores.h"
#include "UILayers.h"

namespace gm {

static uint64_t eventKey(uint32_t type, uint32_t subtype) { return (static_cast<uint64_t>(type) << 32) | subtype; }

// GameMaker's motion maths, in single precision like the variables; results within 0.0001 of a
// whole number snap to it. Matching this keeps long movements landing exactly where they do in
// GameMaker.
static float snapWhole(float v) { return std::fabs(v - std::round(v)) < 0.0001f ? std::round(v) : v; }

void Instance::setHVSpeed(double h, double v) {
    hspeed = static_cast<float>(h);
    vspeed = static_cast<float>(v);
    if (hspeed == 0) {
        if (vspeed > 0) direction = 270;
        else if (vspeed < 0) direction = 90;
        else if (gInstanceRefs && !gTypedRefs) direction = 0;  // GameMaker 2022
    } else {
        float dd = std::atan2(vspeed, hspeed) * 180.0f / static_cast<float>(M_PI);
        direction = dd <= 0 ? -dd : 360.0f - dd;
    }
    direction = std::fmod(snapWhole(direction), 360.0f);
    speed = snapWhole(std::sqrt(std::fma(hspeed, hspeed, vspeed * vspeed)));
}

void Instance::setSpeedDir(double s, double d) {
    speed = static_cast<float>(s);
    direction = std::fmod(static_cast<float>(d), 360.0f);
    if (direction < 0) direction += 360;
    hspeed = snapWhole(speed * dirCos(direction));
    vspeed = snapWhole(-speed * dirSin(direction));
}

void Instance::addSpeed(double dir, double amount) {
    float d = static_cast<float>(dir), a = static_cast<float>(amount);
    float h = a * dirCos(d), v = a * dirSin(d);
    setHVSpeed(hspeed + h, vspeed - v);
}

static int32_t traceId() {
    static int32_t id = [] {
        const char* e = getenv("GMR_TRACE_ID");
        return e ? atoi(e) : -1;
    }();
    return id;
}

Runner::Runner(DataWin& d, Platform& p, std::string gd, std::string sd)
    : dw(d), platform(p), vm(*this), gameDir(std::move(gd)), saveDir(std::move(sd)), rng(static_cast<int32_t>(std::random_device{}())) {
    displayName = std::string(dw.gen.displayName);
    if (displayName == "${project_name}") displayName = std::string(dw.gen.name);  // left for the runner to fill in
    // Writing to an array another variable shares: GameMaker before 2.3 copies it; 2.3+ copies only
    // with "enable copy on write" set, and then only arrays made in another function (setowner).
    ArrayOwnership::mode = !dw.gen.gms23                               ? ArrayCopy::WhenShared
                           : (dw.options.flags & OPT_COPY_ON_WRITE) != 0 ? ArrayCopy::OtherOwner
                                                                       : ArrayCopy::Never;
    ArrayOwnership::current = 0;
    byObject.resize(dw.objects.size());
    family.resize(dw.objects.size());
    for (size_t o = 0; o < dw.objects.size(); o++) {
        int32_t cur = static_cast<int32_t>(o);
        int guard = 0;
        while (cur >= 0 && static_cast<size_t>(cur) < dw.objects.size() && guard++ < 64) {
            family[cur].push_back(static_cast<int32_t>(o));
            cur = dw.objects[cur].parent;
        }
    }
    globalSelf.id = -1;
    globalSelf.object = -1;
    buildEventTables();
    buildCollisionPairs();
}

Runner::~Runner() {
    physics.reset();  // before the instances its bodies belong to
    for (auto& [r, s] : savedRooms) s.physics.reset();
    for (Instance* i : instances) delete i;
    for (auto& [r, s] : savedRooms)
        for (Instance* i : s.instances) delete i;
    for (auto& [id, i] : detached) delete i;
}

void Runner::log(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

void Runner::report(DiagKind kind, const std::string& msg) {
    std::string roomName = room >= 0 && static_cast<size_t>(room) < dw.rooms.size() ? std::string(dw.rooms[room].name) : "?";
    if (kind == DiagKind::Error || kind == DiagKind::Compile)
        fprintf(stderr, "%s %s\n", kind == DiagKind::Compile ? "[vm]" : "[gml]", msg.c_str());
    else
        fprintf(stderr, "[gml] %s (step %llu, room %s)\n", msg.c_str(), static_cast<unsigned long long>(stepCount),
                roomName.c_str());
    if (!collectDiagnostics) return;
    DiagEntry& e = diagnostics[msg];
    if (e.count++ == 0) {
        e.kind = kind;
        e.phase = diagPhase;
    }
    if (std::find(e.rooms.begin(), e.rooms.end(), roomName) == e.rooms.end()) e.rooms.push_back(roomName);
}

double Runner::currentTimeMs() const {
    if (fixedClock) return clockMs_ += 0.001;
    return (platform.now() - startTime_) * 1000.0;
}

// ---------------------------------------------------------------------------------------------
// Event tables

void Runner::buildEventTables() {
    events.assign(dw.objects.size(), ObjectEvents());
    std::vector<int> state(dw.objects.size(), 0);  // 0 = todo, 1 = in progress, 2 = done
    std::function<void(int32_t)> resolve = [&](int32_t o) {
        if (state[o] == 2) return;
        if (state[o] == 1) {
            log("warning: parent cycle at object %d", o);
            return;
        }
        state[o] = 1;
        ObjectEvents& ev = events[o];
        int32_t parent = dw.objects[o].parent;
        if (parent >= 0 && static_cast<size_t>(parent) < dw.objects.size()) {
            resolve(parent);
            ev.handlers = events[parent].handlers;
        }
        // An event the object defines overrides its parent's even when it has no code (an empty
        // child event, or an empty Draw that turns off the default drawing).
        for (uint32_t t = 0; t < EV_COUNT; t++)
            for (auto& h : dw.objects[o].events[t])
                ev.handlers[eventKey(t, h.subtype)] = {!h.code.empty() && h.code[0] >= 0 ? h.code[0] : -1, o};
        state[o] = 2;
    };
    for (size_t o = 0; o < dw.objects.size(); o++) resolve(static_cast<int32_t>(o));

    for (auto& ev : events) {
        ev.hasDraw = ev.handlers.count(eventKey(EV_DRAW, DRAW_NORMAL)) != 0;
        for (auto& [key, h] : ev.handlers) ev.hasMouse |= (key >> 32) == EV_MOUSE;
    }
}

const Handler* Runner::findHandler(int32_t object, uint32_t type, uint32_t subtype) const {
    if (object < 0 || static_cast<size_t>(object) >= events.size()) return nullptr;
    auto& h = events[object].handlers;
    auto it = h.find(eventKey(type, subtype));
    return it == h.end() ? nullptr : &it->second;
}

// A collision event is matched up the other object's parent chain as well (YoYo's
// PerformEvent): colliding with a child of the object the event names runs that event, whether
// the collision was found by the runner or sent with event_perform.
const Handler* Runner::findEvent(int32_t object, uint32_t type, uint32_t& subtype) const {
    if (type != EV_COLLISION) return findHandler(object, type, subtype);
    int depth = 0;
    for (int64_t c = subtype; c >= 0 && static_cast<size_t>(c) < dw.objects.size() && depth < 64; depth++) {
        if (const Handler* h = findHandler(object, type, static_cast<uint32_t>(c))) {
            subtype = static_cast<uint32_t>(c);
            return h;
        }
        c = dw.objects[c].parent;
    }
    return nullptr;
}

bool Runner::runHandler(Instance* inst, const Handler& h, uint32_t type, uint32_t subtype, Instance* other) {
    if (dw.gen.since2022 && !runAnyway && leavingRoom() && type != EV_CLEANUP &&
        !(type == EV_OTHER && (subtype == OTHER_ROOM_END || subtype == OTHER_GAME_END)))
        return true;
    EventCtx saved = ctx;
    ctx = {h.owner, static_cast<int32_t>(type), static_cast<int32_t>(subtype)};
    if (h.code >= 0) vm.run(h.code, inst, other ? other : inst);
    ctx = saved;
    return true;
}

bool Runner::performEvent(Instance* inst, uint32_t type, uint32_t subtype, Instance* other) {
    const Handler* h = findEvent(inst->object, type, subtype);
    if (!h) return false;
    Handler copy = *h;
    return runHandler(inst, copy, type, subtype, other);
}

bool Runner::performEventAs(Instance* inst, int32_t object, uint32_t type, uint32_t subtype, Instance* other) {
    const Handler* h = findEvent(object, type, subtype);
    if (!h) return false;
    Handler copy = *h;
    return runHandler(inst, copy, type, subtype, other ? other : inst);
}

bool Runner::eventInherited(Instance* self, Instance* other) {
    if (ctx.object < 0 || ctx.type < 0) return false;
    int32_t parent = dw.objects[ctx.object].parent;
    if (parent < 0) return false;
    uint32_t subtype = static_cast<uint32_t>(ctx.subtype);
    const Handler* h = findEvent(parent, static_cast<uint32_t>(ctx.type), subtype);
    if (!h) return false;
    Handler copy = *h;
    return runHandler(self, copy, static_cast<uint32_t>(ctx.type), subtype, other);
}

// ---------------------------------------------------------------------------------------------
// Instances

Instance* Runner::createInstance(double x, double y, int32_t object, int32_t id, bool runCreate) {
    if (object < 0 || static_cast<size_t>(object) >= dw.objects.size()) {
        log("instance_create: bad object %d", object);
        return nullptr;
    }
    const GameObject& o = dw.objects[object];
    Instance* inst = new Instance();
    inst->id = id >= 0 ? id : nextInstanceId++;
    if (id >= nextInstanceId) nextInstanceId = id + 1;
    inst->object = object;
    inst->x = inst->xstart = inst->xprevious = x;
    inst->y = inst->ystart = inst->yprevious = y;
    inst->sprite = o.sprite;
    inst->mask = o.mask;
    inst->visible = o.visible;
    inst->solid = o.solid;
    inst->persistent = o.persistent;
    if (dw.gen.before2024) inst->pathScale = 0;  // until path_start
    inst->depth = inst->listDepth = o.depth;
    inst->createOrder = createCounter++;
    inst->withOrder = withCounter++;
    inst->createdStep = stepCount;
    instances.push_back(inst);
    byId[inst->id] = inst;
    byObject[object].push_back(inst);
    if (inst->id == traceId())
        log("[trace] create %d (%.*s) step %llu in %s", inst->id, int(o.name.size()), o.name.data(),
            (unsigned long long)stepCount, vm.currentCodeName().c_str());
    if (physics && id < 0) physics->buildBody(inst);  // (loadRoom does it for the room's own, once they're set up)
    if (runCreate) {
        if (dw.gen.gms2) performEvent(inst, EV_PRECREATE, 0);
        if (!inst->destroyed) performEvent(inst, EV_CREATE, 0);
    }
    return inst;
}

void Runner::destroyInstance(Instance* inst, bool runEvent) {
    if (!inst || inst->destroyed || inst == &globalSelf) return;
    if (inst->id == traceId())
        log("[trace] destroy %d step %llu in %s", inst->id, (unsigned long long)stepCount, vm.currentCodeName().c_str());
    inst->destroyed = true;
    if (runEvent) performEvent(inst, EV_DESTROY, 0);
    performEvent(inst, EV_CLEANUP, 0);
    // Off its layer at once; its `layer` variable stays.
    int32_t layer = inst->layer;
    removeInstanceFromLayer(inst);
    inst->layer = layer;
}

Instance* Runner::findById(int32_t id) {
    auto it = byId.find(id);
    if (it == byId.end() || !live(it->second)) return nullptr;
    return it->second;
}

Instance* Runner::findForAccess(int32_t id) {
    auto it = byId.find(id);
    return it == byId.end() ? nullptr : it->second;
}

Instance* Runner::firstOf(int32_t object) {
    Instance* found = nullptr;
    if (object < 0) {
        for (Instance* i : instances)
            if (live(i)) return i;
        return nullptr;
    }
    if (static_cast<size_t>(object) >= family.size()) return nullptr;
    // GameMaker returns the earliest-created instance among the object and its children.
    for (int32_t o : family[object])
        for (Instance* i : byObject[o])
            if (live(i) && (!found || i->createOrder < found->createOrder)) {
                found = i;
                break;
            }
    return found;
}

Instance* Runner::firstOfIncludingInactive(int32_t object) {
    if (Instance* i = firstOf(object)) return i;
    if (object < 0 || static_cast<size_t>(object) >= family.size()) return nullptr;
    Instance* found = nullptr;
    for (int32_t o : family[object])
        for (Instance* i : byObject[o])
            if (!i->destroyed && (!found || i->createOrder < found->createOrder)) found = i;
    return found;
}

void Runner::collectTargets(int32_t target, Instance* self, Instance* other, std::vector<Instance*>& out) {
    switch (target) {
        case INST_SELF:
            if (self) out.push_back(self);
            return;
        case INST_OTHER:
            if (other) out.push_back(other);
            return;
        case INST_ALL:
            for (Instance* i : listOfAll())
                if (live(i)) out.push_back(i);
            return;
        case INST_GLOBAL:
            out.push_back(&globalSelf);
            return;
        default:
            break;
    }
    if (target >= 100000) {
        if (Instance* i = findById(target)) out.push_back(i);
        return;
    }
    if (target >= 0 && static_cast<size_t>(target) < dw.objects.size()) {
        forEachInstanceOf(target, [&](Instance* i) { out.push_back(i); });
        if (family[target].size() > 1)
            std::sort(out.begin(), out.end(), [](Instance* a, Instance* b) { return a->createOrder < b->createOrder; });
    }
}

// GameMaker's native runners visit an object's instances (or all) from the youngest to the oldest, children
// included (its HTML5 runner goes the other way). It shows when the block leaves state behind for
// the next instance, such as a blend mode. From 2022 on (at least) two instances are visited the other way round.
void Runner::collectWithTargets(int32_t target, Instance* self, Instance* other, std::vector<Instance*>& out) {
    collectTargets(target, self, other, out);
    if (!dw.gen.gms2 || out.size() < 2 || (target < 0 && target != INST_ALL)) return;
    if (dw.gen.since2022) {
        // While a room's instances get their Create events, those still waiting aren't visited in 2024.
        if (!dw.gen.before2024) out.erase(std::remove_if(out.begin(), out.end(), [](Instance* i) { return i->waiting; }), out.end());
        if (out.size() != 2) std::reverse(out.begin(), out.end());
        return;
    }
    auto younger = [](Instance* a, Instance* b) { return a->withOrder > b->withOrder; };
    std::reverse(out.begin(), out.end());
    if (!std::is_sorted(out.begin(), out.end(), younger)) std::sort(out.begin(), out.end(), younger);
}

// Persistent instances carried into another room come after the ones created there: highest depth
// first, then youngest.
void Runner::reorderCarried(std::vector<Instance*> carried) {
    std::sort(carried.begin(), carried.end(), [](Instance* a, Instance* b) {
        return a->depth != b->depth ? a->depth < b->depth : a->createOrder < b->createOrder;
    });
    for (Instance* i : carried) i->withOrder = withCounter++;
}

// GameMaker 2022 keeps the list of all instances sorted by the depth they started with; 2024 in the order
// they came, and turns those carried to another room around (Runner::leaveRoom).
std::vector<Instance*> Runner::listOfAll() const {
    std::vector<Instance*> all = instances;
    auto before = [](Instance* a, Instance* b) {
        return a->listDepth != b->listDepth ? a->listDepth < b->listDepth : a->createOrder < b->createOrder;
    };
    if (dw.gen.before2024 && !std::is_sorted(all.begin(), all.end(), before)) std::sort(all.begin(), all.end(), before);
    return all;
}

void Runner::moveToEnd(const std::vector<Instance*>& some) {
    std::set<int32_t> objects;
    for (Instance* i : some) {
        i->createOrder = createCounter++;
        objects.insert(i->object);
    }
    for (int32_t o : objects)
        std::stable_sort(byObject[o].begin(), byObject[o].end(), [](Instance* a, Instance* b) { return a->createOrder < b->createOrder; });
}

bool Runner::objectIs(int32_t object, int32_t ancestor) const {
    int guard = 0;
    while (object >= 0 && static_cast<size_t>(object) < dw.objects.size() && guard++ < 64) {
        if (object == ancestor) return true;
        object = dw.objects[object].parent;
    }
    return false;
}

int Runner::instanceCountOf(int32_t object) {
    int n = 0;
    forEachInstanceOf(object, [&](Instance*) { n++; });
    return n;
}

void Runner::setActive(Instance* inst, bool active) {
    if (inst->id == traceId() && inst->active != active)
        log("[trace] %s %d step %llu in %s", active ? "activate" : "deactivate", inst->id,
            (unsigned long long)stepCount, vm.currentCodeName().c_str());
    // Those of a hidden UI layer stay away until it is shown.
    if (active && inst->uiSpace)
        if (const Layer* L = layerById(inst->layer); L && !L->visible) return;
    if (inst->active && !active) inst->inactiveSince = stepCount, inst->inactivePhase = phase;
    if (!inst->active && active && dw.gen.since2022 && inst->inactivePhase < phase && !inst->uiSpace) {
        inst->toFront = true;
        settleLater(inst);
    }
    if (!inst->active && active && dw.gen.since2022 && inst->inactiveSince < stepCount && !inst->uiSpace) inst->backAgain = someBack = true;
    inst->active = active;
}

void Runner::placeAtDepth(Instance* inst, bool front) {
    inst->drawnAt = static_cast<int32_t>(std::max(-2147483000.0, std::min(2147483000.0, static_cast<double>(inst->depth))));
    if (front) inst->drawOrder = --frontOrder;
    if (!depthLayers.count(inst->drawnAt)) depthLayers[inst->drawnAt] = layerOrder++;
}

void Runner::settleLater(Instance* inst) {
    if (inst->toSettle) return;
    inst->toSettle = true;
    unsettled.push_back(inst->id);
}

void Runner::settleDepths() {
    phase++;
    if (unsettled.empty()) return;
    std::vector<int32_t> ids;
    ids.swap(unsettled);
    for (int32_t id : ids) {
        auto it = byId.find(id);
        if (it == byId.end()) continue;
        Instance* i = it->second;
        const bool front = i->toFront;
        i->toSettle = i->toFront = false;
        if (i->destroyed) continue;
        if (i->layerElement < 0) {
            if (front || static_cast<int64_t>(i->depth) != i->drawnAt) placeAtDepth(i);
            continue;
        }
        Layer* L = layerById(i->layer);
        if (!L || static_cast<int64_t>(i->depth) != static_cast<int64_t>(L->depth)) {
            removeInstanceFromLayer(i);
            placeAtDepth(i);
        } else if (front) {
            auto at = std::find(L->elements.begin(), L->elements.end(), i->layerElement);
            if (at != L->elements.end()) std::rotate(L->elements.begin(), at, at + 1);
        }
    }
}

// Instances in the order GameMaker dispatches events: object by object (ascending object
// index), and by creation within an object. Games depend on it, e.g. a level
// controller clears global.levelcontrol in its Room End after the player's Room End used it.
std::vector<Instance*> Runner::snapshot() {
    std::vector<Instance*> out;
    out.reserve(instances.size());
    for (Instance* i : instances)
        if (live(i)) out.push_back(i);
    std::stable_sort(out.begin(), out.end(), [](Instance* a, Instance* b) {
        return a->object != b->object ? a->object < b->object : a->createOrder < b->createOrder;
    });
    return out;
}

// Whether a method bound to the instance is held by anything besides the instance's own variables
// (which would otherwise keep it alive for ever: `f = method(self, ...)` in Create is a cycle).
static bool boundElsewhere(const Instance* inst) {
    if (!inst->methodToken) return false;
    long bound = inst->methodToken.use_count() - 1;
    if (bound <= 0) return false;
    std::unordered_map<const GMMethod*, int32_t> own;  // method -> references found
    std::unordered_set<const void*> seen;
    int budget = 4096;  // the variables may lead to structures shared with the whole game
    std::function<void(const Value&, int)> visit = [&](const Value& v, int depth) {
        if (budget <= 0) return;
        budget--;
        if (const GMMethod* m = v.method()) {
            if (m->bound == inst->methodToken) own[m]++;
        } else if (!depth) {
            return;
        } else if (const GMArray* a = v.arr()) {
            if (seen.insert(a).second)
                for (auto& row : a->rows)
                    for (auto& e : row) visit(e, depth - 1);
        } else if (const GMObject* o = v.obj()) {
            if (o->inst && seen.insert(o).second)
                o->inst->vars.forEach([&](int32_t, const Value& e) { visit(e, depth - 1); });
        }
    };
    auto elsewhere = [&] {
        if (static_cast<long>(own.size()) < bound) return true;
        for (auto& [m, refs] : own)
            if (m->rc > refs) return true;
        return false;
    };
    for (int depth : {0, 16}) {  // usually its methods are all plain variables
        own.clear();
        inst->vars.forEach([&](int32_t, const Value& v) { visit(v, depth); });
        if (!elsewhere()) return false;
    }
    return budget > 0;
}

Instance* Runner::findDetached(const Value& self) const {
    if (detached.empty() || !self.isNumeric()) return nullptr;
    auto it = detached.find(self.toInt());
    return it == detached.end() ? nullptr : it->second;
}

void Runner::sweepDetached() {
    std::vector<Instance*> gone;
    for (auto it = detached.begin(); it != detached.end();) {
        if (boundElsewhere(it->second)) {
            ++it;
            continue;
        }
        gone.push_back(it->second);
        it = detached.erase(it);
    }
    for (Instance* i : gone) delete i;
}

void Runner::freeInstance(Instance* inst) {
    if (inst->id == traceId()) log("[trace] free %d step %llu", inst->id, (unsigned long long)stepCount);
    removeInstanceFromLayer(inst);
    if (inst->physics) inst->physics->world->destroyBody(inst);
    auto& list = byObject[inst->object];
    list.erase(std::remove(list.begin(), list.end(), inst), list.end());
    auto it = byId.find(inst->id);
    if (it != byId.end() && it->second == inst) byId.erase(it);
    if (boundElsewhere(inst) && detached.emplace(inst->id, inst).second) return;
    delete inst;
}

void Runner::sweepDestroyed() {
    if (!detached.empty() && stepCount % 64 == 0) sweepDetached();
    if (someBack) {  // those activated again go to the end of the lists
        auto back = std::stable_partition(instances.begin(), instances.end(), [](Instance* i) { return !i->backAgain; });
        for (auto it = back; it != instances.end(); ++it) (*it)->backAgain = false;
        moveToEnd(std::vector<Instance*>(back, instances.end()));
        someBack = false;
    }
    bool any = false;
    for (Instance* i : instances)
        if (i->destroyed) {
            any = true;
            break;
        }
    if (!any) return;
    std::vector<Instance*> keep;
    keep.reserve(instances.size());
    for (Instance* i : instances) {
        if (i->destroyed) freeInstance(i);
        else keep.push_back(i);
    }
    instances.swap(keep);
}

// ---------------------------------------------------------------------------------------------
// Rooms

int32_t Runner::roomOrderIndex(int32_t r) const {
    auto& order = dw.gen.roomOrder;
    for (size_t i = 0; i < order.size(); i++)
        if (order[i] == r) return static_cast<int32_t>(i);
    return -1;
}

int32_t Runner::roomNext(int32_t r) const {
    int32_t i = roomOrderIndex(r);
    if (i < 0 || static_cast<size_t>(i + 1) >= dw.gen.roomOrder.size()) return -1;
    return dw.gen.roomOrder[i + 1];
}

int32_t Runner::roomPrevious(int32_t r) const {
    int32_t i = roomOrderIndex(r);
    if (i <= 0) return -1;
    return dw.gen.roomOrder[i - 1];
}

void Runner::runInstanceCreate(Instance* inst, int32_t creationCode, int32_t preCreateCode) {
    if (dw.gen.gms2) {
        // GMS2 (as YoYo's runner, StartRoom): Pre-Create event (object variable definitions),
        // the instance's pre-create code (its variable overrides), Create, then creation code.
        performEvent(inst, EV_PRECREATE, 0);
        if (preCreateCode >= 0 && !inst->destroyed) vm.run(preCreateCode, inst, inst);
        if (!inst->destroyed) performEvent(inst, EV_CREATE, 0);
        if (creationCode >= 0 && !inst->destroyed) vm.run(creationCode, inst, inst);
        return;
    }
    if (dw.options.flags & OPT_CREATE_BEFORE_CODE) {
        performEvent(inst, EV_CREATE, 0);
        if (creationCode >= 0 && !inst->destroyed) vm.run(creationCode, inst, inst);
    } else {
        if (creationCode >= 0) vm.run(creationCode, inst, inst);
        if (!inst->destroyed) performEvent(inst, EV_CREATE, 0);
    }
}

// Room Start and Room End: those on UI layers in the order they were made.
std::vector<Instance*> Runner::roomEventOrder() {
    std::vector<Instance*> all;
    if (dw.gen.since2022) collectTargets(INST_ALL, nullptr, nullptr, all);  // not object by object
    else all = snapshot();
    auto ui = std::stable_partition(all.begin(), all.end(), [](Instance* i) { return !i->uiSpace; });
    std::stable_sort(ui, all.end(), [](Instance* a, Instance* b) { return a->createOrder < b->createOrder; });
    return all;
}

void Runner::leaveRoom(bool restarting) {
    settleDepths();
    for (Instance* i : roomEventOrder()) performEvent(i, EV_OTHER, OTHER_ROOM_END);
    if (restarting && dw.gen.since2022) {  // the whole game ends
        for (Instance* i : roomEventOrder()) performEvent(i, EV_OTHER, OTHER_GAME_END);
        for (Instance* i : roomEventOrder())
            if (!i->uiSpace) performEvent(i, EV_CLEANUP, 0);
    } else if (dw.gen.gms2 && !roomPersistent)
        for (Instance* i : dw.gen.since2022 ? roomEventOrder() : snapshot())
            if (!i->persistent && !i->uiSpace) performEvent(i, EV_CLEANUP, 0);
    if (ui) ui->leaveRoom();
    settleDepths();
    for (const Layer& L : layers)
        for (size_t at = 0; at < L.elements.size(); at++)
            if (const LayerElement* e = elementById(L.elements[at]); e && e->type == ElementType::Instance)
                if (Instance* i = findForAccess(e->instance)) i->drawOrder = static_cast<int64_t>(at);
    std::vector<Instance*> keep, saved;
    for (Instance* i : instances) {
        if (i->uiSpace && !i->destroyed) {  // UI layers go from room to room as they are
            keep.push_back(i);
            continue;
        }
        if (i->persistent && !i->destroyed) {
            // Carried to the next room: remember the layer by name (GameMaker rejoins it there).
            Layer* L = layerById(i->layer);
            i->persistLayer = L && !L->dynamic ? L->name : std::string();
            removeInstanceFromLayer(i);
            if (i->physics) i->physics->world->destroyBody(i);
            keep.push_back(i);
            continue;
        }
        if (roomPersistent && !i->destroyed) saved.push_back(i);
        else freeInstance(i);
    }
    if (roomPersistent) {
        SavedRoom& s = savedRooms[room];
        for (Instance* i : saved) {
            auto& list = byObject[i->object];
            list.erase(std::remove(list.begin(), list.end(), i), list.end());
            byId.erase(i->id);
        }
        s.instances = std::move(saved);
        s.tiles = tiles;
        s.layers = layers;
        s.layerElements = layerElements;
        s.depthLayers = depthLayers;
        s.roomCameras = std::move(roomCameras);
        s.views = views;
        s.backgrounds = backgrounds;
        s.physics = physics;
    }
    depthLayers.clear();
    physics.reset();
    if (!roomPersistent)
        for (int32_t c : roomCameras)
            if (c >= 0 && static_cast<size_t>(c) < cameras.size()) cameras[c].live = false;
    roomCameras.clear();
    instances.swap(keep);
    if (!dw.gen.since2022) reorderCarried(instances);
    else if (!dw.gen.before2024) {
        auto room = std::stable_partition(instances.begin(), instances.end(), [](Instance* i) { return i->uiSpace != 0; });
        std::reverse(room, instances.end());
    }
    if (particles) particles->roomEnd();
    if (sequences) sequences->roomEnd(roomPersistent);
}

int32_t Runner::createCamera(const Camera& c) {
    cameras.push_back(c);
    cameras.back().live = true;
    return static_cast<int32_t>(cameras.size() - 1);
}

void Runner::loadRoom(int32_t r, bool first) {
    if (r < 0 || static_cast<size_t>(r) >= dw.rooms.size()) {
        log("room_goto: invalid room %d", r);
        return;
    }
    const Room& rm = dw.rooms[r];
    // Persistent instances carried over rejoin the layer with the same name, if this room has one.
    // They keep their order, but from 2022 on they are drawn before the room's own.
    auto joinLayers = [&] {
        std::vector<Instance*> some;
        for (Instance* i : instances)
            if (i->persistent && i->layerElement < 0 && !i->uiSpace) some.push_back(i);
        if (dw.gen.since2022)
            std::stable_sort(some.begin(), some.end(), [](Instance* a, Instance* b) { return a->drawOrder > b->drawOrder; });
        for (Instance* i : some) {
            Layer* L = i->persistLayer.empty() ? nullptr : layerByName(i->persistLayer);
            if (L) addInstanceToLayer(i, *L);
            else if (dw.gen.since2022) placeAtDepth(i);
        }
    };
    room = r;
    roomWidth = rm.width;
    roomHeight = rm.height;
    roomSpeed = dw.gen.gms2 ? gameSpeed : (rm.speed ? rm.speed : 30);
    roomPersistent = rm.persistent;
    roomCaption = std::string(rm.caption);
    bgColor = rm.bgColor & 0xFFFFFF;
    bgShowColor = rm.drawBgColor;
    viewsEnabled = (rm.flags & 1) != 0;
    if (debugTrace) log("[room] -> %.*s", int(rm.name.size()), rm.name.data());

    // From 2022 on the objects' lists then start with this room's instances, before those carried here.
    std::vector<Instance*> carried;
    if (dw.gen.since2022) {
        for (Instance* i : listOfAll())
            if (!i->uiSpace) carried.push_back(i);
        if (!dw.gen.before2024) std::reverse(carried.begin(), carried.end());
        for (Instance* i : carried) i->listDepth = i->depth;
    }

    auto saved = savedRooms.find(r);
    if (saved != savedRooms.end()) {
        for (Instance* i : saved->second.instances) {
            i->withOrder = withCounter++;
            instances.push_back(i);
            byId[i->id] = i;
            byObject[i->object].push_back(i);
        }
        moveToEnd(carried);
        tiles = saved->second.tiles;
        layers = saved->second.layers;
        layerElements = saved->second.layerElements;
        depthLayers = saved->second.depthLayers;
        joinLayers();
        roomCameras = saved->second.roomCameras;
        views = saved->second.views;
        backgrounds = saved->second.backgrounds;
        physics = saved->second.physics;
        savedRooms.erase(saved);
        if (ui) ui->enterRoom();
        if (gfx) gfx->onRoomStart();
        if (physics)
            for (Instance* i : instances) physics->buildBody(i);  // the ones carried here
        for (Instance* i : roomEventOrder()) performEvent(i, EV_OTHER, OTHER_ROOM_START);
        prefetchRoomTextures();
        return;
    }

    for (size_t i = 0; i < views.size(); i++) {
        View v;
        if (i < rm.views.size()) {
            auto& s = rm.views[i];
            v.visible = s.enabled;
            v.xview = s.viewX;
            v.yview = s.viewY;
            v.wview = s.viewW;
            v.hview = s.viewH;
            v.xport = s.portX;
            v.yport = s.portY;
            v.wport = s.portW;
            v.hport = s.portH;
            v.hborder = s.borderX;
            v.vborder = s.borderY;
            v.hspeed = s.speedX;
            v.vspeed = s.speedY;
            v.object = s.follow;
        }
        views[i] = v;
    }
    if (dw.gen.gms2) {
        if (defaultCamera < 0) defaultCamera = createCamera(Camera());
        // GMS2 rooms give every view its own camera, initialised from the view rect.
        for (size_t i = 0; i < views.size(); i++) {
            View& v = views[i];
            Camera c;
            c.x = v.xview;
            c.y = v.yview;
            c.w = v.wview;
            c.h = v.hview;
            c.hborder = v.hborder;
            c.vborder = v.vborder;
            c.hspeed = v.hspeed;
            c.vspeed = v.vspeed;
            c.object = v.object;
            auto set = roomCameraSet.find(r);
            if (set != roomCameraSet.end() && set->second[i] >= 0 &&
                static_cast<size_t>(set->second[i]) < cameras.size() && cameras[set->second[i]].live)
                c = cameras[set->second[i]];  // room_set_camera: the room gets a copy of that camera
            v.camera = createCamera(c);
            roomCameras.push_back(v.camera);
        }
        // Without views enabled, view 0 still renders the whole room through its camera.
        if (!viewsEnabled) {
            Camera& c0 = cameras[views[0].camera];
            c0.x = c0.y = 0;
            c0.w = rm.width;
            c0.h = rm.height;
        }
        Camera& def = cameras[defaultCamera];  // YoYo's UpdateDefaultCamera: the whole room
        def.x = def.y = 0;
        def.w = rm.width;
        def.h = rm.height;
        def.angle = 0;
    }
    for (size_t i = 0; i < backgrounds.size(); i++) {
        RoomBackgroundState b;
        if (i < rm.backgrounds.size()) {
            auto& s = rm.backgrounds[i];
            b.visible = s.enabled;
            b.foreground = s.foreground;
            b.index = s.bg;
            b.x = s.x;
            b.y = s.y;
            b.htiled = s.tileX;
            b.vtiled = s.tileY;
            b.hspeed = s.speedX;
            b.vspeed = s.speedY;
            b.stretch = s.stretch;
            b.alpha = s.alpha;
        }
        backgrounds[i] = b;
    }
    tiles.clear();
    for (auto& t : rm.tiles) {
        Tile tile;
        tile.id = static_cast<int32_t>(t.id);
        tile.background = t.bg;
        tile.x = t.x;
        tile.y = t.y;
        tile.left = static_cast<int32_t>(t.srcX);
        tile.top = static_cast<int32_t>(t.srcY);
        tile.width = static_cast<int32_t>(t.w);
        tile.height = static_cast<int32_t>(t.h);
        tile.depth = t.depth;
        tile.xscale = t.scaleX;
        tile.yscale = t.scaleY;
        tile.blend = t.color & 0xFFFFFF;
        tile.alpha = ((t.color >> 24) & 0xFF) / 255.0;
        tiles.push_back(tile);
        if (tile.id >= nextTileId) nextTileId = tile.id + 1;
    }
    layers.clear();
    layerElements.clear();
    std::unordered_map<uint32_t, const RoomLayer*> layerOfInstance;
    for (auto& L : rm.layers) {
        Layer rl;
        rl.id = static_cast<int32_t>(L.id);
        rl.name = std::string(L.name);
        rl.depth = L.depth;
        rl.visible = L.visible;
        rl.x = L.xOffset;
        rl.y = L.yOffset;
        rl.hspeed = L.hSpeed;
        rl.vspeed = L.vSpeed;
        rl.order = layerOrder++;
        rl.fx = roomLayerFx(*this, L);
        rl.fxEnabled = L.fxEnabled;
        layers.push_back(std::move(rl));
        Layer& lay = layers.back();
        // The layer's content becomes elements (instances are added once they exist).
        if (L.type == LayerType::Background) {
            LayerElement e;
            e.type = ElementType::Background;
            e.visible = L.bgVisible;
            e.foreground = L.bgForeground;
            e.sprite = L.bgSprite;
            e.htiled = L.bgHTiled;
            e.vtiled = L.bgVTiled;
            e.stretch = L.bgStretch;
            e.blend = L.bgColor & 0xFFFFFF;
            e.alpha = ((L.bgColor >> 24) & 0xFF) / 255.0;
            e.index = L.bgFirstFrame;
            e.bgPlayback = L.bgAnimSpeed;
            e.bgPlaybackType = L.bgAnimSpeedType;
            e.bgFromRoom = true;
            e.name = lay.name;
            addLayerElement(lay, std::move(e));
        } else if (L.type == LayerType::Tiles) {
            LayerElement e;
            e.type = ElementType::Tilemap;
            e.tileset = L.tileset;
            e.tilesX = L.tilesX;
            e.tilesY = L.tilesY;
            e.tiles = L.tiles;
            e.name = lay.name;
            addLayerElement(lay, std::move(e));
        }
        for (auto& sp : L.sprites) {
            LayerElement e;
            e.type = ElementType::Sprite;
            e.sprite = sp.sprite;
            e.x = sp.x;
            e.y = sp.y;
            e.xscale = sp.scaleX;
            e.yscale = sp.scaleY;
            e.angle = sp.rotation;
            e.blend = sp.color & 0xFFFFFF;
            e.alpha = ((sp.color >> 24) & 0xFF) / 255.0;
            e.index = sp.frameIndex;
            e.speed = sp.animSpeed;
            e.name = std::string(sp.name);
            addLayerElement(lay, std::move(e));
        }
        for (auto& sq : L.sequences) {  // as layer_sequence_create, with the asset's settings
            int32_t id = sequences->createElement(lay, sq.sprite, sq.x, sq.y);
            if (LayerElement* e = elementById(id)) {
                e->xscale = sq.scaleX;
                e->yscale = sq.scaleY;
                e->angle = sq.rotation;
                e->blend = sq.color & 0xFFFFFF;
                e->alpha = ((sq.color >> 24) & 0xFF) / 255.0;
                e->speed = sq.animSpeed;
                e->name = std::string(sq.name);
            }
            sequences->setElementStart(id, sq.frameIndex, sq.animSpeed);
        }
        for (auto& ps : L.particleSystems) {  // as part_system_create_layer with the element's settings
            if (!particles) break;
            int id = particles->instantiate(ps.system);
            if (ParticleSystem* sys = particles->system(id)) {
                sys->persistent = false;
                putParticlesOnLayer(id, lay);
                LayerElement* e = elementById(sys->element);
                e->name = std::string(ps.name);
                e->x = ps.x;
                e->y = ps.y;
                e->xscale = ps.scaleX;
                e->yscale = ps.scaleY;
                e->angle = ps.rotation;
                e->blend = ps.color & 0xFFFFFF;
                e->alpha = ((ps.color >> 24) & 0xFF) / 255.0;
            }
        }
        for (auto& tx : L.texts) {
            LayerElement e;
            e.type = ElementType::Text;
            e.name = std::string(tx.name);
            e.x = tx.x;
            e.y = tx.y;
            e.xscale = tx.scaleX;
            e.yscale = tx.scaleY;
            e.angle = tx.rotation;
            e.blend = tx.color & 0xFFFFFF;
            e.alpha = ((tx.color >> 24) & 0xFF) / 255.0;
            e.text = std::make_shared<TextElement>();
            e.text->text = std::string(tx.text);
            e.text->font = tx.font;
            e.text->originX = tx.originX;
            e.text->originY = tx.originY;
            e.text->halign = tx.align & 0xFF;
            e.text->valign = tx.align >> 8 & 0xFF;
            e.text->charSpacing = tx.charSpacing;
            e.text->lineSpacing = tx.lineSpacing;
            e.text->frameW = tx.frameW;
            e.text->frameH = tx.frameH;
            e.text->wrap = tx.wrap;
            addLayerElement(lay, std::move(e));
        }
        for (auto& t : L.legacyTiles) {
            Tile tile;
            tile.id = static_cast<int32_t>(t.id);
            tile.background = t.bg;
            tile.x = t.x;
            tile.y = t.y;
            tile.left = static_cast<int32_t>(t.srcX);
            tile.top = static_cast<int32_t>(t.srcY);
            tile.width = static_cast<int32_t>(t.w);
            tile.height = static_cast<int32_t>(t.h);
            tile.depth = L.depth;
            tile.layer = lay.id;
            tile.xscale = t.scaleX;
            tile.yscale = t.scaleY;
            tile.blend = t.color & 0xFFFFFF;
            tile.alpha = ((t.color >> 24) & 0xFF) / 255.0;
            tiles.push_back(tile);
        }
        for (uint32_t id : L.instanceIds) layerOfInstance[id] = &L;
        if (lay.id >= nextLayerId) nextLayerId = lay.id + 1;
    }
    if (ui) ui->enterRoom();
    if (gfx) gfx->onRoomStart();

    if (rm.physicsWorld) {
        physics = std::make_shared<PhysicsWorld>(*this, rm.physicsPixToMetres);
        physics->setGravity(rm.physicsGravityX, rm.physicsGravityY);
        for (Instance* i : instances) physics->buildBody(i);  // carried here from the room before
    }

    std::vector<UILayers::NewInstance> created;
    for (auto& ri : rm.instances) {
        if (ri.object < 0) continue;
        auto existing = byId.find(static_cast<int32_t>(ri.id));
        if (existing != byId.end() && !existing->second->destroyed) continue;  // persistent instance already here
        Instance* inst = createInstance(ri.x, ri.y, ri.object, static_cast<int32_t>(ri.id), false);
        if (!inst) continue;
        inst->imageXscale = ri.scaleX;
        inst->imageYscale = ri.scaleY;
        inst->imageAngle = ri.rotation;
        inst->imageBlend = ri.color & 0xFFFFFF;
        inst->imageAlpha = ((ri.color >> 24) & 0xFF) / 255.0;
        if (dw.gen.gms2) {
            inst->imageSpeed = ri.imageSpeed;
            inst->imageIndex = ri.imageIndex;
            auto lit = layerOfInstance.find(ri.id);
            if (lit != layerOfInstance.end()) {
                inst->depth = lit->second->depth;
                inst->layer = static_cast<int32_t>(lit->second->id);
            }
        }
        inst->listDepth = inst->depth;
        inst->waiting = true;
        if (physics) physics->buildBody(inst);
        created.push_back({inst, ri.creationCode, ri.preCreateCode});
    }
    moveToEnd(carried);
    // Room instances join their layers in each layer's own order.
    for (auto& L : rm.layers)
        if (Layer* lay = layerById(static_cast<int32_t>(L.id)))
            for (uint32_t id : L.instanceIds) {
                auto it = byId.find(static_cast<int32_t>(id));
                if (it != byId.end() && !it->second->destroyed && it->second->layerElement < 0)
                    addInstanceToLayer(it->second, *lay, false);
            }
    joinLayers();
    if (ui && !dw.uiLayers.empty()) ui->start(created);
    for (auto& [inst, cc, pc] : created) {
        inst->waiting = false;
        if (inst->destroyed) continue;
        // GMS2: once a Create event asks for another room, the remaining instances are still
        // created but skip Create and creation code (unless persistent). A title
        // room relies on this to stop reloading itself.
        bool roomChangeRequested = pendingRoom >= 0 || restartPending || gameRestartPending || gameEnded;
        if (dw.gen.gms2 && roomChangeRequested && !inst->uiSpace && !inst->persistent && !rm.persistent) continue;
        runAnyway = roomChangeRequested;
        runInstanceCreate(inst, cc, pc);
        runAnyway = false;
    }
    if (first)
        for (Instance* i : snapshot()) performEvent(i, EV_OTHER, OTHER_GAME_START);
    if (rm.creationCode >= 0) vm.run(rm.creationCode, &globalSelf, &globalSelf);
    for (Instance* i : roomEventOrder()) performEvent(i, EV_OTHER, OTHER_ROOM_START);
    prefetchRoomTextures();
    if (const char* g = getenv("GMR_TRACE_GLOBAL")) {
        Value* v = vm.findGlobal(vm.varIdForName(g));
        log("[trace] after room start: global.%s = %s", g, v ? v->repr().c_str() : "<none>");
    }
}

// The texture pages the room shows at its start (instances' sprites, tiles, backgrounds and layer
// elements), loaded together before its first frame rather than one by one as they're drawn.
void Runner::prefetchRoomTextures() {
    if (!gfx) return;
    std::vector<int> pages;
    auto addTpag = [&](int32_t t) {
        if (t >= 0 && static_cast<size_t>(t) < dw.tpag.size()) pages.push_back(dw.tpag[t].texture);
    };
    auto addSprite = [&](int32_t s) {
        if (s < 0 || static_cast<size_t>(s) >= dw.sprites.size() || dw.sprites[s].deleted) return;
        for (int32_t t : dw.sprites[s].frames) addTpag(t);
    };
    auto addBackground = [&](int32_t b) {
        if (b >= 0 && static_cast<size_t>(b) < dw.backgrounds.size()) addTpag(dw.backgrounds[b].tpag);
    };
    for (Instance* i : instances)
        if (!i->destroyed) addSprite(i->sprite);
    for (const Tile& t : tiles)  // GMS2's legacy tiles take a sprite (Graphics::drawTile)
        if (t.visible) dw.gen.gms2 ? addSprite(t.background) : addBackground(t.background);
    for (const RoomBackgroundState& b : backgrounds)
        if (b.visible) addBackground(b.index);
    for (const auto& [id, e] : layerElements) {
        if (e.type == ElementType::Background || e.type == ElementType::Sprite) addSprite(e.sprite);
        else if (e.type == ElementType::Tilemap) addBackground(e.tileset);
    }
    gfx->prefetchPages(std::move(pages));
}

// ---------------------------------------------------------------------------------------------
// Main loop

void Runner::prepare() {
    if (prepared_) return;
    prepared_ = true;
    registerAllBuiltins(*this);
    vm.init();
    initSequenceNames(*this);
}

bool Runner::printCompatibilityReport() {
    auto& g = dw.gen;
    printf("Game:       %s\n", displayName.c_str());
    printf("GameMaker:  %s, bytecode %u\n", dw.engineVersion().c_str(), g.bytecodeVersion);
    if (!dw.supported()) {
        printf("PROBLEM:    %s\n", dw.unsupportedReason().c_str());
        printf("Verdict:    cannot run\n");
        return false;
    }
    prepare();
    printf("Content:    %zu rooms, %zu objects, %zu scripts, %zu sprites, %zu sounds, %zu shaders\n",
           dw.rooms.size(), dw.objects.size(), dw.scripts.size(), dw.sprites.size(), dw.sounds.size(),
           dw.shaders.size());
    bool ok = true;
    if (dw.code.empty()) {
        printf("PROBLEM:    no bytecode - the game was compiled with YYC (native code) and can't run.\n");
        printf("Verdict:    cannot run\n");
        return false;
    }
    // Native extension functions: emulated ones (FMODGMS) work, the rest return 0 or "".
    size_t stubbed = 0, emulated = 0;
    for (auto& f : dw.extensionFunctions) (extensionStubbed(*this, f.name) ? stubbed : emulated)++;
    if (stubbed)
        printf("WARNING:    the game uses extensions (DLLs); %zu of their %zu functions will do nothing.\n", stubbed,
               stubbed + emulated);
    // Engine functions the game calls that the runner doesn't implement, with call-site counts.
    std::vector<std::pair<uint32_t, std::string>> missing;
    for (auto& name : vm.unknownFunctions()) {
        for (auto& f : dw.functions)
            if (f.name == name) missing.push_back({f.occurrences, name});
    }
    std::sort(missing.rbegin(), missing.rend());
    if (missing.empty()) {
        // FUNC lists scripts and GML functions too; count the built-ins only.
        size_t builtins = 0;
        for (auto& f : dw.functions)
            if (vm.hasBuiltin(f.name) && !extensionStubbed(*this, f.name)) builtins++;
        printf("Functions:  all %zu engine functions the game calls are implemented\n", builtins);
    } else {
        printf("Functions:  %zu not implemented (calls do nothing and return 0):\n", missing.size());
        for (auto& [n, name] : missing) printf("              %-40s %u call sites\n", name.c_str(), n);
    }
    int missingFiles = 0;
    for (auto& s : dw.sounds) {
        bool embedded = (s.flags & 0x3) != 0;
        if (embedded || s.file.empty()) continue;
        std::string path = gameDir + "/" + std::string(s.file);
        if (FILE* f = fopen(path.c_str(), "rb")) fclose(f);
        else {
            if (missingFiles++ < 5) printf("WARNING:    missing audio file %s\n", std::string(s.file).c_str());
        }
    }
    if (missingFiles > 5) printf("WARNING:    ... %d missing audio files in total\n", missingFiles);
    printf("Verdict:    %s\n", !ok ? "cannot run" : missing.empty() ? "should run - try it"
                                                    : "may run - unimplemented functions could break parts of it");
    return ok;
}

void Runner::start(bool graphics) {
    double t0 = platform.now();
    prepare();
    double t1 = platform.now();
    gfx = std::make_unique<Graphics>(*this);
    gfx->init(graphics);
    double t2 = platform.now();
    audio = std::make_unique<Audio>(*this);
    double t3 = platform.now();
    ds = std::make_unique<DsStore>();
    files = std::make_unique<FileStore>(*this);
    particles = std::make_unique<ParticleStore>(*this);
    sequences = std::make_unique<SequenceStore>(*this);
    ui = std::make_unique<UILayers>(*this);
    timeSources = std::make_unique<TimeSourceStore>(*this);
    nextInstanceId = static_cast<int32_t>(dw.gen.lastObj) + 1;
    if (nextInstanceId < 100000) nextInstanceId = 100000;
    nextTileId = std::max<int32_t>(10000000, static_cast<int32_t>(dw.gen.lastTile) + 1);
    startTime_ = platform.now();
    clockMs_ = 0;
    if (dw.gen.gms2 && dw.gen.gms2Fps > 0) gameSpeed = dw.gen.gms2Fps;
    fps = fpsReal = gameSpeed > 0 ? gameSpeed : 30;  // until the first second has been measured
    gStringArgsAsNumbers = dw.gen.gms2;
    // GMS2: the default camera is the first one made, before any game code, so it is camera 0
    // (games size surfaces with camera_get_view_width(0)); cameras the game creates
    // early come after it.
    if (dw.gen.gms2 && defaultCamera < 0) defaultCamera = createCamera(Camera());

    if (!dw.extensionFunctions.empty()) {
        std::string stubbed, emulated;
        for (auto& f : dw.extensionFunctions) (extensionStubbed(*this, f.name) ? stubbed : emulated) += " " + std::string(f.name);
        if (!emulated.empty()) log("[runner] extension functions provided by the runner:%s", emulated.c_str());
        if (!stubbed.empty()) log("[runner] extension functions (no native library; they return 0 or \"\"):%s", stubbed.c_str());
    }
    auto unknown = vm.unknownFunctions();
    if (!unknown.empty()) {
        std::string list;
        for (auto& u : unknown) list += " " + u;
        log("[runner] %zu functions are not implemented yet:%s", unknown.size(), list.c_str());
    }

    for (int32_t code : dw.globalInit) vm.run(code, &globalSelf, &globalSelf);
    double t4 = platform.now();
    log("[load] code %.2fs, textures %.2fs (%zu pages), audio %.2fs, global scripts %.2fs", t1 - t0, t2 - t1,
        dw.textures.size(), t3 - t2, t4 - t3);
    if (dw.gen.roomOrder.empty()) {
        log("game has no rooms");
        gameEnded = true;
        return;
    }
    double t5 = platform.now();
    loadRoom(dw.gen.roomOrder[0], true);
    log("[load] first room %.2fs", platform.now() - t5);
    started_ = true;
}

// Alarms (as YoYo's runner, HandleAlarm): only for objects with that alarm event; the value is
// truncated, counted down while >= 0, and the event fires when it reaches exactly 0 (so an
// alarm set to 0 never fires, and it reads 0 inside its own event).
void Runner::doAlarms() {
    for (Instance* inst : snapshot()) {
        // Instances created during this step start counting on the next one (GMS2).
        if (inst->createdStep == stepCount && stepCount > 0 && dw.gen.gms2) continue;
        for (int a = 0; a < 12; a++) {
            const Handler* h = findHandler(inst->object, EV_ALARM, a);
            if (!h) continue;
            double al = std::trunc(inst->alarm[a]);
            if (al >= 0) {
                al -= 1;
                inst->alarm[a] = al;
            }
            if (al == 0) {
                Handler copy = *h;
                runHandler(inst, copy, EV_ALARM, a, inst);
                if (inst->destroyed) break;
            }
        }
    }
}

// Timelines (as YoYo's runner, HandleTimeLine): the position moves by timeline_speed and every
// moment passed fires: [old, new) going forward, (new, old] going backward. Looping wraps past
// the last moment back to 0 (or below 0 to the last moment).
void Runner::doTimelines() {
    for (Instance* inst : snapshot()) {
        if (!inst->timelineRunning || inst->timelineIndex < 0 ||
            static_cast<size_t>(inst->timelineIndex) >= dw.timelines.size() || dw.timelines[inst->timelineIndex].deleted)
            continue;
        if (inst->createdStep == stepCount && stepCount > 0 && dw.gen.gms2) continue;
        const int32_t tlIndex = inst->timelineIndex;  // by index: moments may add timelines
        auto tl = [&]() -> const Timeline& { return dw.timelines[tlIndex]; };
        double from = inst->timelinePosition;
        double to = from + inst->timelineSpeed;
        inst->timelinePosition = to;
        std::vector<size_t> due;
        for (size_t m = 0; m < tl().moments.size(); m++) {
            double t = tl().moments[m].step;
            if (inst->timelineSpeed > 0 ? (t >= from && t < to) : (t <= from && t > to)) due.push_back(m);
        }
        if (inst->timelineSpeed < 0) std::reverse(due.begin(), due.end());
        for (size_t m : due) {
            // Copies: a moment's code may edit the timeline (timeline_moment_add_script, ...).
            std::vector<int32_t> codes = tl().moments[m].code, scripts = tl().moments[m].scripts;
            for (int32_t code : codes) {
                EventCtx saved = ctx;
                ctx = {-1, -1, -1};
                vm.run(code, inst, inst);
                ctx = saved;
                if (inst->destroyed) break;
            }
            for (int32_t script : scripts) {
                if (inst->destroyed) break;
                vm.callValue(vm.scriptValue(script), inst, inst, 0, nullptr);
            }
            if (inst->destroyed || m >= tl().moments.size()) break;
        }
        if (inst->destroyed || !inst->timelineLoop || tl().moments.empty()) continue;
        if (inst->timelineSpeed > 0 && inst->timelinePosition > tl().moments.back().step) inst->timelinePosition = 0;
        else if (inst->timelineSpeed < 0 && inst->timelinePosition < 0) inst->timelinePosition = tl().moments.back().step;
    }
}

// Keyboard events (as YoYo's runner, HandleKeyboard): held keys, then pressed, then released.
// Each pass goes key by key (every instance's event for that key), then vk_anykey (1) if any
// key was in that state, otherwise vk_nokey (0).
void Runner::doKeyboard() {
    auto pass = [&](uint32_t type, const auto& state) {
        std::vector<Instance*> list = snapshot();
        auto fire = [&](uint32_t key) {
            for (Instance* inst : list)
                if (live(inst))
                    if (const Handler* h = findHandler(inst->object, type, key)) {
                        Handler copy = *h;
                        runHandler(inst, copy, type, key, inst);
                    }
        };
        bool any = false;
        for (uint32_t key = 2; key < Input::kKeys; key++)
            if (state[key]) {
                any = true;
                fire(key);
            }
        fire(any ? 1 : 0);
    };
    pass(EV_KEYBOARD, input.down);
    pass(EV_KEYPRESS, input.pressed);
    pass(EV_KEYRELEASE, input.released);
}

// Mouse events, after the keyboard's. Those of an instance under the mouse (its mask at the
// mouse's room position): buttons held (0-2) or none (3), pressed (4-6), released (7-9), and Mouse
// Enter / Leave (10, 11) as the mouse moves onto or off it. Then the global ones, wherever the
// mouse is: held (50-52), pressed (53-55), released (56-58), and the wheel (60 up, 61 down).
void Runner::mouseFor(const Instance* inst, double& x, double& y) {
    if (inst && inst->uiSpace == Layer::Gui) return gfx->windowToGui(input.mouseX, input.mouseY, x, y);
    gfx->windowToRoom(input.mouseX, input.mouseY, x, y);
    if (!inst || inst->uiSpace != Layer::View || !viewsEnabled) return;
    for (size_t i = 0; i < views.size(); i++) {  // the same point with the camera at 0, 0
        if (!views[i].visible || views[i].wport <= 0 || views[i].hport <= 0) continue;
        const Camera* c = cameraForView(static_cast<int>(i));
        x -= c ? c->x : views[i].xview;
        y -= c ? c->y : views[i].yview;
        return;
    }
}

void Runner::doMouse() {
    enum : uint32_t { HELD = 0, NONE = 3, PRESSED = 4, RELEASED = 7, ENTER = 10, LEAVE = 11, GLOBAL = 50,
                      WHEEL_UP = 60, WHEEL_DOWN = 61 };
    std::vector<Instance*> list;
    for (Instance* inst : snapshot())
        if (inst->object >= 0 && events[inst->object].hasMouse) list.push_back(inst);
    if (list.empty()) return;
    auto fire = [&](Instance* inst, uint32_t sub) {
        if (const Handler* h = live(inst) ? findHandler(inst->object, EV_MOUSE, sub) : nullptr) {
            Handler copy = *h;
            runHandler(inst, copy, EV_MOUSE, sub, inst);
        }
    };
    bool anyDown = input.mouseDown[0] || input.mouseDown[1] || input.mouseDown[2];
    for (Instance* inst : list) {
        if (!live(inst) || (inst->uiSpace && !ui->laidOut)) continue;
        double mx, my;
        mouseFor(inst, mx, my);
        bool over = pointInInstance(inst, mx, my, true);
        if (over) {
            for (uint32_t b = 0; b < 3; b++)
                if (input.mouseDown[b]) fire(inst, HELD + b);
            if (!anyDown) fire(inst, NONE);
            for (uint32_t b = 0; b < 3; b++)
                if (input.mousePressed[b]) fire(inst, PRESSED + b);
            for (uint32_t b = 0; b < 3; b++)
                if (input.mouseReleased[b]) fire(inst, RELEASED + b);
        }
        if (!live(inst)) continue;
        if (over != inst->mouseOver) {
            inst->mouseOver = over;
            fire(inst, over ? ENTER : LEAVE);
        }
    }
    for (Instance* inst : list) {
        for (uint32_t b = 0; b < 3; b++)
            if (input.mouseDown[b]) fire(inst, GLOBAL + b);
        for (uint32_t b = 0; b < 3; b++)
            if (input.mousePressed[b]) fire(inst, GLOBAL + 3 + b);
        for (uint32_t b = 0; b < 3; b++)
            if (input.mouseReleased[b]) fire(inst, GLOBAL + 6 + b);
        if (input.wheelUp) fire(inst, WHEEL_UP);
        if (input.wheelDown) fire(inst, WHEEL_DOWN);
    }
}

// Motion (as YoYo's runner, UpdatePositions), per instance: friction and gravity, then path
// following (Path End event), then x += hspeed, y += vspeed.
void Runner::doMotion() {
    for (Instance* inst : snapshot()) {
        if (!live(inst)) continue;
        // Friction moves speed towards 0 without crossing it; gravity adds along its direction.
        if (inst->friction != 0 && inst->speed != 0) {
            float s = inst->speed;
            float ns = s > 0 ? s - inst->friction : s + inst->friction;
            if ((s > 0 && ns < 0) || (s < 0 && ns > 0)) ns = 0;
            inst->setSpeedDir(ns, inst->direction);
        }
        if (inst->gravity != 0) inst->addSpeed(inst->gravityDirection, inst->gravity);
        if (adaptPath(inst)) performEvent(inst, EV_OTHER, OTHER_PATH_END);
        if (!live(inst)) continue;
        if (inst->hspeed != 0 || inst->vspeed != 0) {
            inst->x += inst->hspeed;
            inst->y += inst->vspeed;
        }
    }
}

// Outside/boundary events (as YoYo's runner, HandleOther), after instances have moved:
// Outside Room fires once when the instance leaves the room; Intersect Boundary fires every step
// its bounding box crosses a room edge; Outside View n fires every step it's outside view n, and
// Intersect View n Boundary every step its box crosses that view's edge. Without a sprite or
// mask the position is used (and the view boundary event doesn't apply).
void Runner::doOutsideRoom() {
    auto newThisStep = [&](const Instance* i) { return dw.gen.gms2 && i->createdStep == stepCount && stepCount > 0; };
    for (Instance* inst : snapshot()) {
        if (!live(inst) || newThisStep(inst)) continue;
        bool outsideEv = findHandler(inst->object, EV_OTHER, OTHER_OUTSIDE) != nullptr;
        bool boundaryEv = findHandler(inst->object, EV_OTHER, OTHER_BOUNDARY) != nullptr;
        bool anyView = false;
        if (viewsEnabled)
            for (int v = 0; v < 8 && !anyView; v++)
                anyView = findHandler(inst->object, EV_OTHER, 40 + v) || findHandler(inst->object, EV_OTHER, 50 + v);
        if (!outsideEv && !boundaryEv && !anyView) continue;
        BBox b = bbox(inst);
        double l = b.valid ? b.left : inst->x, r = b.valid ? b.right : inst->x;
        double t = b.valid ? b.top : inst->y, bt = b.valid ? b.bottom : inst->y;
        if (outsideEv) {
            bool outside = r < 0 || l > roomWidth || bt < 0 || t > roomHeight;
            if (outside && !inst->wasOutside) performEvent(inst, EV_OTHER, OTHER_OUTSIDE);
            inst->wasOutside = outside;
        }
        if (boundaryEv && live(inst)) {
            bool cross = b.valid ? (l < 0 || r > roomWidth || t < 0 || bt > roomHeight)
                                 : (inst->x < 0 || inst->x > roomWidth || inst->y < 0 || inst->y > roomHeight);
            if (cross) performEvent(inst, EV_OTHER, OTHER_BOUNDARY);
        }
        if (!anyView) continue;
        for (int v = 0; v < 8 && live(inst); v++) {
            const View& view = views[v];
            if (!view.visible) continue;
            double vx = view.xview, vy = view.yview, vr = view.xview + view.wview, vb = view.yview + view.hview;
            if (const Camera* c = cameraForView(v)) {
                vx = c->x;
                vy = c->y;
                vr = c->x + c->w;
                vb = c->y + c->h;
            }
            bool outside = r < vx || l > vr || bt < vy || t > vb;
            if (outside && findHandler(inst->object, EV_OTHER, 40 + v)) performEvent(inst, EV_OTHER, 40 + v);
            if (b.valid && live(inst) && findHandler(inst->object, EV_OTHER, 50 + v)) {
                bool inside = r < vr && l > vx && bt < vb && t > vy;
                if (!outside && !inside) performEvent(inst, EV_OTHER, 50 + v);
            }
        }
    }
}

// The object pairs tested for collisions, as GameMaker builds them (YoYo's runner,
// AddCollision): an object's own collision events, parents first, each pair only once - not
// when the other object (or a parent of either) already registered the reverse pair.
void Runner::buildCollisionPairs() {
    collisionPairs.clear();
    collisionPartners.clear();
    std::vector<char> done(dw.objects.size(), 0);
    auto parentOf = [&](int32_t o) {
        int32_t p = dw.objects[o].parent;
        return p >= 0 && static_cast<size_t>(p) < dw.objects.size() && p != o ? p : -1;
    };
    auto has = [&](int32_t a, int32_t b) {
        auto it = collisionPairs.find(a);
        return it != collisionPairs.end() && it->second.count(b);
    };
    std::function<void(int32_t, int)> add = [&](int32_t o, int depth) {
        if (done[o] || depth > 64) return;
        if (int32_t p = parentOf(o); p >= 0) add(p, depth + 1);
        for (auto& h : dw.objects[o].events[EV_COLLISION]) {
            int32_t other = static_cast<int32_t>(h.subtype);
            if (other < 0 || static_cast<size_t>(other) >= dw.objects.size()) continue;
            if (has(other, o)) continue;
            bool found = false;
            for (int32_t a = o; a >= 0 && !found; a = parentOf(a))
                for (int32_t b = other; b >= 0 && !found; b = parentOf(b))
                    if (has(b, a)) found = true;
            if (!found) collisionPairs[o].insert(other);
        }
        done[o] = 1;
    };
    for (size_t o = 0; o < dw.objects.size(); o++) add(static_cast<int32_t>(o), 0);
}

// For each object the objects it or they have a collision event with, parents' events included.
void Runner::findCollisionPartners() {
    std::vector<std::set<int32_t>> with(dw.objects.size());
    for (auto& [id1, targets] : collisionPairs)
        for (int32_t id2 : targets)
            for (int32_t a : family[id1])
                for (int32_t b : family[id2]) with[a].insert(b), with[b].insert(a);
    collisionPartners.assign(with.size(), {});
    for (size_t o = 0; o < with.size(); o++) collisionPartners[o].assign(with[o].begin(), with[o].end());
}

// Collisions (as YoYo's runner, HandleCollision): every registered pair is tested once per
// step. On contact, if either is solid both go back to their previous position; then both
// instances get their collision event (matched up the other object's parent chain first).
void Runner::doCollisions() {
    auto collisionEvent = [&](Instance* self, Instance* other) {
        performEvent(self, EV_COLLISION, static_cast<uint32_t>(other->object), other);
    };
    auto newThisStep = [&](const Instance* i) { return dw.gen.gms2 && i->createdStep == stepCount && stepCount > 0; };
    auto meet = [&](Instance* inst1, Instance* inst2) {
        auto putBack = [&] {
            for (Instance* i : {inst1, inst2}) {
                i->x = i->xprevious;
                i->y = i->yprevious;
                i->pathPosition = i->pathPositionPrevious;
            }
        };
        if (inst1->solid || inst2->solid) putBack();
        // Both events run even if the first destroys an instance (it's only marked).
        collisionEvent(inst1, inst2);
        collisionEvent(inst2, inst1);
        if (dw.gen.solidsStay || !(inst1->solid || inst2->solid)) return;
        // Before GameMaker 2024 both then move on (the events may have turned them), and go back if
        // they still touch. Their bounding boxes are not worked out again for that: unless something
        // in the events needed them, they are the ones that met, so that both go back.
        for (Instance* i : {inst1, inst2}) adaptPath(i);
        double to[4], *p = to;
        for (Instance* i : {inst1, inst2}) {
            *p++ = i->x + i->hspeed;
            *p++ = i->y + i->vspeed;
            if (dw.gen.since2022) i->x = i->boxX, i->y = i->boxY;
            else i->x = p[-2], i->y = p[-1];
        }
        bool touch = instancesCollide(inst1, inst1->x, inst1->y, inst2);
        inst1->x = to[0], inst1->y = to[1], inst2->x = to[2], inst2->y = to[3];
        if (touch) putBack();
    };
    std::vector<Instance*> pool1, pool2;
    if (dw.gen.since2022) {
        // Those that moved come first, then the rest, both from the newest to the oldest; each with the
        // ones after it that it touches. (GameMaker finds those in a search tree: with several at once
        // their order depends on everything in the room.)
        if (collisionPartners.empty()) findCollisionPartners();
        for (Instance* i : instances) {
            i->collideRank = 0;
            if (live(i) && !collisionPartners[i->object].empty()) pool1.push_back(i);
        }
        auto moved = [](const Instance* i) { return i->x != i->xprevious || i->y != i->yprevious; };
        std::sort(pool1.begin(), pool1.end(), [&](const Instance* a, const Instance* b) {
            const bool ma = moved(a), mb = moved(b);
            return ma != mb ? ma : a->createOrder > b->createOrder;
        });
        for (size_t i = 0; i < pool1.size(); i++) pool1[i]->collideRank = static_cast<uint32_t>(i + 1);
        for (Instance* inst1 : pool1) {
            if (!live(inst1)) continue;
            pool2.clear();
            for (int32_t o : collisionPartners[inst1->object])
                for (Instance* i : byObject[o])
                    if (i->collideRank > inst1->collideRank && live(i) && sameSpace(inst1, i) &&
                        instancesCollide(inst1, inst1->x, inst1->y, i))
                        pool2.push_back(i);
            std::sort(pool2.begin(), pool2.end(), [](Instance* a, Instance* b) { return a->collideRank < b->collideRank; });
            for (size_t b = 0; b < pool2.size() && live(inst1); b++)
                if (live(pool2[b]) && (b == 0 || instancesCollide(inst1, inst1->x, inst1->y, pool2[b]))) meet(inst1, pool2[b]);
        }
        return;
    }
    for (auto& [id1, targets] : collisionPairs) {
        pool1.clear();
        forEachInstanceOf(id1, [&](Instance* i) { pool1.push_back(i); });
        for (size_t a = 0; a < pool1.size(); a++) {
            Instance* inst1 = pool1[a];
            for (int32_t id2 : targets) {
                if (!live(inst1) || newThisStep(inst1)) break;
                pool2.clear();
                forEachInstanceOf(id2, [&](Instance* i) { pool2.push_back(i); });
                for (size_t b = 0; b < pool2.size(); b++) {
                    Instance* inst2 = pool2[b];
                    if (!live(inst1)) break;
                    if (inst2 == inst1 || !live(inst2) || newThisStep(inst2) || !sameSpace(inst1, inst2)) continue;
                    if (inst1->object == inst2->object && b < a) continue;  // same pair, other way round
                    if (!instancesCollide(inst1, inst1->x, inst1->y, inst2)) continue;
                    meet(inst1, inst2);
                }
            }
        }
    }
}

// image_index += image_speed, scaled in GMS2 by the sprite's playback speed (frames per
// game frame, or frames per second divided by the game speed). Without a sprite image_index
// still advances, as in GameMaker's runners.
void Runner::advanceImage(Instance* inst) {
    if (inst->sprite < 0 || static_cast<size_t>(inst->sprite) >= dw.sprites.size() ||
        dw.sprites[inst->sprite].frames.empty()) {
        inst->imageIndex += inst->imageSpeed;
        return;
    }
    const Sprite& sp = dw.sprites[inst->sprite];
    double rate = 1;
    if (dw.gen.gms2)
        rate = sp.playbackSpeedType == 0 ? sp.playbackSpeed / (roomSpeed > 0 ? roomSpeed : 60) : sp.playbackSpeed;
    inst->imageIndex += inst->imageSpeed * rate;
}

// Past the last frame (or before the first): wrap by one cycle and run Animation End.
void Runner::wrapImage(Instance* inst) {
    if (inst->sprite < 0 || static_cast<size_t>(inst->sprite) >= dw.sprites.size()) return;
    int n = imageNumber(inst);
    if (n <= 0) return;
    if (inst->imageIndex >= n) inst->imageIndex -= n;
    else if (inst->imageIndex < 0) inst->imageIndex += n;
    else return;
    performEvent(inst, EV_OTHER, OTHER_ANIMATION_END);
}

void Runner::doAnimation() {
    for (Instance* inst : snapshot()) {
        advanceImage(inst);
        wrapImage(inst);
    }
}

// One axis of a view following its target (YoYo's CCamera::Update): a border of half the view or
// more centres the target, otherwise the view moves just enough to keep it that far from the edge.
static void followTarget(double at, double pos, double size, double border, double& out) {
    if (2 * border >= size) out = at - size / 2;
    else if (at - border < pos) out = at - border;
    else if (at + border > pos + size) out = at + border - size;
}

void Runner::updateViews() {
    if (!viewsEnabled) return;
    // Only the cameras of visible views follow their target (YoYo: pCam.Update() per view).
    std::vector<int32_t> updated;
    for (const View& v : views) {
        if (!v.visible || v.camera < 0 || static_cast<size_t>(v.camera) >= cameras.size()) continue;
        if (std::find(updated.begin(), updated.end(), v.camera) != updated.end()) continue;
        updated.push_back(v.camera);
        runCameraScript(cameras[v.camera].updateScript);
        Camera& c = cameras[v.camera];
        if (!c.live || c.object < 0) continue;
        Instance* t = c.object >= 100000 ? findById(c.object) : firstOf(c.object);
        if (!t) continue;
        double nx = c.x, ny = c.y;
        followTarget(std::floor(t->x), c.x, c.w, c.hborder, nx);
        followTarget(std::floor(t->y), c.y, c.h, c.vborder, ny);
        if (dw.gen.since2022) {  // a view larger than the room ends where the room does
            nx = std::min(std::max(0.0, nx), roomWidth - c.w);
            ny = std::min(std::max(0.0, ny), roomHeight - c.h);
        } else {
            nx = std::max(0.0, std::min(nx, roomWidth - c.w));
            ny = std::max(0.0, std::min(ny, roomHeight - c.h));
        }
        if (c.hspeed >= 0) nx = c.x + std::max(-c.hspeed, std::min(c.hspeed, nx - c.x));
        if (c.vspeed >= 0) ny = c.y + std::max(-c.vspeed, std::min(c.vspeed, ny - c.y));
        c.x = nx;
        c.y = ny;
    }
    for (View& v : views) {
        if (v.camera >= 0) continue;
        if (!v.visible || v.object < 0) continue;
        Instance* t = v.object >= 100000 ? findById(v.object) : firstOf(v.object);
        if (!t) continue;
        double nx = v.xview, ny = v.yview;
        followTarget(std::floor(t->x), v.xview, v.wview, v.hborder, nx);
        followTarget(std::floor(t->y), v.yview, v.hview, v.vborder, ny);
        nx = std::max(0.0, std::min(nx, roomWidth - v.wview));
        ny = std::max(0.0, std::min(ny, roomHeight - v.hview));
        if (v.hspeed >= 0) nx = v.xview + std::max(-v.hspeed, std::min(v.hspeed, nx - v.xview));
        if (v.vspeed >= 0) ny = v.yview + std::max(-v.vspeed, std::min(v.vspeed, ny - v.yview));
        v.xview = nx;
        v.yview = ny;
    }
}

bool Runner::step() {
    if (!started_ || gameEnded) return false;
    if (stepCount > 0) {
        double speed = dw.gen.gms2 ? gameSpeed : roomSpeed;
        clockMs_ += 1000.0 / (speed > 0 ? speed : 60);
    }
    stepCount++;
    vm.resetLoopCounter();
    input.beginStep();
    if (audio) audio->update();
    if (videoUpdate) videoUpdate();
    if (audio && !audioOutput) {
        // No device pulls samples: mix one frame's worth and drop it, so sounds still advance
        // (track positions, audio_is_playing and music-synced scenes behave as when heard).
        silentMixCarry += static_cast<double>(Audio::kRate) / (roomSpeed > 0 ? roomSpeed : 60);
        int n = static_cast<int>(silentMixCarry);
        silentMixCarry -= n;
        silentMixBuffer.resize(static_cast<size_t>(n) * 2);
        if (n > 0) audio->mix(silentMixBuffer.data(), n);
    }

    // GMS2 (YoYo's runner: RememberOldPositions, UpdateImages): remember positions and
    // advance animations, then wrap them and run Animation End, all before Begin Step.
    // GMS 1.4 animates after End Step (doAnimation below).
    for (Instance* i : instances) {
        i->xprevious = i->x;
        i->yprevious = i->y;
        i->pathPositionPrevious = i->pathPosition;
        if (dw.gen.gms2 && live(i)) advanceImage(i);
    }
    // Once a room change (or restart / game end) is requested, the rest of the step is
    // skipped, drawing included, as in YoYo's runner (GameMaker_DoAStep).
    auto changing = [&] {
        settleDepths();  // after each kind of event
        return pendingRoom >= 0 || restartPending || gameRestartPending || gameEnded || !pendingState.empty();
    };
    [&] {
        if (dw.gen.gms2)
            for (Instance* i : snapshot()) wrapImage(i);
        if (changing()) return;
        if (dw.gen.gms2) updateLayers();
        if (sequences) sequences->stepEvent(STEP_BEGIN);
        for (Instance* i : snapshot()) performEvent(i, EV_STEP, STEP_BEGIN);
        if (changing()) return;
        processAsync();  // YoYo's runner handles async events right after Begin Step
        if (changing()) return;
        doTimelines();
        if (changing()) return;
        timeSources->update(static_cast<int64_t>(1000000.0 / (roomSpeed > 0 ? roomSpeed : 60)));
        if (changing()) return;
        doAlarms();
        if (changing()) return;
        doKeyboard();
        if (changing()) return;
        doMouse();
        if (changing()) return;
        if (sequences) sequences->update();  // also runs the sequences' own step events
        if (changing()) return;
        for (Instance* i : snapshot()) performEvent(i, EV_STEP, STEP_NORMAL);
        if (changing()) return;
        // A physics world moves the instances and tells which collide.
        if (physics) physics->step(dw.gen.gms2 ? gameSpeed : roomSpeed);
        else doMotion();
        doOutsideRoom();
        if (changing()) return;
        if (!physics) doCollisions();
        if (changing()) return;
        if (sequences) sequences->stepEvent(STEP_END);
        for (Instance* i : snapshot()) performEvent(i, EV_STEP, STEP_END);
        if (changing()) return;
        if (particles) particles->update();
        if (!dw.gen.gms2) doAnimation();
        updateViews();
        if (gfx) gfx->drawFrame();
    }();
    debugDump();
    sweepDestroyed();

    if (gameRestartPending) {
        gameRestartPending = false;
        if (ui) ui->reset();
        leaveRoom(true);
        for (Instance* i : instances) freeInstance(i);
        instances.clear();
        for (auto& [r, s] : savedRooms) s.physics.reset();
        for (auto& [r, s] : savedRooms)
            for (Instance* i : s.instances) delete i;
        savedRooms.clear();
        if (dw.gen.since2022 && !dw.gen.before2024) {  // only 2024 starts again without these
            if (audio) audio->stopAll();
            if (gfx) {
                gfx->color = 0xFFFFFF, gfx->alpha = 1, gfx->font = -1;
                gfx->halign = gfx->valign = 0;
                gfx->setBlendMode(0);
            }
        }
        pendingRoom = -1;
        loadRoom(dw.gen.roomOrder[0], true);
    } else if (!pendingState.empty()) {
        loadSavedState();
    } else if (pendingRoom >= 0 || restartPending) {
        int32_t target = pendingRoom >= 0 ? pendingRoom : room;
        if (debugTrace && pendingRoom < 0) log("[room] restart (step %llu)", static_cast<unsigned long long>(stepCount));
        pendingRoom = -1;
        restartPending = false;
        if (target >= 0 && static_cast<size_t>(target) < dw.rooms.size()) {
            leaveRoom();
            sweepDestroyed();
            loadRoom(target, false);
        }
    }
    if (gameEnded && !ignoreGameEnd) {
        for (Instance* i : snapshot()) performEvent(i, EV_OTHER, OTHER_GAME_END);
    }
    return !gameEnded;
}

// GMR_DUMP_OBJ=name[,name] and GMR_DUMP_EVERY=N: print every instance of those objects
// (built-in state and all variables) every N steps. A debugging aid for runtime bugs.
void Runner::debugDump() {
    static std::vector<int32_t> objs;
    static int every = 0;
    static bool init = false;
    if (!init) {
        init = true;
        const char* e = getenv("GMR_DUMP_OBJ");
        const char* n = getenv("GMR_DUMP_EVERY");
        every = n ? atoi(n) : 30;
        if (e) {
            std::string list = e;
            size_t p = 0;
            while (p <= list.size()) {
                size_t q = list.find(',', p);
                if (q == std::string::npos) q = list.size();
                std::string name = list.substr(p, q - p);
                for (size_t o = 0; o < dw.objects.size(); o++)
                    if (dw.objects[o].name == name) objs.push_back(static_cast<int32_t>(o));
                p = q + 1;
            }
        }
    }
    // GMR_LIST_AT=step: list the live instances at that step.
    static const long listAt = getenv("GMR_LIST_AT") ? atol(getenv("GMR_LIST_AT")) : -1;
    if (static_cast<long>(stepCount) == listAt) {
        std::map<std::string, int> counts;
        for (Instance* i : instances)
            if (live(i)) counts[std::string(dw.objects[i->object].name)]++;
        std::string out;
        for (auto& [n, c] : counts) out += " " + n + (c > 1 ? "x" + std::to_string(c) : "");
        log("[list] step %ld:%s", listAt, out.c_str());
    }
    // GMR_WATCH_GLOBAL=name: print a global whenever its value changes.
    static const char* watch = getenv("GMR_WATCH_GLOBAL");
    if (watch) {
        static std::string last;
        Value* v = vm.findGlobal(vm.varIdForName(watch));
        std::string now = v ? v->repr() : "<unset>";
        if (now != last) {
            log("[watch] step %llu global.%s = %s", static_cast<unsigned long long>(stepCount), watch, now.c_str());
            last = now;
        }
    }
    if (objs.empty() || every <= 0 || stepCount % every) return;
    for (Instance* i : instances) {
        if (std::find(objs.begin(), objs.end(), i->object) == objs.end()) continue;
        std::string vars;
        i->vars.forEach([&](int32_t id, const Value& v) {
            std::string r = v.repr();
            if (r.size() > 40) r = r.substr(0, 40) + "...";
            vars += " " + std::string(vm.varName(id)) + "=" + r;
        });
        std::string alarms;
        for (int a = 0; a < 12; a++)
            if (i->alarm[a] >= 0) alarms += " alarm" + std::to_string(a) + "=" + std::to_string(static_cast<int>(i->alarm[a]));
        vars = alarms + vars;
        log("[dump] step %llu %.*s #%d%s%s x=%.1f y=%.1f spr=%d img=%.2f alpha=%.2f vis=%d depth=%.0f%s",
            static_cast<unsigned long long>(stepCount), int(dw.objects[i->object].name.size()),
            dw.objects[i->object].name.data(), i->id, i->active ? "" : " INACTIVE", i->destroyed ? " DESTROYED" : "",
            i->x, i->y, i->sprite, i->imageIndex, i->imageAlpha, i->visible, i->depth, vars.c_str());
    }
}

void Runner::cameraMatrices(const Camera& c, float* view, float* proj) const {
    double cx = c.x + c.w / 2, cy = c.y + c.h / 2;
    double a = c.angle * M_PI / 180.0, ca = std::cos(a), sa = std::sin(a);
    double v2[16] = {ca, -sa, 0, 0, sa, ca, 0, 0, 0, 0, 1, 0, -(ca * cx + sa * cy), -(-sa * cx + ca * cy), 16000, 1};
    double w = c.w ? c.w : 1, h = c.h ? c.h : 1;
    double p2[16] = {2 / w, 0, 0, 0, 0, 2 / h, 0, 0, 0, 0, 1 / (32000.0 - 1), 0, 0, 0, 1 / (1 - 32000.0), 1};
    for (int i = 0; i < 16; i++) {
        view[i] = static_cast<float>(c.customView ? c.viewMat[i] : v2[i]);
        proj[i] = static_cast<float>(c.customProj ? c.projMat[i] : p2[i]);
    }
}

static void cover(Camera& c, double width, double height) {
    c.x = c.y = c.angle = 0;
    c.w = width;
    c.h = height;
    c.viewSet = c.customView = c.customProj = false;
}

void Runner::enterSurface(int width, int height) {
    auto known = [&](int32_t c) { return c >= 0 && static_cast<size_t>(c) < cameras.size() && cameras[c].live; };
    if (!dw.gen.gms2) return;
    camerasBefore.push_back({-1, Camera()});
    if (known(activeCamera)) camerasBefore.back() = {activeCamera, cameras[activeCamera]};
    if (!known(defaultCamera)) return;
    cover(cameras[defaultCamera], width, height);
    activeCamera = defaultCamera;
}

void Runner::leaveSurface() {
    if (camerasBefore.empty()) return;
    auto [id, before] = std::move(camerasBefore.back());
    camerasBefore.pop_back();
    if (id < 0) {
        if (defaultCamera >= 0) cover(cameras[defaultCamera], roomWidth, roomHeight);
        activeCamera = defaultCamera;
    } else if (cameras[id].live) {
        cameras[id] = before;
        activeCamera = id;
    }
}

Camera* Runner::cameraForView(int view) {
    if (view < 0 || view >= static_cast<int>(views.size())) return nullptr;
    int32_t c = views[view].camera;
    if (c < 0 || static_cast<size_t>(c) >= cameras.size() || !cameras[c].live) return nullptr;
    return &cameras[c];
}

void Runner::queueAsync(uint32_t subtype, std::vector<std::pair<std::string, Value>> fields) {
    asyncQueue.push_back({subtype, std::move(fields)});
}

void Runner::processAsync() {
    if (networkUpdate) networkUpdate();
    if (asyncQueue.empty()) return;
    std::vector<int32_t> buffers;
    buffers.swap(temporaryBuffers);
    std::vector<AsyncEvent> events;
    events.swap(asyncQueue);
    for (AsyncEvent& e : events) {
        int32_t id = ds->maps.create();
        DsMap* m = ds->maps.get(id);
        for (auto& [k, v] : e.fields) {
            ValueKey key = ValueKey::of(Value(k));
            m->order.push_back(key);
            m->values[key] = v;
        }
        int32_t saved = asyncLoad;
        asyncLoad = id;
        for (Instance* i : snapshot())
            if (live(i) && findHandler(i->object, EV_OTHER, e.subtype)) performEvent(i, EV_OTHER, e.subtype);
        asyncLoad = saved;
        ds->maps.destroy(id);
    }
    for (int32_t b : buffers) bufferDelete(b);
}

void Runner::runLayerScript(int32_t layerId, const Value& fn, uint32_t drawSubtype) {
    if (fn.isUndefined()) return;
    EventCtx saved = ctx;
    ctx = {-1, EV_DRAW, static_cast<int32_t>(drawSubtype)};
    layerScriptSelf.layer = layerId;
    Value f = fn;
    vm.callValue(f, &layerScriptSelf, &layerScriptSelf, 0, nullptr);
    ctx = saved;
}

void Runner::runCameraScript(const Value& fn) {
    if (fn.isUndefined()) return;
    Value f = fn;  // the script may replace it
    vm.callValue(f, &layerScriptSelf, &layerScriptSelf, 0, nullptr);
}

Layer* Runner::layerById(int32_t id) {
    for (auto& l : layers)
        if (l.id == id) return &l;
    return nullptr;
}

// Layer names match case-insensitively (YoYo's GetLayerFromName lower-cases both sides).
Layer* Runner::layerByName(const std::string& name) {
    auto same = [](const std::string& a, const std::string& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); i++)
            if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
        return true;
    };
    if (name.empty()) return nullptr;
    // The layers are kept by depth: with two of one name it is the one in front.
    Layer* found = nullptr;
    for (auto& l : layers)
        if (same(l.name, name) && (!found || l.depth < found->depth)) found = &l;
    return found;
}

Layer* Runner::layerFromValue(const Value& v) {
    return v.isString() ? layerByName(v.str()) : layerById(v.toInt());
}

LayerElement* Runner::elementById(int32_t id) {
    auto it = layerElements.find(id);
    return it == layerElements.end() ? nullptr : &it->second;
}

int32_t Runner::addLayerElement(Layer& L, LayerElement e, bool front) {
    e.id = nextElementId++;
    e.layer = L.id;
    if (L.space != Layer::Room) {  // UILayers puts it where it belongs
        L.elements.push_back(e.id);
        return layerElements.emplace(e.id, std::move(e)).first->first;
    }
    // Instances stay at the front; anything else goes right after them (the intent of YoYo's
    // AddNewElement; the C++ runner keeps instances first too).
    size_t at = 0;
    while (!front && at < L.elements.size()) {
        const LayerElement* x = elementById(L.elements[at]);
        if (!x || x->type != ElementType::Instance) break;
        at++;
    }
    L.elements.insert(L.elements.begin() + static_cast<long>(at), e.id);
    int32_t id = e.id;
    layerElements.emplace(id, std::move(e));
    return id;
}

void Runner::removeLayerElement(int32_t id, bool destroyInstances) {
    LayerElement* e = elementById(id);
    if (!e) return;
    if (Layer* L = layerById(e->layer)) L->elements.erase(std::remove(L->elements.begin(), L->elements.end(), id), L->elements.end());
    if (e->type == ElementType::Instance) {
        if (Instance* inst = findById(e->instance)) {
            inst->layer = -1;
            inst->layerElement = -1;
            if (destroyInstances) destroyInstance(inst, true);
        }
    } else if (e->type == ElementType::Sequence && sequences) {
        sequences->elementRemoved(id);
    } else if (e->type == ElementType::ParticleSystem && particles) {
        particles->destroy(e->instance);
    }
    layerElements.erase(id);
}

// Takes a particle system off its layer and puts it on L.
void Runner::putParticlesOnLayer(int system, Layer& L) {
    takeParticlesOffLayer(system);
    ParticleSystem* s = particles->system(system);
    if (!s) return;
    LayerElement e;
    e.type = ElementType::ParticleSystem;
    e.instance = system;
    s->depth = L.depth;
    s->layer = L.id;
    s->element = addLayerElement(L, std::move(e));
}

void Runner::takeParticlesOffLayer(int system) {
    ParticleSystem* s = particles->system(system);
    if (!s || s->element < 0) return;
    if (Layer* L = layerById(s->layer))
        L->elements.erase(std::remove(L->elements.begin(), L->elements.end(), s->element), L->elements.end());
    layerElements.erase(s->element);
    s->element = s->layer = -1;
}

void Runner::addInstanceToLayer(Instance* inst, Layer& L, bool front) {
    removeInstanceFromLayer(inst);
    LayerElement e;
    e.type = ElementType::Instance;
    e.instance = inst->id;
    inst->layer = L.id;
    inst->depth = L.depth;
    inst->uiSpace = L.space;
    inst->layerElement = addLayerElement(L, std::move(e), front && dw.gen.since2022);
    inst->drawnAt = Instance::kNoDepth;
}

void Runner::removeInstanceFromLayer(Instance* inst) {
    if (inst->layerElement >= 0) {
        if (LayerElement* e = elementById(inst->layerElement)) {
            if (Layer* L = layerById(e->layer))
                L->elements.erase(std::remove(L->elements.begin(), L->elements.end(), e->id), L->elements.end());
            layerElements.erase(e->id);
        }
    }
    inst->layerElement = -1;
    inst->layer = -1;
}

Layer& Runner::createLayer(double depth, const std::string& name, bool dynamic) {
    Layer L;
    L.id = nextLayerId++;
    L.depth = depth;
    L.name = name;
    L.dynamic = dynamic;
    L.order = layerOrder++;
    layers.push_back(std::move(L));
    return layers.back();
}

void Runner::destroyLayer(int32_t id) {
    Layer* L = layerById(id);
    if (!L) return;
    // Its elements go with it, instances included (as GameMaker's layer_destroy).
    std::vector<int32_t> els = L->elements;
    for (int32_t e : els) removeLayerElement(e, true);
    layers.erase(std::remove_if(layers.begin(), layers.end(), [&](const Layer& l) { return l.id == id; }), layers.end());
}

// Per step, before Begin Step (YoYo's runner, UpdateLayers): layers scroll by their speed;
// backgrounds advance by image_speed x their playback speed, sprite elements by image_speed x
// the sprite's playback speed (per second ones divided by the game speed).
void Runner::updateLayers() {
    double fps = roomSpeed > 0 ? roomSpeed : 60;
    for (Layer& L : layers) {
        L.x += L.hspeed;
        L.y += L.vspeed;
        for (int32_t id : L.elements) {
            LayerElement* e = elementById(id);
            if (!e) continue;
            if (e->type == ElementType::Background) {
                e->index += e->bgPlaybackType == 1 ? e->speed * e->bgPlayback : e->speed * e->bgPlayback / fps;
            } else if (e->type == ElementType::Sprite && e->sprite >= 0 &&
                       static_cast<size_t>(e->sprite) < dw.sprites.size()) {
                const Sprite& sp = dw.sprites[e->sprite];
                e->index += sp.playbackSpeedType == 1 ? e->speed * sp.playbackSpeed : e->speed * sp.playbackSpeed / fps;
            } else if (e->type == ElementType::Tilemap && e->tileset >= 0 &&
                       static_cast<size_t>(e->tileset) < dw.backgrounds.size()) {
                const Background& ts = dw.backgrounds[e->tileset];
                if (ts.frameTime > 0 && ts.framesPerTile > 0)
                    e->tileFrame = std::fmod(e->tileFrame + 1000000.0 / fps / ts.frameTime, ts.framesPerTile);
            }
        }
    }
}

const Path* Runner::pathAt(int32_t index) const {
    if (index < 0) return nullptr;
    if (static_cast<size_t>(index) < dw.paths.size()) return &dw.paths[index];
    size_t r = static_cast<size_t>(index) - dw.paths.size();
    if (r < runtimePaths.size() && runtimePathLive[r]) return &runtimePaths[r];
    return nullptr;
}

void Runner::present(int screenW, int screenH) {
    if (gfx) gfx->present(screenW, screenH);
}

}  // namespace gm
