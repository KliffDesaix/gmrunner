// What GameMaker: Studio 1 had under names of its own, apart from its 3D functions (D3dLib) and
// drag-and-drop actions (ActionLib): backgrounds as images, sound_*, joystick_*, and the room, tile
// and drawing functions later versions replaced.
#include <algorithm>
#include <cmath>
#include <deque>

#include "runtime/Builtins.h"
#include "runtime/Graphics.h"

namespace gm {

#define G (*rt.gfx)
#define CALL(...) callBuiltin(rt, self, other, __VA_ARGS__)

// ---- backgrounds: an image like a sprite's only frame, so the sprite functions do the work
static Background* background(Runner& rt, int i) {
    return i >= 0 && static_cast<size_t>(i) < rt.dw.backgrounds.size() && !rt.dw.backgrounds[i].deleted ? &rt.dw.backgrounds[i]
                                                                                                     : nullptr;
}
static std::deque<std::string> g_names;  // of backgrounds made at run time
static Value newBackground(Runner& rt, Background b) {
    g_names.push_back("__newbackground" + std::to_string(rt.dw.backgrounds.size()));
    b.name = g_names.back();
    b.deleted = false;
    rt.dw.backgrounds.push_back(std::move(b));
    return Value(static_cast<double>(rt.dw.backgrounds.size() - 1));
}
// The image of the sprite just made, which goes away again.
static int32_t takeImage(Runner& rt, const Value& sprite) {
    int s = sprite.toInt();
    if (s < 0 || static_cast<size_t>(s) + 1 != rt.dw.sprites.size() || rt.dw.sprites[s].frames.empty()) return -1;
    int32_t image = rt.dw.sprites[s].frames[0];
    rt.dw.sprites.pop_back();
    return image;
}
static Value fromSprite(Runner& rt, const Value& sprite) {
    Background b;
    b.tpag = takeImage(rt, sprite);
    return b.tpag < 0 ? Value(-1.0) : newBackground(rt, b);
}
// A background's image as a sprite for as long as this lives; what is done to it stays.
struct AsSprite {
    Runner& rt;
    int back;
    Value id;
    AsSprite(Runner& r, int b) : rt(r), back(b), id(static_cast<double>(r.dw.sprites.size())) {
        Sprite s;
        s.name = "__background";
        const Background* from = background(rt, b);
        if (from && from->tpag >= 0) {
            s.width = static_cast<uint32_t>(rt.dw.tpag[from->tpag].boundW);
            s.height = static_cast<uint32_t>(rt.dw.tpag[from->tpag].boundH);
            s.frames.push_back(from->tpag);
        }
        rt.dw.sprites.push_back(std::move(s));
    }
    ~AsSprite() {
        if (Background* to = background(rt, back); to && !rt.dw.sprites.back().frames.empty()) to->tpag = rt.dw.sprites.back().frames[0];
        rt.dw.sprites.pop_back();
    }
    AsSprite(const AsSprite&) = delete;
};

GMFN(background_exists) { return boolV(background(rt, I(0)) != nullptr); }
GMFN(background_get_uvs) {
    AsSprite s(rt, I(0));
    return CALL("sprite_get_uvs", {s.id, Value(0.0)});
}
GMFN(background_get_texture) {
    const Background* b = background(rt, I(0));
    return texValue(b && b->tpag >= 0 ? Graphics::kItemTexBase + b->tpag : -1);
}
GMFN(background_save) {
    AsSprite s(rt, I(0));
    return CALL("sprite_save", {s.id, Value(0.0), ARG(1)});
}
static std::vector<int> pagesOf(Runner& rt, const Value& which) {
    std::vector<int> pages;
    auto add = [&](int i) {
        if (const Background* b = background(rt, i); b && b->tpag >= 0) pages.push_back(rt.dw.tpag[b->tpag].texture);
    };
    if (GMArray* a = which.arr()) {
        if (!a->rows.empty())
            for (const Value& v : a->rows[0]) add(v.toInt());
    } else {
        add(which.toInt());
    }
    return pages;
}
GMFN(background_prefetch) { G.prefetchPages(pagesOf(rt, ARG(0))); return Value(0.0); }
GMFN(background_flush) { G.flushPages(pagesOf(rt, ARG(0))); return Value(0.0); }
GMFN(background_duplicate) {
    const Background* b = background(rt, I(0));
    return b ? newBackground(rt, *b) : Value(-1.0);
}
GMFN(background_assign) {  // (background, source)
    Background *to = background(rt, I(0)), *from = background(rt, I(1));
    if (!to || !from) return Value();
    std::string_view name = to->name;
    *to = *from;
    to->name = name;
    return Value();
}
GMFN(background_delete) {
    if (Background* b = background(rt, I(0))) {
        b->deleted = true;
        b->tpag = -1;
    }
    return Value();
}
GMFN(background_add) {  // (file, remove its colour, smooth)
    return fromSprite(rt, CALL("sprite_add", {ARG(0), Value(1.0), ARG(1), ARG(2), Value(0.0), Value(0.0)}));
}
GMFN(background_replace) {  // (background, file, remove its colour, smooth)
    Background* b = background(rt, I(0));
    if (!b) return Value();
    int32_t image = takeImage(rt, CALL("sprite_add", {ARG(1), Value(1.0), ARG(2), ARG(3), Value(0.0), Value(0.0)}));
    if (image >= 0) b->tpag = image;
    return Value();
}
GMFN(background_create_from_surface) {  // (surface, x, y, w, h, remove its colour, smooth)
    return fromSprite(rt, CALL("sprite_create_from_surface",
                               {ARG(0), ARG(1), ARG(2), ARG(3), ARG(4), ARG(5), ARG(6), Value(0.0), Value(0.0)}));
}
GMFN(background_set_alpha_from_background) {  // (background, brightness of this one)
    AsSprite source(rt, I(1));
    AsSprite s(rt, I(0));
    return CALL("sprite_set_alpha_from_sprite", {s.id, source.id});
}
// A background drawn by `draw`, whatever the game is drawing with.
template <typename F> static Value drawnBackground(Runner& rt, int w, int h, F&& draw) {
    const bool possible = w > 0 && h > 0 && w <= 16384 && h <= 16384;  // no graphics chip has larger ones
    int surface = possible ? G.surfaceCreate(w, h, Renderer::RGBA8) : -1;
    if (surface < 0) return Value(-1.0);
    const Graphics::GpuState before = G.gpuState();
    const double alpha = G.alpha;
    G.alpha = 1;
    G.setBlendMode(0);
    G.setAlphaBlend(true);
    G.setFog(false, 0, 0, 0);
    G.setAlphaTest(false);
    G.setColorWrite(true, true, true, true);
    G.setZTest(false);
    G.setCullMode(0);
    G.surfaceSetTarget(surface);
    draw();
    G.surfaceResetTarget();
    G.alpha = alpha;
    G.setGpuState(before);
    Value back = fromSprite(rt, callBuiltin(rt, nullptr, nullptr, "sprite_create_from_surface",
                                            {Value(double(surface)), Value(0.0), Value(0.0), Value(double(w)), Value(double(h)),
                                             Value(0.0), Value(0.0), Value(0.0), Value(0.0)}));
    G.surfaceFree(surface);
    return back;
}
GMFN(background_create_color) {
    return drawnBackground(rt, I(0), I(1), [&] { G.drawClear(C(2), 1); });
}
GMFN(background_create_gradient) {  // (w, h, from, to, how)
    const double w = I(0), h = I(1), x = w / 2, y = h / 2;
    const uint32_t a = C(2), b = C(3);
    return drawnBackground(rt, I(0), I(1), [&] {
        auto across = [&](double x1, double x2, uint32_t from, uint32_t to) { G.drawRect(x1, 0, x2, h, false, from, to, to, from, 1); };
        auto down = [&](double y1, double y2, uint32_t from, uint32_t to) { G.drawRect(0, y1, w, y2, false, from, from, to, to, 1); };
        switch (I(4)) {
            case 0: across(0, w, a, b); break;
            case 1: down(0, h, b, a); break;
            case 2: {  // from the middle to the edges
                const double edge[9][2] = {{0, y}, {0, 0}, {x, 0}, {w, 0}, {w, y}, {w, h}, {x, h}, {0, h}, {0, y}};
                G.primitiveBegin(4);  // pr_trianglelist (draw_triangle would move them on Windows)
                for (int i = 0; i < 8; i++) {
                    G.primitiveVertex(x, y, a, 1);
                    G.primitiveVertex(edge[i][0], edge[i][1], b, 1);
                    G.primitiveVertex(edge[i + 1][0], edge[i + 1][1], b, 1);
                }
                G.primitiveEnd();
                break;
            }
            case 3:
                G.drawClear(b, 1);
                G.drawEllipse(0, 0, w, h, false, a, b, 1);
                break;
            case 4: across(0, x, b, a); across(x, w, a, b); break;
            case 5: down(0, y, b, a); down(y, h, a, b); break;
            default: break;
        }
    });
}
GMFN(draw_background_stretched_ext) {  // (background, x, y, w, h, colour, alpha)
    int w, h;
    G.backgroundSize(I(0), w, h);
    if (w > 0 && h > 0) G.drawBackground(I(0), D(1), D(2), D(3) / w, D(4) / h, 0, C(5), D(6));
    return Value();
}
GMFN(draw_background_general) {  // draw_sprite_general without the image number
    if (argc < 1) return Value();
    AsSprite s(rt, I(0));
    std::vector<Value> v(args, args + argc);
    v[0] = s.id;
    v.insert(v.begin() + 1, Value(0.0));
    return CALL("draw_sprite_general", v);
}

// ---- rooms as they will be when next entered
static Room* roomAt(Runner& rt, int r) {
    return r >= 0 && static_cast<size_t>(r) < rt.dw.rooms.size() ? &rt.dw.rooms[r] : nullptr;
}
// (room, number, visible, foreground, background, x, y, htiled, vtiled, hspeed, vspeed, alpha)
GMFN(room_set_background) {
    Room* r = roomAt(rt, I(0));
    int i = I(1);
    if (!r || i < 0 || i >= 8) return Value();
    if (r->backgrounds.size() < 8) r->backgrounds.resize(8, RoomBackground{false, false, -1, 0, 0, true, true, 0, 0, false, 1});
    r->backgrounds[i] = RoomBackground{B(2), B(3), I(4), I(5), I(6), B(7), B(8), I(9), I(10), false, static_cast<float>(D(11))};
    return Value();
}
// (room, number, visible, its area, where it is shown, borders, speeds, object followed)
GMFN(room_set_view) {
    Room* r = roomAt(rt, I(0));
    int i = I(1);
    if (!r || i < 0 || i >= 8) return Value();
    if (r->views.size() < 8) r->views.resize(8, RoomView{false, 0, 0, 640, 480, 0, 0, 640, 480, 32, 32, -1, -1, -1});
    r->views[i] = RoomView{B(2), I(3), I(4), I(5), I(6), I(7), I(8), I(9), I(10), static_cast<uint32_t>(std::max(0, I(11))),
                           static_cast<uint32_t>(std::max(0, I(12))), I(13), I(14), I(15)};
    return Value();
}
// (room, background, left, top, width, height, x, y, depth[, xscale, yscale, alpha])
GMFN(room_tile_add_ext) {
    Room* r = roomAt(rt, I(0));
    if (!r) return Value(-1.0);
    auto positive = [&](int i) { return static_cast<uint32_t>(std::max(0, I(i))); };
    double alpha = argc > 11 ? D(11) : 1;
    int32_t id = rt.nextTileId++;
    r->tiles.push_back(RoomTile{I(6), I(7), I(1), positive(2), positive(3), positive(4), positive(5), I(8),
                                static_cast<uint32_t>(id), static_cast<float>(argc > 9 ? D(9) : 1),
                                static_cast<float>(argc > 10 ? D(10) : 1), packColor(0xFFFFFF, alpha)});
    return Value(static_cast<double>(id));
}
GMFN(room_tile_clear) { if (Room* r = roomAt(rt, I(0))) r->tiles.clear(); return Value(); }

// ---- tiles
GMFN(tile_get_count) { return Value(static_cast<double>(rt.tiles.size())); }
GMFN(tile_get_id) {
    int i = I(0);
    return Value(i >= 0 && static_cast<size_t>(i) < rt.tiles.size() ? static_cast<double>(rt.tiles[i].id) : -1.0);
}
GMFN(tile_layer_delete_at) {  // (depth, x, y)
    Value id = CALL("tile_layer_find", {ARG(0), ARG(1), ARG(2)});
    if (id.num() != -1) CALL("tile_delete", {id});
    return Value();
}
GMFN(object_set_depth) {
    int o = I(0);
    if (o >= 0 && static_cast<size_t>(o) < rt.dw.objects.size()) rt.dw.objects[o].depth = I(1);
    return Value();
}

// ---- sounds
GMFN(sound_fade) { return CALL("audio_sound_gain", {ARG(0), ARG(1), ARG(2)}); }
GMFN(studio1_zero) { GM_UNUSED_FN_ARGS; return Value(0.0); }
GMFN(studio1_nothing) { GM_UNUSED_FN_ARGS; return Value(); }

// ---- joysticks: the first two gamepads, as 1 and 2
static Input::Pad* joystick(Runner& rt, int i) {
    return i >= 1 && i <= Input::kPads && rt.input.pads[i - 1].connected ? &rt.input.pads[i - 1] : nullptr;
}
GMFN(joystick_name) { Input::Pad* p = joystick(rt, I(0)); return Value(p ? p->name : ""); }
GMFN(joystick_axes) { return Value(joystick(rt, I(0)) ? 4.0 : 0.0); }
GMFN(joystick_buttons) { return Value(joystick(rt, I(0)) ? 16.0 : 0.0); }
GMFN(joystick_has_pov) { return boolV(joystick(rt, I(0)) != nullptr); }
GMFN(joystick_direction) {  // the stick as a key of the number pad
    Input::Pad* p = joystick(rt, I(0));
    if (!p) return Value(101.0);
    int column = p->axis[0] < -0.3f ? 1 : p->axis[0] > 0.3f ? 3 : 2;
    int row = p->axis[1] < -0.3f ? 6 : p->axis[1] > 0.3f ? 0 : 3;
    return Value(96.0 + row + column);
}
GMFN(joystick_pov) {  // the directional pad in degrees, clockwise from up; -1 in the middle
    Input::Pad* p = joystick(rt, I(0));
    if (!p) return Value(-1.0);
    int x = p->down[GP_PADR] - p->down[GP_PADL], y = p->down[GP_PADD] - p->down[GP_PADU];
    if ((p->down[GP_PADR] && p->down[GP_PADL]) || (p->down[GP_PADD] && p->down[GP_PADU]) || (!x && !y)) return Value(-1.0);
    double angle = std::atan2(x, -y) * 180.0 / M_PI;
    return Value(std::round(angle < 0 ? angle + 360 : angle));
}
static Value axis(Runner& rt, int pad, int which) {
    Input::Pad* p = joystick(rt, pad);
    return Value(p ? static_cast<double>(p->axis[which]) : 0.0);
}
GMFN(joystick_zpos) { return axis(rt, I(0), GP_AXISRH); }
GMFN(joystick_rpos) { return axis(rt, I(0), GP_AXISRV); }

// ---- the rest
GMFN(font_replace) {  // (font, name, size, bold, italic, first, last)
    int made = CALL("font_add", {ARG(1), ARG(2), ARG(3), ARG(4), ARG(5), ARG(6)}).toInt();
    G.moveFont(made, I(0));
    return Value();
}
static bool numbers(const Value& v, size_t count) {
    GMArray* a = v.arr();
    if (!a || a->rows.empty() || a->rows[0].size() < count) return false;
    return std::all_of(a->rows[0].begin(), a->rows[0].begin() + static_cast<long>(count), [](const Value& n) { return n.isNumeric(); });
}
GMFN(is_vec3) { return newerYesNo(numbers(ARG(0), 3)); }
GMFN(is_vec4) { return newerYesNo(numbers(ARG(0), 4)); }
GMFN(is_matrix) { return newerYesNo(numbers(ARG(0), 16)); }

void registerStudio1Builtins(Runner& rt) {
    GMREG(background_exists); GMREG(background_get_uvs); GMREG(background_get_texture); GMREG(background_save);
    GMREG(background_prefetch); GMALIAS(background_prefetch_multi, background_prefetch); GMREG(background_flush);
    GMALIAS(background_flush_multi, background_flush); GMREG(background_duplicate); GMREG(background_assign);
    GMREG(background_delete); GMREG(background_add); GMREG(background_replace); GMREG(background_create_from_surface);
    GMREG(background_set_alpha_from_background); GMREG(background_create_color);
    GMALIAS(background_create_colour, background_create_color); GMREG(background_create_gradient);
    GMREG(draw_background_stretched_ext); GMREG(draw_background_general);
    GMREG(room_set_background); GMREG(room_set_view); GMALIAS(room_tile_add, room_tile_add_ext); GMREG(room_tile_add_ext);
    GMREG(room_tile_clear); GMREG(tile_get_count); GMREG(tile_get_id); GMREG(tile_layer_delete_at);
    GMREG(object_set_depth);
    GMREG(sound_fade);
    GMREG(joystick_name); GMREG(joystick_axes); GMREG(joystick_buttons); GMREG(joystick_has_pov);
    GMREG(joystick_direction); GMREG(joystick_pov); GMREG(joystick_zpos); GMREG(joystick_rpos);
    GMREG(font_replace); GMREG(is_vec3); GMREG(is_vec4); GMREG(is_matrix);
    // The same under another name.
    static constexpr std::pair<const char*, const char*> kSame[] = {
        {"sound_exists", "audio_exists"}, {"sound_get_name", "audio_get_name"},
        {"sound_name", "audio_get_name"}, {"sound_global_volume", "audio_master_gain"},
        {"object_name", "object_get_name"}, {"sprite_name", "sprite_get_name"},
        {"background_name", "background_get_name"}, {"room_name", "room_get_name"},
        {"font_name", "font_get_name"}, {"path_name", "path_get_name"}, {"max3", "max"}, {"min3", "min"},
        {"draw_get_alpha_test", "gpu_get_alphatestenable"},
        {"draw_get_alpha_test_ref_value", "gpu_get_alphatestref"}, {"random_old", "random"},
        {"random_range_old", "random_range"}, {"irandom_old", "irandom"},
        {"irandom_range_old", "irandom_range"},
    };
    for (auto [name, same] : kSame)
        if (BuiltinFn fn = rt.vm.findBuiltin(same)) rt.vm.registerBuiltin(name, fn);
    for (const char* n : {"sound_get_kind", "sound_get_preload", "sound_discard", "sound_restore", "joystick_upos",
                          "joystick_vpos", "display_get_windows_vertex_buffer_method", "display_get_windows_alternate_sync"})
        rt.vm.registerBuiltin(n, fn_studio1_zero);
    // Sounds of the game aren't deleted; there is one random number generator, and no force feedback of this kind.
    for (const char* n : {"sound_delete", "random_use_old_version", "immersion_play_effect", "immersion_stop",
                          "display_set_windows_vertex_buffer_method", "display_set_windows_alternate_sync"})
        rt.vm.registerBuiltin(n, fn_studio1_nothing);
}

}  // namespace gm
