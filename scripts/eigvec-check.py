#!/usr/bin/env python3
"""CAS 056's EIGENVECTORS judged by property (make check; work/056-eigenvectors.md §11): seeded square matrices of 1 to
4 rows (random, symmetric, triangular, P×D×P^-1 with repeated values, Jordan blocks, quadratic companion blocks real
and complex beside rationals and beside each other, one block twice, a cubic companion, singular matrices, fractions,
biquadratic and pure-power companions), each paged through `casim --tsv steps matrix` (casim_step) in four settings
(35, 35 with the complex bit, STU with it, 33 with it, which reads none), and judged:

1. page 0 is EIGENVALUES(A)'s line, byte for byte (golden_check, casim_run), and page k is "X=" and page 0's k-th
   root, its (MULT m) included, then ", g VECTOR: " or ", g VECTORS: " and g columns, or ", NO VECTOR: DEGREE d";
2. a vector page, by property, in this file's own Q(√s) (two fractions an entry, s read from λ's text): λ a root of
   det(λ·I-A); g = n - rank(A-λ·I); the vectors independent; each first nonzero entry 1, at a different place in
   each, the others 0 there (A285 item 5); (A-λ·I)×v = 0;
3. a NO VECTOR page: d is 3 or 4, A's characteristic polynomial (cofactors, fractions) has an irreducible factor over Q
   of degree d (rational roots by the rational root test, a quartic's quadratic factors from its numeric roots,
   divided exactly), and λ, worked to 60 digits, is its root to 40;
4. the plain call (A285 item 7) is the pages joined by " | " where that fits 191 bytes, else TOO_LONG; at 8,800 B the
   same, at 2,048 B the same or NO_ROOM; --decimal pages the same pages (abacus #24207), page 0 being EIGENVALUES'
   line under →DEC and each root as it prints there.

Controls first: an entry changed, a vector scaled, a vector dropped, the count off by one, and a DEGREE off by one,
each judged wrong by 2 or 3. Then the refusals (§3): anything around EIGENVECTORS, a value with a root, not square;
simplify and derive read EIGENVECTORS( as SYNTAX; steps on another matrix text is BAD_ARG.

    scripts/eigvec-check.py [casim] [golden_check]     (MATRIX_ARENAS=16384 for the plain call at one arena)"""
import os
import random
import re
import subprocess
import sys
import tempfile
from decimal import Decimal as D, getcontext
from fractions import Fraction as F

getcontext().prec = 60
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
CASIM = ARGS[0] if ARGS else os.path.join(ROOT, "build", "casim")
GOLDEN = ARGS[1] if len(ARGS) > 1 else os.path.join(ROOT, "build", "golden_check")
ARENAS = tuple(int(a) for a in os.environ["MATRIX_ARENAS"].split(",")) if os.environ.get("MATRIX_ARENAS") else (16384, 8800, 2048)
CX, DEC = 32, 16
rnd = random.Random(56)


def padd(a, b):
    n = max(len(a), len(b))
    return [(a[i] if i < len(a) else 0) + (b[i] if i < len(b) else 0) for i in range(n)]


def pmul(a, b):
    r = [F(0)] * (len(a) + len(b) - 1)
    for i, x in enumerate(a):
        for j, y in enumerate(b):
            r[i + j] += x * y
    return r


def pdet(m):
    if len(m) == 1:
        return m[0][0]
    r = [F(0)]
    for j in range(len(m)):
        minor = [row[:j] + row[j + 1:] for row in m[1:]]
        t = pmul(m[0][j], pdet(minor))
        r = padd(r, t if j % 2 == 0 else [-x for x in t])
    return r


def charpoly(a):
    """det(X·I-A): coefficients from X^n down, the first 1"""
    n = len(a)
    m = [[[F(-a[i][j]), F(int(i == j))] for j in range(n)] for i in range(n)]
    c = pdet(m)
    c = c + [F(0)] * (n + 1 - len(c))
    return list(reversed(c[:n + 1]))


def ftext(q):
    return str(q.numerator) if q.denominator == 1 else f"{q.numerator}÷{q.denominator}"


def ptext(c):
    """the polynomial as casim writes it: X^n first, then each nonzero term, a coefficient of ±1 left off but on X^0"""
    n = len(c) - 1
    s = "X" + (f"^{n}" if n > 1 else "")
    for k in range(1, n + 1):
        if c[k] == 0:
            continue
        s += "-" if c[k] < 0 else "+"
        a = abs(c[k])
        if a != 1 or k == n:
            s += ftext(a) + ("×" if k < n else "")
        if k < n:
            s += "X" + (f"^{n - k}" if n - k > 1 else "")
    return s


def mtext(a):
    return "[[" + "],[".join(",".join(ftext(F(x)) for x in row) for row in a) + "]]"


# ---- printed roots, to 60 digits (complex as (re, im)) ----

class Bad(Exception):
    pass


def csqrt(z):
    re_, im = z
    if im != 0:
        raise Bad("SQRT of a complex number")
    return (re_.sqrt(), D(0)) if re_ >= 0 else (D(0), (-re_).sqrt())


def cmul(x, y):
    return (x[0] * y[0] - x[1] * y[1], x[0] * y[1] + x[1] * y[0])


def cdiv(x, y):
    d = y[0] * y[0] + y[1] * y[1]
    if d == 0:
        raise Bad("÷0")
    return ((x[0] * y[0] + x[1] * y[1]) / d, (x[1] * y[0] - x[0] * y[1]) / d)


def value(s):
    toks = re.findall(r"0i1|SQRT\(|\d+|[-+×÷()^]", s)
    if "".join(toks) != s:
        raise Bad(f"unread text in {s!r}")
    pos = [0]

    def peek():
        return toks[pos[0]] if pos[0] < len(toks) else None

    def take():
        pos[0] += 1
        return toks[pos[0] - 1]

    def expr():
        v = term()
        while peek() in ("+", "-"):
            o, w = take(), term()
            v = (v[0] + w[0], v[1] + w[1]) if o == "+" else (v[0] - w[0], v[1] - w[1])
        return v

    def term():
        v = unary()
        while peek() in ("×", "÷"):
            o, w = take(), unary()
            v = cmul(v, w) if o == "×" else cdiv(v, w)
        return v

    def unary():
        if peek() == "-":
            take()
            v = unary()
            return (-v[0], -v[1])
        return power()

    def power():
        v = atom()
        if peek() == "^":
            take()
            e = atom()
            if v[1] != 0 or e[1] != 0 or v[0] <= 0:
                raise Bad("a power of a complex or non-positive number")
            v = ((e[0] * v[0].ln()).exp(), D(0))
        return v

    def atom():
        t = take()
        if t == "0i1":
            return (D(0), D(1))
        if t == "SQRT(":
            v = expr()
            if take() != ")":
                raise Bad("SQRT(")
            return csqrt(v)
        if t == "(":
            v = expr()
            if take() != ")":
                raise Bad("(")
            return v
        if t and t.isdigit():
            return (D(t), D(0))
        raise Bad(f"{t!r} in {s!r}")

    v = expr()
    if pos[0] != len(toks):
        raise Bad(f"left over in {s!r}")
    return v


def parse_line(out):
    """(status words, [(root text, mult)], degree left, cplx count, (c)'s polynomial text or None)"""
    m = re.fullmatch(r"(SOLVED|PARTIAL, DEGREE (\d+) LEFT|NO REAL ROOTS)(?:, (\d+) CPLX)?(?:: (.*?))?(?:; (X\^[^;]*)=0)?", out)
    if not m:
        raise Bad(f"not solve's line: {out!r}")
    left = int(m.group(2) or 0)
    cplx = int(m.group(3) or 0)
    roots = []
    for part in (m.group(4) or "").split("; ") if m.group(4) else []:
        r = re.fullmatch(r"X=(.*?)(?: \(MULT (\d+)\))?", part)
        if not r:
            raise Bad(f"a root {part!r}")
        roots.append((r.group(1), int(r.group(2) or 1)))
    return m.group(1).split(",")[0], roots, left, cplx, m.group(5)




# ---- Q(√s): u + w√s, s an integer (0 for a rational λ, negative for a complex pair) ----

class Q:
    s = 0

    def __init__(self, u, w=0):
        self.u, self.w = F(u), F(w)

    @staticmethod
    def of(x):
        return x if isinstance(x, Q) else Q(x)

    def __add__(a, b):
        b = Q.of(b)
        return Q(a.u + b.u, a.w + b.w)

    __radd__ = __add__

    def __neg__(a):
        return Q(-a.u, -a.w)

    def __sub__(a, b):
        return a + (-Q.of(b))

    def __rsub__(a, b):
        return Q.of(b) - a

    def __mul__(a, b):
        b = Q.of(b)
        return Q(a.u * b.u + Q.s * a.w * b.w, a.u * b.w + a.w * b.u)

    __rmul__ = __mul__

    def inv(a):
        n = a.u * a.u - Q.s * a.w * a.w
        if n == 0:
            raise Bad("÷0 in Q(√s)")
        return Q(a.u / n, -a.w / n)

    def __truediv__(a, b):
        return a * Q.of(b).inv()

    def __rtruediv__(a, b):
        return Q.of(b) * a.inv()

    def zero(a):
        return a.u == 0 and a.w == 0

    def is1(a):
        return a.u == 1 and a.w == 0


def qnum(t):
    """an entry or λ as printed, in Q(√s) (Q.s set from λ first)"""
    if not re.fullmatch(r"[-+0-9()×÷SQRTi]*", t):
        raise Bad(f"not a Q(√s) number: {t!r}")
    e = re.sub(r"SQRT\((\d+)\)×0i1", "T", t)
    e = re.sub(r"SQRT\((\d+)\)", "T", e).replace("0i1", "T").replace("÷", "/").replace("×", "*")
    if "SQRT" in e or "^" in e:
        raise Bad(f"not a Q(√s) number: {t!r}")
    e = re.sub(r"(\d+)", r"Q(\1)", e)
    return eval(e, {"Q": Q, "T": Q(0, 1)})


def field(lam):
    m = re.findall(r"SQRT\((\d+)\)", lam)
    if len(set(m)) > 1:
        raise Bad(f"two roots in {lam!r}")
    if m:
        return -int(m[0]) if "0i1" in lam else int(m[0])
    return -1 if "0i1" in lam else 0


def rref(m):
    m = [[Q.of(x) for x in row] for row in m]
    rk, piv = 0, []
    for c in range(len(m[0])):
        p = next((i for i in range(rk, len(m)) if not m[i][c].zero()), None)
        if p is None:
            continue
        m[rk], m[p] = m[p], m[rk]
        k = m[rk][c].inv()
        m[rk] = [k * x for x in m[rk]]
        for i in range(len(m)):
            if i != rk and not m[i][c].zero():
                f = m[i][c]
                m[i] = [a - f * b for a, b in zip(m[i], m[rk])]
        rk, piv = rk + 1, piv + [c]
    return rk


def qdet(m):
    if len(m) == 1:
        return Q.of(m[0][0])
    r = Q(0)
    for j in range(len(m)):
        if not Q.of(m[0][j]).zero():
            t = m[0][j] * qdet([row[:j] + row[j + 1:] for row in m[1:]])
            r = r + (t if j % 2 == 0 else -t)
    return r


def vecs(t):
    if not re.fullmatch(r"\[\[[^\[\]]+\](,\[[^\[\]]+\])*\](, \[\[[^\[\]]+\](,\[[^\[\]]+\])*\])*", t):
        raise Bad(f"not columns: {t[:60]!r}")
    return [[qnum(e) for e in re.findall(r"\[([^\[\]]+)\]", v)] for v in re.findall(r"\[(?:\[[^\[\]]+\],?)+\]", t)]


# ---- A's polynomial's irreducible factors over Q (degree at most 4), each a list of fractions from X^n down ----

def pdiv(p, q):
    """p ÷ q exactly (lists from the top), or None"""
    p = list(p)
    out = []
    while len(p) >= len(q):
        k = p[0] / q[0]
        out.append(k)
        p = [a - k * b for a, b in zip(p, q + [F(0)] * (len(p) - len(q)))][1:]
    return out if all(x == 0 for x in p) else None


def divisors(v):
    v = abs(v)
    return [d for d in range(1, v + 1) if v % d == 0] if v else [1]


def rational_roots(p):
    den = 1
    for c in p:
        den = den * c.denominator // __import__("math").gcd(den, c.denominator)
    z = [int(c * den) for c in p]
    while z and z[-1] == 0:
        z.pop()
    out = [F(0)] if len(z) < len(p) else []
    for a in divisors(z[-1]) if len(z) > 1 else []:
        for b in divisors(z[0]):
            for r in (F(a, b), F(-a, b)):
                if r not in out and sum(c * r ** (len(z) - 1 - i) for i, c in enumerate(z)) == 0:
                    out.append(r)
    return out


def croots(p):
    """p's roots, numeric (Durand-Kerner in complex floats)"""
    n = len(p) - 1
    c = [complex(x / p[0]) for x in p]
    z = [complex(0.4, 0.9) ** k for k in range(n)]
    for _ in range(500):
        z = [zi - sum(ci * zi ** (n - j) for j, ci in enumerate(c)) /
             __import__("functools").reduce(lambda a, b: a * b, [zi - zj for j, zj in enumerate(z) if j != i], 1)
             for i, zi in enumerate(z)]
    return z


def irreducible(p):
    """p's irreducible factors over Q, each monic"""
    p = [x / p[0] for x in p]
    out = []
    for r in rational_roots(p):
        while len(p) > 1 and pdiv(p, [F(1), -r]) is not None:
            p = pdiv(p, [F(1), -r])
            out.append([F(1), -r])
    if len(p) == 5:
        z = croots(p)
        for i in range(4):
            for j in range(i + 1, 4):
                s, t = z[i] + z[j], z[i] * z[j]
                if abs(s.imag) > 1e-6 or abs(t.imag) > 1e-6:
                    continue
                q = [F(1), -F(s.real).limit_denominator(10 ** 6), F(t.real).limit_denominator(10 ** 6)]
                if len(p) == 5 and pdiv(p, q) is not None:
                    out += [q, pdiv(p, q)]
                    p = [F(1)]
    if len(p) > 1:
        out.append(p)
    return out


def cval(p, z):
    r = (D(0), D(0))
    for c in p:
        r = cmul(r, z)
        r = (r[0] + D(c.numerator) / D(c.denominator), r[1])
    return r


# ---- one page judged ----

def judge_page(a, page, root, ctl=None):
    """None if page is right for page 0's root text root, else why; ctl plants a fault first"""
    n = len(a)
    if not page.startswith("X=" + root + ", "):
        return "not page 0's root"
    rest = page[len("X=" + root + ", "):]
    m = re.fullmatch(r"NO VECTOR: DEGREE (\d)", rest)
    if m:
        d = int(m.group(1)) + (1 if ctl == "degree" else 0)
        lam = value(re.sub(r" \(MULT \d+\)$", "", root))
        for f in irreducible(charpoly(a)):
            if len(f) - 1 == d and d >= 3:
                v = cval(f, lam)
                if abs(v[0]) + abs(v[1]) < D(10) ** -40:
                    return None
        return "no irreducible factor of that degree has λ"
    m = re.fullmatch(r"(\d+) (VECTORS?): (.*)", rest)
    if not m:
        return "form"
    g = int(m.group(1))
    if (g == 1) != (m.group(2) == "VECTOR"):
        return "VECTOR(S)"
    lam_t = re.sub(r" \(MULT \d+\)$", "", root)
    Q.s = field(lam_t)
    lam = qnum(lam_t)
    V = vecs(m.group(3))
    if ctl == "entry":
        V[0][-1] = V[0][-1] + 1
    elif ctl == "scale":
        V[-1] = [x * 2 for x in V[-1]]
    elif ctl == "drop" and len(V) > 1:
        V = V[:-1]
    elif ctl == "count":
        g += 1
    B = [[Q(a[i][j]) - (lam if i == j else 0) for j in range(n)] for i in range(n)]
    if not qdet(B).zero():
        return "λ not a root"
    if len(V) != g or g != n - rref(B):
        return "the count"
    if any(len(v) != n for v in V) or rref(V) != g:
        return "not independent"
    lead = []
    for v in V:
        k = next(i for i, x in enumerate(v) if not x.zero())
        if not v[k].is1():
            return "first entry not 1"
        lead.append(k)
    if len(set(lead)) != g or any(not V[i][lead[j]].zero() for i in range(g) for j in range(g) if i != j):
        return "not reduced"
    for v in V:
        if any(not sum((B[i][j] * v[j] for j in range(n)), Q(0)).zero() for i in range(n)):
            return "not a vector"
    return None


# ---- the matrices ----

def ri(lo, hi):
    return rnd.randint(lo, hi)


def unimod(n):
    p = [[int(i == j) for j in range(n)] for i in range(n)]
    for _ in range(3 * n if n > 1 else 0):
        i, j = rnd.sample(range(n), 2)
        k = rnd.choice((-2, -1, 1, 2))
        p[i] = [p[i][t] + k * p[j][t] for t in range(n)]
    return p


def inv(p):
    n = len(p)
    m = [[F(x) for x in row] + [F(int(i == j)) for j in range(n)] for i, row in enumerate(p)]
    for c in range(n):
        r = next(i for i in range(c, n) if m[i][c] != 0)
        m[c], m[r] = m[r], m[c]
        m[c] = [x / m[c][c] for x in m[c]]
        for i in range(n):
            if i != c and m[i][c] != 0:
                m[i] = [x - m[i][c] * y for x, y in zip(m[i], m[c])]
    return [row[n:] for row in m]


def mm(a, b):
    return [[sum(F(a[i][t]) * b[t][j] for t in range(len(b))) for j in range(len(b[0]))] for i in range(len(a))]


def conj(b):
    p = unimod(len(b))
    return mm(mm(p, b), inv(p))


def block(*bs):
    n = sum(len(b) for b in bs)
    m = [[0] * n for _ in range(n)]
    o = 0
    for b in bs:
        for i in range(len(b)):
            for j in range(len(b)):
                m[o + i][o + j] = b[i][j]
        o += len(b)
    return m


def companion(c):
    n = len(c) - 1
    m = [[0] * n for _ in range(n)]
    for i in range(n - 1):
        m[i + 1][i] = 1
    for i in range(n):
        m[i][n - 1] = -c[n - i]
    return m


def quad():
    """a 2×2 companion of X^2+bX+c with no rational root"""
    while True:
        b, c = ri(-4, 4), ri(-4, 4)
        d = b * b - 4 * c
        if d < 0 or int(d ** 0.5) ** 2 != d:
            return companion([1, b, c])


def jordan(n):
    sizes = []
    while sum(sizes) < n:
        sizes.append(ri(1, n - sum(sizes)))
    if max(sizes) < 2 and n > 1:
        sizes = [2] + [1] * (n - 2)
    bs = []
    for s in sizes:
        k = ri(-3, 3)
        bs.append([[k if i == j else int(j == i + 1) for j in range(s)] for i in range(s)])
    return conj(block(*bs))


def build():
    cases = []
    for n in (1, 2, 3, 4):
        for _ in range(12):
            cases.append([[ri(-5, 5) for _ in range(n)] for _ in range(n)])
            cases.append([[ri(-2, 2) for _ in range(n)] for _ in range(n)])
            u = [[ri(-5, 5) for _ in range(n)] for _ in range(n)]
            cases.append([[u[min(i, j)][max(i, j)] for j in range(n)] for i in range(n)])
            cases.append([[ri(-5, 5) if j >= i else 0 for j in range(n)] for i in range(n)])
            d = [rnd.choice((ri(-3, 3), ri(-3, 3), F(ri(-4, 4), 2))) for _ in range(n)]
            if n > 1:
                d[1] = d[0]                 # a repeated value
            cases.append(conj([[d[i] if i == j else 0 for j in range(n)] for i in range(n)]))
            cases.append(jordan(n))
            s = [[ri(-3, 3) for _ in range(n)] for _ in range(n)]
            s[-1] = [s[0][j] * rnd.choice((-1, 1, 2)) + (s[1][j] if n > 2 else 0) for j in range(n)]
            cases.append(s)                 # eigenvalue 0
            cases.append([[F(ri(-6, 6), rnd.choice((1, 2, 3))) for _ in range(n)] for _ in range(n)])
        cases.append([[0] * n for _ in range(n)])
        k = ri(-5, 5)
        cases.append([[k * int(i == j) for j in range(n)] for i in range(n)])
    for _ in range(30):
        cases.append(quad())
        cases.append(conj(block(quad(), [[ri(-3, 3)]])))
        cases.append(conj(block(quad(), quad())))
        q = quad()
        cases.append(conj(block(q, q)))     # a repeated quadratic factor (A285 item 4)
        cases.append(conj(block(companion([1, ri(-3, 3), ri(-3, 3), rnd.choice((-3, -2, -1, 1, 2, 3))]), [[ri(-3, 3)]])))
    for _ in range(12):                     # roots of degree 3 and 4 (A285 item 6)
        cases.append(companion([1, 0, ri(-12, 12), 0, ri(-12, 12)]))
        cases.append(companion([1, 0, 0, rnd.choice((-5, -3, -2, 2, 3, 5))]))
        cases.append(companion([1, 0, 0, 0, rnd.choice((-5, -3, -2, 1, 2, 3, 5))]))
    return cases


# ---- the runs ----

MODES = (("35", 1, False), ("35", 1 | CX, True), ("STU", 1 | CX, True), ("33", 1 | CX, False))
GMODEL = {"35": 35, "STU": 1, "33": 33}


def pages(t, model, angle, arena=16384):
    args = [CASIM, "--model", model, "--arena", str(arena), "--tsv"] + (["--complex"] if angle & CX else []) + \
        (["--decimal"] if angle & DEC else []) + ["steps", "matrix", t, "X", "RAD"]
    out = subprocess.run(args, stdout=subprocess.PIPE, text=True).stdout.splitlines()
    got = []
    for ln in out:
        f = ln.split("\t")
        if len(f) == 5:
            got.append((f[3], f[4]))
        else:
            return got, ln.split()[0]
    return got, "OK"


def gc(rows):
    """golden_check --record over rows (op, model, angle, arena, text): (status, out) each"""
    with tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False, encoding="utf-8") as f:
        for op, model, angle, arena, t in rows:
            f.write(f"{op}\t{model}\t23\t{angle}\t35\t{arena}\t65536\t{t}\t\\N\t\\N\n")
        name = f.name
    try:
        out = subprocess.run([GOLDEN, "--record", name], stdout=subprocess.PIPE, text=True, check=True).stdout
    finally:
        os.unlink(name)
    res = [(p[10], p[11] if len(p) > 11 else "") for p in (ln.split("\t") for ln in out.splitlines())]
    assert len(res) == len(rows), (len(res), len(rows))
    return res


def main():
    cases = build()
    wrong, ctl, count, npages, kinds = 0, 0, {}, 0, {}

    def fail(msg):
        nonlocal wrong
        wrong += 1
        if wrong <= 10:
            print(f"FAIL scripts/eigvec-check.py: {msg}")

    rows = []
    for a in cases:
        for model, angle, _ in MODES:
            g = GMODEL[model]
            rows += [("matrix", g, angle, 16384, "EIGENVALUES(" + mtext(a) + ")")]
            rows += [("matrix", g, angle, ar, "EIGENVECTORS(" + mtext(a) + ")") for ar in ARENAS]
    got = gc(rows)
    for k, a in enumerate(cases):
        t = "EIGENVECTORS(" + mtext(a) + ")"
        for mi, (model, angle, cxbit) in enumerate(MODES):
            w = 1 + len(ARENAS)
            eig, plain, *others = got[(k * len(MODES) + mi) * w:(k * len(MODES) + mi) * w + w]
            ps, st = pages(t, model, angle)
            key = st if st != "OK" else ("pages %d" % (len(ps) - 1) if len(ps) > 1 else "page 0 alone")
            count[key] = count.get(key, 0) + 1
            if st != "OK" or not ps:
                if (st, "") != (eig[0], "") or plain[0] != eig[0]:
                    fail(f"{t} {model}/{angle}: steps {st}, EIGENVALUES {eig[0]}, plain {plain[0]}")
                continue
            if ps[0] != ("ANSWER", eig[1]) or eig[0] != "OK":
                fail(f"{t} {model}/{angle}: page 0 {ps[0][1][:60]!r}, not EIGENVALUES' {eig[1][:60]!r}")
                continue
            roots = [r + (f" (MULT {m})" if m > 1 else "") for r, m in parse_line(eig[1])[1]]
            if len(ps) != 1 + len(roots) or any(rule != "EIGENVECTOR" for rule, _ in ps[1:]):
                fail(f"{t} {model}/{angle}: {len(ps) - 1} pages for {len(roots)} roots")
                continue
            for (rule, page), root in zip(ps[1:], roots):
                npages += 1
                kind = "NO VECTOR" if "NO VECTOR" in page else "VECTOR"
                kinds[kind] = kinds.get(kind, 0) + 1
                try:
                    why = judge_page(a, page, root)
                except Bad as e:
                    why = str(e)
                if why:
                    fail(f"{t} {model}/{angle}: {page[:80]!r}: {why}")
                    continue
                for c in ("degree",) if kind == "NO VECTOR" else ("entry", "scale", "count") + (("drop",) if ", [" in page else ()):
                    try:
                        bad = judge_page(a, page, root, c)
                    except Bad as e:
                        bad = str(e)
                    if bad is None:
                        fail(f"the control {c} on {page[:60]!r} was judged right")
                    ctl += 1
            whole = " | ".join(p for _, p in ps)
            want = ("OK", whole) if len(whole.encode()) <= 191 else ("TOO_LONG", "")
            if plain != want:
                fail(f"{t} {model}/{angle}: plain {plain[0]} {plain[1][:50]!r}, not {want[0]}")
            for ar, o in zip(ARENAS[1:], others):
                if o != plain and not (o[0] == "NO_ROOM" and ar < 8800):
                    fail(f"{t} {model}/{angle}: at {ar} B {o[0]}")
    # --decimal: the same pages (abacus #24207), on every tenth matrix, but for page 0, which is EIGENVALUES' line under
    # →DEC (solve's: a pure power's exponent as a decimal, 3^0.25), and each page's root as page 0 prints it
    sub = cases[::10]
    dec = gc([("matrix", 35, 1 | CX | DEC, 16384, "EIGENVALUES(" + mtext(a) + ")") for a in sub])
    for a, (est, eout) in zip(sub, dec):
        t = "EIGENVECTORS(" + mtext(a) + ")"
        (pd, sd), (pe, se) = pages(t, "35", 1 | CX | DEC), pages(t, "35", 1 | CX)
        tail = lambda ps: [p.split(", ", 1)[1] if ", " in p else "" for _, p in ps[1:]]
        if sd != se or (pd and pd[0][1] != eout) or len(pd) != len(pe) or tail(pd) != tail(pe):
            fail(f"{t}: --decimal pages differ")
    # refusals
    ref = [("EIGENVECTORS([[1,2],[3,4]])+1", "NOT_DIFFERENTIABLE", "EIGENVECTORS"),
           ("2×EIGENVECTORS([[1,2],[3,4]])", "NOT_DIFFERENTIABLE", "EIGENVECTORS"),
           ("-EIGENVECTORS([[1,2],[3,4]])", "NOT_DIFFERENTIABLE", "EIGENVECTORS"),
           ("DET(EIGENVECTORS([[1]]))", "NOT_DIFFERENTIABLE", "EIGENVECTORS"),
           ("EIGENVECTORS(EIGENVECTORS([[1]]))", "NOT_DIFFERENTIABLE", "EIGENVECTORS"),
           ("EIGENVECTORS(EIGENVALUES([[1]]))", "NOT_DIFFERENTIABLE", "EIGENVALUES"),
           ("EIGENVALUES(EIGENVECTORS([[1]]))", "NOT_DIFFERENTIABLE", "EIGENVECTORS"),
           ("EIGENVECTORS([[1,1],[1,1]]×NORM([[1,1]]))", "NOT_NUMERIC", ""),
           ("EIGENVECTORS([[1,2,3]])", "SIZE_MISMATCH", ""), ("EIGENVECTORS([[1],[2]])", "SIZE_MISMATCH", ""),
           ("EIGENVECTORS(2)", "SIZE_MISMATCH", ""), ("EIGENVECTORS([[1,2],[3,4]])=0", "NOT_DIFFERENTIABLE", "=")]
    for (t, ws, wo), (st, out) in zip(ref, gc([("matrix", 35, 1, 16384, t) for t, _, _ in ref])):
        if (st, out) != (ws, wo):
            fail(f"{t}: {st} {out}, not {ws} {wo}")
    for t, ws in (("EIGENVECTORS([[1,2,3]])", "SIZE_MISMATCH"), ("EIGENVECTORS([[1,1],[1,1]]×NORM([[1,1]]))", "NOT_NUMERIC"),
                  ("EIGENVECTORS([[1,2],[3,4]])+1", "BAD_ARG"), ("DET([[1,2],[3,4]])", "BAD_ARG"),
                  ("EIGENVALUES([[1,2],[3,4]])", "BAD_ARG")):
        ps, st = pages(t, "35", 1)
        if (ps, st) != ([], ws):
            fail(f"steps {t}: {st} after {len(ps)} pages, not {ws}")
    other = [(op, t) for op in ("simplify", "derive") for t in ("EIGENVECTORS(2)", "EIGENVECTORS([[1]])")]
    for (op, t), (st, out) in zip(other, gc([(op, 35, 1, 8800, t) for op, t in other])):
        if st != "SYNTAX":
            fail(f"{op} {t}: {st} {out[:40]}, not SYNTAX")
    if ctl < 1000 or kinds.get("NO VECTOR", 0) < 20:
        fail(f"only {ctl} controls and {kinds.get('NO VECTOR', 0)} NO VECTOR pages ran")
    print(f"eigvec check: {len(cases)} matrices × {len(MODES)} settings, {npages} pages ("
          + ", ".join(f"{k} {v}" for k, v in sorted(kinds.items())) + f"), {wrong} wrong; {ctl} controls caught; "
          + ", ".join(f"{k} {v}" for k, v in sorted(count.items())) + f"; the plain call at {', '.join(map(str, ARENAS))} B; "
          f"{len(ref)} refusals")
    sys.exit(1 if wrong else 0)


main()
