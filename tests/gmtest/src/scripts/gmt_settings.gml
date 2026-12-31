// Settings before anything set them, set and read back, and small functions.
function gmt_settings() {
    gmt_check("set.defaults.gestures", function() {
        return gmt_nums([gesture_get_double_tap_time(), gesture_get_double_tap_distance(), gesture_get_drag_time(), gesture_get_drag_distance(), gesture_get_flick_speed(), gesture_get_pinch_distance(),
            gesture_get_pinch_angle_towards(), gesture_get_pinch_angle_away(), gesture_get_rotate_time(), gesture_get_rotate_angle(), gesture_get_tap_count()]);
    });
    gmt_check("set.defaults.gpu", function() {
        return [gpu_get_blendenable(), gpu_get_ztestenable(), gpu_get_zfunc(), gpu_get_zwriteenable(), gpu_get_cullmode(), gpu_get_blendmode(), gpu_get_blendmode_ext(), gpu_get_blendmode_ext_sepalpha(),
            gpu_get_blendmode_src(), gpu_get_blendmode_dest(), gpu_get_blendmode_srcalpha(), gpu_get_blendmode_destalpha(), gpu_get_blendequation(), gpu_get_blendequation_sepalpha(),
            gpu_get_colorwriteenable(), gpu_get_alphatestenable(), gpu_get_alphatestref(), gpu_get_texfilter(), gpu_get_texrepeat(), gpu_get_fog(), gpu_get_depth(), gpu_get_scissor().w];
    });
    gmt_check("set.defaults.gpu_tex", function() {
        return [gpu_get_tex_mip_filter(), gpu_get_tex_mip_bias(), gpu_get_tex_min_mip(), gpu_get_tex_max_mip(), gpu_get_tex_max_aniso(), gpu_get_tex_mip_enable()];
    });
    gmt_check("set.defaults.stencil", function() {
        return [gpu_get_stencil_enable(), gpu_get_stencil_func(), gpu_get_stencil_ref(), gpu_get_stencil_read_mask(), gpu_get_stencil_write_mask(), gpu_get_stencil_fail(), gpu_get_stencil_depth_fail(), gpu_get_stencil_pass()];
    });
    gmt_check("set.defaults.draw", function() {
        return [draw_get_colour(), draw_get_alpha(), draw_get_font(), draw_get_halign(), draw_get_valign(), draw_get_circle_precision(), draw_get_lighting(), draw_get_swf_aa_level(), application_surface_is_enabled(),
            draw_get_enable_skeleton_blendmodes(), layer_is_draw_depth_forced()];
    });
    gmt_check("set.defaults.game", function() {
        return [game_get_speed(gamespeed_fps), gmt_nums([game_get_speed(gamespeed_microseconds)]), room_speed, window_get_caption(), window_get_fullscreen(), display_get_gui_width() > 0, window_has_focus() || true, window_get_cursor(), cursor_sprite,
            keyboard_key, keyboard_lastkey, keyboard_string, mouse_button, mouse_lastbutton, health, lives, score, debug_mode, os_get_language() != "", device_mouse_x(3), gamepad_get_device_count() > 0,
            gamepad_get_axis_deadzone(0), gamepad_get_button_threshold(0)];
    });
    gmt_check("set.defaults.audio", function() {
        return [audio_get_master_gain(0), audio_get_listener_count(), audio_channel_num(32), audio_system_is_available(), audio_get_master_gain(1)];
    });
    gmt_check("set.defaults.other", function() {
        return [http_get_connect_timeout(), font_add_get_enable_aa(), scheduler_resolution_get(), display_get_sleep_margin(),  // (http_get_request_crossorigin takes GameMaker's macOS runner down)
            texture_is_ready(sprite_get_texture(spr_box, 0))];
    });
    gmt_check("set.gpu_state_map", function() {
        var _m = gpu_get_state(), _k = ds_map_keys_to_array(_m), _r = [];
        array_sort(_k, true);
        for (var _i = 0; _i < array_length(_k); _i++) array_push(_r, _k[_i], _m[? _k[_i]]);
        ds_map_destroy(_m);
        return _r;
    });
    gmt_check("set.gpu_state_back", function() {
        gpu_push_state(); gpu_set_blendmode(bm_add); gpu_set_cullmode(cull_clockwise); gpu_set_texfilter(true); gpu_set_alphatestref(77); gpu_set_colorwriteenable(true, false, true, false);
        var _m = gpu_get_state(); gpu_pop_state();
        var _r = [gpu_get_blendmode(), gpu_get_cullmode(), gpu_get_colorwriteenable()];
        gpu_push_state(); gpu_set_state(_m); array_push(_r, gpu_get_blendmode(), gpu_get_cullmode(), gpu_get_texfilter(), gpu_get_alphatestref(), gpu_get_colorwriteenable()); gpu_pop_state();
        ds_map_destroy(_m);
        return _r;
    });
    gmt_check("set.gpu_modes", function() {
        var _r = [], _modes = [bm_normal, bm_add, bm_subtract, bm_max, bm_min, bm_reverse_subtract];
        gpu_push_state();
        for (var _i = 0; _i < 6; _i++) { gpu_set_blendmode(_modes[_i]); array_push(_r, _modes[_i], gpu_get_blendmode(), gpu_get_blendmode_ext(), gpu_get_blendequation()); }
        gpu_set_blendmode_ext(bm_dest_alpha, bm_inv_src_colour); array_push(_r, gpu_get_blendmode(), gpu_get_blendmode_ext_sepalpha());
        gpu_set_blendmode_ext_sepalpha(bm_one, bm_zero, bm_dest_colour, bm_src_alpha_sat); array_push(_r, gpu_get_blendmode_ext_sepalpha());
        gpu_set_blendequation(bm_eq_max); array_push(_r, gpu_get_blendequation(), gpu_get_blendequation_sepalpha());
        gpu_set_fog(true, c_red, 10, 20); array_push(_r, gpu_get_fog());
        gpu_pop_state();
        return _r;
    });
    gmt_check("set.back", function() {
        var _r = [];
        gesture_double_tap_time(0.5); array_push(_r, gesture_get_double_tap_time()); gesture_double_tap_time(0.16);
        gamepad_set_axis_deadzone(0, 0.3); array_push(_r, gmt_nums([gamepad_get_axis_deadzone(0)]));
        draw_set_circle_precision(33); array_push(_r, draw_get_circle_precision()); draw_set_circle_precision(200); array_push(_r, draw_get_circle_precision()); draw_set_circle_precision(2); array_push(_r, draw_get_circle_precision()); draw_set_circle_precision(24);
        draw_set_alpha(3); array_push(_r, draw_get_alpha()); draw_set_alpha(1);
        audio_set_master_gain(0, 0.5); array_push(_r, audio_get_master_gain(0)); audio_set_master_gain(0, 1);
        window_set_caption("abc"); array_push(_r, window_get_caption());
        game_set_speed(30, gamespeed_fps); array_push(_r, room_speed, game_get_speed(gamespeed_fps), gmt_nums([game_get_speed(gamespeed_microseconds)])); game_set_speed(10000, gamespeed_microseconds); array_push(_r, game_get_speed(gamespeed_fps)); game_set_speed(60, gamespeed_fps);
        http_set_connect_timeout(5000); array_push(_r, http_get_connect_timeout());
        return _r;
    });
    gmt_check("set.highscores", function() {
        highscore_clear(); highscore_add("ann", 50); highscore_add("bob", 70); highscore_add("cy", 50);
        var _r = [highscore_name(1), highscore_value(1), highscore_name(2), highscore_name(3), highscore_name(4), highscore_value(4), highscore_name(10), highscore_value(11)];
        highscore_clear(); array_push(_r, highscore_name(1), highscore_value(1));
        return _r;
    });
    gmt_check("set.cameras", function() {
        var _c = camera_create(), _r = [camera_get_view_x(_c), camera_get_view_width(_c), camera_get_view_angle(_c), camera_get_view_speed_x(_c), camera_get_view_border_x(_c), camera_get_view_target(_c), camera_get_begin_script(_c), camera_get_update_script(_c)];
        camera_destroy(_c);
        _c = camera_create_view(10, 20, 300, 200, 15, obj_base, 1, 2, 30, 40);
        array_push(_r, camera_get_view_x(_c), camera_get_view_y(_c), camera_get_view_width(_c), camera_get_view_height(_c), camera_get_view_angle(_c), object_get_name(camera_get_view_target(_c)), camera_get_view_speed_y(_c), camera_get_view_border_y(_c),
            gmt_nums(camera_get_view_mat(_c)), gmt_nums(camera_get_proj_mat(_c)));
        var _d = camera_create(); camera_copy_transforms(_d, _c); array_push(_r, camera_get_view_x(_d), camera_get_view_width(_d), gmt_nums(camera_get_view_mat(_d)));
        camera_set_view_pos(_c, -5, 6.5); camera_set_view_size(_c, 100, 50); camera_set_view_angle(_c, 0); array_push(_r, gmt_nums(camera_get_view_mat(_c)), gmt_nums(camera_get_proj_mat(_c)));
        camera_set_update_script(_c, gmt_world_noop); array_push(_r, camera_get_update_script(_c) == gmt_world_noop); 
        camera_destroy(_c); camera_destroy(_d);
        return _r;
    });
    gmt_check("set.views", function() {
        return [view_enabled, view_current, view_visible[0], view_wport[0], view_hport[0], view_xport[1], view_surface_id[0], view_get_visible(1), view_get_wport(0), camera_get_active() == view_camera[0], camera_get_default() != -1, view_camera[0] != -1];
    });
    gmt_check("small.grids", function() {
        var _g = ds_grid_create(3, 2), _h = ds_grid_create(2, 2), _r = [];
        ds_grid_set_region(_g, 0, 0, 2, 1, 3); _g[# 1, 1] = 5; ds_grid_set_region(_h, 0, 0, 1, 1, 2); _h[# 1, 1] = 0;
        ds_grid_multiply_region(_g, 1, 0, 2, 1, 2); 
        for (var _i = 0; _i < 6; _i++) array_push(_r, _g[# _i % 3, _i div 3]);
        var _m = mp_grid_create(0, 0, 3, 2, 10, 10); mp_grid_add_cell(_m, 1, 0); mp_grid_to_ds_grid(_m, _g);
        for (var _i = 0; _i < 6; _i++) array_push(_r, _g[# _i % 3, _i div 3]);
        mp_grid_destroy(_m); ds_grid_destroy(_g); ds_grid_destroy(_h);
        return _r;
    });
    gmt_check("small.buffers", function() {
        var _b = buffer_create(16, buffer_fixed, 1), _r = [buffer_get_used_size(_b)];
        for (var _i = 0; _i < 5; _i++) buffer_write(_b, buffer_u8, _i + 1);
        array_push(_r, buffer_get_used_size(_b), buffer_tell(_b)); buffer_set_used_size(_b, 9); array_push(_r, buffer_get_used_size(_b), buffer_get_size(_b), buffer_tell(_b));
        var _c = buffer_create(16, buffer_fixed, 1); buffer_fill(_c, 0, buffer_u8, 9, 16); buffer_copy_stride(_b, 0, 1, 2, 3, _c, 1, 4);
        for (var _i = 0; _i < 16; _i++) array_push(_r, buffer_peek(_c, _i, buffer_u8));
        buffer_poke(_b, 12, buffer_u8, 3); array_push(_r, buffer_get_used_size(_b)); buffer_seek(_b, buffer_seek_start, 14); array_push(_r, buffer_get_used_size(_b));
        buffer_delete(_b); buffer_delete(_c);
        return _r;
    });
    gmt_check("small.grow", function() {
        var _b = buffer_create(4, buffer_grow, 1), _r = [buffer_get_used_size(_b)];
        repeat (3) buffer_write(_b, buffer_u32, 7); array_push(_r, buffer_get_used_size(_b), buffer_get_size(_b)); buffer_resize(_b, 6); array_push(_r, buffer_get_used_size(_b), buffer_get_size(_b), buffer_tell(_b));
        buffer_delete(_b);
        return _r;
    });
    gmt_check("small.secure", function() {
        var _m = ds_map_create(); _m[? "a"] = 5; _m[? "b"] = "text";
        ds_map_secure_save(_m, "secure.bin"); var _n = ds_map_secure_load("secure.bin"), _r = [ds_map_size(_n), _n[? "a"], _n[? "b"]];
        var _b = buffer_create(1, buffer_grow, 1); ds_map_secure_save_buffer(_m, _b); array_push(_r, buffer_get_size(_b) > 1, buffer_tell(_b) > 0);
        var _o = ds_map_secure_load_buffer(_b); array_push(_r, _o[? "b"]);
        buffer_delete(_b); ds_map_destroy(_m); ds_map_destroy(_n); ds_map_destroy(_o); file_delete("secure.bin");
        return _r;
    });
    gmt_check("small.vertex", function() {
        vertex_format_begin(); vertex_format_add_position(); vertex_format_add_colour(); vertex_format_add_texcoord(); var _f = vertex_format_end(), _i = vertex_format_get_info(_f), _n = struct_get_names(_i); array_sort(_n, true);
        var _e = struct_get_names(_i.elements[0]); array_sort(_e, true);
        var _r = [_n, _i.stride, _i.num_elements, _e, _i.elements[1].usage, _i.elements[1].type, _i.elements[1].size, _i.elements[1].offset], _v = vertex_create_buffer();
        vertex_begin(_v, _f); vertex_position(_v, 1, 2); vertex_colour(_v, c_red, 0.5); vertex_texcoord(_v, 0.25, 0.75); vertex_end(_v);
        array_push(_r, vertex_get_number(_v), vertex_get_buffer_size(_v), vertex_buffer_exists(_v), vertex_format_exists(_f));
        var _b = buffer_create_from_vertex_buffer(_v, buffer_fixed, 1); for (var _k = 0; _k < 5; _k++) array_push(_r, buffer_peek(_b, _k * 4, buffer_u32));
        var _c = buffer_create(30, buffer_fixed, 1); buffer_copy_from_vertex_buffer(_v, 0, 1, _c, 4); array_push(_r, buffer_peek(_c, 4, buffer_f32), buffer_peek(_c, 0, buffer_f32));
        vertex_delete_buffer(_v); vertex_format_delete(_f); array_push(_r, vertex_buffer_exists(_v), vertex_format_exists(_f));
        buffer_delete(_b); buffer_delete(_c);
        return _r;
    });
    gmt_check("small.particles", function() {
        var _p = part_system_create(), _t = part_type_create(), _e = part_emitter_create(_p);
        part_system_position(_p, 5, 6); part_system_angle(_p, 30); part_type_shape(_t, pt_shape_star); part_type_size(_t, 1, 2, 0.5, 0.25); part_type_life(_t, 10, 20); part_type_speed(_t, 1, 3, 0.1, 0); part_type_direction(_t, 90, 100, 1, 2);
        part_type_colour2(_t, c_red, c_blue); part_type_alpha3(_t, 1, 0.5, 0); part_type_gravity(_t, 0.2, 270); part_type_orientation(_t, 0, 45, 1, 0, true); part_type_blend(_t, true);
        part_emitter_region(_p, _e, 1, 2, 3, 4, ps_shape_ellipse, ps_distr_gaussian); part_emitter_stream(_p, _e, _t, 3);
        var _i = part_system_get_info(_p), _skip = ["name", "ind", "id"];
        var _r = [gmt_fields(_i, _skip), array_length(_i.emitters) > 0 ? gmt_fields(_i.emitters[0], _skip) : 0, part_type_exists(_t), part_emitter_exists(_p, _e), part_particles_count(_p)];
        part_particles_create(_p, 10, 10, _t, 12); part_emitter_burst(_p, _e, _t, 5); array_push(_r, part_particles_count(_p)); part_system_update(_p); array_push(_r, part_particles_count(_p)); part_particles_clear(_p); array_push(_r, part_particles_count(_p));
        part_type_destroy(_t); part_system_destroy(_p); array_push(_r, part_system_exists(_p), part_type_exists(_t));
        return _r;
    });
    gmt_check("small.sprites", function() {
        var _r = [];
        for (var _i = 0; _i < 12; _i++) if (sprite_exists(_i) && sprite_get_name(_i) != "") array_push(_r, sprite_get_name(_i), sprite_get_width(_i), sprite_get_height(_i), sprite_get_number(_i), sprite_get_xoffset(_i), sprite_get_yoffset(_i),
            sprite_get_bbox_left(_i), sprite_get_bbox_top(_i), sprite_get_bbox_right(_i), sprite_get_bbox_bottom(_i), sprite_get_bbox_mode(_i), sprite_get_speed(_i), sprite_get_speed_type(_i), sprite_get_tpe(_i, 0) >= 0);
        return _r;
    });
    gmt_check("small.sprite_info", function() {
        var _i = sprite_get_info(spr_frames), _r = [gmt_fields(_i, ["texture"])];
        for (var _k = 0; _k < 3; _k++) array_push(_r, gmt_fields(_i.frames[_k], ["texture", "x", "y"]));
        array_push(_r, gmt_fields(sprite_get_info(spr_nine), ["texture"]), gmt_fields(sprite_get_info(spr_rot), ["texture"]));
        return _r;
    });
    gmt_check("small.nine", function() {
        var _n = sprite_get_nineslice(spr_nine), _r = [_n.enabled, _n.left, _n.top, _n.right, _n.bottom, _n.tilemode, sprite_get_nineslice(spr_box).enabled], _c = sprite_nineslice_create();
        array_push(_r, _c.enabled, _c.left, _c.tilemode, instanceof(_c));
        return _r;
    });
    gmt_check("small.assets", function() {
        return [asset_get_type(spr_box), asset_get_type(obj_base), asset_get_type(rm_draw), asset_get_type("gmt_settings"), asset_get_type("nothing"), array_get(asset_get_ids(asset_tiles), 0) == ts_tiles, array_length(asset_get_ids(asset_sprite)), array_length(asset_get_ids(asset_object)),
            asset_get_tags(spr_box), asset_has_tags(spr_box, "x"), asset_add_tags(spr_box, "x"), asset_get_tags(spr_box), tag_get_assets("x"), asset_remove_tags(spr_box, "x"), asset_get_tags(spr_box)];
    });
    gmt_check("small.extension", function() { return [extension_exists("none"), extension_get_version("none"), extension_get_option_count("none"), extension_get_options("none"), extension_get_option_value("none", "a")]; });
    gmt_check("small.url", function() { return [url_get_domain(), clipboard_has_text() || true, code_is_compiled(), environment_get_variable("GMTEST_NOT_SET"), parameter_string(500)]; });
}

function gmt_world_noop() {}
