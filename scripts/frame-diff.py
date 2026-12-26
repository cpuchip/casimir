#!/usr/bin/env python3
"""Two builds' stack frames compared (CAS 074): every function whose frame is larger in the second gcc -fstack-usage report.
For the ESP32-S3, whose table make check can't make (scripts/frame-table.py is the host's). By base name: the largest whole
clone plus every split part, so a function that turns from f.part.0 into f is still compared with itself.

    scripts/frame-diff.py BASE.su NEW.su    exit 1 when a frame grew
    scripts/frame-diff.py                   its own control: a planted growth across such a change of name must be found, and an
                                            empty report refused"""
import re
import sys


def frames(lines):
    whole, parts = {}, {}
    for line in lines:
        f = line.rstrip("\n").split("\t")
        if len(f) < 2:
            continue
        name = f[0].split(":")[-1]
        base = re.split(r"[.$]", name)[0]
        if re.search(r"[.$](part|cold)", name):
            parts[base] = parts.get(base, 0) + int(f[1])
        else:
            whole[base] = max(whole.get(base, 0), int(f[1]))
    return {b: whole.get(b, 0) + parts.get(b, 0) for b in {*whole, *parts}}


def grown(old, new):
    a, b = frames(old), frames(new)
    if len(a.keys() & b.keys()) * 2 <= max(len(a), len(b)):
        return [f"{len(a)} and {len(b)} functions, too few in both: not two reports of one library"]
    return [f"{n}: {a[n]} -> {b[n]}" for n in sorted(b) if n in a and b[n] > a[n]]


def main():
    if len(sys.argv) == 3:
        with open(sys.argv[1], encoding="utf-8") as old, open(sys.argv[2], encoding="utf-8") as new:
            bad = grown(old, new)
        print("\n".join(f"FAIL frames: {x}" for x in bad) or "frame-diff: no frame grew")
        return 1 if bad else 0
    old = ["x.c:9:1:f.part.0\t64\tstatic", "x.c:20:1:g.constprop$0\t80\tstatic", "x.c:30:1:h\t32\tstatic"]
    same = ["x.c:9:1:f\t64\tstatic", "x.c:20:1:g\t64\tstatic", "x.c:30:1:h\t32\tstatic", "x.c:40:1:k\t96\tstatic"]
    more = ["x.c:9:1:f\t112\tstatic", *same[1:]]
    if grown(old, same) or grown(old, more) != ["f: 64 -> 112"] or not grown([], []) or not grown(old, []):
        print("FAIL scripts/frame-diff.py: its control isn't told apart")
        return 1
    print("frame-diff: the planted growth of f.part.0 into f was found, an empty report refused")
    return 0


if __name__ == "__main__":
    sys.exit(main())
