#!/usr/bin/env python3
"""CAS 053's INVERSE, RANK, RREF and LINSOLVE judged by their text (make check; work/053-matrix-solve.md §12): seeded
matrices up to 4×4 (random, rank-deficient, fractions, typed decimals, entries near 2^62, lines filled to 191 bytes),
the four composed with 052's operations, and the refusals, each run through golden_check --record (casim_run, as the
calculator calls it) at the arenas h053 uses. The answers are worked here in Python's fractions (Gauss-Jordan over
Fraction), not by casim.

- Value and form (§8), byte for byte: RANK the count; RREF entry by entry; INVERSE and LINSOLVE, when theirs is the
  text's last operation and no entry is typed with a decimal, as integers over one positive number, D the lcm of the
  denominators (no ÷1). A typed decimal in A (or B) marks every entry of the answer but 0 and 1, and the answer prints
  entry by entry, each marked entry as →DEC prints it (CAS 002's rule, read from simplify here).
- The rule (§5): an answer prints when its numbers (D counted for the one-number form) are below 2^62 and the line
  fits 191 bytes. Else casim_run runs it again under →DEC (CAS 019 rule 5), where every answer prints entry by entry
  as decimals where they end: that is the answer when it fits (DECIMAL_FORM when it holds a decimal), else TOO_LONG.
- Composed texts (INVERSE(A)×B, TRANSPOSE(INVERSE(A)), DET(INVERSE(A)), RANK(A)+1, -INVERSE(A), INVERSE(INVERSE(A)))
  are judged by value, each 052 operation entry by entry.
- Arenas (abacus #22532 (4)): 16,384 judges; 8,800 (the calculator's) must give the same answer for every case;
  2,048 the same or NO_ROOM.
Controls first: an answer with one entry's sign turned, the inverse printed entry by entry where the one-number form is
the answer, and a TOO_LONG for an answer that fits must each fail.

    scripts/matrix-solve.py [golden_check] [--least]   (--least: the line texts' least arenas by the CLI, for the README)"""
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
LEAST = "--least" in sys.argv
LIM = 1 << 62
ARENAS = tuple(int(a) for a in os.environ["MATRIX_ARENAS"].split(",")) if os.environ.get("MATRIX_ARENAS") else (16384, 8800, 2048)
DEC = 16                    # casim.h's CASIM_PRINT_DECIMAL
STATUSES = ("SINGULAR", "INCONSISTENT", "MANY_SOLUTIONS", "SIZE_MISMATCH", "TOO_LONG")
rnd = random.Random(53)


def fits(q):
    return abs(q.numerator) < LIM and q.denominator < LIM


def ftext(q):
    return str(q.numerator) if q.denominator == 1 else f"{q.numerator}÷{q.denominator}"


def mtext(m):
    return "[" + ",".join("[" + ",".join(r) + "]" for r in m) + "]"


def rref(m):
    a = [list(r) for r in m]
    r, w = len(a), len(a[0])
    row, piv = 0, []
    for col in range(w):
        i = next((i for i in range(row, r) if a[i][col]), None)
        if i is None:
            continue
        a[row], a[i] = a[i], a[row]
        p = a[row][col]
        a[row] = [x / p for x in a[row]]
        for i in range(r):
            if i != row and a[i][col]:
                f = a[i][col]
                a[i] = [x - f * y for x, y in zip(a[i], a[row])]
        piv.append(col)
        row += 1
    return a, piv


def det(m):
    m = [list(r) for r in m]
    n, d = len(m), F(1)
    for k in range(n):
        p = next((i for i in range(k, n) if m[i][k] != 0), None)
        if p is None:
            return F(0)
        if p != k:
            m[k], m[p], d = m[p], m[k], -d
        d *= m[k][k]
        for i in range(k + 1, n):
            f = m[i][k] / m[k][k]
            for j in range(k, n):
                m[i][j] -= f * m[k][j]
    return d


def mprod(a, b):
    return [[sum((a[i][t] * b[t][j] for t in range(len(b))), F(0)) for j in range(len(b[0]))] for i in range(len(a))]


class Refuse(Exception):
    pass


def solve(op, a, b=None):
    """the answer's value: a number, a matrix, or a status by Refuse"""
    n = len(a[0])
    if op == "RANK":
        return F(len(rref(a)[1]))
    if op == "RREF":
        return rref(a)[0]
    if op == "INVERSE":
        if len(a) != n:
            raise Refuse("SIZE_MISMATCH")
        red, piv = rref([list(r) + [F(int(i == j)) for j in range(n)] for i, r in enumerate(a)])
        if piv[-1] != n - 1:
            raise Refuse("SINGULAR")
        return [r[n:] for r in red]
    if len(b) != len(a):
        raise Refuse("SIZE_MISMATCH")
    red, piv = rref([list(ra) + list(rb) for ra, rb in zip(a, b)])
    if piv and piv[-1] >= n:
        raise Refuse("INCONSISTENT")
    if len(piv) < n:
        raise Refuse("MANY_SOLUTIONS")
    return [r[n:] for r in red[:n]]


def check_fits(v):
    vals = [x for r in v for x in r] if isinstance(v, list) else [v]
    if not all(fits(x) for x in vals):
        raise Refuse("TOO_LONG")
    return v


# ---- typed entries: (text, value, marked) ----
def entry(kind, w=2):
    if kind == "int":
        v = rnd.randint(-(10 ** w - 1), 10 ** w - 1)
        return str(v), F(v)
    if kind == "frac":
        p, q = rnd.randint(-9, 9), rnd.randint(2, 9)
        return (f"-{-p}÷{q}" if p < 0 else f"{p}÷{q}"), F(p, q)
    if kind == "dec":
        v = F(rnd.randint(-999, 999), rnd.choice((10, 100, 4)))
        s = f"{float(v):.2f}".rstrip("0")
        s = s + "0" if s.endswith(".") else s
        return s, F(s)
    if kind == "big":
        v = rnd.randint(-(LIM - 1), LIM - 1)
        return str(v), F(v)
    p, q = rnd.randint(-(LIM - 1), LIM - 1), rnd.randint(2, LIM - 1)          # "bigq"
    return (f"-{-p}÷{q}" if p < 0 else f"{p}÷{q}"), F(p, q)


def matrix(r, c, kind, w=2, mix=0.0):
    cells = [[entry(kind if rnd.random() >= mix else "dec", w) for _ in range(c)] for _ in range(r)]
    return [[t for t, _ in row] for row in cells], [[v for _, v in row] for row in cells]


def ranked(r, c, k):
    base = [[rnd.randint(-9, 9) for _ in range(c)] for _ in range(k)]
    rows = []
    for _ in range(r):
        co = [rnd.randint(-3, 3) for _ in range(k)]
        rows.append([F(sum(co[q] * base[q][j] for q in range(k))) for j in range(c)])
    return [[ftext(x) for x in row] for row in rows], rows


def marked(*texts):
    return any("." in x for m in texts if m for r in m for x in r)


# ---- cases: (text, kind, want) with kind "solve" (want: (op, value or status, marked)), "value" (want: a value or a
# status, judged by value) or "fixed" (want: "=text", or a status with what it reports) ----
cases = []


def add_solve(op, at, av, bt=None, bv=None):
    text = f"{op}({mtext(at)}" + (f",{mtext(bt)})" if bt is not None else ")")
    try:
        want = solve(op, av, bv)
        check_fits(want)
    except Refuse as e:
        want = str(e)
    cases.append((text, "solve", (op, want, marked(at, bt) and op != "RANK")))


def add_value(text, fn):
    try:
        want = fn()
    except Refuse as e:
        want = str(e)
    cases.append((text, "value", want))


def random_cases(n):
    for _ in range(n):
        for w, tag in ((2, "int"), (1, "int")):
            at, av = matrix(4, 4, tag, w)
            add_solve("INVERSE", at, av)
            add_solve("RREF", at, av)
            bt, bv = matrix(4, 1, tag, w)
            add_solve("LINSOLVE", at, av, bt, bv)
        r, c, k = rnd.randint(1, 4), rnd.randint(1, 4), rnd.randint(0, 3)
        at, av = ranked(r, c, k)
        add_solve("RANK", at, av)
        add_solve("RREF", at, av)
        if rnd.random() < 0.5:
            co = [rnd.randint(-2, 2) for _ in range(c)]
            bv = [[sum((co[j] * row[j] for j in range(c)), F(0))] for row in av]
            bt = [[ftext(x) for x in row] for row in bv]
        else:
            bt, bv = matrix(r, rnd.randint(1, 4), "int", 1)
        add_solve("LINSOLVE", at, av, bt, bv)
        s = rnd.randint(1, 4)
        at, av = ranked(s, s, s if rnd.random() < 0.7 else rnd.randint(0, s - 1))
        add_solve("INVERSE", at, av)
        at, av = matrix(4, 4, "frac")
        add_solve("INVERSE", at, av)
        at, av = matrix(3, 4, "frac")
        add_solve("RREF", at, av)
        at, av = matrix(4, 4, "frac")
        bt, bv = matrix(4, 1, "frac")
        add_solve("LINSOLVE", at, av, bt, bv)
        at, av = matrix(4, 4, "int", 1)
        bt, bv = matrix(4, 4, "int", 1)
        add_solve("LINSOLVE", at, av, bt, bv)
        # typed decimals, some entries or all
        s = rnd.randint(1, 4)
        at, av = matrix(s, s, "int", 1, mix=rnd.choice((0.2, 1.0)))
        add_solve("INVERSE", at, av)
        add_solve("RREF", at, av)
        add_solve("RANK", at, av)
        bt, bv = matrix(s, rnd.randint(1, 2), "int", 1, mix=0.3)
        add_solve("LINSOLVE", at, av, bt, bv)
        # entries near 2^62: most answers pass the rule
        s = rnd.randint(1, 3)
        kind = rnd.choice(("big", "bigq"))
        at, av = matrix(s, s, kind)
        add_solve(rnd.choice(("INVERSE", "RREF", "RANK")), at, av)
        bt, bv = matrix(s, 1, kind)
        add_solve("LINSOLVE", at, av, bt, bv)
        # sizes the operations can't take
        r, c = rnd.randint(1, 4), rnd.randint(1, 4)
        if r != c:
            at, av = matrix(r, c, "int", 1)
            add_solve("INVERSE", at, av)
        at, av = matrix(r, c, "int", 1)
        bt, bv = matrix(r % 4 + 1, 1, "int", 1)
        add_solve("LINSOLVE", at, av, bt, bv)


def composed_cases(n):
    for _ in range(n):
        s = rnd.randint(1, 4)
        at, av = matrix(s, s, rnd.choice(("int", "frac")), 1)
        bt, bv = matrix(s, rnd.randint(1, 4), "int", 1)
        a = mtext(at)
        inv = lambda av=av: check_fits(solve("INVERSE", av))
        add_value(f"INVERSE({a})×{mtext(bt)}", lambda inv=inv, bv=bv: check_fits(mprod(inv(), bv)))
        add_value(f"TRANSPOSE(INVERSE({a}))", lambda inv=inv: [list(c) for c in zip(*inv())])
        add_value(f"DET(INVERSE({a}))", lambda inv=inv: check_fits(det(inv())))
        add_value(f"RANK({a})+1", lambda av=av: solve("RANK", av) + 1)
        add_value(f"-INVERSE({a})", lambda inv=inv: [[-x for x in r] for r in inv()])
        add_value(f"INVERSE({a})×2", lambda inv=inv: check_fits([[2 * x for x in r] for r in inv()]))
        add_value(f"RREF({a})-[[1]]" if s == 1 else f"RREF({a})+{a}", lambda av=av, s=s: check_fits(
            [[x - 1 for x in r] for r in solve("RREF", av)] if s == 1 else
            [[x + y for x, y in zip(r, q)] for r, q in zip(solve("RREF", av), av)]))
        cases.append((f"INVERSE(INVERSE({a}))", "value2", (inv, av)))
        add_value(f"LINSOLVE({a},{mtext(bt)})×1", lambda av=av, bv=bv: check_fits(solve("LINSOLVE", av, bv)))


def primes(lo, n):
    out, x = [], lo
    while len(out) < n:
        x += 1
        if all(x % d for d in range(2, int(x ** .5) + 1)):
            out.append(x)
    return out


P = {w: primes(10 ** (w - 1), 40) for w in range(2, 7)}


def line_cases(per):
    """lines filled to 191 bytes with the widest entries that fit, each operation and size (§7)"""
    for op, r, c, br, bc in (("INVERSE", 4, 4, 0, 0), ("INVERSE", 3, 3, 0, 0), ("RREF", 4, 4, 0, 0), ("RANK", 4, 4, 0, 0),
                             ("LINSOLVE", 4, 4, 4, 1), ("LINSOLVE", 4, 4, 4, 4), ("LINSOLVE", 3, 3, 3, 3), ("LINSOLVE", 2, 2, 2, 2)):
        for kind in ("int", "inv", "frac"):
            for _ in range(per):
                best = None
                for w in range(1, 19):
                    def ent():
                        if kind == "int":
                            v = rnd.choice((-1, 1)) * rnd.randint(10 ** (w - 1), 10 ** w - 1)
                            return str(v), F(v)
                        if kind == "inv":
                            q = rnd.choice(P[w]) if w in P else rnd.randint(10 ** (w - 1), 10 ** w - 1)
                            return f"1÷{q}", F(1, q)
                        p, q = rnd.randint(10 ** (w - 1), 10 ** w - 1), rnd.randint(10 ** (w - 1), 10 ** w - 1)
                        return f"{p}÷{q}", F(p, q)
                    a = [[ent() for _ in range(c)] for _ in range(r)]
                    b = [[ent() for _ in range(bc)] for _ in range(br)] if br else None
                    at, av = [[t for t, _ in x] for x in a], [[v for _, v in x] for x in a]
                    bt, bv = ([[t for t, _ in x] for x in b], [[v for _, v in x] for x in b]) if b else (None, None)
                    text = f"{op}({mtext(at)}" + (f",{mtext(bt)})" if bt else ")")
                    if len(text.encode()) > 191:
                        break
                    best = (at, av, bt, bv)
                if best:
                    add_solve(op, *best)


def built_cases(n):
    """§5's lawful TOO_LONG, built: a diagonal of pairwise coprime numbers whose product passes 2^62, so the
    one-number form's D does while every entry fits; casim_run prints it again by →DEC, entry by entry"""
    for _ in range(n):
        k = rnd.randint(2, 4)
        while True:
            d = [rnd.randrange(2 ** (64 // k), 2 ** 61) | 1 for _ in range(k)]
            if all(gcd(x, y) == 1 for i, x in enumerate(d) for y in d[i + 1:]):
                prod = 1
                for x in d:
                    prod *= x
                if prod >= LIM:
                    break
        av = [[F(d[i]) if i == j else F(0) for j in range(k)] for i in range(k)]
        at = [[ftext(x) for x in r] for r in av]
        add_solve("INVERSE", at, av)
        bv = [[F(rnd.choice((-1, 1)))] for _ in range(k)]
        add_solve("LINSOLVE", at, av, [[ftext(x) for x in r] for r in bv], bv)


LAWFUL = "INVERSE([[3037000507,0],[0,3037000537]])"
MARKED = "INVERSE([[63.5,29,60,93],[16,19,78,22],[56,84,17,74],[37,14,21,65]])"
FIXED = [
    # §1 and §4
    ("INVERSE([[1,2],[3,4]])", "=[[-4,2],[3,-1]]÷2"), ("INVERSE([[1÷2,1÷3],[1÷4,1÷5]])", "=[[12,-20],[-15,30]]"),
    ("INVERSE([[1,2],[2,4]])", "SINGULAR"), ("RANK([[1,2],[2,4]])", "=1"), ("RREF([[1,2,3],[4,5,6]])", "=[[1,0,-1],[0,1,2]]"),
    ("LINSOLVE([[1,2],[3,4]],[[5],[6]])", "=[[-8],[9]]÷2"), ("LINSOLVE([[1,2],[2,4]],[[1],[3]])", "INCONSISTENT"),
    ("LINSOLVE([[1,2],[2,4]],[[1],[2]])", "MANY_SOLUTIONS"), ("INVERSE([[1,2],[3,4]])×[[1,2],[3,4]]", "=[[1,0],[0,1]]"),
    ("RANK(2)", "SIZE_MISMATCH"), ("INVERSE(2)", "SIZE_MISMATCH"), ("RREF(2)", "SIZE_MISMATCH"),
    ("INVERSE([[1,2,3],[4,5,6]])", "SIZE_MISMATCH"), ("LINSOLVE([[1,2],[3,4]],[[1]])", "SIZE_MISMATCH"),
    ("LINSOLVE([[1,2],[3,4]],5)", "SIZE_MISMATCH"), ("LINSOLVE(5,[[1]])", "SIZE_MISMATCH"),
    ("LINSOLVE([[1,2],[3,4]])", "SYNTAX 22"), ("LINSOLVE([[1]],[[1]],[[1]])", "SYNTAX 20"),
    ("[[1,2],[3,4]]^-1", "NOT_DIFFERENTIABLE ^"), ("ABS(INVERSE([[1]]))", "NOT_DIFFERENTIABLE ABS"),
    ("INVERSE([[0]])", "SINGULAR"), ("RANK([[0,0],[0,0]])", "=0"), ("RREF([[0,0],[0,0]])", "=[[0,0],[0,0]]"),
    ("LINSOLVE([[0]],[[0]])", "MANY_SOLUTIONS"), ("LINSOLVE([[0]],[[1]])", "INCONSISTENT"),
    ("LINSOLVE([[1,2],[2,4],[0,0]],[[1],[3],[0]])", "INCONSISTENT"), ("LINSOLVE([[1],[2]],[[1],[2]])", "=[[1]]"),
    ("LINSOLVE([[1],[2]],[[1],[3]])", "INCONSISTENT"), ("LINSOLVE([[1,1]],[[1]])", "MANY_SOLUTIONS"),
    ("LINSOLVE([[0,0],[0,0]],[[0],[1]])", "INCONSISTENT"), ("INVERSE([[5]])", "=[[1]]÷5"), ("INVERSE([[-5]])", "=[[-1]]÷5"),
    ("INVERSE([[2,0],[0,2]])", "=[[1,0],[0,1]]÷2"), ("INVERSE([[1,0],[0,1]])", "=[[1,0],[0,1]]"),
    ("RANK([[1,2],[3,4]])+1", "=3"), ("DET(INVERSE([[1,2],[3,4]]))", "=-1÷2"),
    ("INVERSE([[1,2],[3,4]])×2", "=[[-4,2],[3,-1]]"), ("TRANSPOSE(INVERSE([[1,2],[3,4]]))", "=[[-2,3÷2],[1,-1÷2]]"),
    ("LINSOLVE([[1,2],[3,4]],[[5],[6]])×1", "=[[-4],[9÷2]]"),
    # the mark (§8): on the operands, entry by entry, 0 and 1 unmarked
    ("INVERSE([[0.5,0],[0,2]])", "=[[2,0],[0,0.5]]"), ("INVERSE([[1,2],[3,4.0]])", "=[[-2,1],[1.5,-0.5]]"),
    ("LINSOLVE([[1,2],[3,4]],[[5.0],[6]])", "=[[-4],[4.5]]"), ("INVERSE([[1.0,0],[0,1]])", "=[[1,0],[0,1]]"),
    ("RREF([[2.0,4],[1,3]])", "=[[1,0],[0,1]]"), ("RREF([[2.0,4,1],[1,3,0]])", "=[[1,0,1.5],[0,1,-0.5]]"),
    ("RANK([[0.5,1],[1,2]])", "=1"), ("INVERSE([[3.0]])", "=[[1÷3]]"),
    # the lawful TOO_LONG (§5): D = p×q passes 2^62, so casim_run prints it again by →DEC, entry by entry
    (LAWFUL, "=[[1÷3037000507,0],[0,1÷3037000537]]"), (LAWFUL + "×1", "=[[1÷3037000507,0],[0,1÷3037000537]]"),
    (MARKED, "TOO_LONG"),
    (MARKED.replace("63.5", "127÷2"), "=[[640062,-273086,-27126,-792470],[-131012,63521,83796,70550],[-5036,77268,-15527,-1270],[-334498,116804,2409,519915]]÷5434115"),
    # nesting: each name a level, as TRANSPOSE( is
    ("INVERSE(" * 42 + "[[2]]" + ")" * 42, "=[[1]]÷2" if 42 % 2 else "=[[2]]"),
    ("INVERSE(" * 43 + "[[2]]" + ")" * 43, "NO_ROOM"),
    ("RANK([[1,2],[3,4]],[[1]])", "SYNTAX 18"),
]


def gc(rows):
    """golden_check --record over rows (op, angle, arena, text): (status, out) each"""
    with tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False, encoding="utf-8") as f:
        for op, angle, arena, text in rows:
            esc = text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n")
            f.write(f"{op}\t35\t23\t{angle}\t35\t{arena}\t65536\t{esc}\t\\N\t\\N\n")
        name = f.name
    try:
        out = subprocess.run([GOLDEN, "--record", name], stdout=subprocess.PIPE, text=True, check=True).stdout
    finally:
        os.unlink(name)
    res = []
    for line in out.splitlines():
        parts = line.split("\t")
        res.append((parts[10], parts[11].replace("\\t", "\t").replace("\\n", "\n").replace("\\\\", "\\") if len(parts) > 11 else ""))
    assert len(res) == len(rows), (len(res), len(rows))
    return res


NUM = re.compile(r"-?\d+(\.\d+)?(E-?\d+)?(÷\d+)?$")


def read_num(s):
    if not NUM.match(s):
        return None
    if "÷" in s:
        p, q = s.split("÷")
        return F(int(p), int(q))
    return F(s.replace("E", "e")) if ("." in s or "E" in s) else F(int(s))


def read(out):
    if not out.startswith("["):
        return read_num(out)
    m = re.fullmatch(r"\[(\[.*\])\](?:÷(\d+))?", out)
    if not m:
        return None
    d = int(m.group(2)) if m.group(2) else 1
    rows = [r.split(",") for r in m.group(1)[1:-1].split("],[")]
    vals = [[read_num(x) for x in r] for r in rows]
    if any(v is None for r in vals for v in r):
        return None
    return [[v / d for v in r] for r in vals]


def over_one(m):
    """§8's normal form: integers over D, D > 0 the lcm of the denominators, no ÷1; None past 2^62"""
    d = 1
    for r in m:
        for x in r:
            d = d * x.denominator // gcd(d, x.denominator)
    ints = [[int(x * d) for x in r] for r in m]
    if d >= LIM or any(abs(x) >= LIM for r in ints for x in r):
        return None
    body = mtext([[str(x) for x in r] for r in ints])
    return body if d == 1 else f"{body}÷{d}"


FORMS = {}


def expected(op, v, mk, dec):
    """(status, text) of a solve case's answer through casim_run; dec maps a value to its →DEC text"""
    def form(f, st, t):
        FORMS[f] = FORMS.get(f, 0) + 1
        return st, t
    if op == "RANK":
        return form("count", "OK", ftext(v))
    if op == "RREF" or mk:
        first = mtext([[dec(x) if mk and x not in (0, 1) else ftext(x) for x in r] for r in v])
    else:
        first = over_one(v)
    if first is not None and len(first.encode()) <= 191:
        return form("marked" if mk else "entry by entry" if op == "RREF" else "over one number", "OK", first)
    again = mtext([[dec(x) for x in r] for r in v])         # CAS 019 rule 5: the run again by →DEC's rule
    if len(again.encode()) <= 191:
        return form("again by →DEC", "DECIMAL_FORM" if "." in again or "E" in again else "OK", again)
    return form("past the line", "TOO_LONG", "")


def main():
    random_cases(150)
    composed_cases(150)
    line_cases(12)
    built_cases(60)
    fixed = set()
    for t, w in FIXED:
        cases.append((t, "fixed", w))
        fixed.add(t)
    if LEAST:
        cli = os.path.join(os.path.dirname(GOLDEN), "casim")
        worst = []
        for t, kind, _ in cases:
            if len(t.encode()) > 191 or t in fixed:
                continue
            o = subprocess.run([cli, "--min-arena", "--arena", "16384", "matrix", t, "RAD"], capture_output=True, text=True).stdout
            m = re.search(r"arena (\d+)", o)
            worst.append((int(m.group(1)) if m else -1, o.split("\n")[0][:20], t))
        worst.sort(reverse=True)
        for a, st, t in worst[:6]:
            print(f"  {a} B {st}: {t[:100]}")
        print(f"  {sum(1 for a, _, _ in worst if a > 2048)} of {len(worst)} line texts need more than 2,048 B")
        return
    # every value a solve case prints, as →DEC prints it (CAS 002's rule, from simplify)
    vals = sorted({x for t, kind, w in cases if kind == "solve" and isinstance(w[1], list) for r in w[1] for x in r},
                  key=lambda q: (q.denominator, q.numerator))
    dres = gc([("simplify", 1 | DEC, 65536, ftext(x)) for x in vals])
    dmap = {}
    for x, (s, o) in zip(vals, dres):
        if s != "OK":
            print(f"FAIL scripts/matrix-solve.py: simplify by →DEC of {ftext(x)}: {s} {o}")
            sys.exit(1)
        dmap[x] = o
    dec = dmap.__getitem__
    res = gc([("matrix", 1, a, t) for t, _, _ in cases for a in ARENAS])
    by = {a: [res[k * len(ARENAS) + i] for k in range(len(cases))] for i, a in enumerate(ARENAS)}

    def judge(k, st, out):
        t, kind, w = cases[k]
        if kind == "fixed":
            if w.startswith("="):
                return None if (st, out) == ("OK", w[1:]) else f"want {w[1:]}, got {st} {out}"
            got = st + (" " + out if st in ("NOT_DIFFERENTIABLE", "SYNTAX") else "")
            return None if got == w else f"want {w}, got {got}"
        if kind == "value2":
            inv, av = w
            try:
                check_fits(inv())
                want = av
            except Refuse as e:
                want = str(e)
            if isinstance(want, str):
                return None if st == want else f"want {want}, got {st}"
            want_t = over_one(want)
            return None if (st, out) == ("OK", want_t) else f"want {want_t}, got {st} {out}"
        if kind == "solve":
            op, v, mk = w
            if isinstance(v, str):
                return None if st == v else f"want {v}, got {st} {out[:40]}"
            ws, wt = expected(op, v, mk, dec)
            return None if (st, out) == (ws, wt) else f"want {ws} {wt[:60]}, got {st} {out[:60]}"
        if isinstance(w, str):
            return None if st == w else f"want {w}, got {st} {out[:40]}"
        if st == "TOO_LONG":
            return None if len(mtext([[ftext(x) for x in r] for r in w]).encode()) > 191 else "TOO_LONG for an answer that fits"
        if st not in ("OK", "DECIMAL_FORM") or len(out.encode()) > 191:
            return f"{st} {out[:60]}"
        got = read(out)
        return None if got == w else f"value {out[:60]}, want {w if isinstance(w, F) else '...'}"

    # controls: the judge must catch each
    ctl = 0
    for k, (t, kind, w) in enumerate(cases):
        st, out = by[16384][k]
        if kind != "solve" or st != "OK" or not out.startswith("[") or judge(k, st, out):
            continue
        g = read(out)
        bad = []
        nz = re.search(r"(?<=[\[,])(-?)([1-9])", out)
        if nz:
            bad.append(out[:nz.start()] + ("" if nz.group(1) else "-") + out[nz.start(2):])
        if "]]÷" in out:
            bad.append(mtext([[ftext(x) for x in r] for r in g]))
        for b in bad:
            if judge(k, "OK", b) is None:
                print(f"FAIL scripts/matrix-solve.py: the control {b[:80]} for {t[:60]} was judged right")
                sys.exit(1)
            ctl += 1
        if judge(k, "TOO_LONG", "") is None:
            print(f"FAIL scripts/matrix-solve.py: the control TOO_LONG for {t[:80]} was judged right")
            sys.exit(1)
        ctl += 1
    if ctl < 100:
        print(f"FAIL scripts/matrix-solve.py: only {ctl} controls ran")
        sys.exit(1)

    wrong, count = 0, {}
    FORMS.clear()
    # the other operations read none of the four names (§2)
    other = [(op, t) for op in ("simplify", "derive") for t in ("RANK(2)", "INVERSE(X)", "LINSOLVE(1,2)", "RREF(X)+1")]
    for (op, t), (st2, out2) in zip(other, gc([(op, 1, 8800, t) for op, t in other])):
        if (st2, out2) != ("SYNTAX", "1"):
            wrong += 1
            print(f"FAIL scripts/matrix-solve.py: {op} {t}: {st2} {out2[:40]}, not SYNTAX 1")
    for k, (t, kind, w) in enumerate(cases):
        st, out = by[16384][k]
        why = judge(k, st, out)
        for a in ARENAS[1:]:
            s2 = by[a][k]
            if s2 != by[16384][k] and not (s2[0] == "NO_ROOM" and a < 8800):
                why = why or f"at {a} B: {s2[0]} {s2[1][:40]}, at 16,384 B: {st} {out[:40]}"
        key = st if st != "OK" else "OK"
        count[key] = count.get(key, 0) + 1
        if why:
            wrong += 1
            if wrong <= 10:
                print(f"FAIL scripts/matrix-solve.py: {t[:110]}: {why}")
    n2048 = sum(1 for k in range(len(cases)) if by[2048][k][0] == "NO_ROOM" and by[16384][k][0] != "NO_ROOM") if 2048 in by else 0
    print(f"matrix solve: {len(cases)} cases at {', '.join(map(str, ARENAS))} B, {wrong} wrong; {ctl} controls caught; "
          + ", ".join(f"{k} {v}" for k, v in sorted(count.items())) + f"; NO_ROOM at 2,048 B only: {n2048}")
    print("  the answers' forms: " + ", ".join(f"{k} {v}" for k, v in sorted(FORMS.items())))
    sys.exit(1 if wrong else 0)


main()
