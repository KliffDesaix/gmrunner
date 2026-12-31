"""compare.py REFERENCE RESULTS KNOWN [--no-drawing] [--software] [--other-cpu]: gmRunner's results against GameMaker's.

Everything has to be the same, except the runtime's name, what KNOWN lists ("name: why") and what the
reference calls "missing": functions that version of GameMaker didn't have, and gmRunner may.
--no-drawing  leaves the draw.* results out (no GPU, or one that rounds differently)
--software    drawn by Mesa's software OpenGL: colours may be up to 2 steps (of 255) off, and what
              comes out otherwise there (SOFTWARE) is left out
--other-cpu   the reference comes from an Apple Silicon Mac. Other processors round some single
              precision sums differently: movement and physics may be off in the last digits, and a
              few contacts at the very edge of an ellipse come out the other way.
"""
import re
import sys

NUMBER = re.compile(r"-?\d+(?:\.\d+)?")
EDGE_CONTACTS = {"collide.left_turned.meets_disc_big", "collide.ellipse60.meets_disc_big", "collide.diamond20.meets_disc_big"}

# Pixels where an edge runs through their middle, or half-float surfaces, in Mesa's llvmpipe.
SOFTWARE = {"draw." + name for name in """sprite.part_ext sprite.stretched sprite.pos blend.normal blend.factors
    blend.alpha_test shape.lines_fractions shape.circles_small shape.primitives copy.format.rgba16 s1.cylinder s1.lit
    s1.culled s1.model s1.model_moved s1.model_loaded s1.model_written""".split()}


def picture(value):
    """A picture of the drawing tests (gmt_pic) as rows of colours, or None."""
    *rows, key = value.strip('"').split("/")
    if not rows or not re.fullmatch(r"(?: [a-zA-Z0-9][0-9a-f]{8})*", key):
        return None
    colours = {".": (0, 0, 0, 0), **{k[0]: tuple(bytes.fromhex(k[1:])) for k in key.split()}}
    return [[colours.get(letter) for letter in row] for row in rows]


def looks_same(a, b):
    a, b = picture(a), picture(b)
    if not a or not b or [len(r) for r in a] != [len(r) for r in b]:
        return False
    return all(x == y or (x and y and max(abs(p - q) for p, q in zip(x, y)) <= 2)
               for ra, rb in zip(a, b) for x, y in zip(ra, rb))


def read(path):
    results = {}
    with open(path, "rb") as f:
        for line in f.read().decode("utf-8", "surrogateescape").replace("\r", "").split("\n"):
            name, equals, value = line.partition(" = ")
            if equals:
                results[name] = value
    return results


def nearly(a, b):
    if NUMBER.sub("#", a) != NUMBER.sub("#", b):
        return False
    # Whole numbers (ids, steps, counts) stay exact.
    return all(x == y or ("." in x and "." in y and abs(float(x) - float(y)) < 0.05)
               for x, y in zip(NUMBER.findall(a), NUMBER.findall(b)))


def main():
    reference, results = read(sys.argv[1]), read(sys.argv[2])
    with open(sys.argv[3], encoding="utf-8") as f:
        known = {line.split(":")[0] for line in f if ":" in line and not line.startswith("#")}
    skip = known | {"runtime"}
    other_cpu = "--other-cpu" in sys.argv
    if other_cpu:
        skip |= EDGE_CONTACTS
    software = "--software" in sys.argv
    if software:
        skip |= SOFTWARE
    compared = failed = 0
    for name in list(reference) + [n for n in results if n not in reference]:
        if name in skip or reference.get(name) == "missing" or ("--no-drawing" in sys.argv and name.startswith("draw.")):
            continue
        compared += 1
        want, got = reference.get(name), results.get(name)
        if want == got:
            continue
        if other_cpu and want and got and name.startswith(("step.", "phys.")) and nearly(want, got):
            continue
        if software and want and got and name.startswith("draw.") and looks_same(want, got):
            continue
        if not failed:
            print("gmtest: differences from GameMaker (< GameMaker, > gmRunner):", flush=True)
        failed += 1
        for mark, value in (("<", want), (">", got)):
            line = f"{mark} {name}" + (f" = {value}" if value is not None else ": no result")
            sys.stdout.buffer.write(line.encode("utf-8", "surrogateescape") + b"\n")
            sys.stdout.flush()
    if failed:
        print(f"gmtest: {failed} of {compared} results differ")
        return 1
    print(f"gmtest: all {compared} results match GameMaker ({len(known)} known differences: tests/gmtest/known.txt)")
    return 0


sys.exit(main())
