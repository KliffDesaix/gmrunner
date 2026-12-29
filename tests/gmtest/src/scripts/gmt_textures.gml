// Texture groups made at run time, and the convex shapes around sprites.
function gmt_hulls() {
    gmt_check("hull.box", function() { return sprite_get_convex_hull(spr_box); });
    gmt_check("hull.disc", function() { return sprite_get_convex_hull(spr_disc); });
    gmt_check("hull.disc_max", function() { return [sprite_get_convex_hull(spr_disc, 8), sprite_get_convex_hull(spr_disc, 3), sprite_get_convex_hull(spr_disc, 0)]; });
    gmt_check("hull.frames", function() { return [sprite_get_convex_hull(spr_frames, undefined, 0), sprite_get_convex_hull(spr_frames, undefined, 1), sprite_get_convex_hull(spr_frames, undefined, 2)]; });
    gmt_check("hull.letters", function() { return [sprite_get_convex_hull(spr_letters, 99, 0), sprite_get_convex_hull(spr_letters, 99, 2), sprite_get_convex_hull(spr_letters, 99, 7)]; });
    gmt_check("hull.alpha", function() { return sprite_get_convex_hull(spr_alpha); });
    gmt_check("hull.tiles", function() { return sprite_get_convex_hull(spr_tiles); });
}

// A 32 x 16 picture, as the bytes of a PNG file: left half red, right half green, with a blue
// column every 8 pixels.
function gmt_picture_file() {
    var _b = buffer_create(32 * 16 * 4, buffer_fixed, 1), _s = surface_create(32, 16);
    for (var _y = 0; _y < 16; _y++) for (var _x = 0; _x < 32; _x++) buffer_write(_b, buffer_u32, _x mod 8 == 7 ? 0xFFFF0000 : (_x < 16 ? 0xFF0000FF : 0xFF00FF00));
    buffer_set_surface(_b, _s, 0);
    surface_save(_s, "gmt_picture.png");
    surface_free(_s); buffer_delete(_b);
    return buffer_load("gmt_picture.png");
}
function gmt_sprite_settings(_s) {
    return [sprite_get_name(_s), sprite_get_width(_s), sprite_get_height(_s), sprite_get_number(_s), sprite_get_xoffset(_s), sprite_get_yoffset(_s),
            sprite_get_speed(_s), sprite_get_speed_type(_s), sprite_get_bbox_left(_s), sprite_get_bbox_right(_s), sprite_get_bbox_top(_s), sprite_get_bbox_bottom(_s), sprite_get_bbox_mode(_s)];
}
function gmt_texture_groups() {
    global.gmt_picture = gmt_picture_file();
    gmt_check("texgroup.add", function() {
        return texturegroup_add("gmt_added", global.gmt_picture, { sprites: {
            gmt_plain: { width: 8, height: 16, frames: [{ x: 0, y: 0 }, { x: 16, y: 0 }] },
            gmt_full: { width: 12, height: 10, frames: [{ x: 4, y: 2, w: 8, h: 6, x_offset: 2, y_offset: 3, crop_width: 8, crop_height: 6 }], xoffset: 6, yoffset: 5,
                        bbox_left: 1, bbox_right: 9, bbox_top: 2, bbox_bottom: 8, frame_speed: 15, frame_type: spritespeed_framespersecond },
        } });
    });
    gmt_check("texgroup.info", function() { return [texturegroup_exists("gmt_added"), array_length(texturegroup_get_textures("gmt_added")), array_length(texturegroup_get_sprites("gmt_added")), array_contains(texturegroup_get_names(), "gmt_added")]; });
    gmt_check("texgroup.status", function() { var _a = texturegroup_get_status("gmt_added"), _r = texturegroup_load("gmt_added"); return [_a, _r]; });
    gmt_check("texgroup.found", function() { return [sprite_exists(asset_get_index("gmt_plain")), asset_get_type("gmt_plain") == asset_sprite, asset_get_index("gmt_missing")]; });
    gmt_check("texgroup.plain", function() { return gmt_sprite_settings(asset_get_index("gmt_plain")); });
    gmt_check("texgroup.full", function() { return gmt_sprite_settings(asset_get_index("gmt_full")); });
    gmt_check("draw.texgroup.plain", function() { return gmt_pic(20, 20, function() { draw_sprite(asset_get_index("gmt_plain"), 0, 1, 1); draw_sprite(asset_get_index("gmt_plain"), 1, 10, 1); }); });
    gmt_check("draw.texgroup.full", function() { return gmt_pic(20, 20, function() { draw_sprite(asset_get_index("gmt_full"), 0, 8, 8); }); });
    gmt_check("texgroup.json", function() { return texturegroup_add("gmt_json", [global.gmt_picture, global.gmt_picture], "{\"sprites\":{\"gmt_second\":{\"width\":4,\"height\":4,\"frames\":[{\"x\":14,\"y\":0,\"tp\":1}]}}}"); });
    gmt_check("draw.texgroup.second", function() { return gmt_pic(8, 8, function() { draw_sprite(asset_get_index("gmt_second"), 0, 1, 1); }); });
    gmt_check("texgroup.replaces", function() { texturegroup_add("gmt_over", global.gmt_picture, { sprites: { spr_white: { width: 6, height: 3, frames: [{ x: 0, y: 0 }] } } }); return [sprite_get_width(spr_white), sprite_get_height(spr_white), asset_get_index("spr_white") == spr_white]; });
    gmt_check("draw.texgroup.replaces", function() { return gmt_pic(8, 8, function() { draw_sprite(spr_white, 0, 1, 1); }); });
    gmt_check("texgroup.delete", function() {
        var _r = [];
        array_push(_r, texturegroup_delete("gmt_over")); array_push(_r, sprite_get_width(spr_white)); array_push(_r, texturegroup_delete("gmt_added")); array_push(_r, texturegroup_exists("gmt_added"));
        array_push(_r, sprite_exists(asset_get_index("gmt_plain"))); array_push(_r, texturegroup_delete("gmt_added")); array_push(_r, texturegroup_delete("Default"));
        return _r;
    });
    gmt_check("draw.texgroup.restored", function() { return gmt_pic(8, 8, function() { draw_sprite(spr_white, 0, 1, 1); }); });
    gmt_check("texgroup.restored_name", function() { return [asset_get_index("spr_white") == spr_white, sprite_get_width(asset_get_index("spr_white")), sprite_get_name(spr_white)]; });
}
