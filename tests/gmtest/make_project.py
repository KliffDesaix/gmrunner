#!/usr/bin/env python3
# Writes the GameMaker project for gmRunner's feature tests (tests/gmtest/gmtest/): GameMaker's
# project files are plain JSON, so the project is generated from the GML in tests/gmtest/src/ and
# the sprites, objects and rooms described in assets.py.
# Build it with GameMaker (Run in the IDE gives the reference results; tools/gmtest.sh builds
# it with Igor and compares gmRunner's results with those).
# GameMaker: Studio 1's functions (gmt_studio1.gml) are scripts in later versions: GameMaker adds its
# own to the projects it imports, and so does this, from the GameMaker installed (GMTEST_RUNTIME).
# With --stubs they are empty instead. That is for gmRunner, which runs its own functions here
# (--builtins-first), and leaves nothing of GameMaker's in the compiled game kept in tests/gmtest/game.
# GMTEST_VERSION=2024 makes the project for that version of GameMaker instead (in gmtest-2024/).
import glob, hashlib, json, os, re, shutil, struct, sys, uuid, zipfile, zlib

here = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(here, "src")
version = os.environ.get("GMTEST_VERSION") or "2026"
out = os.path.join(here, "gmtest" if version == "2026" else "gmtest-" + version)
name = "gmtest"
sys.dont_write_bytecode = True
sys.path.insert(0, here)
from assets import SPRITES, TILESETS, AUDIO_GROUPS, SOUNDS, OBJECTS, ROOMS, UI

shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)

def write(path, data):
    full = os.path.join(out, path)
    os.makedirs(os.path.dirname(full), exist_ok=True)
    with open(full, "wb") as f:
        f.write(data if isinstance(data, bytes) else data.encode())

parent = {"name": name, "path": name + ".yyp"}
resources = []

def ref(kind, asset):
    return {"name": asset, "path": "%s/%s/%s.yy" % (kind, asset, asset)} if asset else None

# One of GameMaker's JSON objects: its type comes first, then its name.
def obj(type, name, version="", /, **fields):
    return {"$" + type: version, "%Name": name, **fields, "name": name, "resourceType": type, "resourceVersion": "2.0"}

# The same as GameMaker 2022 wrote it: types without their "$", no compressed tiles, and each frame of
# a sprite with its pictures.
def older(v, sprite=None):
    if isinstance(v, list): return [older(x, sprite) for x in v]
    if not isinstance(v, dict): return v
    kind = v.get("resourceType")
    if kind == "GMSprite": sprite = v
    d = {k: older(x, sprite) for k, x in v.items() if k[0] not in "$%"}
    if kind: d["resourceVersion"] = {"GMProject": "1.6", "GMAudioGroup": "1.3", "GMTextureGroup": "1.3", "GMSequence": "1.4"}.get(kind, "1.0")
    if "name" in d and kind: d["tags"] = []
    if kind == "GMSpriteFrame":
        own = {"name": sprite["name"], "path": "sprites/%s/%s.yy" % (sprite["name"], sprite["name"])}
        bitmap = lambda layer, name: {"FrameId": {"name": v["name"], "path": own["path"]}, "LayerId": layer, "name": name,
                                      "resourceType": "GMSpriteBitmap", "resourceVersion": "1.0", "tags": []}
        d.update(compositeImage=bitmap(None, ""), parent=own,
                 images=[bitmap({"name": l["name"], "path": own["path"]}, "") for l in sprite["layers"]])
    if kind == "GMSequence" and sprite:
        own = {"name": sprite["name"], "path": "sprites/%s/%s.yy" % (sprite["name"], sprite["name"])}
        d.update(spriteId=own, parent=own)
    if "TileCompressedData" in d:
        d["TileSerialiseData"] = d.pop("TileCompressedData")[1:]
        d.pop("TileDataFormat")
    return d
def as_file(data): return json.dumps(older(data) if int(version[:4]) < 2023 else data, indent=2)

def resource(kind, data):
    n = data["name"]
    write("%s/%s/%s.yy" % (kind, n, n), as_file(data))
    resources.append({"id": ref(kind, n)})

# An id that stays the same from one run to the next.
def ident(*what):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "/".join(map(str, what))))

def png(w, h, pixel):
    rows = b"".join(b"\0" + b"".join(bytes(pixel(x, y)) for x in range(w)) for y in range(h))
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))

# Scripts: every src/scripts/*.gml becomes a script asset. One more tells which tests these are.
scripts = {fn[:-4]: open(os.path.join(src, "scripts", fn)).read() for fn in sorted(os.listdir(os.path.join(src, "scripts")))}
digest = hashlib.sha1()
for folder, _, files in sorted(os.walk(src)):
    for fn in sorted(files):
        digest.update(open(os.path.join(folder, fn), "rb").read())
scripts["gmt_sources"] = '#macro GMT_SOURCES "%s"\n' % digest.hexdigest()

# The scripts of GameMaker's that the tests call, and those they call themselves.
runtime = os.environ.get("GMTEST_RUNTIME") or (sorted(glob.glob("/Users/Shared/GameMaker*/Cache/runtimes/runtime-%s.*" % version)) or [""])[-1]
with zipfile.ZipFile(os.path.join(runtime, "lib", "compatibility.zip")) as z:
    old = {os.path.basename(n)[:-4]: z.read(n).decode("utf-8-sig") for n in z.namelist() if n.endswith(".gml")}
old["__global_object_depths"] = 'gml_pragma("global", "__global_object_depths();");\nglobal.__objectID2Depth = [];'
known, todo = {"__init_global"}, set(re.findall(r"\w+", "\n".join(scripts.values()))) & set(old)
stubs = "--stubs" in sys.argv
while todo:
    s = todo.pop()
    known.add(s)
    scripts[s] = "function %s() {\n%s\n}\n" % (s, "" if stubs else old[s])
    if not stubs:
        words = set(re.findall(r"\w+", old[s])) | {n for n in old if n.startswith("__init_") and n[7:] in s} | \
                ({"__init_d3d"} if "e__YYM" in old[s] else set()) | \
                ({"__global_object_depths"} if "__objectID2Depth" in old[s] else set())
        todo |= (words & set(old)) - known

for s, code in scripts.items():
    write("scripts/%s/%s.gml" % (s, s), code)
    resource("scripts", obj("GMScript", s, "v1", isCompatibility=False, isDnD=False, parent=parent))

group = {"name": "Default", "path": "texturegroups/Default"}
for s, d in SPRITES.items():
    w, h, frames = d["w"], d["h"], d.get("frames", 1)
    layer, ids = ident(s, "layer"), [ident(s, "frame", f) for f in range(frames)]
    keys = []
    for f, i in enumerate(ids):
        image = png(w, h, lambda x, y: d["draw"](x, y, f))
        write("sprites/%s/%s.png" % (s, i), image)
        write("sprites/%s/layers/%s/%s.png" % (s, i, layer), image)
        keys.append({"$Keyframe<SpriteFrameKeyframe>": "", "Channels": {"0": {
            "$SpriteFrameKeyframe": "", "Id": {"name": i, "path": "sprites/%s/%s.yy" % (s, s)},
            "resourceType": "SpriteFrameKeyframe", "resourceVersion": "2.0"}},
            "Disabled": False, "id": ident(s, "key", f), "IsCreationKey": False, "Key": float(f), "Length": 1.0,
            "resourceType": "Keyframe<SpriteFrameKeyframe>", "resourceVersion": "2.0", "Stretch": False})
    solid = [(x, y) for f in range(frames) for y in range(h) for x in range(w) if d["draw"](x, y, f)[3] > 0]
    nine = None
    if "nine" in d:
        left, top, right, bottom = d["nine"]
        nine = {"$GMNineSliceData": "", "bottom": bottom, "enabled": True, "guideColour": [4294902015] * 4,
                "highlightColour": 1728023040, "highlightStyle": 0, "left": left, "resourceType": "GMNineSliceData",
                "resourceVersion": "2.0", "right": right, "tileMode": [0] * 5, "top": top}
    store = lambda t: {"$KeyframeStore<%s>" % t: "", "Keyframes": [], "resourceType": "KeyframeStore<%s>" % t, "resourceVersion": "2.0"}
    track = {"$GMSpriteFramesTrack": "", "builtinName": 0, "events": [], "inheritsTrackColour": True, "interpolation": 1,
             "isCreationTrack": False, "keyframes": dict(store("SpriteFrameKeyframe"), Keyframes=keys), "modifiers": [],
             "name": "frames", "resourceType": "GMSpriteFramesTrack", "resourceVersion": "2.0", "spriteId": None,
             "trackColour": 0, "tracks": [], "traits": 0}
    xo, yo = d.get("origin", (0, 0))
    sequence = obj("GMSequence", s, "v1", autoRecord=True, backdropHeight=768, backdropImageOpacity=0.5, backdropImagePath="",
                   backdropWidth=1366, backdropXOffset=0.0, backdropYOffset=0.0, events=store("MessageEventKeyframe"),
                   eventStubScript=None, eventToFunction={}, length=float(frames), lockOrigin=False,
                   moments=store("MomentsEventKeyframe"), playback=1, playbackSpeed=30.0, playbackSpeedType=0,
                   showBackdrop=True, showBackdropImage=False, timeUnits=1, tracks=[track], visibleRange=None, volume=1.0,
                   xorigin=xo, yorigin=yo)
    resource("sprites", obj("GMSprite", s, "v2", bboxMode=0, bbox_left=min(x for x, y in solid), bbox_right=max(x for x, y in solid),
             bbox_top=min(y for x, y in solid), bbox_bottom=max(y for x, y in solid), collisionKind=d.get("kind", 1),
             collisionTolerance=0, DynamicTexturePage=False, edgeFiltering=False, For3D=False,
             frames=[obj("GMSpriteFrame", i, "v1") for i in ids], gridX=0, gridY=0, height=h, HTile=False,
             layers=[obj("GMImageLayer", layer, blendMode=0, displayName="default", isLocked=False, opacity=100.0, visible=True)],
             nineSlice=nine, origin=9, parent=parent, preMultiplyAlpha=False, sequence=sequence, swatchColours=None,
             swfPrecision=2.525, textureGroupId=group, type=0, VTile=False, width=w))

for t, s in TILESETS.items():
    d = SPRITES[s]
    cols, count = d["w"] // 16, d["w"] // 16 * (d["h"] // 16)
    # The picture GameMaker draws tiles from: each with a border of 2 pixels of its own edge.
    clamp = lambda v: max(0, min(15, v))
    def bordered(x, y):
        return d["draw"](x // 20 * 16 + clamp(x % 20 - 2), y // 20 * 16 + clamp(y % 20 - 2), 0)
    write("tilesets/%s/output_tileset.png" % t, png(cols * 20, d["h"] // 16 * 20, bordered))
    resource("tilesets", obj("GMTileSet", t, autoTileSets=[], macroPageTiles={"SerialiseHeight": 0, "SerialiseWidth": 0, "TileSerialiseData": []},
             out_columns=cols, out_tilehborder=2, out_tilevborder=2, parent=parent, spriteId=ref("sprites", s), spriteNoExport=False,
             textureGroupId=group, tile_count=count, tileAnimationFrames=[],
             tileAnimation={"FrameData": list(range(count)), "SerialiseFrameCount": 1}, tileAnimationSpeed=15.0, tileHeight=16, tilehsep=0, tilevsep=0, tileWidth=16, tilexoff=0, tileyoff=0))

# Sounds: a quiet square wave, 16 bit mono.
for s, (g, seconds) in SOUNDS.items():
    rate = 22050
    samples = b"".join(struct.pack("<h", 2000 if i // 25 % 2 else -2000) for i in range(round(rate * seconds)))
    write("sounds/%s/%s.wav" % (s, s), b"RIFF" + struct.pack("<I", 36 + len(samples)) + b"WAVEfmt " +
          struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16) + b"data" + struct.pack("<I", len(samples)) + samples)
    resource("sounds", obj("GMSound", s, "v2", audioGroupId={"name": g, "path": "audiogroups/" + g}, bitDepth=1, channelFormat=0,
             compression=0, compressionQuality=4, conversionMode=0, duration=seconds, exportDir="", parent=parent, preload=False,
             sampleRate=rate, soundFile=s + ".wav", volume=1.0))

# Objects: src/objects/<obj>/<Event>_<n>.gml (Create_0, Step_0, Draw_0, Other_4 ..., Collision_<obj>)
# with the settings of assets.py, which also has the objects without code.
EVENTS = {"Create": 0, "Destroy": 1, "Alarm": 2, "Step": 3, "Collision": 4, "Other": 7, "Draw": 8, "CleanUp": 12}
folders = os.path.join(src, "objects")
for o in sorted(set(os.listdir(folders)) | set(OBJECTS)):
    d, events = OBJECTS.get(o, {}), []
    for fn in sorted(os.listdir(os.path.join(folders, o))) if os.path.isdir(os.path.join(folders, o)) else []:
        kind, what = fn[:-4].split("_", 1)
        write("objects/%s/%s" % (o, fn), open(os.path.join(folders, o, fn)).read())
        hits = kind == "Collision"
        events.append(obj("GMEvent", "", "v1", collisionObjectId=ref("objects", what) if hits else None,
                          eventNum=0 if hits else int(what), eventType=EVENTS[kind], isDnD=False))
    p = d.get("physics", {})
    resource("objects", obj("GMObject", o, eventList=events, managed=True, overriddenProperties=[], parent=parent,
             parentObjectId=ref("objects", d.get("parent")), persistent=d.get("persistent", False), physicsAngularDamping=0.1,
             physicsDensity=p.get("density", 0.5), physicsFriction=p.get("friction", 0.2), physicsGroup=0,
             physicsKinematic=p.get("kinematic", False), physicsLinearDamping=0.1, physicsObject=bool(p),
             physicsRestitution=p.get("restitution", 0.1), physicsSensor=p.get("sensor", False), physicsShape=p.get("shape", 1),
             physicsShapePoints=[{"x": float(x), "y": float(y)} for x, y in p.get("points", [])], physicsStartAwake=True,
             properties=[], solid=d.get("solid", False), spriteId=ref("sprites", d.get("sprite")), spriteMaskId=None, visible=True))

# A tile: its index and "m" mirrored, "f" flipped, "r" rotated.
def tile(text):
    n = int(text.rstrip("mfr"))
    return n | ("m" in text) << 28 | ("f" in text) << 29 | ("r" in text) << 30

for r, d in ROOMS.items():
    def layer(type, name, depth, /, **fields):
        return obj(type, name, depth=depth, effectEnabled=True, effectType=None, gridX=32, gridY=32, hierarchyFrozen=False,
                   inheritLayerDepth=False, inheritLayerSettings=False, inheritSubLayers=True, inheritVisibility=True,
                   layers=[], properties=[], userdefinedDepth=False, visible=True, **fields)
    item = dict(colour=4294967295, frozen=False, ignore=False, inheritedItemId=None, inheritItemSettings=False,
                rotation=0.0, scaleX=1.0, scaleY=1.0)
    insts = []
    for i, (o, x, y, *more) in enumerate(d["instances"]):
        insts.append(obj("GMRInstance", "inst_%s_%d" % (r, i), "v4", **dict(item, **(more[0] if more else {})), hasCreationCode=False,
                         imageIndex=0, imageSpeed=1.0, inheritCode=False, isDnd=False, objectId=ref("objects", o), properties=[],
                         x=float(x), y=float(y)))
    layers = [layer("GMRInstanceLayer", "Instances", 0, instances=insts)]
    if "assets" in d:
        layers.append(layer("GMRAssetLayer", "Assets", 100, assets=[
            obj("GMRSpriteGraphic", "graphic_%d" % i, "v1", animationSpeed=1.0, headPosition=0.0, spriteId=ref("sprites", s),
                x=float(x), y=float(y), **dict(item, **more)) for i, (s, x, y, more) in enumerate(d["assets"])]))
    if "tiles" in d:
        rows = [[tile(t) for t in row.split()] for row in d["tiles"][1]]
        w, h = 60, 34
        cells = [rows[y][x] if y < len(rows) and x < len(rows[y]) else 0 for y in range(h) for x in range(w)]
        layers.append(layer("GMRTileLayer", "Tiles", 200, tiles={"SerialiseHeight": h, "SerialiseWidth": w, "TileCompressedData": [len(cells)] + cells,
                            "TileDataFormat": 1}, tilesetId=ref("tilesets", d["tiles"][0]), x=0, y=0))
    layers.append(layer("GMRBackgroundLayer", "Background", 300, animationFPS=15.0, animationSpeedType=0, colour=4281545523,
                        hspeed=0.0, htiled=False, spriteId=None, stretch=False, userdefinedAnimFPS=False, vspeed=0.0, vtiled=False, x=0, y=0))
    view = dict(hborder=32, hport=540, hspeed=-1, hview=540, inherit=False, objectId=None, vborder=32, visible=False,
                vspeed=-1, wport=960, wview=960, xport=0, xview=0, yport=0, yview=0)
    gx, gy, metres = d.get("physics", (0.0, 10.0, 0.1))
    resource("rooms", obj("GMRoom", r, "v1", creationCodeFile="", inheritCode=False, inheritCreationOrder=False, inheritLayers=False,
             instanceCreationOrder=[{"name": i["name"], "path": "rooms/%s/%s.yy" % (r, r)} for i in insts], isDnd=False, layers=layers,
             parent=parent, parentRoom=None,
             physicsSettings=dict(inheritPhysicsSettings=False, PhysicsWorld="physics" in d, PhysicsWorldGravityX=gx,
                                  PhysicsWorldGravityY=gy, PhysicsWorldPixToMetres=metres),
             roomSettings=dict(Height=540, inheritRoomSettings=False, persistent=False, Width=960), sequenceId=None,
             views=[view] * 8, viewSettings=dict(clearDisplayBuffer=True, clearViewBackground=False, enableViews=False, inheritViewSettings=False),
             volume=1.0))

# The UI layers, which all rooms share: panels with their settings, and in them panels and items.
def px(v): return {"unit": 1, "value": float(v)}
def pct(v): return {"unit": 2, "value": float(v)}
def lengths(d):  # 50 is pixels, "50%" percent, "auto"
    return {k: v if not k.startswith(("width", "height", "min", "max", "margin", "padding", "position")) or k == "positionType"
            else {"unit": 3, "value": 0.0} if v == "auto" else pct(v[:-1]) if isinstance(v, str) else px(v) for k, v in d.items()}
count = [0]
def ui_node(node):
    kind, n, settings, children = node
    if kind in ("GMRUILayer", "GMRFlexPanel"):
        d = dict(alignItems=4, flexDirection=0, justifyContent=0, nodeColour=4287711474)
        d.update(dict(gridX=32, gridY=32) if kind == "GMRUILayer" else dict(width={"unit": 3, "value": 0.0}, height={"unit": 3, "value": 0.0}))
        d.update(lengths(settings), children=[ui_node(c) for c in children])
        return obj(kind, n, "v1" if kind == "GMRUILayer" else "", **d)
    count[0] += 1
    flex = {"$InstanceFlexProps": "v1", "anchor": 0, "resourceType": "InstanceFlexProps", **children}
    item = dict(colour=4294967295, frozen=False, ignore=False, inheritedItemId=None, inheritItemSettings=False,
                rotation=0.0, scaleX=1.0, scaleY=1.0, x=0.0, y=0.0, flexProperties=flex)
    item.update(settings)
    if kind == "GMRSpriteGraphic":
        return obj(kind, "ui_graphic_%d" % count[0], "v1", animationSpeed=1.0, headPosition=0.0, spriteId=ref("sprites", n), **item)
    return obj("GMRInstance", "ui_inst_%d" % count[0], "v4", hasCreationCode=False, imageIndex=0, imageSpeed=1.0, inheritCode=False,
               isDnd=False, objectId=ref("objects", n), properties=[], **item)
def in_order(v):  # these files have to be in alphabetical order
    if isinstance(v, list): return [in_order(x) for x in v]
    if not isinstance(v, dict): return v
    return {k: in_order(x) for k, x in sorted(v.items(), key=lambda i: (i[0][0] not in "$%", i[0].lower()))}
if UI and int(version[:4]) >= 2024:
    resource("roomui", in_order(obj("GMRoomUI", "RoomUI", locked=False, parent=parent, visible=True,
                                children=[ui_node(n) for n in UI["gui"]], viewspaceChildren=[ui_node(n) for n in UI["views"]])))

# Included files: src/datafiles/* go to the game's working directory.
included = []
dsrc = os.path.join(src, "datafiles")
for fn in sorted(os.listdir(dsrc)) if os.path.isdir(dsrc) else []:
    os.makedirs(os.path.join(out, "datafiles"), exist_ok=True)
    shutil.copy(os.path.join(dsrc, fn), os.path.join(out, "datafiles", fn))
    included.append(obj("GMIncludedFile", fn, CopyToMask=-1, filePath="datafiles"))

write(name + ".yyp", as_file(obj("GMProject", name,
    AudioGroups=[obj("GMAudioGroup", g, targets=-1) for g in AUDIO_GROUPS], configs={"children": [], "name": "Default"},
    defaultScriptType=0, Folders=[], IncludedFiles=included, isEcma=False, LibraryEmitters=[],
    MetaData={"IDEVersion": "2022.0.3.85" if int(version[:4]) < 2023 else "2023.200.0.299"}, resources=resources, RoomOrderNodes=[{"roomId": ref("rooms", r)} for r in ROOMS],
    templateType=None,
    TextureGroups=[obj("GMTextureGroup", "Default", autocrop=True, border=2, compressFormat="bz2", customOptions="", directory="",
                       groupParent=None, isScaled=True, loadType="default", mipsToGenerate=0, targets=-1)])))
print("wrote", out)
