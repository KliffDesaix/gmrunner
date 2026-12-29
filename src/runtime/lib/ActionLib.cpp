// Drag-and-drop actions: GameMaker: Studio 1 compiles them into calls to action_* functions. Most
// are another built-in with "relative" applied. From GameMaker Studio 2 on, imported projects bring
// these along as scripts of their own.
#include <algorithm>
#include <cmath>

#include "runtime/Audio.h"
#include "runtime/BuiltinVars.h"
#include "runtime/Builtins.h"
#include "runtime/Graphics.h"

namespace gm {

#define G (*rt.gfx)
#define CALL(...) callBuiltin(rt, self, other, __VA_ARGS__)

static bool g_relative = false;  // of the action that comes next

// "Relative" positions are from the instance.
static double relX(Instance* self, double x) { return g_relative && self ? self->x + x : x; }
static double relY(Instance* self, double y) { return g_relative && self ? self->y + y : y; }
// Relative numbers add to what is there.
static double relTo(double now, double v) { return g_relative ? now + v : v; }
#define X(i) Value(relX(self, D(i)))
#define Y(i) Value(relY(self, D(i)))

GMFN(action_set_relative) { g_relative = B(0); return Value(); }
GMFN(action_nothing) { GM_UNUSED_FN_ARGS; return Value(); }

// ---- questions
static bool compareOp(double difference, int op) {
    switch (op) {
        case 1: return difference < 0;
        case 2: return difference > 0;
        case 3: return difference <= 0;
        case 4: return difference >= 0;
        default: return std::fabs(difference) < 1e-5;
    }
}
GMFN(action_if) { return boolV(B(0)); }
GMFN(action_if_variable) {
    if (ARG(0).isString() || ARG(1).isString()) return boolV(compareOp(compareValues(ARG(0), ARG(1)), I(2)));
    return boolV(compareOp(D(0) - D(1), I(2)));
}
GMFN(action_if_number) { return boolV(compareOp(rt.instanceCountOf(I(0)) - D(1), I(2))); }
GMFN(action_if_score) { return boolV(compareOp(rt.score - D(0), I(1))); }
GMFN(action_if_life) { return boolV(compareOp(rt.lives - D(0), I(1))); }
GMFN(action_if_health) { return boolV(compareOp(rt.health - D(0), I(1))); }
GMFN(action_if_dice) { return boolV(D(0) <= 1 || rt.rng.next() * 1000 * D(0) <= 1000); }
GMFN(action_if_question) {
    Value yes = CALL("show_question", {ARG(0)});
    rt.input.clear();
    return yes;
}
GMFN(action_if_mouse) {  // the button is down, or has just been let go; 0: none is
    if (I(0) < 1 || I(0) > 3) return CALL("mouse_check_button", {Value(0.0)});
    return boolV(CALL("mouse_check_button", {ARG(0)}).truthy() || CALL("mouse_check_button_released", {ARG(0)}).truthy());
}
GMFN(action_if_empty) { return CALL(I(2) ? "place_empty" : "place_free", {X(0), Y(1)}); }
GMFN(action_if_collision) { return boolV(!CALL(I(2) ? "place_empty" : "place_free", {X(0), Y(1)}).truthy()); }
GMFN(action_if_object) { return CALL("place_meeting", {X(1), Y(2), ARG(0)}); }
GMFN(action_if_aligned) { return CALL("place_snapped", {ARG(0), ARG(1)}); }
GMFN(action_if_sound) { return CALL("audio_is_playing", {ARG(0)}); }
GMFN(action_if_next_room) { return boolV(rt.roomNext(rt.room) >= 0); }
GMFN(action_if_previous_room) { return boolV(rt.roomPrevious(rt.room) >= 0); }

// ---- movement
GMFN(action_set_motion) {
    if (!self) return Value();
    if (g_relative) self->addSpeed(D(0), D(1));
    else self->setSpeedDir(D(1), D(0));
    return Value();
}
GMFN(action_set_hspeed) { if (self) self->setHVSpeed(relTo(self->hspeed, D(0)), self->vspeed); return Value(); }
GMFN(action_set_vspeed) { if (self) self->setHVSpeed(self->hspeed, relTo(self->vspeed, D(0))); return Value(); }
GMFN(action_set_friction) { if (self) self->friction = relTo(self->friction, D(0)); return Value(); }
GMFN(action_set_gravity) {
    if (!self) return Value();
    self->gravityDirection = relTo(self->gravityDirection, D(0));
    self->gravity = relTo(self->gravity, D(1));
    return Value();
}
// "Move fixed": one of the directions marked in a 9-character string laid out like a number pad
// (down-left, down, down-right, left, stop, right, up-left, up, up-right), picked at random.
GMFN(action_move) {
    if (!self) return Value();
    static const double kDirs[9] = {225, 270, 315, 180, -1, 0, 135, 90, 45};
    std::string dirs = S(0);
    int marked[9], n = 0;
    for (int i = 0; i < 9 && i < static_cast<int>(dirs.size()); i++)
        if (dirs[i] == '1') marked[n++] = i;
    if (n == 0) return Value();
    int pick = marked[std::min(n - 1, static_cast<int>(rt.rng.next() * n))];
    if (kDirs[pick] < 0) self->setSpeedDir(0, 0);
    else self->setSpeedDir(relTo(self->speed, D(1)), kDirs[pick]);
    return Value();
}
GMFN(action_move_point) { return CALL("move_towards_point", {X(0), Y(1), ARG(2)}); }
GMFN(action_move_to) {
    if (!self) return Value();
    double x = relX(self, D(0)), y = relY(self, D(1));
    self->x = x;
    self->y = y;
    return Value();
}
GMFN(action_move_start) {
    if (self) self->x = self->xstart, self->y = self->ystart;
    return Value();
}
GMFN(action_move_random) { return CALL("move_random", {ARG(0), ARG(1)}); }
GMFN(action_snap) { return CALL("move_snap", {ARG(0), ARG(1)}); }
GMFN(action_wrap) {  // (0 horizontally, 1 vertically, 2 both), only in the direction it moves in
    if (!self) return Value();
    const Sprite* s = self->sprite >= 0 && static_cast<size_t>(self->sprite) < rt.dw.sprites.size()
                          ? &rt.dw.sprites[self->sprite] : nullptr;
    double w = rt.roomWidth + (s ? s->width * self->imageXscale : 0);
    double h = rt.roomHeight + (s ? s->height * self->imageYscale : 0);
    if (I(0) != 1) {
        if (self->hspeed < 0 && self->x < 0) self->x += w;
        else if (self->hspeed > 0 && self->x >= rt.roomWidth) self->x -= w;
    }
    if (I(0) == 1 || I(0) == 2) {
        if (self->vspeed < 0 && self->y < 0) self->y += h;
        else if (self->vspeed > 0 && self->y >= rt.roomHeight) self->y -= h;
    }
    return Value();
}
GMFN(action_reverse_xdir) { if (self) self->setHVSpeed(-self->hspeed, self->vspeed); return Value(); }
GMFN(action_reverse_ydir) { if (self) self->setHVSpeed(self->hspeed, -self->vspeed); return Value(); }
GMFN(action_move_contact) { return CALL(B(2) ? "move_contact_all" : "move_contact_solid", {ARG(0), ARG(1)}); }
GMFN(action_bounce) { return CALL(B(1) ? "move_bounce_all" : "move_bounce_solid", {ARG(0)}); }
GMFN(action_path) { return CALL("path_start", {ARG(0), ARG(1), ARG(2), ARG(3)}); }
GMFN(action_path_end) { return CALL("path_end", {}); }
GMFN(action_path_position) { if (self) self->pathPosition = relTo(self->pathPosition, D(0)); return Value(); }
GMFN(action_path_speed) { if (self) self->pathSpeed = relTo(self->pathSpeed, D(0)); return Value(); }
GMFN(action_linear_step) { return CALL("mp_linear_step", {X(0), Y(1), ARG(2), ARG(3)}); }
GMFN(action_potential_step) { return CALL("mp_potential_step", {X(0), Y(1), ARG(2), ARG(3)}); }

// ---- instances
static Instance* create(Runner& rt, Instance* self, int object, double x, double y) {
    Instance* inst = rt.createInstance(relX(self, x), relY(self, y), object, -1, false);
    if (inst) rt.performEvent(inst, EV_CREATE, 0, self);
    return inst;
}
GMFN(action_create_object) { create(rt, self, I(0), D(1), D(2)); return Value(); }
GMFN(action_create_object_motion) {
    if (Instance* i = create(rt, self, I(0), D(1), D(2))) i->setSpeedDir(D(3), D(4));
    return Value();
}
GMFN(action_create_object_random) {  // one of up to four objects
    int objects[4], n = 0;
    for (int i = 0; i < 4; i++)
        if (I(i) >= 0 && static_cast<size_t>(I(i)) < rt.dw.objects.size()) objects[n++] = I(i);
    if (n) create(rt, self, objects[std::min(n - 1, static_cast<int>(rt.rng.next() * n))], D(4), D(5));
    return Value();
}
GMFN(action_change_object) { return CALL("instance_change", {ARG(0), ARG(1)}); }
GMFN(action_kill_object) { rt.destroyInstance(self); return Value(); }
GMFN(action_kill_position) { return CALL("position_destroy", {X(0), Y(1)}); }
GMFN(action_inherited) { if (self) rt.eventInherited(self, other); return Value(); }
GMFN(action_set_alarm) {
    int a = I(1);
    if (!self || a < 0 || a >= 12) return Value();
    self->alarm[a] = self->alarm[a] < 0 ? D(0) : relTo(self->alarm[a], D(0));
    return Value();
}

// ---- how an instance looks
GMFN(action_sprite_set) {
    if (!self) return Value();
    self->sprite = I(0);
    if (D(1) >= 0) self->imageIndex = D(1);
    self->imageSpeed = D(2);
    return Value();
}
GMFN(action_set_sprite) {  // (sprite, scale)
    if (!self) return Value();
    self->sprite = I(0);
    if (D(1) > 0) self->imageXscale = self->imageYscale = D(1);
    return Value();
}
GMFN(action_sprite_color) {
    if (self) self->imageBlend = C(0), self->imageAlpha = D(1);
    return Value();
}
GMFN(action_sprite_transform) {  // (xscale, yscale, angle, 1 mirror, 2 flip, 3 both)
    if (!self) return Value();
    self->imageXscale = I(3) == 1 || I(3) == 3 ? -D(0) : D(0);
    self->imageYscale = I(3) == 2 || I(3) == 3 ? -D(1) : D(1);
    self->imageAngle = D(2);
    return Value();
}

// ---- timelines
GMFN(action_timeline_set) {  // (timeline, position, paused, loop)
    if (!self) return Value();
    self->timelineIndex = I(0);
    self->timelinePosition = D(1);
    self->timelineRunning = !B(2);
    self->timelineLoop = B(3);
    return Value();
}
GMFN(action_timeline_start) { if (self) self->timelineRunning = true; return Value(); }
GMFN(action_timeline_pause) { if (self) self->timelineRunning = false; return Value(); }
GMFN(action_timeline_stop) {
    if (self) self->timelineRunning = false, self->timelinePosition = 0;
    return Value();
}
GMFN(action_set_timeline_position) { if (self) self->timelinePosition = relTo(self->timelinePosition, D(0)); return Value(); }
GMFN(action_set_timeline_speed) { if (self) self->timelineSpeed = relTo(self->timelineSpeed, D(0)); return Value(); }

// ---- score, lives, health
GMFN(action_set_score) { rt.score = relTo(rt.score, D(0)); return Value(); }
GMFN(action_set_life) {
    setBuiltinVar(rt, self, BV_lives, -1, Value(relTo(rt.lives, D(0))), nullptr, 0);
    return Value();
}
GMFN(action_set_health) {
    setBuiltinVar(rt, self, BV_health, -1, Value(relTo(rt.health, D(0))), nullptr, 0);
    return Value();
}
GMFN(action_draw_score) { return CALL("draw_text", {X(0), Y(1), Value(S(2) + Value(rt.score).toString())}); }
GMFN(action_draw_life) { return CALL("draw_text", {X(0), Y(1), Value(S(2) + Value(rt.lives).toString())}); }
GMFN(action_draw_life_images) {  // (x, y, sprite): one for each life
    double width = CALL("sprite_get_width", {ARG(2)}).num();
    for (int i = 0; i < rt.lives; i++) CALL("draw_sprite", {ARG(2), Value(0.0), Value(relX(self, D(0)) + i * width), Y(1)});
    return Value();
}
GMFN(action_draw_health) {  // (x1, y1, x2, y2, back colour, bar colour), colours out of a list
    static const double kColors[16] = {0x000000, 0x808080, 0xC0C0C0, 0xFFFFFF, 0x000080, 0x008000, 0x008080, 0x800000,
                                       0x800080, 0x808000, 0x0000FF, 0x00FF00, 0x00FFFF, 0xFF0000, 0xFF00FF, 0xFFFF00};
    auto color = [](int i) { return i >= 0 && i < 16 ? kColors[i] : 0; };
    int back = I(4), bar = I(5);
    double low = color(bar - 2), high = low;
    if (bar == 0) low = 0x0000FF, high = 0x00FF00;  // green to red
    if (bar == 1) low = 0x000000, high = 0xFFFFFF;  // white to black
    return CALL("draw_healthbar", {X(0), Y(1), X(2), Y(3), Value(rt.health), Value(color(back - 1)), Value(low), Value(high),
                                   Value(0.0), Value(back >= 1 ? 1.0 : 0.0), Value(1.0)});
}
GMFN(action_highscore_show) {  // the table alone, in the middle of the room
    double x = rt.roomWidth / 2 - 100, y = rt.roomHeight / 2 - 100;
    return CALL("draw_highscore", {Value(x), Value(y), Value(x + 200), Value(y + 200)});
}
GMFN(action_highscore_clear) { return CALL("highscore_clear", {}); }

// ---- drawing
GMFN(action_color) { G.color = C(0); return Value(); }
GMFN(action_font) {
    CALL("draw_set_font", {ARG(0)});
    return CALL("draw_set_halign", {ARG(1)});
}
GMFN(action_draw_sprite) {
    double image = D(3) < 0 && self ? self->imageIndex : D(3);
    return CALL("draw_sprite", {ARG(0), Value(image), X(1), Y(2)});
}
GMFN(action_draw_background) { return CALL(B(3) ? "draw_background_tiled" : "draw_background", {ARG(0), X(1), Y(2)}); }
GMFN(action_draw_text) { return CALL("draw_text", {X(1), Y(2), Value(S(0))}); }
GMFN(action_draw_text_transformed) {
    return CALL("draw_text_transformed", {X(1), Y(2), Value(S(0)), ARG(3), ARG(4), ARG(5)});
}
GMFN(action_draw_variable) { return CALL("draw_text", {X(1), Y(2), Value(S(0))}); }
GMFN(action_draw_rectangle) { return CALL("draw_rectangle", {X(0), Y(1), X(2), Y(3), ARG(4)}); }
GMFN(action_draw_ellipse) { return CALL("draw_ellipse", {X(0), Y(1), X(2), Y(3), ARG(4)}); }
GMFN(action_draw_ellipse_gradient) {
    return CALL("draw_ellipse_color", {X(0), Y(1), X(2), Y(3), ARG(4), ARG(5), Value(0.0)});
}
GMFN(action_draw_gradient_hor) {
    return CALL("draw_rectangle_color", {X(0), Y(1), X(2), Y(3), ARG(4), ARG(5), ARG(5), ARG(4), Value(0.0)});
}
GMFN(action_draw_gradient_vert) {
    return CALL("draw_rectangle_color", {X(0), Y(1), X(2), Y(3), ARG(4), ARG(4), ARG(5), ARG(5), Value(0.0)});
}
GMFN(action_draw_line) { return CALL("draw_line", {X(0), Y(1), X(2), Y(3)}); }
GMFN(action_draw_arrow) { return CALL("draw_arrow", {X(0), Y(1), X(2), Y(3), ARG(4)}); }
GMFN(action_effect) {  // (kind, x, y, size, colour, below)
    return CALL(B(5) ? "effect_create_below" : "effect_create_above", {ARG(0), X(1), Y(2), ARG(3), ARG(4)});
}
GMFN(action_fullscreen) {  // (0 change, 1 fullscreen, 2 window)
    bool on = I(0) == 1 || (I(0) != 2 && !CALL("window_get_fullscreen", {}).truthy());
    return CALL("window_set_fullscreen", {Value(on ? 1.0 : 0.0)});
}
GMFN(action_snapshot) { return CALL("screen_save", {ARG(0)}); }
GMFN(action_set_cursor) {  // (sprite, whether the ordinary one shows too)
    G.cursorSprite = I(0);
    return CALL("window_set_cursor", {Value(B(1) ? 0.0 : -1.0)});
}

// ---- particles: one system, with 16 types and 16 emitters known by their number
static double g_system = -1, g_types[16], g_emitters[16];

static Value particleSystem(Runner& rt) {
    if (g_system < 0) g_system = callBuiltin(rt, nullptr, nullptr, "part_system_create", {}).num();
    return Value(g_system);
}
static double slot(const double (&list)[16], int i) { return i >= 0 && i < 16 ? list[i] : -1; }
static Value particleType(Runner& rt, int i) {
    particleSystem(rt);
    if (i < 0 || i >= 16) return Value(-1.0);
    if (g_types[i] < 0) g_types[i] = callBuiltin(rt, nullptr, nullptr, "part_type_create", {}).num();
    return Value(g_types[i]);
}
static void forgetParticles() {
    std::fill(g_types, g_types + 16, -1.0);
    std::fill(g_emitters, g_emitters + 16, -1.0);
}
GMFN(action_partsyst_create) {
    Value system = particleSystem(rt);
    CALL("part_system_clear", {system});
    CALL("part_system_depth", {system, ARG(0)});
    forgetParticles();
    return Value();
}
GMFN(action_partsyst_destroy) {
    if (g_system >= 0) CALL("part_system_destroy", {Value(g_system)});
    g_system = -1;
    return Value();
}
GMFN(action_partsyst_clear) {
    if (g_system >= 0) CALL("part_particles_clear", {Value(g_system)});
    return Value();
}
GMFN(action_parttype_create) {  // (number, shape, sprite, smallest, largest, growth)
    Value type = particleType(rt, I(0));
    CALL("part_type_shape", {type, ARG(1)});
    CALL("part_type_sprite", {type, ARG(2), Value(1.0), Value(0.0), Value(0.0)});
    return CALL("part_type_size", {type, ARG(3), ARG(4), ARG(5), Value(0.0)});
}
GMFN(action_parttype_create_old) {
    Value type = particleType(rt, I(0));
    CALL("part_type_shape", {type, ARG(1)});
    CALL("part_type_size", {type, ARG(2), ARG(3), Value(0.0), Value(0.0)});
    return CALL("part_type_color2", {type, ARG(4), ARG(5)});
}
GMFN(action_parttype_color) {  // (number, 0 mixed or 1 changing, two colours, two alphas)
    Value type = particleType(rt, I(0));
    CALL(I(1) ? "part_type_color2" : "part_type_color_mix", {type, ARG(2), ARG(3)});
    return CALL("part_type_alpha2", {type, ARG(4), ARG(5)});
}
GMFN(action_parttype_life) { return CALL("part_type_life", {particleType(rt, I(0)), ARG(1), ARG(2)}); }
GMFN(action_parttype_speed) {  // (number, slowest, fastest, two directions, slowing down)
    Value type = particleType(rt, I(0));
    CALL("part_type_speed", {type, ARG(1), ARG(2), Value(-D(5)), Value(0.0)});
    return CALL("part_type_direction", {type, ARG(3), ARG(4), Value(0.0), Value(0.0)});
}
GMFN(action_parttype_gravity) { return CALL("part_type_gravity", {particleType(rt, I(0)), ARG(1), ARG(2)}); }
GMFN(action_parttype_secondary) {  // (number, type and count per step, type and count at its end)
    Value type = particleType(rt, I(0));
    CALL("part_type_step", {type, ARG(2), Value(slot(g_types, I(1)))});
    return CALL("part_type_death", {type, ARG(4), Value(slot(g_types, I(3)))});
}
GMFN(action_partemit_create) {  // (number, shape, xmin, xmax, ymin, ymax)
    int i = I(0);
    if (i < 0 || i >= 16) return Value();
    Value system = particleSystem(rt);
    if (g_emitters[i] < 0) g_emitters[i] = CALL("part_emitter_create", {system}).num();
    return CALL("part_emitter_region", {system, Value(g_emitters[i]), ARG(2), ARG(3), ARG(4), ARG(5), ARG(1), Value(0.0)});
}
GMFN(action_partemit_destroy) {
    if (slot(g_emitters, I(0)) < 0) return Value();
    CALL("part_emitter_destroy", {Value(g_system), Value(g_emitters[I(0)])});
    g_emitters[I(0)] = -1;
    return Value();
}
static Value emit(Runner& rt, const char* how, int emitter, int type, const Value& count) {
    if (slot(g_emitters, emitter) < 0 || slot(g_types, type) < 0) return Value();
    return callBuiltin(rt, nullptr, nullptr, how, {Value(g_system), Value(g_emitters[emitter]), Value(g_types[type]), count});
}
GMFN(action_partemit_burst) { return emit(rt, "part_emitter_burst", I(0), I(1), ARG(2)); }
GMFN(action_partemit_stream) { return emit(rt, "part_emitter_stream", I(0), I(1), ARG(2)); }

// ---- sounds, rooms, the game
GMFN(action_sound) { rt.audio->play(I(0), 0, B(1)); return Value(); }
GMFN(action_end_sound) { return CALL("audio_stop_sound", {ARG(0)}); }
GMFN(action_another_room) { rt.gotoRoom(I(0)); return Value(); }
GMFN(action_next_room) { return CALL("room_goto_next", {}); }
GMFN(action_previous_room) { return CALL("room_goto_previous", {}); }
GMFN(action_current_room) { rt.restartPending = true; return Value(); }
GMFN(action_end_game) { rt.gameEnded = true; return Value(); }
GMFN(action_restart_game) { rt.gameRestartPending = true; return Value(); }
GMFN(action_save_game) { return CALL("game_save", {ARG(0)}); }
GMFN(action_load_game) { return CALL("game_load", {ARG(0)}); }
GMFN(action_message) {
    CALL("show_message", {ARG(0)});
    rt.input.clear();
    return Value();
}
GMFN(action_webpage) { return CALL("url_open", {ARG(0)}); }
GMFN(action_execute_script) {
    int code = argc > 0 ? rt.vm.scriptCode(I(0)) : -1;
    if (code >= 0) rt.vm.call(code, self, other, argc - 1, args + 1);
    return Value();
}
GMFN(action_replace_sprite) {  // (sprite, file, images): it keeps its origin
    int s = I(0);
    if (s < 0 || static_cast<size_t>(s) >= rt.dw.sprites.size() || !CALL("file_exists", {ARG(1)}).truthy()) return Value();
    double x = rt.dw.sprites[s].originX, y = rt.dw.sprites[s].originY;
    return CALL("sprite_replace", {ARG(0), ARG(1), Value(argc > 2 ? D(2) : 1.0), Value(0.0), Value(0.0), Value(x), Value(y)});
}
GMFN(action_replace_background) {
    if (!CALL("file_exists", {ARG(1)}).truthy()) return Value();
    return CALL("background_replace", {ARG(0), ARG(1), Value(0.0), Value(0.0)});
}

void registerActionBuiltins(Runner& rt) {
    g_relative = false;
    g_system = -1;
    forgetParticles();
    GMREG(action_set_relative); GMREG(action_if); GMREG(action_if_variable); GMREG(action_if_number);
    GMREG(action_if_score); GMREG(action_if_life); GMREG(action_if_health); GMREG(action_if_dice);
    GMREG(action_if_question); GMREG(action_if_mouse); GMREG(action_if_empty); GMREG(action_if_collision);
    GMREG(action_if_object); GMREG(action_if_aligned); GMREG(action_if_sound); GMREG(action_if_next_room);
    GMREG(action_if_previous_room);
    GMREG(action_set_motion); GMREG(action_set_hspeed); GMREG(action_set_vspeed); GMREG(action_set_friction);
    GMREG(action_set_gravity); GMREG(action_move); GMREG(action_move_point); GMREG(action_move_to);
    GMREG(action_move_start); GMREG(action_move_random); GMREG(action_snap); GMREG(action_wrap);
    GMREG(action_reverse_xdir); GMREG(action_reverse_ydir); GMREG(action_move_contact); GMREG(action_bounce);
    GMREG(action_path); GMREG(action_path_end); GMREG(action_path_position); GMREG(action_path_speed);
    GMREG(action_linear_step); GMREG(action_potential_step);
    GMREG(action_create_object); GMREG(action_create_object_motion); GMREG(action_create_object_random);
    GMREG(action_change_object); GMREG(action_kill_object); GMREG(action_kill_position); GMREG(action_inherited);
    GMREG(action_set_alarm);
    GMREG(action_sprite_set); GMREG(action_set_sprite); GMREG(action_sprite_color);
    GMALIAS(action_sprite_colour, action_sprite_color); GMREG(action_sprite_transform);
    GMREG(action_timeline_set); GMALIAS(action_set_timeline, action_timeline_set); GMREG(action_timeline_start);
    GMREG(action_timeline_pause); GMREG(action_timeline_stop); GMREG(action_set_timeline_position);
    GMREG(action_set_timeline_speed);
    GMREG(action_set_score); GMREG(action_set_life); GMREG(action_set_health); GMREG(action_draw_score);
    GMREG(action_draw_life); GMREG(action_draw_life_images); GMREG(action_draw_health);
    GMREG(action_highscore_show); GMREG(action_highscore_clear);
    GMREG(action_color); GMALIAS(action_colour, action_color); GMREG(action_font); GMREG(action_draw_sprite);
    GMREG(action_draw_background); GMREG(action_draw_text); GMREG(action_draw_text_transformed);
    GMREG(action_draw_variable); GMREG(action_draw_rectangle); GMREG(action_draw_ellipse);
    GMREG(action_draw_ellipse_gradient); GMREG(action_draw_gradient_hor); GMREG(action_draw_gradient_vert);
    GMREG(action_draw_line); GMREG(action_draw_arrow); GMREG(action_effect); GMREG(action_fullscreen);
    GMREG(action_snapshot); GMREG(action_set_cursor);
    GMREG(action_partsyst_create); GMREG(action_partsyst_destroy); GMREG(action_partsyst_clear);
    GMREG(action_parttype_create); GMREG(action_parttype_create_old); GMREG(action_parttype_color);
    GMALIAS(action_parttype_colour, action_parttype_color); GMREG(action_parttype_life);
    GMREG(action_parttype_speed); GMREG(action_parttype_gravity); GMREG(action_parttype_secondary);
    GMREG(action_partemit_create); GMREG(action_partemit_destroy); GMREG(action_partemit_burst);
    GMREG(action_partemit_stream);
    GMREG(action_sound); GMREG(action_end_sound); GMREG(action_another_room); GMREG(action_next_room);
    GMREG(action_previous_room); GMREG(action_current_room); GMREG(action_end_game); GMREG(action_restart_game);
    GMREG(action_save_game); GMREG(action_load_game); GMREG(action_message); GMREG(action_webpage);
    GMREG(action_execute_script); GMREG(action_replace_sprite); GMREG(action_replace_background);
    // Without a meaning in 1.4 any more, or for things that are gone (CDs, splash screens, waiting).
    for (const char* n : {"action_set_caption", "action_show_info", "action_show_video", "action_sleep", "action_highscore",
                          "action_replace_sound", "action_draw_font", "action_draw_font_old", "action_fill_color",
                          "action_fill_colour", "action_line_color", "action_line_colour", "action_path_old",
                          "action_splash_text", "action_splash_image", "action_splash_web", "action_splash_video",
                          "action_splash_settings", "action_cd_play", "action_cd_stop", "action_cd_pause",
                          "action_cd_resume", "action_cd_present", "action_cd_playing"})
        rt.vm.registerBuiltin(n, fn_action_nothing);
}

}  // namespace gm
