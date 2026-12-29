// The test log: each test records what it observed as "name = value". The results of a run on
// GameMaker's own runner are the reference; gmRunner's results are compared line by line.
function gmt_log(_name, _value) {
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

// Logs what _func returns, or "error" when it stops on one; the tests after it still run.
function gmt_check(_name, _func) {
    var _result;
    try { _result = gmt_show(_func()); } catch (_e) { _result = "error"; }
    gmt_log(_name, _result);
}

function gmt_run_all() {
    if (file_exists("gmtest_results.txt")) file_delete("gmtest_results.txt");
    gmt_log("runtime", GM_runtime_version);
    // A group that stops on an error logs it, and the others still run.
    var _groups = [["language", gmt_language], ["json", gmt_json], ["assets", gmt_assets],
                   ["fonts", gmt_fonts], ["misc", gmt_misc], ["lists", gmt_lists],
                   ["maps", gmt_maps], ["grids", gmt_grids], ["queues", gmt_queues],
                   ["strings", gmt_strings], ["arrays", gmt_arrays], ["buffers", gmt_buffers],
                   ["values", gmt_values], ["maths", gmt_maths], ["dates", gmt_dates],
                   ["files", gmt_files], ["paths", gmt_paths]];
    for (var _g = 0; _g < array_length(_groups); _g++) {
        try { _groups[_g][1](); }
        catch (_e) { gmt_log(_groups[_g][0] + ".stopped", is_struct(_e) ? _e.message : _e); }
    }
    gmt_log("finished", 1);
    show_debug_message("gmtest: results written to " + game_save_id + "gmtest_results.txt");
}
