// The test log: each test records what it observed as "name = value". The results of a run on
// GameMaker's own runner are the reference; gmRunner's results are compared line by line.
function gmt_log(_name, _value) {
    if (variable_struct_exists(global.gmt_done, _name)) return;
    var _line = _name + " = " + string(_value);
    show_debug_message(_line);
    // Written straight away: after a crash or an endless loop the last line tells where it was.
    var _f = file_text_open_append("gmtest_results.txt");
    file_text_write_string(_f, _line);
    file_text_writeln(_f);
    file_text_close(_f);
}

// A value written so that types can be told apart: "1" is a string, 1 a number, bool 1 a boolean.
function gmt_show(_v) {
    if (is_array(_v)) {
        var _s = "[";
        for (var _i = 0; _i < array_length(_v); _i++) _s += (_i > 0 ? ", " : "") + gmt_show(_v[_i]);
        return _s + "]";
    }
    if (is_string(_v)) return "\"" + _v + "\"";
    if (is_undefined(_v)) return "undefined";
    if (is_real(_v)) return string(_v);
    return typeof(_v) + " " + string(_v);
}

// Whether this is GameMaker _year or newer.
function gmt_since(_year) { return real(string_copy(GM_runtime_version, 1, 4)) >= _year; }

// Logs what _func returns, or "error" when it stops on one; the tests after it still run. "missing" is
// for what GameMaker 2022 didn't have yet: such a function reads as a variable that isn't there.
function gmt_check(_name, _func) {
    if (variable_struct_exists(global.gmt_done, _name)) return;
    gmt_start(_name);
    var _result, _target = surface_get_target();
    try { _result = gmt_show(_func()); }
    catch (_e) {
        // A surface it was drawing on would stay the target, which stops the game at the end of the event.
        repeat (4) if (surface_get_target() != _target) surface_reset_target();
        var _text = is_struct(_e) ? _e.message : string(_e);
        _result = !gmt_since(2023) && string_pos("not set before reading", _text) > 0 ? "missing" : "error";
        gmt_note(_name, _text);
    }
    gmt_log(_name, _result);
}

// Things to read rather than to compare (how an error is worded) go to a file of their own.
function gmt_note(_name, _text) {
    show_debug_message(_name + ": " + _text);
    var _f = file_text_open_append("gmtest_notes.txt");
    file_text_write_string(_f, _name + ": " + string_replace_all(_text, "\n", " | "));
    file_text_writeln(_f);
    file_text_close(_f);
}
// One value of a test with many, so that an error in it doesn't hide the others.
function gmt_try(_func) {
    try { return gmt_show(_func()); }
    catch (_e) { return "error"; }
}

// The test about to run is kept in a file: when it takes the whole game down, the next run logs
// it as "crash" and goes on with the tests after it (gmt_resume).
function gmt_start(_name) {
    var _f = file_text_open_write("gmtest_started.txt");
    file_text_write_string(_f, GMT_SOURCES); file_text_writeln(_f);
    file_text_write_string(_f, _name);
    file_text_close(_f);
}

function gmt_resume() {
    global.gmt_done = {};
    var _name = "";
    if (file_exists("gmtest_started.txt")) {
        var _f = file_text_open_read("gmtest_started.txt"), _sources = file_text_read_string(_f);
        file_text_readln(_f);
        if (_sources == GMT_SOURCES) _name = file_text_read_string(_f);
        file_text_close(_f);
        file_delete("gmtest_started.txt");
    }
    if (_name == "" || !file_exists("gmtest_results.txt")) {
        if (file_exists("gmtest_results.txt")) file_delete("gmtest_results.txt");
        if (file_exists("gmtest_notes.txt")) file_delete("gmtest_notes.txt");
        return;
    }
    var _f = file_text_open_read("gmtest_results.txt"), _done = {};
    while (!file_text_eof(_f)) {
        var _line = file_text_read_string(_f), _at = string_pos(" = ", _line);
        if (_at > 0) _done[$ string_copy(_line, 1, _at - 1)] = true;
        file_text_readln(_f);
    }
    file_text_close(_f);
    if (!variable_struct_exists(_done, _name)) { gmt_log(_name, "crash"); _done[$ _name] = true; }
    global.gmt_done = _done;
}

function gmt_run_all() {
    gmt_resume();
    gmt_log("runtime", GM_runtime_version);
    gmt_run([["language", gmt_language], ["json", gmt_json], ["json_refs", gmt_json_refs],
             ["assets", gmt_assets], ["audio", gmt_audio],
             ["fonts", gmt_fonts], ["misc", gmt_misc], ["lists", gmt_lists],
             ["maps", gmt_maps], ["grids", gmt_grids], ["queues", gmt_queues],
             ["strings", gmt_strings], ["arrays", gmt_arrays], ["buffers", gmt_buffers],
             ["values", gmt_values], ["maths", gmt_maths], ["dates", gmt_dates],
             ["files", gmt_files], ["paths", gmt_paths]]);
}

// A group that stops on an error logs it, and the others still run.
function gmt_run(_groups) {
    for (var _g = 0; _g < array_length(_groups); _g++) {
        try { _groups[_g][1](); }
        catch (_e) { gmt_log(_groups[_g][0] + ".stopped", is_struct(_e) ? _e.message : _e); }
    }
}

function gmt_in(_list, _v) {
    for (var _i = 0; _i < array_length(_list); _i++) if (_list[_i] == _v) return true;
    return false;
}

// A struct's fields by name, without the ids and pointers that differ from run to run.
function gmt_fields(_s, _skip = []) {
    var _n = variable_struct_get_names(_s), _o = [];
    array_sort(_n, true);
    for (var _k = 0; _k < array_length(_n); _k++) {
        var _v = _s[$ _n[_k]], _t = typeof(_v);
        if (is_struct(_v)) _v = gmt_fields(_v, _skip);
        else if (is_array(_v)) _v = "array " + string(array_length(_v));
        else if (gmt_in(_skip, _n[_k]) || !(is_real(_v) || is_string(_v) || is_bool(_v))) _v = "";
        array_push(_o, _n[_k] + "=" + _t + " " + string(_v));
    }
    return _o;
}

// The last room is done.
function gmt_finish() {
    gmt_log("finished", 1);
    file_delete("gmtest_started.txt");
    show_debug_message("gmtest: results written to " + game_save_id + "gmtest_results.txt");
    game_end();
}
