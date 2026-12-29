// Maths, angles, random numbers, colours and matrices.

// The compiler works out calls whose arguments are all constants; this keeps them for the runner.
function gmt_v(_v) { return _v; }

// Numbers with six decimals (string() rounds to two), one or an array of them.
function gmt_nums(_v) {
    if (!is_array(_v)) _v = [_v];
    var _s = "";
    for (var _i = 0; _i < array_length(_v); _i++) {
        var _n = _v[_i];
        if (is_numeric(_n) && abs(_n) < 0.0000005) _n = 0;  // no "-0.000000"
        _s += (_i > 0 ? " " : "") + (is_numeric(_n) ? string_format(_n, 0, 6) : gmt_show(_n));
    }
    return _s;
}

function gmt_maths() {
    gmt_check("math.round", function() { return gmt_nums([round(gmt_v(0.5)), round(gmt_v(1.5)), round(gmt_v(-0.5)), round(gmt_v(-1.5)), round(gmt_v(2.4999)), round(gmt_v(-2.6))]); });
    gmt_check("math.floor_ceil", function() { return gmt_nums([floor(gmt_v(-1.2)), ceil(gmt_v(-1.2)), floor(gmt_v(1.9)), ceil(gmt_v(1.1)), frac(gmt_v(1.75)), frac(gmt_v(-1.75))]); });
    gmt_check("math.basic", function() { return gmt_nums([abs(gmt_v(-3)), sign(gmt_v(-3)), sign(gmt_v(0)), sqr(gmt_v(-3)), sqrt(gmt_v(2)), power(gmt_v(2), 10), power(gmt_v(2), -1), exp(gmt_v(1)), ln(gmt_v(2)), log2(gmt_v(8)), log10(gmt_v(1000)), logn(gmt_v(3), 81)]); });
    gmt_check("math.sqrt_negative", function() { return sqrt(gmt_v(-4)); });
    gmt_check("math.ln_zero", function() { return ln(gmt_v(0)); });
    gmt_check("math.power_negative", function() { return power(gmt_v(-8), 1 / 3); });
    gmt_check("math.min_max", function() { return [min(gmt_v(3), 1, 2), max(gmt_v(3), 1, 2), min(gmt_v(5)), mean(gmt_v(1), 2, 6), median(gmt_v(9), 1, 5), median(gmt_v(4), 1, 3, 2)]; });
    gmt_check("math.max_strings", function() { return [max(gmt_v("a"), "b"), min(gmt_v("a"), "b")]; });
    gmt_check("math.max_mixed", function() { return max(gmt_v("a"), 5); });
    gmt_check("math.lerp_clamp", function() { return gmt_nums([lerp(gmt_v(10), 20, 0.25), lerp(gmt_v(10), 20, 1.5), clamp(gmt_v(5), 1, 3), clamp(gmt_v(-5), 1, 3), clamp(gmt_v(2), 3, 1)]); });
    gmt_check("math.trig", function() { return gmt_nums([sin(gmt_v(1)), cos(gmt_v(1)), tan(gmt_v(1)), arcsin(gmt_v(0.5)), arccos(gmt_v(0.5)), arctan(gmt_v(2)), arctan2(gmt_v(-1), -1)]); });
    gmt_check("math.trig_degrees", function() { return gmt_nums([dsin(gmt_v(30)), dcos(gmt_v(60)), dtan(gmt_v(45)), darcsin(gmt_v(0.5)), darccos(gmt_v(0.5)), darctan(gmt_v(1)), darctan2(gmt_v(-1), -1), degtorad(gmt_v(180)), radtodeg(gmt_v(pi))]); });
    gmt_check("math.arcsin_outside", function() { return arcsin(gmt_v(2)); });
    gmt_check("math.points", function() { return gmt_nums([point_direction(0, 0, gmt_v(1), -1), point_direction(0, 0, gmt_v(1), 1), point_direction(gmt_v(3), 3, 3, 3), point_distance(0, 0, gmt_v(3), 4), point_distance_3d(0, 0, 0, gmt_v(1), 2, 2)]); });
    gmt_check("math.lengthdir", function() { return gmt_nums([lengthdir_x(gmt_v(10), 30), lengthdir_y(gmt_v(10), 30), lengthdir_x(gmt_v(10), 90), lengthdir_y(gmt_v(10), 270), lengthdir_x(gmt_v(-5), 400)]); });
    gmt_check("math.angle_difference", function() { return gmt_nums([angle_difference(gmt_v(10), 350), angle_difference(gmt_v(350), 10), angle_difference(gmt_v(180), 0), angle_difference(gmt_v(0), 180), angle_difference(gmt_v(725), -5)]); });
    gmt_check("math.dot", function() { return gmt_nums([dot_product(1, 2, gmt_v(3), 4), dot_product_3d(1, 2, 3, gmt_v(4), 5, 6), dot_product_normalised(1, 0, gmt_v(1), 1), dot_product_3d_normalised(1, 0, 0, gmt_v(1), 1, 1)]); });
    gmt_check("math.point_in", function() {
        return [point_in_rectangle(gmt_v(1), 1, 1, 1, 5, 5), point_in_rectangle(gmt_v(5), 5, 1, 1, 5, 5), point_in_rectangle(gmt_v(6), 5, 1, 1, 5, 5), point_in_rectangle(gmt_v(3), 3, 5, 5, 1, 1),
                point_in_circle(gmt_v(3), 4, 0, 0, 5), point_in_circle(gmt_v(4), 4, 0, 0, 5), point_in_triangle(gmt_v(1), 1, 0, 0, 5, 0, 0, 5), point_in_triangle(gmt_v(4), 4, 0, 0, 5, 0, 0, 5), point_in_triangle(gmt_v(0), 0, 0, 0, 5, 0, 0, 5)];
    });
    gmt_check("math.rectangles", function() {
        return [rectangle_in_rectangle(gmt_v(1), 1, 2, 2, 0, 0, 5, 5), rectangle_in_rectangle(gmt_v(4), 4, 8, 8, 0, 0, 5, 5), rectangle_in_rectangle(gmt_v(6), 6, 8, 8, 0, 0, 5, 5), rectangle_in_rectangle(gmt_v(5), 5, 8, 8, 0, 0, 5, 5), rectangle_in_rectangle(gmt_v(-1), -1, 9, 9, 0, 0, 5, 5)];
    });
    gmt_check("math.rectangle_in_circle", function() { return [rectangle_in_circle(gmt_v(-1), -1, 1, 1, 0, 0, 5), rectangle_in_circle(gmt_v(4), 0, 9, 2, 0, 0, 5), rectangle_in_circle(gmt_v(6), 6, 8, 8, 0, 0, 5), rectangle_in_circle(gmt_v(-9), -9, 9, 9, 0, 0, 5)]; });
    gmt_check("math.rectangle_in_triangle", function() { return [rectangle_in_triangle(gmt_v(1), 1, 2, 2, 0, 0, 9, 0, 0, 9), rectangle_in_triangle(gmt_v(4), 4, 8, 8, 0, 0, 9, 0, 0, 9), rectangle_in_triangle(gmt_v(8), 8, 9, 9, 0, 0, 9, 0, 0, 9), rectangle_in_triangle(gmt_v(-1), -1, 20, 20, 0, 0, 9, 0, 0, 9)]; });
    gmt_check("math.epsilon", function() { var _old = math_get_epsilon(); math_set_epsilon(0.1); var _r = [_old == 0.00001, gmt_v(1) == 1.05, gmt_v(1) == 1.2]; math_set_epsilon(_old); return _r; });

    gmt_check("random.seeded", function() { random_set_seed(42); return gmt_nums([random_get_seed(), random(1), random(1), random(100)]); });
    gmt_check("random.integers", function() { random_set_seed(7); var _a = []; repeat (8) array_push(_a, irandom(99)); return _a; });
    gmt_check("random.ranges", function() { random_set_seed(7); return gmt_nums([random_range(5, 6), irandom_range(10, 20), irandom_range(20, 10), random_range(-1, 1), irandom_range(3, 3)]); });
    gmt_check("random.choose", function() { random_set_seed(7); var _s = ""; repeat (12) _s += choose("a", "b", "c", "d"); return _s; });
    gmt_check("random.irandom_zero", function() { return [irandom(0), random(0)]; });
    gmt_check("random.irandom_big", function() { random_set_seed(3); var _r = irandom(5000000000); return [_r >= 0, _r <= 5000000000, _r]; });
    gmt_check("random.shuffles", function() {
        random_set_seed(5);
        var _l = gmt_list(1, 2, 3, 4, 5, 6), _a = [1, 2, 3, 4, 5, 6];
        ds_list_shuffle(_l);
        array_shuffle_ext(_a);
        return [gmt_list_values(_l), _a, array_shuffle([1, 2, 3, 4, 5, 6])];
    });
    gmt_check("random.grid_shuffle", function() { random_set_seed(5); var _g = gmt_grid_numbered(3, 2); ds_grid_shuffle(_g); return gmt_grid_rows(_g); });

    gmt_check("colour.make", function() { return [make_colour_rgb(gmt_v(1), 2, 3), make_colour_rgb(gmt_v(300), -1, 0), make_colour_hsv(gmt_v(0), 255, 255), make_colour_hsv(gmt_v(100), 128, 200), make_colour_hsv(gmt_v(255), 255, 255), make_colour_hsv(gmt_v(43), 255, 255)]; });
    gmt_check("colour.parts", function() { var _c = make_colour_rgb(gmt_v(200), 100, 50); return [colour_get_red(_c), colour_get_green(_c), colour_get_blue(_c), colour_get_hue(_c), colour_get_saturation(_c), colour_get_value(_c)]; });
    gmt_check("colour.hsv_round_trip", function() { var _c = make_colour_hsv(gmt_v(37), 180, 90); return [_c, colour_get_hue(_c), colour_get_saturation(_c), colour_get_value(_c)]; });
    gmt_check("colour.merge", function() { return [merge_colour(gmt_v(c_red), c_blue, 0.5), merge_colour(gmt_v(c_black), c_white, 0.25), merge_colour(gmt_v(c_black), c_white, 1.5), merge_colour(gmt_v(c_white), c_black, 0)]; });
    gmt_check("colour.constants", function() { return [c_aqua, c_dkgray, c_fuchsia, c_gray, c_lime, c_ltgray, c_maroon, c_navy, c_olive, c_orange, c_purple, c_silver, c_teal, c_yellow]; });

    gmt_check("matrix.identity", function() { return gmt_nums(matrix_build_identity()); });
    gmt_check("matrix.build", function() { return gmt_nums(matrix_build(1, 2, 3, 0, 0, 0, 2, 3, 4)); });
    gmt_check("matrix.build_rotated", function() { return gmt_nums(matrix_build(0, 0, 0, 10, 20, 30, 1, 1, 1)); });
    gmt_check("matrix.multiply", function() { return gmt_nums(matrix_multiply(matrix_build(1, 2, 3, 0, 0, 90, 1, 1, 1), matrix_build(5, 0, 0, 0, 0, 0, 2, 2, 2))); });
    gmt_check("matrix.transform", function() { return gmt_nums(matrix_transform_vertex(matrix_build(1, 2, 3, 0, 0, 90, 2, 2, 2), 1, 1, 1)); });
    gmt_check("matrix.transform_w", function() { return gmt_nums(matrix_transform_vertex(matrix_build(1, 2, 3, 0, 0, 0, 1, 1, 1), 1, 1, 1, 0)); });
    gmt_check("matrix.inverse", function() { return gmt_nums(matrix_inverse(matrix_build(1, 2, 3, 0, 0, 90, 2, 2, 2))); });
    gmt_check("matrix.lookat", function() { return gmt_nums(matrix_build_lookat(1, 2, -10, 1, 2, 0, 0, 1, 0)); });
    gmt_check("matrix.ortho", function() { return gmt_nums(matrix_build_projection_ortho(640, 480, 1, 100)); });
    gmt_check("matrix.perspective", function() { return gmt_nums(matrix_build_projection_perspective(2, 1, 1, 100)); });
    gmt_check("matrix.perspective_fov", function() { return gmt_nums(matrix_build_projection_perspective_fov(60, 1.5, 1, 100)); });
    gmt_check("matrix.stack", function() {
        matrix_stack_clear();
        var _r = [matrix_stack_is_empty()];
        matrix_stack_push(matrix_build(1, 0, 0, 0, 0, 0, 1, 1, 1));
        matrix_stack_push(matrix_build(0, 5, 0, 0, 0, 0, 1, 1, 1));
        var _top = matrix_stack_top();
        array_push(_r, _top[12], _top[13], matrix_stack_is_empty());
        matrix_stack_pop();
        _top = matrix_stack_top();
        array_push(_r, _top[12], _top[13]);
        matrix_stack_clear();
        return _r;
    });

    gmt_check("curve.linear", function() {
        var _c = animcurve_create(), _ch = animcurve_channel_new(), _p = [];
        for (var _i = 0; _i < 3; _i++) { _p[_i] = animcurve_point_new(); _p[_i].posx = _i / 2; _p[_i].value = [0, 10, 5][_i]; }
        _ch.name = "c";
        _ch.type = animcurvetype_linear;
        _ch.iterations = 8;
        _ch.points = _p;
        _c.name = "curve";
        _c.channels = [_ch];
        return gmt_nums([animcurve_channel_evaluate(_ch, 0.25), animcurve_channel_evaluate(_ch, 0.75), animcurve_channel_evaluate(_ch, 1), animcurve_get_channel_index(_c, "c"), animcurve_channel_evaluate(animcurve_get_channel(_c, 0), 0.5)]);
    });
}
