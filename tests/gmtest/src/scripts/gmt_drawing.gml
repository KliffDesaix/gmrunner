// Drawing, read back pixel by pixel. gmt_pic draws on a small surface and gives a letter per
// pixel, row by row, with the colour (rrggbbaa) of each letter after it.
// (Errors are passed on by hand: GameMaker 2022 runs a "finally" twice for them, and then loses some.)
function gmt_pic(_w, _h, _func, _colour = c_black, _alpha = 0) {
    var _s = surface_create(_w, _h), _b = buffer_create(_w * _h * 4, buffer_fixed, 1);
    surface_set_target(_s);
    draw_clear_alpha(_colour, _alpha);
    var _error = undefined;
    try { _func(); } catch (_e) { _error = _e; }
    surface_reset_target();
    gpu_set_blendmode(bm_normal); gpu_set_blendenable(true); gpu_set_colorwriteenable(true, true, true, true); gpu_set_alphatestenable(false); gpu_set_texfilter(false); gpu_set_texrepeat(false);
    gpu_set_fog(false, c_black, 0, 1); gmt_if_there(function() { gpu_set_blendequation(bm_eq_add); }); gpu_set_ztestenable(false); gpu_set_zwriteenable(false); gpu_set_cullmode(cull_noculling);
    draw_set_colour(c_white); draw_set_alpha(1); draw_set_halign(fa_left); draw_set_valign(fa_top); matrix_set(matrix_world, matrix_build_identity());
    if (!is_undefined(_error)) { surface_free(_s); buffer_delete(_b); throw _error; }
    buffer_get_surface(_b, _s, 0);
    surface_free(_s);
    return gmt_pic_text(_b, _w, _h);
}

function gmt_pic_text(_b, _w, _h) {
    var _letters = ".abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789", _colours = [0], _rows = "";
    var _digits = "0123456789abcdef";
    for (var _y = 0; _y < _h; _y++) {
        for (var _x = 0; _x < _w; _x++) {
            var _c = 0, _p = (_y * _w + _x) * 4;
            for (var _k = 0; _k < 4; _k++) _c = _c * 256 + buffer_peek(_b, _p + _k, buffer_u8);
            var _n = 0;
            while (_n < array_length(_colours) && _colours[_n] != _c) _n++;
            if (_n == array_length(_colours)) array_push(_colours, _c);
            _rows += _n < 63 ? string_char_at(_letters, _n + 1) : "+";
        }
        _rows += "/";
    }
    buffer_delete(_b);
    for (var _i = 1; _i < min(63, array_length(_colours)); _i++) {
        var _hex = "", _v = _colours[_i];
        repeat (8) { _hex = string_char_at(_digits, _v % 16 + 1) + _hex; _v = _v div 16; }
        _rows += " " + string_char_at(_letters, _i + 1) + _hex;
    }
    return _rows;
}

function gmt_drawing() {
    gmt_draw_sprites();
    gmt_draw_blending();
    gmt_draw_shapes();
    gmt_draw_text();
    gmt_draw_surfaces();
    gmt_draw_copies();
    gmt_draw_world();
}

function gmt_draw_sprites() {
    gmt_check("draw.sprite.plain", function() { return gmt_pic(20, 20, function() { draw_sprite(spr_box, 0, 2, 3); }); });
    gmt_check("draw.sprite.half", function() { return gmt_pic(20, 20, function() { draw_sprite(spr_box, 0, 1.5, 2.5); draw_sprite(spr_white, 0, 0.25, 0.75); }); });
    gmt_check("draw.sprite.frames", function() { return gmt_pic(40, 8, function() { for (var _i = 0; _i < 5; _i++) draw_sprite(spr_frames, _i * 1.4 - 1, _i * 8, 0); }); });
    gmt_check("draw.sprite.ext", function() { return gmt_pic(24, 24, function() { draw_sprite_ext(spr_mid, 0, 12, 12, 1.5, 0.75, 90, c_yellow, 0.5); }); });
    gmt_check("draw.sprite.angle", function() { return gmt_pic(24, 24, function() { draw_sprite_ext(spr_mid, 0, 12, 12, 1, 1, 30, c_white, 1); }); });
    gmt_check("draw.sprite.mirror", function() { return gmt_pic(24, 24, function() { draw_sprite_ext(spr_box, 0, 20, 2, -1, 1, 0, c_white, 1); }); });
    gmt_check("draw.sprite.part", function() { return gmt_pic(24, 24, function() { draw_sprite_part(spr_box, 0, 4, 5, 8, 7, 1, 2); draw_sprite_part(spr_box, 0, 12, 12, 10, 10, 12, 12); }); });
    gmt_check("draw.sprite.part_ext", function() { return gmt_pic(24, 24, function() { draw_sprite_part_ext(spr_box, 0, 4, 5, 8, 7, 1, 2, 2, 1.5, c_white, 0.75); }); });
    gmt_check("draw.sprite.stretched", function() { return gmt_pic(24, 24, function() { draw_sprite_stretched(spr_box, 0, 1, 1, 22, 10); draw_sprite_stretched_ext(spr_mid, 0, 1, 13, 9, 9, c_aqua, 0.5); }); });
    gmt_check("draw.sprite.tiled", function() { return gmt_pic(40, 24, function() { draw_sprite_tiled(spr_box, 0, 3, 5); }); });
    gmt_check("draw.sprite.tiled_ext", function() { return gmt_pic(30, 24, function() { draw_sprite_tiled_ext(spr_mid, 0, 3, 5, 0.5, 0.5, c_white, 1); }); });
    gmt_check("draw.sprite.general", function() { return gmt_pic(24, 24, function() { draw_sprite_general(spr_box, 0, 2, 2, 10, 12, 4, 6, 1.5, 1, 0, c_red, c_white, c_blue, c_lime, 1); }); });
    gmt_check("draw.sprite.pos", function() { return gmt_pic(24, 24, function() { draw_sprite_pos(spr_box, 0, 2, 2, 20, 4, 22, 20, 0, 18, 1); }); });
    gmt_check("draw.sprite.nine", function() { return gmt_pic(40, 30, function() { draw_sprite_stretched(spr_nine, 0, 1, 1, 36, 28); }); });
    gmt_check("draw.sprite.nine_ext", function() { return gmt_pic(50, 30, function() { draw_sprite_ext(spr_nine, 0, 1, 1, 2, 0.5, 0, c_white, 1); draw_sprite_ext(spr_nine, 0, 1, 15, 0.25, 0.25, 0, c_white, 1); draw_sprite(spr_nine, 0, 26, 14); }); });
    gmt_check("draw.sprite.alpha", function() { return gmt_pic(8, 8, function() { draw_sprite(spr_alpha, 0, 0, 0); }); });
    gmt_check("draw.sprite.alpha_opaque", function() { return gmt_pic(8, 4, function() { draw_sprite(spr_alpha, 0, 0, 0); }, c_blue, 1); });
    gmt_check("draw.sprite.outside", function() { return gmt_pic(16, 16, function() { draw_sprite(spr_box, 0, -4, -6); draw_sprite(spr_box, 0, 13, 13); draw_sprite(-1, 0, 5, 5); }); });
    gmt_check("draw.sprite.filtered", function() { return gmt_pic(24, 12, function() { gpu_set_texfilter(true); draw_sprite_ext(spr_box, 0, 0, 0, 1.5, 0.75, 0, c_white, 1); }); });
    gmt_check("draw.sprite.duplicate", function() {
        var _c = sprite_duplicate(spr_frames), _r = [sprite_get_number(_c)];
        sprite_merge(_c, spr_letters); array_push(_r, sprite_get_number(_c));
        global.copy = _c; array_push(_r, gmt_pic(48, 8, function() { for (var _i = 0; _i < 6; _i++) draw_sprite(global.copy, _i, _i * 8, 0); }));
        sprite_assign(_c, spr_box); array_push(_r, sprite_get_width(_c), sprite_get_number(_c));
        sprite_delete(_c); array_push(_r, sprite_exists(_c));
        return _r;
    });
    gmt_check("draw.sprite.alpha_from", function() {
        global.copy = sprite_duplicate(spr_white); var _t = sprite_duplicate(spr_box);
        sprite_set_alpha_from_sprite(_t, spr_box); var _r = [];
        sprite_delete(global.copy); global.copy = _t; array_push(_r, gmt_pic(16, 16, function() { gpu_set_blendenable(false); draw_sprite(global.copy, 0, 0, 0); }));
        sprite_delete(_t);
        return _r;
    });
}

function gmt_draw_blending() {
    global.blends = [bm_normal, "normal", bm_add, "add", bm_subtract, "subtract", bm_max, "max"];
    if (gmt_since(2023)) array_push(global.blends, bm_min, "min", bm_reverse_subtract, "reverse");
    for (var _i = 0; _i < array_length(global.blends); _i += 2) {
        global.blend = global.blends[_i];
        gmt_check("draw.blend." + global.blends[_i + 1], function() {
            return [gmt_pic(8, 1, function() { gpu_set_blendmode(global.blend); draw_sprite(spr_alpha, 0, 0, 0); }, make_colour_rgb(60, 100, 200), 0.6),
                    gmt_pic(4, 4, function() { gpu_set_blendmode(global.blend); draw_sprite_ext(spr_white, 0, 0, 0, 1, 1, 0, make_colour_rgb(100, 50, 20), 0.4); }, make_colour_rgb(60, 100, 200), 1)];
        });
    }
    global.factors = [bm_zero, bm_one, bm_src_colour, bm_inv_src_colour, bm_src_alpha, bm_inv_src_alpha, bm_dest_alpha, bm_inv_dest_alpha, bm_dest_colour, bm_inv_dest_colour, bm_src_alpha_sat];
    gmt_check("draw.blend.factors", function() {
        var _r = "";
        for (global.src = 0; global.src < 11; global.src++) for (global.dest = 0; global.dest < 10; global.dest++)
            _r += string_delete(gmt_pic(1, 1, function() { gpu_set_blendmode_ext(global.factors[global.src], global.factors[global.dest]);
                draw_sprite_ext(spr_white, 0, 0, 0, 1, 1, 0, make_colour_rgb(200, 100, 30), 0.4); }, make_colour_rgb(60, 100, 200), 0.8), 1, 4) + " ";
        return _r;
    });
    gmt_check("draw.blend.sepalpha", function() { return gmt_pic(2, 2, function() { gpu_set_blendmode_ext_sepalpha(bm_src_alpha, bm_inv_src_alpha, bm_one, bm_one); draw_sprite_ext(spr_white, 0, 0, 0, 1, 1, 0, c_red, 0.4); }, c_blue, 0.3); });
    gmt_check("draw.blend.off", function() { return gmt_pic(8, 1, function() { gpu_set_blendenable(false); draw_sprite(spr_alpha, 0, 0, 0); }, c_blue, 1); });
    gmt_check("draw.blend.colour_mask", function() { return gmt_pic(4, 4, function() { gpu_set_colorwriteenable(true, false, true, false); draw_sprite(spr_white, 0, 0, 0); }, c_black, 0.5); });
    gmt_check("draw.blend.alpha_test", function() { return gmt_pic(8, 1, function() { gpu_set_alphatestenable(true); gpu_set_alphatestref(108); draw_sprite(spr_alpha, 0, 0, 0); }); });
    gmt_check("draw.blend.fog", function() { return gmt_pic(16, 2, function() { gpu_set_fog(true, c_lime, 0, 1); draw_sprite(spr_box, 0, 0, 0); }); });
    gmt_check("draw.blend.equation", function() { return gmt_pic(8, 1, function() { gpu_set_blendequation(bm_eq_subtract); draw_sprite(spr_alpha, 0, 0, 0); }, c_gray, 1); });
    gmt_check("draw.blend.equation_max", function() { return gmt_pic(8, 1, function() { gpu_set_blendequation_sepalpha(bm_eq_max, bm_eq_add); draw_sprite(spr_alpha, 0, 0, 0); }, c_gray, 1); });
    gmt_check("draw.clear", function() { return [gmt_pic(2, 2, function() { draw_clear(c_orange); }), gmt_pic(2, 2, function() { draw_clear_alpha(c_orange, 0.25); }), gmt_pic(2, 2, function() { draw_set_alpha(0.5); draw_clear(c_red); })]; });
}

function gmt_draw_shapes() {
    gmt_check("draw.shape.rectangle", function() { return gmt_pic(20, 20, function() { draw_set_colour(c_red); draw_rectangle(2, 3, 10, 8, false); draw_set_colour(c_lime); draw_rectangle(3, 11, 15, 17, true); draw_point(18, 1); }); });
    gmt_check("draw.shape.rectangle_edges", function() { return gmt_pic(12, 12, function() { draw_rectangle(5, 5, 5, 5, false); draw_rectangle(8, 9, 3, 7, false); draw_rectangle(0.5, 0.5, 2.5, 2.5, false); }); });
    gmt_check("draw.shape.rectangle_colour", function() { return gmt_pic(8, 8, function() { draw_rectangle_colour(1, 1, 6, 6, c_red, c_lime, c_blue, c_white, false); }); });
    gmt_check("draw.shape.lines", function() { return gmt_pic(24, 24, function() { draw_line(1, 1, 20, 1); draw_line(1, 3, 1, 20); draw_line(3, 3, 20, 20); draw_line(22, 3, 14, 22); draw_line(5, 18, 11, 20); }); });
    gmt_check("draw.shape.line_width", function() { return gmt_pic(24, 24, function() { draw_line_width(3, 5, 20, 5, 4); draw_line_width(5, 10, 5, 22, 3); draw_line_width(9, 21, 20, 12, 2); }); });
    gmt_check("draw.shape.line_colour", function() { return gmt_pic(12, 4, function() { draw_line_colour(0, 0, 11, 0, c_red, c_blue); draw_line_width_colour(0, 2, 12, 2, 2, c_white, c_black); }); });
    gmt_check("draw.shape.circle", function() { return gmt_pic(24, 24, function() { draw_circle(11, 11, 8, false); }); });
    gmt_check("draw.shape.circle_outline", function() { return gmt_pic(24, 24, function() { draw_circle(11, 11, 8, true); }); });
    gmt_check("draw.shape.ellipse", function() { return gmt_pic(24, 24, function() { draw_ellipse(2, 5, 20, 14, false); draw_ellipse(2, 16, 20, 22, true); }); });
    gmt_check("draw.shape.triangle", function() { return gmt_pic(24, 24, function() { draw_triangle(2, 2, 20, 5, 6, 20, false); }); });
    gmt_check("draw.shape.triangle_outline", function() { return gmt_pic(24, 24, function() { draw_triangle(2, 2, 20, 5, 6, 20, true); }); });
    gmt_check("draw.shape.roundrect", function() { return gmt_pic(24, 24, function() { draw_roundrect(1, 1, 21, 14, false); }); });
    gmt_check("draw.shape.roundrect_ext", function() { return gmt_pic(24, 24, function() { draw_roundrect_ext(1, 1, 21, 20, 8, 12, false); }); });
    gmt_check("draw.shape.roundrect_outline", function() { return gmt_pic(24, 24, function() { draw_roundrect(1, 1, 21, 14, true); }); });
    gmt_check("draw.shape.arrow", function() { return gmt_pic(24, 24, function() { draw_arrow(2, 12, 20, 12, 8); }); });
    gmt_check("draw.shape.button", function() { return gmt_pic(24, 24, function() { draw_button(1, 1, 20, 9, true); draw_button(1, 12, 20, 21, false); }, c_gray, 1); });
    gmt_check("draw.shape.healthbar", function() { return gmt_pic(30, 24, function() { draw_healthbar(1, 1, 28, 6, 40, c_black, c_red, c_lime, 0, true, true); draw_healthbar(1, 9, 28, 14, 75, c_blue, c_red, c_lime, 1, true, false); draw_healthbar(1, 16, 9, 23, 50, c_blue, c_red, c_lime, 3, false, false); }); });
    gmt_check("draw.shape.rectangle_outlines", function() { return gmt_pic(24, 16, function() { draw_rectangle(9, 12, 2, 3, true); draw_rectangle(12.5, 2.5, 18.25, 6.75, true); draw_rectangle(14, 10, 14, 10, true); draw_rectangle(17, 9, 21, 9, true); }); });
    gmt_check("draw.shape.rectangle_fractions", function() { return gmt_pic(24, 16, function() { draw_rectangle(1.25, 1.75, 6.25, 5.75, false); draw_rectangle(9.5, 1.5, 12, 4, false); draw_rectangle(16.75, 2.25, 20.5, 2.5, false); draw_rectangle(6, 14, 1, 9, false); draw_rectangle(9, 12, 9, 10, false); }); });
    gmt_check("draw.shape.lines_steep", function() { return gmt_pic(24, 24, function() { draw_line(2, 2, 5, 20); draw_line(12, 20, 8, 2); draw_line(20, 4, 12, 7); draw_line(12, 18, 21, 13); draw_line(22, 20, 22, 22); draw_line(20, 22, 15, 22); }); });
    gmt_check("draw.shape.lines_fractions", function() { return gmt_pic(24, 24, function() { draw_line(1.5, 1.5, 9.5, 1.5); draw_line(1.25, 3.75, 9.75, 3.25); draw_line(2.5, 6, 2.5, 12.5); draw_line(5.75, 6.25, 5.25, 12.75); draw_line(12, 12, 12, 12); draw_line(12.5, 2.5, 21.5, 8.5); }); });
    gmt_check("draw.shape.points", function() { return gmt_pic(12, 6, function() { draw_point(1, 1); draw_point(3.5, 1.5); draw_point(5.25, 1.75); draw_point_colour(7.75, 1.25, c_red); draw_point(0, 4); draw_point(11, 5); }); });
    gmt_check("draw.shape.circles_small", function() { return gmt_pic(24, 12, function() { draw_circle(3, 3, 1, false); draw_circle(8.5, 3.5, 2, false); draw_circle(14, 4, 3, true); draw_circle(20.5, 4.5, 2.5, true); draw_circle_colour(6, 9, 2, c_red, c_blue, false); }); });
    gmt_check("draw.shape.primitives", function() {
        return gmt_pic(24, 24, function() {
            draw_primitive_begin(pr_trianglelist); draw_vertex(1, 1); draw_vertex(10, 1); draw_vertex(1, 10); draw_primitive_end();
            draw_primitive_begin(pr_trianglestrip); draw_vertex_colour(12, 1, c_red, 1); draw_vertex_colour(22, 1, c_red, 1); draw_vertex_colour(12, 8, c_red, 1); draw_vertex_colour(22, 8, c_red, 0.5); draw_primitive_end();
            draw_primitive_begin(pr_trianglefan); draw_vertex_colour(5, 17, c_blue, 1); draw_vertex_colour(1, 12, c_blue, 1); draw_vertex_colour(10, 12, c_blue, 1); draw_vertex_colour(10, 22, c_blue, 1); draw_primitive_end();
            draw_primitive_begin(pr_linestrip); draw_vertex(13, 12); draw_vertex(21, 12); draw_vertex(21, 20); draw_primitive_end();
            draw_primitive_begin(pr_pointlist); draw_vertex(13, 20); draw_vertex(15, 22); draw_primitive_end();
        });
    });
    gmt_check("draw.shape.textured", function() {
        return gmt_pic(20, 20, function() {
            var _t = sprite_get_texture(spr_box, 0), _u = sprite_get_uvs(spr_box, 0);
            draw_primitive_begin_texture(pr_trianglestrip, _t); draw_vertex_texture(1, 1, _u[0], _u[1]); draw_vertex_texture(17, 1, _u[2], _u[1]); draw_vertex_texture(1, 17, _u[0], _u[3]); draw_vertex_texture_colour(17, 17, _u[2], _u[3], c_red, 1); draw_primitive_end();
        });
    });
    gmt_check("draw.shape.vertex_buffer", function() {
        return gmt_pic(12, 12, function() {
            vertex_format_begin(); vertex_format_add_position(); vertex_format_add_colour(); vertex_format_add_texcoord(); var _f = vertex_format_end(), _v = vertex_create_buffer();
            vertex_begin(_v, _f);
            var _p = [1, 1, 9, 1, 1, 9];
            for (var _i = 0; _i < 6; _i += 2) { vertex_position(_v, _p[_i], _p[_i + 1]); vertex_colour(_v, c_aqua, 1); vertex_texcoord(_v, 0, 0); }
            vertex_end(_v); vertex_submit(_v, pr_trianglelist, -1); matrix_set(matrix_world, matrix_build(11, 11, 0, 0, 0, 180, 0.5, 0.5, 1)); vertex_submit(_v, pr_trianglelist, -1);
            vertex_delete_buffer(_v); vertex_format_delete(_f);
        });
    });
}

function gmt_draw_text() {
    global.font = font_add_sprite_ext(spr_letters, "ABC", true, 2);
    draw_set_font(global.font);
    gmt_check("draw.text.sizes", function() {
        return [string_width("ABC"), string_height("ABC"), string_width("A B"), string_width("AXB"), string_height("A\nB\nC"), string_width("A\nBC"), string_width_ext("A B C A B C", 12, 20), string_height_ext("A B C A B C", 12, 20), string_height_ext("AAAAAAAA", -1, 20), string_width(""), string_height("")];
    });
    gmt_check("draw.text.plain", function() { return gmt_pic(40, 24, function() { draw_text(1, 1, "AB CA"); draw_text(3, 12, "C\nB"); }); });
    gmt_check("draw.text.aligned", function() { return gmt_pic(40, 30, function() { draw_set_halign(fa_center); draw_text(20, 0, "ABC\nA"); draw_set_halign(fa_right); draw_set_valign(fa_bottom); draw_set_colour(c_red); draw_text(39, 29, "BC\nA"); draw_set_valign(fa_middle); draw_set_colour(c_lime); draw_text(10, 20, "A"); }); });
    gmt_check("draw.text.ext", function() { return gmt_pic(30, 34, function() { draw_text_ext(0, 0, "A B C AB", 11, 20); }); });
    gmt_check("draw.text.transformed", function() { return gmt_pic(40, 30, function() { draw_text_transformed(1, 1, "AB", 2, 1.5, 0); draw_text_transformed(30, 28, "C", 1, 1, 90); }); });
    gmt_check("draw.text.colour", function() { return gmt_pic(20, 10, function() { draw_text_colour(1, 1, "BC", c_red, c_lime, c_blue, c_white, 0.5); }); });
    gmt_check("draw.text.alpha", function() { return gmt_pic(12, 8, function() { draw_set_alpha(0.5); draw_set_colour(c_fuchsia); draw_text(0, 0, "C"); }); });
    global.font2 = font_add_sprite(spr_letters, ord("A"), false, 1);
    gmt_check("draw.text.fixed", function() { draw_set_font(global.font2); return [string_width("ABC"), string_width("A A"), string_height("A"), gmt_pic(32, 10, function() { draw_text(1, 1, "A BC"); })]; });
    gmt_check("draw.text.font_info", function() {
        var _i = font_get_info(global.font2);
        return [gmt_fields(_i, ["texture", "spriteIndex", "glyphs"]), gmt_fields(_i.glyphs[$ "B"]), _i.spriteIndex == spr_letters, font_get_first(global.font2), font_get_last(global.font2), font_get_size(global.font2), font_get_bold(global.font2)];
    });
    draw_set_font(-1);
    gmt_check("draw.text.default", function() { return [string_width("Hello, World"), string_height("Hello"), string_width("iiii"), string_width("WWWW"), string_height("a\nb"), string_width_ext("one two three four", -1, 60), string_height_ext("one two three four", -1, 60)]; });
    gmt_check("draw.text.default_picture", function() { return gmt_pic(40, 20, function() { draw_text(1, 1, "Hi 8"); }, c_black, 1); });
    font_delete(global.font); font_delete(global.font2);
}

function gmt_draw_surfaces() {
    global.surf = surface_create(16, 12);
    surface_set_target(global.surf); draw_clear_alpha(c_black, 0); draw_sprite(spr_box, 0, 0, 0); draw_sprite_ext(spr_white, 0, 6, 4, 1, 1, 0, c_yellow, 0.5); surface_reset_target();
    gmt_check("draw.surface.get", function() {
        return [surface_exists(global.surf), surface_get_width(global.surf), surface_get_height(global.surf), surface_get_format(global.surf) == surface_rgba8unorm, surface_getpixel(global.surf, 2, 2), surface_getpixel_ext(global.surf, 2, 2), surface_getpixel(global.surf, 7, 5), surface_getpixel_ext(global.surf, 7, 5), surface_getpixel_ext(global.surf, 90, 5),
            surface_get_target() == application_surface, surface_get_depth_disable(), surface_has_depth(global.surf), surface_exists(-1), surface_exists(9999)];
    });
    gmt_check("draw.surface.draw", function() { return gmt_pic(20, 16, function() { draw_surface(global.surf, 2, 3); }); });
    gmt_check("draw.surface.ext", function() { return gmt_pic(24, 24, function() { draw_surface_ext(global.surf, 20, 4, 0.5, 1.5, 270, c_white, 0.5); }); });
    gmt_check("draw.surface.part", function() { return gmt_pic(24, 24, function() { draw_surface_part(global.surf, 4, 2, 8, 8, 1, 1); draw_surface_part_ext(global.surf, 6, 4, 6, 6, 10, 10, 2, 2, c_aqua, 1); }); });
    gmt_check("draw.surface.stretched", function() { return gmt_pic(24, 24, function() { draw_surface_stretched(global.surf, 1, 1, 20, 8); draw_surface_stretched_ext(global.surf, 1, 12, 8, 10, c_red, 1); }); });
    gmt_check("draw.surface.tiled", function() { return gmt_pic(24, 20, function() { draw_surface_tiled(global.surf, 5, 5); }); });
    gmt_check("draw.surface.general", function() { return gmt_pic(20, 16, function() { draw_surface_general(global.surf, 2, 2, 10, 8, 3, 3, 1.5, 1, 0, c_white, c_white, c_red, c_red, 1); }); });
    gmt_check("draw.surface.copy", function() {
        global.onto = surface_create(20, 16); surface_set_target(global.onto); draw_clear_alpha(c_blue, 0.5); surface_reset_target();
        surface_copy(global.onto, 3, 2, global.surf); surface_copy_part(global.onto, 0, 10, global.surf, 4, 4, 8, 5);
        var _r = gmt_pic(20, 16, function() { gpu_set_blendenable(false); draw_surface(global.onto, 0, 0); });
        surface_resize(global.onto, 30, 8); _r += string(surface_get_width(global.onto)); surface_free(global.onto); _r += string(surface_exists(global.onto));
        return _r;
    });
    gmt_check("draw.surface.nested", function() {
        return gmt_pic(12, 12, function() {
            draw_sprite(spr_white, 0, 0, 0); var _s = surface_create(4, 4);
            surface_set_target(_s); draw_clear(c_red); surface_reset_target();
            draw_sprite(spr_white, 0, 8, 8); draw_surface(_s, 4, 4); surface_free(_s);
        });
    });
    gmt_check("draw.surface.sprite", function() {
        var _s = sprite_create_from_surface(global.surf, 2, 2, 12, 8, false, false, 3, 1), _r = [sprite_get_width(_s), sprite_get_height(_s), sprite_get_xoffset(_s), sprite_get_number(_s), sprite_get_bbox_right(_s)];
        sprite_add_from_surface(_s, global.surf, 0, 0, 12, 8, false, false); array_push(_r, sprite_get_number(_s)); global.copy = _s;
        array_push(_r, gmt_pic(28, 10, function() { draw_sprite(global.copy, 0, 3, 1); draw_sprite(global.copy, 1, 18, 1); }));
        sprite_delete(_s);
        return _r;
    });
    gmt_check("draw.surface.removeback", function() {
        var _s = surface_create(8, 8); surface_set_target(_s); draw_clear(c_red); draw_sprite(spr_white, 0, 2, 2); surface_reset_target();
        global.copy = sprite_create_from_surface(_s, 0, 0, 8, 8, true, false, 0, 0); surface_free(_s);
        var _r = gmt_pic(8, 8, function() { draw_sprite(global.copy, 0, 0, 0); }); sprite_delete(global.copy);
        return _r;
    });
    gmt_check("draw.surface.save", function() {
        surface_save(global.surf, "surf.png"); surface_save_part(global.surf, "part.png", 4, 4, 8, 6); global.copy = sprite_add("part.png", 1, false, false, 0, 0);
        var _r = [file_exists("surf.png"), sprite_get_width(global.copy), sprite_get_height(global.copy), gmt_pic(8, 6, function() { gpu_set_blendenable(false); draw_sprite(global.copy, 0, 0, 0); })]; sprite_delete(global.copy);
        sprite_save(spr_box, 0, "box.png"); sprite_save_strip(spr_frames, "strip.png"); global.copy = sprite_add("strip.png", 3, false, false, 1, 2);
        array_push(_r, sprite_get_width(global.copy), sprite_get_number(global.copy), sprite_get_xoffset(global.copy), gmt_pic(24, 8, function() { for (var _i = 0; _i < 3; _i++) draw_sprite(global.copy, _i, 1 + 8 * _i, 2); })); sprite_delete(global.copy);
        file_delete("surf.png"); file_delete("part.png"); file_delete("box.png"); file_delete("strip.png");
        return _r;
    });
    gmt_check("draw.surface.set_buffer", function() {
        var _b = buffer_create(4 * 4 * 2, buffer_fixed, 1); for (var _i = 0; _i < 32; _i++) buffer_write(_b, buffer_u8, _i * 8); global.onto = surface_create(4, 2); buffer_set_surface(_b, global.onto, 0); buffer_delete(_b);
        var _r = gmt_pic(4, 2, function() { gpu_set_blendenable(false); draw_surface(global.onto, 0, 0); }); surface_free(global.onto);
        return _r;
    });
    gmt_check("draw.surface.formats", function() {
        var _r = [], _f = [surface_rgba8unorm, surface_rgba4unorm, surface_r8unorm, surface_rg8unorm, surface_rgba16float, surface_r16float, surface_rgba32float, surface_r32float];
        for (var _i = 0; _i < 8; _i++) {
            array_push(_r, surface_format_is_supported(_f[_i])); if (!_r[array_length(_r) - 1]) continue;
            var _s = script_execute(surface_create, 2, 2, _f[_i]); surface_set_target(_s); draw_clear_alpha(make_colour_rgb(200, 100, 50), 0.5); surface_reset_target();
            global.onto = _s; array_push(_r, gmt_pic(1, 1, function() { gpu_set_blendenable(false); draw_surface(global.onto, 0, 0); })); surface_free(_s);
        }
        return _r;
    });
    surface_free(global.surf);
}

// Puts back what tests of newer functions changed. gmRunner has those in games of any version.
function gmt_if_there(_func) { try { _func(); } catch (_e) {} }

// Copies between surfaces under every drawing setting that could get in their way.
function gmt_copy_reset() {
    gpu_set_blendmode(bm_normal); gpu_set_blendenable(true); gmt_if_there(function() { gpu_set_blendequation(bm_eq_add); }); gpu_set_colorwriteenable(true, true, true, true); gpu_set_alphatestenable(false); gpu_set_alphatestref(0);
    gpu_set_fog(false, c_black, 0, 1); gpu_set_ztestenable(false); gpu_set_zwriteenable(false); gpu_set_cullmode(cull_noculling); gpu_set_texfilter(false); gpu_set_texrepeat(false);
    gmt_if_there(function() { gpu_set_stencil_enable(false); gpu_set_stencil_func(cmpfunc_always); gpu_set_stencil_ref(0); });
    gmt_if_there(function() { gpu_set_depth(0); });
    draw_set_colour(c_white); draw_set_alpha(1); matrix_set(matrix_world, matrix_build_identity());
}

// The 10 x 6 surface global.onto after _func has copied to it from global.surf or global.bytes.
function gmt_copied(_func, _state = undefined) {
    global.onto = surface_create(10, 6); surface_set_target(global.onto); draw_clear_alpha(c_blue, 0.5); surface_reset_target();
    var _b = buffer_create(10 * 6 * 4, buffer_fixed, 1);
    var _error = undefined;
    try { if (!is_undefined(_state)) _state(); _func(); } catch (_e) { _error = _e; }
    gmt_copy_reset();
    if (!is_undefined(_error)) { surface_free(global.onto); buffer_delete(_b); throw _error; }
    buffer_get_surface(_b, global.onto, 0); surface_free(global.onto);
    return gmt_pic_text(_b, 10, 6);
}

function gmt_draw_copies() {
    global.surf = surface_create(6, 4); surface_set_target(global.surf); draw_clear_alpha(c_red, 1); gpu_set_blendenable(false); draw_sprite_ext(spr_white, 0, 3, 0, 1, 1, 0, c_yellow, 0.25); gpu_set_blendenable(true); surface_reset_target();
    global.bytes = buffer_create(10 * 6 * 4, buffer_fixed, 1); for (var _i = 0; _i < 60; _i++) buffer_write(global.bytes, buffer_u32, _i % 10 < 5 ? $ff0000ff : $4000ffff);
    global.copies = [
        ["whole", function() { surface_copy(global.onto, 2, 1, global.surf); }],
        ["part", function() { surface_copy_part(global.onto, 1, 2, global.surf, 1, 1, 4, 3); }],
        ["buffer", function() { buffer_set_surface(global.bytes, global.onto, 0); }]];
    global.states = [
        ["plain", function() {}],
        ["mask", function() { gpu_set_colorwriteenable(true, false, true, false); }],
        ["mask_alpha", function() { gpu_set_colorwriteenable(true, true, true, false); }],
        ["mask_none", function() { gpu_set_colorwriteenable(false, false, false, false); }],
        ["alpha_test", function() { gpu_set_alphatestenable(true); gpu_set_alphatestref(108); }],
        ["fog", function() { gpu_set_fog(true, c_lime, 0, 1); }],
        ["depth_test", function() { gpu_set_ztestenable(true); gpu_set_zwriteenable(true); gpu_set_zfunc(cmpfunc_never); }],
        ["cull_clockwise", function() { gpu_set_cullmode(cull_clockwise); }],
        ["cull_counter", function() { gpu_set_cullmode(cull_counterclockwise); }],
        ["stencil", function() { gpu_set_stencil_enable(true); gpu_set_stencil_func(cmpfunc_never); gpu_set_stencil_ref(1); }],
        ["matrix", function() { matrix_set(matrix_world, matrix_build(3, 1, 0, 0, 0, 0, 1, 0.5, 1)); }],
        ["colour", function() { draw_set_colour(c_lime); draw_set_alpha(0.5); }],
        ["blend", function() { gpu_set_blendmode(bm_add); gpu_set_blendequation(bm_eq_subtract); }],
        ["blend_off", function() { gpu_set_blendenable(false); }],
        ["blend_add", function() { gpu_set_blendmode(bm_add); }],
        ["blend_replace", function() { gpu_set_blendmode_ext(bm_one, bm_zero); }],
        ["blend_alpha", function() { gpu_set_blendmode_ext_sepalpha(bm_src_alpha, bm_inv_src_alpha, bm_one, bm_one); }],
        ["filter", function() { gpu_set_texfilter(true); gpu_set_texrepeat(true); }]];
    for (var _c = 0; _c < 3; _c++) for (var _s = 0; _s < array_length(global.states); _s++) {
        global.one = global.copies[_c][1]; global.two = global.states[_s][1];
        gmt_check("draw.copy." + global.copies[_c][0] + "." + global.states[_s][0], function() { return gmt_copied(global.one, global.two); });
    }
    gpu_set_zfunc(cmpfunc_lessequal);
    // Where copies land, and what is left out.
    global.places = [
        ["outside", function() { surface_copy(global.onto, -2, -1, global.surf); surface_copy(global.onto, 7, 4, global.surf); }],
        ["half", function() { surface_copy(global.onto, 1.5, 0.5, global.surf); }],
        ["half_more", function() { surface_copy(global.onto, 1.75, 1.25, global.surf); }],
        ["half_negative", function() { surface_copy(global.onto, -1.5, -0.75, global.surf); }],
        ["part_half", function() { surface_copy_part(global.onto, 1.5, 0.75, global.surf, 1.5, 0.5, 3.5, 2.5); }],
        ["part_before", function() { surface_copy_part(global.onto, 3, 2, global.surf, -2, -1, 5, 4); }],
        ["part_beyond", function() { surface_copy_part(global.onto, 1, 1, global.surf, 4, 2, 6, 6); }],
        ["part_outside", function() { surface_copy_part(global.onto, -1, -1, global.surf, 0, 0, 6, 4); surface_copy_part(global.onto, 8, 4, global.surf, 2, 0, 4, 4); }],
        ["part_negative_size", function() { surface_copy_part(global.onto, 5, 4, global.surf, 5, 3, -3, -2); }],
        ["part_nothing", function() { surface_copy_part(global.onto, 1, 1, global.surf, 1, 1, 0, 2); }],
        ["part_beyond_repeat", function() { gpu_set_texrepeat(true); surface_copy_part(global.onto, 1, 1, global.surf, 4, 2, 6, 6); }],
        ["part_far", function() { surface_copy_part(global.onto, 1, 1, global.surf, 40, 2, 3, 3); }],
        ["at_depth", function() { gpu_set_depth(-20000); surface_copy(global.onto, 2, 1, global.surf); }],
        ["missing", function() { surface_copy(global.onto, 0, 0, 9999); }],
        ["missing_target", function() { surface_copy(9999, 0, 0, global.surf); }],
        ["part_missing", function() { surface_copy_part(global.onto, 0, 0, 9999, 0, 0, 4, 4); }],
        ["part_missing_target", function() { surface_copy_part(9999, 0, 0, global.surf, 0, 0, 4, 4); }],
        ["buffer_missing", function() { buffer_set_surface(global.bytes, 9999, 0); }],
        ["buffer_none", function() { buffer_set_surface(9999, global.onto, 0); }],
        ["buffer_offset", function() { buffer_set_surface(global.bytes, global.onto, 8); }],
        ["buffer_offset_fits", function() { buffer_resize(global.bytes, 248); buffer_set_surface(global.bytes, global.onto, 8); buffer_resize(global.bytes, 240); }],
        ["buffer_short", function() { var _b = buffer_create(12 * 4, buffer_fixed, 1); buffer_fill(_b, 0, buffer_u32, $ff00ff00, 48); buffer_set_surface(_b, global.onto, 0); buffer_delete(_b); }]];
    for (var _p = 0; _p < array_length(global.places); _p++) {
        global.one = global.places[_p][1];
        gmt_check("draw.copy.place." + global.places[_p][0], function() { return gmt_copied(global.one); });
    }
    // A copy in the middle of drawing leaves the target, its settings and the copied surface alone.
    gmt_check("draw.copy.while_drawing", function() {
        global.onto = surface_create(6, 4);
        var _r = [gmt_pic(10, 8, function() {
            draw_sprite(spr_white, 0, 0, 0); gpu_set_colorwriteenable(true, false, true, true); matrix_set(matrix_world, matrix_build(2, 0, 0, 0, 0, 0, 1, 1, 1));
            surface_copy(global.onto, 0, 0, global.surf); draw_sprite(spr_white, 0, 4, 0); surface_copy_part(global.onto, 0, 2, global.surf, 2, 0, 4, 2); draw_sprite(spr_white, 0, 0, 4);
            gpu_set_colorwriteenable(true, true, true, true); draw_surface(global.onto, 2, 4);
        }), surface_get_target() == application_surface];
        surface_free(global.onto); return _r;
    });
    gmt_check("draw.copy.from_target", function() {
        global.onto = surface_create(6, 4);
        var _r = gmt_pic(6, 4, function() { draw_clear(c_red); draw_sprite(spr_white, 0, 1, 1); surface_copy(global.onto, 0, 0, surface_get_target()); draw_clear(c_lime); draw_surface_part(global.onto, 0, 0, 4, 4, 2, 0); });
        surface_free(global.onto); return _r;
    });
    gmt_check("draw.copy.formats", function() {
        var _r = [], _f = [surface_rgba4unorm, surface_rgba16float, surface_r32float];
        for (var _i = 0; _i < 3; _i++) {
            var _s = script_execute(surface_create, 6, 4, _f[_i]); surface_copy(_s, 0, 0, global.surf); global.two = _s;
            array_push(_r, gmt_copied(function() { surface_copy(global.onto, 0, 0, global.two); })); surface_free(_s);
        }
        return _r;
    });
    // Reading a surface into buffers that are too small, too, and surfaces with other pixel sizes.
    global.kinds = [["fixed_small", buffer_fixed, 40, 0], ["grow_small", buffer_grow, 1, 0], ["grow_offset", buffer_grow, 1, 6], ["fixed_offset", buffer_fixed, 100, 3], ["fixed_exact", buffer_fixed, 96, 0], ["wrap_small", buffer_wrap, 40, 0]];
    for (var _k = 0; _k < array_length(global.kinds); _k++) {
        global.one = global.kinds[_k];
        gmt_check("draw.copy.get." + global.one[0], function() {
            var _b = buffer_create(global.one[2], global.one[1], 1); buffer_fill(_b, 0, buffer_u8, 7, global.one[2]); buffer_get_surface(_b, global.surf, global.one[3]);
            var _r = [buffer_get_size(_b), buffer_tell(_b)]; for (var _i = 0; _i < min(12, buffer_get_size(_b)); _i++) array_push(_r, buffer_peek(_b, _i, buffer_u8));
            array_push(_r, buffer_peek(_b, buffer_get_size(_b) - 1, buffer_u8)); buffer_delete(_b); return _r;
        });
    }
    gmt_check("draw.copy.get.missing", function() { var _b = buffer_create(4, buffer_grow, 1), _r = [gmt_try(function() { global.two = buffer_create(4, buffer_grow, 1); buffer_get_surface(global.two, 9999, 0); return buffer_get_size(global.two); }), gmt_try(function() { buffer_get_surface(9999, global.surf, 0); return 1; })]; buffer_delete(_b); buffer_delete(global.two); return _r; });
    global.kinds = [];
    if (gmt_since(2023)) global.kinds = [["r8", surface_r8unorm, 1], ["rg8", surface_rg8unorm, 2], ["rgba4", surface_rgba4unorm, 2], ["r16", surface_r16float, 2], ["rgba16", surface_rgba16float, 8], ["r32", surface_r32float, 4], ["rgba32", surface_rgba32float, 16]];
    for (var _k = 0; _k < array_length(global.kinds); _k++) {
        global.one = global.kinds[_k];
        gmt_check("draw.copy.format." + global.one[0], function() {
            if (!surface_format_is_supported(global.one[1])) return "unsupported";
            var _s = script_execute(surface_create, 4, 2, global.one[1]), _b = buffer_create(1, buffer_grow, 1), _r = [];
            surface_set_target(_s); draw_clear_alpha(make_colour_rgb(200, 100, 50), 0.5); surface_reset_target();
            buffer_get_surface(_b, _s, 0); array_push(_r, buffer_get_size(_b)); for (var _i = 0; _i < min(global.one[2], buffer_get_size(_b)); _i++) array_push(_r, buffer_peek(_b, _i, buffer_u8));
            var _size = 8 * global.one[2]; buffer_resize(_b, _size); buffer_fill(_b, 0, buffer_u8, 0, _size); buffer_set_surface(_b, _s, 0); buffer_resize(_b, 1); buffer_get_surface(_b, _s, 0);
            array_push(_r, buffer_get_size(_b), buffer_peek(_b, 0, buffer_u8)); buffer_delete(_b); surface_free(_s); return _r;
        });
    }
    // Clearing isn't a copy: what of the settings counts there?
    global.states = [
        ["mask", function() { gpu_set_colorwriteenable(true, false, true, false); }], ["fog", function() { gpu_set_fog(true, c_lime, 0, 1); }],
        ["stencil", function() { gpu_set_stencil_enable(true); gpu_set_stencil_func(cmpfunc_never); gpu_set_stencil_ref(1); }], ["scissor", function() { gpu_set_scissor(2, 1, 5, 3); }]];
    for (var _s = 0; _s < array_length(global.states); _s++) {
        global.two = global.states[_s][1];
        gmt_check("draw.clear." + global.states[_s][0], function() { return gmt_copied(function() { surface_set_target(global.onto); global.two(); draw_clear_alpha(c_orange, 0.75); surface_reset_target(); }); });
    }
    gmt_copy_reset(); buffer_delete(global.bytes); surface_free(global.surf);
}

// Tiles, layers, depth, matrices and cameras.
function gmt_draw_world() {
    gmt_check("draw.world.tile", function() { return gmt_pic(48, 32, function() { draw_tile(ts_tiles, 1, 0, 0, 0); draw_tile(ts_tiles, tile_set_mirror(2, true), 0, 16, 0); draw_tile(ts_tiles, tile_set_flip(2, true), 0, 32, 0); draw_tile(ts_tiles, tile_set_rotate(1, true), 0, 0, 16); draw_tile(ts_tiles, tile_set_rotate(tile_set_mirror(2, true), true), 0, 16, 16); draw_tile(ts_tiles, 0, 0, 32, 16); }); });
    gmt_check("draw.world.tilemap", function() {
        var _l = layer_create(500); global.map = layer_tilemap_create(_l, 3, 2, ts_tiles, 2, 2); tilemap_set(global.map, 1, 0, 0); tilemap_set(global.map, 3, 1, 1);
        var _r = gmt_pic(40, 36, function() { draw_tilemap(global.map, 0, 0); draw_tilemap(global.map, 36, 1); }); layer_destroy(_l);
        return _r;
    });
    gmt_check("draw.world.matrix", function() { return gmt_pic(24, 24, function() { matrix_set(matrix_world, matrix_build(12, 12, 0, 0, 0, 90, 1, 0.5, 1)); draw_sprite(spr_box, 0, 0, 0); matrix_stack_push(matrix_build(2, 2, 0, 0, 0, 0, 1, 1, 1)); matrix_set(matrix_world, matrix_stack_top()); draw_sprite(spr_white, 0, 0, 0); matrix_stack_pop(); }); });
    gmt_check("draw.world.surface_camera", function() {
        var _outer = camera_get_active(), _s = surface_create(20, 10), _r = [_outer == camera_get_default() ? 1 : 0], _look = function(_c) { return gmt_nums([camera_get_view_x(_c), camera_get_view_y(_c), camera_get_view_width(_c), camera_get_view_height(_c), camera_get_view_angle(_c)]); };
        array_push(_r, _look(_outer)); surface_set_target(_s);
        var _c = camera_get_active(); array_push(_r, _c == _outer ? 1 : 0, _c == camera_get_default() ? 1 : 0, _look(_c));
        camera_set_view_pos(_c, 3, 4); camera_apply(_c); array_push(_r, _look(_c)); surface_reset_target();
        array_push(_r, camera_get_active() == _outer ? 1 : 0, _look(_outer)); surface_free(_s);
        return _r;
    });
    gmt_check("draw.world.surface_moved", function() { return gmt_pic(24, 16, function() { var _c = camera_get_active(); camera_set_view_pos(_c, 4, 2); camera_set_view_size(_c, 12, 8); camera_apply(_c); draw_sprite(spr_box, 0, 6, 4); }); });
    gmt_check("draw.world.surface_matrix", function() { return gmt_pic(24, 16, function() { var _c = camera_get_active(); camera_set_proj_mat(_c, matrix_build_projection_ortho(12, 8, 1, 32000)); camera_apply(_c); draw_sprite(spr_box, 0, 6, 4); }); });
    gmt_check("draw.world.camera", function() {
        global.cam = camera_create_view(4, 2, 16, 16);
        var _r = [gmt_pic(16, 16, function() { camera_apply(global.cam); draw_sprite(spr_box, 0, 6, 4); }), gmt_pic(32, 16, function() { camera_apply(global.cam); draw_sprite(spr_box, 0, 6, 4); })];
        camera_set_view_angle(global.cam, 90); array_push(_r, gmt_pic(16, 16, function() { camera_apply(global.cam); draw_sprite(spr_box, 0, 6, 4); })); camera_destroy(global.cam);
        return _r;
    });
    gmt_check("draw.world.depth", function() {
        return gmt_pic(12, 12, function() {
            gpu_set_ztestenable(true); gpu_set_zwriteenable(true);
            gpu_set_depth(5); draw_sprite_ext(spr_white, 0, 0, 0, 2, 2, 0, c_red, 1); gpu_set_depth(10); draw_sprite_ext(spr_white, 0, 4, 4, 2, 2, 0, c_lime, 1); gpu_set_depth(0); draw_sprite_ext(spr_white, 0, 6, 0, 1, 1, 0, c_blue, 1); gpu_set_depth(0);
        });
    });
    gmt_check("draw.world.stencil", function() {
        return gmt_pic(12, 12, function() {
            draw_clear_stencil(0); gpu_set_stencil_enable(true); gpu_set_stencil_ref(1); gpu_set_stencil_func(cmpfunc_always); gpu_set_stencil_pass(stencilop_replace); draw_sprite(spr_white, 0, 2, 2);
            gpu_set_stencil_func(cmpfunc_equal); draw_sprite_ext(spr_white, 0, 0, 0, 3, 1, 0, c_red, 1); gpu_set_stencil_func(cmpfunc_notequal); draw_sprite_ext(spr_white, 0, 0, 3, 1, 1, 0, c_blue, 1); gpu_set_stencil_enable(false);
        });
    });
    gmt_check("draw.world.culling", function() { return gmt_pic(20, 8, function() { gpu_set_cullmode(cull_clockwise); draw_sprite(spr_white, 0, 0, 0); gpu_set_cullmode(cull_counterclockwise); draw_sprite(spr_white, 0, 6, 0); draw_sprite_ext(spr_white, 0, 16, 0, -1, 1, 0, c_white, 1); }); });
    gmt_check("draw.world.scissor", function() { return gmt_pic(12, 12, function() { var _s = gpu_get_scissor(); gpu_set_scissor(2, 3, 5, 4); draw_sprite(spr_box, 0, 0, 0); gpu_set_scissor(_s); draw_point(11, 11); }); });
    gmt_check("draw.world.self", function() {
        global.me = gmt_put(12, 10, obj_child, 0, 1, 0.5);
        var _r = gmt_pic(24, 24, function() { with (global.me) { image_blend = c_yellow; image_alpha = 0.5; draw_self(); } }); instance_destroy(global.me);
        return _r;
    });
    gmt_check("draw.world.particles", function() {
        global.parts = part_system_create(); part_system_automatic_draw(global.parts, false); global.kind = part_type_create();
        part_type_sprite(global.kind, spr_white, false, false, false); part_type_life(global.kind, 10, 10); part_type_speed(global.kind, 2, 2, 0, 0); part_type_direction(global.kind, 0, 0, 0, 0); part_type_alpha2(global.kind, 1, 0); part_type_colour1(global.kind, c_red);
        part_particles_create(global.parts, 4, 4, global.kind, 1); part_system_update(global.parts); part_system_update(global.parts); part_particles_create_colour(global.parts, 4, 10, global.kind, c_lime, 1);
        var _r = gmt_pic(16, 16, function() { part_system_drawit(global.parts); }); part_system_destroy(global.parts); part_type_destroy(global.kind);
        return _r;
    });
    gmt_check("draw.world.uvs", function() { var _u = sprite_get_uvs(spr_disc, 0); return [array_length(_u), _u[4], _u[5], gmt_nums([_u[6], _u[7]]), gmt_nums([(_u[2] - _u[0]) / texture_get_texel_width(sprite_get_texture(spr_disc, 0))])]; });
    gmt_check("draw.world.getpixel", function() { draw_sprite(spr_box, 0, 0, 0); return [draw_getpixel(2, 2), draw_getpixel(10, 2), draw_getpixel_ext(2, 10)]; });
}
