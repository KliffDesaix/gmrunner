// Flex panels and UI layers, after GameMaker's (GMYoga.js of the HTML5 runner): the layout is
// Yoga's; a leaf panel is as big as the biggest thing in it unless it says otherwise.
#include "UILayers.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <map>

#include "Builtins.h"
#include "Graphics.h"
#include "Sequences.h"
#include "Stores.h"

namespace gm {
namespace {

using Names = std::vector<std::pair<const char*, int>>;
const Names kAlign = {{"auto", 0}, {"flex-start", 1}, {"center", 2}, {"flex-end", 3}, {"stretch", 4}, {"baseline", 5},
                      {"space-between", 6}, {"space-around", 7}, {"space-evenly", 8}, {"initial", 4}};
const Names kJustify = {{"flex-start", 0}, {"center", 1}, {"flex-end", 2}, {"space-between", 3}, {"space-around", 4}, {"space-evenly", 5}};
const Names kPositionType = {{"static", 0}, {"relative", 1}, {"absolute", 2}};
const Names kWrap = {{"no-wrap", 0}, {"wrap", 1}, {"wrap-reverse", 2}, {"initial", 0}};
const Names kDisplay = {{"flex", 0}, {"none", 1}};
const Names kFlexDirection = {{"column", 0}, {"column-reverse", 1}, {"row", 2}, {"row-reverse", 3}};
const Names kDirection = {{"ltr", 1}, {"rtl", 2}, {"inherit", 0}};
const Names kAnchor = {{"TopLeft", 0}, {"TopCentre", 1}, {"TopRight", 2}, {"MiddleLeft", 3}, {"MiddleCentre", 4},
                       {"MiddleRight", 5}, {"BottomLeft", 6}, {"BottomCentre", 7}, {"BottomRight", 8}};

int named(const Names& names, const std::string& text) {
    for (auto& [name, value] : names)
        if (text == name) return value;
    return -1;
}
const char* nameOf(const Names& names, int value) {
    for (auto& [name, v] : names)
        if (v == value) return name;
    return "";
}

// A length: a number, "50%" or "auto".
YGValue lengthOf(const Value& v) {
    if (!v.isString()) return {static_cast<float>(v.num()), YGUnitPoint};
    const std::string& s = v.str();
    if (s == "auto") return {YGUndefined, YGUnitAuto};
    return {static_cast<float>(std::strtod(s.c_str(), nullptr)), !s.empty() && s.back() == '%' ? YGUnitPercent : YGUnitPoint};
}

using SetLength = void (*)(YGNodeRef, float);
void setLength(YGNodeRef n, const YGValue& v, SetLength points, SetLength percent, void (*automatic)(YGNodeRef) = nullptr) {
    if (v.unit == YGUnitPoint) points(n, v.value);
    else if (v.unit == YGUnitPercent) percent(n, v.value);
    else if (v.unit == YGUnitAuto && automatic) automatic(n);
}
using SetEdge = void (*)(YGNodeRef, YGEdge, float);
void setEdge(YGNodeRef n, YGEdge edge, const YGValue& v, SetEdge points, SetEdge percent, void (*automatic)(YGNodeRef, YGEdge) = nullptr) {
    if (v.unit == YGUnitPoint) points(n, edge, v.value);
    else if (v.unit == YGUnitPercent) percent(n, edge, v.value);
    else if (v.unit == YGUnitAuto && automatic) automatic(n, edge);
}

const std::map<std::string, YGEdge>& edges() {
    static const std::map<std::string, YGEdge> all = {
        {"Left", YGEdgeLeft}, {"Top", YGEdgeTop}, {"Right", YGEdgeRight}, {"Bottom", YGEdgeBottom}, {"Start", YGEdgeStart},
        {"End", YGEdgeEnd}, {"Horizontal", YGEdgeHorizontal}, {"Vertical", YGEdgeVertical}, {"", YGEdgeAll}};
    return all;
}
// "marginLeft" with prefix "margin": the left edge.
bool edgeKey(const std::string& key, const char* prefix, YGEdge& edge) {
    size_t n = std::char_traits<char>::length(prefix);
    if (key.compare(0, n, prefix) != 0) return false;
    auto it = edges().find(key.substr(n));
    if (it == edges().end()) return false;
    edge = it->second;
    return true;
}

// The size an element of size w, h gets in a box: stretched to its width and height, or as big as
// fits in it.
void stretch(double& w, double& h, double boxW, double boxH, const FlexItem& it) {
    double aspect = h != 0 ? w / h : 1;
    if (it.stretchWidth) w = boxW;
    if (it.stretchHeight) h = boxH;
    if (!it.keepAspect || aspect == 0) return;
    double fitW = h * aspect, fitH = w / aspect;
    if (it.stretchWidth && it.stretchHeight) {
        if (fitW < w) w = fitW;
        else h = fitH;
    } else if (it.stretchWidth) {
        h = fitH;
    } else if (it.stretchHeight) {
        w = fitW;
    }
}

}  // namespace

UILayers::UILayers(Runner& rt) : rt_(rt) { config = YGConfigNew(); }

UILayers::~UILayers() {
    for (FlexNode* n : nodes_) {
        YGNodeFinalize(n->yg);
        delete n;
    }
    YGConfigFree(config);
}

// ---- panels

FlexNode* UILayers::create(int32_t id) {
    FlexNode* n = new FlexNode();
    if (id > 0) {  // from a save: a panel that has the number now gets another
        if (auto it = byId_.find(id); it != byId_.end()) {
            it->second->id = nextId_;
            byId_[nextId_++] = it->second;
        }
        nextId_ = std::max(nextId_, id + 1);
    }
    n->id = id > 0 ? id : nextId_++;
    byId_[n->id] = n;
    n->yg = YGNodeNewWithConfig(config);
    YGNodeSetContext(n->yg, n);
    nodes_.insert(n);
    return n;
}

FlexNode* UILayers::nodeOf(const Value& v) const {
    if (v.type() != VT::Ref || v.refKind() != RefKind::FlexPanel) return nullptr;
    auto it = byId_.find(v.toInt());
    return it == byId_.end() ? nullptr : it->second;
}

void UILayers::destroy(FlexNode* n, bool recursive) {
    if (n->layerRoot) return rt_.vm.error("The root node of a UI layer cannot be deleted");
    for (auto& it : n->items)
        if (it->element >= 0) rt_.removeLayerElement(it->element, true);
    std::vector<FlexNode*> children;
    for (size_t i = 0; i < YGNodeGetChildCount(n->yg); i++) children.push_back(of(YGNodeGetChild(n->yg, i)));
    YGNodeFree(n->yg);
    nodes_.erase(n);
    byId_.erase(n->id);
    delete n;
    if (recursive)
        for (FlexNode* c : children)
            if (nodes_.count(c)) destroy(c, true);
}

void UILayers::fill(FlexNode* n, const Value& description) {
    Value v = description;
    if (v.isString()) {
        bool ok = false;
        v = jsonToValue(rt_, v.str(), ok);
        if (!ok) return rt_.vm.error("flexpanel_create_node: invalid JSON");
    }
    if (!v.obj() || !v.obj()->inst) return;
    Value items;
    bool hide = false;
    std::vector<std::pair<std::string, Value>> members;
    v.obj()->inst->vars.forEachInOrder([&](int32_t id, const Value& m) { members.push_back({std::string(rt_.vm.varName(id)), m}); });
    for (auto& [key, value] : members) apply(n, key, value, items, hide);
    if (items.arr()) addItems(n, items);
    if (hide) setShown(n, false);
}

void UILayers::apply(FlexNode* n, const std::string& key, const Value& v, Value& items, bool& hide) {
    YGNodeRef yg = n->yg;
    float num = v.isNumeric() ? static_cast<float>(v.num()) : 0;
    auto choice = [&](const Names& names) { return v.isString() ? named(names, v.str()) : v.toInt(); };
    int c;
    YGEdge edge;
    if (key == "nodes") {
        YGNodeRemoveAllChildren(yg);
        if (const GMArray* a = v.arr(); a && !a->rows.empty()) {
            std::vector<Value> children = a->rows[0];
            for (const Value& child : children) {
                FlexNode* k = create();
                YGNodeInsertChild(yg, k->yg, YGNodeGetChildCount(yg));
                fill(k, child);
            }
        }
    } else if (key == "layerElements") {
        items = v;
    } else if (key == "name") {
        n->name = v.toString();
        n->named = true;
    } else if (key == "data") {
        n->data = v;
    } else if (key == "alignContent") {
        if ((c = choice(kAlign)) >= 0) YGNodeStyleSetAlignContent(yg, static_cast<YGAlign>(c));
    } else if (key == "alignItems") {
        if ((c = choice(kAlign)) >= 0) YGNodeStyleSetAlignItems(yg, static_cast<YGAlign>(c));
    } else if (key == "alignSelf") {
        if ((c = choice(kAlign)) >= 0) YGNodeStyleSetAlignSelf(yg, static_cast<YGAlign>(c));
    } else if (key == "justifyContent") {
        if ((c = choice(kJustify)) >= 0) YGNodeStyleSetJustifyContent(yg, static_cast<YGJustify>(c));
    } else if (key == "flexDirection") {
        if ((c = choice(kFlexDirection)) >= 0) YGNodeStyleSetFlexDirection(yg, static_cast<YGFlexDirection>(c));
    } else if (key == "flexWrap") {
        if ((c = choice(kWrap)) >= 0) YGNodeStyleSetFlexWrap(yg, static_cast<YGWrap>(c));
    } else if (key == "position" || key == "positionType") {
        if ((c = choice(kPositionType)) >= 0) YGNodeStyleSetPositionType(yg, static_cast<YGPositionType>(c));
    } else if (key == "direction") {  // used by flexpanel_calculate_layout's caller, not by the panel itself
        n->direction = choice(kDirection);
    } else if (key == "display") {
        c = choice(kDisplay);
        if (c >= 0) YGNodeStyleSetDisplay(yg, static_cast<YGDisplay>(c));
        hide = c == YGDisplayNone;
    } else if (key == "aspectRatio") {
        YGNodeStyleSetAspectRatio(yg, num);
    } else if (key == "flex") {
        YGNodeStyleSetFlex(yg, num);
        n->hasFlex = true;
        n->flex = num;
    } else if (key == "flexGrow") {
        YGNodeStyleSetFlexGrow(yg, num);
    } else if (key == "flexShrink") {
        YGNodeStyleSetFlexShrink(yg, num);
    } else if (key == "flexBasis") {
        setLength(yg, lengthOf(v), YGNodeStyleSetFlexBasis, YGNodeStyleSetFlexBasisPercent, YGNodeStyleSetFlexBasisAuto);
    } else if (key == "gap") {
        YGNodeStyleSetGap(yg, YGGutterAll, num);
    } else if (key == "gapColumn" || key == "columnGap") {
        YGNodeStyleSetGap(yg, YGGutterColumn, num);
    } else if (key == "gapRow" || key == "rowGap") {
        YGNodeStyleSetGap(yg, YGGutterRow, num);
    } else if (key == "clipContent") {
        n->clips = v.truthy();
    } else if (key == "width") {
        setLength(yg, lengthOf(v), YGNodeStyleSetWidth, YGNodeStyleSetWidthPercent, YGNodeStyleSetWidthAuto);
    } else if (key == "height") {
        setLength(yg, lengthOf(v), YGNodeStyleSetHeight, YGNodeStyleSetHeightPercent, YGNodeStyleSetHeightAuto);
    } else if (key == "minWidth") {
        setLength(yg, lengthOf(v), YGNodeStyleSetMinWidth, YGNodeStyleSetMinWidthPercent);
    } else if (key == "minHeight") {
        setLength(yg, lengthOf(v), YGNodeStyleSetMinHeight, YGNodeStyleSetMinHeightPercent);
    } else if (key == "maxWidth") {
        setLength(yg, lengthOf(v), YGNodeStyleSetMaxWidth, YGNodeStyleSetMaxWidthPercent);
    } else if (key == "maxHeight") {
        setLength(yg, lengthOf(v), YGNodeStyleSetMaxHeight, YGNodeStyleSetMaxHeightPercent);
    } else if (key == "marginInline") {
        for (YGEdge e : {YGEdgeLeft, YGEdgeRight}) setEdge(yg, e, lengthOf(v), YGNodeStyleSetMargin, YGNodeStyleSetMarginPercent, YGNodeStyleSetMarginAuto);
    } else if (edgeKey(key, "margin", edge)) {  // "auto" is 0 here: only the function sets it
        YGValue margin = lengthOf(v);
        if (margin.unit == YGUnitAuto) margin = {0, YGUnitPoint};
        setEdge(yg, edge, margin, YGNodeStyleSetMargin, YGNodeStyleSetMarginPercent);
    } else if (edgeKey(key, "padding", edge)) {
        setEdge(yg, edge, lengthOf(v), YGNodeStyleSetPadding, YGNodeStyleSetPaddingPercent);
    } else if (key == "borderWidth") {
        YGNodeStyleSetBorder(yg, YGEdgeAll, num);
    } else if (edgeKey(key, "border", edge)) {
        YGNodeStyleSetBorder(yg, edge, num);
    } else if (!key.empty()) {  // left, right, top, bottom, start, end, horizontal, vertical; positionLeft ...
        std::string side = key;
        if (side.compare(0, 8, "position") == 0) side = side.substr(8);
        else side[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(side[0])));
        if (!side.empty() && edgeKey(side, "", edge))
            setEdge(yg, edge, lengthOf(v), YGNodeStyleSetPosition, YGNodeStyleSetPositionPercent, YGNodeStyleSetPositionAuto);
    }
}

// layerElements: what goes on the UI layer the panel is put in.
void UILayers::addItems(FlexNode* n, const Value& list) {
    if (n->clips < 0) n->clips = 0;
    n->items.clear();
    if (!list.arr() || list.arr()->rows.empty()) return;
    std::vector<Value> all = list.arr()->rows[0];
    for (const Value& e : all) {
        if (!e.obj() || !e.obj()->inst) continue;
        Instance* s = e.obj()->inst;
        auto get = [&](const std::string& name) { return rt_.vm.getInstanceVar(s, rt_.vm.varIdForName(name)); };
        auto num = [&](const std::string& name, double def) {
            Value v = get(name);
            return v.isUndefined() ? def : v.num();
        };
        // GameMaker's manual and its HTML5 runner disagree on the names of these.
        auto flag = [&](const char* name, const char* other, bool def) {
            Value v = get(name);
            if (v.isUndefined()) v = get(other);
            return v.isUndefined() ? def : v.truthy();
        };
        std::string type = get("type").toString(), p;
        auto it = std::make_unique<FlexItem>();
        if (type == "Instance") it->type = ElementType::Instance, p = "instance";
        else if (type == "Sprite") it->type = ElementType::Sprite, p = "sprite";
        else if (type == "Sequence") it->type = ElementType::Sequence, p = "sequence";
        else if (type == "Text") it->type = ElementType::Text, p = "text";
        else continue;
        it->order = num("elementOrder", 0);
        it->asset = static_cast<int32_t>(num(p + (p == "instance" ? "ObjectIndex" : p == "text" ? "FontIndex" : "Index"), -1));
        it->x = num(p + "OffsetX", 0);
        it->y = num(p + "OffsetY", 0);
        it->xscale = num(p + "ScaleX", 1);
        it->yscale = num(p + "ScaleY", 1);
        it->angle = num(p + "Angle", 0);
        it->colour = static_cast<uint32_t>(static_cast<int64_t>(num(p + "Colour", 4294967295.0)));
        it->speed = num(p + "ImageSpeed", 1);
        it->index = num(p + (p == "sequence" ? "HeadPosition" : "ImageIndex"), 0);
        it->speedType = num(p + "SpeedType", 0);
        if (p == "instance") {
            it->variables = get("instanceVariables");
        } else if (p == "text") {
            TextElement& t = it->text;
            t.text = get("textText").isUndefined() ? std::string() : get("textText").toString();
            t.font = it->asset;
            t.originX = num("textOriginX", 0);
            t.originY = num("textOriginY", 0);
            t.origin = static_cast<int>(num("textOrigin", 0));
            int align = static_cast<int>(num("textAlignment", 0));
            t.halign = align & 0xFF;
            t.valign = align >> 8 & 0xFF;
            t.charSpacing = num("textCharacterSpacing", 0);
            t.lineSpacing = num("textLineSpacing", 0);
            t.paragraphSpacing = num("textParagraphSpacing", 0);
            t.frameW = num("textFrameWidth", 0);
            t.frameH = num("textFrameHeight", 0);
            t.wrap = flag("textWrap", "textWrap", false);
            t.wrapMode = static_cast<int>(num("textWrapMode", 0));
        }
        it->visible = flag("flexVisible", "flexVisible", true);
        Value anchor = get("flexAnchor");
        if (anchor.isString()) it->anchor = std::max(0, named(kAnchor, anchor.str()));
        it->stretchWidth = flag("flexStretchWidth", "stretchWidth", false);
        it->stretchHeight = flag("flexStretchHeight", "stretchHeight", false);
        it->tileH = flag("flexTileHorizontal", "tileHorizontal", false);
        it->tileV = flag("flexTileVertical", "tileVertical", false);
        it->keepAspect = flag("flexStretchKeepAspect", "keepAspect", false);
        n->items.push_back(std::move(it));
    }
}

static YGNodeRef rootOf(YGNodeRef n) {
    while (YGNodeRef p = YGNodeGetParent(n)) n = p;
    return n;
}

void UILayers::insertChild(FlexNode* parent, FlexNode* child, int index) {
    if (YGNodeGetChildCount(parent->yg) == 0) YGNodeSetMeasureFunc(parent->yg, nullptr);  // a panel with panels has none
    if (YGNodeRef old = YGNodeGetParent(child->yg)) YGNodeRemoveChild(old, child->yg);
    size_t count = YGNodeGetChildCount(parent->yg);
    YGNodeInsertChild(parent->yg, child->yg, std::min(count, static_cast<size_t>(std::max(0, index))));

    FlexNode* root = of(rootOf(parent->yg));
    if (!root->layerRoot) return;
    // Into a UI layer: what's in the panel comes to life.
    for (UILayer& L : layers)
        if (L.root == root) {
            createItems(child, L.layer, nullptr);
            if (UILayer* now = byLayer(L.layer)) layOutNow(*now);
            return;
        }
}

YGSize UILayers::measureCallback(YGNodeConstRef node, float w, YGMeasureMode wm, float h, YGMeasureMode hm) {
    FlexNode* n = of(node);
    Runner& rt = *static_cast<Runner*>(YGConfigGetContext(YGNodeGetConfig(const_cast<YGNodeRef>(node))));
    Instance* self = rt.findForAccess(n->measureSelf);
    if (!self) self = &rt.globalSelf;
    Value args[4] = {Value(static_cast<double>(w)), Value(static_cast<double>(wm)), Value(static_cast<double>(h)), Value(static_cast<double>(hm))};
    Value fn = n->measure;
    Value r = rt.vm.callValue(fn, self, self, 4, args);
    YGSize size{0, 0};
    if (r.obj() && r.obj()->inst) {
        size.width = static_cast<float>(rt.vm.getInstanceVar(r.obj()->inst, rt.vm.varIdForName("width")).num());
        size.height = static_cast<float>(rt.vm.getInstanceVar(r.obj()->inst, rt.vm.varIdForName("height")).num());
    }
    return size;
}

void UILayers::setMeasure(FlexNode* n, const Value& function, Instance* self) {
    if (YGNodeGetChildCount(n->yg) != 0) return rt_.vm.error("Unable to set measure function on flexpanel node");
    n->measure = function;
    n->measureSelf = self ? self->id : -1;
    YGConfigSetContext(config, &rt_);
    YGNodeSetMeasureFunc(n->yg, function.isUndefined() ? nullptr : measureCallback);
    if (YGNodeHasMeasureFunc(n->yg)) YGNodeMarkDirty(n->yg);
}

void UILayers::setShown(FlexNode* n, bool shown) {
    for (auto& it : n->items) {
        it->shown = shown;
        if (LayerElement* e = rt_.elementById(it->element)) e->hidden = !(shown && it->visible);
    }
    for (size_t i = 0; i < YGNodeGetChildCount(n->yg); i++) setShown(of(YGNodeGetChild(n->yg, i)), shown);
}

static void markLeavesDirty(YGNodeRef n) {
    if (YGNodeHasMeasureFunc(n)) YGNodeMarkDirty(n);
    for (size_t i = 0; i < YGNodeGetChildCount(n); i++) markLeavesDirty(YGNodeGetChild(n, i));
}

void UILayers::calculate(FlexNode* n, float width, float height, int direction, bool allAgain) {
    if (allAgain) markLeavesDirty(n->yg);
    YGNodeCalculateLayout(n->yg, width, height, static_cast<YGDirection>(direction));
}

// ---- describing a panel

Value UILayers::describe(FlexNode* n) {
    Value st = rt_.vm.newStruct(nullptr);
    auto put = [&](const std::string& name, const Value& v) { rt_.vm.setInstanceVar(st.obj()->inst, rt_.vm.varIdForName(name), v); };
    auto number = [&](const std::string& name, float v) {
        if (!std::isnan(v)) put(name, Value(static_cast<double>(v)));
    };
    auto length = [&](const std::string& name, const YGValue& v) {
        if (std::isnan(v.value)) return;
        if (v.unit == YGUnitPoint) put(name, Value(static_cast<double>(v.value)));
        else if (v.unit == YGUnitPercent) put(name, Value(Value(static_cast<double>(v.value)).toString() + "%"));
        else if (v.unit == YGUnitAuto) put(name, Value("auto"));
    };
    auto choice = [&](const std::string& name, int v, int def, const Names& names) {
        if (v != def) put(name, Value(nameOf(names, v)));
    };
    YGNodeRef yg = n->yg;
    choice("alignContent", YGNodeStyleGetAlignContent(yg), YGAlignFlexStart, kAlign);
    choice("alignItems", YGNodeStyleGetAlignItems(yg), YGAlignStretch, kAlign);
    choice("alignSelf", YGNodeStyleGetAlignSelf(yg), YGAlignAuto, kAlign);
    number("aspectRatio", YGNodeStyleGetAspectRatio(yg));
    choice("display", YGNodeStyleGetDisplay(yg), YGDisplayFlex, kDisplay);
    if (n->hasFlex) number("flex", n->flex);
    if (YGNodeStyleGetFlexGrow(yg) != 0) number("flexGrow", YGNodeStyleGetFlexGrow(yg));
    if (YGNodeStyleGetFlexShrink(yg) != 0) number("flexShrink", YGNodeStyleGetFlexShrink(yg));
    length("flexBasis", YGNodeStyleGetFlexBasis(yg));
    choice("flexDirection", YGNodeStyleGetFlexDirection(yg), YGFlexDirectionColumn, kFlexDirection);
    choice("flexWrap", YGNodeStyleGetFlexWrap(yg), YGWrapNoWrap, kWrap);
    number("gapColumn", YGNodeStyleGetGap(yg, YGGutterColumn));
    number("gapRow", YGNodeStyleGetGap(yg, YGGutterRow));
    number("gap", YGNodeStyleGetGap(yg, YGGutterAll));
    choice("justifyContent", YGNodeStyleGetJustifyContent(yg), YGJustifyFlexStart, kJustify);
    if (n->direction >= 0) put("direction", Value(nameOf(kDirection, n->direction)));
    for (auto& [side, edge] : edges()) {
        length("margin" + side, YGNodeStyleGetMargin(yg, edge));
        length("padding" + side, YGNodeStyleGetPadding(yg, edge));
        number("border" + side, YGNodeStyleGetBorder(yg, edge));
        if (side.empty()) continue;
        std::string lower = side;
        lower[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(lower[0])));
        length(lower, YGNodeStyleGetPosition(yg, edge));
    }
    choice("positionType", YGNodeStyleGetPositionType(yg), YGPositionTypeRelative, kPositionType);
    length("minWidth", YGNodeStyleGetMinWidth(yg));
    length("maxWidth", YGNodeStyleGetMaxWidth(yg));
    length("minHeight", YGNodeStyleGetMinHeight(yg));
    length("maxHeight", YGNodeStyleGetMaxHeight(yg));
    length("width", YGNodeStyleGetWidth(yg));
    length("height", YGNodeStyleGetHeight(yg));
    if (n->named) put("name", Value(n->name));
    if (!n->data.isUndefined()) put("data", n->data);
    auto list = [&](const char* name, std::vector<Value> values) {
        Value arr = Value::newArray();
        arr.writableArray()->rows.push_back(std::move(values));
        put(name, arr);
    };
    if (size_t count = YGNodeGetChildCount(yg)) {
        std::vector<Value> children;
        for (size_t i = 0; i < count; i++) children.push_back(describe(of(YGNodeGetChild(yg, i))));
        list("nodes", std::move(children));
    }
    if (n->clips < 0) return st;  // neither clipContent nor layerElements has been given
    put("clipContent", Value::boolean(n->clips != 0));

    std::vector<Value> items;
    for (auto& it : n->items) {
        Value item = rt_.vm.newStruct(nullptr);
        std::string p = it->type == ElementType::Instance ? "instance" : it->type == ElementType::Sprite ? "sprite"
                      : it->type == ElementType::Sequence ? "sequence" : "text";
        auto set = [&](const std::string& name, const Value& v) {
            rt_.vm.setInstanceVar(item.obj()->inst, rt_.vm.varIdForName(name), v);
        };
        auto num = [&](const std::string& name, double v) { set(p + name, Value(v)); };
        const LayerElement* e = rt_.elementById(it->element);
        set("type", Value(p == "instance" ? "Instance" : p == "sprite" ? "Sprite" : p == "sequence" ? "Sequence" : "Text"));
        set("elementOrder", Value(it->order));
        num("OffsetX", it->x);
        num("OffsetY", it->y);
        num("ScaleX", it->xscale);
        num("ScaleY", it->yscale);
        num("Colour", static_cast<double>(static_cast<int32_t>(it->colour)));
        num("Angle", it->angle);
        if (p != "text") num("ImageSpeed", it->speed);
        if (p == "sequence") num("HeadPosition", it->index);
        else if (p != "text") num("ImageIndex", it->index);
        if (p == "sprite" || p == "sequence") num("SpeedType", it->speedType);
        if (p == "instance") {
            set("instanceObjectIndex", refV(RefKind::Object, it->asset));
            set("instanceId", refV(RefKind::Instance, e ? e->instance : -4));
            Value vars = it->variables;
            if (vars.isUndefined() && it->preCreateCode >= 0) {  // the variables set in the room editor
                vars = rt_.vm.newStruct(nullptr);
                rt_.vm.run(it->preCreateCode, vars.obj()->inst, vars.obj()->inst);
            }
            set("instanceVariables", vars.isUndefined() ? rt_.vm.newStruct(nullptr) : vars);
        } else if (p == "sprite") {
            set("spriteIndex", refV(RefKind::Sprite, it->asset));
        } else if (p == "sequence") {
            set("sequenceIndex", refV(RefKind::Sequence, it->asset));
        } else {
            const TextElement& t = it->text;
            set("textFontIndex", refV(RefKind::Font, it->asset));
            set("textText", Value(t.text));
            num("OriginX", t.originX);
            num("OriginY", t.originY);
            num("Origin", t.origin);
            num("Alignment", t.halign | t.valign << 8);
            num("CharacterSpacing", t.charSpacing);
            num("LineSpacing", t.lineSpacing);
            num("ParagraphSpacing", t.paragraphSpacing);
            num("FrameWidth", t.frameW);
            num("FrameHeight", t.frameH);
            set("textWrap", Value::boolean(t.wrap));
            num("WrapMode", t.wrapMode);
        }
        set("flexVisible", Value::boolean(it->visible));
        set("flexAnchor", Value(nameOf(kAnchor, it->anchor)));
        set("flexStretchWidth", Value::boolean(it->stretchWidth));
        set("flexStretchHeight", Value::boolean(it->stretchHeight));
        set("flexTileHorizontal", Value::boolean(it->tileH));
        set("flexTileVertical", Value::boolean(it->tileV));
        set("flexStretchKeepAspect", Value::boolean(it->keepAspect));
        set("elementId", Value(static_cast<double>(e ? it->element : -1)));
        items.push_back(item);
    }
    list("layerElements", std::move(items));
    return st;
}

// ---- UI layers

UILayers::UILayer* UILayers::byLayer(int32_t id) {
    for (UILayer& L : layers)
        if (L.layer == id) return &L;
    return nullptr;
}
UILayers::UILayer* UILayers::byName(const std::string& name) {
    for (UILayer& L : layers)
        if (const Layer* l = rt_.layerById(L.layer); l && l->name == name) return &L;
    return nullptr;
}

FlexItem* UILayers::itemOf(const LayerElement& e) {
    std::vector<FlexNode*> todo;
    if (UILayer* L = byLayer(e.layer)) todo.push_back(L->root);
    while (!todo.empty()) {
        FlexNode* n = todo.back();
        todo.pop_back();
        for (auto& it : n->items)
            if (it->element == e.id) return it.get();
        for (size_t i = 0; i < YGNodeGetChildCount(n->yg); i++) todo.push_back(of(YGNodeGetChild(n->yg, i)));
    }
    return nullptr;
}

void UILayers::fromRoomEditor(FlexNode* n, const UINode& d, double& order) {
    YGNodeRef yg = n->yg;
    auto value = [](const FlexValue& v) { return YGValue{v.value, static_cast<YGUnit>(v.unit)}; };
    static const YGEdge sides[4] = {YGEdgeLeft, YGEdgeRight, YGEdgeTop, YGEdgeBottom};
    n->name = std::string(d.name);
    n->named = true;
    if (d.type == UINode::UILayer) {
        n->direction = d.direction;
        n->clips = 0;
    } else {
        if (d.direction != 0) n->direction = d.direction;
        setLength(yg, value(d.width), YGNodeStyleSetWidth, YGNodeStyleSetWidthPercent, YGNodeStyleSetWidthAuto);
        setLength(yg, value(d.height), YGNodeStyleSetHeight, YGNodeStyleSetHeightPercent, YGNodeStyleSetHeightAuto);
        setLength(yg, value(d.minWidth), YGNodeStyleSetMinWidth, YGNodeStyleSetMinWidthPercent);
        setLength(yg, value(d.minHeight), YGNodeStyleSetMinHeight, YGNodeStyleSetMinHeightPercent);
        setLength(yg, value(d.maxWidth), YGNodeStyleSetMaxWidth, YGNodeStyleSetMaxWidthPercent);
        setLength(yg, value(d.maxHeight), YGNodeStyleSetMaxHeight, YGNodeStyleSetMaxHeightPercent);
        for (int i = 0; i < 4; i++) {
            setEdge(yg, sides[i], value(d.position[i]), YGNodeStyleSetPosition, YGNodeStyleSetPositionPercent, YGNodeStyleSetPositionAuto);
            setEdge(yg, sides[i], value(d.margin[i]), YGNodeStyleSetMargin, YGNodeStyleSetMarginPercent, YGNodeStyleSetMarginAuto);
        }
        n->clips = d.clips;
        YGNodeStyleSetPositionType(yg, static_cast<YGPositionType>(d.positionType));
        YGNodeStyleSetAlignSelf(yg, static_cast<YGAlign>(d.alignSelf));
        YGNodeStyleSetFlexGrow(yg, d.flexGrow);
        YGNodeStyleSetFlexShrink(yg, d.flexShrink);
    }
    YGNodeStyleSetAlignItems(yg, static_cast<YGAlign>(d.alignItems));
    YGNodeStyleSetFlexDirection(yg, static_cast<YGFlexDirection>(d.flexDirection));
    YGNodeStyleSetFlexWrap(yg, static_cast<YGWrap>(d.flexWrap));
    YGNodeStyleSetAlignContent(yg, static_cast<YGAlign>(d.alignContent));
    YGNodeStyleSetGap(yg, YGGutterRow, d.gapRow);
    YGNodeStyleSetGap(yg, YGGutterColumn, d.gapColumn);
    for (int i = 0; i < 4; i++) setEdge(yg, sides[i], value(d.padding[i]), YGNodeStyleSetPadding, YGNodeStyleSetPaddingPercent);
    YGNodeStyleSetJustifyContent(yg, static_cast<YGJustify>(d.justifyContent));

    // The first one in the editor's list is in front.
    for (const UINode& c : d.children) {
        if (c.type == UINode::FlexPanel) {
            FlexNode* k = create();
            YGNodeInsertChild(yg, k->yg, YGNodeGetChildCount(yg));
            fromRoomEditor(k, c, order);
            continue;
        }
        auto it = std::make_unique<FlexItem>();
        it->order = order;
        order += 10;
        if (c.type == UINode::Object) {
            const RoomInstance& r = c.instance;
            it->type = ElementType::Instance;
            it->asset = r.object;
            it->x = r.x, it->y = r.y, it->xscale = r.scaleX, it->yscale = r.scaleY, it->angle = r.rotation;
            it->colour = r.color;
            it->speed = r.imageSpeed, it->index = r.imageIndex;
            it->instanceId = static_cast<int32_t>(r.id);
            it->createCode = r.creationCode;
            it->preCreateCode = r.preCreateCode;
        } else if (c.type == UINode::Sprite || c.type == UINode::Sequence) {
            const RoomSpriteAsset& a = c.asset;
            it->type = c.type == UINode::Sprite ? ElementType::Sprite : ElementType::Sequence;
            it->name = std::string(a.name);
            it->asset = a.sprite;
            it->x = a.x, it->y = a.y, it->xscale = a.scaleX, it->yscale = a.scaleY, it->angle = a.rotation;
            it->colour = a.color;
            it->speed = a.animSpeed, it->index = a.frameIndex, it->speedType = a.animSpeedType;
        } else if (c.type == UINode::Text) {
            const RoomText& t = c.text;
            it->type = ElementType::Text;
            it->name = std::string(t.name);
            it->asset = t.font;
            it->x = t.x, it->y = t.y, it->xscale = t.scaleX, it->yscale = t.scaleY, it->angle = t.rotation;
            it->colour = t.color;
            it->text.text = std::string(t.text);
            it->text.font = t.font;
            it->text.originX = t.originX;
            it->text.originY = t.originY;
            it->text.halign = t.align & 0xFF;
            it->text.valign = t.align >> 8 & 0xFF;
            it->text.charSpacing = t.charSpacing;
            it->text.lineSpacing = t.lineSpacing;
            it->text.frameW = t.frameW;
            it->text.frameH = t.frameH;
            it->text.wrap = t.wrap;
        } else {
            continue;
        }
        it->visible = c.visible;
        it->anchor = c.anchor;
        it->stretchWidth = c.stretchWidth;
        it->stretchHeight = c.stretchHeight;
        it->tileH = c.tileH;
        it->tileV = c.tileV;
        it->keepAspect = c.keepAspect;
        n->items.push_back(std::move(it));
    }
}

void UILayers::start(std::vector<NewInstance>& created) {
    if (started_) return;
    started_ = true;
    double depth = 1;
    for (const UINode& d : rt_.dw.uiLayers) {
        if (d.type != UINode::UILayer) continue;
        FlexNode* root = create();
        double order = 10;
        fromRoomEditor(root, d, order);
        root->layerRoot = true;
        Layer& L = rt_.createLayer(depth++, root->name, false);
        L.space = d.drawSpace == 2 ? Layer::View : Layer::Gui;
        L.visible = d.visible;
        layers.push_back({L.id, root, 0, 0});
        createItems(root, layers.back().layer, &created);
        layOutNow(layers.back());
    }
}

void UILayers::createItems(FlexNode* n, int32_t layer, std::vector<NewInstance>* created) {
    // An instance's Create event may change the panels.
    for (size_t i = 0; nodes_.count(n) && i < n->items.size(); i++) createItem(*n->items[i], layer, created);
    for (size_t i = 0; nodes_.count(n) && i < YGNodeGetChildCount(n->yg); i++) createItems(of(YGNodeGetChild(n->yg, i)), layer, created);
}

// Moves an element to its place among the layer's others: the one with the highest order is drawn first.
static void sortIn(Runner& rt, Layer& L, int32_t id) {
    auto& list = L.elements;
    list.erase(std::remove(list.begin(), list.end(), id), list.end());
    const LayerElement* e = rt.elementById(id);
    size_t at = 0;
    for (size_t i = 0; i < list.size(); i++)
        if (const LayerElement* x = rt.elementById(list[i]); x && x->order >= e->order) at = i + 1;
    list.insert(list.begin() + static_cast<long>(at), id);
}

void UILayers::createItem(FlexItem& it, int32_t layerId, std::vector<NewInstance>* created) {
    Layer* L = rt_.layerById(layerId);
    if (!L) return;
    if (LayerElement* e = rt_.elementById(it.element)) {  // it's there already: moved between panels
        if (e->layer == layerId) return;
        if (Layer* old = rt_.layerById(e->layer))
            old->elements.erase(std::remove(old->elements.begin(), old->elements.end(), e->id), old->elements.end());
        e->layer = layerId;
        sortIn(rt_, *L, e->id);
        return;
    }
    if (it.type == ElementType::Instance) {
        Instance* inst = rt_.createInstance(0, 0, it.asset, it.instanceId, false);
        if (!inst) return;
        inst->imageXscale = static_cast<float>(it.xscale);
        inst->imageYscale = static_cast<float>(it.yscale);
        inst->imageSpeed = static_cast<float>(it.speed);
        inst->imageIndex = static_cast<float>(it.index);
        inst->imageBlend = it.colour & 0xFFFFFF;
        inst->imageAlpha = static_cast<float>((it.colour >> 24) / 255.0);
        inst->imageAngle = it.stretchWidth || it.stretchHeight ? 0 : static_cast<float>(it.angle);
        rt_.addInstanceToLayer(inst, *L);
        it.element = inst->layerElement;
        LayerElement* e = rt_.elementById(it.element);
        e->order = it.order;
        e->hidden = !(it.shown && it.visible);
        sortIn(rt_, *L, it.element);
        if (!L->visible || !it.visible) inst->active = false;  // not on a hidden layer
        if (created) {
            created->push_back({inst, it.createCode, it.preCreateCode});
            return;
        }
        bool active = inst->active;
        inst->active = true;
        rt_.performEvent(inst, EV_PRECREATE, 0);
        if (it.variables.obj() && it.variables.obj()->inst)
            it.variables.obj()->inst->vars.forEachInOrder([&](int32_t id, const Value& v) { rt_.vm.setInstanceVar(inst, id, v); });
        rt_.performEvent(inst, EV_CREATE, 0);
        if (!active) inst->active = false;
        return;
    }
    if (it.type == ElementType::Sequence) {
        it.element = rt_.sequences->createElement(*L, it.asset, 0, 0);
        rt_.sequences->setElementStart(it.element, it.index, it.speed);
    } else {
        LayerElement e;
        e.type = it.type;
        e.sprite = it.type == ElementType::Sprite ? it.asset : -1;
        e.index = it.index;
        if (it.type == ElementType::Text) e.text = std::make_shared<TextElement>(it.text);
        it.element = rt_.addLayerElement(*L, std::move(e));
    }
    LayerElement* e = rt_.elementById(it.element);
    if (!e) return;
    e->name = it.name;
    e->speed = it.speed;
    e->xscale = it.xscale;
    e->yscale = it.yscale;
    e->angle = it.type != ElementType::Text && (it.stretchWidth || it.stretchHeight) ? 0 : it.angle;
    e->blend = it.colour & 0xFFFFFF;
    e->alpha = (it.colour >> 24) / 255.0;
    e->order = it.order;
    e->hidden = !(it.shown && it.visible);
    sortIn(rt_, *L, it.element);
}

void UILayers::leaveRoom() {
    for (UILayer& u : layers) {
        Layer* L = rt_.layerById(u.layer);
        if (!L) continue;
        for (int32_t id : L->elements) {
            auto it = rt_.layerElements.find(id);
            if (it == rt_.layerElements.end()) continue;
            betweenElements_.push_back(std::move(it->second));
            rt_.layerElements.erase(it);
        }
        between_.push_back(std::move(*L));
        rt_.layers.erase(rt_.layers.begin() + (L - rt_.layers.data()));
    }
}

void UILayers::enterRoom() {
    for (Layer& L : between_) rt_.layers.push_back(std::move(L));
    for (LayerElement& e : betweenElements_) {
        int32_t id = e.id;
        rt_.layerElements.emplace(id, std::move(e));
    }
    between_.clear();
    betweenElements_.clear();
}

void UILayers::reset() {
    for (UILayer& L : layers) L.root->layerRoot = false;
    std::vector<UILayer> old;
    old.swap(layers);
    for (UILayer& L : old) {
        rt_.destroyLayer(L.layer);
        destroy(L.root, true);
    }
    between_.clear();
    betweenElements_.clear();
    started_ = laidOut = false;
}

// ---- layout

// GameMaker lays everything out again each time: a panel without panels in it is measured.
void UILayers::prepare(FlexNode* n) {
    size_t count = YGNodeGetChildCount(n->yg);
    for (size_t i = 0; i < count; i++) prepare(of(YGNodeGetChild(n->yg, i)));
    YGNodeSetMeasureFunc(n->yg, count ? nullptr : measurePanel);
    if (!count) YGNodeMarkDirty(n->yg);
}

YGSize UILayers::measurePanel(YGNodeConstRef node, float w, YGMeasureMode wm, float h, YGMeasureMode hm) {
    FlexNode* n = of(node);
    Runner& rt = *static_cast<Runner*>(YGConfigGetContext(YGNodeGetConfig(const_cast<YGNodeRef>(node))));
    float maxW = wm == YGMeasureModeUndefined ? FLT_MAX : w, maxH = hm == YGMeasureModeUndefined ? FLT_MAX : h;
    YGSize size{0, 0};
    for (auto& it : n->items) {
        YGSize s = rt.ui->measureItem(n, *it, maxW, maxH);
        size.width = std::max(size.width, s.width);
        size.height = std::max(size.height, s.height);
    }
    if (wm == YGMeasureModeExactly) size.width = w;
    if (wm == YGMeasureModeAtMost) size.width = std::min(size.width, w);
    if (hm == YGMeasureModeExactly) size.height = h;
    if (hm == YGMeasureModeAtMost) size.height = std::min(size.height, h);
    return size;
}

// The size of a text before its own scale, wrapped at the panel's width if it fills that.
static void textSize(Runner& rt, const FlexItem& it, double maxW, double& w, double& h) {
    TextElement t = it.text;
    if (t.wrap && it.stretchWidth) t.frameW = static_cast<float>(it.xscale != 0 ? maxW / it.xscale : maxW);
    rt.gfx->textElementSize(t, w, h);
    w *= it.xscale;
    h *= it.yscale;
}

YGSize UILayers::measureItem(FlexNode* n, FlexItem& it, float maxW, float maxH) {
    double w = 0, h = 0;
    bool fits = true;
    if (it.type == ElementType::Instance) {
        const LayerElement* e = rt_.elementById(it.element);
        Instance* inst = e ? rt_.findForAccess(e->instance) : nullptr;
        if (!inst) return {0, 0};
        Runner::BBox b = rt_.bbox(inst);
        if (b.valid && inst->imageXscale != 0 && inst->imageYscale != 0) {
            w = (b.right - b.left) / inst->imageXscale * it.xscale;
            h = (b.bottom - b.top) / inst->imageYscale * it.yscale;
        }
    } else if (it.type == ElementType::Sprite) {
        if (it.asset < 0 || static_cast<size_t>(it.asset) >= rt_.dw.sprites.size()) return {0, 0};
        const Sprite& s = rt_.dw.sprites[it.asset];
        w = s.width * it.xscale;
        h = s.height * it.yscale;
        if (std::fabs(it.angle) > 1e-5) {  // the box around the turned sprite
            double r = it.angle * M_PI / 180, c = std::cos(r), sn = std::sin(r);
            double l = 0, t = 0, right = 0, bottom = 0;
            for (int i = 0; i < 4; i++) {
                double x = (i & 1 ? w : 0) - s.originX * it.xscale, y = (i & 2 ? h : 0) - s.originY * it.yscale;
                double px = x * c + y * sn, py = y * c - x * sn;
                l = i ? std::min(l, px) : px, right = i ? std::max(right, px) : px;
                t = i ? std::min(t, py) : py, bottom = i ? std::max(bottom, py) : py;
            }
            w = right - l + 1;
            h = bottom - t + 1;
        }
    } else if (it.type == ElementType::Text) {
        if (!rt_.elementById(it.element)) return {0, 0};
        textSize(rt_, it, maxW, w, h);
        fits = !it.text.wrap;
    }
    // Stretched and keeping its shape: as high as the panel's fixed width makes it, or the other way.
    if (fits && it.keepAspect && (it.stretchWidth || it.stretchHeight) && w != 0 && h != 0) {
        bool autoW = YGNodeStyleGetWidth(n->yg).unit == YGUnitAuto, autoH = YGNodeStyleGetHeight(n->yg).unit == YGUnitAuto;
        double panelW = autoW ? std::min<double>(w, maxW) : maxW, panelH = autoH ? std::min<double>(h, maxH) : maxH;
        double aspect = w / h;
        bool byWidth = true;
        if (autoW && autoH) byWidth = aspect > panelW / panelH;
        else if (autoW) w = std::fabs(maxH * aspect);
        else if (autoH) h = std::fabs(maxW / aspect);
        if (byWidth) h = std::fabs(panelW / aspect);
        else w = std::fabs(panelH * aspect);
    }
    return {static_cast<float>(w), static_cast<float>(h)};
}

void UILayers::layOut(UILayer& u, double width, double height) {
    const Layer* L = rt_.layerById(u.layer);
    if (!L) return;
    YGConfigSetContext(config, &rt_);
    prepare(u.root);
    YGNodeCalculateLayout(u.root->yg, static_cast<float>(width), static_cast<float>(height), static_cast<YGDirection>(std::max(0, u.root->direction)));
    Rect all{u.x, u.y, width + u.x, height + u.y};
    place(u.root, all, all, false);
}

void UILayers::layOut(int space, double width, double height) {
    for (UILayer& u : layers)
        if (const Layer* L = rt_.layerById(u.layer); L && L->space == space) layOut(u, width, height);
    laidOut = true;
}

void UILayers::layOutNow(UILayer& u) {
    const Layer* L = rt_.layerById(u.layer);
    if (!L) return;
    if (L->space == Layer::Gui) return layOut(u, rt_.gfx->guiWidth(), rt_.gfx->guiHeight());
    double w = rt_.roomWidth, h = rt_.roomHeight;
    if (rt_.viewsEnabled)
        for (size_t i = 0; i < rt_.views.size(); i++) {
            if (!rt_.views[i].visible) continue;
            const Camera* c = rt_.cameraForView(static_cast<int>(i));
            w = c ? c->w : rt_.views[i].wport;
            h = c ? c->h : rt_.views[i].hport;
            break;
        }
    layOut(u, w, h);
}

void UILayers::place(FlexNode* n, const Rect& outer, Rect clip, bool clipped) {
    Rect in;
    in.left = outer.left + YGNodeLayoutGetLeft(n->yg);
    in.top = outer.top + YGNodeLayoutGetTop(n->yg);
    in.right = in.left + YGNodeLayoutGetWidth(n->yg) - 1;
    in.bottom = in.top + YGNodeLayoutGetHeight(n->yg) - 1;
    if (n->clips > 0) {
        clipped = true;
        clip = {std::max(in.left, clip.left), std::max(in.top, clip.top), std::min(in.right, clip.right), std::min(in.bottom, clip.bottom)};
    }
    for (size_t i = 0; i < YGNodeGetChildCount(n->yg); i++) place(of(YGNodeGetChild(n->yg, i)), in, clip, clipped);
    for (auto& it : n->items) placeItem(*it, in, clip, clipped);
}

void UILayers::placeItem(FlexItem& it, const Rect& in, const Rect& clip, bool clipped) {
    LayerElement* e = rt_.elementById(it.element);
    if (!e) return;
    int column = it.anchor % 3, row = it.anchor / 3;
    double x = it.x + (column == 0 ? in.left : column == 1 ? in.left + (in.right - in.left + 1) / 2 : in.right);
    double y = it.y + (row == 0 ? in.top : row == 1 ? in.top + (in.bottom - in.top + 1) / 2 : in.bottom);
    const double boxW = in.right - in.left + 1, boxH = in.bottom - in.top + 1;
    e->clipped = clipped;
    e->clip[0] = clip.left, e->clip[1] = clip.top, e->clip[2] = clip.right, e->clip[3] = clip.bottom;

    if (it.type == ElementType::Instance) {
        Instance* inst = rt_.findForAccess(e->instance);
        if (!inst) return;
        inst->x = static_cast<float>(x);
        inst->y = static_cast<float>(y);
        Runner::BBox b = rt_.bbox(inst);
        if (!b.valid || inst->imageXscale == 0 || inst->imageYscale == 0) return;
        double baseW = (b.right - b.left) / inst->imageXscale, baseH = (b.bottom - b.top) / inst->imageYscale;
        if (baseW == 0 || baseH == 0) return;
        double w = baseW * it.xscale, h = baseH * it.yscale;
        stretch(w, h, boxW, boxH, it);
        inst->imageXscale = static_cast<float>(w / baseW);
        inst->imageYscale = static_cast<float>(h / baseH);
        return;
    }
    e->x = x;
    e->y = y;
    if (it.type == ElementType::Sprite) {
        if (e->sprite < 0 || static_cast<size_t>(e->sprite) >= rt_.dw.sprites.size()) return;
        const Sprite& s = rt_.dw.sprites[e->sprite];
        double w = s.width * it.xscale, h = s.height * it.yscale;
        stretch(w, h, boxW, boxH, it);
        if (s.width && s.height) {
            e->xscale = w / s.width;
            e->yscale = h / s.height;
        }
        e->htiled = it.tileH;
        e->vtiled = it.tileV;
        if (it.tileH || it.tileV) {  // the copies fill the panel, and stop at its edges
            if (it.tileH) e->clip[0] = std::max(clip.left, in.left), e->clip[2] = std::min(clip.right, in.right);
            if (it.tileV) e->clip[1] = std::max(clip.top, in.top), e->clip[3] = std::min(clip.bottom, in.bottom);
            e->clipped = true;
            e->tileArea[0] = in.left, e->tileArea[1] = in.top, e->tileArea[2] = in.right, e->tileArea[3] = in.bottom;
        }
    } else if (it.type == ElementType::Sequence) {
        e->xscale = it.xscale;
        e->yscale = it.yscale;
    } else if (it.type == ElementType::Text && e->text) {
        e->xscale = it.xscale;
        e->yscale = it.yscale;
        if (!it.text.wrap && (it.stretchWidth || it.stretchHeight)) {
            double baseW, baseH;
            textSize(rt_, it, boxW, baseW, baseH);
            if (baseW > 0 && baseH > 0) {
                double w = baseW * it.xscale, h = baseH * it.yscale;
                stretch(w, h, boxW, boxH, it);
                if (it.stretchWidth || it.keepAspect) e->xscale = w / baseW;
                if (it.stretchHeight || it.keepAspect) e->yscale = h * it.yscale / baseH;
            }
        }
        e->text->frameW = static_cast<float>(it.stretchWidth && e->xscale != 0 ? boxW / e->xscale : it.text.frameW);
        e->text->frameH = static_cast<float>(it.stretchHeight && e->yscale != 0 ? boxH / e->yscale : it.text.frameH);
    }
}

void UILayers::setVisible(Layer& L, bool visible) {
    L.visible = visible;
    UILayer* u = byLayer(L.id);
    if (!u) return;
    if (visible) layOutNow(*u);
    for (int32_t id : L.elements)
        if (const LayerElement* e = rt_.elementById(id); e && e->type == ElementType::Instance)
            if (Instance* inst = rt_.findForAccess(e->instance); inst && !inst->destroyed) {
                const FlexItem* it = itemOf(*e);
                inst->active = visible && (!it || it->visible);
            }
}

}  // namespace gm
