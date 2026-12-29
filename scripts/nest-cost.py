#!/usr/bin/env python3
"""CAS 076: what a nest costs (make check). limit reads each ABS and each power of 0 beside the point before its walk; read from
the outside in, every ABS had all the ABS below it read again, and 40 of them took 66 times as long (about 20 s on the
calculator by the host's count). No answer shows that, so this measures it: the processor time of build/casim on each nest,
the least of five runs, against that of the same ABS nest around X-1, which is told at once. A nest may cost LIMIT times as
much. The inner ones first cost at most about 5 times, the outer ones first over 100.
    scripts/nest-cost.py"""
import os
import resource
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CLI = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "casim")
LIMIT = 25


def nest(a, inner, b, depth):
    return a * depth + inner + b * depth


BASE = (nest("ABS(", "X-1", ")", 40), "0", "1")
LINES = [("1÷(" + nest("ABS(", "X", ")", 40) + ")", "0", "∞"), (nest("ABS(", "X", ")", 40), "0", "0"),
         (nest("ABS(", "X-ABS(X)", ")", 40), "∞", "0"), (nest("0^(", "X", ")", 40), "1", "1")]


def cost(text, point, want):
    """the least processor time of five runs, in ms"""
    least = None
    for _ in range(5):
        a = resource.getrusage(resource.RUSAGE_CHILDREN)
        p = subprocess.run([CLI, "--arena", "16384", "limit", text, "X", point, "", "RAD"], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, text=True, encoding="utf-8")
        b = resource.getrusage(resource.RUSAGE_CHILDREN)
        if p.stdout.strip() != want:
            sys.exit(f"FAIL scripts/nest-cost.py: limit {text} at {point} is {p.stdout.strip()}, not {want}")
        t = 1000 * (b.ru_utime + b.ru_stime - a.ru_utime - a.ru_stime)
        least = t if least is None else min(least, t)
    return least


def main():
    base = cost(*BASE)
    worst = 0
    for ln in LINES:
        r = cost(*ln) / base
        if r > LIMIT:
            sys.exit(f"FAIL scripts/nest-cost.py: limit {ln[0]} at {ln[1]} costs {r:.0f} times the nest told at once, over {LIMIT}")
        worst = max(worst, r)
    print(f"ok   scripts/nest-cost.py: {len(LINES)} nests 40 deep, at most {worst:.1f} times the one told at once (limit {LIMIT})")


main()
