// Instances, objects, layers and tile maps, in the room rm_world.
function gmt_instances() {
    gmt_check("inst.room", function() {
        return [instance_number(obj_base), instance_number(obj_child), instance_number(all), instance_number(obj_wall), instance_count,
            gmt_who([instance_find(obj_base, 0), instance_find(obj_base, 1), instance_find(obj_base, 2), instance_find(all, 0), instance_find(obj_child, 0)])];
    });
    gmt_check("inst.exists", function() {
        var _i = instance_create_depth(10, 20, 5, obj_wall), _r = [instance_exists(_i), instance_exists(obj_wall), instance_exists(noone), instance_exists(all)];
        instance_destroy(_i);
        array_push(_r, instance_exists(_i), instance_exists(obj_wall), instance_number(obj_wall));
        return _r;
    });
    gmt_check("inst.create_struct", function() {
        var _i = instance_create_layer(1, 2, "Instances", obj_base, { image_xscale: 3, tag: "hi", x: 77 });
        var _r = [_i.x, _i.y, _i.image_xscale, _i.tag, _i.sprite_width, layer_get_name(_i.layer), _i.depth];
        instance_destroy(_i);
        return _r;
    });
    gmt_check("inst.create_depth", function() {
        var _i = instance_create_depth(1, 2, 77, obj_base), _r = [_i.depth, _i.layer != -1, layer_exists(_i.layer), layer_get_depth(_i.layer), layer_get_name(_i.layer) == ""];
        _i.depth = 50; array_push(_r, _i.depth, layer_get_depth(_i.layer));
        _i.layer = layer_get_id("Instances"); array_push(_r, _i.depth);
        instance_destroy(_i);
        return _r;
    });
    gmt_check("inst.defaults", function() {
        var _i = instance_create_depth(3, 4, 0, obj_child), _r;
        with (_i) _r = [visible, solid, persistent, image_index, image_speed, image_alpha, image_angle, image_xscale, image_blend, image_number,
            sprite_width, sprite_height, sprite_xoffset, sprite_yoffset, xstart, ystart, xprevious, yprevious, friction, gravity, gravity_direction,
            path_index, path_position, path_speed, path_scale, timeline_index, timeline_position, timeline_running, alarm[0], alarm[11], mask_index,
            sprite_get_name(sprite_index), object_get_name(object_index), in_sequence, direction, speed, layer_get_name(layer) != ""];
        instance_destroy(_i);
        return _r;
    });
    gmt_check("inst.scaled", function() {
        var _i = instance_create_depth(3, 4, 0, obj_child), _r;
        with (_i) { image_xscale = -2; image_yscale = 0.5; _r = [sprite_width, sprite_height, sprite_xoffset, sprite_yoffset, image_number]; }
        instance_destroy(_i);
        return _r;
    });
    gmt_check("inst.copy", function() {
        var _i = instance_create_depth(3, 4, 0, obj_child), _r;
        _i.extra = [1, 2]; _i.image_angle = 45; _i.alarm[2] = 30;
        var _j; with (_i) _j = instance_copy(false);
        _r = [_j != _i, _j.x, _j.extra, _j.extra == _i.extra, _j.image_angle, _j.alarm[2], object_get_name(_j.object_index)];
        instance_destroy(_i); instance_destroy(_j);
        return _r;
    });
    gmt_check("inst.change", function() {
        var _i = instance_create_depth(3, 4, 0, obj_child), _r;
        _i.extra = 5; _i.image_angle = 45;
        with (_i) instance_change(obj_wall, true);
        _r = [object_get_name(_i.object_index), sprite_get_name(_i.sprite_index), _i.solid, _i.extra, _i.image_angle, instance_number(obj_wall), instance_number(obj_child), _i.x];
        instance_destroy(_i);
        return _r;
    });
    gmt_check("inst.with_order", function() {
        var _r = [], _a = [];
        for (var _i = 0; _i < 4; _i++) array_push(_a, instance_create_depth(10 + _i, 0, 10 - _i, _i % 2 ? obj_base : obj_child));
        with (obj_base) array_push(_r, x);
        with (all) if (x >= 10 && x < 20) array_push(_r, x);
        with (obj_child) { if (x == 10) instance_destroy(); else array_push(_r, x); }
        with (obj_base) { array_push(_r, x); if (x == 11) with (obj_base) if (x == 13) instance_destroy(); }
        array_push(_r, instance_exists(_a[3]));
        for (var _i = 0; _i < 4; _i++) if (instance_exists(_a[_i])) instance_destroy(_a[_i]);
        return _r;
    });
    gmt_check("inst.with_other", function() {
        var _i = instance_create_depth(33, 0, 0, obj_base), _r = [];
        with (_i) { array_push(_r, x); with (obj_child) array_push(_r, x, other.x); with (self) array_push(_r, x, other.x); with (other) array_push(_r, id == other.id); }
        instance_destroy(_i);
        return _r;
    });
    gmt_check("inst.deactivate", function() {
        var _i = instance_create_depth(700, 500, 0, obj_base), _r = [instance_number(obj_base)];
        instance_deactivate_object(_i); array_push(_r, instance_exists(_i), instance_number(obj_base), _i.x);
        instance_activate_object(_i); array_push(_r, instance_exists(_i), instance_number(obj_base));
        instance_deactivate_object(obj_base); array_push(_r, instance_number(obj_base), instance_number(obj_child));
        instance_activate_object(obj_child); array_push(_r, instance_number(obj_base));
        instance_activate_all(); array_push(_r, instance_number(obj_base));
        instance_deactivate_region(690, 490, 50, 50, true, true); array_push(_r, instance_exists(_i), instance_number(obj_base));
        instance_activate_region(690, 490, 50, 50, true); array_push(_r, instance_exists(_i));
        instance_deactivate_region(690, 490, 50, 50, false, true); array_push(_r, instance_number(obj_base), instance_exists(_i));
        instance_activate_all();
        instance_deactivate_all(true); array_push(_r, instance_number(all)); instance_activate_all(); array_push(_r, instance_number(all));
        instance_destroy(_i);
        return _r;
    });
    gmt_check("inst.deactivate_layer", function() {
        instance_deactivate_layer("Instances"); var _r = [instance_number(obj_base)];
        instance_activate_layer("Instances"); array_push(_r, instance_number(obj_base));
        return _r;
    });
    gmt_check("inst.id_list", function() {
        var _n = 0;
        for (var _i = 0; _i < instance_count; _i++) if (instance_exists(instance_id[_i])) _n++;
        return [_n == instance_count, instance_id_get(0) == instance_id[0], instance_id_get(9999)];
    });
    gmt_check("inst.variables", function() {
        var _i = instance_create_depth(3, 4, 0, obj_child), _r;
        variable_instance_set(_i, "one", 1); _i.two = "2";
        var _names = variable_instance_get_names(_i); array_sort(_names, true);
        _r = [_names, variable_instance_exists(_i, "one"), variable_instance_exists(_i, "three"), variable_instance_get(_i, "three"), variable_instance_get(_i, "x"),
            variable_instance_names_count(_i), instance_exists(_i), is_struct(_i), is_ptr(_i), is_real(_i), is_handle(_i)];
        instance_destroy(_i);
        return _r;
    });
    gmt_check("inst.typeof", function() {
        var _i = instance_find(obj_base, 0);
        return [typeof(_i), typeof(_i.id), typeof(obj_base), typeof(spr_box), typeof(layer_get_id("Instances")), typeof(rm_world), typeof(noone), typeof(all),
            typeof(layer_tilemap_get_id("Tiles")), typeof(ts_tiles), string(obj_base), string(spr_box), string(rm_world), string(ts_tiles), string(gmt_world),
            typeof(ds_list_create()), typeof(surface_create(4, 4)), typeof(camera_create()), typeof(buffer_create(1, buffer_grow, 1)), typeof(path_add())];
    });
    gmt_check("obj.get", function() {
        return [object_exists(obj_child), object_exists(-1), object_exists(9999), object_get_name(obj_child), object_get_name(9999), sprite_get_name(object_get_sprite(obj_child)),
            object_get_parent(obj_child) == obj_base, object_get_parent(obj_base), object_get_mask(obj_child), object_get_solid(obj_wall), object_get_visible(obj_wall),
            object_get_persistent(obj_gmtest), object_get_physics(obj_wall), object_get_physics(obj_phy_ball), object_is_ancestor(obj_child, obj_base),
            object_is_ancestor(obj_base, obj_child), object_is_ancestor(obj_base, obj_base), object_get_parent(9999), object_get_sprite(9999), object_get_sprite(obj_gmtest)];
    });
    gmt_check("obj.set", function() {
        object_set_sprite(obj_mover, spr_disc); object_set_solid(obj_mover, true); object_set_visible(obj_mover, false); object_set_mask(obj_mover, spr_box); object_set_persistent(obj_mover, false);
        var _i = instance_create_depth(0, 0, 0, obj_mover);
        var _r = [sprite_get_name(_i.sprite_index), _i.solid, _i.visible, sprite_get_name(_i.mask_index), object_get_visible(obj_mover), sprite_get_name(object_get_mask(obj_mover))];
        instance_destroy(_i);
        object_set_sprite(obj_mover, spr_mid); object_set_solid(obj_mover, false); object_set_visible(obj_mover, true); object_set_mask(obj_mover, -1);
        return _r;
    });
}

function gmt_kind_name(_t) {
    switch (_t) {
        case layerelementtype_undefined: return "undefined"; case layerelementtype_background: return "background";
        case layerelementtype_instance: return "instance"; case layerelementtype_oldtilemap: return "oldtilemap";
        case layerelementtype_sprite: return "sprite"; case layerelementtype_tilemap: return "tilemap";
        case layerelementtype_particlesystem: return "particlesystem"; case layerelementtype_tile: return "tile";
        case layerelementtype_sequence: return "sequence";
    }
    if (gmt_since(2024) && _t == layerelementtype_text) return "text";
    return "?" + string(_t);
}

function gmt_layers() {
    gmt_check("layer.room", function() {
        var _all = layer_get_all(), _r = [array_length(_all)];
        for (var _i = 0; _i < array_length(_all); _i++) {
            var _e = layer_get_all_elements(_all[_i]), _k = [];
            for (var _j = 0; _j < array_length(_e); _j++) array_push(_k, gmt_kind_name(layer_get_element_type(_e[_j])));
            array_push(_r, layer_get_name(_all[_i]), layer_get_depth(_all[_i]), _k);
        }
        return _r;
    });
    gmt_check("layer.get", function() {
        var _l = layer_get_id("Tiles");
        return [layer_exists("Tiles"), layer_exists(_l), layer_exists("nope"), layer_get_id("nope"), layer_get_id("tiles") == _l, array_get(layer_get_id_at_depth(200), 0) == _l, layer_get_id_at_depth(12345),
            layer_get_visible(_l), layer_get_x(_l), layer_get_y(_l), layer_get_hspeed(_l), layer_get_vspeed(_l), layer_get_script_begin(_l), layer_get_script_end(_l), layer_get_shader(_l),
            layer_get_target_room() == room];
    });
    gmt_check("layer.create", function() {
        var _a = layer_create(55), _b = layer_create(-5, "mine"), _c = layer_create(55, "mine");
        var _r = [layer_get_name(_a) == "", layer_get_name(_b), layer_get_depth(_b), layer_get_id("mine") == _b, layer_get_id("mine") == _c, array_length(layer_get_id_at_depth(55)),
            layer_get_all_elements(_a), layer_get_visible(_a)];
        layer_depth(_b, 56); array_push(_r, layer_get_depth("mine"));
        layer_destroy(_a); layer_destroy(_b); layer_destroy(_c);
        array_push(_r, layer_exists(_a), layer_exists("mine"));
        return _r;
    });
    gmt_check("layer.move", function() {
        var _l = layer_create(5, "moving"), _r;
        layer_x(_l, 12.5); layer_y("moving", -3); layer_hspeed(_l, 2); layer_vspeed(_l, 0.5); layer_set_visible(_l, false);
        _r = [layer_get_x(_l), layer_get_y(_l), layer_get_hspeed(_l), layer_get_vspeed(_l), layer_get_visible("moving")];
        layer_destroy(_l);
        return _r;
    });
    gmt_check("layer.sprite_room", function() {
        var _s = layer_sprite_get_id("Assets", "graphic_0");
        return [layer_sprite_exists("Assets", _s), sprite_get_name(layer_sprite_get_sprite(_s)), layer_sprite_get_x(_s), layer_sprite_get_y(_s), layer_sprite_get_xscale(_s), layer_sprite_get_yscale(_s),
            layer_sprite_get_angle(_s), layer_sprite_get_blend(_s), gmt_nums([layer_sprite_get_alpha(_s)]), layer_sprite_get_index(_s), layer_sprite_get_speed(_s), layer_get_name(layer_get_element_layer(_s)), typeof(_s)];
    });
    gmt_check("layer.sprite_create", function() {
        var _l = layer_create(5), _s = layer_sprite_create(_l, 10, 20, spr_frames), _r;
        _r = [layer_sprite_get_xscale(_s), layer_sprite_get_blend(_s), layer_sprite_get_alpha(_s), layer_sprite_get_index(_s), layer_sprite_get_speed(_s)];
        layer_sprite_x(_s, 11); layer_sprite_y(_s, 21); layer_sprite_xscale(_s, 2); layer_sprite_yscale(_s, 3); layer_sprite_angle(_s, 400); layer_sprite_blend(_s, c_red);
        layer_sprite_alpha(_s, 0.25); layer_sprite_index(_s, 4); layer_sprite_speed(_s, 0.5); layer_sprite_change(_s, spr_box);
        array_push(_r, layer_sprite_get_x(_s), layer_sprite_get_y(_s), layer_sprite_get_xscale(_s), layer_sprite_get_yscale(_s), layer_sprite_get_angle(_s), layer_sprite_get_blend(_s),
            layer_sprite_get_alpha(_s), layer_sprite_get_index(_s), layer_sprite_get_speed(_s), sprite_get_name(layer_sprite_get_sprite(_s)));
        var _m = layer_create(6); layer_element_move(_s, _m); array_push(_r, array_length(layer_get_all_elements(_l)), layer_get_element_layer(_s) == _m);
        layer_sprite_destroy(_s); array_push(_r, layer_sprite_exists(_m, _s), array_length(layer_get_all_elements(_m)), layer_sprite_get_x(_s), layer_sprite_get_sprite(_s));
        layer_destroy(_l); layer_destroy(_m);
        return _r;
    });
    gmt_check("layer.background", function() {
        var _b = layer_background_get_id("Background"), _r = [layer_background_exists("Background", _b), layer_background_get_sprite(_b), layer_background_get_blend(_b), layer_background_get_visible(_b),
            layer_background_get_htiled(_b), layer_background_get_stretch(_b), layer_background_get_xscale(_b), layer_background_get_speed(_b), layer_background_get_index(_b), layer_background_get_alpha(_b)];
        var _l = layer_create(400), _c = layer_background_create(_l, spr_frames);
        array_push(_r, layer_background_get_blend(_c), layer_background_get_visible(_c), layer_background_get_htiled(_c), layer_background_get_vtiled(_c), layer_background_get_stretch(_c), layer_background_get_alpha(_c),
            layer_background_get_speed(_c), layer_background_get_xscale(_c));
        layer_background_visible(_c, false); layer_background_htiled(_c, true); layer_background_vtiled(_c, true); layer_background_stretch(_c, true); layer_background_xscale(_c, 2); layer_background_yscale(_c, 3);
        layer_background_blend(_c, c_lime); layer_background_alpha(_c, 0.5); layer_background_index(_c, 2); layer_background_speed(_c, 7); layer_background_change(_c, spr_box);
        array_push(_r, layer_background_get_visible(_c), layer_background_get_htiled(_c), layer_background_get_vtiled(_c), layer_background_get_stretch(_c), layer_background_get_xscale(_c), layer_background_get_yscale(_c),
            layer_background_get_blend(_c), layer_background_get_alpha(_c), layer_background_get_index(_c), layer_background_get_speed(_c), sprite_get_name(layer_background_get_sprite(_c)));
        layer_background_sprite(_c, spr_disc); array_push(_r, sprite_get_name(layer_background_get_sprite(_c)));
        layer_background_destroy(_c); array_push(_r, layer_background_exists(_l, _c), layer_background_get_id(_l));
        layer_destroy(_l);
        return _r;
    });
    gmt_check("layer.instances", function() {
        var _l = layer_create(9, "live"), _i = instance_create_layer(5, 5, _l, obj_base), _e = layer_get_all_elements(_l), _r;
        _r = [array_length(_e), gmt_kind_name(layer_get_element_type(_e[0])), layer_instance_get_instance(_e[0]) == _i, layer_has_instance(_l, _i), layer_has_instance(_l, obj_base), layer_has_instance(_l, obj_child),
            layer_has_instance("Instances", _i), typeof(_e[0])];
        layer_add_instance("Instances", _i); array_push(_r, layer_get_name(_i.layer), _i.depth, layer_has_instance(_l, _i));
        layer_add_instance(_l, _i); layer_destroy_instances(_l); array_push(_r, instance_exists(_i), layer_exists(_l));
        _i = instance_create_layer(5, 5, _l, obj_base); layer_destroy(_l); array_push(_r, instance_exists(_i));
        return _r;
    });
    gmt_check("layer.text", function() {
        var _l = layer_create(9), _t = layer_text_create(_l, 3, 4, -1, "hello"), _r;
        _r = [layer_text_exists(_l, _t), gmt_kind_name(layer_get_element_type(_t)), layer_text_get_text(_t), layer_text_get_x(_t), layer_text_get_y(_t), layer_text_get_xscale(_t), layer_text_get_angle(_t), layer_text_get_blend(_t),
            layer_text_get_alpha(_t), layer_text_get_halign(_t), layer_text_get_valign(_t), layer_text_get_charspacing(_t), layer_text_get_linespacing(_t), layer_text_get_framew(_t), layer_text_get_frameh(_t), layer_text_get_wrap(_t),
            layer_text_get_xorigin(_t), layer_text_get_yorigin(_t), layer_text_get_font(_t)];
        layer_text_text(_t, "bye"); layer_text_halign(_t, textalign_center); layer_text_charspacing(_t, 3); layer_text_framew(_t, 50); layer_text_wrap(_t, true); layer_text_blend(_t, c_blue);
        array_push(_r, layer_text_get_text(_t), layer_text_get_halign(_t), layer_text_get_charspacing(_t), layer_text_get_framew(_t), layer_text_get_wrap(_t), layer_text_get_blend(_t));
        layer_text_destroy(_t); array_push(_r, layer_text_exists(_l, _t));
        layer_destroy(_l);
        return _r;
    });
    gmt_check("layer.particles", function() {
        var _l = layer_create(9, "sparks"), _p = part_system_create_layer(_l, false), _r;
        _r = [part_system_exists(_p), layer_get_name(part_system_get_layer(_p)), array_length(layer_get_all_elements(_l)), gmt_kind_name(layer_get_element_type(array_get(layer_get_all_elements(_l), 0)))];
        part_system_destroy(_p); array_push(_r, array_length(layer_get_all_elements(_l)));
        layer_destroy(_l);
        return _r;
    });
    gmt_check("layer.effects", function() {
        var _l = layer_create(9, "fx"), _r = [layer_get_fx(_l), layer_fx_is_enabled(_l)], _f = fx_create("_filter_tintfilter");
        array_push(_r, fx_get_name(_f), fx_get_single_layer(_f), layer_get_fx(_l));
        layer_set_fx(_l, _f); array_push(_r, fx_get_name(layer_get_fx(_l)), layer_fx_is_enabled(_l));
        layer_enable_fx(_l, false); array_push(_r, layer_fx_is_enabled(_l));
        layer_clear_fx(_l); array_push(_r, layer_get_fx(_l), fx_create(string_concat("_filter_", "nope")));
        layer_destroy(_l);
        return _r;
    });
    gmt_check("layer.force_depth", function() {
        var _r = [layer_is_draw_depth_forced(), layer_get_forced_depth()];
        layer_force_draw_depth(true, 30); array_push(_r, layer_is_draw_depth_forced(), layer_get_forced_depth());
        layer_force_draw_depth(false, 0); array_push(_r, layer_is_draw_depth_forced());
        return _r;
    });
}

function gmt_tilemaps() {
    global.tiles = layer_tilemap_get_id("Tiles");
    gmt_check("tiles.map", function() {
        var _t = global.tiles;
        return [layer_tilemap_exists("Tiles", _t), tilemap_get_width(_t), tilemap_get_height(_t), tilemap_get_tile_width(_t), tilemap_get_tile_height(_t), tilemap_get_x(_t), tilemap_get_y(_t),
            tileset_get_name(tilemap_get_tileset(_t)), tilemap_get_frame(_t), tilemap_get_mask(_t), tilemap_get_global_mask()];
    });
    gmt_check("tiles.data", function() {
        var _r = [];
        for (var _y = 0; _y < 4; _y++) for (var _x = 0; _x < 6; _x++) array_push(_r, tilemap_get(global.tiles, _x, _y));
        return _r;
    });
    gmt_check("tiles.outside", function() {
        var _t = global.tiles;
        return [tilemap_get(_t, -1, 0), tilemap_get(_t, 100, 0), tilemap_get_at_pixel(_t, 20, 3), tilemap_get_at_pixel(_t, -5, 3), tilemap_get_at_pixel(_t, 959, 543), tilemap_get_at_pixel(_t, 960, 0),
            tilemap_get_cell_x_at_pixel(_t, 33.5, 3), tilemap_get_cell_y_at_pixel(_t, 33.5, 47), tilemap_get_cell_x_at_pixel(_t, -5, 3), tilemap_get_cell_y_at_pixel(_t, 5, 2000)];
    });
    gmt_check("tiles.parts", function() {
        var _t = tilemap_get(global.tiles, 4, 1), _r = [tile_get_index(_t), tile_get_mirror(_t), tile_get_flip(_t), tile_get_rotate(_t), tile_get_empty(_t), tile_get_empty(0)];
        _t = tile_set_index(_t, 9); _t = tile_set_flip(_t, true); _t = tile_set_rotate(_t, true); _t = tile_set_mirror(_t, false);
        array_push(_r, _t, tile_get_index(_t), tile_get_mirror(_t), tile_get_flip(_t), tile_get_rotate(_t), tile_set_empty(_t), tile_set_index(5, 600000), tile_mirror, tile_flip, tile_rotate, tile_index_mask);
        return _r;
    });
    gmt_check("tiles.set", function() {
        var _t = global.tiles, _r = [], _set = function(_r, _t, _data, _x, _y) { var _ok = tilemap_set(_t, _data, _x, _y); array_push(_r, _ok, tilemap_get(_t, _x, _y)); };
        _set(_r, _t, 5, 20, 20); _set(_r, _t, 5, -1, 0); _set(_r, _t, 77, 21, 20);
        var _ok = tilemap_set_at_pixel(_t, tile_set_mirror(3, true), 352, 330); array_push(_r, _ok, tilemap_get(_t, 22, 20));
        tilemap_set(_t, 0, 20, 20); tilemap_set(_t, 0, 21, 20); tilemap_set(_t, 0, 22, 20);
        return _r;
    });
    gmt_check("tiles.create", function() {
        var _l = layer_create(250, "more"), _t = layer_tilemap_create(_l, 8, 4, ts_tiles, 5, 3), _r;
        _r = [tilemap_get_x(_t), tilemap_get_y(_t), tilemap_get_width(_t), tilemap_get_height(_t), tilemap_get(_t, 2, 2), layer_tilemap_get_id(_l) == _t];
        tilemap_set(_t, 1, 0, 0); tilemap_x(_t, 100.5); tilemap_y(_t, 7); array_push(_r, tilemap_get_x(_t), tilemap_get_y(_t), tilemap_get_at_pixel(_t, 101, 8), tilemap_get_at_pixel(_t, 100, 8));
        layer_x(_l, 32); array_push(_r, tilemap_get_at_pixel(_t, 101, 8), tilemap_get_at_pixel(_t, 133, 8)); layer_x(_l, 0);
        tilemap_set_width(_t, 7); tilemap_set_height(_t, 2); array_push(_r, tilemap_get_width(_t), tilemap_get_height(_t), tilemap_get(_t, 0, 0), tilemap_get(_t, 6, 1));
        tilemap_clear(_t, 4); array_push(_r, tilemap_get(_t, 6, 1)); tilemap_set_mask(_t, tile_index_mask); array_push(_r, tilemap_get_mask(_t)); tilemap_tileset(_t, ts_tiles);
        layer_tilemap_destroy(_t); array_push(_r, layer_tilemap_exists(_l, _t), layer_tilemap_get_id(_l), tilemap_get_width(_t));
        layer_destroy(_l);
        return _r;
    });
    gmt_check("tiles.set_info", function() {
        return [gmt_fields(tileset_get_info(ts_tiles), ["texture", "sprite_index"]), tileset_get_name(ts_tiles)];
    });
    gmt_check("tiles.set_uvs", function() { return [array_length(tileset_get_uvs(ts_tiles)), asset_get_type(ts_tiles), asset_get_type("ts_tiles") == asset_tiles, asset_get_index("ts_tiles") == ts_tiles]; });
    gmt_check("tiles.old", function() {
        var _l = layer_create(260), _t = layer_tile_create(_l, 10, 20, spr_tiles, 16, 0, 8, 12), _r;
        _r = [layer_tile_exists(_l, _t), gmt_kind_name(layer_get_element_type(_t)), layer_tile_get_x(_t), layer_tile_get_y(_t), sprite_get_name(layer_tile_get_sprite(_t)), layer_tile_get_region(_t), layer_tile_get_xscale(_t),
            layer_tile_get_blend(_t), layer_tile_get_alpha(_t), layer_tile_get_visible(_t)];
        layer_tile_x(_t, 1); layer_tile_region(_t, 1, 2, 3, 4); layer_tile_visible(_t, false); layer_tile_xscale(_t, 2); layer_tile_alpha(_t, 0.5); layer_tile_blend(_t, 255); layer_tile_change(_t, spr_box);
        array_push(_r, layer_tile_get_x(_t), layer_tile_get_region(_t), layer_tile_get_visible(_t), layer_tile_get_xscale(_t), layer_tile_get_alpha(_t), layer_tile_get_blend(_t), sprite_get_name(layer_tile_get_sprite(_t)));
        layer_tile_destroy(_t); array_push(_r, layer_tile_exists(_l, _t));
        layer_destroy(_l);
        return _r;
    });
}

function gmt_rooms() {
    gmt_check("room.info", function() {
        var _i = room_get_info(rm_physics), _r = [gmt_fields(_i, ["id"])];
        for (var _k = 1; _k < 4; _k++) array_push(_r, gmt_fields(_i.instances[_k], ["id"]));
        return _r;
    });
    gmt_check("room.info_layers", function() {
        var _i = room_get_info(rm_world, false, false, true, true, true), _r = [];
        for (var _k = 0; _k < array_length(_i.layers); _k++) {
            var _l = _i.layers[_k]; array_push(_r, gmt_fields(_l, ["id"]));
            if (array_length(_l.elements) > 0) array_push(_r, gmt_fields(_l.elements[0], ["id", "inst_id", "tiles"]));
        }
        return _r;
    });
    gmt_check("room.get", function() {
        return [room_exists(rm_draw), room_exists(9999), room_get_name(room), room_get_name(9999), room_next(rm_world) == rm_step, room_previous(rm_world) == rm_gmtest, room_next(rm_net), room_previous(rm_gmtest),
            room_first == rm_gmtest, room_last == rm_save, room_width, room_height, room_persistent, room_speed];
    });
    gmt_check("room.add", function() {
        var _r = room_add(), _out = [room_exists(_r), room_get_name(_r) != ""];
        room_set_width(_r, 200); room_set_height(_r, 100); room_set_persistent(_r, true); room_instance_add(_r, 5, 6, obj_base); room_set_viewport(_r, 1, true, 1, 2, 30, 40); room_set_view_enabled(_r, true);
        var _i = room_get_info(_r); array_push(_out, _i.width, _i.height, _i.persistent, _i.enableViews, array_length(_i.instances), _i.views[1].visible, _i.views[1].wport, room_get_viewport(_r, 1));
        var _d = room_duplicate(_r); array_push(_out, room_exists(_d), room_get_info(_d).width);
        room_instance_clear(_r); array_push(_out, array_length(room_get_info(_r).instances));
        return _out;
    });
}
