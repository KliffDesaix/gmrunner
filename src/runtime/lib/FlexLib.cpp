// flexpanel_*: panels laid out by Yoga (runtime/UILayers.cpp has the panels themselves).
#include <cmath>

#include "runtime/Builtins.h"
#include "runtime/UILayers.h"

namespace gm {
namespace {

// The panel an argument stands for; without one the call does nothing, after an error.
FlexNode* panelArg(Runner& rt, Value* args, int argc, int i, const char* function) {
    FlexNode* n = rt.ui->nodeOf(argv(args, argc, i));
    if (!n) rt.vm.error(std::string(function) + ": argument " + std::to_string(i + 1) + " is not a flex panel node");
    return n;
}
#define PANEL(i) \
    FlexNode* n = panelArg(rt, args, argc, i, __func__ + 3); \
    if (!n) return Value()

Value nodeValue(FlexNode* n) { return n ? refV(RefKind::FlexPanel, n->id) : Value(); }

Value lengthStruct(Runner& rt, const YGValue& v) {
    Value st = rt.vm.newStruct(nullptr);
    rt.vm.setInstanceVar(st.obj()->inst, rt.vm.varIdForName("unit"), Value(static_cast<double>(v.unit)));
    rt.vm.setInstanceVar(st.obj()->inst, rt.vm.varIdForName("value"), Value(static_cast<double>(v.value)));
    return st;
}

FlexNode* findNamed(FlexNode* n, const std::string& name) {
    if (n->named && n->name == name) return n;
    for (size_t i = 0; i < YGNodeGetChildCount(n->yg); i++)
        if (FlexNode* found = findNamed(UILayers::of(YGNodeGetChild(n->yg, i)), name)) return found;
    return nullptr;
}

}  // namespace

// ---- the tree

GMFN(flexpanel_create_node) {
    FlexNode* n = rt.ui->create();
    if (argc > 0 && !ARG(0).isUndefined()) rt.ui->fill(n, ARG(0));
    return nodeValue(n);
}
GMFN(flexpanel_delete_node) {
    PANEL(0);
    rt.ui->destroy(n, B(1));
    return Value();
}
GMFN(flexpanel_node_insert_child) {
    PANEL(0);
    FlexNode* child = panelArg(rt, args, argc, 1, __func__ + 3);
    if (child && child != n) rt.ui->insertChild(n, child, I(2));
    return Value();
}
GMFN(flexpanel_node_remove_child) {
    PANEL(0);
    if (FlexNode* child = panelArg(rt, args, argc, 1, __func__ + 3)) YGNodeRemoveChild(n->yg, child->yg);
    return Value();
}
GMFN(flexpanel_node_remove_all_children) {
    PANEL(0);
    YGNodeRemoveAllChildren(n->yg);
    return Value();
}
GMFN(flexpanel_node_get_num_children) {
    PANEL(0);
    return Value(static_cast<double>(YGNodeGetChildCount(n->yg)));
}
GMFN(flexpanel_node_get_child) {  // by its number, or by name anywhere below (or the panel itself)
    PANEL(0);
    if (ARG(1).isString()) return nodeValue(findNamed(n, S(1)));
    int i = I(1);
    if (i < 0 || static_cast<size_t>(i) >= YGNodeGetChildCount(n->yg)) return Value();
    return nodeValue(UILayers::of(YGNodeGetChild(n->yg, static_cast<size_t>(i))));
}
GMFN(flexpanel_node_get_child_hash) {  // variable_get_hash(name), which is the variable's id here
    PANEL(0);
    return nodeValue(findNamed(n, ARG(1).isString() ? S(1) : std::string(rt.vm.varName(I(1)))));
}
GMFN(flexpanel_node_get_parent) {
    PANEL(0);
    return nodeValue(UILayers::of(YGNodeGetParent(n->yg)));
}
GMFN(flexpanel_node_get_name) {
    PANEL(0);
    return n->named ? Value(n->name) : Value();
}
GMFN(flexpanel_node_set_name) {
    PANEL(0);
    n->name = S(1);
    n->named = true;
    return Value();
}
GMFN(flexpanel_node_get_data) {
    PANEL(0);
    if (n->data.isUndefined()) n->data = rt.vm.newStruct(nullptr);
    return n->data;
}
GMFN(flexpanel_node_set_data) {
    PANEL(0);
    n->data = ARG(1);
    return Value();
}
GMFN(flexpanel_node_set_measure_function) {
    PANEL(0);
    rt.ui->setMeasure(n, ARG(1), self);
    return Value();
}
GMFN(flexpanel_node_get_measure_function) {
    PANEL(0);
    return n->measure;
}
GMFN(flexpanel_node_get_struct) {
    PANEL(0);
    return rt.ui->describe(n);
}
GMFN(layer_get_flexpanel_node) {
    UILayers::UILayer* L = ARG(0).isString() ? rt.ui->byName(S(0)) : rt.ui->byLayer(I(0));
    return nodeValue(L ? L->root : nullptr);
}

// ---- layout

GMFN(flexpanel_calculate_layout) {  // (node, [width], [height], [direction], [all again = true])
    PANEL(0);
    auto size = [&](int i) { return i >= argc || ARG(i).isUndefined() ? YGUndefined : static_cast<float>(D(i)); };
    int direction = argc > 3 && !ARG(3).isUndefined() ? I(3) : n->direction >= 0 ? n->direction : YGDirectionLTR;
    rt.ui->calculate(n, size(1), size(2), direction, argc < 5 || ARG(4).isUndefined() || B(4));
    return Value();
}
GMFN(flexpanel_node_layout_get_position) {  // (node, [relative = true]): else from the root's corner
    PANEL(0);
    YGNodeRef yg = n->yg;
    float x = 0, y = 0;
    if (argc > 1 && !ARG(1).isUndefined() && !B(1))
        for (YGNodeRef p = YGNodeGetParent(yg); p; p = YGNodeGetParent(p)) x += YGNodeLayoutGetLeft(p), y += YGNodeLayoutGetTop(p);
    Value st = rt.vm.newStruct(nullptr);
    auto put = [&](const char* name, double v) { rt.vm.setInstanceVar(st.obj()->inst, rt.vm.varIdForName(name), Value(v)); };
    put("left", YGNodeLayoutGetLeft(yg) + x);
    put("top", YGNodeLayoutGetTop(yg) + y);
    put("width", YGNodeLayoutGetWidth(yg));  // NaN before the first layout
    put("height", YGNodeLayoutGetHeight(yg));
    put("bottom", YGNodeLayoutGetBottom(yg) + y);
    put("right", YGNodeLayoutGetRight(yg) + x);
    rt.vm.setInstanceVar(st.obj()->inst, rt.vm.varIdForName("hadOverflow"), Value::boolean(YGNodeLayoutGetHadOverflow(yg)));
    put("direction", YGNodeLayoutGetDirection(yg));
    put("paddingLeft", YGNodeLayoutGetPadding(yg, YGEdgeLeft));
    put("paddingRight", YGNodeLayoutGetPadding(yg, YGEdgeRight));
    put("paddingTop", YGNodeLayoutGetPadding(yg, YGEdgeTop));
    put("paddingBottom", YGNodeLayoutGetPadding(yg, YGEdgeBottom));
    put("marginLeft", YGNodeLayoutGetMargin(yg, YGEdgeLeft));
    put("marginRight", YGNodeLayoutGetMargin(yg, YGEdgeRight));
    put("marginTop", YGNodeLayoutGetMargin(yg, YGEdgeTop));
    put("marginBottom", YGNodeLayoutGetMargin(yg, YGEdgeBottom));
    return st;
}
GMFN(flexpanel_set_rounding_scale) {
    double scale = D(0);
    if (!(scale >= 0) || std::isinf(scale)) {
        rt.vm.error("rounding scale factor must be a finite non-negative number");
        return Value();
    }
    YGConfigSetPointScaleFactor(rt.ui->config, static_cast<float>(scale));
    return Value();
}
GMFN(flexpanel_get_rounding_scale) { return Value(static_cast<double>(YGConfigGetPointScaleFactor(rt.ui->config))); }

// ---- style

#define STYLE_CHOICE(name, Yoga, Enum, last)                                               \
    GMFN(flexpanel_node_style_get_##name) {                                                \
        PANEL(0);                                                                          \
        return Value(static_cast<double>(YGNodeStyleGet##Yoga(n->yg)));                    \
    }                                                                                      \
    GMFN(flexpanel_node_style_set_##name) {                                                \
        PANEL(0);                                                                          \
        if (I(1) >= 0 && I(1) <= last) YGNodeStyleSet##Yoga(n->yg, static_cast<Enum>(I(1))); \
        return Value();                                                                    \
    }
#define STYLE_NUMBER(name, Yoga)                                        \
    GMFN(flexpanel_node_style_get_##name) {                             \
        PANEL(0);                                                       \
        return Value(static_cast<double>(YGNodeStyleGet##Yoga(n->yg))); \
    }                                                                   \
    GMFN(flexpanel_node_style_set_##name) {                             \
        PANEL(0);                                                       \
        YGNodeStyleSet##Yoga(n->yg, static_cast<float>(D(1)));          \
        return Value();                                                 \
    }
// (node, value, unit): flexpanel_unit point 1, percent 2, auto 3
#define STYLE_LENGTH(name, Yoga, Automatic)                                                \
    GMFN(flexpanel_node_style_get_##name) {                                                \
        PANEL(0);                                                                          \
        return lengthStruct(rt, YGNodeStyleGet##Yoga(n->yg));                              \
    }                                                                                      \
    GMFN(flexpanel_node_style_set_##name) {                                                \
        PANEL(0);                                                                          \
        int unit = argc > 2 ? I(2) : YGUnitPoint;                                          \
        if (unit == YGUnitPoint) YGNodeStyleSet##Yoga(n->yg, static_cast<float>(D(1)));    \
        else if (unit == YGUnitPercent) YGNodeStyleSet##Yoga##Percent(n->yg, static_cast<float>(D(1))); \
        else if (unit == YGUnitAuto) { Automatic; }                                        \
        return Value();                                                                    \
    }
// (node, edge, value, unit)
#define STYLE_EDGES(name, Yoga, Automatic)                                                 \
    GMFN(flexpanel_node_style_get_##name) {                                                \
        PANEL(0);                                                                          \
        if (I(1) < 0 || I(1) > YGEdgeAll) return Value();                                  \
        return lengthStruct(rt, YGNodeStyleGet##Yoga(n->yg, static_cast<YGEdge>(I(1))));   \
    }                                                                                      \
    GMFN(flexpanel_node_style_set_##name) {                                                \
        PANEL(0);                                                                          \
        if (I(1) < 0 || I(1) > YGEdgeAll) return Value();                                  \
        YGEdge edge = static_cast<YGEdge>(I(1));                                           \
        int unit = argc > 3 ? I(3) : YGUnitPoint;                                          \
        if (unit == YGUnitPoint) YGNodeStyleSet##Yoga(n->yg, edge, static_cast<float>(D(2))); \
        else if (unit == YGUnitPercent) YGNodeStyleSet##Yoga##Percent(n->yg, edge, static_cast<float>(D(2))); \
        else if (unit == YGUnitAuto) { Automatic; }                                        \
        return Value();                                                                    \
    }
STYLE_CHOICE(align_content, AlignContent, YGAlign, YGAlignSpaceEvenly)
STYLE_CHOICE(align_items, AlignItems, YGAlign, YGAlignSpaceEvenly)
STYLE_CHOICE(align_self, AlignSelf, YGAlign, YGAlignSpaceEvenly)
STYLE_CHOICE(justify_content, JustifyContent, YGJustify, YGJustifySpaceEvenly)
STYLE_CHOICE(flex_direction, FlexDirection, YGFlexDirection, YGFlexDirectionRowReverse)
STYLE_CHOICE(flex_wrap, FlexWrap, YGWrap, YGWrapWrapReverse)
STYLE_CHOICE(position_type, PositionType, YGPositionType, YGPositionTypeAbsolute)
STYLE_NUMBER(aspect_ratio, AspectRatio)
STYLE_NUMBER(flex_grow, FlexGrow)
STYLE_NUMBER(flex_shrink, FlexShrink)
STYLE_LENGTH(flex_basis, FlexBasis, YGNodeStyleSetFlexBasisAuto(n->yg))
STYLE_LENGTH(width, Width, YGNodeStyleSetWidthAuto(n->yg))
STYLE_LENGTH(height, Height, YGNodeStyleSetHeightAuto(n->yg))
STYLE_LENGTH(min_width, MinWidth, )
STYLE_LENGTH(max_width, MaxWidth, )
STYLE_LENGTH(min_height, MinHeight, )
STYLE_LENGTH(max_height, MaxHeight, )
STYLE_EDGES(position, Position, YGNodeStyleSetPositionAuto(n->yg, edge))
STYLE_EDGES(margin, Margin, YGNodeStyleSetMarginAuto(n->yg, edge))
STYLE_EDGES(padding, Padding, )

GMFN(flexpanel_node_style_get_display) {
    PANEL(0);
    return Value(static_cast<double>(YGNodeStyleGetDisplay(n->yg)));
}
GMFN(flexpanel_node_style_set_display) {  // what's in it comes and goes with it
    PANEL(0);
    YGNodeStyleSetDisplay(n->yg, I(1) == YGDisplayNone ? YGDisplayNone : YGDisplayFlex);
    rt.ui->setShown(n, I(1) != YGDisplayNone);
    return Value();
}
GMFN(flexpanel_node_style_get_flex) {
    PANEL(0);
    return Value(n->hasFlex ? static_cast<double>(n->flex) : std::nan(""));
}
GMFN(flexpanel_node_style_set_flex) {
    PANEL(0);
    n->flex = static_cast<float>(D(1));
    n->hasFlex = true;
    YGNodeStyleSetFlex(n->yg, n->flex);
    return Value();
}
GMFN(flexpanel_node_style_get_direction) {  // for flexpanel_calculate_layout; panels take it from the root
    PANEL(0);
    return Value(static_cast<double>(std::max(0, n->direction)));
}
GMFN(flexpanel_node_style_set_direction) {
    PANEL(0);
    n->direction = I(1);
    return Value();
}
GMFN(flexpanel_node_style_get_gap) {
    PANEL(0);
    if (I(1) < 0 || I(1) > YGGutterAll) return Value();
    return Value(static_cast<double>(YGNodeStyleGetGap(n->yg, static_cast<YGGutter>(I(1)))));
}
GMFN(flexpanel_node_style_set_gap) {
    PANEL(0);
    if (I(1) >= 0 && I(1) <= YGGutterAll) YGNodeStyleSetGap(n->yg, static_cast<YGGutter>(I(1)), static_cast<float>(D(2)));
    return Value();
}
GMFN(flexpanel_node_style_get_border) {
    PANEL(0);
    if (I(1) < 0 || I(1) > YGEdgeAll) return Value();
    return Value(static_cast<double>(YGNodeStyleGetBorder(n->yg, static_cast<YGEdge>(I(1)))));
}
GMFN(flexpanel_node_style_set_border) {
    PANEL(0);
    if (I(1) >= 0 && I(1) <= YGEdgeAll) YGNodeStyleSetBorder(n->yg, static_cast<YGEdge>(I(1)), static_cast<float>(D(2)));
    return Value();
}

void registerFlexBuiltins(Runner& rt) {
    GMREG(flexpanel_create_node); GMREG(flexpanel_delete_node); GMREG(flexpanel_node_insert_child);
    GMREG(flexpanel_node_remove_child); GMREG(flexpanel_node_remove_all_children); GMREG(flexpanel_node_get_num_children);
    GMREG(flexpanel_node_get_child); GMREG(flexpanel_node_get_child_hash); GMREG(flexpanel_node_get_parent);
    GMREG(flexpanel_node_get_name); GMREG(flexpanel_node_set_name); GMREG(flexpanel_node_get_data);
    GMREG(flexpanel_node_set_data); GMREG(flexpanel_node_set_measure_function); GMREG(flexpanel_node_get_measure_function);
    GMREG(flexpanel_node_get_struct); GMREG(layer_get_flexpanel_node); GMREG(flexpanel_calculate_layout);
    GMREG(flexpanel_node_layout_get_position); GMREG(flexpanel_set_rounding_scale); GMREG(flexpanel_get_rounding_scale);
#define STYLE(name) GMREG(flexpanel_node_style_get_##name); GMREG(flexpanel_node_style_set_##name)
    STYLE(align_content); STYLE(align_items); STYLE(align_self); STYLE(justify_content); STYLE(flex_direction);
    STYLE(flex_wrap); STYLE(position_type); STYLE(aspect_ratio); STYLE(flex_grow); STYLE(flex_shrink); STYLE(flex_basis);
    STYLE(width); STYLE(height); STYLE(min_width); STYLE(max_width); STYLE(min_height); STYLE(max_height);
    STYLE(position); STYLE(margin); STYLE(padding); STYLE(display); STYLE(flex); STYLE(direction); STYLE(gap); STYLE(border);
#undef STYLE
}

}  // namespace gm
