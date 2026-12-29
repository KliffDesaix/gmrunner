// Physics: bodies made by the room and by code, joints, forces and particles in rm_physics.
function gmt_physics_state(_i) {
    with (_i) return gmt_nums([x, y, image_angle, phy_linear_velocity_x, phy_linear_velocity_y, phy_angular_velocity]);
}

// A body with one fixture, given as [shape, numbers...].
function gmt_body(_x, _y, _shape, _density = 1, _ox = 0, _oy = 0) {
    var _i = instance_create_depth(_x, _y, 0, obj_phy_bare), _f = physics_fixture_create();
    switch (_shape[0]) {
        case "circle": physics_fixture_set_circle_shape(_f, _shape[1]); break;
        case "box": physics_fixture_set_box_shape(_f, _shape[1], _shape[2]); break;
        case "edge": physics_fixture_set_edge_shape(_f, _shape[1], _shape[2], _shape[3], _shape[4]); break;
        case "polygon": physics_fixture_set_polygon_shape(_f); break;
        case "chain": physics_fixture_set_chain_shape(_f, _shape[1]); break;
    }
    if (_shape[0] == "polygon" || _shape[0] == "chain")
        for (var _k = _shape[0] == "chain" ? 2 : 1; _k < array_length(_shape); _k += 2) physics_fixture_add_point(_f, _shape[_k], _shape[_k + 1]);
    physics_fixture_set_density(_f, _density); physics_fixture_set_friction(_f, 0.3); physics_fixture_set_restitution(_f, 0.2);
    if (_ox == 0 && _oy == 0) _i.fixture = physics_fixture_bind(_f, _i); else _i.fixture = physics_fixture_bind_ext(_f, _i, _ox, _oy);
    physics_fixture_delete(_f);
    return _i;
}

function gmt_physics_room() {
    gmt_check("phys.room_body", function() {
        var _out = [];
        with (obj_phy_ball) array_push(_out, phy_active, phy_dynamic, phy_kinematic, phy_bullet, phy_sleeping, phy_fixed_rotation, gmt_nums([phy_mass, phy_inertia, phy_com_x, phy_com_y, phy_position_x, phy_position_y, phy_rotation,
            phy_linear_damping, phy_angular_damping, phy_speed, phy_speed_x, phy_speed_y, phy_position_xprevious, phy_linear_velocity_x, x, y]));
        with (obj_phy_crate) array_push(_out, gmt_nums([phy_mass, phy_inertia, phy_com_x, phy_com_y, phy_position_x, phy_position_y, phy_rotation, image_angle, bbox_left, bbox_top, bbox_right, bbox_bottom]));
        with (obj_phy_floor) array_push(_out, phy_active, phy_dynamic, phy_kinematic, gmt_nums([phy_mass, phy_inertia, phy_com_x, phy_com_y]));
        with (obj_phy_slider) array_push(_out, phy_active, phy_dynamic, phy_kinematic, gmt_nums([phy_mass, phy_inertia, phy_com_x, phy_com_y]));
        return _out;
    });
    gmt_check("phys.bodies", function() {
        var _shapes = [["circle", 10], ["box", 12, 6], ["edge", -10, 0, 10, 5], ["polygon", -8, -8, 8, -8, 0, 10], ["chain", false, -10, 0, 0, 5, 10, 0]], _out = [];
        for (var _k = 0; _k < 5; _k++) {
            var _i = gmt_body(100 + _k * 50, 50, _shapes[_k], _k == 2 || _k == 4 ? 0 : 2);
            with (_i) array_push(_out, gmt_nums([phy_mass, phy_inertia, phy_com_x, phy_com_y, phy_position_x, phy_position_y]), phy_dynamic);
            instance_destroy(_i);
        }
        var _i = gmt_body(100, 50, ["box", 12, 6], 2, 5, -3);
        with (_i) array_push(_out, gmt_nums([phy_mass, phy_inertia, phy_com_x, phy_com_y, phy_position_x, phy_position_y]), phy_dynamic, typeof(fixture));
        instance_destroy(_i);
        return _out;
    });
    gmt_check("phys.no_body", function() {
        var _i = instance_create_depth(10, 10, 0, obj_phy_bare), _r;
        with (_i) _r = [x, phy_active];
        instance_destroy(_i);
        return _r;
    });
    gmt_check("phys.set", function() {
        var _i = gmt_body(100, 50, ["box", 12, 6]), _r = [];
        with (_i) {
            phy_position_x = 120; phy_position_y = 70; phy_rotation = 45; array_push(_r, gmt_nums([x, y, image_angle, phy_position_x, phy_com_x]));
            x = 130; image_angle = 10; array_push(_r, gmt_nums([x, phy_position_x, phy_rotation, image_angle]));
            phy_linear_velocity_x = 30; phy_linear_velocity_y = -20; phy_angular_velocity = 90; array_push(_r, gmt_nums([phy_linear_velocity_x, phy_linear_velocity_y, phy_angular_velocity, phy_speed_x, phy_speed_y, phy_speed]));
            phy_speed_x = 2; array_push(_r, gmt_nums([phy_linear_velocity_x, phy_speed_x, phy_speed]));
            phy_bullet = true; phy_fixed_rotation = true; phy_linear_damping = 0.5; phy_angular_damping = 0.25; array_push(_r, phy_bullet, phy_fixed_rotation, phy_linear_damping, phy_angular_damping);
            phy_active = false; array_push(_r, phy_active); phy_active = true;
        }
        instance_destroy(_i);
        return _r;
    });
    gmt_check("phys.fixture_values", function() {
        var _i = gmt_body(100, 50, ["box", 12, 6]), _r = [];
        with (_i) {
            array_push(_r, gmt_nums([physics_get_density(fixture), physics_get_friction(fixture), physics_get_restitution(fixture)]));
            physics_set_density(fixture, 3); physics_set_friction(fixture, 0.9); physics_set_restitution(fixture, 0.7);
            array_push(_r, gmt_nums([physics_get_density(fixture), physics_get_friction(fixture), physics_get_restitution(fixture), phy_mass]));
            physics_mass_properties(5, 1, 2, 7); array_push(_r, gmt_nums([phy_mass, phy_inertia, phy_com_x, phy_com_y]));
            physics_remove_fixture(id, fixture); array_push(_r, gmt_nums([phy_mass]));
        }
        instance_destroy(_i);
        return _r;
    });
    gmt_check("phys.impulses", function() {
        var _i = gmt_body(100, 50, ["box", 12, 6]), _r = [], _now = method({ i: _i }, function() { var _s = gmt_nums([i.phy_linear_velocity_x, i.phy_linear_velocity_y, i.phy_angular_velocity]); with (i) { phy_linear_velocity_x = 0; phy_linear_velocity_y = 0; phy_angular_velocity = 0; } return _s; });
        with (_i) {
            physics_apply_impulse(x, y, 3, 4); array_push(_r, _now());
            physics_apply_impulse(x + 5, y - 2, 3, 4); array_push(_r, _now());
            phy_rotation = 90; physics_apply_local_impulse(5, -2, 3, 4); array_push(_r, _now());
            physics_apply_angular_impulse(10); array_push(_r, _now());
        }
        instance_destroy(_i);
        return _r;
    });
    gmt_check("phys.overlap", function() {
        var _i = gmt_body(200, 100, ["box", 12, 6]), _r;
        with (_i) _r = [gmt_sweep(260, 320, 0.5, function(_x) { return physics_test_overlap(_x, 392, 0, obj_phy_crate); }), gmt_sweep(260, 320, 0.5, function(_x) { return physics_test_overlap(_x, 392, 45, obj_phy_crate); }), physics_test_overlap(200, 395, 0, all), physics_test_overlap(200, 95, 0, obj_phy_floor)];
        instance_destroy(_i);
        return _r;
    });
    gmt_check("phys.raycast", function() {
        var _h = physics_raycast(308, 100, 308, 500, all), _r = [is_array(_h) ? array_length(_h) : _h], _all = physics_raycast(308, 100, 308, 500, [obj_phy_crate, obj_phy_floor], true);
        if (is_array(_h)) { var _n = struct_get_names(_h[0]); array_sort(_n, true); array_push(_r, _n, gmt_who(_h[0].instance), gmt_nums([_h[0].hitpointX, _h[0].hitpointY, _h[0].normalX, _h[0].normalY, _h[0].fraction])); }
        if (is_array(_all)) for (var _i = 0; _i < array_length(_all); _i++) array_push(_r, gmt_who(_all[_i].instance), gmt_nums([_all[_i].fraction]));
        array_push(_r, is_array(physics_raycast(10, 10, 20, 10, all)));
        return _r;
    });
}

// Bodies and joints that the steps of obj_run_physics watch.
function gmt_physics_setup() {
    var _w = {}, _add = method(_w, function(_name, _i) { self[$ _name] = _i; return _i; });
    _add("ball", instance_find(obj_phy_ball, 0)); _add("crate", instance_find(obj_phy_crate, 0)); _add("resting", instance_find(obj_phy_crate, 1)); _add("slider", instance_find(obj_phy_slider, 0));
    _w.slider.phy_speed_x = 1; _w.slider.phy_angular_velocity = 30;
    var _a, _b;
    _a = gmt_body(600, 100, ["box", 4, 4], 0); _b = _add("revolute", gmt_body(630, 100, ["box", 20, 4])); global.j_revolute = physics_joint_revolute_create(_a, _b, 610, 100, -30, 60, true, 100, 20, false, false);
    _a = gmt_body(700, 100, ["box", 4, 4], 0); _b = _add("prismatic", gmt_body(700, 120, ["box", 8, 8])); global.j_prismatic = physics_joint_prismatic_create(_a, _b, 700, 110, 1, 1, -20, 60, true, 50, 5, true, false);
    _a = gmt_body(800, 100, ["box", 4, 4], 0); _b = _add("distance", gmt_body(830, 100, ["circle", 6])); global.j_distance = physics_joint_distance_create(_a, _b, 800, 100, 830, 100, false);
    _a = gmt_body(900, 100, ["box", 4, 4], 0); _b = _add("rope", gmt_body(910, 80, ["circle", 6])); global.j_rope = physics_joint_rope_create(_a, _b, 900, 100, 910, 80, 40, false);
    _a = _add("weld", gmt_body(620, 250, ["box", 10, 4])); _b = _add("welded", gmt_body(640, 250, ["box", 10, 4])); global.j_weld = physics_joint_weld_create(_a, _b, 630, 250, 0, 4, 0.5, false);
    _a = gmt_body(700, 250, ["box", 4, 4], 0); _b = _add("wheel", gmt_body(700, 280, ["circle", 8])); global.j_wheel = physics_joint_wheel_create(_a, _b, 700, 280, 0, 1, true, 100, 40, 3, 0.7, false);
    _a = _add("pulley_a", gmt_body(780, 260, ["box", 6, 6], 2)); _b = _add("pulley_b", gmt_body(840, 260, ["box", 6, 6])); global.j_pulley = physics_joint_pulley_create(_a, _b, 780, 200, 840, 200, 780, 254, 840, 254, 1, false);
    _a = gmt_body(900, 250, ["box", 4, 4], 0); _b = _add("friction", gmt_body(920, 250, ["box", 6, 6])); global.j_friction = physics_joint_friction_create(_a, _b, 920, 250, 3, 5, false);
    _b = _add("forced", gmt_body(100, 150, ["box", 12, 6])); _b = _add("offset", gmt_body(160, 150, ["polygon", -8, -8, 8, -8, 0, 10], 1, 6, 0));
    return _w;
}

function gmt_physics_joints() {
    gmt_check("phys.joint_values", function() {
        var _g = [["revolute", global.j_revolute, [phy_joint_angle, phy_joint_angle_limits, phy_joint_lower_angle_limit, phy_joint_upper_angle_limit, phy_joint_motor_speed, phy_joint_max_motor_torque, phy_joint_speed, phy_joint_anchor_1_x, phy_joint_anchor_2_y]],
            ["prismatic", global.j_prismatic, [phy_joint_translation, phy_joint_speed, phy_joint_motor_speed, phy_joint_max_motor_force, phy_joint_anchor_1_y]], ["distance", global.j_distance, [phy_joint_length_1, phy_joint_damping_ratio, phy_joint_frequency, phy_joint_anchor_1_x]],
            ["rope", global.j_rope, [phy_joint_max_length, phy_joint_anchor_2_x]], ["weld", global.j_weld, [phy_joint_damping_ratio, phy_joint_frequency]], ["wheel", global.j_wheel, [phy_joint_translation, phy_joint_speed, phy_joint_motor_speed, phy_joint_max_motor_torque, phy_joint_damping_ratio, phy_joint_frequency]],
            ["pulley", global.j_pulley, [phy_joint_length_1, phy_joint_length_2, phy_joint_anchor_1_x]], ["friction", global.j_friction, [phy_joint_max_force, phy_joint_max_torque]]], _r = [];
        for (var _i = 0; _i < array_length(_g); _i++) {
            var _v = [];
            for (var _k = 0; _k < array_length(_g[_i][2]); _k++) array_push(_v, physics_joint_get_value(_g[_i][1], _g[_i][2][_k]));
            array_push(_r, _g[_i][0], gmt_nums(_v));
        }
        return _r;
    });
    gmt_check("phys.joint_set", function() {
        physics_joint_enable_motor(global.j_revolute, true); physics_joint_set_value(global.j_revolute, phy_joint_motor_speed, 50); physics_joint_set_value(global.j_rope, phy_joint_max_length, 25); physics_joint_set_value(global.j_wheel, phy_joint_motor_speed, -10);
        return gmt_nums([physics_joint_get_value(global.j_revolute, phy_joint_motor_speed), physics_joint_get_value(global.j_rope, phy_joint_max_length), physics_joint_get_value(global.j_wheel, phy_joint_motor_speed)]);
    });
}

function gmt_physics_particles() {
    gmt_check("phys.particles.settings", function() {
        var _r = [physics_particle_count(), physics_particle_get_max_count(), gmt_nums([physics_particle_get_radius(), physics_particle_get_density(), physics_particle_get_damping(), physics_particle_get_gravity_scale()])];
        physics_particle_set_radius(4); physics_particle_set_density(0.5); physics_particle_set_damping(0.8); physics_particle_set_gravity_scale(0.5); physics_particle_set_max_count(500);
        array_push(_r, physics_particle_get_max_count(), gmt_nums([physics_particle_get_radius(), physics_particle_get_density(), physics_particle_get_damping(), physics_particle_get_gravity_scale()]));
        return _r;
    });
    gmt_check("phys.particles.create", function() {
        physics_particle_create(phy_particle_flag_water, 450, 100, 10, -5, make_colour_rgb(10, 20, 30), 0.5, 1); physics_particle_create(phy_particle_flag_wall, 470, 100, 0, 0, c_red, 1, 2);
        return [physics_particle_count(), gmt_physics_particle_data()];
    });
    gmt_check("phys.particles.group", function() {
        physics_particle_group_begin(phy_particle_flag_elastic, phy_particle_group_flag_solid, 480, 200, 0, 0, 0, 0, c_aqua, 1, 1, 1);
        physics_particle_group_box(12, 8); global.group = physics_particle_group_end();
        return [physics_particle_group_count(global.group), physics_particle_count(), gmt_nums([physics_particle_group_get_x(global.group), physics_particle_group_get_y(global.group), physics_particle_group_get_mass(global.group), physics_particle_group_get_inertia(global.group), physics_particle_group_get_centre_x(global.group), physics_particle_group_get_angle(global.group)])];
    });
}

function gmt_physics_particle_data() {
    var _b = buffer_create(1, buffer_grow, 1), _r = [];
    physics_particle_get_data(_b, phy_particle_data_flag_typeflags | phy_particle_data_flag_position | phy_particle_data_flag_velocity | phy_particle_data_flag_colour | phy_particle_data_flag_category);
    array_push(_r, buffer_get_size(_b) >= physics_particle_count() * 28); buffer_seek(_b, buffer_seek_start, 0);
    repeat (min(2, physics_particle_count())) { var _f = buffer_read(_b, buffer_s32), _n = []; repeat (4) array_push(_n, buffer_read(_b, buffer_f32)); array_push(_r, _f, gmt_nums(_n)); repeat (4) array_push(_r, buffer_read(_b, buffer_u8)); array_push(_r, buffer_read(_b, buffer_s32)); }
    buffer_delete(_b);
    return _r;
}
