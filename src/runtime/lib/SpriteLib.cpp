// Run-time sprites (sprite_add, sprite_create_from_surface, sprite_delete, ...), sprite settings
// (offset, speed, bounding box, collision mask) and surface pixel access (surface_getpixel,
// buffer_get_surface, surface_save). New sprite frames get their own texture pages.
#include <algorithm>
#include <cstring>
#include <deque>

#include "runtime/Builtins.h"
#include "runtime/Graphics.h"
#include "runtime/Stores.h"
#include "util/Image.h"
#include "util/Stb.h"
#include "util/Png.h"

namespace gm {

#define G (*rt.gfx)

namespace {

std::deque<std::string> g_names;                 // names of run-time sprites (Sprite::name is a view)
std::deque<std::vector<uint8_t>> g_masks;        // their precise collision masks
std::unordered_map<int32_t, std::vector<uint8_t>> g_framePixels;  // tpag -> RGBA of run-time frames

Sprite* sprite(Runner& rt, int id) {
    return id >= 0 && static_cast<size_t>(id) < rt.dw.sprites.size() && !rt.dw.sprites[id].deleted
               ? &rt.dw.sprites[id] : nullptr;
}

// GameMaker's "remove background": pixels matching the bottom-left one become transparent.
void removeBackground(std::vector<uint8_t>& px, int w, int h) {
    if (w <= 0 || h <= 0) return;
    const uint8_t* k = &px[static_cast<size_t>(h - 1) * w * 4];
    uint8_t r = k[0], g = k[1], b = k[2];
    for (size_t i = 0; i < px.size(); i += 4)
        if (px[i] == r && px[i + 1] == g && px[i + 2] == b) px[i + 3] = 0;
}

// A frame (w x h RGBA) as a new texture page item.
int32_t addFrame(Runner& rt, std::vector<uint8_t> px, int w, int h) {
    TexturePageItem t{};
    t.srcW = t.tgtW = t.boundW = static_cast<uint16_t>(w);
    t.srcH = t.tgtH = t.boundH = static_cast<uint16_t>(h);
    int32_t tp = static_cast<int32_t>(rt.dw.tpag.size());
    g_framePixels[tp] = px;
    t.texture = static_cast<int16_t>(G.addPage(w, h, std::move(px)));
    rt.dw.tpag.push_back(t);
    return tp;
}

// Bounding box from the opaque pixels of all frames (automatic mode).
void autoBBox(Runner& rt, Sprite& s, int tolerance = 0) {
    int l = static_cast<int>(s.width), t = static_cast<int>(s.height), r = -1, b = -1;
    for (int32_t tp : s.frames) {
        if (tp < 0) continue;
        auto it = g_framePixels.find(tp);
        const std::vector<uint8_t> own = it == g_framePixels.end() ? G.itemPixels(tp) : std::vector<uint8_t>();
        const auto& px = it == g_framePixels.end() ? own : it->second;
        if (px.empty()) continue;
        const int w = rt.dw.tpag[tp].srcW, h = rt.dw.tpag[tp].srcH, ox = rt.dw.tpag[tp].tgtX, oy = rt.dw.tpag[tp].tgtY;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                if (px[(static_cast<size_t>(y) * w + x) * 4 + 3] > tolerance) {
                    l = std::min(l, x + ox), r = std::max(r, x + ox), t = std::min(t, y + oy), b = std::max(b, y + oy);
                }
    }
    if (r < 0) l = t = r = b = 0;
    s.marginLeft = l;
    s.marginTop = t;
    s.marginRight = r;
    s.marginBottom = b;
}

// The masks of sprite_collision_mask: `inside` says which pixels of the bounding box are solid. One
// mask for all frames, or one each.
template <typename Inside> void buildMasks(Runner& rt, Sprite& s, bool separate, Inside inside) {
    const int w = static_cast<int>(s.width), h = static_cast<int>(s.height), stride = (w + 7) / 8;
    std::vector<const uint8_t*> masks;
    for (size_t f = 0; f < s.frames.size(); f++) {
        if (f == 0 || separate) {
            g_masks.emplace_back(static_cast<size_t>(stride) * h, 0);
            masks.push_back(g_masks.back().data());
        }
        auto it = g_framePixels.find(s.frames[f]);
        const auto& item = rt.dw.tpag[s.frames[f]];
        const std::vector<uint8_t> own = it == g_framePixels.end() ? G.itemPixels(s.frames[f]) : std::vector<uint8_t>();
        const auto& px = it == g_framePixels.end() ? own : it->second;
        for (int y = std::max(0, s.marginTop); y <= std::min(h - 1, s.marginBottom); y++)
            for (int x = std::max(0, s.marginLeft); x <= std::min(w - 1, s.marginRight); x++) {
                const int px_ = x - item.tgtX, py_ = y - item.tgtY;
                int alpha = !px.empty() && px_ >= 0 && py_ >= 0 && px_ < item.srcW && py_ < item.srcH
                                ? px[(static_cast<size_t>(py_) * item.srcW + px_) * 4 + 3] : 0;
                if (inside(x, y, alpha)) g_masks.back()[y * stride + x / 8] |= static_cast<uint8_t>(0x80 >> (x % 8));
            }
    }
    s.masks = std::move(masks);
}

int newSprite(Runner& rt, int w, int h, int xorig, int yorig) {
    Sprite s;
    g_names.push_back("__newsprite" + std::to_string(rt.dw.sprites.size()));
    s.name = g_names.back();
    s.width = static_cast<uint32_t>(w);
    s.height = static_cast<uint32_t>(h);
    s.originX = xorig;
    s.originY = yorig;
    s.transparent = true;
    s.playbackSpeed = 1;
    s.playbackSpeedType = 1;
    rt.dw.sprites.push_back(s);
    return static_cast<int>(rt.dw.sprites.size() - 1);
}

// Splits an image strip into `count` frames.
bool loadStrip(Runner& rt, const std::string& path, int count, bool removeBack, std::vector<std::vector<uint8_t>>& frames,
               int& fw, int& fh) {
    std::string data;
    FILE* f = std::fopen(rt.files->readPath(path).c_str(), "rb");
    if (!f) return false;
    char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) data.append(buf, n);
    std::fclose(f);
    int w, h, ch;
    uint8_t* px = stb::loadImage(reinterpret_cast<const uint8_t*>(data.data()), static_cast<int>(data.size()),
                                        &w, &h, &ch, 4);
    if (!px) return false;
    count = std::max(1, count);
    fw = std::max(1, w / count);
    fh = h;
    for (int i = 0; i < count; i++) {
        std::vector<uint8_t> fr(static_cast<size_t>(fw) * fh * 4);
        for (int y = 0; y < fh; y++)
            std::memcpy(&fr[static_cast<size_t>(y) * fw * 4], px + (static_cast<size_t>(y) * w + i * fw) * 4,
                        static_cast<size_t>(fw) * 4);
        if (removeBack) removeBackground(fr, fw, fh);
        frames.push_back(std::move(fr));
    }
    stb::freeImage(px);
    return true;
}

}  // namespace

GMFN(sprite_create_from_surface) {  // (surface, x, y, w, h, removeback, smooth, xorig, yorig)
    std::vector<uint8_t> px;
    if (!G.readSurface(I(0), I(1), I(2), I(3), I(4), px)) return Value(-1.0);
    int w = std::min(I(3), static_cast<int>(px.size() / 4 / std::max(1, I(4)))), h = I(4);
    if (B(5)) removeBackground(px, w, h);
    int id = newSprite(rt, w, h, I(7), I(8));
    Sprite& s = rt.dw.sprites[id];
    s.frames.push_back(addFrame(rt, std::move(px), w, h));
    autoBBox(rt, s);
    return Value(static_cast<double>(id));
}
GMFN(sprite_add_from_surface) {  // (sprite, surface, x, y, w, h, removeback, smooth)
    Sprite* s = sprite(rt, I(0));
    std::vector<uint8_t> px;
    if (!s || !G.readSurface(I(1), I(2), I(3), I(4), I(5), px)) return Value(-1.0);
    int w = I(4), h = I(5);
    if (B(6)) removeBackground(px, w, h);
    s->frames.push_back(addFrame(rt, std::move(px), w, h));
    return Value(static_cast<double>(s->frames.size()));
}
GMFN(sprite_add) {  // (fname, imgnumb, removeback, smooth, xorig, yorig)
    std::vector<std::vector<uint8_t>> frames;
    int fw, fh;
    if (!loadStrip(rt, S(0), I(1), B(2), frames, fw, fh)) return Value(-1.0);
    int id = newSprite(rt, fw, fh, I(4), I(5));
    Sprite& s = rt.dw.sprites[id];
    for (auto& f : frames) s.frames.push_back(addFrame(rt, std::move(f), fw, fh));
    autoBBox(rt, s);
    return Value(static_cast<double>(id));
}
// sprite_add_ext(fname, imgnumb, xorig, yorig, prefetch): loaded at once here, then reported to
// the game through the Async Image Loaded event (async_load: filename, id, status) as it expects.
GMFN(sprite_add_ext) {
    std::vector<std::vector<uint8_t>> frames;
    int fw, fh, id = -1;
    if (loadStrip(rt, S(0), I(1), false, frames, fw, fh)) {
        id = newSprite(rt, fw, fh, I(2), I(3));
        Sprite& s = rt.dw.sprites[id];
        for (auto& f : frames) s.frames.push_back(addFrame(rt, std::move(f), fw, fh));
        autoBBox(rt, s);
    }
    rt.queueAsync(60, {{"filename", Value(S(0))}, {"id", Value(static_cast<double>(id))},
                       {"status", Value(id >= 0 ? 0.0 : -1.0)}});
    return Value(static_cast<double>(id));
}
GMFN(sprite_replace) {  // (index, fname, imgnumb, removeback, smooth, xorig, yorig)
    Sprite* s = sprite(rt, I(0));
    std::vector<std::vector<uint8_t>> frames;
    int fw, fh;
    if (!s || !loadStrip(rt, S(1), I(2), B(3), frames, fw, fh)) return Value();
    s->frames.clear();
    s->masks.clear();
    s->width = static_cast<uint32_t>(fw);
    s->height = static_cast<uint32_t>(fh);
    s->originX = I(5);
    s->originY = I(6);
    for (auto& f : frames) s->frames.push_back(addFrame(rt, std::move(f), fw, fh));
    autoBBox(rt, *s);
    return Value();
}
GMFN(sprite_delete) {
    if (Sprite* s = sprite(rt, I(0))) {
        s->deleted = true;
        s->frames.clear();
        s->masks.clear();
        return boolV(true);
    }
    return boolV(false);
}
GMFN(sprite_duplicate) {
    Sprite* s = sprite(rt, I(0));
    if (!s) return Value(-1.0);
    Sprite copy = *s;
    g_names.push_back("__newsprite" + std::to_string(rt.dw.sprites.size()));
    copy.name = g_names.back();
    rt.dw.sprites.push_back(copy);
    return Value(static_cast<double>(rt.dw.sprites.size() - 1));
}
GMFN(sprite_assign) {  // (dest, src): dest becomes a copy of src
    Sprite* d = sprite(rt, I(0));
    Sprite* src = sprite(rt, I(1));
    if (!d || !src) return Value();
    std::string_view name = d->name;
    *d = *src;
    d->name = name;
    return Value();
}
GMFN(sprite_merge) {  // (ind1, ind2): appends ind2's frames to ind1
    Sprite* a = sprite(rt, I(0));
    Sprite* b = sprite(rt, I(1));
    if (!a || !b) return Value();
    a->frames.insert(a->frames.end(), b->frames.begin(), b->frames.end());
    if (!a->masks.empty() && !b->masks.empty()) a->masks.insert(a->masks.end(), b->masks.begin(), b->masks.end());
    else a->masks.clear();
    return Value();
}
GMFN(sprite_set_offset) {
    if (Sprite* s = sprite(rt, I(0))) {
        s->originX = I(1);
        s->originY = I(2);
    }
    return Value();
}
GMFN(sprite_get_speed) { Sprite* s = sprite(rt, I(0)); return Value(s ? static_cast<double>(s->playbackSpeed) : 0.0); }
GMFN(sprite_get_speed_type) {
    Sprite* s = sprite(rt, I(0));
    return Value(s ? static_cast<double>(s->playbackSpeedType) : 0.0);
}
GMFN(sprite_set_speed) {  // (sprite, speed, type): spritespeed_framespersecond 0 / framespergameframe 1
    if (Sprite* s = sprite(rt, I(0))) {
        s->playbackSpeed = static_cast<float>(D(1));
        s->playbackSpeedType = static_cast<uint32_t>(I(2));
    }
    return Value();
}
GMFN(sprite_get_bbox_mode) { Sprite* s = sprite(rt, I(0)); return Value(s ? static_cast<double>(s->bboxMode) : 0.0); }
GMFN(sprite_set_bbox_mode) {  // bboxmode_automatic 0, fullimage 1, manual 2
    Sprite* s = sprite(rt, I(0));
    if (!s) return Value();
    s->bboxMode = static_cast<uint32_t>(I(1));
    if (I(1) == 1) {
        s->marginLeft = s->marginTop = 0;
        s->marginRight = static_cast<int32_t>(s->width) - 1;
        s->marginBottom = static_cast<int32_t>(s->height) - 1;
    } else if (I(1) == 0) {
        autoBBox(rt, *s);
    }
    return Value();
}
GMFN(sprite_set_bbox) {  // (sprite, left, top, right, bottom): manual mode only
    Sprite* s = sprite(rt, I(0));
    if (!s || s->bboxMode != 2) return Value();
    s->marginLeft = I(1);
    s->marginTop = I(2);
    s->marginRight = I(3);
    s->marginBottom = I(4);
    return Value();
}
// (sprite, sepmasks, bboxmode, left, top, right, bottom, kind, tolerance); kind 0 precise,
// 1 rectangle, 2 ellipse, 3 diamond, 4 precise per frame, 5 rotated rectangle.
GMFN(sprite_collision_mask) {
    Sprite* s = sprite(rt, I(0));
    if (!s) return Value();
    s->bboxMode = static_cast<uint32_t>(I(2));
    if (I(2) == 1) {
        s->marginLeft = s->marginTop = 0;
        s->marginRight = static_cast<int32_t>(s->width) - 1;
        s->marginBottom = static_cast<int32_t>(s->height) - 1;
    } else if (I(2) == 2) {
        s->marginLeft = I(3);
        s->marginTop = I(4);
        s->marginRight = I(5);
        s->marginBottom = I(6);
    } else {
        autoBBox(rt, *s, I(8));
    }
    const int kind = I(7), tolerance = I(8);
    s->colKind = 1;
    double mx = (s->marginLeft + s->marginRight) / 2.0, my = (s->marginTop + s->marginBottom) / 2.0;
    double rx = mx - s->marginLeft + 0.5, ry = my - s->marginTop + 0.5;
    if (kind == 1) {
        s->masks.clear();  // the box itself
        return Value();
    }
    buildMasks(rt, *s, B(1), [&](int x, int y, int alpha) {
        double dx = (x - mx) / rx, dy = (y - my) / ry;
        if (kind == 2) return dx * dx + dy * dy < 1;
        if (kind == 3) return std::fabs(dx) + std::fabs(dy) < 1;
        return kind == 5 || alpha > tolerance;
    });
    return Value();
}
// The pixels of a frame; for the game's own sprites it is drawn onto a surface and read back.
static std::vector<uint8_t> framePixels(Runner& rt, int id, int frame, int& w, int& h) {
    std::vector<uint8_t> px;
    Sprite* s = sprite(rt, id);
    if (!s || s->frames.empty()) return px;
    int tp = s->frames[static_cast<size_t>(std::max(0, frame)) % s->frames.size()];
    if (auto it = g_framePixels.find(tp); it != g_framePixels.end()) {
        w = rt.dw.tpag[tp].srcW, h = rt.dw.tpag[tp].srcH;
        return it->second;
    }
    w = static_cast<int>(s->width), h = static_cast<int>(s->height);
    Graphics::GpuState before = G.gpuState(), plain = before;
    plain.alphaBlend = false;  // exactly the picture, also where it is half transparent
    plain.alphaTest = plain.fog = false;
    int surf = G.surfaceCreate(w, h);
    G.surfaceSetTarget(surf);
    G.drawClear(0, 0);
    G.setGpuState(plain);
    G.drawSprite(id, frame, s->originX, s->originY, 1, 1, 0, 0xFFFFFF, 1);
    G.setGpuState(before);
    G.surfaceResetTarget();
    G.readSurface(surf, 0, 0, w, h, px);
    G.surfaceFree(surf);
    return px;
}
GMFN(sprite_save) {  // (sprite, subimg, fname)
    int w = 0, h = 0;
    std::vector<uint8_t> px = framePixels(rt, I(0), I(1), w, h);
    if (!px.empty()) writePng(rt.files->writePath(S(2)), px.data(), w, h);
    return Value();
}
GMFN(sprite_save_strip) {  // (sprite, fname): all frames side by side
    Sprite* s = sprite(rt, I(0));
    if (!s) return Value();
    int count = static_cast<int>(s->frames.size()), w = 0, h = 0;
    std::vector<uint8_t> strip;
    for (int f = 0; f < count; f++) {
        std::vector<uint8_t> px = framePixels(rt, I(0), f, w, h);
        strip.resize(static_cast<size_t>(w) * h * 4 * count);
        if (px.size() < static_cast<size_t>(w) * h * 4) continue;
        for (int y = 0; y < h; y++)
            std::copy_n(&px[static_cast<size_t>(y) * w * 4], w * 4, &strip[(static_cast<size_t>(y) * count + f) * w * 4]);
    }
    if (!strip.empty()) writePng(rt.files->writePath(S(1)), strip.data(), w * count, h);
    return Value();
}
GMFN(sprite_set_alpha_from_sprite) {  // (dest, source): the brightness of the source becomes the alpha
    Sprite* d = sprite(rt, I(0));
    Sprite* s = sprite(rt, I(1));
    if (!d || !s) return boolV(false);
    for (size_t f = 0; f < std::min(d->frames.size(), s->frames.size()); f++) {
        int w = 0, h = 0, sw = 0, sh = 0;
        std::vector<uint8_t> to = framePixels(rt, I(0), static_cast<int>(f), w, h);
        std::vector<uint8_t> from = framePixels(rt, I(1), static_cast<int>(f), sw, sh);
        if (to.empty() || from.empty()) continue;
        for (int y = 0; y < std::min(h, sh); y++)
            for (int x = 0; x < std::min(w, sw); x++) {
                const uint8_t* c = &from[(static_cast<size_t>(y) * sw + x) * 4];
                to[(static_cast<size_t>(y) * w + x) * 4 + 3] = std::max({c[0], c[1], c[2]});
            }
        d->frames[f] = addFrame(rt, std::move(to), w, h);
    }
    return boolV(true);
}
GMFN(sprite_get_tpe) {  // (sprite, subimg): where the frame is on its texture page
    Sprite* s = sprite(rt, I(0));
    if (!s || I(1) < 0 || static_cast<size_t>(I(1)) >= s->frames.size()) {
        rt.vm.error("sprite_get_tpe :: the sprite or its sub image does not exist");
        return Value();
    }
    const TexturePageItem& t = rt.dw.tpag[s->frames[I(1)]];
    Value st = rt.vm.newStruct(nullptr);
    std::pair<const char*, int> fields[] = {
        {"x", t.srcX}, {"y", t.srcY}, {"w", t.srcW}, {"h", t.srcH}, {"XOffset", t.tgtX}, {"YOffset", t.tgtY},
        {"CropWidth", t.tgtW}, {"CropHeight", t.tgtH}, {"ow", t.boundW}, {"oh", t.boundH}, {"tp", t.texture}};
    for (auto& [name, v] : fields)
        rt.vm.setInstanceVar(st.obj()->inst, rt.vm.varIdForName(std::string("tpe_") + name), Value(static_cast<double>(v)));
    return st;
}

// How visible each pixel of a frame is, from the picture itself (no drawing needed).
static std::vector<uint8_t> frameAlpha(Runner& rt, int id, int frame, int& w, int& h) {
    Sprite* s = sprite(rt, id);
    if (!s || s->frames.empty()) return {};
    const int item = s->frames[static_cast<size_t>(std::max(0, frame)) % s->frames.size()];
    w = static_cast<int>(s->width), h = static_cast<int>(s->height);
    std::vector<uint8_t> out(static_cast<size_t>(w) * h, 0);
    if (item < 0) return out;
    const TexturePageItem& t = rt.dw.tpag[item];
    auto it = g_framePixels.find(item);
    const std::vector<uint8_t> own = it == g_framePixels.end() ? G.itemPixels(item) : std::vector<uint8_t>();
    const auto& px = it == g_framePixels.end() ? own : it->second;
    if (px.size() < static_cast<size_t>(t.srcW) * t.srcH * 4) return out;
    for (int y = 0; y < t.tgtH && y + t.tgtY < h; y++)
        for (int x = 0; x < t.tgtW && x + t.tgtX < w; x++)
            out[static_cast<size_t>(y + t.tgtY) * w + x + t.tgtX] =
                px[(static_cast<size_t>(y * t.srcH / t.tgtH) * t.srcW + x * t.srcW / t.tgtW) * 4 + 3];
    return out;
}
// The convex shape around a frame's visible pixels: x, y pairs from the sprite's origin (its top left
// corner before GameMaker 2026), starting at the right end of the lowest row and going counterclockwise as seen on the screen.
GMFN(sprite_get_convex_hull) {  // (sprite, [max_pts], [subimg])
    using Point = std::pair<double, double>;
    Value out = Value::newArray();
    const Sprite* s = sprite(rt, I(0));
    if (!s || I(2) < 0 || static_cast<size_t>(I(2)) >= s->frames.size()) return out;
    int w = 0, h = 0;
    std::vector<uint8_t> alpha = frameAlpha(rt, I(0), I(2), w, h);
    const double ox = rt.dw.gen.gm2026 ? s->originX : 0, oy = rt.dw.gen.gm2026 ? s->originY : 0;
    std::vector<Point> pts;  // each row's outermost pixels
    for (int y = 0; y < h && !alpha.empty(); y++) {
        int first = -1, last = -1;
        for (int x = 0; x < w; x++)
            if (alpha[static_cast<size_t>(y) * w + x] > 0) first = first < 0 ? x : first, last = x;
        if (first < 0) continue;
        for (int x : {first, last}) pts.push_back({x - ox, y - oy});
    }
    std::sort(pts.begin(), pts.end());
    pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
    std::vector<Point> hull;  // Andrew's monotone chain
    auto side = [&](size_t start) {
        for (auto& p : pts) {
            while (hull.size() >= start + 2) {
                auto& a = hull[hull.size() - 2];
                auto& b = hull.back();
                if ((b.first - a.first) * (p.second - a.second) - (b.second - a.second) * (p.first - a.first) < 0) break;
                hull.pop_back();
            }
            hull.push_back(p);
        }
        hull.pop_back();
    };
    if (pts.size() > 2) {
        side(0);
        std::reverse(pts.begin(), pts.end());
        side(hull.size());
        auto lower = [](const Point& a, const Point& b) {
            return a.second != b.second ? a.second < b.second : a.first < b.first;
        };
        std::rotate(hull.begin(), std::max_element(hull.begin(), hull.end(), lower), hull.end());
    }
    // Fewer points: the ends of the shortest side become the point between them.
    const int limit = argc > 1 && ARG(1).isNumeric() ? I(1) : 0;
    while (limit > 2 && hull.size() > static_cast<size_t>(limit)) {
        size_t at = 0;
        double least = 1e30;
        for (size_t i = 0; i < hull.size(); i++) {
            auto& a = hull[i];
            auto& b = hull[(i + 1) % hull.size()];
            const double d = (b.first - a.first) * (b.first - a.first) + (b.second - a.second) * (b.second - a.second);
            if (d < least) least = d, at = i;
        }
        const size_t next = (at + 1) % hull.size();
        hull[at] = {(hull[at].first + hull[next].first) / 2, (hull[at].second + hull[next].second) / 2};
        hull.erase(hull.begin() + static_cast<long>(next));
    }
    GMArray* a = out.arr();
    a->rows.resize(1);
    for (auto& p : hull) a->rows[0].push_back(Value(p.first)), a->rows[0].push_back(Value(p.second));
    return out;
}

// ---- texture groups made at run time

// QOI pictures (qoiformat.org).
static bool loadQoi(const std::vector<uint8_t>& d, std::vector<uint8_t>& px, int& w, int& h) {
    if (d.size() < 22) return false;
    auto be = [&](size_t o) { return static_cast<uint32_t>(d[o]) << 24 | d[o + 1] << 16 | d[o + 2] << 8 | d[o + 3]; };
    const uint32_t uw = be(4), uh = be(8);
    if (!uw || !uh || uw > 32768 || uh > 32768) return false;
    w = static_cast<int>(uw), h = static_cast<int>(uh);
    px.resize(static_cast<size_t>(uw) * uh * 4);
    uint8_t seen[64][4] = {}, c[4] = {0, 0, 0, 255};
    size_t p = 14, run = 0;
    const size_t end = d.size() - 8;  // the last bytes are padding
    for (size_t o = 0; o < px.size(); o += 4) {
        if (run > 0) {
            run--;
        } else if (p < end) {
            const uint8_t b = d[p++];
            if (b >= 0xFE) {
                for (int i = 0; i < (b == 0xFF ? 4 : 3) && p < d.size(); i++) c[i] = d[p++];
            } else if (b >> 6 == 0) {
                std::memcpy(c, seen[b], 4);
            } else if (b >> 6 == 1) {
                for (int i = 0; i < 3; i++) c[i] = static_cast<uint8_t>(c[i] + (b >> (4 - 2 * i) & 3) - 2);
            } else if (b >> 6 == 2) {
                const int green = (b & 63) - 32, more = d[p++];
                c[0] = static_cast<uint8_t>(c[0] + green - 8 + (more >> 4));
                c[1] = static_cast<uint8_t>(c[1] + green);
                c[2] = static_cast<uint8_t>(c[2] + green - 8 + (more & 15));
            } else {
                run = b & 63;
            }
            std::memcpy(seen[(c[0] * 3 + c[1] * 5 + c[2] * 7 + c[3] * 11) % 64], c, 4);
        }
        std::memcpy(&px[o], c, 4);
    }
    return true;
}

// An image from a file or a buffer: a picture file, GameMaker's texture format, or its "RAW " one
// (that word, width, height, format 0, then the pixels).
static bool loadImage(const std::vector<uint8_t>& data, std::vector<uint8_t>& px, int& w, int& h) {
    if (data.size() > 16 && std::memcmp(data.data(), "RAW ", 4) == 0) {
        int32_t size[2];
        std::memcpy(size, data.data() + 4, sizeof size);
        w = size[0], h = size[1];
        if (w <= 0 || h <= 0 || static_cast<uint64_t>(w) * h * 4 > data.size() - 16) return false;
        px.assign(data.begin() + 16, data.begin() + 16 + static_cast<long>(static_cast<size_t>(w) * h * 4));
        return true;
    }
    if (data.size() > 4 && (std::memcmp(data.data(), "fioq", 4) == 0 || std::memcmp(data.data(), "2zoq", 4) == 0)) {
        Texture t;
        t.format = data[0] == 'f' ? TextureFormat::Qoi : TextureFormat::Bz2Qoi;
        t.data = data.data();
        t.size = data.size();
        std::string error;
        return decodeTexture(t, px, w, h, error);
    }
    if (data.size() > 4 && std::memcmp(data.data(), "qoif", 4) == 0) return loadQoi(data, px, w, h);
    int channels = 0;
    uint8_t* p = stb::loadImage(data.data(), static_cast<int>(data.size()), &w, &h, &channels, 4);
    if (!p) return false;
    px.assign(p, p + static_cast<size_t>(w) * h * 4);
    stb::freeImage(p);
    return true;
}
// A member of a struct as a number.
static double member(Runner& rt, const Value& st, const char* name, double missing) {
    if (!st.obj()) return missing;
    Value v = rt.vm.getInstanceVar(st.obj()->inst, rt.vm.varIdForName(name));
    return v.isNumeric() ? v.num() : missing;
}
static Value memberValue(Runner& rt, const Value& st, const char* name) {
    return st.obj() ? rt.vm.getInstanceVar(st.obj()->inst, rt.vm.varIdForName(name)) : Value();
}
static std::vector<Value> elements(const Value& v) {
    const GMArray* a = v.arr();
    return a && !a->rows.empty() ? a->rows[0] : std::vector<Value>();
}
// The sprite a texture group's description asks for. `pages` are its images.
static void describeSprite(Runner& rt, const Value& d, const std::vector<int>& pages, Sprite& s) {
    auto num = [&](const Value& of, const char* name, double missing) { return static_cast<int>(member(rt, of, name, missing)); };
    s.width = static_cast<uint32_t>(std::max(0, num(d, "width", 0)));
    s.height = static_cast<uint32_t>(std::max(0, num(d, "height", 0)));
    const int w = static_cast<int>(s.width), h = static_cast<int>(s.height);
    s.originX = num(d, "xoffset", 0);
    s.originY = num(d, "yoffset", 0);
    s.transparent = true;
    s.playbackSpeed = static_cast<float>(member(rt, d, "frame_speed", 30));
    s.playbackSpeedType = static_cast<uint32_t>(num(d, "frame_type", 0));
    for (const Value& f : elements(memberValue(rt, d, "frames"))) {
        size_t page = static_cast<size_t>(std::max(0, num(f, "tp", 0)));
        if (page >= pages.size()) continue;
        TexturePageItem t{};
        t.texture = static_cast<int16_t>(pages[page]);
        t.srcX = static_cast<uint16_t>(num(f, "x", 0));
        t.srcY = static_cast<uint16_t>(num(f, "y", 0));
        t.srcW = static_cast<uint16_t>(num(f, "w", w));
        t.srcH = static_cast<uint16_t>(num(f, "h", h));
        t.tgtX = static_cast<uint16_t>(num(f, "x_offset", 0));
        t.tgtY = static_cast<uint16_t>(num(f, "y_offset", 0));
        t.tgtW = static_cast<uint16_t>(num(f, "crop_width", t.srcW));
        t.tgtH = static_cast<uint16_t>(num(f, "crop_height", t.srcH));
        t.boundW = static_cast<uint16_t>(num(f, "original_width", w));
        t.boundH = static_cast<uint16_t>(num(f, "original_height", h));
        // Its pixels, for collision masks and sprite_save.
        const auto& p = G.pages()[static_cast<size_t>(pages[page])];
        std::vector<uint8_t> px(static_cast<size_t>(t.srcW) * t.srcH * 4, 0);
        for (int y = 0; y < t.srcH && t.srcY + y < p.h; y++)
            if (t.srcX < p.w)
                std::copy_n(&p.pixels[(static_cast<size_t>(t.srcY + y) * p.w + t.srcX) * 4],
                            static_cast<size_t>(std::min<int>(t.srcW, p.w - t.srcX)) * 4, &px[static_cast<size_t>(y) * t.srcW * 4]);
        int32_t item = static_cast<int32_t>(rt.dw.tpag.size());
        g_framePixels[item] = std::move(px);
        rt.dw.tpag.push_back(t);
        s.frames.push_back(item);
    }
    s.marginLeft = num(d, "bbox_left", 0);
    s.marginTop = num(d, "bbox_top", 0);
    s.marginRight = num(d, "bbox_right", w - 1);
    s.marginBottom = num(d, "bbox_bottom", h - 1);
    std::vector<Value> masks = elements(memberValue(rt, d, "masks"));
    if (Value one = memberValue(rt, d, "mask"); one.isArray()) masks = {one};
    for (const Value& m : masks) {  // a number per pixel
        const int stride = (w + 7) / 8;
        g_masks.emplace_back(static_cast<size_t>(stride) * h, 0);
        std::vector<Value> bits = elements(m);
        for (size_t i = 0; i < bits.size() && i < static_cast<size_t>(w) * h; i++)
            if (bits[i].truthy()) g_masks.back()[i / w * stride + i % w / 8] |= static_cast<uint8_t>(0x80 >> (i % w % 8));
        s.masks.push_back(g_masks.back().data());
    }
    s.colKind = !s.masks.empty() ? 1 : member(rt, d, "rotated_bounds", 0) > 0 ? 2 : 0;
    if (Value n = memberValue(rt, d, "nineslice"); n.isObject()) {
        s.nineSlice.enabled = true;
        s.nineSlice.left = num(n, "left", 0);
        s.nineSlice.top = num(n, "top", 0);
        s.nineSlice.right = num(n, "right", 0);
        s.nineSlice.bottom = num(n, "bottom", 0);
        const char* modes[5] = {"tilemode_left", "tilemode_top", "tilemode_right", "tilemode_bottom", "tilemode_centre"};
        for (int i = 0; i < 5; i++) s.nineSlice.modes[i] = num(n, modes[i], 0);
    }
}
GMFN(texturegroup_add) {  // (name, file, buffer or array of them, struct or JSON)
    const std::string name = S(0);
    for (auto& g : rt.dw.textureGroups)
        if (g.name == name) {
            rt.vm.error("texturegroup_add: a texture group called " + name + " already exists");
            return Value();
        }
    Value info = ARG(2);
    bool ok = true;
    if (info.isString()) info = jsonToValue(rt, info.str(), ok);
    Value sprites = memberValue(rt, info, "sprites");
    if (!ok || !sprites.isObject()) {
        rt.vm.error("texturegroup_add: the sprite data has no \"sprites\"");
        return Value();
    }
    std::vector<Value> sources = ARG(1).isArray() ? elements(ARG(1)) : std::vector<Value>{ARG(1)};
    TextureGroup g;
    g.name = name;
    g.added = true;
    std::vector<int> pages;
    for (const Value& from : sources) {
        std::vector<uint8_t> data, px;
        if (from.isString()) {
            if (FILE* f = std::fopen(rt.files->readPath(from.str()).c_str(), "rb")) {
                uint8_t part[65536];
                size_t n;
                while ((n = std::fread(part, 1, sizeof part, f)) > 0) data.insert(data.end(), part, part + n);
                std::fclose(f);
            }
        } else if (std::vector<uint8_t>* b = bufferBytes(from.toInt())) {
            data = *b;
        }
        int w = 1, h = 1;
        if (!loadImage(data, px, w, h)) {
            rt.log("texturegroup_add: can't read the picture %s", from.toString().c_str());
            w = h = 1;
            px.assign(4, 0);
        }
        pages.push_back(G.addPage(w, h, std::move(px)));
    }
    g.pages.assign(pages.begin(), pages.end());
    sprites.obj()->inst->vars.forEachInOrder([&](int32_t id, const Value& d) {
        Sprite s;
        g_names.push_back(std::string(rt.vm.varName(id)));
        s.name = g_names.back();
        describeSprite(rt, d, pages, s);
        // A sprite of that name stays as it is, but its name now finds the new one.
        g.sprites.push_back(static_cast<int32_t>(rt.dw.sprites.size()));
        rt.dw.sprites.push_back(s);
    });
    rt.dw.textureGroups.push_back(std::move(g));
    return Value();
}
GMFN(texturegroup_delete) {  // (name): only groups texturegroup_add made
    const std::string name = S(0);
    for (size_t i = 0; i < rt.dw.textureGroups.size(); i++) {
        TextureGroup& g = rt.dw.textureGroups[i];
        if (!g.added || g.name != name) continue;
        for (int32_t id : g.sprites) {
            Sprite gone;
            gone.deleted = true;
            for (int32_t item : rt.dw.sprites[id].frames) g_framePixels.erase(item);
            rt.dw.sprites[id] = gone;
        }
        for (int32_t page : g.pages) G.removePage(page);
        rt.dw.textureGroups.erase(rt.dw.textureGroups.begin() + static_cast<long>(i));
        return yesNo(true);
    }
    return yesNo(false);
}

// ---- surface pixels
GMFN(surface_getpixel) {  // colour (BGR) at x, y
    std::vector<uint8_t> px;
    if (!G.readSurface(I(0), I(1), I(2), 1, 1, px)) return Value(0.0);
    return Value(static_cast<double>(px[0] | px[1] << 8 | px[2] << 16));
}
GMFN(surface_getpixel_ext) {  // colour with alpha in the top byte
    std::vector<uint8_t> px;
    if (!G.readSurface(I(0), I(1), I(2), 1, 1, px)) return Value(0.0);
    return Value(static_cast<double>(static_cast<uint32_t>(px[0] | px[1] << 8 | px[2] << 16) |
                                     static_cast<uint32_t>(px[3]) << 24));
}
// buffer_get_surface(buffer, surface, offset) (GMS 1.4: buffer, surface, mode, offset, modulo)
static size_t surfaceBufferOffset(Value* args, int argc) {
    return static_cast<size_t>(std::max(0, argc >= 5 ? I(3) : I(2)));
}
static bool surfaceAndBuffer(Runner& rt, const char* function, Value* args, int argc) {
    if (G.surfaceExists(I(1)) && bufferBytes(I(0))) return true;
    if (!G.surfaceExists(I(1))) rt.vm.error("surface does not exist " + std::to_string(I(1)));
    else rt.vm.error(std::string(function) + ": buffer " + std::to_string(I(0)) + " does not exist");
    return false;
}
GMFN(buffer_get_surface) {
    if (!surfaceAndBuffer(rt, "buffer_get_surface", args, argc)) return Value();
    std::vector<uint8_t> px;
    G.readSurfacePixels(I(1), px);
    bufferWriteRows(I(0), surfaceBufferOffset(args, argc), px, G.surfaceRowBytes(I(1)));
    return Value();
}
GMFN(buffer_set_surface) {
    if (!surfaceAndBuffer(rt, "buffer_set_surface", args, argc)) return Value();
    // GameMaker leaves the surface alone when the buffer holds less than all of it.
    const std::vector<uint8_t>& b = *bufferBytes(I(0));
    size_t off = surfaceBufferOffset(args, argc), size = G.surfaceRowBytes(I(1)) * G.surfaceHeight(I(1));
    if (off + size <= b.size()) G.writeSurfacePixels(I(1), b.data() + off);
    return Value();
}
GMFN(surface_save) {
    std::vector<uint8_t> px;
    int s = I(0);
    if (G.readSurface(s, 0, 0, G.surfaceWidth(s), G.surfaceHeight(s), px))
        writePng(rt.files->writePath(S(1)), px.data(), G.surfaceWidth(s), G.surfaceHeight(s));
    return Value();
}
GMFN(surface_save_part) {  // (surface, fname, x, y, w, h)
    std::vector<uint8_t> px;
    if (G.readSurface(I(0), I(2), I(3), I(4), I(5), px)) writePng(rt.files->writePath(S(1)), px.data(), I(4), I(5));
    return Value();
}

// screen_save(fname) / screen_save_part(fname, x, y, w, h): the game's picture as a PNG (the
// application surface, or the screen when the game turned it off).
static bool screenPixels(Runner& rt, int x, int y, int w, int h, std::vector<uint8_t>& px, int& outW, int& outH) {
    int app = G.applicationSurface();
    if (G.surfaceExists(app) && !G.drawingGui()) {
        if (w < 0) w = G.surfaceWidth(app), h = G.surfaceHeight(app);
        outW = w, outH = h;
        return G.readSurface(app, x, y, w, h, px);
    }
    int bw, bh;
    std::vector<uint8_t> all;
    if (!G.readBackbuffer(all, bw, bh)) return false;
    if (w < 0) w = bw, h = bh;
    x = std::max(0, x), y = std::max(0, y);
    w = std::min(w, bw - x), h = std::min(h, bh - y);
    if (w <= 0 || h <= 0) return false;
    px.resize(static_cast<size_t>(w) * h * 4);
    for (int r = 0; r < h; r++)
        std::copy_n(&all[(static_cast<size_t>(y + r) * bw + x) * 4], static_cast<size_t>(w) * 4, &px[static_cast<size_t>(r) * w * 4]);
    outW = w, outH = h;
    return true;
}
GMFN(screen_save) {
    std::vector<uint8_t> px;
    int w, h;
    if (screenPixels(rt, 0, 0, -1, -1, px, w, h)) {
        for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;  // the screen is opaque
        writePng(rt.files->writePath(S(0)), px.data(), w, h);
    }
    return Value();
}
GMFN(screen_save_part) {
    std::vector<uint8_t> px;
    int w, h;
    if (screenPixels(rt, I(1), I(2), I(3), I(4), px, w, h)) {
        for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
        writePng(rt.files->writePath(S(0)), px.data(), w, h);
    }
    return Value();
}

void registerSpriteBuiltins(Runner& rt) {
    GMREG(sprite_add_ext);
    GMREG(screen_save); GMREG(screen_save_part);
    GMREG(sprite_create_from_surface); GMREG(sprite_add_from_surface); GMREG(sprite_add); GMREG(sprite_replace);
    GMREG(sprite_delete); GMREG(sprite_duplicate); GMREG(sprite_assign); GMREG(sprite_merge); GMREG(sprite_set_offset);
    GMREG(sprite_get_speed); GMREG(sprite_get_speed_type); GMREG(sprite_set_speed); GMREG(sprite_get_bbox_mode);
    GMREG(sprite_set_bbox_mode); GMREG(sprite_set_bbox); GMREG(sprite_collision_mask); GMREG(sprite_save);
    GMREG(sprite_save_strip); GMREG(sprite_set_alpha_from_sprite); GMREG(sprite_get_tpe);
    GMREG(sprite_get_convex_hull); GMREG(texturegroup_add); GMREG(texturegroup_delete);
    GMREG(surface_getpixel); GMREG(surface_getpixel_ext); GMREG(buffer_get_surface); GMREG(buffer_set_surface);
    GMREG(surface_save); GMREG(surface_save_part);
}

}  // namespace gm
