// Paths made in code: length, positions along them, smoothing, and the functions that change them.
function gmt_path(_closed) {
    var _p = path_add();
    path_set_closed(_p, _closed);
    path_add_point(_p, 0, 0, 100);
    path_add_point(_p, 100, 0, 50);
    path_add_point(_p, 100, 50, 100);
    return _p;
}

// A path's points: "0,0,100 100,0,50".
function gmt_path_points(_p) {
    var _s = "";
    for (var _i = 0; _i < path_get_number(_p); _i++)
        _s += (_i > 0 ? " " : "") + string_join(",", path_get_point_x(_p, _i), path_get_point_y(_p, _i), path_get_point_speed(_p, _i));
    return _s;
}

function gmt_path_walk(_p) {
    var _a = [path_get_length(_p)];
    for (var _t = 0; _t <= 1; _t += 0.25) array_push(_a, path_get_x(_p, _t), path_get_y(_p, _t));
    return gmt_nums(_a);
}

function gmt_paths() {
    gmt_check("path.new", function() { var _p = path_add(); return [path_exists(_p), path_get_number(_p), path_get_length(_p), path_get_kind(_p), path_get_closed(_p), path_get_precision(_p)]; });
    gmt_check("path.open", function() { return gmt_path_walk(gmt_path(false)); });
    gmt_check("path.closed", function() { return gmt_path_walk(gmt_path(true)); });
    gmt_check("path.smooth_open", function() { var _p = gmt_path(false); path_set_kind(_p, 1); return gmt_path_walk(_p); });
    gmt_check("path.smooth_closed", function() { var _p = gmt_path(true); path_set_kind(_p, 1); return gmt_path_walk(_p); });
    gmt_check("path.smooth_precision", function() { var _p = gmt_path(false); path_set_kind(_p, 1); path_set_precision(_p, 1); return gmt_path_walk(_p); });
    gmt_check("path.speed", function() { var _p = gmt_path(false); return gmt_nums([path_get_speed(_p, 0), path_get_speed(_p, 0.5), path_get_speed(_p, 1)]); });
    gmt_check("path.outside", function() { var _p = gmt_path(false); return gmt_nums([path_get_x(_p, -1), path_get_x(_p, 2), path_get_y(_p, 2)]); });
    gmt_check("path.edit_points", function() {
        var _p = gmt_path(false);
        path_insert_point(_p, 1, 5, 6, 7);
        path_change_point(_p, 0, 1, 2, 3);
        path_delete_point(_p, 3);
        return gmt_path_points(_p);
    });
    gmt_check("path.point_outside", function() { var _p = gmt_path(false); return [path_get_point_x(_p, 9), path_get_point_x(_p, -1), path_get_point_speed(_p, 9)]; });
    gmt_check("path.reverse", function() { var _p = gmt_path(false); path_reverse(_p); return gmt_path_points(_p); });
    gmt_check("path.mirror", function() { var _p = gmt_path(false); path_mirror(_p); return gmt_path_points(_p); });
    gmt_check("path.flip", function() { var _p = gmt_path(false); path_flip(_p); return gmt_path_points(_p); });
    gmt_check("path.rotate", function() { var _p = gmt_path(false); path_rotate(_p, 90); return gmt_path_points(_p); });
    gmt_check("path.rescale", function() { var _p = gmt_path(false); path_rescale(_p, 2, 0.5); return gmt_path_points(_p); });
    gmt_check("path.shift", function() { var _p = gmt_path(false); path_shift(_p, 3, -4); return gmt_path_points(_p); });
    gmt_check("path.append", function() { var _p = gmt_path(false); path_append(_p, gmt_path(false)); return path_get_number(_p); });
    gmt_check("path.copies", function() { var _p = gmt_path(false), _q = path_duplicate(_p), _r = path_add(); path_assign(_r, _p); path_clear_points(_p); return [path_get_number(_p), gmt_path_points(_q), gmt_path_points(_r)]; });
    gmt_check("path.deleted", function() { var _p = gmt_path(false); path_delete(_p); return path_exists(_p); });
}
