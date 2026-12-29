// Movers with fixed starts, watched for 70 steps: what they log goes into global.events.
global.events = [];
steps = 0;
names = []; watched = [];
watch = function(_name, _i) { array_push(names, _name); array_push(watched, _i); _i.tag = _name; return _i; };
var _i;
gmt_put(300, 100, obj_wall, 0, 1, 2); gmt_put(300, 200, obj_wall, 0, 1, 2); gmt_put(0, 300, obj_wall, 0, 60, 1);
_i = watch("solid", instance_create_depth(250, 110, 0, obj_mover)); _i.hspeed = 7; _i.vspeed = 0.5;
_i = watch("child", instance_create_depth(250, 210, 0, obj_mover_child)); _i.hspeed = 4;
_i = watch("fall", instance_create_depth(400, 200, 0, obj_mover)); _i.gravity = 0.4; _i.hspeed = 1;
_i = watch("friction", instance_create_depth(500, 200, 0, obj_mover)); _i.speed = 5; _i.direction = 30; _i.friction = 0.3;
_i = watch("gravity_dir", instance_create_depth(600, 200, 0, obj_mover)); _i.speed = 3; _i.direction = 100; _i.gravity = 0.25; _i.gravity_direction = 180; _i.friction = 0.1;
_i = watch("overlap", instance_create_depth(700, 200, 0, obj_mover)); gmt_put(720, 200, obj_disc); _i.hspeed = 3;
_i = watch("animated", instance_create_depth(100, 450, 0, obj_frames)); _i.image_speed = 0.35;
path = path_add(); path_add_point(path, 100, 400, 100); path_add_point(path, 200, 400, 50); path_add_point(path, 200, 460, 100); path_set_closed(path, false);
_i = watch("path", instance_create_depth(50, 50, 0, obj_mover)); with (_i) path_start(other.path, 6, path_action_stop, false);
_i = watch("path_rel", instance_create_depth(800, 50, 0, obj_mover)); with (_i) { path_start(other.path, 9, path_action_reverse, true); path_scale = 0.5; path_orientation = 45; }
_i = watch("outside", instance_create_depth(950, 500, 0, obj_mover)); _i.hspeed = 6;
_i = watch("alarmed", instance_create_depth(20, 500, 0, obj_mover)); _i.alarm[0] = 3; _i.alarm[1] = 1;
_i = watch("destroyed", instance_create_depth(40, 500, 0, obj_mover)); _i.alarm[2] = 5;
time = time_source_create(time_source_game, 4, time_source_units_frames, function(_a) { array_push(global.events, "source " + string(steps) + " " + _a); }, ["x"], 3);
time_source_start(time);
call_later(7, time_source_units_frames, function() { array_push(global.events, "later " + string(steps)); });
