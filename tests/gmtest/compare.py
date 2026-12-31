"""compare.py REFERENCE RESULTS KNOWN [--no-drawing] [--other-cpu]: gmRunner's results against GameMaker's.

Everything has to be the same, except the runtime's name, what KNOWN lists ("name: why") and what the
reference calls "missing": functions that version of GameMaker didn't have, and gmRunner may.
--no-drawing  leaves the draw.* results out (no GPU, or one that rounds differently)
--other-cpu   the reference comes from an Apple Silicon Mac. Other processors round some single
              precision sums differently: movement and physics may be off in the last digits, and a
              few contacts at the very edge of an ellipse come out the other way.
"""
import re
import sys

NUMBER = re.compile(r"-?\d+(?:\.\d+)?")
EDGE_CONTACTS = {"collide.left_turned.meets_disc_big", "collide.ellipse60.meets_disc_big", "collide.diamond20.meets_disc_big"}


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
