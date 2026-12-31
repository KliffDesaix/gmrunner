// json_parse and json_stringify edge cases.

// A struct's field names, sorted.
function gmt_names(_struct) {
    var _n = variable_struct_get_names(_struct);
    array_sort(_n, true);
    return string(_n);
}

function gmt_json() {
    // Fields are listed in GameMaker's hash order, which shifts as the game's code changes, so
    // tests that print a struct give it one field or sort its names.
    var _s = json_parse("{\"b\": [1, 2, 3,], }");
    gmt_log("json.trailing_commas", json_stringify(_s));
    gmt_log("json.number", json_stringify({ n: 0.1 + 0.2 }));
    gmt_log("json.int", json_stringify({ n: 3 }));
    gmt_log("json.bool", json_stringify([true, false]));
    gmt_log("json.nested", json_stringify(json_parse("{\"x\":{\"y\":[{\"z\":null}]}}")));
    gmt_log("json.unicode", json_stringify({ s: "é✓" }));
    gmt_log("json.int64", json_stringify({ n: int64(5) }));
    gmt_log("json.undefined", json_stringify({ u: undefined }));
    var _r = { a: 1, b: 2, c: 3 };
    variable_struct_remove(_r, "b");
    gmt_log("json.removed", gmt_names(_r));
    _r.b = 4;
    gmt_log("json.readded", gmt_names(_r));
    var _m = ds_map_create();
    _m[? "n"] = 2;
    gmt_log("json.encode", json_encode(_m));
    ds_map_destroy(_m);
    var _o = { zeta: 1, alpha: 2, mid: 3 };
    gmt_log("struct.names", gmt_names(_o));
    gmt_log("struct.string", string({ zeta: 1 }));
    var _u = { a: undefined, b: 1 };
    gmt_log("struct.undefined_count", variable_struct_names_count(_u));
    gmt_log("struct.undefined_exists", variable_struct_exists(_u, "a"));
    try { json_parse("{oops"); gmt_log("json.invalid", "no error"); }
    catch (_e) { gmt_log("json.invalid", "error"); }
}

// What json_parse makes of one string.
function gmt_json_read(_text) {
    var _v = array_get(json_parse("[\"" + _text + "\"]"), 0);
    return [typeof(_v), string(_v)];
}

// Assets and other references in JSON, which later versions write as "@ref type(name)", and the
// numbers that JSON has no way to write.
function gmt_json_refs() {
    gmt_check("json.ref.write.object", function() { return json_stringify([obj_base]); });
    gmt_check("json.ref.write.sprite", function() { return json_stringify({ v: spr_box }); });
    gmt_check("json.ref.write.sound", function() { return json_stringify([snd_mixed]); });
    gmt_check("json.ref.write.room", function() { return json_stringify([rm_gmtest]); });
    gmt_check("json.ref.write.tileset", function() { return json_stringify([ts_tiles]); });
    gmt_check("json.ref.write.script", function() { return json_stringify([gmt_core]); });
    gmt_check("json.ref.write.function", function() { return json_stringify([gmt_names]); });
    gmt_check("json.ref.write.function_field", function() { return json_stringify({ v: gmt_names }); });
    gmt_check("json.ref.write.method", function() { return json_stringify([method({}, function() {})]); });
    gmt_check("json.ref.write.missing", function() { return json_stringify([asset_get_index("nothing")]); });
    gmt_check("json.ref.write.pretty", function() { return string_replace_all(script_execute(json_stringify, [spr_box], true), "\n", "|"); });
    // Their numbers differ from run to run.
    gmt_check("json.ref.write.instance", function() { var _i = instance_find(obj_gmtest, 0).id; return string_replace(json_stringify([_i]), string(real(_i)), "#"); });
    gmt_check("json.ref.write.ds_map", function() { var _m = ds_map_create(), _s = string_replace(json_stringify([_m]), string(real(_m)), "#"); ds_map_destroy(_m); return _s; });
    gmt_check("json.ref.write.encode_map", function() { var _m = ds_map_create(); _m[? "v"] = spr_box; var _s = json_encode(_m); ds_map_destroy(_m); return _s; });
    gmt_check("json.ref.write.encode_list", function() { var _m = ds_map_create(), _l = ds_list_create(); ds_list_add(_l, spr_box, obj_base); ds_map_add_list(_m, "v", _l); var _s = json_encode(_m); ds_map_destroy(_m); return _s; });

    gmt_check("json.ref.read.object", function() { return gmt_json_read("@ref object(obj_base)"); });
    gmt_check("json.ref.read.sprite", function() { return gmt_json_read("@ref sprite(spr_box)"); });
    gmt_check("json.ref.read.sound", function() { return gmt_json_read("@ref sound(snd_mixed)"); });
    gmt_check("json.ref.read.room", function() { return gmt_json_read("@ref room(rm_gmtest)"); });
    gmt_check("json.ref.read.tileset", function() { return gmt_json_read("@ref tileset(ts_tiles)"); });
    gmt_check("json.ref.read.function", function() { return gmt_json_read("@ref script(gmt_names)"); });
    gmt_check("json.ref.read.builtin", function() { return gmt_json_read("@ref script(ds_map_create)"); });
    gmt_check("json.ref.read.number", function() { return gmt_json_read("@ref sound(1)"); });
    gmt_check("json.ref.read.missing", function() { return gmt_json_read("@ref sound(nothing)"); });
    gmt_check("json.ref.read.wrong_type", function() { return gmt_json_read("@ref sound(spr_box)"); });
    gmt_check("json.ref.read.unknown_type", function() { return gmt_json_read("@ref nothing(spr_box)"); });
    gmt_check("json.ref.read.ds_map", function() { return gmt_json_read("@ref ds_map(12345)"); });
    gmt_check("json.ref.read.no_at", function() { return gmt_json_read("ref sprite(spr_box)"); });
    gmt_check("json.ref.read.unfinished", function() { return gmt_json_read("@ref sprite(spr_box"); });
    gmt_check("json.ref.read.decode", function() { var _m = json_decode("{\"v\": \"@ref sprite(spr_box)\"}"), _v = _m[? "v"]; ds_map_destroy(_m); return [typeof(_v), string(_v)]; });

    gmt_check("json.ref.round.sprite", function() { var _v = array_get(json_parse(json_stringify([spr_box])), 0); return [typeof(_v), _v == spr_box]; });
    gmt_check("json.ref.round.function", function() { var _v = array_get(json_parse(json_stringify([gmt_names])), 0); return [typeof(_v), is_callable(_v)]; });

    gmt_check("json.special.write", function() { return json_stringify([NaN, infinity, -infinity]); });
    gmt_check("json.special.write_encode", function() { var _m = ds_map_create(); _m[? "v"] = infinity; var _s = json_encode(_m); ds_map_destroy(_m); return _s; });
    gmt_check("json.special.write_int64", function() { return json_stringify([int64(-5), 0x7fffffff, 0x80000000, 0x20000000000000, 0x7fffffffffffffff]); });
    gmt_check("json.special.nan", function() { return gmt_json_read("@@nan$$"); });
    gmt_check("json.special.infinity", function() { return [gmt_json_read("@@infinity$$"), gmt_json_read("@@-infinity$$")]; });
    gmt_check("json.special.int64", function() { return [gmt_json_read("@i64@5$i64$"), gmt_json_read("@i64@7fffffffffffffff$i64$")]; });
}
