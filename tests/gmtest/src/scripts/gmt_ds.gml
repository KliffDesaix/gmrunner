// Data structures: ds_list, ds_map, ds_grid, ds_stack, ds_queue, ds_priority.
function gmt_list() {
    var _l = ds_list_create();
    for (var _i = 0; _i < argument_count; _i++) ds_list_add(_l, argument[_i]);
    return _l;
}

// A list's values as an array, and the list destroyed.
function gmt_list_values(_l) {
    var _a = [];
    for (var _i = 0; _i < ds_list_size(_l); _i++) array_push(_a, _l[| _i]);
    ds_list_destroy(_l);
    return _a;
}

function gmt_lists() {
    gmt_check("list.add_many", function() { return gmt_list_values(gmt_list(1, "two", undefined, true, [3])); });
    gmt_check("list.empty", function() { var _l = gmt_list(); return [ds_list_empty(_l), ds_list_size(_l)]; });
    gmt_check("list.find_value", function() {
        var _l = gmt_list(5, 6);
        return [ds_list_find_value(_l, 1), ds_list_find_value(_l, 2), ds_list_find_value(_l, -1), _l[| 1.7]];
    });
    gmt_check("list.find_index", function() {
        var _l = gmt_list(5, "a", 6, 5, "7", 0.3);
        return [ds_list_find_index(_l, 5), ds_list_find_index(_l, "a"), ds_list_find_index(_l, 7),
                ds_list_find_index(_l, "5"), ds_list_find_index(_l, 0.1 + 0.2), ds_list_find_index(_l, undefined)];
    });
    gmt_check("list.find_index_bool", function() { var _l = gmt_list(0, 1); return ds_list_find_index(_l, true); });
    gmt_check("list.insert", function() {
        var _l = gmt_list(1, 2);
        ds_list_insert(_l, 0, "first");
        ds_list_insert(_l, 3, "last");
        return gmt_list_values(_l);
    });
    gmt_check("list.insert_past_end", function() { var _l = gmt_list(1); ds_list_insert(_l, 4, "x"); return gmt_list_values(_l); });
    gmt_check("list.insert_negative", function() { var _l = gmt_list(1); ds_list_insert(_l, -1, "x"); return gmt_list_values(_l); });
    gmt_check("list.replace", function() { var _l = gmt_list(1, 2); ds_list_replace(_l, 1, "x"); return gmt_list_values(_l); });
    gmt_check("list.replace_past_end", function() { var _l = gmt_list(1); ds_list_replace(_l, 3, "x"); return gmt_list_values(_l); });
    gmt_check("list.set_past_end", function() { var _l = gmt_list(1); ds_list_set(_l, 3, "x"); return gmt_list_values(_l); });
    gmt_check("list.accessor_past_end", function() { var _l = gmt_list(); _l[| 2] = 9; return gmt_list_values(_l); });
    gmt_check("list.delete", function() { var _l = gmt_list(1, 2, 3); ds_list_delete(_l, 1); return gmt_list_values(_l); });
    gmt_check("list.delete_past_end", function() { var _l = gmt_list(1, 2); ds_list_delete(_l, 2); return gmt_list_values(_l); });
    gmt_check("list.delete_negative", function() { var _l = gmt_list(1, 2); ds_list_delete(_l, -1); return gmt_list_values(_l); });
    gmt_check("list.clear", function() { var _l = gmt_list(1, 2); ds_list_clear(_l); return ds_list_size(_l); });
    gmt_check("list.copy", function() {
        var _a = gmt_list(1, 2), _b = gmt_list(7, 8, 9);
        ds_list_copy(_b, _a);
        _a[| 0] = 5;
        return gmt_list_values(_b);
    });
    gmt_check("list.sort_up", function() { var _l = gmt_list(10, 9, 2, 33, -1); ds_list_sort(_l, true); return gmt_list_values(_l); });
    gmt_check("list.sort_down", function() { var _l = gmt_list(10, 9, 2, 33, -1); ds_list_sort(_l, false); return gmt_list_values(_l); });
    gmt_check("list.sort_strings", function() { var _l = gmt_list("b", "B", "a", "10", "9", ""); ds_list_sort(_l, true); return gmt_list_values(_l); });
    gmt_check("list.sort_mixed", function() { var _l = gmt_list("b", 3, "1", 1, "a", 2); ds_list_sort(_l, true); return gmt_list_values(_l); });
    gmt_check("list.shuffle_keeps", function() { var _l = gmt_list(3, 1, 2); ds_list_shuffle(_l); ds_list_sort(_l, true); return gmt_list_values(_l); });
    gmt_check("list.write", function() { return ds_list_write(gmt_list(1, "ab", -2.5)); });
    gmt_check("list.write_empty", function() { return ds_list_write(gmt_list()); });
    gmt_check("list.read_back", function() {
        var _l = gmt_list("old");
        ds_list_read(_l, ds_list_write(gmt_list(1, "é", -2.5, undefined, true, int64(7))));
        return gmt_list_values(_l);
    });
    gmt_check("list.read_garbage", function() { var _l = gmt_list(4); ds_list_read(_l, "zz"); return gmt_list_values(_l); });
    gmt_check("list.nested", function() {
        var _l = gmt_list(gmt_list(), ds_map_create(), 3);
        ds_list_mark_as_list(_l, 0);
        ds_list_mark_as_map(_l, 1);
        return [ds_list_is_list(_l, 0), ds_list_is_map(_l, 0), ds_list_is_map(_l, 1), ds_list_is_list(_l, 2)];
    });
    gmt_check("list.marks_move", function() {
        var _l = gmt_list(1, gmt_list());
        ds_list_mark_as_list(_l, 1);
        ds_list_delete(_l, 0);
        var _r = [ds_list_is_list(_l, 0)];
        ds_list_insert(_l, 0, "x");
        array_push(_r, ds_list_is_list(_l, 0), ds_list_is_list(_l, 1));
        ds_list_replace(_l, 1, 5);
        array_push(_r, ds_list_is_list(_l, 1));
        return _r;
    });
    gmt_check("list.destroy_marked", function() {
        var _inner = gmt_list(1), _l = gmt_list(_inner);
        ds_list_mark_as_list(_l, 0);
        ds_list_destroy(_l);
        return [ds_exists(_l, ds_type_list), ds_exists(_inner, ds_type_list)];
    });
    gmt_check("list.use_destroyed", function() { var _l = gmt_list(1); ds_list_destroy(_l); return ds_list_size(_l); });
    gmt_check("list.missing", function() { return ds_list_size(123456); });
    gmt_check("ds.exists", function() {
        var _l = gmt_list(), _m = ds_map_create();
        var _r = [ds_exists(_l, ds_type_list), ds_exists(_m, ds_type_map), ds_exists(99999, ds_type_grid), ds_exists(-1, ds_type_list)];
        ds_list_destroy(_l);
        ds_map_destroy(_m);
        array_push(_r, ds_exists(_l, ds_type_list), ds_exists(_m, ds_type_map));
        return _r;
    });
    gmt_check("ds.set_precision", function() {
        ds_set_precision(0.5);
        var _r = ds_list_find_index(gmt_list(1, 2), 2.3);
        ds_set_precision(0.0000001);
        return _r;
    });
}

// A map from key, value pairs.
function gmt_map() {
    var _m = ds_map_create();
    for (var _i = 0; _i < argument_count; _i += 2) _m[? argument[_i]] = argument[_i + 1];
    return _m;
}

// A map's keys and values, sorted by key: the order GameMaker lists them in isn't tested.
function gmt_map_values(_m) {
    var _keys = ds_map_keys_to_array(_m), _a = [];
    array_sort(_keys, function(_x, _y) {
        _x = gmt_show(_x);
        _y = gmt_show(_y);
        return _x < _y ? -1 : (_x > _y ? 1 : 0);
    });
    for (var _i = 0; _i < array_length(_keys); _i++) array_push(_a, _keys[_i], ds_map_find_value(_m, _keys[_i]));
    return _a;
}

function gmt_maps() {
    gmt_check("map.values", function() { return gmt_map_values(gmt_map("a", 1, "b", "two", 3, undefined)); });
    gmt_check("map.add_returns", function() { var _m = gmt_map("a", 1); return [ds_map_add(_m, "a", 2), ds_map_add(_m, "b", 3), _m[? "a"], _m[? "b"]]; });
    gmt_check("map.replace", function() { var _m = gmt_map("a", 1); ds_map_replace(_m, "a", 2); ds_map_replace(_m, "new", 3); return gmt_map_values(_m); });
    gmt_check("map.set", function() { var _m = gmt_map("a", 1); ds_map_set(_m, "a", 2); ds_map_set(_m, "new", 3); return gmt_map_values(_m); });
    gmt_check("map.missing_key", function() { var _m = gmt_map("a", 1); return [_m[? "b"], ds_map_find_value(_m, 0)]; });
    gmt_check("map.number_and_string_key", function() { var _m = gmt_map(1, "number", "1", "string"); return [ds_map_size(_m), _m[? 1], _m[? "1"]]; });
    gmt_check("map.key_types", function() { var _m = gmt_map(1, "one"); return [_m[? true], _m[? int64(1)], _m[? 1.0], _m[? 1.2]]; });
    gmt_check("map.exists", function() { var _m = gmt_map("a", undefined); return [ds_map_exists(_m, "a"), ds_map_exists(_m, "A"), ds_map_exists(_m, 0)]; });
    gmt_check("map.delete", function() { var _m = gmt_map("a", 1, "b", 2); ds_map_delete(_m, "a"); ds_map_delete(_m, "none"); return gmt_map_values(_m); });
    gmt_check("map.size_empty_clear", function() {
        var _m = gmt_map("a", 1, "b", 2);
        var _r = [ds_map_size(_m), ds_map_empty(_m)];
        ds_map_clear(_m);
        array_push(_r, ds_map_size(_m), ds_map_empty(_m));
        return _r;
    });
    gmt_check("map.copy", function() {
        var _a = gmt_map("a", 1), _b = gmt_map("old", 9);
        ds_map_copy(_b, _a);
        _a[? "a"] = 5;
        return gmt_map_values(_b);
    });
    gmt_check("map.walk", function() {
        var _m = gmt_map("a", 1, "b", 2, "c", 3), _n = 0, _sum = 0;
        for (var _k = ds_map_find_first(_m); !is_undefined(_k); _k = ds_map_find_next(_m, _k)) { _n++; _sum += _m[? _k]; }
        for (var _k = ds_map_find_last(_m); !is_undefined(_k); _k = ds_map_find_previous(_m, _k)) { _n++; _sum += _m[? _k]; }
        return [_n, _sum, ds_map_find_first(_m) == ds_map_find_last(_m)];
    });
    gmt_check("map.walk_empty", function() { var _m = ds_map_create(); return [ds_map_find_first(_m), ds_map_find_last(_m)]; });
    gmt_check("map.next_of_missing", function() { var _m = gmt_map("a", 1); return [ds_map_find_next(_m, "zz"), ds_map_find_next(_m, "a"), ds_map_find_previous(_m, "a")]; });
    gmt_check("map.values_to_array", function() { var _a = ds_map_values_to_array(gmt_map("a", 3, "b", 1, "c", 2)); array_sort(_a, true); return _a; });
    gmt_check("map.keys_append", function() { var _a = [0]; ds_map_keys_to_array(gmt_map("a", 1), _a); return _a; });
    gmt_check("map.write", function() { return ds_map_write(gmt_map("a", 1)); });
    gmt_check("map.read_back", function() {
        var _m = gmt_map("old", 1);
        ds_map_read(_m, ds_map_write(gmt_map("a", 1, "b", "é", 3, -2.5)));
        return gmt_map_values(_m);
    });
    gmt_check("map.nested", function() {
        var _m = ds_map_create();
        ds_map_add_list(_m, "l", gmt_list(1, "x"));
        ds_map_add_map(_m, "m", gmt_map("k", 2));
        ds_map_add(_m, "n", 3);
        return [ds_map_is_list(_m, "l"), ds_map_is_map(_m, "l"), ds_map_is_map(_m, "m"), ds_map_is_list(_m, "n"), ds_map_is_list(_m, "none")];
    });
    gmt_check("map.nested_json", function() {
        var _m = ds_map_create();
        ds_map_add_list(_m, "l", gmt_list(1, "x", 2.5));
        return json_encode(_m);
    });
    gmt_check("map.replace_nested", function() {
        var _m = gmt_map("a", 1, "b", 2);
        ds_map_replace_list(_m, "a", gmt_list(4));
        ds_map_replace_map(_m, "b", gmt_map("k", 5));
        return [ds_map_is_list(_m, "a"), ds_map_is_map(_m, "b"), ds_list_find_value(_m[? "a"], 0), ds_map_find_value(_m[? "b"], "k")];
    });
    gmt_check("map.destroy_nested", function() {
        var _m = ds_map_create(), _l = gmt_list(1);
        ds_map_add_list(_m, "l", _l);
        ds_map_destroy(_m);
        return [ds_exists(_m, ds_type_map), ds_exists(_l, ds_type_list)];
    });
    gmt_check("map.json_decode", function() {
        var _m = json_decode("{\"a\": 1, \"l\": [1, \"two\", [3]], \"m\": {\"k\": null}, \"t\": true}");
        var _l = _m[? "l"], _k = _m[? "m"];
        return [_m[? "a"], ds_list_size(_l), _l[| 1], ds_list_find_value(_l[| 2], 0), _k[? "k"], ds_map_exists(_k, "k"), _m[? "t"]];
    });
    gmt_check("map.json_decode_array", function() { var _m = json_decode("[1, 2]"); return ds_list_size(_m[? "default"]); });
    gmt_check("map.json_decode_value", function() { var _m = json_decode("5"); return ds_map_find_value(_m, "default"); });
    gmt_check("map.json_decode_invalid", function() { return json_decode("{nope"); });
    gmt_check("map.json_decode_empty", function() { return json_decode(""); });
    gmt_check("map.secure_save", function() {
        ds_map_secure_save(gmt_map("a", 1, "b", "two"), "gmtest_secure.dat");
        var _r = gmt_map_values(ds_map_secure_load("gmtest_secure.dat"));
        file_delete("gmtest_secure.dat");
        return _r;
    });
    gmt_check("map.use_destroyed", function() { var _m = gmt_map("a", 1); ds_map_destroy(_m); return _m[? "a"]; });
}

// A w x h grid holding 1, 2, 3, ... row by row.
function gmt_grid_numbered(_w, _h) {
    var _g = ds_grid_create(_w, _h);
    for (var _y = 0; _y < _h; _y++) for (var _x = 0; _x < _w; _x++) _g[# _x, _y] = _y * _w + _x + 1;
    return _g;
}

// A grid's rows, and the grid destroyed.
function gmt_grid_rows(_g) {
    var _rows = [];
    for (var _y = 0; _y < ds_grid_height(_g); _y++) {
        var _row = [];
        for (var _x = 0; _x < ds_grid_width(_g); _x++) array_push(_row, ds_grid_get(_g, _x, _y));
        array_push(_rows, _row);
    }
    ds_grid_destroy(_g);
    return _rows;
}

function gmt_grids() {
    gmt_check("grid.new", function() { return gmt_grid_rows(ds_grid_create(2, 1)); });
    gmt_check("grid.numbered", function() { return gmt_grid_rows(gmt_grid_numbered(3, 2)); });
    gmt_check("grid.clear", function() { var _g = ds_grid_create(2, 2); ds_grid_clear(_g, "x"); return gmt_grid_rows(_g); });
    gmt_check("grid.get_outside_right", function() { return ds_grid_get(gmt_grid_numbered(2, 2), 2, 0); });
    gmt_check("grid.get_outside_left", function() { return ds_grid_get(gmt_grid_numbered(2, 2), 0, -1); });
    gmt_check("grid.set_outside", function() { var _g = gmt_grid_numbered(2, 2); ds_grid_set(_g, 2, 0, 9); ds_grid_set(_g, -1, 0, 9); return gmt_grid_rows(_g); });
    gmt_check("grid.add", function() { var _g = gmt_grid_numbered(2, 1); ds_grid_add(_g, 0, 0, 5); _g[# 1, 0] = "a"; ds_grid_add(_g, 1, 0, "b"); return gmt_grid_rows(_g); });
    gmt_check("grid.resize_up", function() { var _g = gmt_grid_numbered(2, 2); ds_grid_resize(_g, 3, 3); return gmt_grid_rows(_g); });
    gmt_check("grid.resize_down", function() { var _g = gmt_grid_numbered(3, 3); ds_grid_resize(_g, 2, 1); return gmt_grid_rows(_g); });
    gmt_check("grid.copy", function() { var _a = gmt_grid_numbered(2, 2), _b = ds_grid_create(1, 1); ds_grid_copy(_b, _a); _a[# 0, 0] = 9; return gmt_grid_rows(_b); });
    gmt_check("grid.set_region", function() { var _g = gmt_grid_numbered(3, 3); ds_grid_set_region(_g, 1, 0, 2, 1, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.set_region_swapped", function() { var _g = gmt_grid_numbered(3, 3); ds_grid_set_region(_g, 2, 1, 1, 0, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.set_region_outside", function() { var _g = gmt_grid_numbered(2, 2); ds_grid_set_region(_g, 1, 1, 9, 9, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.add_region", function() { var _g = gmt_grid_numbered(2, 2); ds_grid_add_region(_g, 0, 0, 0, 1, 10); return gmt_grid_rows(_g); });
    gmt_check("grid.multiply_region", function() { var _g = gmt_grid_numbered(2, 2); ds_grid_multiply_region(_g, 0, 1, 1, 1, 10); return gmt_grid_rows(_g); });
    gmt_check("grid.set_disk", function() { var _g = gmt_grid_numbered(5, 5); ds_grid_set_disk(_g, 2, 2, 1.5, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.set_disk_radius_2", function() { var _g = gmt_grid_numbered(5, 5); ds_grid_set_disk(_g, 2, 2, 2, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.add_disk", function() { var _g = gmt_grid_numbered(3, 3); ds_grid_add_disk(_g, 0, 0, 1, 100); return gmt_grid_rows(_g); });
    gmt_check("grid.multiply_disk", function() { var _g = gmt_grid_numbered(3, 3); ds_grid_multiply_disk(_g, 1, 1, 1, 10); return gmt_grid_rows(_g); });
    gmt_check("grid.set_grid_region", function() { var _g = ds_grid_create(4, 3); ds_grid_set_grid_region(_g, gmt_grid_numbered(3, 3), 1, 1, 2, 2, 2, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.set_grid_region_clipped", function() { var _g = ds_grid_create(2, 2); ds_grid_set_grid_region(_g, gmt_grid_numbered(3, 3), 0, 0, 2, 2, 1, 1); return gmt_grid_rows(_g); });
    gmt_check("grid.set_grid_region_self", function() { var _g = gmt_grid_numbered(3, 1); ds_grid_set_grid_region(_g, _g, 0, 0, 1, 0, 1, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.add_grid_region", function() { var _g = gmt_grid_numbered(2, 2); ds_grid_add_grid_region(_g, gmt_grid_numbered(2, 2), 0, 0, 1, 1, 0, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.multiply_grid_region", function() { var _g = gmt_grid_numbered(2, 2); ds_grid_multiply_grid_region(_g, gmt_grid_numbered(2, 2), 0, 0, 1, 1, 0, 0); return gmt_grid_rows(_g); });
    gmt_check("grid.region_stats", function() {
        var _g = gmt_grid_numbered(3, 3);
        return [ds_grid_get_sum(_g, 0, 0, 1, 1), ds_grid_get_min(_g, 1, 1, 2, 2), ds_grid_get_max(_g, 0, 0, 1, 1), ds_grid_get_mean(_g, 0, 0, 2, 2)];
    });
    gmt_check("grid.region_stats_swapped", function() { var _g = gmt_grid_numbered(3, 3); return [ds_grid_get_sum(_g, 1, 1, 0, 0), ds_grid_get_max(_g, 1, 1, 0, 0)]; });
    gmt_check("grid.region_stats_outside", function() { var _g = gmt_grid_numbered(2, 2); return [ds_grid_get_sum(_g, 1, 1, 5, 5), ds_grid_get_mean(_g, 1, 1, 5, 5), ds_grid_get_max(_g, -3, -3, 0, 0)]; });
    gmt_check("grid.region_stats_strings", function() { var _g = ds_grid_create(2, 1); _g[# 0, 0] = "a"; _g[# 1, 0] = "b"; return [ds_grid_get_max(_g, 0, 0, 1, 0), ds_grid_get_min(_g, 0, 0, 1, 0), ds_grid_get_sum(_g, 0, 0, 1, 0)]; });
    gmt_check("grid.disk_stats", function() {
        var _g = gmt_grid_numbered(5, 5);
        return [ds_grid_get_disk_sum(_g, 2, 2, 1), ds_grid_get_disk_min(_g, 2, 2, 1.5), ds_grid_get_disk_max(_g, 2, 2, 1), ds_grid_get_disk_mean(_g, 0, 0, 1)];
    });
    gmt_check("grid.value_find", function() {
        var _g = gmt_grid_numbered(3, 3);
        return [ds_grid_value_exists(_g, 0, 0, 2, 2, 6), ds_grid_value_x(_g, 0, 0, 2, 2, 6), ds_grid_value_y(_g, 0, 0, 2, 2, 6),
                ds_grid_value_exists(_g, 0, 0, 1, 2, 6), ds_grid_value_x(_g, 0, 0, 1, 2, 6), ds_grid_value_y(_g, 0, 0, 1, 2, 6)];
    });
    gmt_check("grid.value_find_order", function() { var _g = ds_grid_create(3, 3); _g[# 2, 0] = 7; _g[# 0, 2] = 7; return [ds_grid_value_x(_g, 0, 0, 2, 2, 7), ds_grid_value_y(_g, 0, 0, 2, 2, 7)]; });
    gmt_check("grid.value_find_types", function() { var _g = ds_grid_create(2, 1); _g[# 0, 0] = "5"; _g[# 1, 0] = "a"; return [ds_grid_value_exists(_g, 0, 0, 1, 0, 5), ds_grid_value_exists(_g, 0, 0, 1, 0, "a"), ds_grid_value_exists(_g, 0, 0, 1, 0, 0)]; });
    gmt_check("grid.value_find_disk", function() {
        var _g = gmt_grid_numbered(5, 5);
        return [ds_grid_value_disk_exists(_g, 2, 2, 1, 14), ds_grid_value_disk_x(_g, 2, 2, 1, 14), ds_grid_value_disk_y(_g, 2, 2, 1, 14), ds_grid_value_disk_exists(_g, 2, 2, 1, 1)];
    });
    gmt_check("grid.sort_up", function() {
        var _g = ds_grid_create(2, 3);
        _g[# 0, 0] = 3; _g[# 1, 0] = "c"; _g[# 0, 1] = 1; _g[# 1, 1] = "a"; _g[# 0, 2] = 2; _g[# 1, 2] = "b";
        ds_grid_sort(_g, 0, true);
        return gmt_grid_rows(_g);
    });
    gmt_check("grid.sort_down", function() { var _g = gmt_grid_numbered(2, 3); ds_grid_sort(_g, 1, false); return gmt_grid_rows(_g); });
    gmt_check("grid.shuffle_keeps", function() { var _g = gmt_grid_numbered(3, 3); ds_grid_shuffle(_g); return ds_grid_get_sum(_g, 0, 0, 2, 2); });
    gmt_check("grid.write", function() { return ds_grid_write(gmt_grid_numbered(2, 1)); });
    gmt_check("grid.read_back", function() {
        var _a = gmt_grid_numbered(2, 2), _b = ds_grid_create(1, 1);
        _a[# 1, 1] = "é";
        ds_grid_read(_b, ds_grid_write(_a));
        return gmt_grid_rows(_b);
    });
    gmt_check("grid.fraction_index", function() { var _g = gmt_grid_numbered(3, 3); return [_g[# 1.9, 0], ds_grid_get(_g, 0, 1.9)]; });
    gmt_check("grid.zero_size", function() { var _g = ds_grid_create(0, 0); return [ds_grid_width(_g), ds_grid_height(_g)]; });
    gmt_check("grid.use_destroyed", function() { var _g = ds_grid_create(1, 1); ds_grid_destroy(_g); return ds_grid_width(_g); });
}

function gmt_queues() {
    gmt_check("stack.order", function() {
        var _s = ds_stack_create();
        ds_stack_push(_s, 1, "b", 3);
        return [ds_stack_size(_s), ds_stack_top(_s), ds_stack_pop(_s), ds_stack_pop(_s), ds_stack_size(_s), ds_stack_empty(_s)];
    });
    gmt_check("stack.empty", function() { var _s = ds_stack_create(); return [ds_stack_pop(_s), ds_stack_top(_s), ds_stack_empty(_s)]; });
    gmt_check("stack.copy_clear", function() {
        var _a = ds_stack_create(), _b = ds_stack_create();
        ds_stack_push(_a, 1, 2);
        ds_stack_copy(_b, _a);
        ds_stack_clear(_a);
        return [ds_stack_size(_a), ds_stack_pop(_b), ds_stack_pop(_b)];
    });
    gmt_check("stack.destroyed", function() { var _s = ds_stack_create(); ds_stack_destroy(_s); return ds_exists(_s, ds_type_stack); });
    gmt_check("queue.order", function() {
        var _q = ds_queue_create();
        ds_queue_enqueue(_q, 1, "b", 3);
        return [ds_queue_size(_q), ds_queue_head(_q), ds_queue_tail(_q), ds_queue_dequeue(_q), ds_queue_dequeue(_q), ds_queue_size(_q), ds_queue_empty(_q)];
    });
    gmt_check("queue.empty", function() { var _q = ds_queue_create(); return [ds_queue_dequeue(_q), ds_queue_head(_q), ds_queue_tail(_q), ds_queue_empty(_q)]; });
    gmt_check("queue.copy_clear", function() {
        var _a = ds_queue_create(), _b = ds_queue_create();
        ds_queue_enqueue(_a, 1, 2);
        ds_queue_copy(_b, _a);
        ds_queue_clear(_a);
        return [ds_queue_size(_a), ds_queue_dequeue(_b), ds_queue_dequeue(_b)];
    });
    gmt_check("queue.destroyed", function() { var _q = ds_queue_create(); ds_queue_destroy(_q); return ds_exists(_q, ds_type_queue); });
    gmt_check("priority.order", function() {
        var _p = ds_priority_create();
        ds_priority_add(_p, "mid", 5);
        ds_priority_add(_p, "low", -1);
        ds_priority_add(_p, "high", 9);
        return [ds_priority_size(_p), ds_priority_find_min(_p), ds_priority_find_max(_p), ds_priority_delete_min(_p), ds_priority_delete_max(_p), ds_priority_size(_p), ds_priority_empty(_p)];
    });
    gmt_check("priority.ties_min", function() {
        var _p = ds_priority_create();
        ds_priority_add(_p, "a", 1); ds_priority_add(_p, "b", 1); ds_priority_add(_p, "c", 1);
        return [ds_priority_delete_min(_p), ds_priority_delete_min(_p), ds_priority_delete_min(_p)];
    });
    gmt_check("priority.ties_max", function() {
        var _p = ds_priority_create();
        ds_priority_add(_p, "a", 1); ds_priority_add(_p, "b", 1); ds_priority_add(_p, "c", 1);
        return [ds_priority_delete_max(_p), ds_priority_delete_max(_p), ds_priority_delete_max(_p)];
    });
    gmt_check("priority.change", function() {
        var _p = ds_priority_create();
        ds_priority_add(_p, "a", 1); ds_priority_add(_p, "b", 2);
        ds_priority_change_priority(_p, "a", 3);
        ds_priority_change_priority(_p, "none", 9);
        return [ds_priority_find_priority(_p, "a"), ds_priority_find_priority(_p, "none"), ds_priority_find_max(_p), ds_priority_size(_p)];
    });
    gmt_check("priority.delete_value", function() {
        var _p = ds_priority_create();
        ds_priority_add(_p, "a", 1); ds_priority_add(_p, "b", 2); ds_priority_add(_p, "a", 3);
        ds_priority_delete_value(_p, "a");
        return [ds_priority_size(_p), ds_priority_find_min(_p), ds_priority_find_max(_p)];
    });
    gmt_check("priority.empty", function() { var _p = ds_priority_create(); return [ds_priority_find_min(_p), ds_priority_delete_max(_p), ds_priority_empty(_p)]; });
    gmt_check("priority.copy_clear", function() {
        var _a = ds_priority_create(), _b = ds_priority_create();
        ds_priority_add(_a, "a", 1); ds_priority_add(_a, "b", 2);
        ds_priority_copy(_b, _a);
        ds_priority_clear(_a);
        return [ds_priority_size(_a), ds_priority_size(_b), ds_priority_find_max(_b)];
    });
    gmt_check("priority.destroyed", function() { var _p = ds_priority_create(); ds_priority_destroy(_p); return ds_exists(_p, ds_type_priority); });
}
