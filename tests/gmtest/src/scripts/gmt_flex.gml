// Flex panels: the tree, the styles, the layout; then the UI layers of assets.py (obj_run_ui).

// A panel's struct as text, its fields by name.
function gmt_flex_text(_v) {
    if (is_array(_v)) {
        var _s = [];
        for (var _i = 0; _i < array_length(_v); _i++) array_push(_s, gmt_flex_text(_v[_i]));
        return "[" + string_join_ext(", ", _s) + "]";
    }
    if (!is_struct(_v)) return gmt_show(_v);
    var _n = variable_struct_get_names(_v), _o = [];
    array_sort(_n, true);
    for (var _k = 0; _k < array_length(_n); _k++)
        array_push(_o, _n[_k] + ": " + (_n[_k] == "instanceId" || _n[_k] == "elementId" ? typeof(_v[$ _n[_k]]) : gmt_flex_text(_v[$ _n[_k]])));
    return "{" + string_join_ext(", ", _o) + "}";
}

// left, top, width, height
function gmt_flex_box(_node, _relative = true) {
    var _p = flexpanel_node_layout_get_position(_node, _relative);
    return [_p.left, _p.top, _p.width, _p.height];
}

function gmt_flex_boxes(_node, _list = []) {
    array_push(_list, gmt_flex_box(_node, false));
    for (var _i = 0; _i < flexpanel_node_get_num_children(_node); _i++) gmt_flex_boxes(flexpanel_node_get_child(_node, _i), _list);
    return _list;
}

// Lays out a description in the given size and logs every panel's place.
function gmt_flex_layout(_name, _struct, _w = 200, _h = 100, _direction = flexpanel_direction.LTR) {
    global.gmt_flex_args = [_struct, _w, _h, _direction];
    gmt_check("flex.layout." + _name, function() {
        var _a = global.gmt_flex_args, _n = flexpanel_create_node(_a[0]);
        flexpanel_calculate_layout(_n, _a[1], _a[2], _a[3]);
        var _boxes = gmt_flex_boxes(_n);
        flexpanel_delete_node(_n, true);
        return _boxes;
    });
}

function gmt_flex() {
    gmt_check("flex.node.type", function() { var _n = flexpanel_create_node(); return [typeof(_n), is_struct(_n), is_ptr(_n)]; });
    gmt_check("flex.node.empty", function() {
        var _n = flexpanel_create_node();
        return [flexpanel_node_get_num_children(_n), flexpanel_node_get_name(_n), flexpanel_node_get_parent(_n), gmt_flex_text(flexpanel_node_get_struct(_n))];
    });
    gmt_check("flex.node.data", function() {
        var _n = flexpanel_create_node({ data: { a: 1 } }), _m = flexpanel_create_node();
        flexpanel_node_get_data(_m).b = 5;
        return [flexpanel_node_get_data(_n).a, flexpanel_node_get_data(_m).b, typeof(flexpanel_node_get_data(flexpanel_create_node()))];
    });
    gmt_check("flex.node.tree", function() {
        var _n = flexpanel_create_node({ name: "top", nodes: [{ name: "a", nodes: [{ name: "deep" }] }, { name: "b" }] }), _r = [];
        var _c = flexpanel_create_node({ name: "c" });
        flexpanel_node_insert_child(_n, _c, 1);
        for (var _i = 0; _i < flexpanel_node_get_num_children(_n); _i++) array_push(_r, flexpanel_node_get_name(flexpanel_node_get_child(_n, _i)));
        array_push(_r, flexpanel_node_get_name(flexpanel_node_get_child(_n, "deep")));
        array_push(_r, flexpanel_node_get_name(flexpanel_node_get_child(_n, "top")));
        array_push(_r, flexpanel_node_get_child(_n, "none"));
        array_push(_r, flexpanel_node_get_name(flexpanel_node_get_child_hash(_n, variable_get_hash("deep"))));
        array_push(_r, flexpanel_node_get_child(_n, "a") == flexpanel_node_get_child(_n, 0));
        array_push(_r, flexpanel_node_get_name(flexpanel_node_get_parent(_c)));
        flexpanel_node_remove_child(_n, _c);
        array_push(_r, flexpanel_node_get_num_children(_n)); array_push(_r, flexpanel_node_get_parent(_c));
        flexpanel_node_remove_all_children(_n);
        array_push(_r, flexpanel_node_get_num_children(_n));
        return _r;
    });
    gmt_check("flex.node.set_name", function() {
        var _n = flexpanel_create_node({ name: "one" });
        flexpanel_node_set_name(_n, "two");
        return [flexpanel_node_get_name(_n), flexpanel_node_get_struct(_n).name];
    });
    gmt_check("flex.node.delete", function() {
        var _n = flexpanel_create_node({ nodes: [{ name: "a", nodes: [{ name: "b" }] }, { name: "c" }] });
        flexpanel_delete_node(flexpanel_node_get_child(_n, "a"), true);
        return [flexpanel_node_get_num_children(_n), flexpanel_node_get_name(flexpanel_node_get_child(_n, 0))];
    });

    // Styles as they are read back
    gmt_check("flex.struct.words", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({
            alignContent: "center", alignItems: "flex-end", alignSelf: "stretch", justifyContent: "space-around", flexDirection: "row-reverse",
            flexWrap: "wrap", display: "none", direction: "rtl", positionType: "absolute", name: "n", clipContent: true })));
    });
    gmt_check("flex.struct.numbers", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({
            flex: 2, flexGrow: 3, flexShrink: 0.5, flexBasis: 40, aspectRatio: 1.5, gap: 4, gapRow: 5, gapColumn: 6 })));
    });
    gmt_check("flex.struct.lengths", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({
            width: "50%", height: 20, minWidth: 1, maxWidth: "80%", minHeight: "5%", maxHeight: 300, left: 1, positionTop: "10%", right: "3%", bottom: 4 })));
    });
    gmt_check("flex.struct.auto", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ width: "auto", height: "auto", flexBasis: "auto", marginLeft: "auto" })));
    });
    gmt_check("flex.struct.edges", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({
            margin: 1, marginTop: "2%", marginHorizontal: 3, padding: 4, paddingEnd: 5, paddingVertical: "6%", border: 7, borderLeft: 8, start: 9 })));
    });
    gmt_check("flex.struct.inline", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ marginInline: 3, borderWidth: 2, rowGap: 5, position: "absolute" })));
    });
    gmt_check("flex.struct.json", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node("{\"width\": 30, \"name\": \"j\", \"end\": 10, \"nodes\": [{\"height\": \"25%\"}]}")));
    });
    var _lengths = { width: "50%", height: 20, minWidth: 1, maxWidth: "80%", minHeight: "5%", maxHeight: 300, left: 1, positionTop: "10%", top: "10%", right: "3%", bottom: 4 };
    var _length_names = variable_struct_get_names(_lengths); array_sort(_length_names, true);
    for (var _i = 0; _i < array_length(_length_names); _i++) {
        global.gmt_flex_args = {}; global.gmt_flex_args[$ _length_names[_i]] = _lengths[$ _length_names[_i]];
        gmt_check("flex.struct.length." + _length_names[_i], function() { return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node(global.gmt_flex_args))); });
    }
    gmt_check("flex.struct.other", function() { return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ other: 5 }))); });
    gmt_check("flex.struct.data_names", function() { return variable_struct_get_names(flexpanel_node_get_struct(flexpanel_create_node({ data: { x: 1 } }))); });
    gmt_check("flex.struct.data_type", function() { return typeof(flexpanel_node_get_struct(flexpanel_create_node({ data: { x: 1 } })).data); });
    gmt_check("flex.struct.element_sprite", function() { return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ layerElements: [{ type: "Sprite", spriteIndex: spr_box }] }))); });
    gmt_check("flex.struct.element_instance", function() { return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ layerElements: [{ type: "Instance", instanceObjectIndex: obj_ui_a }] }))); });
    gmt_check("flex.struct.element_text", function() { return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ layerElements: [{ type: "Text", textText: "hi" }] }))); });
    gmt_check("flex.struct.element_create", function() { flexpanel_create_node({ layerElements: [{ type: "Sprite", spriteIndex: spr_box }] }); return 1; });
    gmt_check("flex.node.text", function() { return string_letters(string(flexpanel_create_node())); });
    gmt_check("flex.struct.data", function() { return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ data: { x: 1 }, other: 5 }))); });
    gmt_check("flex.struct.elements", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ layerElements: [
            { type: "Sprite", spriteIndex: spr_box }, { type: "Instance", instanceObjectIndex: obj_ui_a }, { type: "Text", textText: "hi" }] })));
    });
    gmt_check("flex.struct.elements_set", function() {
        return gmt_flex_text(flexpanel_node_get_struct(flexpanel_create_node({ layerElements: [
            { type: "Sprite", spriteIndex: spr_box, elementOrder: 3, flexVisible: false, flexAnchor: "BottomRight", flexStretchWidth: true, flexTileVertical: true,
              flexStretchKeepAspect: false, spriteOffsetX: 5, spriteColour: 0x80FF0000, spriteAngle: 30 },
            { type: "Instance", instanceObjectIndex: obj_ui_a, instanceVariables: { given: 5 }, stretchHeight: true, keepAspect: true }] })));
    });

    gmt_check("flex.style.defaults", function() {
        var _n = flexpanel_create_node();
        return [flexpanel_node_style_get_align_content(_n), flexpanel_node_style_get_align_items(_n), flexpanel_node_style_get_align_self(_n),
                flexpanel_node_style_get_justify_content(_n), flexpanel_node_style_get_flex_direction(_n), flexpanel_node_style_get_flex_wrap(_n),
                flexpanel_node_style_get_position_type(_n), flexpanel_node_style_get_display(_n), flexpanel_node_style_get_flex(_n),
                flexpanel_node_style_get_flex_grow(_n), flexpanel_node_style_get_flex_shrink(_n), flexpanel_node_style_get_direction(_n)];
    });
    gmt_check("flex.style.default_lengths", function() {
        var _n = flexpanel_create_node();
        return [gmt_flex_text(flexpanel_node_style_get_width(_n)), gmt_flex_text(flexpanel_node_style_get_min_height(_n)), gmt_flex_text(flexpanel_node_style_get_flex_basis(_n)),
                gmt_flex_text(flexpanel_node_style_get_margin(_n, flexpanel_edge.left)), gmt_flex_text(flexpanel_node_style_get_position(_n, flexpanel_edge.top)),
                flexpanel_node_style_get_border(_n, flexpanel_edge.left), flexpanel_node_style_get_gap(_n, flexpanel_gutter.row), flexpanel_node_style_get_aspect_ratio(_n)];
    });
    gmt_check("flex.style.set", function() {
        var _n = flexpanel_create_node();
        flexpanel_node_style_set_align_content(_n, flexpanel_align.space_between); flexpanel_node_style_set_align_items(_n, flexpanel_align.baseline);
        flexpanel_node_style_set_align_self(_n, flexpanel_align.flex_end); flexpanel_node_style_set_justify_content(_n, flexpanel_justify.space_evenly);
        flexpanel_node_style_set_flex_direction(_n, flexpanel_flex_direction.row); flexpanel_node_style_set_flex_wrap(_n, flexpanel_wrap.reverse);
        flexpanel_node_style_set_position_type(_n, flexpanel_position_type.absolute); flexpanel_node_style_set_flex(_n, 1.5);
        flexpanel_node_style_set_flex_grow(_n, 2); flexpanel_node_style_set_flex_shrink(_n, 3); flexpanel_node_style_set_direction(_n, flexpanel_direction.RTL);
        return [flexpanel_node_style_get_align_content(_n), flexpanel_node_style_get_align_items(_n), flexpanel_node_style_get_align_self(_n),
                flexpanel_node_style_get_justify_content(_n), flexpanel_node_style_get_flex_direction(_n), flexpanel_node_style_get_flex_wrap(_n),
                flexpanel_node_style_get_position_type(_n), flexpanel_node_style_get_flex(_n), flexpanel_node_style_get_flex_grow(_n),
                flexpanel_node_style_get_flex_shrink(_n), flexpanel_node_style_get_direction(_n)];
    });
    gmt_check("flex.style.set_lengths", function() {
        var _n = flexpanel_create_node();
        flexpanel_node_style_set_width(_n, 30, flexpanel_unit.percent); flexpanel_node_style_set_height(_n, 40, flexpanel_unit.point);
        flexpanel_node_style_set_max_width(_n, 50, flexpanel_unit.point); flexpanel_node_style_set_flex_basis(_n, 60, flexpanel_unit.percent);
        flexpanel_node_style_set_margin(_n, flexpanel_edge.left, 7); flexpanel_node_style_set_margin(_n, flexpanel_edge.top, 8, flexpanel_unit.percent);
        flexpanel_node_style_set_padding(_n, flexpanel_edge.all_edges, 9); flexpanel_node_style_set_border(_n, flexpanel_edge.right, 3);
        flexpanel_node_style_set_position(_n, flexpanel_edge.right, 11, flexpanel_unit.point); flexpanel_node_style_set_gap(_n, flexpanel_gutter.all_gutters, 12);
        return [gmt_flex_text(flexpanel_node_style_get_width(_n)), gmt_flex_text(flexpanel_node_style_get_height(_n)), gmt_flex_text(flexpanel_node_style_get_max_width(_n)),
                gmt_flex_text(flexpanel_node_style_get_flex_basis(_n)), gmt_flex_text(flexpanel_node_style_get_margin(_n, flexpanel_edge.left)),
                gmt_flex_text(flexpanel_node_style_get_margin(_n, flexpanel_edge.top)), gmt_flex_text(flexpanel_node_style_get_padding(_n, flexpanel_edge.all_edges)),
                gmt_flex_text(flexpanel_node_style_get_padding(_n, flexpanel_edge.left)), flexpanel_node_style_get_border(_n, flexpanel_edge.right),
                gmt_flex_text(flexpanel_node_style_get_position(_n, flexpanel_edge.right)), flexpanel_node_style_get_gap(_n, flexpanel_gutter.all_gutters),
                flexpanel_node_style_get_gap(_n, flexpanel_gutter.row)];
    });

    // Layout
    gmt_check("flex.position.before", function() { return gmt_flex_text(flexpanel_node_layout_get_position(flexpanel_create_node({ width: 5 }))); });
    gmt_check("flex.position.all", function() {
        var _n = flexpanel_create_node({ width: 200, height: 100, padding: 5, nodes: [{ name: "a", width: 50, height: 20, margin: 3, padding: "10%", border: 1, nodes: [{ name: "b", height: 90 }] }] });
        flexpanel_calculate_layout(_n, 200, 100, flexpanel_direction.LTR);
        var _a = flexpanel_node_get_child(_n, "a");
        return [gmt_flex_text(flexpanel_node_layout_get_position(_n)), gmt_flex_text(flexpanel_node_layout_get_position(_a)), gmt_flex_text(flexpanel_node_layout_get_position(flexpanel_node_get_child(_n, "b"), false))];
    });
    gmt_flex_layout("column", { padding: 10, nodes: [{ height: 20 }, { height: 30, width: 50 }, { flex: 1 }] });
    gmt_flex_layout("row", { flexDirection: "row", gap: 5, nodes: [{ width: 20 }, { flexGrow: 1 }, { flexGrow: 2 }, { width: 30, height: 40 }] });
    gmt_flex_layout("rtl", { flexDirection: "row", nodes: [{ width: 20 }, { width: 30 }] }, 200, 100, flexpanel_direction.RTL);
    gmt_flex_layout("wrap", { flexDirection: "row", flexWrap: "wrap", gapRow: 4, gapColumn: 6, nodes: [{ width: 90, height: 10 }, { width: 90, height: 20 }, { width: 90, height: 30 }] });
    gmt_flex_layout("justify", { flexDirection: "row", justifyContent: "space-between", alignItems: "center", nodes: [{ width: 20, height: 10 }, { width: 20, height: 30 }, { width: 20, height: 50 }] });
    gmt_flex_layout("percent", { nodes: [{ width: "50%", height: "33%", marginLeft: "10%", nodes: [{ width: "50%", height: "50%" }] }] });
    gmt_flex_layout("absolute", { nodes: [{ height: 10 }, { position: "absolute", right: 5, bottom: 6, width: 20, height: 10 }, { position: "absolute", left: 1, right: 1, top: 2, height: 3 }] });
    gmt_flex_layout("minmax", { flexDirection: "row", nodes: [{ flexGrow: 1, maxWidth: 30 }, { flexGrow: 1, minHeight: 10 }, { width: 10, minWidth: 25 }] });
    gmt_flex_layout("shrink", { flexDirection: "row", nodes: [{ width: 150, flexShrink: 1 }, { width: 150, flexShrink: 2 }, { width: 20 }] });
    gmt_flex_layout("aspect", { alignItems: "flex-start", nodes: [{ width: 60, aspectRatio: 2 }, { height: 30, aspectRatio: 1.5 }] });
    gmt_flex_layout("thirds", { flexDirection: "row", nodes: [{ flex: 1 }, { flex: 1 }, { flex: 1 }] }, 100, 50);
    gmt_flex_layout("none", { nodes: [{ height: 10, display: "none" }, { height: 20 }] });
    gmt_flex_layout("margin_auto", { flexDirection: "row", nodes: [{ width: 20, height: 10, marginLeft: "auto" }] });
    gmt_flex_layout("reverse", { flexDirection: "column-reverse", alignItems: "flex-end", nodes: [{ width: 20, height: 10 }, { width: 30, height: 15 }] });
    gmt_flex_layout("no_size", { padding: 4, nodes: [{ width: 20, height: 10 }, { width: 30, height: 15 }] }, undefined, undefined);
    gmt_check("flex.rounding", function() {
        var _r = [flexpanel_get_rounding_scale()], _n = flexpanel_create_node({ flexDirection: "row", nodes: [{ flex: 1 }, { flex: 1 }, { flex: 1 }] });
        flexpanel_set_rounding_scale(0); array_push(_r, flexpanel_get_rounding_scale());
        flexpanel_calculate_layout(_n, 100, 50, flexpanel_direction.LTR); array_push(_r, gmt_flex_boxes(_n));
        flexpanel_set_rounding_scale(1);
        return _r;
    });
    gmt_check("flex.measure", function() {
        var _n = flexpanel_create_node({ alignItems: "flex-start", nodes: [{ name: "m" }, { height: 5 }] }), _m = flexpanel_node_get_child(_n, "m"), _r = [];
        var _f = method({ seen: [] }, function(_w, _wm, _h, _hm) { array_push(seen, [_w, _wm, _h, _hm]); return { width: 33, height: 12 }; });
        array_push(_r, flexpanel_node_get_measure_function(_m));
        flexpanel_node_set_measure_function(_m, _f);
        flexpanel_calculate_layout(_n, 200, 100, flexpanel_direction.LTR);
        array_push(_r, gmt_flex_boxes(_n)); array_push(_r, method_get_self(_f).seen); array_push(_r, flexpanel_node_get_measure_function(_m) == _f);
        return _r;
    });
    gmt_check("flex.measure.not_leaf", function() {
        flexpanel_node_set_measure_function(flexpanel_create_node({ nodes: [{ }] }), function() { return { width: 1, height: 1 }; });
        return "no error";
    });
}

// ---- UI layers

function gmt_ui_boxes(_name) { return gmt_flex_boxes(layer_get_flexpanel_node(_name)); }
function gmt_ui_things() {  // where the instances on UI layers are
    var _r = [];
    with (all) if (on_ui_layer) array_push(_r, object_get_name(object_index) + " " + layer_get_name(layer) + " " + string([x, y, image_xscale, image_yscale]));
    array_sort(_r, true);
    return _r;
}
function gmt_ui_elements(_name) {
    var _all = layer_get_all_elements(_name), _r = [];
    for (var _i = 0; _i < array_length(_all); _i++) {
        var _e = _all[_i], _t = layer_get_element_type(_e);
        if (_t == layerelementtype_sprite) array_push(_r, "sprite " + sprite_get_name(layer_sprite_get_sprite(_e)) + " " + string([layer_sprite_get_x(_e), layer_sprite_get_y(_e), layer_sprite_get_xscale(_e), layer_sprite_get_yscale(_e)]));
        else if (_t == layerelementtype_instance) array_push(_r, "instance");
        else array_push(_r, "type " + string(_t));
    }
    return _r;
}
