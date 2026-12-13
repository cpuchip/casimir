#!/usr/bin/env python3
"""CAS 054's DOT, CROSS, NORM and PROJ judged by their text (make check; work/054-vectors.md §11): seeded vectors of 1 to 4
entries (integers and fractions, rows and columns, unequal lengths, the zero vector), the four composed with each other
and with 052's and 053's operations on values that carry a square root (a NORM's), each run through golden_check
--record (casim_run, as the calculator calls it) at the arenas h054 uses. The answers are worked here in Python's
fractions with this file's own square-free split, not by casim.

- A value is its entries times one square root SQRT(k), k square-free (§4): products multiply roots, g×SQRT(ab÷g²);
  x ÷ (y×SQRT(k)) is x×SQRT(k) ÷ (y×k); like roots add, unlike ones are UNLIKE_RADICALS; a value of zeros has no root.
  DET of an n×n is DET(E)×SQRT(k)^n; INVERSE is E^-1×SQRT(k)÷k; LINSOLVE's X for A×SQRT(a), B×SQRT(b) is E's X×SQRT(b)÷SQRT(a).
- The form, byte for byte: an entry e×SQRT(k) prints as p×SQRT(k)÷q (no 1×, no ÷1, -SQRT(k) for -1), a rooted answer
  entry by entry (§7); NORM's root is canon's (CAS 048), here worked by the same rule.
- Each case's line fits 191 bytes and every number is below 2^62 (cases past either are left out and counted).
- Arenas: 16,384 judges; 8,800 (the calculator's) must give the same answer; 2,048 the same or NO_ROOM.
Controls first: an answer with one entry's sign turned, a root dropped, and a TOO_LONG for an answer that fits must each
fail. NORM's text is also compared with simplify's SQRT((u1)^2+...) for every plain vector (CAS 048's form).

    scripts/vector-check.py [golden_check]"""
import os
import random
import re
import subprocess
import sys
import tempfile
from fractions import Fraction as F
from math import gcd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
GOLDEN = ARGS[0] if ARGS else os.path.join(ROOT, "build", "golden_check")
LIM = 1 << 62
ARENAS = tuple(int(a) for a in os.environ["MATRIX_ARENAS"].split(",")) if os.environ.get("MATRIX_ARENAS") else (16384, 8800, 2048)
rnd = random.Random(54)
ROOTED = ("[[1,1]]", "[[1,2]]", "[[1,1,1]]", "[[1,2,3]]", "[[1,3]]", "[[2,3]]", "[[1],[2],[2],[1]]")


class Refuse(Exception):
    pass


def sqfree(m):
    """m = c^2 × k, k square-free: (c, k)"""
    c, k, p = 1, m, 2
    while p * p <= k:
        while k % (p * p) == 0:
            k //= p * p
            c *= p
        p += 1
    return c, k


class V:
    """entries e (a list of rows; a number is r = 0 with e = [[x]]) times SQRT(k)"""

    def __init__(self, e, r, c, k=1):
        self.e, self.r, self.c, self.k = e, r, c, k
        if all(x == 0 for row in e for x in row):
            self.k = 1
        for row in e:
            for x in row:
                if abs(x.numerator) >= LIM or x.denominator >= LIM:
                    raise Refuse("TOO_LONG")

    def scale(self, x, k):
        return V([[y * x for y in row] for row in self.e], self.r, self.c, k)


def num(x, k=1):
    return V([[F(x)]], 0, 0, k)


def rootmul(a, b):
    g, k = sqfree(a * b)
    return g, k


def mul(x, y):
    g, k = rootmul(x.k, y.k)
    if x.r and y.r:
        if x.c != y.r:
            raise Refuse("SIZE_MISMATCH")
        e = [[sum(x.e[i][t] * y.e[t][j] for t in range(x.c)) * g for j in range(y.c)] for i in range(x.r)]
        return V(e, x.r, y.c, k)
    s, n = (x, y) if x.r or not y.r else (y, x)
    return s.scale(n.e[0][0] * g, k)


def div(x, y):
    if y.r:
        raise Refuse("NOT_DIFFERENTIABLE")
    if y.e[0][0] == 0:
        raise Refuse("UNDEFINED")
    return mul(x, num(1 / (y.e[0][0] * y.k), y.k))


def add(x, y, s=1):
    if (x.r, x.c) != (y.r, y.c):
        raise Refuse("SIZE_MISMATCH")
    zx, zy = all(v == 0 for v in flat(x) or [x.e[0][0]]), all(v == 0 for v in flat(y) or [y.e[0][0]])
    k = y.k if zx else x.k
    if x.k != y.k and not zx and not zy:
        raise Refuse("UNLIKE_RADICALS")
    return V([[a + s * b for a, b in zip(ra, rb)] for ra, rb in zip(x.e, y.e)], x.r, x.c, k)


def flat(v):
    return [x for row in v.e for x in row]


def isvec(v):
    return v.r and (v.r == 1 or v.c == 1)


def dot(u, v):
    if not isvec(u) or not isvec(v) or len(flat(u)) != len(flat(v)):
        raise Refuse("SIZE_MISMATCH")
    g, k = rootmul(u.k, v.k)
    return num(sum(a * b for a, b in zip(flat(u), flat(v))) * g, k)


def norm(u):
    if not isvec(u):
        raise Refuse("SIZE_MISMATCH")
    s = sum(a * a for a in flat(u)) * u.k
    if abs(s.numerator) >= LIM or s.denominator >= LIM:
        raise Refuse("TOO_LONG")
    if s == 0:
        return num(0)
    c, k = sqfree(s.numerator * s.denominator)
    return num(F(c, s.denominator), k)


def cross(u, v):
    if not isvec(u) or not isvec(v) or len(flat(u)) != 3 or len(flat(v)) != 3:
        raise Refuse("SIZE_MISMATCH")
    a, b = flat(u), flat(v)
    g, k = rootmul(u.k, v.k)
    w = [(a[1] * b[2] - a[2] * b[1]) * g, (a[2] * b[0] - a[0] * b[2]) * g, (a[0] * b[1] - a[1] * b[0]) * g]
    return V([w], 1, 3, k) if u.r == 1 else V([[x] for x in w], 3, 1, k)


def proj(u, v):
    if not isvec(u) or not isvec(v) or len(flat(u)) != len(flat(v)):
        raise Refuse("SIZE_MISMATCH")
    return mul(div(dot(u, v), dot(v, v)), v)


def det_(m):
    m = [list(r) for r in m]
    n, d = len(m), F(1)
    for i in range(n):
        p = next((j for j in range(i, n) if m[j][i]), None)
        if p is None:
            return F(0)
        if p != i:
            m[i], m[p] = m[p], m[i]
            d = -d
        d *= m[i][i]
        for j in range(i + 1, n):
            f = m[j][i] / m[i][i]
            m[j] = [a - f * b for a, b in zip(m[j], m[i])]
    return d


def inv_(m):
    n = len(m)
    a = [list(r) + [F(int(i == j)) for j in range(n)] for i, r in enumerate(m)]
    for i in range(n):
        p = next((j for j in range(i, n) if a[j][i]), None)
        if p is None:
            raise Refuse("SINGULAR")
        a[i], a[p] = a[p], a[i]
        a[i] = [x / a[i][i] for x in a[i]]
        for j in range(n):
            if j != i and a[j][i]:
                f = a[j][i]
                a[j] = [x - f * y for x, y in zip(a[j], a[i])]
    return [r[n:] for r in a]


def det(m):
    if not m.r or m.r != m.c:
        raise Refuse("SIZE_MISMATCH")
    g = 1
    for _ in range(m.r // 2):
        g *= m.k
    return num(det_(m.e) * g, m.k if m.r % 2 else 1)


def inverse(m):
    if not m.r or m.r != m.c:
        raise Refuse("SIZE_MISMATCH")
    return V(inv_(m.e), m.r, m.c, 1).scale(F(1, m.k), m.k)


def linsolve(a, b):
    if a.r != a.c or b.r != a.r:
        raise Refuse("SIZE_MISMATCH")
    x = inv_(a.e)
    e = [[sum(x[i][t] * b.e[t][j] for t in range(a.r)) for j in range(b.c)] for i in range(a.r)]
    g, k = rootmul(a.k, b.k)
    v = V(e, a.r, b.c, 1).scale(F(g, a.k), k)
    v.one = v.k == 1                # its last operation, no root: integers over one number (CAS 053 §8)
    return v


def ftext(q):
    return str(q.numerator) if q.denominator == 1 else f"{q.numerator}÷{q.denominator}"


def etext(x, k):
    if k == 1 or x == 0:
        return ftext(x)
    p, q = x.numerator, x.denominator
    t = ("-" if p < 0 else "") + ("" if abs(p) == 1 else f"{abs(p)}×") + f"SQRT({k})"
    return t + ("" if q == 1 else f"÷{q}")


def text(v):
    if not v.r:
        return etext(v.e[0][0], v.k)
    if getattr(v, "one", False):
        d = 1
        for row in v.e:
            for x in row:
                d = d * x.denominator // gcd(d, x.denominator)
        t = "[" + ",".join("[" + ",".join(str(int(x * d)) for x in row) + "]" for row in v.e) + "]"
        return t + ("" if d == 1 else f"÷{d}")
    return "[" + ",".join("[" + ",".join(etext(x, v.k) for x in row) + "]" for row in v.e) + "]"


def entry():
    if rnd.random() < 0.25:
        return F(rnd.randint(-9, 9), rnd.randint(2, 7))
    return F(rnd.randint(-9, 9))


def vec(n=None, col=None):
    n = n or rnd.randint(1, 4)
    col = rnd.random() < 0.3 if col is None else col
    e = [entry() for _ in range(n)]
    if rnd.random() < 0.03:
        e = [F(0)] * n
    v = V([[x] for x in e], n, 1) if col else V([e], 1, n)
    t = "[" + ",".join(f"[{ftext(x)}]" for x in e) + "]" if col else "[[" + ",".join(ftext(x) for x in e) + "]]"
    return t, v


def rootn():
    w = rnd.choice(ROOTED)
    return f"NORM({w})", norm(V(*({"[[1,1]]": ([[F(1), F(1)]], 1, 2), "[[1,2]]": ([[F(1), F(2)]], 1, 2),
                                    "[[1,1,1]]": ([[F(1)] * 3], 1, 3), "[[1,2,3]]": ([[F(1), F(2), F(3)]], 1, 3),
                                    "[[1,3]]": ([[F(1), F(3)]], 1, 2), "[[2,3]]": ([[F(2), F(3)]], 1, 2),
                                    "[[1],[2],[2],[1]]": ([[F(1)], [F(2)], [F(2)], [F(1)]], 4, 1)}[w])))


def rvec(n=None, col=None):
    """a vector, a third of them times a NORM"""
    t, v = vec(n, col)
    if rnd.random() < 0.34:
        nt, nv = rootn()
        return f"{t}×{nt}", mul(v, nv)
    return t, v


def square(n):
    while True:
        e = [[F(rnd.randint(-5, 5)) for _ in range(n)] for _ in range(n)]
        if det_(e):
            t = "[" + ",".join("[" + ",".join(ftext(x) for x in r) + "]" for r in e) + "]"
            return t, V(e, n, n)


def build():
    """(text, expected value or a Refuse's status)"""
    cases = []

    def add_case(f):
        try:
            t, v = f()
        except Refuse as e:
            return
        cases.append((t, v))

    def safe(f, *a):
        try:
            return f(*a)
        except Refuse as e:
            return str(e)

    for _ in range(900):
        la = rnd.randint(1, 4)
        lb = la if rnd.random() < 0.9 else rnd.randint(1, 4)
        if rnd.random() < 0.3:
            la = lb = 3
        (ta, a), (tb, b) = rvec(la), rvec(lb)
        cases.append((f"DOT({ta},{tb})", safe(dot, a, b)))
        cases.append((f"CROSS({ta},{tb})", safe(cross, a, b)))
        cases.append((f"NORM({ta})", safe(norm, a)))
        cases.append((f"PROJ({ta},{tb})", safe(proj, a, b)))
    for _ in range(300):        # composed
        (ta, a), (tb, b) = rvec(), rvec()
        n = rnd.randint(1, 4)
        tm, m = square(n)
        nt, nv = rootn()
        nt2, nv2 = rootn()
        cases += [
            (f"{ta}÷NORM({ta})", safe(lambda: div(a, norm(a)))),
            (f"NORM({ta})×NORM({tb})", safe(lambda: mul(norm(a), norm(b)))),
            (f"DOT({ta},{tb})÷(NORM({ta})×NORM({tb}))", safe(lambda: div(dot(a, b), mul(norm(a), norm(b))))),
            (f"NORM({ta})+NORM({tb})", safe(lambda: add(norm(a), norm(b)))),
            (f"NORM({ta})-{nt}", safe(lambda: add(norm(a), nv, -1))),
            (f"{ta}+{tb}", safe(lambda: add(a, b))),
            (f"DET({tm}×{nt})", safe(lambda: det(mul(m, nv)))),
            (f"INVERSE({tm}×{nt})", safe(lambda: inverse(mul(m, nv)))),
            (f"TRANSPOSE({ta})", safe(lambda: V([list(r) for r in zip(*a.e)], a.c, a.r, a.k))),
            (f"-{nt}×{ta}", safe(lambda: mul(mul(nv, num(-1)), a))),
            (f"0×{nt}+1", safe(lambda: add(mul(num(0), nv), num(1)))),
        ]
        tb2, b2 = vec(n, True)
        cases.append((f"LINSOLVE({tm}×{nt},{tb2}×{nt2})", safe(lambda: linsolve(mul(m, nv), mul(b2, nv2)))))
        cases.append((f"LINSOLVE({tm}×{nt},{tb2}×{nt})", safe(lambda: linsolve(mul(m, nv), mul(b2, nv)))))
        zt = "[" + ",".join("[" + ",".join("0" for _ in row) + "]" for row in a.e) + "]"
        zv = V([[F(0)] * a.c for _ in range(a.r)], a.r, a.c)
        cases += [
            (f"NORM({ta})-0", safe(lambda: add(norm(a), num(0), -1))),
            (f"0-{nt}", safe(lambda: add(num(0), nv, -1))),
            (f"{nt}+0×{nt2}", safe(lambda: add(nv, mul(num(0), nv2)))),
            (f"{ta}×{nt}+{zt}×{nt2}", safe(lambda: add(mul(a, nv), mul(zv, nv2)))),
            (f"{zt}+{ta}×{nt}", safe(lambda: add(zv, mul(a, nv)))),
        ]
        if rnd.random() < 0.3:
            (tc, cv), (td, dv) = rvec(3), rvec(3)
            cases.append((f"NORM(CROSS({tc},{td}))÷2", safe(lambda: div(norm(cross(cv, dv)), num(2)))))
    return cases


def gc(rows):
    """golden_check --record over rows (op, angle, arena, text): (status, out) each"""
    with tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False, encoding="utf-8") as f:
        for op, angle, arena, t in rows:
            f.write(f"{op}\t35\t23\t{angle}\t35\t{arena}\t65536\t{t}\t\\N\t\\N\n")
        name = f.name
    try:
        out = subprocess.run([GOLDEN, "--record", name], stdout=subprocess.PIPE, text=True, check=True).stdout
    finally:
        os.unlink(name)
    res = []
    for line in out.splitlines():
        parts = line.split("\t")
        res.append((parts[10], parts[11] if len(parts) > 11 else ""))
    assert len(res) == len(rows), (len(res), len(rows))
    return res


def main():
    raw = build()
    cases, left = [], 0
    for t, w in raw:
        if isinstance(w, V) and len(text(w).encode()) > 191:
            left += 1
            continue
        cases.append((t, w))
    res = gc([("matrix", 1, a, t) for t, _ in cases for a in ARENAS])
    by = {a: [res[k * len(ARENAS) + i] for k in range(len(cases))] for i, a in enumerate(ARENAS)}

    def judge(w, st, out):
        if isinstance(w, str):
            return None if st == w else f"want {w}, got {st} {out[:50]}"
        want = text(w)
        return None if (st, out) == ("OK", want) else f"want {want[:70]}, got {st} {out[:70]}"

    ctl = 0
    for k, (t, w) in enumerate(cases):
        st, out = by[16384][k]
        if not isinstance(w, V) or judge(w, st, out):
            continue
        bad = []
        nz = re.search(r"(?<=[\[,])(-?)([1-9S])", out) or re.search(r"^(-?)([1-9S])", out)
        if nz:
            bad.append(out[:nz.start()] + ("" if nz.group(1) else "-") + out[nz.start(2):])
        if "SQRT(" in out:
            bad.append(re.sub(r"×?SQRT\(\d+\)", "", out, count=1))
        bad.append(None)
        for b in bad:
            if (judge(w, "TOO_LONG", "") if b is None else judge(w, "OK", b)) is None:
                print(f"FAIL scripts/vector-check.py: the control {b!r:.80} for {t[:60]} was judged right")
                sys.exit(1)
            ctl += 1
    if ctl < 300:
        print(f"FAIL scripts/vector-check.py: only {ctl} controls ran")
        sys.exit(1)

    wrong, count = 0, {}
    other = [(op, t) for op in ("simplify", "derive") for t in ("NORM(2)", "DOT(1,2)", "CROSS(X)", "PROJ(1,2)+1")]
    for (op, t), (st2, out2) in zip(other, gc([(op, 1, 8800, t) for op, t in other])):
        if (st2, out2) != ("SYNTAX", "1"):
            wrong += 1
            print(f"FAIL scripts/vector-check.py: {op} {t}: {st2} {out2[:40]}, not SYNTAX 1")
    for k, (t, w) in enumerate(cases):
        st, out = by[16384][k]
        why = judge(w, st, out)
        for a in ARENAS[1:]:
            s2 = by[a][k]
            if s2 != by[16384][k] and not (s2[0] == "NO_ROOM" and a < 8800):
                why = why or f"at {a} B: {s2[0]} {s2[1][:40]}, at 16,384 B: {st} {out[:40]}"
        count[st] = count.get(st, 0) + 1
        if why:
            wrong += 1
            if wrong <= 10:
                print(f"FAIL scripts/vector-check.py: {t[:110]}: {why}")
    # NORM's form against simplify's SQRT((u1)^2+...) (CAS 048), every plain vector
    forms = [(t, m.group(1)) for t, _ in cases for m in [re.fullmatch(r"NORM\((\[[-\d÷,\[\]]*\])\)", t)] if m]
    sq = []
    for t, u in forms:
        ents = re.findall(r"-?\d+(?:÷\d+)?", u)
        sq.append("SQRT(" + "+".join(f"({x})^2" for x in ents) + ")")
    sres = gc([("simplify", 1, 16384, s) for s in sq])
    idx = {t: k for k, (t, _) in enumerate(cases)}
    fdiff = 0
    for (t, u), (st2, out2) in zip(forms, sres):
        if (st2, out2) != by[16384][idx[t]]:
            fdiff += 1
            if fdiff <= 5:
                print(f"FAIL scripts/vector-check.py: {t}: matrix {by[16384][idx[t]]}, simplify {st2} {out2}")
    wrong += fdiff
    n2048 = sum(1 for k in range(len(cases)) if by[2048][k][0] == "NO_ROOM" and by[16384][k][0] != "NO_ROOM") if 2048 in by else 0
    print(f"vector check: {len(cases)} cases at {', '.join(map(str, ARENAS))} B ({left} past the line left out), {wrong} wrong; "
          f"{ctl} controls caught; {len(forms)} NORMs as simplify prints them; "
          + ", ".join(f"{k} {v}" for k, v in sorted(count.items())) + f"; NO_ROOM at 2,048 B only: {n2048}")
    sys.exit(1 if wrong else 0)


main()
