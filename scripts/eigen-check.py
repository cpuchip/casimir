#!/usr/bin/env python3
"""CAS 055's EIGENVALUES judged by its text (make check; work/055-eigenvalues.md §11): seeded square matrices of 1 to 4
rows (integers and fractions, random, triangular, symmetric, built as P×D×P^-1 from chosen eigenvalues, block-diagonal
with complex pairs, companions of chosen polynomials), each run through golden_check --record (casim_run, as the
calculator calls it) at the arenas h055 uses, real and with the complex bit, and judged four ways:

1. solve's line (A236 item 2): the answer is `solve` on det(X·I-A), the polynomial worked here by cofactor expansion
   over polynomials in Python's fractions (not Faddeev-LeVerrier, casim's way) and written by this file;
2. by value: each printed root, parsed and worked to 60 digits with Python's decimal (complex as pairs, its own square
   roots), is a root of that polynomial to 40 digits; the multiplicities, plus PARTIAL's degree left, plus the CPLX
   count, are n; each root is printed once, real roots strictly ascending (so k-fold roots summing to n are the
   polynomial's own);
3. a matrix built from D (P×D×P^-1, triangular) prints D's values with their multiplicities, exactly;
4. (c) (A236 item 3): a PARTIAL line carries "; <polynomial>=0" when the line with it fits 191 bytes, and not otherwise.

Arenas: 16,384 judges; 8,800 (the calculator's) must give the same line; 2,048 the same or NO_ROOM. And the caller's
cap: 60 lines carrying (c)'s polynomial, L bytes, print whole at cap L+1 and as solve's line alone at cap L. Refusals (abacus
#23451): anything around EIGENVALUES is NOT_DIFFERENTIABLE EIGENVALUES; a value with a root NOT_NUMERIC; not square
SIZE_MISMATCH; and model 33 reads the complex bit as solve does there (none). Controls first: a root moved by 1, a
multiplicity dropped, a root added to a PARTIAL line, and (c)'s polynomial with a coefficient changed must each be
judged wrong by 2 and 4, which don't read casim's solve.

    scripts/eigen-check.py [golden_check]"""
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
GOLDEN = ARGS[0] if ARGS else os.path.join(ROOT, "build", "golden_check")
ARENAS = tuple(int(a) for a in os.environ["MATRIX_ARENAS"].split(",")) if os.environ.get("MATRIX_ARENAS") else (16384, 8800, 2048)
CX = 32                                     # CASIM_COMPLEX on the angle
rnd = random.Random(55)


# ---- the characteristic polynomial, by cofactor expansion over polynomials (lists, constant first) ----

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


def judge_values(a, out, built=None, cxbit=False):
    """2, 3 and 4 above: None if right, else why"""
    n = len(a)
    c = charpoly(a)
    try:
        head, roots, left, cplx, poly = parse_line(out)
    except Bad as e:
        return str(e)
    if head == "NO REAL ROOTS":
        if roots or poly or cxbit or n % 2:
            return "NO REAL ROOTS with roots, (c), the complex bit or an odd n"
        return None
    mult = sum(k for _, k in roots)
    if mult + left + cplx != n:
        return f"{mult} roots + {left} left + {cplx} CPLX is not {n}"
    if head == "SOLVED" and left:
        return "SOLVED with a degree left"
    vals = []
    for t, k in roots:
        try:
            z = value(t)
        except Bad as e:
            return str(e)
        # the polynomial and its derivatives up to k-1 vanish there (a k-fold root)
        cc = [(D(x.numerator) / D(x.denominator), D(0)) for x in c]
        for _ in range(k):
            acc, scale = (D(0), D(0)), D(1)
            for co in cc:
                acc = cmul(acc, z)
                acc = (acc[0] + co[0], acc[1] + co[1])
                scale = scale * (abs(z[0]) + abs(z[1]) + 1) + abs(co[0])
            if abs(acc[0]) + abs(acc[1]) > scale * D("1e-40"):
                return f"X={t} is not a root of {ptext(c)} (or not {k}-fold)"
            m_ = len(cc) - 1
            cc = [(co[0] * (m_ - i), co[1] * (m_ - i)) for i, co in enumerate(cc[:-1])]
        vals.append((z, k))
    real = [z[0] for z, _ in vals if z[1] == 0]
    if any(y - x <= D("1e-40") for x, y in zip(real, real[1:])):
        return "real roots not strictly ascending (solve prints each once, a repeat with its MULT)"
    if any(abs(x[0][0] - y[0][0]) + abs(x[0][1] - y[0][1]) <= D("1e-40") for i, x in enumerate(vals) for y in vals[i + 1:]):
        return "a root printed twice"
    if not cxbit and any(z[1] != 0 for z, _ in vals):
        return "a complex root without the complex bit"
    if built is not None:
        want = sorted((F(x) for x in built))
        got = []
        for z, k in vals:
            got += [z[0]] * k
        if left or cplx or len(got) != len(want) or any(abs(g - D(w.numerator) / D(w.denominator)) > D("1e-40")
                                                      for g, w in zip(sorted(got), want)):
            return f"built from {[str(x) for x in want]}, printed {out[:80]}"
    if head == "PARTIAL":
        base = out[:out.index("; X^")] if poly is not None else out
        fits = len((base + "; " + ptext(c) + "=0").encode()) <= 191
        if (poly is not None) != fits:
            return "(c)'s polynomial " + ("missing where it fits" if fits else "where the line passes 191 B")
        if poly is not None and poly != ptext(c):
            return f"(c)'s polynomial {poly}, not {ptext(c)}"
    elif poly is not None:
        return "(c)'s polynomial on a line that isn't PARTIAL"
    return None


# ---- the cases ----

def ri(lo, hi):
    return rnd.randint(lo, hi)


def frac():
    return F(ri(-6, 6), rnd.choice((1, 1, 2, 3, 4, 5)))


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
    """a matrix whose characteristic polynomial is X^n + c[1]X^(n-1) + ... + c[n]"""
    n = len(c) - 1
    m = [[0] * n for _ in range(n)]
    for i in range(n - 1):
        m[i + 1][i] = 1
    for i in range(n):
        m[i][n - 1] = -c[n - i]
    return m


def build():
    cases = []                              # (matrix, built eigenvalues or None)
    for n in (1, 2, 3, 4):
        for _ in range(60):
            cases.append(([[ri(-5, 5) for _ in range(n)] for _ in range(n)], None))
            cases.append(([[ri(-2, 2) for _ in range(n)] for _ in range(n)], None))
            u = [[ri(-5, 5) for _ in range(n)] for _ in range(n)]
            cases.append(([[u[min(i, j)][max(i, j)] for j in range(n)] for i in range(n)], None))
            t = [[ri(-5, 5) if j >= i else 0 for j in range(n)] for i in range(n)]
            cases.append((t, [t[i][i] for i in range(n)]))
            d = [rnd.choice((ri(-4, 4), ri(-4, 4), F(ri(-4, 4), 2))) for _ in range(n)]
            p = unimod(n)
            cases.append((mm(mm(p, [[d[i] if i == j else 0 for j in range(n)] for i in range(n)]), inv(p)), d))
        for _ in range(20):
            cases.append(([[frac() for _ in range(n)] for _ in range(n)], None))
        cases.append(([[0] * n for _ in range(n)], [0] * n))
        k = ri(-5, 5)
        cases.append(([[k * int(i == j) for j in range(n)] for i in range(n)], [k] * n))
        cases.append(([[k * int(i == j) + int(j == i + 1) for j in range(n)] for i in range(n)], [k] * n))   # a Jordan block
    for _ in range(40):                     # complex pairs, alone and beside real ones
        r2 = [[ri(-3, 3), -ri(1, 4)], [ri(1, 4), ri(-3, 3)]]
        cases.append((r2, None))
        cases.append((block(r2, [[ri(-4, 4)]]), None))
        cases.append((block(r2, [[ri(-3, 3), -ri(1, 4)], [ri(1, 4), ri(-3, 3)]]), None))
    for _ in range(40):                     # biquadratics and pure powers (CAS 051), through companions
        b, c = ri(-12, 12), ri(-12, 12)
        cases.append((companion([1, 0, b, 0, c]), None))
        cases.append((companion([1, 0, 0, 0, ri(-20, 20)]), None))
        cases.append((companion([1, ri(-6, 6), ri(-6, 6), ri(-6, 6)]), None))
    return cases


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
    res = []
    for line in out.splitlines():
        parts = line.split("\t")
        res.append((parts[10], parts[11] if len(parts) > 11 else ""))
    assert len(res) == len(rows), (len(res), len(rows))
    return res


def main():
    cases = build()
    modes = ((35, 1, False), (35, 1 | CX, True), (1, 1 | CX, True), (33, 1 | CX, False))
    rows, want_rows = [], []
    for a, _ in cases:
        t = "EIGENVALUES(" + mtext(a) + ")"
        for model, angle, _ in modes:
            for ar in ARENAS:
                rows.append(("matrix", model, angle, ar, t))
            want_rows.append(("solve", model, angle, 16384, ptext(charpoly(a))))
    got = gc(rows)
    want = gc(want_rows)
    na, nm = len(ARENAS), len(modes)

    # controls: 2 and 4 must catch each planted fault, without casim's solve
    ctl = 0
    for k, (a, built) in enumerate(cases):
        st, out = got[(k * nm) * na]
        if st != "OK" or judge_values(a, out, built):
            continue
        plants = []
        r = re.search(r"X=(\d+)(?=[;\s]|$)", out)
        if r:
            plants.append(out[:r.start(1)] + str(int(r.group(1)) + 1) + out[r.end(1):])
        if "(MULT " in out:
            plants.append(re.sub(r" \(MULT \d+\)", "", out, count=1))
        if out.startswith("PARTIAL") and "; X^" in out:
            i = out.index("; X^")
            plants.append(out[:i].replace("LEFT", "LEFT: X=0", 1) + out[i:] if ": X=" not in out[:i] else out[:i] + "; X=0" + out[i:])
            plants.append(re.sub(r"([+-])(\d+)(?=[^;]*=0$)", lambda m: m.group(1) + str(int(m.group(2)) + 1), out, count=1))
        for p in plants:
            if p != out and judge_values(a, p, built) is None:
                print(f"FAIL scripts/eigen-check.py: the control {p[:90]!r} for {mtext(a)} was judged right")
                sys.exit(1)
            ctl += 1
    if ctl < 300:
        print(f"FAIL scripts/eigen-check.py: only {ctl} controls ran")
        sys.exit(1)

    wrong, count, cfit, nroom = 0, {}, 0, 0
    for k, (a, built) in enumerate(cases):
        for mi, (model, angle, cxbit) in enumerate(modes):
            st, out = got[(k * nm + mi) * na]
            ws, wout = want[k * nm + mi]
            why = None
            if (st, out if "; X^" not in out or not out.startswith("PARTIAL") else out[:out.index("; X^")]) != (ws, wout):
                why = f"solve gives {ws} {wout[:60]}"
            elif st == "OK":
                why = judge_values(a, out, built, cxbit)
            for ai, ar in enumerate(ARENAS[1:], 1):
                s2 = got[(k * nm + mi) * na + ai]
                if s2 != (st, out) and not (s2[0] == "NO_ROOM" and ar < 8800):
                    why = why or f"at {ar} B: {s2[0]} {s2[1][:40]}"
                nroom += s2[0] == "NO_ROOM" and st != "NO_ROOM"
            key = st + (" " + out.split(":")[0].split(";")[0] if st == "OK" else "")
            count[key] = count.get(key, 0) + 1
            cfit += st == "OK" and out.startswith("PARTIAL") and "; X^" in out
            if why:
                wrong += 1
                if wrong <= 10:
                    print(f"FAIL scripts/eigen-check.py: EIGENVALUES({mtext(a)}) {model}/{angle}: {st} {out[:80]}: {why}")

    # (c) and the caller's cap: a line of L bytes with its polynomial prints whole at cap L+1, and at L as solve's alone
    capped = [(k, got[(k * nm) * na][1]) for k in range(len(cases))
              if got[(k * nm) * na][0] == "OK" and got[(k * nm) * na][1].startswith("PARTIAL") and "; X^" in got[(k * nm) * na][1]][:60]
    crow = []
    for k, out in capped:
        t = "EIGENVALUES(" + mtext(cases[k][0]) + ")"
        L = len(out.encode())
        crow += [("matrix", 35, 1, 16384, t, L + 1), ("matrix", 35, 1, 16384, t, L)]
    with tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False, encoding="utf-8") as f:
        for op, model, angle, ar, t, cp in crow:
            f.write(f"{op}\t{model}\t23\t{angle}\t35\t{ar}\t{cp}\t{t}\t\\N\t\\N\n")
        name = f.name
    try:
        cres = [ln.split("\t") for ln in subprocess.run([GOLDEN, "--record", name], stdout=subprocess.PIPE, text=True,
                                                       check=True).stdout.splitlines()]
    finally:
        os.unlink(name)
    for i, (k, out) in enumerate(capped):
        whole, short = cres[2 * i][10:12], cres[2 * i + 1][10:12]
        if whole != ["OK", out] or short != ["OK", out[:out.index("; X^")]]:
            wrong += 1
            print(f"FAIL scripts/eigen-check.py: EIGENVALUES({mtext(cases[k][0])}) at cap {len(out.encode()) + 1} and "
                  f"{len(out.encode())}: {whole} / {short}")
    if len(capped) < 60:
        wrong += 1
        print(f"FAIL scripts/eigen-check.py: only {len(capped)} lines with (c)'s polynomial for the cap rows")

    # the refusals (abacus #23451)
    ref = [("EIGENVALUES([[1,2],[3,4]])+1", "NOT_DIFFERENTIABLE", "EIGENVALUES"),
           ("2×EIGENVALUES([[1,2],[3,4]])", "NOT_DIFFERENTIABLE", "EIGENVALUES"),
           ("-EIGENVALUES([[1,2],[3,4]])", "NOT_DIFFERENTIABLE", "EIGENVALUES"),
           ("DET(EIGENVALUES([[1]]))", "NOT_DIFFERENTIABLE", "EIGENVALUES"),
           ("EIGENVALUES(EIGENVALUES([[1]]))", "NOT_DIFFERENTIABLE", "EIGENVALUES"),
           ("EIGENVALUES([[1,1],[1,1]]×NORM([[1,1]]))", "NOT_NUMERIC", ""),
           ("EIGENVALUES([[1,2,3]])", "SIZE_MISMATCH", ""), ("EIGENVALUES([[1],[2]])", "SIZE_MISMATCH", ""),
           ("EIGENVALUES(2)", "SIZE_MISMATCH", ""), ("EIGENVALUES([[1,2],[3,4]])=0", "NOT_DIFFERENTIABLE", "=")]
    for (t, ws, wo), (st, out) in zip(ref, gc([("matrix", 35, 1, 16384, t) for t, _, _ in ref])):
        if (st, out) != (ws, wo):
            wrong += 1
            print(f"FAIL scripts/eigen-check.py: {t}: {st} {out}, not {ws} {wo}")
    other = [(op, t) for op in ("simplify", "derive") for t in ("EIGENVALUES(2)", "EIGENVALUES([[1]])")]
    for (op, t), (st, out) in zip(other, gc([(op, 35, 1, 8800, t) for op, t in other])):
        if st != "SYNTAX":
            wrong += 1
            print(f"FAIL scripts/eigen-check.py: {op} {t}: {st} {out[:40]}, not SYNTAX")
    print(f"eigen check: {len(cases)} matrices × {nm} modes at {', '.join(map(str, ARENAS))} B, {wrong} wrong; {ctl} controls "
          f"caught; " + ", ".join(f"{k} {v}" for k, v in sorted(count.items())) + f"; (c)'s polynomial on {cfit}; "
          f"NO_ROOM below 8,800 B only: {nroom}; {len(ref)} refusals; {len(capped)} lines at their cap and one short")
    sys.exit(1 if wrong else 0)


main()
