// game_save, game_load and their buffer variants: the whole state of the game as one block of bytes.
// Like GameMaker, that is the room, its instances and layers, and the variables; what the game made
// at run time (data structures, buffers, surfaces, added assets) isn't part of it. Structs, methods
// and static variables do come back, though GameMaker 2026 loses them. The format is
// gmRunner's own: GameMaker's changes between its versions and isn't documented.
//
// SaveState::io reads and writes through the same functions, so the two can't drift apart. Arrays,
// structs and methods are numbered as they are met and their contents follow at the end: they can
// refer to each other in any way, and long chains of them don't nest the calls.
#include <Box2D/Box2D.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <type_traits>

#include "runtime/Builtins.h"
#include "runtime/Graphics.h"
#include "runtime/Physics.h"
#include "runtime/Sequences.h"
#include "runtime/Stores.h"
#include "runtime/UILayers.h"

namespace gm {

namespace {
constexpr char kMagic[8] = {'g', 'm', 'R', 'S', 'a', 'v', 'e', '2'};  // the last is the version: '1' had no drawing order
}

class SaveState {
public:
    static std::vector<uint8_t> save(Runner& rt) {
        rt.settleDepths();
        SaveState s(rt, false);
        s.all();
        std::vector<uint8_t> out(kMagic, kMagic + sizeof kMagic);
        uint64_t size = s.out_.size();
        out.insert(out.end(), reinterpret_cast<uint8_t*>(&size), reinterpret_cast<uint8_t*>(&size) + sizeof size);
        out.insert(out.end(), s.out_.begin(), s.out_.end());
        return out;
    }
    // Whether the bytes are a save, and one of this very game: its code and assets are referred to
    // by number.
    static bool usable(Runner& rt, const std::vector<uint8_t>& bytes) {
        uint64_t size = 0;
        if (bytes.size() < 16 || std::memcmp(bytes.data(), kMagic, sizeof kMagic - 1) != 0) return false;
        if (bytes[7] != '1' && bytes[7] != '2') return false;
        std::memcpy(&size, bytes.data() + 8, sizeof size);
        if (size > bytes.size() - 16) return false;
        SaveState s(rt, true);
        s.in_ = bytes.data() + 16;
        s.size_ = static_cast<size_t>(size);
        return s.identity() && s.ok_;
    }
    static void load(Runner& rt, const std::vector<uint8_t>& bytes) {
        SaveState s(rt, true);
        s.in_ = bytes.data() + 16;
        s.size_ = bytes.size() - 16;
        s.drawing_ = bytes[7] != '1';
        s.identity();
        s.clear();
        s.all(false);
        if (!s.ok_) rt.log("game_load: the save is damaged");
        s.finish();
    }

private:
    SaveState(Runner& rt, bool loading) : rt_(rt), loading_(loading) {
        for (auto& [code, v] : rt.vm.staticScopes_) scopes_[v.obj()] = code;
    }

    // ---- bytes and simple types
    void raw(void* p, size_t n) {
        if (!loading_) {
            const uint8_t* b = static_cast<const uint8_t*>(p);
            out_.insert(out_.end(), b, b + n);
        } else if (ok_ && n <= size_ - at_) {
            std::memcpy(p, in_ + at_, n);
            at_ += n;
        } else {
            ok_ = false;
            std::memset(p, 0, n);
        }
    }
    template <typename T> std::enable_if_t<std::is_arithmetic<T>::value || std::is_enum<T>::value> io(T& v) { raw(&v, sizeof v); }
    void io(std::string& s) {
        uint32_t n = count(s.size());
        if (loading_) s.resize(n);
        if (n) raw(&s[0], n);
    }
    // How many things follow; never more than the bytes left could hold.
    uint32_t count(size_t have) {
        uint32_t n = static_cast<uint32_t>(have);
        io(n);
        if (loading_ && n > size_ - at_) ok_ = false, n = 0;
        return n;
    }
    template <typename T> void io(std::vector<T>& v) {
        uint32_t n = count(v.size());
        if (loading_) v.clear(), v.resize(n);
        for (T& e : v) io(e);
    }
    template <typename T, size_t N> void io(std::array<T, N>& a) {
        for (T& e : a) io(e);
    }
    template <typename T, size_t N> std::enable_if_t<std::is_arithmetic<T>::value> io(T (&a)[N]) { raw(a, sizeof a); }
    template <typename T, typename U, typename... More> void io(T& a, U& b, More&... more) {
        io(a);
        io(b, more...);
    }

    // ---- values
    // Variables go by name: the numbers of those the game made up at run time (struct[$ name])
    // differ from one run to the next.
    void variable(int32_t& id) {
        uint32_t n = 0;
        if (!loading_) {
            auto it = varIndex_.emplace(id, static_cast<uint32_t>(varIndex_.size()));
            n = it.first->second;
            io(n);
            if (!it.second) return;
            std::string name(rt_.vm.varName(id));
            io(name);
            return;
        }
        io(n);
        if (n == varIds_.size()) {
            std::string name;
            io(name);
            varIds_.push_back(rt_.vm.varIdForName(name));
        }
        if (n >= varIds_.size()) ok_ = false;
        id = ok_ ? varIds_[n] : 0;
    }
    void variables(VarMap& vars) {
        uint32_t n = count(vars.size());
        if (!loading_) {
            vars.forEachInOrder([&](int32_t id, const Value& v) {
                variable(id);
                io(const_cast<Value&>(v));
            });
            return;
        }
        vars = VarMap();
        for (uint32_t i = 0; i < n && ok_; i++) {
            int32_t id = 0;
            Value v;
            variable(id);
            io(v);
            vars.getOrCreate(id) = v;
        }
    }
    // The number of an array, struct or method; true the first time.
    bool numbered(const void* p, std::vector<Value>& list, const Value& v, uint32_t& n) {
        if (loading_) {
            io(n);
            if (n > list.size()) ok_ = false;
            return ok_ && n == list.size();
        }
        auto it = seen_.emplace(p, static_cast<uint32_t>(list.size()));
        n = it.first->second;
        if (it.second) list.push_back(v);
        io(n);
        return it.second;
    }
    void io(Value& v) {
        VT type = v.type();
        // Pointers mean nothing later, apart from the small numbers that texture handles are.
        if (type == VT::Ptr && reinterpret_cast<uintptr_t>(v.rawPtr()) >= 0x10000000) type = VT::Undefined;
        io(type);
        uint32_t n = 0;
        switch (type) {
            case VT::Real: {
                double d = v.num();
                io(d);
                if (loading_) v = Value(d);
                break;
            }
            case VT::Int32: case VT::Int64: case VT::Bool: case VT::Ref: case VT::Ptr: {
                int64_t i = type == VT::Ptr ? static_cast<int64_t>(reinterpret_cast<intptr_t>(v.rawPtr())) : v.rawInt();
                io(i);
                if (!loading_) break;
                if (type == VT::Int32) v = Value::i32(static_cast<int32_t>(i));
                else if (type == VT::Int64) v = Value::i64(i);
                else if (type == VT::Bool) v = Value::boolean(i != 0);
                else if (type == VT::Ptr) v = Value::ptr(reinterpret_cast<void*>(static_cast<intptr_t>(i)));
                else v = Value::ref(static_cast<RefKind>(static_cast<uint64_t>(i) >> 32), static_cast<int32_t>(i));
                break;
            }
            case VT::String: {
                std::string s = v.str();
                io(s);
                if (loading_) v = Value(s);
                break;
            }
            case VT::Array:
                if (numbered(v.arr(), arrays_, v, n) && loading_) arrays_.push_back(Value::newArray());
                if (loading_) v = ok_ ? arrays_[n] : Value();
                break;
            case VT::Object:
                if (numbered(v.obj(), structs_, v, n)) {
                    // A function's static variables belong to the function.
                    int32_t scope = -1;
                    if (!loading_) {
                        auto it = scopes_.find(v.obj());
                        if (it != scopes_.end()) scope = it->second;
                    }
                    io(scope);
                    if (loading_) structs_.push_back(scope >= 0 ? Value::fromObject(rt_.vm.staticScope(scope)->structObj)
                                                               : rt_.vm.newStruct(nullptr));
                }
                if (loading_) v = ok_ ? structs_[n] : Value();
                break;
            case VT::Method:
                if (numbered(v.method(), methods_, v, n) && loading_) methods_.push_back(Value::fromMethod(new GMMethod()));
                if (loading_) v = ok_ ? methods_[n] : Value();
                break;
            default:
                if (loading_) v = Value();
                break;
        }
    }
    void contents() {
        size_t a = 0, s = 0, m = 0;
        while (ok_) {
            if (a < arrays_.size()) {
                GMArray* arr = arrays_[a++].arr();
                io(arr->owner);
                uint32_t rows = count(arr->rows.size());
                if (loading_) arr->rows.resize(rows);
                for (uint32_t r = 0; r < rows; r++) {
                    uint32_t n = count(arr->rows[r].size());
                    std::vector<Value> row;
                    if (loading_) row.resize(n);
                    for (uint32_t i = 0; i < n; i++) io(loading_ ? row[i] : arr->rows[r][i]);
                    if (loading_) arr->rows[r] = std::move(row);
                }
            } else if (s < structs_.size()) {
                Value keep = structs_[s++];
                GMObject* o = keep.obj();
                io(o->native);
                Value parent;
                if (!loading_ && o->inst->staticParent && o->inst->staticParent->structObj)
                    parent = Value::fromObject(o->inst->staticParent->structObj);
                io(parent);
                if (loading_) {
                    o->inst->staticParent = parent.obj() ? parent.obj()->inst : nullptr;
                    o->staticKeep = parent;
                }
                variables(o->inst->vars);
                bool weak = o->weakRef != nullptr;
                io(weak);
                if (weak) weakRef(*o);
            } else if (m < methods_.size()) {
                Value keep = methods_[m++];
                method(*keep.method());
            } else {
                return;
            }
        }
    }
    void weakRef(GMObject& o) {
        if (loading_) o.weakRef = std::make_unique<GMWeakRef>();
        GMWeakRef& w = *o.weakRef;
        Value target;
        if (!loading_ && w.targetAlive && *w.targetAlive) target = Value::fromObject(w.target);
        bool isStruct = w.targetAlive != nullptr;
        io(w.instanceId, isStruct, target);
        if (!loading_ || !isStruct) return;
        if (GMObject* t = target.obj()) {
            if (!t->alive) t->alive = std::make_shared<bool>(true);
            w.targetAlive = t->alive;
            w.target = t;
        } else {
            w.targetAlive = std::make_shared<bool>(false);
        }
    }
    void method(GMMethod& m) {
        bool bound = m.bound != nullptr;
        std::string builtin;
        if (!loading_ && m.builtin >= 0) builtin = std::string(rt_.vm.funcs_[m.builtin].name);
        io(m.code, m.script, m.isMethod, builtin, bound, m.self);
        if (!loading_) return;
        if (!builtin.empty()) {
            Value f = rt_.vm.builtinFunctionValue(builtin);
            if (f.method()) m.builtin = f.method()->builtin;
        }
        if (!bound) return;
        auto it = loaded_.find(m.self.toInt());  // the instances are all there by now
        if (it != loaded_.end()) rt_.vm.bindSelf(m, it->second);
    }

    // ---- the room
    void io(Camera& c) {
        io(c.live, c.x, c.y, c.w, c.h, c.angle, c.hborder, c.vborder, c.hspeed, c.vspeed, c.object, c.viewSet, c.cx, c.cy);
        io(c.customView, c.customProj, c.viewMat, c.projMat, c.beginScript, c.endScript, c.updateScript);
    }
    void io(View& v) {
        io(v.camera, v.visible, v.xview, v.yview, v.wview, v.hview, v.xport, v.yport, v.wport, v.hport, v.angle);
        io(v.hborder, v.vborder, v.hspeed, v.vspeed, v.object, v.viewSet, v.cx, v.cy, v.surface);
    }
    void io(RoomBackgroundState& b) {
        io(b.visible, b.foreground, b.index, b.x, b.y, b.htiled, b.vtiled, b.xscale, b.yscale, b.hspeed, b.vspeed);
        io(b.blend, b.alpha, b.stretch);
    }
    void io(Tile& t) {
        io(t.id, t.background, t.layer, t.x, t.y, t.left, t.top, t.width, t.height, t.depth, t.xscale, t.yscale);
        io(t.blend, t.alpha, t.visible);
    }
    void io(TextElement& t) {
        io(t.text, t.font, t.halign, t.valign, t.originX, t.originY, t.origin, t.charSpacing, t.lineSpacing);
        io(t.paragraphSpacing, t.frameW, t.frameH, t.wrap, t.wrapMode);
    }
    void io(Layer& l) {
        io(l.id, l.space, l.name, l.depth, l.visible, l.dynamic, l.x, l.y, l.hspeed, l.vspeed, l.order, l.elements);
        io(l.scriptBegin, l.scriptEnd, l.shader, l.fx, l.fxEnabled);
    }
    void io(LayerElement& e) {
        io(e.id, e.layer, e.type, e.name, e.sprite, e.index, e.speed, e.xscale, e.yscale, e.angle, e.blend, e.alpha);
        io(e.visible, e.foreground, e.htiled, e.vtiled, e.stretch, e.bgPlayback, e.bgFromRoom, e.bgPlaybackType);
        io(e.x, e.y, e.instance, e.tileset, e.colMask, e.tilesX, e.tilesY, e.tiles, e.tileFrame, e.tileMask);
        io(e.order, e.hidden, e.clipped, e.clip, e.tileArea);
        bool text = e.text != nullptr;
        io(text);
        if (text && loading_) e.text = std::make_shared<TextElement>();
        if (text) io(*e.text);
        if (e.type == ElementType::Sequence) sequence(e);
        if (e.type == ElementType::ParticleSystem) particles(e);
    }
    // ---- the panels of UI layers
    void number(float v, void (*set)(YGNodeRef, float), YGNodeRef n) {
        io(v);
        if (loading_) set(n, v);
    }
    template <typename T> void choice(T v, void (*set)(YGNodeRef, T), YGNodeRef n) {
        io(v);
        if (loading_) set(n, v);
    }
    template <typename Points, typename Percent, typename Auto> void length(YGValue v, Points points, Percent percent, Auto automatic) {
        io(v.value, v.unit);
        if (!loading_) return;
        if (v.unit == YGUnitPoint) points(v.value);
        else if (v.unit == YGUnitPercent) percent(v.value);
        else if (v.unit == YGUnitAuto) automatic();
    }
    void style(YGNodeRef n) {
        choice(YGNodeStyleGetDirection(n), YGNodeStyleSetDirection, n);
        choice(YGNodeStyleGetFlexDirection(n), YGNodeStyleSetFlexDirection, n);
        choice(YGNodeStyleGetJustifyContent(n), YGNodeStyleSetJustifyContent, n);
        choice(YGNodeStyleGetAlignContent(n), YGNodeStyleSetAlignContent, n);
        choice(YGNodeStyleGetAlignItems(n), YGNodeStyleSetAlignItems, n);
        choice(YGNodeStyleGetAlignSelf(n), YGNodeStyleSetAlignSelf, n);
        choice(YGNodeStyleGetPositionType(n), YGNodeStyleSetPositionType, n);
        choice(YGNodeStyleGetFlexWrap(n), YGNodeStyleSetFlexWrap, n);
        choice(YGNodeStyleGetOverflow(n), YGNodeStyleSetOverflow, n);
        choice(YGNodeStyleGetDisplay(n), YGNodeStyleSetDisplay, n);
        number(YGNodeStyleGetFlex(n), YGNodeStyleSetFlex, n);
        number(YGNodeStyleGetFlexGrow(n), YGNodeStyleSetFlexGrow, n);
        number(YGNodeStyleGetFlexShrink(n), YGNodeStyleSetFlexShrink, n);
        number(YGNodeStyleGetAspectRatio(n), YGNodeStyleSetAspectRatio, n);
        auto size = [&](YGValue (*get)(YGNodeConstRef), void (*points)(YGNodeRef, float), void (*percent)(YGNodeRef, float),
                        void (*automatic)(YGNodeRef)) {
            length(get(n), [&](float v) { points(n, v); }, [&](float v) { percent(n, v); }, [&] { if (automatic) automatic(n); });
        };
        size(YGNodeStyleGetFlexBasis, YGNodeStyleSetFlexBasis, YGNodeStyleSetFlexBasisPercent, YGNodeStyleSetFlexBasisAuto);
        size(YGNodeStyleGetWidth, YGNodeStyleSetWidth, YGNodeStyleSetWidthPercent, YGNodeStyleSetWidthAuto);
        size(YGNodeStyleGetHeight, YGNodeStyleSetHeight, YGNodeStyleSetHeightPercent, YGNodeStyleSetHeightAuto);
        size(YGNodeStyleGetMinWidth, YGNodeStyleSetMinWidth, YGNodeStyleSetMinWidthPercent, nullptr);
        size(YGNodeStyleGetMinHeight, YGNodeStyleSetMinHeight, YGNodeStyleSetMinHeightPercent, nullptr);
        size(YGNodeStyleGetMaxWidth, YGNodeStyleSetMaxWidth, YGNodeStyleSetMaxWidthPercent, nullptr);
        size(YGNodeStyleGetMaxHeight, YGNodeStyleSetMaxHeight, YGNodeStyleSetMaxHeightPercent, nullptr);
        for (int i = YGEdgeLeft; i <= YGEdgeAll; i++) {
            YGEdge e = static_cast<YGEdge>(i);
            auto edge = [&](YGValue (*get)(YGNodeConstRef, YGEdge), void (*points)(YGNodeRef, YGEdge, float),
                            void (*percent)(YGNodeRef, YGEdge, float), void (*automatic)(YGNodeRef, YGEdge)) {
                length(get(n, e), [&](float v) { points(n, e, v); }, [&](float v) { percent(n, e, v); }, [&] { if (automatic) automatic(n, e); });
            };
            edge(YGNodeStyleGetPosition, YGNodeStyleSetPosition, YGNodeStyleSetPositionPercent, YGNodeStyleSetPositionAuto);
            edge(YGNodeStyleGetMargin, YGNodeStyleSetMargin, YGNodeStyleSetMarginPercent, YGNodeStyleSetMarginAuto);
            edge(YGNodeStyleGetPadding, YGNodeStyleSetPadding, YGNodeStyleSetPaddingPercent, nullptr);
            float border = YGNodeStyleGetBorder(n, e);
            io(border);
            if (loading_) YGNodeStyleSetBorder(n, e, border);
        }
        for (YGGutter g : {YGGutterColumn, YGGutterRow, YGGutterAll}) {
            float gap = YGNodeStyleGetGap(n, g);
            io(gap);
            if (loading_) YGNodeStyleSetGap(n, g, gap);
        }
    }
    void io(FlexItem& it) {
        io(it.type, it.order, it.asset, it.x, it.y, it.xscale, it.yscale, it.angle, it.colour, it.speed, it.index, it.speedType);
        io(it.name, it.text, it.variables, it.instanceId, it.createCode, it.preCreateCode, it.visible, it.stretchWidth);
        io(it.stretchHeight, it.tileH, it.tileV, it.keepAspect, it.anchor, it.shown, it.element);
    }
    // A panel, its number and those in it.
    FlexNode* panel(YGNodeRef yg) {
        int32_t id = loading_ ? 0 : UILayers::of(yg)->id;
        io(id);
        return loading_ ? rt_.ui->create(std::max(0, id)) : UILayers::of(yg);
    }
    void makePanels(FlexNode* n) {
        panelList_.push_back(n);
        uint32_t inside = count(YGNodeGetChildCount(n->yg));
        for (uint32_t i = 0; i < inside && ok_; i++) {
            FlexNode* child = panel(loading_ ? nullptr : YGNodeGetChild(n->yg, i));
            if (loading_) YGNodeInsertChild(n->yg, child->yg, i);
            makePanels(child);
        }
    }
    void uiLayers() {
        UILayers& ui = *rt_.ui;
        uint32_t n = count(ui.layers.size());
        io(ui.laidOut);
        if (loading_) {
            ui.layers.resize(n);
            ui.started_ = true;
        }
        for (auto& l : ui.layers) {
            l.root = panel(loading_ ? nullptr : l.root->yg);
            io(l.layer, l.x, l.y);
            makePanels(l.root);
            l.root->layerRoot = true;
        }
        for (size_t p = 0; p < panelList_.size() && ok_; p++) {
            FlexNode* f = panelList_[p];
            style(f->yg);
            io(f->name, f->named, f->data, f->hasFlex, f->flex, f->direction, f->clips, f->measure, f->measureSelf);
            uint32_t items = count(f->items.size());
            for (uint32_t i = 0; i < items && ok_; i++) {
                if (loading_) f->items.push_back(std::make_unique<FlexItem>());
                io(*f->items[i]);
            }
        }
    }
    void sequence(LayerElement& e) {
        SequenceStore::Playback p;
        if (!loading_) p = rt_.sequences->playback(e.id);
        io(p.head, p.lastHead, p.dir, p.speedScale, p.volume, p.paused, p.finished, p.hasPlayed);
        uint32_t n = count(p.instances.size());
        if (loading_) p.instances.resize(n);
        for (auto& i : p.instances) io(i.track, i.instance, i.owned);
        if (loading_) rt_.sequences->restore(e.id, e.sprite, p);
    }
    // The room's own particle systems start again; others belong to the game, which may still have them.
    void particles(LayerElement& e) {
        ParticleSystem* s = rt_.particles->system(e.instance);
        int32_t asset = s && !s->persistent ? s->asset : -1;
        io(asset);
        if (!loading_) return;
        if (asset >= 0) {
            e.instance = rt_.particles->instantiate(asset);
            s = rt_.particles->system(e.instance);
            if (s) s->persistent = false;
        }
        if (!s) {
            e.instance = -1;
            return;
        }
        s->layer = e.layer;
        s->element = e.id;
        if (Layer* l = rt_.layerById(e.layer)) s->depth = l->depth;
    }
    void io(Instance*& i) {
        if (loading_) i = new Instance();
        io(i->id, i->object, i->active, i->visible, i->solid, i->persistent, i->mouseOver);
        io(i->x, i->y, i->xprevious, i->yprevious, i->xstart, i->ystart, i->hspeed, i->vspeed, i->speed, i->direction);
        io(i->friction, i->gravity, i->gravityDirection, i->sprite, i->mask, i->imageIndex, i->imageSpeed);
        io(i->imageXscale, i->imageYscale, i->imageAngle, i->imageAlpha, i->imageBlend, i->depth, i->alarm);
        io(i->pathIndex, i->pathUsed, i->pathPosition, i->pathPositionPrevious, i->pathSpeed, i->pathScale);
        io(i->pathOrientation, i->pathEndAction, i->pathXStart, i->pathYStart);
        io(i->timelineIndex, i->timelinePosition, i->timelineSpeed, i->timelineRunning, i->timelineLoop);
        io(i->createOrder, i->withOrder, i->layer, i->layerElement, i->persistLayer, i->seqElement, i->inSequence);
        io(i->seqControlled, i->drawnBySequence, i->wasOutside, i->uiSpace);
        if (drawing_) io(i->drawnAt, i->drawOrder);
        variables(i->vars);
        if (!loading_) return;
        i->listDepth = i->depth;
        if (i->object < 0 || static_cast<size_t>(i->object) >= rt_.dw.objects.size()) ok_ = false;
        if (ok_) loaded_[i->id] = i;
    }
    // Bodies are made again from the objects' physics properties, then moved as they were.
    void physics(std::shared_ptr<PhysicsWorld>& w, std::vector<Instance*>& instances) {
        bool has = w != nullptr;
        io(has);
        if (!has) return;
        float scale = loading_ ? 1 : w->scale;
        b2Vec2 g = loading_ ? b2Vec2(0, 0) : w->world().GetGravity();
        io(scale, g.x, g.y);
        if (loading_) {
            w = std::make_shared<PhysicsWorld>(rt_, scale);
            w->setGravity(g.x, g.y);
        }
        io(w->iterations, w->updateSpeed, w->paused, w->lastTimeStep);
        for (Instance* i : instances) {
            bool body = i->physics != nullptr;
            io(body);
            if (!body) continue;
            if (loading_) w->buildBody(i);
            b2Body* b = i->physics ? i->physics->body : nullptr;
            b2Vec2 at = b ? b->GetPosition() : b2Vec2(0, 0), v = b ? b->GetLinearVelocity() : b2Vec2(0, 0);
            float angle = b ? b->GetAngle() : 0, spin = b ? b->GetAngularVelocity() : 0;
            bool awake = b && b->IsAwake(), on = b && b->IsActive();
            io(at.x, at.y, v.x, v.y, angle, spin, awake, on);
            if (!loading_ || !b) continue;
            b->SetTransform(at, angle);
            b->SetLinearVelocity(v);
            b->SetAngularVelocity(spin);
            b->SetAwake(awake);
            b->SetActive(on);
        }
    }
    void io(Runner::SavedRoom& r) {
        if (!loading_)
            r.instances.erase(std::remove_if(r.instances.begin(), r.instances.end(), [](Instance* i) { return i->destroyed; }),
                              r.instances.end());
        io(r.instances, r.tiles, r.roomCameras, r.views, r.backgrounds, r.layers);
        if (drawing_) {
            std::vector<int32_t> depths;
            std::vector<uint64_t> orders;
            for (auto& [depth, order] : r.depthLayers) depths.push_back(depth), orders.push_back(order);
            io(depths, orders);
            for (size_t d = 0; loading_ && d < depths.size() && d < orders.size(); d++) r.depthLayers[depths[d]] = orders[d];
        }
        uint32_t n = count(r.layerElements.size());
        if (loading_) {
            // Particle elements ask for their layer.
            std::vector<Layer> before = r.layers;
            rt_.layers.swap(before);
            for (uint32_t i = 0; i < n && ok_; i++) {
                LayerElement e;
                io(e);
                r.layerElements[e.id] = std::move(e);
            }
            rt_.layers.swap(before);
        } else {
            for (auto& [id, e] : r.layerElements) io(e);
        }
        physics(r.physics, r.instances);
    }

    // ---- all of it
    bool identity() {
        std::string name(rt_.dw.gen.name), saved = name;
        uint32_t own[4] = {rt_.dw.gen.gameId, static_cast<uint32_t>(rt_.dw.code.size()),
                           static_cast<uint32_t>(rt_.dw.strings.size()), static_cast<uint32_t>(rt_.dw.objects.size())};
        uint32_t theirs[4] = {own[0], own[1], own[2], own[3]};
        io(saved, theirs);
        return saved == name && std::equal(own, own + 4, theirs);
    }
    void all(bool withIdentity = true) {
        Runner& r = rt_;
        if (withIdentity) identity();
        uint32_t n = 0;
        if (r.ui) uiLayers();
        // Globals
        if (!loading_)
            for (auto& v : r.vm.globals_) n += !v.isUndefined();
        io(n);
        if (loading_) {
            for (auto& v : r.vm.globals_) v = Value();
            for (uint32_t i = 0; i < n && ok_; i++) {
                int32_t id = 0;
                Value v;
                variable(id);
                io(v);
                r.vm.globalVar(id) = v;
            }
        } else {
            for (size_t i = 0; i < r.vm.globals_.size(); i++) {
                if (r.vm.globals_[i].isUndefined()) continue;
                int32_t id = static_cast<int32_t>(i);
                variable(id);
                io(r.vm.globals_[i]);
            }
        }
        // Static variables, and which functions have set theirs up
        std::vector<Value> scopes;
        std::vector<int32_t> started(r.vm.staticInit_.begin(), r.vm.staticInit_.end());
        if (!loading_)
            for (auto& [code, v] : r.vm.staticScopes_) scopes.push_back(v);
        io(scopes, started);
        if (loading_) r.vm.staticInit_ = std::unordered_set<int32_t>(started.begin(), started.end());

        raw(&r.rng, sizeof r.rng);
        io(r.room, r.roomWidth, r.roomHeight, r.roomSpeed, r.roomPersistent, r.roomCaption, r.bgColor, r.bgShowColor);
        io(r.viewsEnabled, r.defaultCamera, r.gameSpeed, r.tileGlobalMask, r.score, r.lives, r.health);
        io(r.nextInstanceId, r.nextLayerId, r.nextElementId, r.nextTileId, r.layerOrder, r.createCounter, r.withCounter);
        if (drawing_) io(r.frontOrder);
        io(r.cameras);

        Runner::SavedRoom now;
        if (!loading_) {
            for (Instance* i : r.instances)
                if (!i->destroyed) now.instances.push_back(i);
            now.tiles = r.tiles;
            now.layers = r.layers;
            now.layerElements = r.layerElements;
            now.depthLayers = r.depthLayers;
            now.roomCameras = r.roomCameras;
            now.views = r.views;
            now.backgrounds = r.backgrounds;
            now.physics = r.physics;
        }
        io(now);
        n = count(r.savedRooms.size());
        if (loading_) {
            for (uint32_t i = 0; i < n && ok_; i++) {
                int32_t room = 0;
                io(room);
                io(r.savedRooms[room]);
            }
        } else {
            for (auto& [room, saved] : r.savedRooms) {
                int32_t id = room;
                io(id, saved);
            }
        }
        contents();
        if (!loading_) return;
        r.instances = std::move(now.instances);
        r.tiles = std::move(now.tiles);
        r.layers = std::move(now.layers);
        r.layerElements = std::move(now.layerElements);
        r.depthLayers = std::move(now.depthLayers);
        r.roomCameras = std::move(now.roomCameras);
        r.views = now.views;
        r.backgrounds = now.backgrounds;
        r.physics = std::move(now.physics);
    }
    // The state so far goes, without any events.
    void clear() {
        Runner& r = rt_;
        r.sequences->roomEnd(false);
        r.particles->roomEnd();
        std::vector<Instance*> gone;
        gone.swap(r.instances);
        for (Instance* i : gone) r.freeInstance(i);
        r.physics.reset();
        for (auto& [room, s] : r.savedRooms) {
            s.physics.reset();
            for (Instance* i : s.instances) delete i;
        }
        r.savedRooms.clear();
        r.layers.clear();
        r.layerElements.clear();
        r.depthLayers.clear();
        r.unsettled.clear();
        if (r.ui) r.ui->reset();
        r.pendingRoom = -1;
        r.restartPending = false;
    }
    void finish() {
        Runner& r = rt_;
        for (Instance* i : r.instances) {
            r.byId[i->id] = i;
            r.byObject[i->object].push_back(i);
        }
        if (r.gfx) r.gfx->onRoomStart();
        if (r.ui && r.gfx && r.ui->laidOut)  // the next step may ask for a panel's place before anything is drawn
            for (auto& u : r.ui->layers) r.ui->layOutNow(u);
        r.prefetchRoomTextures();
    }

    Runner& rt_;
    bool loading_, ok_ = true, drawing_ = true;
    std::vector<uint8_t> out_;
    const uint8_t* in_ = nullptr;
    size_t size_ = 0, at_ = 0;
    std::unordered_map<const GMObject*, int32_t> scopes_;  // static structs -> their function
    std::unordered_map<const void*, uint32_t> seen_;
    std::vector<FlexNode*> panelList_;
    std::vector<Value> arrays_, structs_, methods_;
    std::unordered_map<int32_t, uint32_t> varIndex_;
    std::vector<int32_t> varIds_;
    std::unordered_map<int32_t, Instance*> loaded_;
};

// At the end of the step, as a room change: nothing of the old state may be running.
void Runner::loadSavedState() {
    std::vector<uint8_t> bytes;
    bytes.swap(pendingState);
    SaveState::load(*this, bytes);
}

static void requestLoad(Runner& rt, const std::vector<uint8_t>& bytes, const char* what) {
    if (SaveState::usable(rt, bytes)) rt.pendingState = bytes;
    else rt.log("%s: not a save of this version of the game made with gmRunner", what);
}

GMFN(game_save) {  // (filename)
    std::vector<uint8_t> bytes = SaveState::save(rt);
    if (FILE* f = std::fopen(rt.files->writePath(S(0)).c_str(), "wb")) {
        std::fwrite(bytes.data(), 1, bytes.size(), f);
        std::fclose(f);
    } else {
        rt.log("game_save: can't write %s", S(0).c_str());
    }
    return Value();
}
GMFN(game_load) {  // (filename)
    std::vector<uint8_t> bytes;
    if (FILE* f = std::fopen(rt.files->readPath(S(0)).c_str(), "rb")) {
        char part[65536];
        size_t n;
        while ((n = std::fread(part, 1, sizeof part, f)) > 0) bytes.insert(bytes.end(), part, part + n);
        std::fclose(f);
    }
    requestLoad(rt, bytes, "game_load");
    return Value();
}
GMFN(game_save_buffer) {  // (buffer): from its start, growing it as needed
    std::vector<uint8_t>* b = bufferBytes(I(0));
    if (!b) return Value();
    std::vector<uint8_t> bytes = SaveState::save(rt);
    if (b->size() < bytes.size()) b->resize(bytes.size());
    std::copy(bytes.begin(), bytes.end(), b->begin());
    bufferSeek(I(0), bytes.size());
    return Value();
}
GMFN(game_load_buffer) {  // (buffer)
    if (std::vector<uint8_t>* b = bufferBytes(I(0))) requestLoad(rt, *b, "game_load_buffer");
    return Value();
}

void registerSaveStateBuiltins(Runner& rt) {
    GMREG(game_save); GMREG(game_load); GMREG(game_save_buffer); GMREG(game_load_buffer);
}

}  // namespace gm
