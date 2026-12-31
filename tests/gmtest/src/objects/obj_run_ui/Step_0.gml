if (!gmt_since(2024)) { room_goto(rm_net); exit; }  // no UI layers and flex panels yet
steps++;
if (room == rm_ui_next) {
    if (steps == 2) {
        gmt_check("ui.next.log", function() { return global.gmt_ui_log; });
        gmt_check("ui.next.things", function() { return [gmt_ui_things(), layer_get_visible("ui_hud"), layer_get_visible("ui_view"), instance_exists(global.gmt_ui_same), global.gmt_ui_same.steps > 3]; });
        layer_set_visible("ui_hud", false); layer_set_visible("ui_view", false);
    }
    if (steps == 3) { gmt_check("ui.next.hidden", function() { return [instance_number(obj_ui_a), instance_number(obj_ui_b), instance_exists(global.gmt_ui_same)]; }); room_goto_next(); }
    exit;
}
switch (steps) {
    case 1:
        gmt_run([["flex", gmt_flex]]);
        gmt_check("ui.start.log", function() { return global.gmt_ui_log; });
        gmt_check("ui.start.layers", function() {
            var _r = [], _all = layer_get_all();
            for (var _i = 0; _i < array_length(_all); _i++)
                if (layer_get_type(_all[_i]) != layer_type_room) array_push(_r, [layer_get_name(_all[_i]), layer_get_type(_all[_i]), layer_get_depth(_all[_i]), layer_get_visible(_all[_i])]);
            array_push(_r, [layer_type_unknown, layer_type_room, layer_type_ui_viewports, layer_type_ui_display, layer_get_type("Instances"), layer_get_type("nothing")]);
            return _r;
        });
        gmt_check("ui.start.instances", function() { return [instance_number(obj_ui_a), instance_number(obj_ui_b), on_ui_layer]; });
        gmt_check("ui.start.node", function() { return [typeof(layer_get_flexpanel_node("ui_hud")), layer_get_flexpanel_node("Instances"), layer_get_flexpanel_node("nothing"), flexpanel_node_get_name(layer_get_flexpanel_node("ui_view"))]; });
        gmt_check("ui.start.struct_hud", function() { return gmt_flex_text(flexpanel_node_get_struct(layer_get_flexpanel_node("ui_hud"))); });
        gmt_check("ui.start.struct_view", function() { return gmt_flex_text(flexpanel_node_get_struct(layer_get_flexpanel_node("ui_view"))); });
        gmt_check("ui.start.elements", function() { return [gmt_ui_elements("ui_hud"), gmt_ui_elements("ui_view")]; });
        break;
    case 2:
        layer_set_visible("ui_hud", true); layer_set_visible("ui_view", true);
        gmt_check("ui.shown.instances", function() { return [instance_number(obj_ui_a), instance_number(obj_ui_b)]; });
        gmt_check("ui.shown.boxes", function() { return [gmt_ui_boxes("ui_hud"), gmt_ui_boxes("ui_view")]; });
        gmt_check("ui.shown.things", gmt_ui_things);
        global.gmt_ui_same = instance_find(obj_ui_b, 0);
        break;
    case 4:
        gmt_check("ui.drawn.boxes", function() { return [gmt_ui_boxes("ui_hud"), gmt_ui_boxes("ui_view")]; });
        gmt_check("ui.drawn.things", gmt_ui_things);
        gmt_check("ui.drawn.elements", function() { return [gmt_ui_elements("ui_hud"), gmt_ui_elements("ui_view")]; });
        gmt_check("ui.drawn.events", function() { var _r = []; with (obj_ui_a) array_push(_r, layer_get_name(layer) + " " + string([steps, draws, guis])); array_sort(_r, true); return _r; });
        gmt_check("ui.collisions", function() {
            // Instances on UI layers and in the room don't meet, though their boxes do.
            var _hud = noone, _view = noone, _r = [];
            with (obj_ui_a) if (layer_get_name(layer) == "ui_hud") _hud = id; else _view = id;
            var _here = instance_create_layer(_hud.x, _hud.y, "Instances", obj_base);
            with (_here) array_push(_r, place_meeting(x, y, obj_ui_a), instance_position(x + 2, y + 2, obj_ui_a), collision_point(x + 2, y + 2, obj_ui_a, false, false));
            with (_hud) array_push(_r, place_meeting(x, y, obj_base), position_meeting(x + 2, y + 2, obj_ui_a), place_meeting(_view.x, _view.y, obj_ui_a), collision_rectangle(0, 0, 900, 500, obj_ui_a, false, true) == _view);
            with (_view) array_push(_r, place_meeting(_hud.x, _hud.y, obj_ui_a));
            instance_destroy(_here);
            return _r;
        });
        gmt_check("ui.mouse", function() { var _r = []; with (obj_ui_a) if (layer_get_name(layer) == "ui_hud") array_push(_r, mouse_x == device_mouse_x_to_gui(0)); return _r; });
        break;
    case 5:  // an element moved by its own functions keeps its place in the panel
        gmt_check("ui.sprite_x", function() {
            var _all = layer_get_all_elements("ui_view"), _e = -1;
            for (var _i = 0; _i < array_length(_all); _i++) if (layer_get_element_type(_all[_i]) == layerelementtype_sprite) { _e = _all[_i]; break; }
            var _r = [sprite_get_name(layer_sprite_get_sprite(_e)), layer_sprite_get_x(_e)];
            layer_sprite_x(_e, layer_sprite_get_x(_e) + 3); array_push(_r, layer_sprite_get_x(_e));
            moved = _e; return _r;
        });
        layer_x("ui_view", 12); layer_y("ui_view", 13);
        gmt_check("ui.layer_x", function() { return [layer_get_x("ui_view"), layer_get_y("ui_view")]; });
        break;
    case 7:
        gmt_check("ui.moved", function() { return [layer_sprite_get_x(moved), gmt_ui_things(), gmt_ui_boxes("ui_view")]; });
        layer_x("ui_view", 0); layer_y("ui_view", 0); layer_sprite_x(moved, layer_sprite_get_x(moved) - 3);
        break;
    case 8:  // a panel put in while the game runs brings its elements to life
        gmt_check("ui.insert", function() {
            var _before = array_length(global.gmt_ui_log);
            added = flexpanel_create_node({ name: "added", width: 70, height: 40, layerElements: [
                { type: "Instance", instanceObjectIndex: obj_ui_b, instanceVariables: { given: 5 }, elementOrder: 2, instanceOffsetX: 4 },
                { type: "Sprite", spriteIndex: spr_box, elementOrder: 1, flexAnchor: "BottomRight", spriteScaleX: 2 }] });
            flexpanel_node_insert_child(layer_get_flexpanel_node("ui_hud"), added, 1);
            var _new = [];
            array_copy(_new, 0, global.gmt_ui_log, _before, array_length(global.gmt_ui_log) - _before);
            return [_new, instance_number(obj_ui_b), gmt_ui_things(), gmt_ui_elements("ui_hud")];
        });
        gmt_check("ui.insert.struct", function() { return gmt_flex_text(flexpanel_node_get_struct(added)); });
        break;
    case 10:
        gmt_check("ui.insert.boxes", function() { return [gmt_ui_boxes("ui_hud"), gmt_ui_things()]; });
        flexpanel_node_style_set_display(added, flexpanel_display.none);
        break;
    case 12:
        gmt_check("ui.display_none", function() { return [gmt_ui_boxes("ui_hud"), gmt_ui_things(), instance_number(obj_ui_b)]; });
        flexpanel_node_style_set_display(added, flexpanel_display.flex);
        flexpanel_node_style_set_width(flexpanel_node_get_child(layer_get_flexpanel_node("ui_hud"), "p_fixed"), 60, flexpanel_unit.point);
        break;
    case 14:
        gmt_check("ui.resized", function() { return [gmt_ui_boxes("ui_hud"), gmt_ui_things()]; });
        gmt_check("ui.delete", function() { flexpanel_delete_node(added, true); return [flexpanel_node_get_num_children(layer_get_flexpanel_node("ui_hud")), instance_number(obj_ui_b), array_length(gmt_ui_elements("ui_hud"))]; });
        gmt_check("ui.delete_root", function() { flexpanel_delete_node(layer_get_flexpanel_node("ui_empty")); return "no error"; });
        flexpanel_node_style_set_width(flexpanel_node_get_child(layer_get_flexpanel_node("ui_hud"), "p_fixed"), 100, flexpanel_unit.point);
        break;
    case 16: global.gmt_ui_log = []; room_goto_next(); break;
}
