# The sprites, tile set, objects and rooms of the feature tests' project (make_project.py).
# Pictures are drawn here, pixel by pixel, so that the tests know every colour they read back.

RED, GREEN, BLUE, WHITE = (255, 0, 0, 255), (0, 255, 0, 255), (0, 0, 255, 255), (255, 255, 255, 255)
NONE = (0, 0, 0, 0)

def quarters(x, y, frame):  # red, green / blue, white
    return [[RED, GREEN], [BLUE, WHITE]][y >= 8][x >= 8]

def disc(x, y, frame):
    return WHITE if (x - 15.5) ** 2 + (y - 15.5) ** 2 < 14 ** 2 else NONE

def halves(x, y, frame):  # left, right, both
    return WHITE if frame == 2 or (x >= 4) == (frame == 1) else NONE

def solid(colour):
    return lambda x, y, frame: colour

def steps(x, y, frame):  # alpha 0, 36, 72 ... 252
    return (255, 128, 0, x * 36)

def nine(x, y, frame):  # 24 x 24: corners red, edges green, middle blue with a white dot
    ex, ey = x < 4 or x >= 20, y < 4 or y >= 20
    return RED if ex and ey else GREEN if ex or ey else WHITE if (x, y) == (11, 11) else BLUE

def letter(x, y, frame):  # "A", "B", "C": bars 2, 4 and 6 pixels wide of an 8 x 8 frame
    return WHITE if 1 <= x < 1 + 2 * (frame + 1) and y < 7 else NONE

def tiles(x, y, frame):  # 4 x 4 tiles: empty, full, a slope, a left half; the rest coloured
    n, tx, ty = y // 16 * 4 + x // 16, x % 16, y % 16
    if n == 0: return NONE
    if n == 1: return RED if tx < 8 else GREEN
    if n == 2: return BLUE if tx + ty >= 16 else NONE
    if n == 3: return WHITE if tx < 8 else NONE
    return (n * 16, 255 - n * 16, tx * 16, 255)

# Collision kinds: 0 precise, 1 rectangle, 2 ellipse, 3 diamond, 4 precise per frame, 5 rotated rectangle.
SPRITES = {
    "spr_box": dict(w=16, h=16, draw=quarters),
    "spr_mid": dict(w=16, h=16, draw=quarters, origin=(8, 8)),
    "spr_disc": dict(w=32, h=32, draw=disc, origin=(16, 16), kind=0),
    "spr_frames": dict(w=8, h=8, draw=halves, frames=3, kind=4),
    "spr_rot": dict(w=32, h=8, draw=solid(WHITE), origin=(0, 4), kind=5),
    "spr_ellipse": dict(w=32, h=16, draw=solid(WHITE), origin=(16, 8), kind=2),
    "spr_diamond": dict(w=32, h=16, draw=solid(WHITE), origin=(16, 8), kind=3),
    "spr_alpha": dict(w=8, h=8, draw=steps),
    "spr_white": dict(w=4, h=4, draw=solid(WHITE)),
    "spr_nine": dict(w=24, h=24, draw=nine, nine=(4, 4, 4, 4)),
    "spr_letters": dict(w=8, h=8, draw=letter, frames=3, kind=0),
    "spr_tiles": dict(w=64, h=64, draw=tiles, kind=0),
}
TILESETS = {"ts_tiles": "spr_tiles"}

# Sounds: their audio group and length in seconds. GameMaker names a group's file after the group, in
# small letters, which only shows with a capital in the name (and where files' names are case sensitive).
AUDIO_GROUPS = ["audiogroup_default", "ag_Mixed", "ag_second"]
SOUNDS = {"snd_default": ("audiogroup_default", 0.1), "snd_mixed": ("ag_Mixed", 0.2), "snd_second": ("ag_second", 0.3)}

BALL = dict(shape=0, points=[(16, 16), (14, 14)], density=0.5, restitution=0.5, friction=0.2)
CRATE = dict(shape=1, points=[(0, 0), (16, 0), (16, 16), (0, 16)], density=1.0, restitution=0.0, friction=0.5)
OBJECTS = {
    "obj_base": dict(sprite="spr_box"),
    "obj_child": dict(sprite="spr_mid", parent="obj_base"),
    "obj_wall": dict(sprite="spr_box", solid=True),
    "obj_disc": dict(sprite="spr_disc"),
    "obj_frames": dict(sprite="spr_frames"),
    "obj_rot": dict(sprite="spr_rot"),
    "obj_ellipse": dict(sprite="spr_ellipse"),
    "obj_diamond": dict(sprite="spr_diamond"),
    "obj_mover": dict(sprite="spr_mid"),
    "obj_mover_child": dict(sprite="spr_mid", parent="obj_mover"),
    "obj_gmtest": dict(persistent=True),
    "obj_run_net": dict(),
    "obj_run_save": dict(),
    "obj_saved": dict(sprite="spr_box"),
    "obj_run_ui": dict(),
    "obj_ui_a": dict(sprite="spr_box"),
    "obj_ui_b": dict(sprite="spr_mid"),
    "obj_phy_floor": dict(sprite="spr_box", physics=dict(CRATE, density=0.0)),
    "obj_phy_ball": dict(sprite="spr_disc", physics=BALL),
    "obj_phy_crate": dict(sprite="spr_box", physics=CRATE),
    "obj_phy_sensor": dict(sprite="spr_box", physics=dict(CRATE, density=0.0, sensor=True)),
    "obj_phy_slider": dict(sprite="spr_box", physics=dict(CRATE, density=0.0, kinematic=True)),
    "obj_phy_bare": dict(sprite="spr_mid"),  # gets its fixtures from code
}

# Layers from the front to the back. Tiles: rows of "tile index" plus m (mirror), f (flip), r (rotate).
ROOMS = {
    "rm_gmtest": dict(instances=[("obj_gmtest", 0, 0)]),
    "rm_world": dict(
        instances=[("obj_run_world", 0, 0), ("obj_base", 100, 100), ("obj_child", 140, 100)],
        assets=[("spr_box", 300, 40, dict(scaleX=2.0, scaleY=1.5, rotation=30.0, colour=0x80FF8040))],
        tiles=("ts_tiles", ["0 1 1 0 2 3", "1 0 0 0 2m 3f", "0 0 4 5 2r 6", "0 7mf 8 9 10 11"]),
    ),
    "rm_step": dict(instances=[("obj_run_step", 0, 0)]),
    "rm_draw": dict(instances=[("obj_run_draw", 0, 0)]),
    "rm_physics": dict(instances=[("obj_run_physics", 0, 0), ("obj_phy_floor", 0, 400, dict(scaleX=40.0)),
                                  ("obj_phy_ball", 100, 300), ("obj_phy_crate", 200, 200, dict(rotation=30.0)),
                                  ("obj_phy_crate", 300, 384), ("obj_phy_sensor", 400, 300, dict(scaleX=4.0)),
                                  ("obj_phy_slider", 500, 300)],
                       physics=(0.0, 10.0, 0.03125)),
    "rm_ui": dict(instances=[("obj_run_ui", 0, 0)]),
    "rm_ui_next": dict(instances=[("obj_run_ui", 0, 0)]),
    "rm_net": dict(instances=[("obj_run_net", 0, 0)]),
    "rm_save": dict(instances=[("obj_run_save", 0, 0)]),  # last: loading can upset what runs after it
}

# The UI layers: (type, name, settings, what's in it), for items (type, asset, settings, flex properties).
# They start hidden; rm_ui shows them.
def panel(name, children, **settings): return ("GMRFlexPanel", name, settings, children)
def ui_layer(name, children, **settings): return ("GMRUILayer", name, dict(settings, visible=False), children)
def graphic(sprite, flex={}, **settings): return ("GMRSpriteGraphic", sprite, settings, flex)
def thing(o, flex={}, **settings): return ("GMRInstance", o, settings, flex)
UI = dict(
    gui=[
        ui_layer("ui_hud", [
            panel("p_fixed", [
                graphic("spr_mid", dict(anchor=4, stretchWidth=True, stretchHeight=True, keepAspect=True)),
                thing("obj_ui_a", dict(anchor=0), x=5.0, y=7.0),
                graphic("spr_white", dict(anchor=0, stretchWidth=True, stretchHeight=True), colour=0xFF804020),
            ], width=100, height=60, clipContent=True),
            panel("p_grow", [
                panel("p_half", [graphic("spr_box", dict(tileH=True, tileV=True), x=3.0, y=2.0)], width="50%", height=20),
                panel("p_auto", [thing("obj_ui_b", dict(anchor=4), scaleX=2.0, scaleY=3.0)], marginTop=6),
            ], flexGrow=1.0, height="50%", minHeight=40, marginLeft=7, alignItems=2, justifyContent=1),
            panel("p_corner", [graphic("spr_disc", dict(anchor=8))], positionType=2, width=32, height=32, positionRight=10, positionBottom=10),
        ], flexDirection=2, alignItems=1, paddingLeft=10, paddingTop=20, gapColumn=5.0),
        ui_layer("ui_empty", [], flexDirection=0),
    ],
    views=[
        ui_layer("ui_view", [
            panel("v_box", [
                panel("v_a", [thing("obj_ui_a", dict(anchor=0, stretchWidth=True, stretchHeight=True))], width=40, height=30, marginLeft=4),
                panel("v_clip", [graphic("spr_box", dict(anchor=0), x=-6.0, y=4.0, scaleX=2.0, scaleY=2.0)], width=20, height=16, clipContent=True),
                panel("v_tile", [graphic("spr_letters", dict(tileH=True, tileV=False), y=2.0)], width=50, height=16),
            ], width=200, height=120, flexDirection=0),
        ], flexDirection=0, paddingLeft=16, paddingTop=8),
    ],
)
