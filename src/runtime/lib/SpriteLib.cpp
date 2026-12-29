// Run-time sprites (sprite_add, sprite_create_from_surface, sprite_delete, ...), sprite settings
// (offset, speed, bounding box, collision mask) and surface pixel access (surface_getpixel,
// buffer_get_surface, surface_save). New sprite frames get their own texture pages.
#include <algorithm>
#include <cstring>
#include <deque>

#include "runtime/Builtins.h"
#include "runtime/Graphics.h"
#include "runtime/Stores.h"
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
GMFN(buffer_get_surface) {
    std::vector<uint8_t>* b = bufferBytes(I(0));
    int surf = I(1);
    if (!b || !G.surfaceExists(surf)) return Value();
    std::vector<uint8_t> px;
    G.readSurface(surf, 0, 0, G.surfaceWidth(surf), G.surfaceHeight(surf), px);
    size_t off = static_cast<size_t>(std::max(0, argc >= 5 ? I(3) : I(2)));
    if (b->size() < off + px.size()) b->resize(off + px.size());
    std::memcpy(b->data() + off, px.data(), px.size());
    return Value();
}
GMFN(buffer_set_surface) {
    std::vector<uint8_t>* b = bufferBytes(I(0));
    int surf = I(1);
    if (!b || !G.surfaceExists(surf)) return Value();
    int w = G.surfaceWidth(surf), h = G.surfaceHeight(surf);
    size_t off = static_cast<size_t>(std::max(0, argc >= 5 ? I(3) : I(2)));
    std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4, 0);
    if (off < b->size()) std::memcpy(px.data(), b->data() + off, std::min(px.size(), b->size() - off));
    G.writeSurface(surf, px.data(), w, h);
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
    if (G.surfaceExists(app)) {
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
    GMREG(surface_getpixel); GMREG(surface_getpixel_ext); GMREG(buffer_get_surface); GMREG(buffer_set_surface);
    GMREG(surface_save); GMREG(surface_save_part);
}

}  // namespace gm
