// What GameMaker: Studio 1 had and later versions replaced. In GameMaker these are the scripts it
// adds to imported projects, in gmRunner its own functions (see make_project.py).
function gmt_studio1() {
    gmt_s1_transforms();
    gmt_s1_actions();
    gmt_s1_tiles();
    gmt_s1_backgrounds();
    gmt_s1_others();
    gmt_s1_drawing();
    gmt_s1_events();
}

// ---- d3d_transform_*
function gmt_s1_world(_func) {
    matrix_set(matrix_world, matrix_build_identity());
    try { _func(); return gmt_nums(matrix_get(matrix_world)); }
    finally { matrix_set(matrix_world, matrix_build_identity()); }
}
function gmt_s1_transforms() {
    gmt_check("s1.transform.translation", function() { return gmt_s1_world(function() { d3d_transform_set_translation(1, 2, 3); d3d_transform_add_translation(10, 20, 30); }); });
    gmt_check("s1.transform.scaling", function() { return gmt_s1_world(function() { d3d_transform_set_scaling(2, 3, 4); d3d_transform_add_translation(1, 1, 1); d3d_transform_add_scaling(0.5, 2, 1); }); });
    gmt_check("s1.transform.x", function() { return gmt_s1_world(function() { d3d_transform_set_rotation_x(30); d3d_transform_add_translation(1, 2, 3); d3d_transform_add_rotation_x(45); }); });
    gmt_check("s1.transform.y", function() { return gmt_s1_world(function() { d3d_transform_set_rotation_y(30); d3d_transform_add_translation(1, 2, 3); d3d_transform_add_rotation_y(45); }); });
    gmt_check("s1.transform.z", function() { return gmt_s1_world(function() { d3d_transform_set_rotation_z(30); d3d_transform_add_translation(1, 2, 3); d3d_transform_add_rotation_z(45); }); });
    gmt_check("s1.transform.axis", function() { return gmt_s1_world(function() { d3d_transform_set_rotation_axis(1, 2, 3, 50); d3d_transform_add_translation(1, 2, 3); d3d_transform_add_rotation_axis(0, 0, 5, 45); }); });
    gmt_check("s1.transform.identity", function() { return gmt_s1_world(function() { d3d_transform_set_scaling(2, 3, 4); d3d_transform_set_identity(); }); });
    gmt_check("s1.transform.vertex", function() {
        var _r;
        d3d_transform_set_rotation_z(90); d3d_transform_add_scaling(2, 3, 1); d3d_transform_add_translation(5, 6, 7);
        _r = d3d_transform_vertex(1, 2, 3);
        d3d_transform_set_identity();
        return gmt_nums(_r);
    });
    gmt_check("s1.transform.stack", function() {
        var _r = [], _x = function() { return array_get(d3d_transform_vertex(0, 0, 0), 0); };
        d3d_transform_stack_clear();
        array_push(_r, d3d_transform_stack_empty() ? 1 : 0);
        d3d_transform_set_translation(1, 0, 0); d3d_transform_stack_push();
        d3d_transform_set_translation(2, 0, 0); d3d_transform_stack_push();
        d3d_transform_set_translation(3, 0, 0); d3d_transform_stack_push();
        d3d_transform_set_translation(4, 0, 0);
        array_push(_r, d3d_transform_stack_empty() ? 1 : 0);
        d3d_transform_stack_top(); array_push(_r, _x());
        d3d_transform_stack_discard(); array_push(_r, _x());
        d3d_transform_stack_pop(); array_push(_r, _x());
        d3d_transform_stack_pop(); array_push(_r, _x());
        array_push(_r, d3d_transform_stack_empty() ? 1 : 0);
        d3d_transform_set_identity();
        return _r;
    });
}

// ---- action_*
function gmt_s1_state(_i) {
    return gmt_nums([_i.x, _i.y, _i.hspeed, _i.vspeed, _i.speed, _i.direction, _i.gravity, _i.gravity_direction, _i.friction,
                     sprite_get_name(_i.sprite_index), _i.image_index, _i.image_speed, _i.image_xscale, _i.image_yscale, _i.image_angle, _i.image_blend, _i.image_alpha,
                     _i.alarm[3], _i.path_position, _i.path_speed]);
}
// What an action does to an instance, as it is and with "relative".
function gmt_s1_action(_name, _func) {
    global.s1_func = method(undefined, _func);  // not bound to the object running the tests
    gmt_check("s1.action." + _name, function() {
        var _r = [];
        for (var _relative = 0; _relative < 2; _relative++) {
            var _i = instance_create_depth(100, 200, 0, obj_base);
            _i.hspeed = 3; _i.vspeed = -4; _i.friction = 0.5; _i.gravity = 0.25; _i.gravity_direction = 90; _i.alarm[3] = 5;
            global.s1_relative = _relative;
            var _act = global.s1_func;
            with (_i) { action_set_relative(_relative); _act(); action_set_relative(0); }
            array_push(_r, instance_exists(_i) ? gmt_s1_state(_i) : "gone");
            instance_destroy(_i);
        }
        return _r;
    });
}
function gmt_s1_actions() {
    // (GameMaker's scripts leave "relative" out where Studio 1 had it: set_motion and alarm.)
    gmt_s1_action("set_motion", function() { if (!global.s1_relative) action_set_motion(40, 6); });
    gmt_s1_action("set_speeds", function() { action_set_hspeed(2); action_set_vspeed(5); });
    gmt_s1_action("friction", function() { action_set_friction(0.1); action_set_gravity(180, 0.5); });
    gmt_s1_action("move", function() { action_move("000000100", 5); });
    gmt_s1_action("move_stop", function() { action_move("000010000", 5); });
    gmt_s1_action("move_point", function() { action_move_point(130, 160, 5); });
    gmt_s1_action("move_to", function() { action_move_to(20, 30); });
    gmt_s1_action("move_start", function() { x = 7; y = 8; action_move_start(); });
    gmt_s1_action("snap", function() { x = 77; y = 88; action_snap(32, 16); });
    gmt_s1_action("reverse", function() { action_reverse_xdir(); action_reverse_ydir(); });
    gmt_s1_action("wrap", function() { x = -5; y = -7; hspeed = -1; action_wrap(2); });
    gmt_s1_action("wrap_far", function() { x = room_width + 5; y = room_height + 7; vspeed = 2; action_wrap(0); action_wrap(1); });
    gmt_s1_action("sprite", function() { action_sprite_set(spr_frames, 1, 0.5); });
    gmt_s1_action("colour", function() { action_sprite_color(c_red, 0.5); });
    gmt_s1_action("transform", function() { action_sprite_transform(2, 3, 45, 0); });
    gmt_s1_action("transform_mirror", function() { action_sprite_transform(2, 3, 45, 1); });
    gmt_s1_action("transform_both", function() { action_sprite_transform(2, 3, 45, 3); });
    gmt_s1_action("alarm", function() { if (!global.s1_relative) action_set_alarm(30, 3); });
    gmt_s1_action("kill", function() { action_kill_object(); });
    gmt_s1_action("change", function() { action_change_object(obj_child, true); });
    gmt_s1_action("step", function() { action_linear_step(150, 260, 6, false); });
    gmt_s1_action("potential", function() { action_potential_step(150, 260, 6, false); });
    gmt_s1_action("path", function() {
        var _p = path_add(); path_add_point(_p, 10, 20, 100); path_add_point(_p, 200, 20, 100);
        action_path(_p, 4, path_action_stop, false); action_path_position(0.25); action_path_speed(6);
        gmt_log("s1.action.path.index" + string(global.s1_relative), path_index == _p); action_path_end(); path_delete(_p);
    });
    gmt_check("s1.action.create", function() {
        var _r = [], _i = instance_create_depth(100, 200, 0, obj_base), _at = function() { return gmt_nums([instance_number(obj_disc), obj_disc.x, obj_disc.y, obj_disc.speed, obj_disc.direction]); };
        with (_i) {
            action_create_object(obj_disc, 10, 20); array_push(_r, _at()); instance_destroy(obj_disc);
            action_set_relative(1); action_create_object(obj_disc, 10, 20); action_set_relative(0); array_push(_r, _at()); instance_destroy(obj_disc);
            action_create_object_motion(obj_disc, 10, 20, 4, 60); array_push(_r, _at()); instance_destroy(obj_disc);
            action_create_object_random(obj_disc, obj_disc, obj_disc, obj_disc, 30, 40); array_push(_r, _at());
            action_kill_position(30, 40); array_push(_r, instance_number(obj_disc));
        }
        instance_destroy(_i);
        return _r;
    });
    gmt_check("s1.action.questions", function() {
        var _i = instance_create_depth(100, 200, 0, obj_base), _w = instance_create_depth(300, 300, 0, obj_wall), _d = instance_create_depth(400, 300, 0, obj_disc), _r = [];
        with (_i) {
            array_push(_r, action_if(1), action_if(0), action_if_variable(3, 4, 0), action_if_variable(3, 4, 1), action_if_variable(3, 4, 2), action_if_variable(4, 4, 3), action_if_variable(4, 4, 4),
                       action_if_variable("a", "a", 0), action_if_variable("a", "b", 1), action_if_number(obj_wall, 1, 0), action_if_number(obj_wall, 1, 2),
                       action_if_empty(300, 300, 0), action_if_empty(400, 300, 0), action_if_empty(400, 300, 1), action_if_empty(10, 10, 1),
                       action_if_collision(300, 300, 0), action_if_collision(400, 300, 0), action_if_collision(400, 300, 1),
                       action_if_object(obj_wall, 300, 300), action_if_object(obj_wall, 10, 10), action_if_next_room(), action_if_previous_room(), action_if_dice(1));
            action_set_relative(1);
            array_push(_r, action_if_empty(200, 100, 0), action_if_collision(200, 100, 0), action_if_object(obj_wall, 200, 100));
            action_set_relative(0);
        }
        instance_destroy(_i); instance_destroy(_w); instance_destroy(_d);
        for (var _k = 0; _k < array_length(_r); _k++) _r[_k] = _r[_k] ? 1 : 0;
        return _r;
    });
    gmt_check("s1.action.score", function() {
        var _r = [], _s = score, _l = lives, _h = health;
        score = 10; lives = 3; health = 50;
        action_set_score(5); action_set_life(4); action_set_health(60); array_push(_r, score, lives, health);
        action_set_relative(1); action_set_score(5); action_set_life(-1); action_set_health(-20); action_set_relative(0); array_push(_r, score, lives, health);
        array_push(_r, action_if_score(10, 0) ? 1 : 0, action_if_score(10, 1) ? 1 : 0, action_if_life(1, 2) ? 1 : 0, action_if_health(40, 0) ? 1 : 0);
        score = _s; lives = _l; health = _h;
        return _r;
    });
    gmt_check("s1.action.particles", function() {
        var _count = function() { var _n = 0; for (var _i = 0; _i < 40; _i++) if (part_system_exists(_i)) _n += part_particles_count(_i); return _n; };
        var _before = _count(), _r = [];
        action_partsyst_create(5);
        action_parttype_create(2, pt_shape_disk, -1, 1, 1, 0); action_parttype_life(2, 1000, 1000); action_parttype_speed(2, 0, 0, 0, 0, 0);
        action_parttype_color(2, 1, c_red, c_blue, 1, 0); action_parttype_gravity(2, 0, 270);
        action_partemit_create(1, ps_shape_rectangle, 10, 20, 10, 20);
        action_partemit_burst(1, 2, 7); array_push(_r, _count() - _before);
        if (gmt_since(2023)) action_partemit_burst(3, 2, 7);  // 2022 shows a message and waits
        array_push(_r, _count() - _before);
        action_partemit_destroy(1); action_partsyst_clear(); array_push(_r, _count() - _before);
        action_partsyst_destroy(); array_push(_r, _count() - _before);
        return _r;
    });
}

// ---- tile_*
function gmt_s1_tiles() {
    gmt_check("s1.tile", function() {
        var _n = tile_get_count(), _r = [], _a = tile_add(spr_tiles, 16, 0, 16, 16, 100, 50, 7000), _b = tile_add(spr_tiles, 0, 16, 32, 8, 140, 50, 7000);
        tile_set_blend(_a, c_white); tile_set_blend(_b, c_white);
        array_push(_r, tile_get_count() - _n, tile_exists(_a) ? 1 : 0, tile_exists(_b) ? 1 : 0);
        var _all = function(_t) { return gmt_nums([tile_get_x(_t), tile_get_y(_t), tile_get_left(_t), tile_get_top(_t), tile_get_width(_t), tile_get_height(_t), tile_get_xscale(_t), tile_get_yscale(_t),
                                                   tile_get_alpha(_t), tile_get_blend(_t), tile_get_visible(_t) ? 1 : 0, tile_get_depth(_t), tile_get_background(_t) == spr_tiles ? 1 : 0]); };
        array_push(_r, _all(_a), _all(_b));
        tile_set_position(_a, 101, 52); tile_set_region(_a, 1, 2, 10, 12); tile_set_scale(_a, 2, 3); tile_set_alpha(_a, 0.5); tile_set_blend(_a, c_red); tile_set_visible(_a, false);
        array_push(_r, _all(_a));
        array_push(_r, tile_layer_find(7000, 102, 53) == _a ? 1 : 0, tile_layer_find(7000, 141, 51) == _b ? 1 : 0, tile_layer_find(7000, 5, 5), tile_layer_find(7001, 102, 53));
        array_push(_r, array_length(tile_get_ids_at_depth(7000)));
        tile_layer_shift(7000, 3, 4); tile_layer_hide(7000); array_push(_r, _all(_a), _all(_b));
        tile_layer_show(7000); tile_layer_depth(7000, 7005); array_push(_r, _all(_a), _all(_b), array_length(tile_get_ids_at_depth(7005)));
        tile_set_depth(_b, 7009); array_push(_r, _all(_b));
        tile_layer_delete_at(7005, 105, 57); array_push(_r, tile_get_count() - _n);
        tile_delete(_b); array_push(_r, tile_get_count() - _n);
        tile_add(spr_tiles, 0, 0, 16, 16, 0, 0, 7000); tile_layer_delete(7000); array_push(_r, tile_get_count() - _n);
        return _r;
    });
}

// ---- background_*
function gmt_s1_picture(_back) {
    global.s1_back = _back;
    var _r = gmt_pic(background_get_width(_back), background_get_height(_back), function() { draw_background(global.s1_back, 0, 0); });
    return _r;
}
function gmt_s1_backgrounds() {
    gmt_check("draw.s1.back.colour", function() { var _b = background_create_colour(6, 4, c_orange), _r = [background_exists(_b) ? 1 : 0, gmt_s1_picture(_b)]; background_delete(_b); array_push(_r, background_exists(_b) ? 1 : 0); return _r; });
    for (var _k = 0; _k < 6; _k++) {
        global.s1_kind = _k;
        gmt_check("draw.s1.back.gradient" + string(_k), function() { var _b = background_create_gradient(12, 8, c_red, c_blue, global.s1_kind), _r = gmt_s1_picture(_b); background_delete(_b); return _r; });
    }
    // One made of a surface: spr_box with a column missing.
    var _s = surface_create(20, 18);
    surface_set_target(_s); draw_clear_alpha(c_black, 0); draw_sprite(spr_box, 0, 2, 1); surface_reset_target();
    global.s1_box = background_create_from_surface(_s, 2, 1, 16, 16, false, false);
    surface_free(_s);
    gmt_check("draw.s1.back.surface", function() { return gmt_s1_picture(global.s1_box); });
    gmt_check("draw.s1.back.ext", function() { return gmt_pic(30, 24, function() { draw_background_ext(global.s1_box, 14, 2, 1.25, 0.75, 330, c_yellow, 0.5); }); });
    gmt_check("draw.s1.back.stretched", function() { return gmt_pic(30, 24, function() { draw_background_stretched(global.s1_box, 1, 2, 24, 10); draw_background_stretched_ext(global.s1_box, 2, 13, 12, 9, c_lime, 0.5); }); });
    gmt_check("draw.s1.back.part", function() { return gmt_pic(30, 24, function() { draw_background_part(global.s1_box, 4, 5, 9, 8, 1, 2); draw_background_part_ext(global.s1_box, 4, 5, 9, 8, 12, 2, 1.5, 2, c_aqua, 0.75); }); });
    gmt_check("draw.s1.back.tiled", function() { return gmt_pic(40, 24, function() { draw_background_tiled(global.s1_box, 3, 5); }); });
    gmt_check("draw.s1.back.tiled_ext", function() { return gmt_pic(30, 24, function() { draw_background_tiled_ext(global.s1_box, 3, 5, 0.5, 0.75, c_white, 0.5); }); });
    gmt_check("draw.s1.back.general", function() { return gmt_pic(24, 24, function() { draw_background_general(global.s1_box, 2, 2, 10, 12, 4, 6, 1.5, 1, 0, c_red, c_white, c_blue, c_lime, 0.75); }); });
    gmt_check("draw.s1.back.copy", function() {
        var _b = background_duplicate(global.s1_box), _g = background_create_gradient(16, 16, c_white, c_black, 0), _r = [gmt_s1_picture(_b)];
        background_set_alpha_from_background(_b, _g); array_push(_r, gmt_s1_picture(_b), gmt_s1_picture(global.s1_box));
        background_assign(_b, _g); array_push(_r, gmt_s1_picture(_b));
        background_delete(_b); background_delete(_g);
        return _r;
    });
    gmt_check("draw.s1.back.file", function() {
        background_save(global.s1_box, "s1_back.png");
        var _b = background_add("s1_back.png", false, false), _c = background_create_colour(4, 4, c_red), _r = [gmt_s1_picture(_b)];
        background_replace(_c, "s1_back.png", false, false); array_push(_r, gmt_s1_picture(_c));
        background_delete(_b); background_delete(_c); file_delete("s1_back.png");
        return _r;
    });
}

// ---- drawing settings, joysticks, sounds, object depths
function gmt_s1_others() {
    gmt_check("draw.texture_uvs", function() {
        var _s = surface_create(8, 8), _r = [texture_get_uvs(surface_get_texture(_s))], _of = [spr_box, spr_letters, spr_frames];
        surface_free(_s);
        for (var _i = 0; _i < 3; _i++) {
            var _t = texture_get_uvs(sprite_get_texture(_of[_i], 1)), _u = sprite_get_uvs(_of[_i], 1);
            array_push(_r, array_length(_t)); for (var _k = 0; _k < 8; _k++) array_push(_r, abs(_t[_k] - _u[_k]) < 0.001 ? 1 : 0);
        }
        return _r;
    });
    gmt_check("s1.draw_settings", function() {
        var _r = [];
        draw_set_blend_mode(bm_add); array_push(_r, gpu_get_blendmode_ext()); draw_set_blend_mode_ext(bm_one, bm_src_alpha); array_push(_r, gpu_get_blendmode_ext()); draw_set_blend_mode(bm_normal);
        draw_enable_alphablend(false); array_push(_r, gpu_get_blendenable() ? 1 : 0); draw_enable_alphablend(true); array_push(_r, gpu_get_blendenable() ? 1 : 0);
        draw_set_alpha_test(true); draw_set_alpha_test_ref_value(77); array_push(_r, draw_get_alpha_test() ? 1 : 0, draw_get_alpha_test_ref_value()); draw_set_alpha_test_ref_value(0); draw_set_alpha_test(false);
        draw_set_colour_write_enable(true, false, true, false); array_push(_r, gpu_get_colorwriteenable()); draw_set_color_write_enable(true, true, true, true);
        texture_set_interpolation(true); array_push(_r, gpu_get_texfilter() ? 1 : 0); texture_set_interpolation(false);
        texture_set_repeat(true); array_push(_r, gpu_get_texrepeat() ? 1 : 0); texture_set_repeat(false);
        return _r;
    });
    gmt_check("s1.d3d_settings", function() {
        var _r = [];
        d3d_set_hidden(true); array_push(_r, gpu_get_ztestenable() ? 1 : 0); d3d_set_hidden(false);
        d3d_set_zwriteenable(true); array_push(_r, gpu_get_zwriteenable() ? 1 : 0); d3d_set_zwriteenable(false);
        d3d_set_culling(true); array_push(_r, gpu_get_cullmode()); d3d_set_culling(false); array_push(_r, gpu_get_cullmode());
        d3d_set_fog(true, c_red, 5, 10); array_push(_r, gpu_get_fog()); d3d_set_fog(false, c_black, 0, 1);
        d3d_set_lighting(true); array_push(_r, draw_get_lighting() ? 1 : 0); d3d_set_lighting(false);
        d3d_light_define_ambient(c_olive); array_push(_r, draw_light_get_ambient()); d3d_light_define_ambient(c_black);
        d3d_light_define_point(1, 10, 20, 30, 40, c_red); d3d_light_enable(1, true); array_push(_r, draw_light_get(1));
        d3d_light_define_direction(1, 1, 2, 3, c_blue); array_push(_r, draw_light_get(1)); d3d_light_enable(1, false);
        return _r;
    });
    gmt_check("s1.joystick", function() { return [joystick_exists(1) ? 1 : 0, joystick_name(1), joystick_direction(1), joystick_pov(1), joystick_check_button(1, 1) ? 1 : 0, joystick_xpos(1), joystick_ypos(1), joystick_zpos(1), joystick_rpos(1), joystick_upos(1), joystick_vpos(1)]; });
    gmt_check("s1.sound", function() {
        var _b = buffer_create(8000, buffer_fixed, 2), _r = [];
        buffer_fill(_b, 0, buffer_s16, 0, 8000);
        var _s = audio_create_buffer_sound(_b, buffer_s16, 8000, 0, 8000, audio_mono);
        array_push(_r, sound_exists(_s) ? 1 : 0, sound_isplaying(_s) ? 1 : 0);
        sound_play(_s); array_push(_r, sound_isplaying(_s) ? 1 : 0); sound_volume(_s, 0.25); array_push(_r, audio_sound_get_gain(_s)); sound_stop(_s); array_push(_r, sound_isplaying(_s) ? 1 : 0);
        sound_loop(_s); array_push(_r, sound_isplaying(_s) ? 1 : 0); sound_stop_all(); array_push(_r, sound_isplaying(_s) ? 1 : 0);
        audio_free_buffer_sound(_s); buffer_delete(_b);
        return _r;
    });
    gmt_check("s1.instance_create", function() {
        var _i = instance_create(30, 40, obj_ellipse), _r = [_i.x, _i.y, _i.depth, object_get_depth(obj_ellipse)];
        instance_destroy(_i);
        return _r;
    });
    gmt_check("s1.cursor_sprite", function() { var _r = [cursor_sprite]; cursor_sprite = spr_box; array_push(_r, cursor_sprite == spr_box ? 1 : 0); cursor_sprite = -1; array_push(_r, cursor_sprite); return _r; });
}

// ---- d3d_draw_*, models and projections
// On a surface, seen from the front right and above, with depth. The picture is spr_box's, on a page
// of its own, so that it can repeat.
function gmt_s1_pic3d(_func) {
    global.s1_func = _func;
    return gmt_pic(48, 36, function() {
        d3d_set_hidden(true); d3d_set_zwriteenable(true);
        d3d_set_projection_ext(40, -50, 35, 0, 0, 0, 0, 0, 1, 45, 48 / 36, 1, 1000);
        try { global.s1_func(surface_get_texture(global.s1_texture)); }
        finally { d3d_transform_set_identity(); d3d_set_lighting(false); d3d_light_enable(1, false); d3d_light_enable(2, false); d3d_light_define_ambient(c_black); d3d_set_culling(false); }
    });
}
function gmt_s1_lights() {
    d3d_set_lighting(true); d3d_light_define_ambient(make_colour_rgb(40, 40, 40));
    d3d_light_define_direction(1, -1, 2, -3, c_white); d3d_light_enable(1, true);
    d3d_light_define_point(2, 30, -10, 10, 60, c_red); d3d_light_enable(2, true);
}
function gmt_s1_drawing() {
    global.s1_texture = surface_create(16, 16);
    surface_set_target(global.s1_texture); draw_clear(c_black); draw_sprite(spr_box, 0, 0, 0); surface_reset_target();
    // One sharing its page with other sprites repeats whatever is next to it there; once, it is itself.
    gmt_check("draw.s1.block_sprite", function() { return gmt_s1_pic3d(function(_t) { d3d_draw_block(-12, -10, -8, 12, 10, 8, sprite_get_texture(spr_box, 0), 1, 1); }); });
    gmt_check("draw.s1.block", function() { return gmt_s1_pic3d(function(_t) { d3d_draw_block(-12, -10, -8, 12, 10, 8, _t, 2, 1); }); });
    gmt_check("draw.s1.cylinder", function() { return gmt_s1_pic3d(function(_t) { d3d_draw_cylinder(-12, -10, -8, 12, 10, 8, _t, 2, 1, true, 12); }); });
    gmt_check("draw.s1.cylinder_open", function() { return gmt_s1_pic3d(function(_t) { d3d_draw_cylinder(-12, -10, -8, 12, 10, 8, _t, 1, 1, false, 8); }); });
    gmt_check("draw.s1.cone", function() { return gmt_s1_pic3d(function(_t) { d3d_draw_cone(-12, -10, -8, 12, 10, 8, _t, 2, 1, true, 12); }); });
    gmt_check("draw.s1.ellipsoid", function() { return gmt_s1_pic3d(function(_t) { d3d_draw_ellipsoid(-12, -10, -8, 12, 10, 8, _t, 2, 1, 12); }); });
    gmt_check("draw.s1.wall", function() { return gmt_s1_pic3d(function(_t) { d3d_draw_wall(-12, -10, -8, 12, 10, 8, _t, 2, 1); d3d_draw_wall(12, 10, -8, -12, 14, 8, _t, 1, 1); }); });
    gmt_check("draw.s1.floor", function() { return gmt_s1_pic3d(function(_t) { d3d_draw_floor(-12, -10, -8, 12, 10, 8, _t, 2, 1); d3d_draw_floor(-20, -20, -9, 20, 20, -9, _t, 3, 3); }); });
    gmt_check("draw.s1.lit", function() { return gmt_s1_pic3d(function(_t) { gmt_s1_lights(); draw_set_colour(c_white); d3d_draw_block(-14, -14, -8, -2, -2, 8, -1, 1, 1); d3d_draw_cylinder(2, 2, -8, 14, 14, 8, -1, 1, 1, true, 10); d3d_draw_ellipsoid(4, -14, -4, 18, -2, 6, -1, 1, 1, 10); }); });
    gmt_check("draw.s1.lit_wall", function() { return gmt_s1_pic3d(function(_t) { gmt_s1_lights(); d3d_draw_wall(-12, -10, -8, 12, 10, 8, -1, 2, 1); d3d_draw_floor(-20, -20, -9, 20, 20, -9, -1, 3, 3); d3d_draw_cone(4, -14, -4, 18, -2, 10, -1, 1, 1, false, 10); }); });
    gmt_check("draw.s1.culled", function() { return gmt_s1_pic3d(function(_t) { d3d_set_hidden(false); d3d_set_culling(true); draw_set_colour(c_yellow); d3d_draw_block(-14, -14, -8, -2, -2, 8, _t, 1, 1); d3d_draw_cylinder(2, 2, -8, 14, 14, 8, _t, 1, 1, true, 10); d3d_draw_ellipsoid(4, -14, -4, 18, -2, 6, _t, 1, 1, 10); d3d_draw_wall(-18, 4, -8, 0, 12, 8, _t, 1, 1); d3d_draw_wall(0, 16, -8, -18, 10, 8, _t, 1, 1); }); });
    gmt_check("draw.s1.transformed", function() { return gmt_s1_pic3d(function(_t) { d3d_transform_set_rotation_x(20); d3d_transform_add_rotation_z(30); d3d_transform_add_translation(5, 0, 3); draw_set_colour(c_lime); draw_set_alpha(0.5); d3d_draw_block(-8, -8, -8, 8, 8, 8, _t, 1, 1); }); });
    gmt_check("draw.s1.primitives", function() { return gmt_s1_pic3d(function(_t) {
        draw_set_colour(c_aqua);
        d3d_primitive_begin(pr_trianglelist); d3d_vertex(-20, 0, 0); d3d_vertex_colour(-10, 0, 0, c_red, 1); d3d_vertex_colour(-20, 0, 10, c_lime, 0.5); d3d_primitive_end();
        d3d_primitive_begin_texture(pr_trianglestrip, _t); d3d_vertex_texture(-5, 0, 0, 0, 0); d3d_vertex_texture_colour(5, 0, 0, 1, 0, c_white, 1); d3d_vertex_normal_texture(-5, 0, 10, 0, 1, 0, 0, 1); d3d_vertex_normal_texture_colour(5, 0, 10, 0, 1, 0, 1, 1, c_yellow, 1); d3d_primitive_end();
        d3d_primitive_begin(pr_trianglefan); d3d_vertex_normal(10, 0, 0, 0, 1, 0); d3d_vertex_normal_colour(20, 0, 0, 0, 1, 0, c_blue, 1); d3d_vertex(20, 0, 10); d3d_vertex(10, 0, 12); d3d_primitive_end();
        d3d_primitive_begin(pr_linestrip); d3d_vertex(-20, 10, 0); d3d_vertex(0, 10, 10); d3d_vertex(20, 10, 0); d3d_primitive_end();
        d3d_primitive_begin(pr_linelist); d3d_vertex(-20, -10, -5); d3d_vertex(0, -10, -5); d3d_primitive_end();
        d3d_primitive_begin(pr_pointlist); d3d_vertex(5, -10, -5); d3d_vertex(10, -10, -5); d3d_primitive_end();
    }); });
    var _m = d3d_model_create();
    global.s1_model = _m;
    draw_set_colour(c_white);
    d3d_model_block(_m, -14, -14, -8, -2, -2, 8, 1, 1); d3d_model_cylinder(_m, 2, 2, -8, 14, 14, 8, 1, 1, true, 10); d3d_model_cone(_m, -14, 4, -8, -4, 14, 8, 1, 1, true, 8);
    d3d_model_ellipsoid(_m, 4, -14, -4, 18, -2, 6, 1, 1, 11); d3d_model_wall(_m, -18, 16, -8, 18, 16, 8, 3, 1); d3d_model_floor(_m, -20, -20, -9, 20, 20, -9, 3, 3);
    d3d_model_primitive_begin(_m, pr_trianglestrip); d3d_model_vertex_colour(_m, -20, -20, 0, c_red, 1); d3d_model_vertex_normal_texture_colour(_m, -10, -20, 0, 0, 0, 1, 1, 0, c_lime, 0.5); d3d_model_vertex_colour(_m, -20, -20, 10, c_blue, 1); d3d_model_vertex_colour(_m, -10, -20, 10, c_white, 1); d3d_model_primitive_end(_m);
    d3d_model_primitive_begin(_m, pr_linestrip); d3d_model_vertex_colour(_m, -20, -21, 0, c_red, 1); d3d_model_vertex_colour(_m, 0, -21, 10, c_red, 1); d3d_model_vertex_colour(_m, 20, -21, 0, c_yellow, 1); d3d_model_primitive_end(_m);
    gmt_check("draw.s1.model", function() { return gmt_s1_pic3d(function(_t) { d3d_model_draw(global.s1_model, 0, 0, 0, _t); }); });
    gmt_check("draw.s1.model_moved", function() { return gmt_s1_pic3d(function(_t) { gmt_s1_lights(); d3d_transform_set_rotation_z(70); d3d_model_draw(global.s1_model, 5, -3, 4, -1); }); });
    gmt_check("draw.s1.model_colour", function() { return gmt_s1_pic3d(function(_t) { var _n = d3d_model_create(); draw_set_colour(c_red); d3d_model_block(_n, -8, -8, -8, 8, 8, 8, 1, 1); d3d_model_primitive_begin(_n, pr_trianglelist); d3d_model_vertex(_n, -20, 0, 0); d3d_model_vertex_texture(_n, -10, 0, 0, 1, 0); d3d_model_vertex_normal(_n, -20, 0, 10, 0, 1, 0); d3d_model_primitive_end(_n); draw_set_colour(c_lime); d3d_model_draw(_n, 0, 0, 0, _t); d3d_model_destroy(_n); }); });
    gmt_check("draw.s1.model_loaded", function() {
        d3d_model_save(global.s1_model, "s1_model.d3d"); d3d_model_clear(global.s1_model); d3d_model_load(global.s1_model, "s1_model.d3d");
        return gmt_s1_pic3d(function(_t) { d3d_model_draw(global.s1_model, 0, 0, 0, _t); });
    });
    gmt_check("s1.model_file", function() {
        var _f = file_text_open_read("s1_model.d3d"), _r = [], _n = 0;
        while (!file_text_eof(_f)) {
            var _line = string_replace_all(string_replace_all(file_text_readln(_f), "\r", ""), "\n", ""), _p = string_split(_line, " ", true);
            for (var _i = 0; _i < array_length(_p); _i++) _p[_i] = real(_p[_i]) + 0;
            if (_n < 6 || _n % 40 == 0) array_push(_r, gmt_nums(_p));
            _n++;
        }
        file_text_close(_f); array_push(_r, _n);
        return _r;
    });
    gmt_check("draw.s1.model_written", function() {  // one written by hand, with shapes
        var _f = file_text_open_write("s1_model.d3d"), _put = function(_f, _n) { for (var _i = 0; _i < 11; _i++) file_text_write_string(_f, string_format(_i < array_length(_n) ? _n[_i] : 0, 10, 4) + " "); file_text_writeln(_f); };
        file_text_write_string(_f, "100"); file_text_writeln(_f); file_text_write_string(_f, "9"); file_text_writeln(_f);
        _put(_f, [10, -14, -14, -8, -2, -2, 8, 1, 1]); _put(_f, [11, 2, 2, -8, 14, 14, 8, 1, 1, 1, 10]); _put(_f, [13, 4, -14, -4, 18, -2, 6, 1, 1, 11]); _put(_f, [15, -20, -20, -9, 20, 20, -9, 3, 3]);
        _put(_f, [0, 4]); _put(_f, [3, -20, -20, 0, c_red, 1]); _put(_f, [5, -10, -20, 0, 1, 0, c_lime, 1]); _put(_f, [9, -20, -20, 10, 0, 0, 1, 0, 1, c_blue, 1]); _put(_f, [1]);
        file_text_close(_f);
        d3d_model_load(global.s1_model, "s1_model.d3d"); file_delete("s1_model.d3d");
        return gmt_s1_pic3d(function(_t) { draw_set_colour(c_yellow); d3d_model_draw(global.s1_model, 0, 0, 0, _t); });
    });
    d3d_model_destroy(_m);
    surface_free(global.s1_texture);
    gmt_check("draw.s1.projection.ortho", function() { return gmt_pic(40, 30, function() { d3d_set_projection_ortho(5, 5, 20, 15, 0); draw_sprite(spr_box, 0, 6, 7); }); });
    gmt_check("draw.s1.projection.angle", function() { return gmt_pic(40, 30, function() { d3d_set_projection_ortho(0, 0, 40, 30, 30); draw_sprite(spr_box, 0, 12, 7); }); });
    gmt_check("draw.s1.projection.perspective", function() { return gmt_pic(40, 30, function() { d3d_set_projection_perspective(0, 0, 40, 30, 10); draw_sprite(spr_box, 0, 12, 7); d3d_draw_floor(2, 2, 40, 10, 10, 10, -1, 1, 1); }); });
    gmt_check("draw.s1.projection.lookat", function() { return gmt_pic(40, 30, function() { d3d_set_projection(20, 15, -100, 20, 15, 0, 0, 1, 0); draw_sprite(spr_box, 0, 12, 7); }); });
    gmt_check("draw.s1.projection.lookat3d", function() { return gmt_pic(40, 30, function() {
        d3d_start(); d3d_set_projection_ext(20, 15, -60, 20, 15, 0, 0, 1, 0, 40, 4 / 3, 1, 1000); d3d_set_projection(40, 15, -60, 20, 15, 0, 0, 1, 0);
        draw_sprite(spr_box, 0, 12, 7); d3d_end();
    }); });
    // The camera is 16000 away from what is drawn at depth 0.
    gmt_check("draw.s1.fog", function() { return gmt_pic(24, 6, function() {
        d3d_set_fog(true, c_red, 15990, 16010);
        for (var _i = 0; _i < 6; _i++) d3d_draw_floor(_i * 4, 0, _i * 5 - 12, _i * 4 + 4, 6, _i * 5 - 12, -1, 1, 1);
    }); });
    gmt_check("draw.s1.fog_slope", function() { return gmt_pic(24, 6, function() { d3d_set_fog(true, c_blue, 15995, 16005); d3d_draw_floor(0, 0, -10, 24, 6, 10, -1, 1, 1); }); });
    gmt_check("draw.s1.fog_same", function() { return gmt_pic(6, 4, function() { d3d_set_fog(true, c_blue, 100, 100); draw_sprite(spr_white, 0, 0, 0); }); });
    gmt_s1_draw_actions();
}

function gmt_s1_draw_actions() {
    gmt_check("draw.s1.action.shapes", function() { return gmt_pic(40, 30, function() {
        draw_set_colour(c_white);
        action_color(c_lime); action_draw_rectangle(1, 1, 8, 6, 0); action_draw_rectangle(10, 1, 18, 6, 1); action_draw_ellipse(20, 1, 30, 9, 0); action_draw_line(1, 28, 12, 12); action_draw_arrow(14, 28, 26, 14, 6);
        action_draw_sprite(spr_white, 32, 2, 0); action_draw_background(global.s1_box, 24, 24, 0);
    }); });
    gmt_check("draw.s1.action.relative", function() { return gmt_pic(40, 30, function() {
        var _i = instance_create_depth(10, 5, 0, obj_frames);
        with (_i) { image_index = 1; action_set_relative(1); action_draw_rectangle(0, 0, 4, 4, 1); action_draw_sprite(sprite_index, 10, 10, -1); action_draw_line(0, 10, 5, 20); action_set_relative(0); }
        instance_destroy(_i);
    }); });
    gmt_check("draw.s1.action.gradients", function() { return gmt_pic(40, 30, function() { action_draw_gradient_hor(1, 8, 8, 11, c_red, c_blue); action_draw_gradient_vert(10, 8, 18, 12, c_red, c_blue); action_draw_ellipse_gradient(30, 12, 39, 24, c_white, c_red); }); });
    for (var _k = 0; _k < 6; _k++) {
        global.s1_kind = _k;
        gmt_check("draw.s1.action.health" + string(_k), function() { return gmt_pic(24, 8, function() { var _h = health; health = 60; action_draw_health(1, 1, 22, 6, array_get([0, 1, 3, 5, 12, 16], global.s1_kind), array_get([0, 1, 2, 5, 9, 17], global.s1_kind)); health = _h; }); });
    }
    gmt_check("draw.s1.action.lives", function() { return gmt_pic(24, 8, function() { var _l = lives; lives = 3; action_draw_life_images(2, 2, spr_white); lives = _l; }); });
    background_delete(global.s1_box);
}

// ---- the events for having no lives or health left
function gmt_s1_events() {
    gmt_check("s1.events", function() {
        global.s1_events = [];
        var _l = lives, _h = health, _a = instance_create_depth(1, 0, 0, obj_lives), _b = instance_create_depth(2, 0, 0, obj_lives), _r = global.s1_events;
        lives = 2; lives = 1; array_push(_r, "one"); lives = 0; array_push(_r, "zero"); lives = -1; array_push(_r, "less"); lives = 3; lives = -2; array_push(_r, "again");
        health = 50; health = 0.5; array_push(_r, "half"); health = 0; array_push(_r, "none"); health = -5; array_push(_r, "less");
        lives = _l; health = _h; instance_destroy(_a); instance_destroy(_b);
        return _r;
    });
}
