// Collisions between sprites of every mask kind, tile maps and shapes. Hits are logged as the
// positions where the answer changes while something moves by (gmt_sweep), or as a map (gmt_area).
function gmt_sweep(_from, _to, _step, _func) {
    var _s = "", _was = undefined;
    for (var _v = _from; _v <= _to; _v += _step) {
        var _hit = _func(_v) ? 1 : 0;
        if (_hit != _was) { _s += (_s == "" ? "" : " ") + string(_v) + ":" + string(_hit); _was = _hit; }
    }
    return _s;
}

function gmt_area(_x1, _y1, _x2, _y2, _step, _func) {
    var _s = "";
    for (var _y = _y1; _y <= _y2; _y += _step) {
        for (var _x = _x1; _x <= _x2; _x += _step) _s += _func(_x, _y) ? "#" : ".";
        _s += "/";
    }
    return _s;
}

// An instance named by its object and x: ids differ from one runner to the next.
function gmt_who(_i) {
    if (is_array(_i)) {
        var _who = [];
        for (var _k = 0; _k < array_length(_i); _k++) array_push(_who, gmt_who(_i[_k]));
        return _who;
    }
    if (_i == noone) return "noone";
    if (!instance_exists(_i)) return "gone";
    return object_get_name(_i.object_index) + "@" + string(_i.x);
}

function gmt_who_list(_list) {
    var _names = [];
    for (var _i = 0; _i < ds_list_size(_list); _i++) array_push(_names, gmt_who(_list[| _i]));
    ds_list_clear(_list);
    return _names;
}

function gmt_put(_x, _y, _obj, _angle = 0, _xs = 1, _ys = 1, _frame = 0) {
    var _i = instance_create_depth(_x, _y, 0, _obj);
    _i.image_angle = _angle; _i.image_xscale = _xs; _i.image_yscale = _ys;
    _i.image_index = _frame; _i.image_speed = 0;
    return _i;
}

function gmt_collisions() {
    // Name, object, angle, x scale, y scale, frame
    global.shapes = [
        ["box", obj_base, 0, 1, 1, 0], ["disc", obj_disc, 0, 1, 1, 0], ["left", obj_frames, 0, 1, 1, 0],
        ["right", obj_frames, 0, 1, 1, 1], ["rot", obj_rot, 0, 1, 1, 0], ["rot30", obj_rot, 30, 1, 1, 0],
        ["ellipse", obj_ellipse, 0, 1, 1, 0], ["diamond", obj_diamond, 0, 1, 1, 0],
        ["box45", obj_child, 45, 1, 1, 0], ["disc_big", obj_disc, 0, 1.5, 0.5, 0],
        ["left_mirror", obj_frames, 0, -2, 1, 0], ["left_turned", obj_frames, 90, 2, 2, 0],
        ["box_flipped", obj_base, 0, -1, -1.5, 0], ["ellipse60", obj_ellipse, 60, 1, 1, 0],
        ["diamond20", obj_diamond, 20, 2, 1, 0], ["rot_wide", obj_rot, 10, 1.5, 3, 0]];
    for (var _i = 0; _i < array_length(global.shapes); _i++) {
        var _s = global.shapes[_i], _n = "collide." + _s[0] + ".";
        global.one = gmt_put(500, 300, _s[1], _s[2], _s[3], _s[4], _s[5]);
        global.half = gmt_put(700.5, 300.25, _s[1], _s[2], _s[3], _s[4], _s[5]);
        gmt_check(_n + "bbox", function() {
            with (global.one) return gmt_nums([bbox_left, bbox_top, bbox_right, bbox_bottom]);
        });
        gmt_check(_n + "bbox_half", function() {
            with (global.half) return gmt_nums([bbox_left, bbox_top, bbox_right, bbox_bottom]);
        });
        gmt_check(_n + "points", function() {
            return gmt_area(476, 276, 524, 324, 2, function(_x, _y) {
                return collision_point(_x, _y, global.one, true, false) != noone; });
        });
        gmt_check(_n + "points_rough", function() {
            return gmt_area(476, 276, 524, 324, 3, function(_x, _y) {
                return collision_point(_x, _y, global.one, false, false) != noone; });
        });
        gmt_check(_n + "position_half", function() {
            return gmt_area(690, 290, 711, 311, 1.5, function(_x, _y) { return position_meeting(_x, _y, global.half); });
        });
        gmt_check(_n + "row", function() {
            return gmt_sweep(470, 530, 0.25, function(_x) {
                return collision_point(_x, 300, global.one, true, false) != noone; });
        });
        gmt_check(_n + "row_half", function() {
            return gmt_sweep(670, 730, 0.25, function(_x) {
                return collision_point(_x, 300.5, global.half, true, false) != noone; });
        });
        gmt_check(_n + "rectangle", function() {
            return [gmt_sweep(460, 540, 0.5, function(_x) {
                        return collision_rectangle(_x, 296, _x + 5, 303, global.one, true, false) != noone; }),
                    gmt_sweep(260, 340, 0.5, function(_y) {
                        return collision_rectangle(495, _y, 503, _y + 4.5, global.one, true, false) != noone; }),
                    gmt_sweep(460, 540, 0.5, function(_x) {
                        return collision_rectangle(_x + 5, 312, _x, 300, global.one, false, false) != noone; })];
        });
        gmt_check(_n + "circle", function() {
            return [gmt_sweep(460, 540, 0.5, function(_x) {
                        return collision_circle(_x, 304, 6, global.one, true, false) != noone; }),
                    gmt_sweep(460, 540, 0.5, function(_x) {
                        return collision_circle(_x, 312, 5, global.one, false, false) != noone; })];
        });
        gmt_check(_n + "ellipse", function() {
            return gmt_sweep(460, 540, 0.5, function(_x) {
                return collision_ellipse(_x - 8, 300, _x + 8, 308, global.one, true, false) != noone; });
        });
        gmt_check(_n + "line", function() {
            return [gmt_sweep(440, 560, 0.5, function(_x) {
                        return collision_line(_x, 270, _x + 20, 330, global.one, true, false) != noone; }),
                    gmt_sweep(260, 340, 0.5, function(_y) {
                        return collision_line(460, _y, 540, _y, global.one, true, false) != noone; }),
                    gmt_sweep(440, 560, 0.5, function(_x) {
                        return collision_line(_x, 270, _x + 20, 330, global.one, false, false) != noone; })];
        });
        // Against each of the other shapes, moving past it.
        for (var _j = 0; _j < array_length(global.shapes); _j++) {
            var _t = global.shapes[_j];
            global.two = gmt_put(0, 0, _t[1], _t[2], _t[3], _t[4], _t[5]);
            gmt_check(_n + "meets_" + _t[0], function() {
                with (global.two) return [
                    gmt_sweep(440, 560, 1, function(_x) { return place_meeting(_x, 302, global.one); }),
                    gmt_sweep(240, 360, 1, function(_y) { return place_meeting(495, _y, global.one); }),
                    gmt_sweep(695, 715, 0.25, function(_x) { return place_meeting(_x, 318, global.half); })];
            });
            instance_destroy(global.two);
        }
        instance_destroy(global.one);
        instance_destroy(global.half);
    }
    gmt_collision_targets();
    gmt_moving();
    gmt_masks();
}

function gmt_collision_targets() {
    global.boxes = [gmt_put(500, 300, obj_base), gmt_put(505, 300, obj_child), gmt_put(510, 304, obj_wall), gmt_put(490, 296, obj_base)];
    global.me = gmt_put(502, 300, obj_base);
    global.found = ds_list_create();
    gmt_check("collide.targets.first", function() {
        with (global.me) return gmt_who([instance_place(x, y, obj_base), instance_place(x, y, obj_child), instance_place(x, y, obj_wall),
            instance_place(x, y, all), instance_place(x, y, [obj_wall, obj_child]), instance_place(x, y, []), instance_place(x + 200, y, all),
            instance_position(505, 305, obj_base), instance_position(505, 305, all), instance_position(505, 305, obj_child),
            collision_point(505, 305, all, false, true), collision_point(505, 305, obj_base, false, true)]);
    });
    gmt_check("collide.targets.lists", function() {
        var _out = [], _l = global.found, _n;
        with (global.me) {
            _n = instance_place_list(x, y, obj_base, _l, true); array_push(_out, _n, gmt_who_list(_l));
            _n = instance_place_list(x, y, obj_base, _l, false); array_push(_out, _n, gmt_who_list(_l));
            _n = instance_place_list(x, y, all, _l, true); array_push(_out, _n, gmt_who_list(_l));
            _n = instance_place_list(x, y, [obj_wall, obj_child], _l, false); array_push(_out, _n, gmt_who_list(_l));
            _n = instance_position_list(505, 305, all, _l, true); array_push(_out, _n, gmt_who_list(_l));
            _n = collision_rectangle_list(495, 295, 520, 320, all, false, true, _l, true); array_push(_out, _n, gmt_who_list(_l));
            _n = collision_rectangle_list(495, 295, 520, 320, all, true, false, _l, false); array_push(_out, _n, gmt_who_list(_l));
            _n = collision_circle_list(500, 300, 12, obj_base, false, false, _l, true); array_push(_out, _n, gmt_who_list(_l));
            _n = collision_ellipse_list(490, 296, 530, 320, all, false, false, _l, true); array_push(_out, _n, gmt_who_list(_l));
            _n = collision_line_list(530, 306, 480, 306, all, false, false, _l, true); array_push(_out, _n, gmt_who_list(_l));
            _n = collision_point_list(506, 306, all, false, false, _l, false); array_push(_out, _n, gmt_who_list(_l));
        }
        return _out;
    });
    gmt_check("collide.targets.list_kept", function() {
        ds_list_add(global.found, "before");
        with (global.me) instance_place_list(x, y, obj_child, global.found, false);
        var _r = [ds_list_size(global.found), global.found[| 0]];
        ds_list_clear(global.found);
        return _r;
    });
    gmt_check("collide.targets.place", function() {
        with (global.me) return [place_free(x, y), place_free(x + 30, y), place_empty(x, y), place_empty(x + 40, y), place_empty(x, y, obj_wall),
            place_meeting(x, y, self), place_meeting(x, y, id), place_meeting(x, y, other), place_meeting(x, y, noone),
            position_empty(505, 305), position_empty(900, 20), position_meeting(505, 305, obj_wall)];
    });
    gmt_check("collide.targets.distances", function() {
        global.far = gmt_put(600, 380, obj_disc);
        with (global.me) return gmt_nums([distance_to_object(global.far), distance_to_object(obj_disc), distance_to_object(obj_base),
            distance_to_object(obj_wall), distance_to_object(obj_mover), distance_to_point(600, 380), distance_to_point(505, 305),
            distance_to_point(502, 290), distance_to_point(520, 300)]);
    });
    gmt_check("collide.targets.nearest", function() {
        with (global.me) return gmt_who([instance_nearest(x, y, obj_base), instance_nearest(x, y, all), instance_nearest(600, 380, all),
            instance_furthest(x, y, all), instance_furthest(600, 380, obj_base), instance_nearest(x, y, obj_mover),
            instance_nearest(507, 300, obj_base), instance_furthest(x, y, obj_mover)]);
    });
    gmt_check("collide.targets.point_in", function() {
        return [point_in_rectangle(10, 10, 10, 10, 20, 20), point_in_rectangle(20, 20, 10, 10, 20, 20), point_in_rectangle(15, 15, 20, 20, 10, 10),
            point_in_circle(13, 14, 10, 10, 5), point_in_circle(13, 14.1, 10, 10, 5), point_in_triangle(5, 5, 0, 0, 10, 0, 0, 10),
            point_in_triangle(6, 6, 0, 0, 10, 0, 0, 10), rectangle_in_rectangle(0, 0, 5, 5, 0, 0, 10, 10), rectangle_in_rectangle(5, 5, 15, 15, 0, 0, 10, 10),
            rectangle_in_rectangle(11, 0, 15, 5, 0, 0, 10, 10), rectangle_in_circle(0, 0, 2, 2, 0, 0, 5), rectangle_in_circle(0, 0, 9, 9, 0, 0, 5),
            rectangle_in_circle(6, 6, 9, 9, 0, 0, 5), rectangle_in_triangle(1, 1, 2, 2, 0, 0, 10, 0, 0, 10), rectangle_in_triangle(1, 1, 9, 9, 0, 0, 10, 0, 0, 10),
            rectangle_in_triangle(20, 1, 29, 9, 0, 0, 10, 0, 0, 10)];
    });
    instance_destroy(global.far);
    // Tile maps as targets.
    global.tiles = layer_tilemap_get_id("Tiles");
    gmt_check("collide.tiles.points", function() {
        return gmt_area(-4, -4, 100, 68, 4, function(_x, _y) { return collision_point(_x, _y, global.tiles, true, false) != noone; });
    });
    gmt_check("collide.tiles.points_fine", function() {
        return gmt_area(30, 0, 84, 34, 1.5, function(_x, _y) { return position_meeting(_x, _y, global.tiles); });
    });
    gmt_check("collide.tiles.meeting", function() {
        with (global.me) return [
            gmt_sweep(-30, 120, 1, function(_x) { return place_meeting(_x, 0, global.tiles); }),
            gmt_sweep(-30, 120, 1, function(_x) { return place_meeting(_x, 21.5, global.tiles); }),
            gmt_sweep(-30, 90, 1, function(_y) { return place_meeting(66, _y, global.tiles); }),
            gmt_sweep(-30, 90, 0.5, function(_y) { return place_meeting(70, _y, [obj_wall, global.tiles]); })];
    });
    gmt_check("collide.tiles.shapes", function() {
        return [gmt_sweep(-30, 120, 1, function(_x) { return collision_rectangle(_x, 2, _x + 6, 9, global.tiles, true, false) != noone; }),
            gmt_sweep(-30, 120, 1, function(_x) { return collision_circle(_x, 24, 5, global.tiles, true, false) != noone; }),
            gmt_sweep(-30, 120, 1, function(_x) { return collision_line(_x, -10, _x + 5, 14, global.tiles, true, false) != noone; }),
            gmt_sweep(-30, 120, 1, function(_x) { return collision_ellipse(_x, 40, _x + 9, 47, global.tiles, false, false) != noone; })];
    });
    gmt_check("collide.tiles.result", function() {
        with (global.me) return [instance_place(0, 16, global.tiles) == global.tiles, typeof(instance_place(0, 16, global.tiles)),
            instance_place_list(0, 16, [global.tiles, all], global.found, false)];
    });
    ds_list_clear(global.found);
    gmt_check("collide.tiles.disc", function() {
        var _d = gmt_put(0, 0, obj_disc), _r;
        with (_d) _r = [gmt_sweep(-30, 120, 1, function(_x) { return place_meeting(_x, 24, global.tiles); }),
                        gmt_sweep(-30, 90, 1, function(_y) { return place_meeting(70, _y, global.tiles); })];
        instance_destroy(_d);
        return _r;
    });
    for (var _i = 0; _i < 4; _i++) instance_destroy(global.boxes[_i]);
    instance_destroy(global.me);
}

// Movement that stops at, avoids or bounces off others.
function gmt_moving() {
    global.walls = [gmt_put(600, 300, obj_wall, 0, 1, 4), gmt_put(500, 380, obj_wall, 0, 8, 1), gmt_put(560, 280, obj_base)];
    global.me = gmt_put(500, 300, obj_child);
    var _back = function() { with (global.me) { x = 500; y = 300; speed = 0; } };
    gmt_check("move.contact", method({ back: _back }, function() {
        var _out = [];
        with (global.me) {
            move_contact_solid(0, 200); array_push(_out, x, y); other.back();
            move_contact_solid(0, 20); array_push(_out, x, y); other.back();
            move_contact_solid(300, 200); array_push(_out, x, y); other.back();
            move_contact_solid(10, -1); array_push(_out, x, y); other.back();
            move_contact_all(0, 200); array_push(_out, x, y); other.back();
            move_contact_all(270, 200); array_push(_out, x, y); other.back();
        }
        return gmt_nums(_out);
    }));
    gmt_check("move.outside", method({ back: _back }, function() {
        var _out = [];
        with (global.me) {
            x = 605; y = 320; move_outside_solid(180, 100); array_push(_out, x, y);
            x = 605; y = 320; move_outside_solid(45, 5); array_push(_out, x, y);
            x = 562; y = 290; move_outside_all(90, -1); array_push(_out, x, y);
            other.back();
        }
        return gmt_nums(_out);
    }));
    gmt_check("move.bounce", method({ back: _back }, function() {
        var _out = [];
        with (global.me) {
            x = 588; y = 320; hspeed = 6; vspeed = 2; move_bounce_solid(false); array_push(_out, x, y, hspeed, vspeed);
            x = 588; y = 320; hspeed = 6; vspeed = 2; move_bounce_solid(true); array_push(_out, x, y, hspeed, vspeed);
            x = 540; y = 368; hspeed = 3; vspeed = 6; move_bounce_solid(true); array_push(_out, x, y, hspeed, vspeed);
            x = 550; y = 290; hspeed = 5; vspeed = 0; move_bounce_all(false); array_push(_out, x, y, hspeed, vspeed);
            x = 550; y = 290; hspeed = 5; vspeed = 1; move_bounce_all(true); array_push(_out, x, y, hspeed, vspeed);
            other.back();
        }
        return gmt_nums(_out);
    }));
    gmt_check("move.snap_wrap", method({ back: _back }, function() {
        var _out = [];
        with (global.me) {
            x = 507; y = 293; move_snap(16, 16); array_push(_out, x, y, place_snapped(16, 16), place_snapped(7, 1));
            x = 504; y = 296; move_snap(16, 16); array_push(_out, x, y);
            x = -20; y = 5; move_wrap(true, true, 8); array_push(_out, x, y);
            x = room_width + 9; y = room_height + 20; move_wrap(true, false, 8); array_push(_out, x, y);
            other.back();
        }
        return gmt_nums(_out);
    }));
    gmt_check("move.collide", method({ back: _back }, function() {
        var _out = [], _hit;
        with (global.me) {
            _hit = move_and_collide(200, 0, obj_wall); array_push(_out, gmt_who(_hit), x, y); other.back();
            _hit = move_and_collide(12, 100, obj_wall); array_push(_out, gmt_who(_hit), x, y); other.back();
            _hit = move_and_collide(30, 5, [obj_wall, obj_base]); array_push(_out, gmt_who(_hit), x, y); other.back();
            _hit = move_and_collide(100, 9, obj_wall, 4, 0, 0, 10, 10); array_push(_out, gmt_who(_hit), x, y); other.back();
            _hit = move_and_collide(3, 3, obj_wall); array_push(_out, gmt_who(_hit), x, y); other.back();
        }
        return _out;
    }));
    gmt_check("move.towards", function() {
        with (global.me) { move_towards_point(600, 400, 5); var _r = gmt_nums([hspeed, vspeed, speed, direction]); speed = 0; return _r; }
    });
    gmt_check("move.motion", function() {
        with (global.me) {
            var _r = [];
            motion_set(30, 4); array_push(_r, hspeed, vspeed);
            motion_add(120, 3); array_push(_r, hspeed, vspeed, speed, direction);
            speed = -2; array_push(_r, hspeed, vspeed, speed, direction);
            hspeed = 0; vspeed = 0; array_push(_r, speed, direction);
            direction = 400; array_push(_r, direction); direction = -90; array_push(_r, direction);
            speed = 0;
            return gmt_nums(_r);
        }
    });
    gmt_check("move.mp_steps", method({ back: _back }, function() {
        var _out = [];
        with (global.me) {
            for (var _i = 0; _i < 6; _i++) { var _done = mp_linear_step(700, 330, 20, false); array_push(_out, _done, x, y); }
            other.back();
            for (var _i = 0; _i < 14; _i++) { var _done = mp_potential_step(700, 330, 16, false); array_push(_out, _done, x, y); }
            other.back();
            for (var _i = 0; _i < 6; _i++) { var _done = mp_potential_step_object(640, 300, 20, obj_base); array_push(_out, _done, x, y); }
            other.back();
            for (var _i = 0; _i < 5; _i++) { var _done = mp_linear_step_object(530, 300, 9, obj_base); array_push(_out, _done, x, y); }
            other.back(); direction = 0;
            mp_potential_settings(10, 5, 2, false);
            for (var _i = 0; _i < 8; _i++) { var _done = mp_potential_step(700, 330, 16, true); array_push(_out, _done, x, y); }
            mp_potential_settings(30, 10, 3, true);
            other.back(); direction = 0;
        }
        return gmt_nums(_out);
    }));
    global.path = path_add();
    var _points = function() {
        var _r = [path_get_number(global.path)];
        for (var _i = 0; _i < path_get_number(global.path); _i++)
            array_push(_r, path_get_point_x(global.path, _i), path_get_point_y(global.path, _i), path_get_point_speed(global.path, _i));
        return gmt_nums(_r);
    };
    gmt_check("move.mp_paths", method({ points: _points }, function() {
        var _out = [], _done;
        with (global.me) {
            _done = mp_linear_path(global.path, 700, 330, 20, false); array_push(_out, _done, other.points());
            _done = mp_linear_path_object(global.path, 540, 330, 20, obj_wall); array_push(_out, _done, other.points());
            _done = mp_potential_path(global.path, 700, 330, 20, 4, false); array_push(_out, _done, other.points());
            _done = mp_potential_path_object(global.path, 540, 330, 20, 4, obj_wall); array_push(_out, _done, other.points());
        }
        return _out;
    }));
    gmt_check("move.mp_grid", method({ points: _points }, function() {
        var _g = mp_grid_create(480, 280, 14, 8, 16, 16), _out = [], _done;
        mp_grid_add_instances(_g, obj_wall, false);
        array_push(_out, gmt_area(0, 0, 13, 7, 1, method({ g: _g }, function(_x, _y) { return mp_grid_get_cell(g, _x, _y) == -1; })));
        _done = mp_grid_path(_g, global.path, 490, 290, 690, 300, true); array_push(_out, _done, points());
        _done = mp_grid_path(_g, global.path, 490, 290, 690, 300, false); array_push(_out, _done, points());
        mp_grid_clear_all(_g);
        mp_grid_add_instances(_g, all, true);
        array_push(_out, gmt_area(0, 0, 13, 7, 1, method({ g: _g }, function(_x, _y) { return mp_grid_get_cell(g, _x, _y) == -1; })));
        mp_grid_clear_all(_g);
        mp_grid_add_rectangle(_g, 500, 300, 530, 330); mp_grid_add_cell(_g, 13, 7); mp_grid_clear_cell(_g, 2, 2);
        array_push(_out, gmt_area(0, 0, 13, 7, 1, method({ g: _g }, function(_x, _y) { return mp_grid_get_cell(g, _x, _y) == -1; })));
        mp_grid_clear_rectangle(_g, 500, 300, 515, 330);
        array_push(_out, gmt_area(0, 0, 13, 7, 1, method({ g: _g }, function(_x, _y) { return mp_grid_get_cell(g, _x, _y) == -1; })));
        mp_grid_destroy(_g);
        return _out;
    }));
    path_delete(global.path);
    for (var _i = 0; _i < 3; _i++) instance_destroy(global.walls[_i]);
    instance_destroy(global.me);
}

// Masks set while the game runs.
function gmt_masks() {
    global.me = gmt_put(500, 300, obj_base);
    var _map = function() {
        return gmt_area(484, 284, 520, 320, 2, function(_x, _y) { return collision_point(_x, _y, global.me, true, false) != noone; });
    };
    gmt_check("mask.mask_index", method({ map: _map }, function() {
        global.me.mask_index = spr_disc;
        var _r = [map(), global.me.bbox_left, global.me.bbox_right];
        global.me.sprite_index = -1;
        array_push(_r, map(), global.me.sprite_width);
        global.me.mask_index = -1;
        array_push(_r, map(), global.me.bbox_left, global.me.bbox_right);
        global.me.sprite_index = spr_box;
        return _r;
    }));
    global.mask_kinds = ["rotated", bboxkind_ellipse, "ellipse", bboxkind_diamond, "diamond", bboxkind_precise, "precise", bboxkind_rectangular, "rectangle"];
    gmt_check("mask.runtime", method({ map: _map }, function() {
        var _copy = sprite_duplicate(spr_disc), _r = [];
        global.me.sprite_index = _copy; global.me.image_angle = 20;
        for (var _k = 1; _k < 9; _k += 2) {
            sprite_collision_mask(_copy, false, bboxmode_automatic, 0, 0, 0, 0, global.mask_kinds[_k], 0);
            array_push(_r, global.mask_kinds[_k + 1], map());
        }
        sprite_collision_mask(_copy, false, bboxmode_manual, 4, 8, 20, 12, bboxkind_rectangular, 0);
        array_push(_r, map(), sprite_get_bbox_left(_copy), sprite_get_bbox_top(_copy), sprite_get_bbox_right(_copy), sprite_get_bbox_bottom(_copy),
                   sprite_get_bbox_mode(_copy));
        sprite_collision_mask(_copy, true, bboxmode_fullimage, 0, 0, 0, 0, bboxkind_precise, 100);
        array_push(_r, map(), sprite_get_bbox_left(_copy), sprite_get_bbox_right(_copy), sprite_get_bbox_mode(_copy));
        sprite_set_bbox_mode(_copy, bboxmode_automatic); array_push(_r, sprite_get_bbox_left(_copy));
        sprite_set_bbox(_copy, 1, 2, 30, 29); array_push(_r, sprite_get_bbox_left(_copy), sprite_get_bbox_bottom(_copy));
        sprite_set_offset(_copy, 0, 0); array_push(_r, map());
        global.me.sprite_index = spr_box; global.me.image_angle = 0;
        sprite_delete(_copy);
        return _r;
    }));
    instance_destroy(global.me);
}
