steps++;
if (steps <= 12 || steps % 10 == 0) {
    var _s = [];
    for (var _i = 0; _i < array_length(watched); _i++) {
        var _w = watched[_i];
        if (!instance_exists(_w)) { array_push(_s, names[_i] + ": gone"); continue; }
        array_push(_s, names[_i] + ": " + gmt_nums([_w.x, _w.y, _w.hspeed, _w.vspeed, _w.speed, _w.direction, _w.image_index, _w.path_position, _w.xprevious]));
    }
    gmt_log("step.at_" + string(steps), _s);
}
if (steps == 70) {
    gmt_log("step.events", global.events);
    gmt_log("step.source", gmt_show([time_source_get_state(time), time_source_get_reps_completed(time), time_source_get_reps_remaining(time), time_source_get_period(time)]));
    path_delete(path);
    room_goto_next();
}
