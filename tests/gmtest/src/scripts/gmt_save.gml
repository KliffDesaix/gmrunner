// game_save and game_load (obj_run_save): which events run, and what comes back.
function gmt_saved_thing(_v) constructor {
    static made = 0;
    made++;
    value = _v;
    twice = function() { return value * 2; };
}
function gmt_save_event(_name) {
    if (file_exists("gmt_loading.txt")) gmt_log("save.event." + _name, instance_number(obj_saved));
}
// Everything a save should bring back, as text. Functions kept in variables are only looked at:
// calling one after game_load takes GameMaker down.
function gmt_save_state(_i) {
    global.gmt_save_thing = _i;
    return [
        gmt_try(function() { var _t = global.gmt_save_thing; return [_t.x, _t.number, _t.text]; }),
        gmt_try(function() { return global.gmt_save_thing.list; }),
        gmt_try(function() { var _t = global.gmt_save_thing; return _t.same == _t.list; }),
        gmt_try(function() { return global.gmt_save_thing.data.a; }),
        gmt_try(function() { var _t = global.gmt_save_thing; return [_t.data.inner.b == _t.list, _t.data.back == _t.data]; }),
        gmt_try(function() { return global.gmt_save_thing.made.value; }),
        gmt_try(function() { return instanceof(global.gmt_save_thing.made); }),
        gmt_try(function() { return gmt_since(2023) ? gmt_saved_thing.made : 0; }),
        gmt_try(function() { var _t = global.gmt_save_thing; return [typeof(_t.call), typeof(_t.free), typeof(_t.maths), typeof(_t.made.twice)]; }),
        gmt_try(function() { return weak_ref_alive(global.gmt_save_thing.weak); }),
        gmt_try(function() { var _t = global.gmt_save_thing; return [_t.alarm[1] > 0, _t.image_angle, _t.image_blend, _t.direction]; }),
        gmt_try(function() { var _t = global.gmt_save_thing; return _t.kept.id == _t.id; }),
        gmt_try(function() { return [instance_number(obj_saved), layer_exists("late"), layer_get_visible("Instances"), room == rm_save]; }),
    ];
}
function gmt_save_change() {
    global.gmt_saved = "after"; global.gmt_late = 1;
    with (thing) { x = 9; number = 0; list[0] = "changed"; array_push(list, 1); data.a = 2; made.value = 0; image_angle = 0; alarm[1] = -1; }
    if (gmt_since(2023)) gmt_saved_thing.made = 50;
    instance_destroy(thing); instance_create_layer(1, 1, "Instances", obj_saved); instance_create_layer(2, 1, "Instances", obj_saved);
    layer_create(-50, "late"); layer_set_visible("Instances", false);
    ds_list_add(global.gmt_save_list, "added");
}
function gmt_save_mark() { var _f = file_text_open_write("gmt_loading.txt"); file_text_write_string(_f, "1"); file_text_close(_f); }
function gmt_save_after(_name) {
    file_delete("gmt_loading.txt");
    gmt_check(_name + ".globals", function() { return [global.gmt_saved, global.gmt_late, steps, after_save]; });
    gmt_check(_name + ".list", function() { return [ds_exists(global.gmt_save_list, ds_type_list), ds_list_size(global.gmt_save_list)]; });
    gmt_check(_name + ".random", function() { return [random_get_seed(), irandom(1000000)]; });
    gmt_check(_name + ".state", function() { return gmt_save_state(thing); });
}
