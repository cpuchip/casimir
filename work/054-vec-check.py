#!/usr/bin/env python3
"""CAS 054 check, apart from casim's code: random vectors of 1 to 4 entries (integers and fractions), each of DOT,
CROSS, NORM and PROJ worked in Python's fractions with its own square-free split, then compared byte for byte with
casim's matrix call. NORM's text is also compared with simplify's SQRT(sum of squares) (CAS 048's form).
usage: 054-vec-check.py <casim binary> <cases> <seed>"""
import random, subprocess, sys
from fractions import Fraction as F
from math import isqrt

bin_, n, seed = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
rnd = random.Random(seed)

def run(op, text):
    r = subprocess.run([bin_, op, text, "RAD"], capture_output=True, text=True)
    return r.stdout.strip().replace("\n", " ")

def num(x):
    return str(x.numerator) if x.denominator == 1 else f"{x.numerator}÷{x.denominator}"

def entry():
    if rnd.random() < 0.25:
        q = rnd.randint(2, 7)
        return F(rnd.randint(-9, 9), q)
    return F(rnd.randint(-9, 9))

def typed(x):
    return str(x.numerator) if x.denominator == 1 else f"{x.numerator}÷{x.denominator}"

def vec_text(v, col):
    if col:
        return "[" + ",".join(f"[{typed(x)}]" for x in v) + "]"
    return "[[" + ",".join(typed(x) for x in v) + "]]"

def vec_out(v, col):
    if col:
        return "[" + ",".join(f"[{num(x)}]" for x in v) + "]"
    return "[[" + ",".join(num(x) for x in v) + "]]"

def squarefree(m):
    c, k, p = 1, m, 2
    while p * p <= k:
        while k % (p * p) == 0:
            k //= p * p
            c *= p
        p += 1
    return c, k

def root_text(s):  # sqrt(s), s a Fraction >= 0
    if s == 0:
        return "0"
    a, b = s.numerator, s.denominator
    c, k = squarefree(a * b)
    r = F(c, b)
    if k == 1:
        return num(r)
    p, q = r.numerator, r.denominator
    t = ("" if p == 1 else f"{p}×") + f"SQRT({k})"
    return t + ("" if q == 1 else f"÷{q}")

bad = 0
counts = {}
for i in range(n):
    la = rnd.randint(1, 4)
    lb = la if rnd.random() < 0.9 else rnd.randint(1, 4)
    if rnd.random() < 0.3:
        la = lb = 3
    u = [entry() for _ in range(la)]
    v = [entry() for _ in range(lb)]
    if rnd.random() < 0.03:
        v = [F(0)] * lb
    cu, cv = rnd.random() < 0.3, rnd.random() < 0.3
    tu, tv = vec_text(u, cu), vec_text(v, cv)
    dot = sum(x * y for x, y in zip(u, v))
    cases = []
    cases.append((f"DOT({tu},{tv})", num(dot) if la == lb else "SIZE_MISMATCH"))
    s = sum(x * x for x in u)
    cases.append((f"NORM({tu})", root_text(s)))
    if la == 3 and lb == 3:
        c = [u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0]]
        cases.append((f"CROSS({tu},{tv})", vec_out(c, cu)))
    else:
        cases.append((f"CROSS({tu},{tv})", "SIZE_MISMATCH"))
    if la != lb:
        cases.append((f"PROJ({tu},{tv})", "SIZE_MISMATCH"))
    else:
        vv = sum(y * y for y in v)
        cases.append((f"PROJ({tu},{tv})", "UNDEFINED" if vv == 0 else vec_out([dot / vv * y for y in v], cv)))
    for text, want in cases:
        got = run("matrix", text)
        op = text.split("(")[0]
        counts[op] = counts.get(op, 0) + 1
        if got != want:
            bad += 1
            print("DIFF", text, "casim:", got, "want:", want)
    sq = "+".join(f"({typed(x)})^2" for x in u)
    form = run("simplify", f"SQRT({sq})")
    got = run("matrix", f"NORM({tu})")
    counts["form"] = counts.get("form", 0) + 1
    if form != got:
        bad += 1
        print("FORM", tu, "matrix:", got, "simplify:", form)
print("cases", counts, "differ", bad)
sys.exit(1 if bad else 0)
