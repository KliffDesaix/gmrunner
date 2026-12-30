// Types, structs, variables by name, methods and scripts called by reference.
function gmt_point(_x, _y) constructor {
    x = _x;
    y = _y;
    static kind = "point";
}

function gmt_sum() {
    var _s = 0;
    for (var _i = 0; _i < argument_count; _i++) _s += argument[_i];
    return _s;
}

function gmt_values() {
    gmt_check("type.names", function() { return [typeof(1), typeof("a"), typeof([]), typeof({}), typeof(undefined), typeof(true), typeof(int64(1)), typeof(function() {}), typeof(NaN), typeof(1 == 1)]; });
    gmt_check("type.name_of_function", function() { return typeof(gmt_sum); });
    gmt_check("type.name_of_self", function() { return typeof(self); });
    gmt_check("type.name_of_list", function() { return typeof(ds_list_create()); });
    gmt_check("type.name_of_room", function() { return typeof(rm_gmtest); });
    gmt_check("type.name_of_object", function() { return typeof(obj_gmtest); });
    gmt_check("type.name_of_instance", function() { return typeof(id); });
    gmt_check("type.name_of_ptr", function() { return typeof(ptr(gmt_v(1))); });
    gmt_check("type.is_real", function() { return [is_real(1), is_real("1"), is_real(true), is_real(int64(1)), is_real(NaN)]; });
    gmt_check("type.is_numeric_ref", function() { return [is_numeric(spr_box), is_real(spr_box), is_numeric(obj_wall), is_real(id), is_numeric(self)]; });
    gmt_check("type.is_numeric_kinds", function() {
        var _i = instance_create_depth(0, 0, 0, obj_base), _l = ds_list_create(), _s = surface_create(4, 4), _c = camera_create(), _o = _i, _r;
        _r = [is_numeric(id), is_numeric(_i), is_numeric(_i.id), is_numeric(_l), is_numeric(_s), is_numeric(_c), is_numeric(other), is_numeric(noone), is_numeric(all), is_numeric(layer), is_numeric(asset_get_index("obj_wall")), is_numeric(room)];
        with (_i) array_push(_r, is_numeric(self), is_numeric(id), typeof(self), is_struct(self), is_real(self));
        ds_list_destroy(_l); surface_free(_s); camera_destroy(_c); instance_destroy(_i);
        return _r;
    });
    gmt_check("speed.same", function() {
        var _i = instance_create_depth(0, 0, 0, obj_base), _r = [];
        _i.hspeed = 3; _i.vspeed = -4; _i.speed = 5; array_push(_r, _i.direction, _i.hspeed, _i.vspeed);
        _i.direction = _i.direction; array_push(_r, _i.direction, _i.hspeed, _i.vspeed);
        _i.speed = 7; _i.speed = 5; array_push(_r, _i.direction, _i.hspeed, _i.vspeed);
        instance_destroy(_i);
        return gmt_nums(_r);
    });
    gmt_check("type.instance_assets", function() {
        var _i = instance_create_depth(0, 0, 0, obj_base), _all = function(_i) { return [typeof(_i.sprite_index), typeof(_i.mask_index), typeof(_i.object_index), typeof(_i.path_index), typeof(_i.timeline_index), typeof(_i.layer), typeof(_i.id), is_numeric(_i.sprite_index)]; }, _r = [_all(_i)];
        _i.sprite_index = spr_mid; _i.mask_index = spr_box; array_push(_r, _all(_i)); _i.sprite_index = 1; _i.mask_index = -1; array_push(_r, _all(_i));
        instance_destroy(_i);
        return _r;
    });
    gmt_check("type.is_numeric", function() { return [is_numeric(1), is_numeric("1"), is_numeric(true), is_numeric(int64(1)), is_numeric(undefined)]; });
    gmt_check("type.is_bool", function() { return [is_bool(true), is_bool(1), is_bool(1 > 0), is_bool(!0), is_bool(bool(5)), is_bool(true && 1)]; });
    gmt_check("type.is_integers", function() { return [is_int64(int64(1)), is_int64(1), is_int32(1), is_int64(int64(1) + 1), is_int64(1 << 2), is_int64(5 & 3), is_int64(7 div 2)]; });
    gmt_check("type.is_others", function() { return [is_array([]), is_array("a"), is_string("a"), is_string(1), is_undefined(undefined), is_undefined(0), is_struct({}), is_struct([]), is_nan(NaN), is_nan(1), is_infinity(infinity), is_infinity(1)]; });
    gmt_check("type.is_method", function() { return [is_method(function() {}), is_method(gmt_sum), is_method({}), is_callable(gmt_sum), is_callable(function() {}), is_callable("a"), is_callable({})]; });
    gmt_check("type.is_handle_list", function() { return is_handle(ds_list_create()); });
    gmt_check("type.is_handle_others", function() { return [is_handle(rm_gmtest), is_handle(gmt_v(5))]; });
    gmt_check("type.bool_numbers", function() { return [bool(gmt_v(1)), bool(gmt_v(0.4)), bool(gmt_v(0.5)), bool(gmt_v(0.6)), bool(gmt_v(-1))]; });
    gmt_check("type.bool_true", function() { return bool(gmt_v("true")); });
    gmt_check("type.bool_undefined", function() { return bool(gmt_v(undefined)); });
    gmt_check("type.bool_text", function() { return bool("x"); });
    gmt_check("type.truth_numbers", function() { return [gmt_v(0.5) ? "yes" : "no", gmt_v(0.6) ? "yes" : "no", gmt_v(-1) ? "yes" : "no"]; });
    gmt_check("type.truth_undefined", function() { return gmt_v(undefined) ? "yes" : "no"; });
    gmt_check("type.truth_string", function() { return gmt_v("a") ? "yes" : "no"; });
    gmt_check("type.real_of", function() { return [real(true), real(int64(5)), real(2.5)]; });
    gmt_check("type.int64_of_string", function() { return int64(gmt_v("12")); });
    gmt_check("type.int64_of_numbers", function() { return [int64(gmt_v(2.9)), int64(gmt_v(-2.9)), int64(gmt_v(true))]; });
    gmt_check("type.undefined_equals", function() { return [undefined == undefined, undefined == 0, undefined == "", undefined == false]; });
    gmt_check("type.instanceof_structs", function() { return [instanceof(new gmt_point(1, 2)), instanceof({})]; });
    gmt_check("type.instanceof_number", function() { return instanceof(gmt_v(5)); });
    gmt_check("type.is_instanceof", function() { return [is_instanceof(new gmt_point(1, 2), gmt_point), is_instanceof({}, gmt_point)]; });
    gmt_check("struct.get_set", function() { var _s = { a: 1 }; struct_set(_s, "b c", 2); variable_struct_set(_s, "a", 5); return [struct_get(_s, "a"), _s[$ "b c"], variable_struct_get(_s, "none"), struct_names_count(_s)]; });
    gmt_check("struct.exists_remove", function() { var _s = { a: 1, b: 2 }; struct_remove(_s, "a"); struct_remove(_s, "none"); return [struct_exists(_s, "a"), struct_exists(_s, "b"), struct_get_names(_s)]; });
    gmt_check("struct.read_missing", function() { var _s = {}; return _s.none; });
    gmt_check("struct.hash", function() {
        var _h = variable_get_hash("a"), _s = { a: 1 };
        struct_set_from_hash(_s, _h, 7);
        var _r = [struct_get_from_hash(_s, _h), struct_exists_from_hash(_s, _h), _s.a];
        struct_remove_from_hash(_s, _h);
        array_push(_r, struct_names_count(_s));
        return _r;
    });
    gmt_check("struct.foreach", function() {
        global.gmt_text = "";
        struct_foreach({ a: 5 }, function(_n, _v) { global.gmt_text += _n + "=" + string(_v); });
        return global.gmt_text;
    });
    gmt_check("struct.names_of_constructed", function() { var _n = struct_get_names(new gmt_point(1, 2)); array_sort(_n, true); return _n; });
    gmt_check("struct.static_read", function() { var _p = new gmt_point(1, 2); return [_p.kind, struct_exists(_p, "kind"), struct_get(_p, "kind"), static_get(_p).kind, static_get(gmt_point).kind]; });
    gmt_check("struct.static_set", function() { var _s = { a: 1 }; static_set(_s, { extra: 9 }); return [_s.extra, struct_names_count(_s)]; });
    gmt_check("struct.to_string", function() { return [string({ a: "x" }), string({}), string({ a: [1, { b: 2 }] }), string({ toString: function() { return "mine"; } })]; });
    gmt_check("struct.equality", function() { var _a = { a: 1 }, _b = _a; return [_a == _b, _a == { a: 1 }]; });
    gmt_check("clone.deep", function() { var _a = { l: [1, 2] }, _b = variable_clone(_a); _b.l[0] = 9; return [_a.l, _b.l]; });
    gmt_check("clone.shallow", function() { var _a = [[1], [2]], _b = variable_clone(_a, 0); _b[0][0] = 9; _b[1] = 0; return [_a, _b]; });
    gmt_check("clone.constructed", function() { var _b = variable_clone(new gmt_point(3, 4)); return [_b.x, _b.y, instanceof(_b)]; });
    gmt_check("global.by_name", function() { variable_global_set("gmt_dyn", 4); return [variable_global_get("gmt_dyn"), global.gmt_dyn, variable_global_exists("gmt_dyn"), variable_global_exists("gmt_none"), variable_global_get("gmt_none")]; });
    gmt_check("instance.by_name", function() {
        variable_instance_set(id, "gmt_dyn", 4);
        return [variable_instance_get(id, "gmt_dyn"), gmt_dyn, variable_instance_exists(id, "gmt_dyn"), variable_instance_exists(id, "gmt_none"), variable_instance_get(id, "gmt_none"), array_contains(variable_instance_get_names(id), "gmt_dyn")];
    });
    gmt_check("instance.builtin_by_name", function() { variable_instance_set(id, "x", 12); return [variable_instance_get(id, "x"), x, variable_instance_exists(id, "x"), array_contains(variable_instance_get_names(id), "x")]; });
    gmt_check("method.self", function() { var _s = { v: 5 }, _m = method(_s, function() { return v; }); return [_m(), method_get_self(_m) == _s, script_exists(method_get_index(_m))]; });
    gmt_check("method.undefined_self", function() { var _m = method(undefined, function() { return 3; }); return [_m(), method_get_self(_m)]; });
    gmt_check("method.call", function() { return [method_call(gmt_sum, [1, 2, 3]), method_call(gmt_sum, [1, 2, 3], 1), method_call(gmt_sum, [1, 2, 3, 4], 1, 2), method_call(gmt_sum, [1, 2, 3], -1, -2)]; });
    gmt_check("script.execute", function() { return [script_execute(gmt_sum, 1, 2), script_execute_ext(gmt_sum, [1, 2, 3]), script_execute_ext(gmt_sum, [1, 2, 3], 1), script_execute_ext(gmt_sum, [1, 2, 3, 4], 1, 2)]; });
    gmt_check("script.info", function() { return [script_exists(gmt_sum), script_exists(-1), script_get_name(gmt_sum), script_exists(asset_get_index("gmt_sum"))]; });
    gmt_check("weak.alive", function() { var _s = { a: 1 }, _w = weak_ref_create(_s); return [weak_ref_alive(_w), weak_ref_any_alive([_w]), _w.ref.a]; });
    gmt_check("num.integer_math", function() { return [7 div 2, -7 div 2, 7 mod -3, 5.5 mod 2, 1 << 4, 255 >> 4, 5 ^ 1, ~5, 6 | 1]; });
    gmt_check("num.int64_math", function() { return [int64(7) / 2, int64(7) + 0.5, int64(5) * 2, int64(7) div 2]; });
    gmt_check("num.compare_epsilon", function() { return [0.1 + 0.2 == 0.3, 1 == 1.000001, 1 == 1.0001, 2 > 2.000001]; });
    gmt_check("num.nan", function() { return [NaN == NaN, NaN < 1, is_nan(NaN + 1)]; });
}
