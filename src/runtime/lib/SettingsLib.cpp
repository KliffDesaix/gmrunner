// Settings a game can change and read back, and small functions that belong to nothing larger: high
// scores, the graphics state as a ds_map, extension details, audio and window helpers.
#include <algorithm>
#include <cmath>
#include <fstream>

#include "runtime/Audio.h"
#include "runtime/Builtins.h"
#include "runtime/Graphics.h"
#include "runtime/Stores.h"
#include "util/Fs.h"
#include "util/Hash.h"

namespace gm {

#define G (*rt.gfx)
#define A (*rt.audio)

static Value newRow(std::vector<Value> values) {
    Value arr = Value::newArray();
    arr.writableArray()->rows.push_back(std::move(values));
    return arr;
}

// ---- settings without an effect here (or whose effect needs no setting), kept for their getters

struct Setting {
    const char* setter;
    const char* getter;
    Value value;
};
static std::vector<Setting>& settings() {
    static std::vector<Setting> list = {
        // The gesture events' limits (seconds, inches, degrees); gestures aren't recognised here.
        {"gesture_double_tap_time", "gesture_get_double_tap_time", Value(0.1)},
        {"gesture_double_tap_distance", "gesture_get_double_tap_distance", Value(0.1)},
        {"gesture_drag_time", "gesture_get_drag_time", Value(0.16)},
        {"gesture_drag_distance", "gesture_get_drag_distance", Value(0.1)},
        {"gesture_flick_speed", "gesture_get_flick_speed", Value(2.0)},
        {"gesture_pinch_distance", "gesture_get_pinch_distance", Value(0.1)},
        {"gesture_pinch_angle_towards", "gesture_get_pinch_angle_towards", Value(45.0)},
        {"gesture_pinch_angle_away", "gesture_get_pinch_angle_away", Value(45.0)},
        {"gesture_rotate_time", "gesture_get_rotate_time", Value(0.16)},
        {"gesture_rotate_angle", "gesture_get_rotate_angle", Value(5.0)},
        {"gesture_tap_count", "gesture_get_tap_count", Value(1.0)},
        {"http_set_connect_timeout", "http_get_connect_timeout", Value::i32(60000)},
        {"http_set_request_crossorigin", "http_get_request_crossorigin", Value("")},
        // Vector sprites (SWF, SVG) aren't drawn here.
        {"draw_set_swf_aa_level", "draw_get_swf_aa_level", Value(1.0)},
        {"draw_enable_skeleton_blendmodes", "draw_get_enable_skeleton_blendmodes", Value::boolean(false)},
        {"draw_set_svg_aa_level", "draw_get_svg_aa_level", Value(1.0)},
        {"vector_sprite_cache_limit", "vector_sprite_cache_get_limit", Value(67108864.0)},
        {"vector_sprite_cache_prune_age", "vector_sprite_cache_get_prune_age", Value(120.0)},
        {"vector_sprite_cache_prune_fraction", "vector_sprite_cache_get_prune_fraction", Value(0.25)},
        {"font_add_enable_aa", "font_add_get_enable_aa", Value(1.0)},
        {"display_set_sleep_margin", "display_get_sleep_margin", Value(10.0)},
        {"display_set_timing_method", "display_get_timing_method", Value(0.0)},
        {"window_enable_borderless_fullscreen", "window_get_borderless_fullscreen", Value(1.0)},
        {"scheduler_resolution_set", "scheduler_resolution_get", Value(-1.0)},
        {"audio_set_listener_mask", "audio_get_listener_mask", Value(1.0)},
        // Mip maps aren't made, so these change nothing.
        {"gpu_set_tex_mip_filter", "gpu_get_tex_mip_filter", Value(1.0)},
        {"gpu_set_tex_mip_bias", "gpu_get_tex_mip_bias", Value(0.0)},
        {"gpu_set_tex_min_mip", "gpu_get_tex_min_mip", Value(0.0)},
        {"gpu_set_tex_max_mip", "gpu_get_tex_max_mip", Value(16.0)},
        {"gpu_set_tex_max_aniso", "gpu_get_tex_max_aniso", Value(16.0)},
    };
    return list;
}
static Setting& setting(const char* setter) {
    for (Setting& s : settings())
        if (std::string_view(s.setter) == setter) return s;
    return settings()[0];
}
// One pair of functions per entry, so that they can be registered as plain function pointers.
template <size_t N> static Value settingSet(Runner&, Instance*, Instance*, int argc, Value* args) {
    settings()[N].value = argv(args, argc, 0);
    return Value();
}
template <size_t N> static Value settingGet(Runner&, Instance*, Instance*, int, Value*) { return settings()[N].value; }
template <size_t... N> static void registerSettings(Runner& rt, std::index_sequence<N...>) {
    ((N < settings().size() ? (rt.vm.registerBuiltin(settings()[N].setter, settingSet<N>),
                               rt.vm.registerBuiltin(settings()[N].getter, settingGet<N>))
                            : void()),
     ...);
}
// gpu_set_tex_*_ext(sampler, value): only the first sampler is kept.
#define SAMPLER_SETTING(name)                                                                                     \
    GMFN(gpu_set_##name##_ext) { if (I(0) <= 0) setting("gpu_set_" #name).value = ARG(1); return Value(); }      \
    GMFN(gpu_get_##name##_ext) { return setting("gpu_set_" #name).value; }
SAMPLER_SETTING(tex_mip_filter)
SAMPLER_SETTING(tex_mip_bias)
SAMPLER_SETTING(tex_min_mip)
SAMPLER_SETTING(tex_max_mip)
SAMPLER_SETTING(tex_max_aniso)
#undef SAMPLER_SETTING

// Nothing to do: browser and Windows only functions, hints, and the debug overlay.
GMFN(http_set_connect_timeout) { setting("http_set_connect_timeout").value = Value::i32(I(0)); return Value(); }
GMFN(settings_noop) { GM_UNUSED_FN_ARGS; return Value(); }
GMFN(url_get_domain) { GM_UNUSED_FN_ARGS; return Value("localhost"); }  // the page a browser game is on
GMFN(settings_zero) { GM_UNUSED_FN_ARGS; return Value(0.0); }
GMFN(settings_false) { GM_UNUSED_FN_ARGS; return boolV(false); }
GMFN(settings_empty) { GM_UNUSED_FN_ARGS; return Value(""); }

// ---- high scores: ten, best first, kept while the game runs

namespace {
constexpr int kHighScores = 10;
struct HighScore {
    std::string name = "<nobody>";
    double value = 0;
};
HighScore g_scores[kHighScores];
}  // namespace
GMFN(highscore_add) {
    double v = I(1);
    for (int i = 0; i < kHighScores; i++) {
        if (v <= g_scores[i].value) continue;
        std::move_backward(g_scores + i, g_scores + kHighScores - 1, g_scores + kHighScores);
        g_scores[i] = {S(0), v};
        break;
    }
    return Value();
}
GMFN(highscore_clear) {
    std::fill(g_scores, g_scores + kHighScores, HighScore());
    return Value();
}
GMFN(highscore_name) { return I(0) >= 1 && I(0) <= kHighScores ? Value(g_scores[I(0) - 1].name) : Value(""); }
GMFN(highscore_value) { return Value(I(0) >= 1 && I(0) <= kHighScores ? g_scores[I(0) - 1].value : 0.0); }
GMFN(draw_highscore) {  // (x1, y1, x2, y2): names at the left, scores at the right
    double y = I(1), dy = (I(3) - I(1)) / double(kHighScores);
    int align = G.halign;
    for (const HighScore& s : g_scores) {
        G.halign = 0;
        G.drawText(I(0), y, s.name, -1, -1, 1, 1, 0, G.color, G.color, G.color, G.color, G.alpha);
        G.halign = 2;
        G.drawText(I(2), y, Value(s.value).toString(), -1, -1, 1, 1, 0, G.color, G.color, G.color, G.color, G.alpha);
        y += dy;
    }
    G.halign = align;
    return Value();
}

// ---- the graphics state as a ds_map (gpu_get_state, gpu_set_state)

namespace {
struct StateField {
    const char* name;
    double (*get)(const Graphics::GpuState&);
    void (*set)(Graphics::GpuState&, double);
};
#define FIELD(name, member, type) \
    {name, [](const Graphics::GpuState& s) { return static_cast<double>(s.member); }, \
     [](Graphics::GpuState& s, double v) { s.member = static_cast<type>(v); }}
#define FLAG(name, member) \
    {name, [](const Graphics::GpuState& s) { return s.member ? 1.0 : 0.0; }, \
     [](Graphics::GpuState& s, double v) { s.member = v > 0.5; }}
const StateField kStateFields[] = {
    FLAG("blendenable", alphaBlend), FIELD("srcblend", blendSrc, int), FIELD("destblend", blendDst, int),
    FIELD("srcblendalpha", blendSrcA, int), FIELD("destblendalpha", blendDstA, int),
    {"sepalphaenable", [](const Graphics::GpuState& s) { return s.blendSrc != s.blendSrcA || s.blendDst != s.blendDstA ? 1.0 : 0.0; },
     [](Graphics::GpuState&, double) {}},
    FLAG("ztestenable", zTest), FLAG("zwriteenable", zWrite), FIELD("zfunc", zFunc, int), FIELD("cullmode", cull, int),
    FLAG("fogenable", fog), FIELD("fogcolor", fogColor, uint32_t), FIELD("fogstart", fogStart, double),
    FIELD("fogend", fogEnd, double), FLAG("alphatestenable", alphaTest), FIELD("alphatestref", alphaRef, double),
    {"colorwriteenable",
     [](const Graphics::GpuState& s) { return double(s.colorMask[0] | s.colorMask[1] << 1 | s.colorMask[2] << 2 | s.colorMask[3] << 3); },
     [](Graphics::GpuState& s, double v) { for (int i = 0; i < 4; i++) s.colorMask[i] = static_cast<int>(v) >> i & 1; }},
    FLAG("magfilter", filter), FLAG("minfilter", filter),
    {"addressu", [](const Graphics::GpuState& s) { return s.repeat ? 0.0 : 1.0; },
     [](Graphics::GpuState& s, double v) { s.repeat = v < 0.5; }},
    {"addressv", [](const Graphics::GpuState& s) { return s.repeat ? 0.0 : 1.0; },
     [](Graphics::GpuState& s, double v) { s.repeat = v < 0.5; }},
};
#undef FIELD
#undef FLAG
}  // namespace
GMFN(gpu_get_state) {
    int id = rt.ds->maps.create();
    DsMap* m = rt.ds->maps.get(id);
    Graphics::GpuState s = G.gpuState();
    for (const StateField& f : kStateFields) m->set(Value(f.name), Value(f.get(s)));
    // Kept elsewhere, or not at all; gpu_set_state leaves them alone.
    const Renderer::Stencil st = G.renderer().stencil();
    const std::pair<const char*, double> others[] = {
        {"alphatestfunc", 5.0}, {"stencilenable", st.enabled ? 1.0 : 0.0}, {"stencilfunc", double(st.func)},
        {"stencilref", double(st.ref)}, {"stencilreadmask", double(st.readMask)}, {"stencilwritemask", double(st.writeMask)},
        {"stencilfail", double(st.fail)}, {"stencilzfail", double(st.depthFail)}, {"stencilpass", double(st.pass)},
        {"mipfilter", setting("gpu_set_tex_mip_filter").value.num()}, {"mipbias", setting("gpu_set_tex_mip_bias").value.num()},
        {"mipmip", setting("gpu_set_tex_min_mip").value.num()}, {"maxmip", setting("gpu_set_tex_max_mip").value.num()},
        {"maxaniso", setting("gpu_set_tex_max_aniso").value.num()}, {"mipenable", double(G.texMipEnable)}};
    for (auto& [name, value] : others) m->set(Value(name), Value(value));
    return Value(static_cast<double>(id));  // a number even where maps are references
}
GMFN(gpu_set_state) {
    const DsMap* m = rt.ds->maps.get(I(0));
    if (!m) return Value();
    Graphics::GpuState s = G.gpuState();
    for (const StateField& f : kStateFields)
        if (auto it = m->values.find(ValueKey::of(Value(f.name))); it != m->values.end()) f.set(s, it->second.num());
    G.setGpuState(s);
    return Value();
}

// ---- drawing

GMFN(draw_button) {  // (x1, y1, x2, y2, up): a lit and a shaded triangle, and a rectangle over them, two pixels in
    const double x1 = D(0), y1 = D(1), x2 = D(2), y2 = D(3), s = std::max(G.fillShift(), G.shapeShift());
    const uint32_t upper = B(4) ? 0xFFFFFF : 0x808080, lower = B(4) ? 0x808080 : 0xFFFFFF;
    G.primitiveBegin(4);  // pr_trianglelist
    G.primitiveVertex(x1 + s, y1 + s, upper, G.alpha);
    G.primitiveVertex(x2 + s, y1 + s, upper, G.alpha);
    G.primitiveVertex(x1 + s, y2 + s, upper, G.alpha);
    G.primitiveVertex(x2 + s, y1 + s, lower, G.alpha);
    G.primitiveVertex(x2 + s, y2 + s, lower, G.alpha);
    G.primitiveVertex(x1 + s, y2 + s, lower, G.alpha);
    G.primitiveEnd();
    G.drawRect(x1 + 2, y1 + 2, x2 - 2, y2 - 2, false, G.color, G.color, G.color, G.color, G.alpha);
    return Value();
}
GMFN(draw_get_circle_precision) { return Value(static_cast<double>(G.circlePrecision)); }
GMFN(draw_clear_stencil) { G.renderer().clearStencil(I(0)); return Value(); }
GMFN(draw_enable_drawevent) { G.drawEventsEnabled = B(0); return Value(); }
GMFN(application_surface_is_draw_enabled) { return boolV(G.appSurfaceAutoDraw); }
GMFN(surface_has_depth) {
    if (!G.surfaceExists(I(0))) {
        rt.vm.error("surface_has_depth() - surface does not exist!");
        return boolV(false);
    }
    return yesNo(G.renderer().stencilAvailable());
}
GMFN(surface_get_target_depth) { return Value(static_cast<double>(G.surfaceGetTarget())); }
GMFN(surface_get_target_ext) { return Value(I(0) == 0 ? static_cast<double>(G.surfaceGetTarget()) : -1.0); }
GMFN(surface_set_target_ext) { return boolV(I(0) == 0 && G.surfaceSetTarget(I(1))); }  // one target at a time
// Whether a sphere touches what the current view and projection show.
GMFN(sphere_is_visible) {
    const float *v = G.renderer().viewMatrix(), *p = G.renderer().projMatrix();
    double m[4][4];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            m[i][j] = 0;
            for (int k = 0; k < 4; k++) m[i][j] += double(v[i * 4 + k]) * p[k * 4 + j];
        }
    for (int plane = 0; plane < 6; plane++) {
        // left, right, bottom, top, near (z >= 0), far
        int axis = plane / 2;
        double sign = plane % 2 ? -1 : 1, n[4];
        for (int i = 0; i < 4; i++) n[i] = plane == 4 ? m[i][2] : m[i][3] + sign * m[i][axis];
        double len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len > 0 && (n[0] * D(0) + n[1] * D(1) + n[2] * D(2) + n[3]) / len < -D(3)) return boolV(false);
    }
    return boolV(true);
}

// ---- fonts

static const Font* fontOf(Runner& rt, int i) {
    return i >= 0 && static_cast<size_t>(i) < rt.dw.fonts.size() ? &rt.dw.fonts[i] : nullptr;
}
GMFN(font_get_bold) { const Font* f = fontOf(rt, I(0)); return boolV(f && f->bold); }
GMFN(font_get_italic) { const Font* f = fontOf(rt, I(0)); return boolV(f && f->italic); }
GMFN(font_get_fontname) { const Font* f = fontOf(rt, I(0)); return Value(f ? std::string(f->displayName) : std::string()); }
// Sprite fonts count from the space, with one more place than they have letters.
static int spriteFontLetters(Runner& rt, int font) {
    Graphics::RuntimeFontInfo info;
    return G.runtimeFontInfo(font, info) && info.sprite >= 0 ? static_cast<int>(info.glyphs.size()) : -1;
}
GMFN(font_get_first) {
    const Font* f = fontOf(rt, I(0));
    return Value(f ? static_cast<double>(f->rangeStart) : spriteFontLetters(rt, I(0)) >= 0 ? 32.0 : 0.0);
}
GMFN(font_get_last) {
    const Font* f = fontOf(rt, I(0));
    int n = spriteFontLetters(rt, I(0));
    return Value(f ? static_cast<double>(f->rangeEnd) : n >= 0 ? 33.0 + n : 255.0);
}
GMFN(font_get_sdf_enabled) { const Font* f = fontOf(rt, I(0)); return boolV(f && f->sdfSpread > 0); }
GMFN(font_get_sdf_spread) { const Font* f = fontOf(rt, I(0)); return Value(f ? static_cast<double>(f->sdfSpread) : 0.0); }

// ---- extensions

static const DataWin::Extension* extensionNamed(Runner& rt, const std::string& name) {
    for (const auto& e : rt.dw.extensions)
        if (e.name == name) return &e;
    return nullptr;
}
static Value optionValue(const DataWin::ExtensionOption& o) {
    if (o.kind == 0) return yesNo(o.value == "True" || o.value == "true" || o.value == "1");
    if (o.kind == 1) return Value(std::strtod(std::string(o.value).c_str(), nullptr));
    return Value(std::string(o.value));
}
GMFN(extension_exists) { return boolV(extensionNamed(rt, S(0)) != nullptr); }
GMFN(extension_get_version) {
    const auto* e = extensionNamed(rt, S(0));
    return e ? Value(std::string(e->version)) : Value();
}
GMFN(extension_get_option_count) {
    const auto* e = extensionNamed(rt, S(0));
    return e ? Value(static_cast<double>(e->options.size())) : Value();
}
GMFN(extension_get_option_names) {
    const auto* e = extensionNamed(rt, S(0));
    if (!e) return Value();
    std::vector<Value> names;
    for (const auto& o : e->options) names.push_back(Value(std::string(o.name)));
    return newRow(std::move(names));
}
GMFN(extension_get_option_value) {
    if (const auto* e = extensionNamed(rt, S(0)))
        for (const auto& o : e->options)
            if (o.name == S(1)) return optionValue(o);
    return Value();
}
GMFN(extension_get_options) {
    const auto* e = extensionNamed(rt, S(0));
    if (!e) return Value();
    Value st = rt.vm.newStruct(nullptr);
    for (const auto& o : e->options) rt.vm.setInstanceVar(st.obj()->inst, rt.vm.varIdForName(o.name), optionValue(o));
    return st;
}

// ---- audio

static Value dataMap(Runner& rt, std::initializer_list<std::pair<const char*, Value>> fields) {
    int id = rt.ds->maps.create();
    DsMap* m = rt.ds->maps.get(id);
    for (auto& [k, v] : fields) m->set(Value(k), v);
    return refV(RefKind::DsMap, id);
}
GMFN(audio_listener_get_data) {
    if (I(0) != 0) return Value(-1.0);
    const Audio::Listener& l = A.listener;
    return dataMap(rt, {{"x", Value(l.x)}, {"y", Value(l.y)}, {"z", Value(l.z)}, {"vx", Value(l.vx)}, {"vy", Value(l.vy)},
                        {"vz", Value(l.vz)}, {"lookat_x", Value(l.atX)}, {"lookat_y", Value(l.atY)}, {"lookat_z", Value(l.atZ)},
                        {"up_x", Value(l.upX)}, {"up_y", Value(l.upY)}, {"up_z", Value(l.upZ)}});
}
GMFN(audio_get_listener_info) {
    if (I(0) != 0) return Value(-1.0);
    return dataMap(rt, {{"name", Value("default")}, {"mask", Value(1.0)}, {"index", Value(0.0)}});
}
GMFN(audio_sound_get_listener_mask) { GM_UNUSED_FN_ARGS; return Value(1.0); }  // there is one listener
GMFN(audio_group_name) {
    int g = I(0);
    bool known = g >= 0 && static_cast<size_t>(g) < rt.dw.audioGroups.size();
    return known ? Value(std::string(rt.dw.audioGroups[g])) : Value("<undefined>");
}
GMFN(audio_group_get_assets) {
    std::vector<Value> sounds;
    for (size_t i = 0; i < rt.dw.sounds.size(); i++)
        if (rt.dw.sounds[i].group == I(0)) sounds.push_back(refV(RefKind::Sound, static_cast<int32_t>(i)));
    return newRow(std::move(sounds));
}
GMFN(audio_sound_get_asset) {
    int s = I(0) >= Audio::kFirstVoiceId ? A.voiceSound(I(0)) : -1;
    return s >= 0 ? refV(RefKind::Sound, s) : Value();
}
GMFN(audio_sound_get_audio_group) {
    int s = I(0) >= Audio::kFirstVoiceId ? A.voiceSound(I(0)) : I(0);
    return Value(s >= 0 && A.exists(s) ? static_cast<double>(A.soundGroup(s)) : -1.0);
}
GMFN(audio_get_type) {  // 1 for streamed sounds
    int s = I(0) >= Audio::kFirstVoiceId ? A.voiceSound(I(0)) : I(0);
    if (s < 0 || static_cast<size_t>(s) >= rt.dw.sounds.size()) return Value(-1.0);
    return Value((rt.dw.sounds[s].flags & 3) == 0 ? 1.0 : 0.0);
}
GMFN(audio_sync_group_is_paused) { return boolV(A.syncPaused(I(0))); }

// Sounds from buffers: samples of buffer_u8 or buffer_s16; channels are audio_mono 0, audio_stereo 1.
static bool bufferSamples(int buffer, int format, long offset, long length, std::vector<int16_t>& out) {
    const std::vector<uint8_t>* b = bufferBytes(buffer);
    if (!b || offset < 0 || offset > static_cast<long>(b->size())) return false;
    size_t end = std::min(b->size(), static_cast<size_t>(offset + std::max(0L, length)));
    if (format == 1) {
        for (size_t i = static_cast<size_t>(offset); i < end; i++) out.push_back(static_cast<int16_t>(((*b)[i] - 128) << 8));
    } else {
        for (size_t i = static_cast<size_t>(offset); i + 1 < end; i += 2)
            out.push_back(static_cast<int16_t>((*b)[i] | (*b)[i + 1] << 8));
    }
    return true;
}
GMFN(audio_create_buffer_sound) {  // (buffer, format, rate, offset, length, channels)
    std::vector<int16_t> pcm;
    if (!bufferSamples(I(0), I(1), I(3), I(4), pcm)) return Value(-1.0);
    int s = A.createPcmSound(std::move(pcm), I(5) == 0 ? 1 : 2, I(2));
    return s < 0 ? Value(-1.0) : refV(RefKind::Sound, s);
}
GMFN(audio_free_buffer_sound) { A.destroyStream(I(0)); return Value(); }
GMFN(audio_create_play_queue) {  // (format, rate, channels)
    int s = A.createQueue(I(2) == 0 ? 1 : 2, I(1), I(0));
    return s < 0 ? Value(-1.0) : refV(RefKind::Sound, s);
}
GMFN(audio_free_play_queue) { A.destroyStream(I(0)); return Value(); }
GMFN(audio_queue_sound) {  // (queue, buffer, offset, length); Async - Audio Playback tells when it was played
    std::vector<int16_t> pcm;
    if (bufferSamples(I(1), A.queueFormat(I(0)), I(2), I(3), pcm)) A.queueAdd(I(0), I(1), std::move(pcm));
    return Value();
}

// ---- zip files: zip_create, zip_add_file and zip_save

static std::vector<std::vector<std::pair<std::string, std::string>>> g_zips;  // {name in the zip, source file}
static void le(std::string& s, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; i++) s += static_cast<char>(v >> (i * 8));
}
GMFN(zip_create) {
    g_zips.emplace_back();
    return Value(static_cast<double>(g_zips.size() - 1));
}
GMFN(zip_add_file) {  // (zip, name in the zip, file)
    if (I(0) < 0 || static_cast<size_t>(I(0)) >= g_zips.size()) return Value(-1.0);
    g_zips[I(0)].push_back({S(1), S(2)});
    return Value(0.0);
}
GMFN(zip_save) {  // (zip, path): the files, stored as they are; reports as an Async - Save/Load event
    if (I(0) < 0 || static_cast<size_t>(I(0)) >= g_zips.size()) return Value(-1.0);
    std::string out, directory;
    bool ok = true;
    uint32_t count = 0;
    for (auto& [name, file] : g_zips[I(0)]) {
        std::vector<char> data;
        if (!readFile(rt.files->readPath(file), data)) {
            ok = false;
            continue;
        }
        uint32_t crc = crc32(reinterpret_cast<const uint8_t*>(data.data()), data.size()), size = static_cast<uint32_t>(data.size());
        std::string common;  // version, flags, method, time, date, crc, sizes, name and extra length
        le(common, 20, 2), le(common, 0x800, 2), le(common, 0, 2), le(common, 0, 2), le(common, 0x21, 2);
        le(common, crc, 4), le(common, size, 4), le(common, size, 4);
        le(common, static_cast<uint32_t>(name.size()), 2), le(common, 0, 2);
        directory += std::string("PK\1\2") + std::string("\x14\0", 2) + common;
        le(directory, 0, 2), le(directory, 0, 2), le(directory, 0, 2), le(directory, 0, 4);
        le(directory, static_cast<uint32_t>(out.size()), 4);
        directory += name;
        out += std::string("PK\3\4") + common + name;
        out.append(data.begin(), data.end());
        count++;
    }
    uint32_t at = static_cast<uint32_t>(out.size());
    out += directory + "PK\5\6";
    le(out, 0, 4), le(out, count, 2), le(out, count, 2), le(out, static_cast<uint32_t>(directory.size()), 4), le(out, at, 4), le(out, 0, 2);
    std::ofstream f(rt.files->writePath(S(1)), std::ios::binary);
    ok = f.write(out.data(), static_cast<std::streamsize>(out.size())) && ok;
    int id = rt.nextAsyncId++;
    rt.queueAsync(72, {{"id", Value(static_cast<double>(id))}, {"status", Value(ok ? 0.0 : -1.0)}});
    return Value(static_cast<double>(id));
}

// ---- the rest

GMFN(show_debug_message_ext) {  // (format, values)
    std::vector<Value> values;
    if (const GMArray* a = ARG(1).arr(); a && !a->rows.empty()) values = a->rows[0];
    fprintf(stderr, "%s\n", formatPlaceholders(S(0), values.data(), static_cast<int>(values.size())).c_str());
    return Value();
}
GMFN(texturegroup_get_names) {
    std::vector<Value> names;
    for (const auto& g : rt.dw.textureGroups) names.push_back(Value(std::string(g.name)));
    return newRow(std::move(names));
}
GMFN(gamepad_get_button_threshold) { return Value(static_cast<double>(rt.input.buttonThreshold)); }
GMFN(window_minimise) { rt.platform.minimize(true); return Value(); }
GMFN(window_restore) { rt.platform.minimize(false); return Value(); }
GMFN(nameof) { return ARG(0); }  // the compiler has put the name there
// Called with the exception instead of showing it when nothing catches one; returns the handler before.
GMFN(exception_unhandled_handler) {
    Value before = rt.unhandledHandler;
    rt.unhandledHandler = ARG(0);
    return before;
}

void registerSettingsBuiltins(Runner& rt) {
    registerSettings(rt, std::make_index_sequence<48>());
    GMREG(gpu_set_tex_mip_filter_ext); GMREG(gpu_get_tex_mip_filter_ext); GMREG(gpu_set_tex_mip_bias_ext);
    GMREG(gpu_get_tex_mip_bias_ext); GMREG(gpu_set_tex_min_mip_ext); GMREG(gpu_get_tex_min_mip_ext);
    GMREG(gpu_set_tex_max_mip_ext); GMREG(gpu_get_tex_max_mip_ext); GMREG(gpu_set_tex_max_aniso_ext);
    GMREG(gpu_get_tex_max_aniso_ext);
    GMREG(highscore_add); GMREG(highscore_clear); GMREG(highscore_name); GMREG(highscore_value); GMREG(draw_highscore);
    GMREG(gpu_get_state); GMREG(gpu_set_state); GMREG(draw_button); GMREG(draw_get_circle_precision);
    GMREG(draw_clear_stencil); GMREG(draw_enable_drawevent); GMREG(application_surface_is_draw_enabled);
    GMREG(surface_has_depth); GMREG(surface_get_target_depth); GMREG(surface_get_target_ext);
    GMREG(surface_set_target_ext); GMREG(sphere_is_visible); GMREG(font_get_bold); GMREG(font_get_italic);
    GMREG(font_get_fontname); GMREG(font_get_first); GMREG(font_get_last); GMREG(font_get_sdf_enabled); GMREG(font_get_sdf_spread);
    GMREG(extension_exists); GMREG(extension_get_version); GMREG(extension_get_option_count);
    GMREG(extension_get_option_names); GMREG(extension_get_option_value); GMREG(extension_get_options);
    GMREG(audio_listener_get_data); GMREG(audio_get_listener_info); GMREG(audio_sound_get_listener_mask);
    GMREG(audio_group_name); GMREG(audio_group_get_assets); GMREG(audio_sound_get_asset);
    GMREG(audio_sound_get_audio_group); GMREG(audio_get_type); GMREG(audio_sync_group_is_paused);
    GMREG(audio_create_buffer_sound); GMREG(audio_free_buffer_sound); GMREG(audio_create_play_queue);
    GMREG(audio_free_play_queue); GMREG(audio_queue_sound); GMREG(zip_create); GMREG(zip_add_file); GMREG(zip_save);
    GMREG(show_debug_message_ext); GMREG(texturegroup_get_names); GMREG(gamepad_get_button_threshold);
    GMREG(window_minimise); GMALIAS(window_minimize, window_minimise); GMREG(window_restore); GMREG(nameof);
    GMREG(exception_unhandled_handler);
    for (const char* n : {"audio_debug", "audio_sync_group_debug", "audio_throw_on_error", "audio_sound_set_listener_mask",
                          "browser_input_capture", "dbg_control_delete", "dbg_set_section", "dbg_set_view",
                          "debug_input_playback", "debug_input_record", "debug_input_save", "draw_enable_svg_aa",
                          "draw_enable_swf_aa", "font_cache_glyph", "font_set_cache_size", "gamepad_set_option",
                          "gml_pragma", "gml_release_mode", "keyboard_set_numlock", "keyboard_virtual_set_position",
                          "mac_refresh_receipt_validation", "os_request_permission", "os_set_orientation_lock",
                          "shader_enable_corner_id", "sprite_set_cache_size", "sprite_set_cache_size_ext",
                          "texture_global_scale", "texturegroup_set_mode", "window_post_message"})
        rt.vm.registerBuiltin(n, fn_settings_noop);
    for (const char* n : {"device_get_tilt_x", "device_get_tilt_y", "device_get_tilt_z", "gamepad_get_option",
                          "vector_sprite_cache_get_used", "vector_sprite_cache_get_max_used",
                          "vector_sprite_cache_get_oldest_entry_age"})
        rt.vm.registerBuiltin(n, fn_settings_zero);
    for (const char* n : {"device_is_keypad_open", "keyboard_get_numlock", "dbg_view_exists", "dbg_section_exists",
                          "dbg_control_exists", "dbg_get_gamepad_input", "buffer_get_surface_depth",
                          "buffer_set_surface_depth"})
        rt.vm.registerBuiltin(n, fn_settings_false);
    GMREG(url_get_domain); GMREG(http_set_connect_timeout);
}

}  // namespace gm
