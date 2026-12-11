#!/usr/bin/env python3
"""CAS 052's matrices judged by their text (make check; work/052-matrices.md §12, abacus #22218 and #22226): seeded
expressions over matrices up to 4×4 (sums, differences, products, a number times, ÷ a number, negation, TRANSPOSE,
DET, chains as the parser groups them, numbers with DET's numbers) and texts with no matrix, each run through
golden_check --record at the arenas h052 uses. The answers are worked here in Python's fractions (the definitions, and
Gaussian elimination for DET), not by casim.

- Value: every printed entry is read back from its text (integers, p÷q, decimals) and must equal the answer.
- The rule (§5): an answer is printed when every number of it and of each value made on the way to it, as the text
  groups, is below 2^62 in numerator and denominator; past it TOO_LONG. TOO_LONG for the line only when the answer,
  as fractions and as →DEC prints it, is past 191 bytes.
- Form (abacus #22226 (3), (4)): each entry of one operation on typed matrices prints as simplify prints its expansion
  written out (Σ a_ik×b_kj, the products of DET's permutations with their signs, k×a, a÷k, a+b, a-b); a text with no
  matrix prints as simplify prints it.
- Built cases at §6's bound: DET of M_ij = U_ij × c_j with the c's multiplying to 1, rows over about 2^(57n); products
  whose terms cancel over about 2^122 each. Every answer fits, so every one must print.
- Arenas: 16,384 judges; 8,800 (the calculator's, the README's condition) must give the same answer for every case;
  2,304 and 2,048 the same or NO_ROOM, and the generated line texts the same at LINE_GATE, a gate on the work's growth.
Controls first: an answer transposed, one entry's sign turned, one entry's decimal mark turned, and a TOO_LONG for an
answer that fits must each fail.

    scripts/matrix-values.py [golden_check] [--least]   (--least: print each case's least arena, for the README)"""
import os
import random
import re
import subprocess
import sys
import tempfile
from fractions import Fraction as F
from itertools import permutations

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
GOLDEN = ARGS[0] if ARGS else os.path.join(ROOT, "build", "golden_check")
LEAST = "--least" in sys.argv
LIM = 1 << 62
ANY_ARENA = 8800            # the calculator's: every case answers here as at 16,384 B (the README's condition)
LINE_GATE = 2304            # the generated line texts' (line_cases, the random and built ones within 191 bytes): the
                            # most they need is 2,200 B, so a change that grows the work (a pack taken out costs 272 B)
                            # fails here. Not a promise: a dense line needs more (FIXED's chains; 6,080 B for 32 -1÷3
                            # summed, as simplify needs), so FIXED is judged at ANY_ARENA
ARENAS = tuple(int(a) for a in os.environ["MATRIX_ARENAS"].split(",")) if os.environ.get("MATRIX_ARENAS") else (16384, 8800, 2304, 2048)
DEC = 16                    # casim.h's CASIM_PRINT_DECIMAL
rnd = random.Random(52)


def fits(q):
    return abs(q.numerator) < LIM and q.denominator < LIM


def ftext(q):
    return str(q.numerator) if q.denominator == 1 else f"{q.numerator}÷{q.denominator}"


def mtext(m):
    return "[" + ",".join("[" + ",".join(r) + "]" for r in m) + "]"


def det(m):
    m = [r[:] for r in m]
    n, d = len(m), F(1)
    for k in range(n):
        p = next((i for i in range(k, n) if m[i][k] != 0), None)
        if p is None:
            return F(0)
        if p != k:
            m[k], m[p] = m[p], m[k]
            d = -d
        d *= m[k][k]
        for i in range(k + 1, n):
            f = m[i][k] / m[k][k]
            for j in range(k, n):
                m[i][j] -= f * m[k][j]
    return d


def perm_sign(p):
    s, p = 1, list(p)
    for i in range(len(p)):
        while p[i] != i:
            j = p[i]
            p[i], p[j] = p[j], p[i]
            s = -s
    return s


# ---- typed entries: (text, value) ----
def entry(kind):
    if kind == "int":
        v = rnd.randint(-9, 9)
        return str(v), F(v)
    if kind == "frac":
        p, q = rnd.randint(-40, 40), rnd.randint(2, 12)
        return (f"-{-p}÷{q}" if p < 0 else f"{p}÷{q}"), F(p, q)
    if kind == "dec":
        v = F(rnd.randint(-999, 999), rnd.choice((10, 100, 1000, 4)))
        s = f"{float(v):.3f}".rstrip("0")
        s = s + "0" if s.endswith(".") else s
        return s, F(s)
    if kind == "big":
        v = rnd.randint(-(LIM - 1), LIM - 1)
        return str(v), F(v)
    p, q = rnd.randint(-(LIM - 1), LIM - 1), rnd.randint(2, LIM - 1)          # "bigq"
    return (f"-{-p}÷{q}" if p < 0 else f"{p}÷{q}"), F(p, q)


KINDS = ("int", "int", "frac", "dec", "big", "bigq")


def matrix(r, c, kind):
    cells = [[entry(kind if rnd.random() < 0.8 else rnd.choice(KINDS)) for _ in range(c)] for _ in range(r)]
    return [[t for t, _ in row] for row in cells], [[v for _, v in row] for row in cells]


class Refuse(Exception):
    pass


def check_fits(v):
    vals = [x for r in v for x in r] if isinstance(v, list) else [v]
    if not all(fits(x) for x in vals):
        raise Refuse("TOO_LONG")
    return v


# ---- cases: (text, the answer (a value or a status), the form's expansions or None) ----
cases = []


def add(text, fn, forms=None):
    try:
        want = fn()
    except Refuse as e:
        want = str(e)
    cases.append((text, want, forms))


def ent_forms(texts, f):
    return [[f(i, j) for j in range(len(texts[0]))] for i in range(len(texts))]


def random_cases(n):
    for _ in range(n):
        kind = rnd.choice(KINDS)
        r, c = rnd.randint(1, 4), rnd.randint(1, 4)
        op = rnd.randrange(10)
        at, av = matrix(r, c, kind)
        if op == 0:                                     # A+B, A-B
            bt, bv = matrix(r, c, kind)
            s = rnd.choice("+-")
            sg = 1 if s == "+" else -1
            add(mtext(at) + s + mtext(bt), lambda: check_fits([[av[i][j] + sg * bv[i][j] for j in range(c)] for i in range(r)]),
                ent_forms(at, lambda i, j: f"{at[i][j]}{s}{bt[i][j]}"))
        elif op == 1:                                   # A×B
            k = rnd.randint(1, 4)
            bt, bv = matrix(c, k, kind)
            add(mtext(at) + "×" + mtext(bt),
                lambda: check_fits([[sum((av[i][t] * bv[t][j] for t in range(c)), F(0)) for j in range(k)] for i in range(r)]),
                [[ "+".join(f"{at[i][t]}×{bt[t][j]}" for t in range(c)) for j in range(k)] for i in range(r)])
        elif op in (2, 3):                              # k×A, A×k, A÷k: k in parentheses when it is p÷q or negative,
            kt, kv = entry(rnd.choice(KINDS))           # so that each is one operation, as its form is one fold
            kt = f"({kt})" if "÷" in kt or kt.startswith("-") else kt
            if op == 2 and rnd.random() < 0.5:
                add(f"{kt}×" + mtext(at), lambda: check_fits([[kv * x for x in row] for row in av]),
                    ent_forms(at, lambda i, j: f"{kt}×{at[i][j]}"))
            elif op == 2:
                add(mtext(at) + f"×{kt}", lambda: check_fits([[x * kv for x in row] for row in av]),
                    ent_forms(at, lambda i, j: f"{at[i][j]}×{kt}"))
            else:
                def q():
                    if kv == 0:
                        raise Refuse("UNDEFINED")
                    return check_fits([[x / kv for x in row] for row in av])
                add(mtext(at) + f"÷{kt}", q, ent_forms(at, lambda i, j: f"{at[i][j]}÷{kt}") if kv else None)
        elif op == 4:                                   # -A, TRANSPOSE(A)
            if rnd.random() < 0.5:
                add("-" + mtext(at), lambda: check_fits([[-x for x in row] for row in av]),
                    ent_forms(at, lambda i, j: f"-{at[i][j]}"))
            else:
                add(f"TRANSPOSE({mtext(at)})", lambda: [[av[i][j] for i in range(r)] for j in range(c)],
                    [[at[i][j] for i in range(r)] for j in range(c)])
        elif op in (5, 6):                              # DET(A)
            at, av = matrix(r, r, kind)
            terms = []
            for p in permutations(range(r)):
                t = "×".join(at[i][p[i]] for i in range(r))
                terms.append(("+" if perm_sign(p) > 0 else "-") + t)
            form = "".join(terms).lstrip("+")
            add(f"DET({mtext(at)})", lambda: check_fits(det(av)), form)
        elif op == 7:                                   # chains, as the parser groups them
            bt, bv = matrix(c, c, kind)
            ct, cv = matrix(c, rnd.randint(1, 4), kind)
            def chain():
                ab = check_fits([[sum((av[i][t] * bv[t][j] for t in range(c)), F(0)) for j in range(c)] for i in range(r)])
                return check_fits([[sum((ab[i][t] * cv[t][j] for t in range(c)), F(0)) for j in range(len(cv[0]))] for i in range(r)])
            add(mtext(at) + "×" + mtext(bt) + "×" + mtext(ct), chain)
        elif op == 8:                                   # numbers with DET's numbers
            at, av = matrix(r, r, kind)
            kt, kv = entry(rnd.choice(KINDS))
            if kt.startswith("-"):
                kt = f"({kt})"
            s = rnd.choice("+-×")
            def num():
                d = check_fits(det(av))
                return check_fits(d + kv if s == "+" else d - kv if s == "-" else d * kv)
            add(f"DET({mtext(at)}){s}{kt}", num)
        else:                                           # no matrix: simplify's answer (abacus #22226 (3))
            xt, _ = entry(rnd.choice(KINDS))
            yt, _ = entry(rnd.choice(KINDS))
            t = f"{xt}{rnd.choice('+-×')}{yt}"
            cases.append((t, "SIMPLIFY", t))


def built_cases(n):
    for t in range(n):
        k = rnd.randint(2, 4)
        if t % 2 == 0:
            while True:
                u = [[rnd.randint(-15, 15) for _ in range(k)] for _ in range(k)]
                if det([[F(x) for x in r] for r in u]) != 0:
                    break
            p = [rnd.randrange(2 ** 57, 2 ** 58) | 1 for _ in range(k)]
            cfs = [F(p[j], p[(j + 1) % k]) for j in range(k)]
            m = [[u[i][j] * cfs[j] for j in range(k)] for i in range(k)]
            add(f"DET({mtext([[ftext(x) for x in r] for r in m])})", lambda m=m: check_fits(det(m)))
        else:
            q = [rnd.randrange(2 ** 60, 2 ** 61) | 1 for _ in range(2 * k)]
            x = [F(1, q[2 * (i // 2)]) * (1 if i % 2 == 0 else -1) for i in range(k)]
            y = [F(1, q[2 * (i // 2) + 1]) for i in range(k)]
            if k % 2:
                x[-1], y[-1] = F(1), F(rnd.randint(1, 9))
            add(mtext([[ftext(v) for v in x]]) + "×" + mtext([[ftext(v)] for v in y]),
                lambda x=x, y=y: [[sum((x[i] * y[i] for i in range(len(x))), F(0))]])


def mprod(a, b):
    return [[sum((a[i][t] * b[t][j] for t in range(len(b))), F(0)) for j in range(len(b[0]))] for i in range(len(a))]


def line_cases(n):
    """texts that fill a calculator line in the shapes that take the most arena (§7 (1)): each at most 191 bytes"""
    def filled(r, c, w, kind):
        cells = []
        for _ in range(r * c):
            if kind == "frac":
                p, q = rnd.randint(-(10 ** w - 1), 10 ** w - 1), rnd.randint(10 ** (w - 1) + 1, 10 ** w - 1)
                cells.append(((f"-{-p}÷{q}" if p < 0 else f"{p}÷{q}"), F(p, q)))
            elif kind == "dec":
                v = F(rnd.randint(-(10 ** (w + 1) - 1), 10 ** (w + 1) - 1), 10 ** w)
                t = f"{v.numerator * (10 ** w // v.denominator) / 10 ** w:.{w}f}"
                cells.append((t, F(t)))
            else:
                v = rnd.randint(-(10 ** w - 1), 10 ** w - 1)
                cells.append((str(v), F(v)))
        return ([[cells[i * c + j][0] for j in range(c)] for i in range(r)],
                [[cells[i * c + j][1] for j in range(c)] for i in range(r)])
    made = 0
    while made < n:
        shape = rnd.randrange(7)
        kind = rnd.choice(("int", "frac", "dec"))
        for w in range(9, 0, -1):
            ms = [filled(4, 4, w, kind) for _ in range(4)]
            t = [mtext(m[0]) for m in ms]
            v = [m[1] for m in ms]
            if shape == 0:
                k = rnd.randint(2, 4)
                text, fn = "×".join(t[:k]), (lambda k=k, v=v: [check_fits(x) for x in [None]] and None)
                def fn(k=k, v=v):
                    acc = v[0]
                    for x in v[1:k]:
                        acc = check_fits(mprod(acc, x))
                    return acc
            elif shape == 1:
                text = f"DET({t[0]})"
                fn = lambda v=v: check_fits(det(v[0]))
            elif shape == 2:
                text = f"{t[0]}×{t[1]}"
                fn = lambda v=v: check_fits(mprod(v[0], v[1]))
            elif shape == 3:
                text = f"({t[0]}×{t[1]})×({t[2]}×{t[3]})"
                fn = lambda v=v: check_fits(mprod(check_fits(mprod(v[0], v[1])), check_fits(mprod(v[2], v[3]))))
            elif shape == 4:
                text = f"DET({t[0]}×{t[1]})"
                fn = lambda v=v: check_fits(det(check_fits(mprod(v[0], v[1]))))
            elif shape == 5:
                text = f"DET({t[0]})×DET({t[1]})"
                fn = lambda v=v: check_fits(check_fits(det(v[0])) * check_fits(det(v[1])))
            else:
                k = rnd.randint(2, 4)
                text = "+".join(t[:k])
                def fn(k=k, v=v):
                    acc = v[0]
                    for x in v[1:k]:
                        acc = check_fits([[acc[i][j] + x[i][j] for j in range(4)] for i in range(4)])
                    return acc
            if len(text.encode()) <= 191:
                add(text, fn)
                made += 1
                break


FIXED_TEXTS = set()
FIXED = [
    # flat chains are one level each, as simplify's sums: past the depth guard's 44 links, and right-nested past it
    ("1" + "+1" * 95, "=96"), ("-1" + "+-1" * 63, "=-64"), ("-" * 61 + "[[1,2]]", "=[[-1,-2]]"), ("-" * 60 + "[[1,2]]", "=[[1,2]]"),
    ("[[1]]" + "+[[1]]" * 31, "=[[32]]"), ("[[1]]+[[1]]" + "×1" * 58, "=[[2]]"), ("2×" * 61 + "[[1]]", "=[[2305843009213693952]]"),
    ("[[1]]" + "×2" * 62, "TOO_LONG"), ("[[1]]" + "^2" + "+[[1]]" * 20, "NOT_DIFFERENTIABLE ^"),
    ("-1÷3" + "+-1÷3" * 31, "=-32÷3"), ("[[" + "-1÷3+" * 30 + "-1÷3]]", "=[[-31÷3]]"),
    ("[[1,2]]+[[1],[2]]", "SIZE_MISMATCH"), ("[[1,2]]+[[3]]", "SIZE_MISMATCH"), ("[[1],[2]]-[[1,2],[3,4]]", "SIZE_MISMATCH"), ("[[1,2]]×[[1,2]]", "SIZE_MISMATCH"), ("DET([[1,2,3]])", "SIZE_MISMATCH"),
    ("DET(2)", "SIZE_MISMATCH"), ("TRANSPOSE(2)", "SIZE_MISMATCH"), ("[[1,2],[3]]", "SIZE_MISMATCH"),
    ("[[1,2,3,4,5]]", "SIZE_MISMATCH"), ("[[1],[2],[3],[4],[5]]", "SIZE_MISMATCH"), ("2+[[1]]", "SIZE_MISMATCH"),
    ("[[1,2],[3,4]]÷0", "UNDEFINED"), ("[[1÷0]]", "UNDEFINED"), ("[[X]]", "NOT_NUMERIC"), ("[[π]]", "NOT_NUMERIC"),
    ("[[SQRT(2)]]", "NOT_NUMERIC"), ("X+1", "NOT_NUMERIC"), ("[[2^70]]", "TOO_LONG"), ("2^70", "TOO_LONG"),
    ("[[123456789012345678901]]", "TOO_LONG"), ("[1,2,3]", "NOT_DIFFERENTIABLE ["), ("[[[1]]]", "NOT_DIFFERENTIABLE ["),
    ("[[1,2],[3,4]]^2", "NOT_DIFFERENTIABLE ^"), ("DET([[1]])^2", "NOT_DIFFERENTIABLE ^"),
    ("[[1]]÷[[2]]", "NOT_DIFFERENTIABLE ÷"), ("ABS([[1]])", "NOT_DIFFERENTIABLE ABS"),
    ("[[1]]=[[1]]", "NOT_DIFFERENTIABLE ="), ("[[1 ,2]]", "SYNTAX 3"), ("[]", "SYNTAX 1"),
    ("DET([[0,0],[0,0]])", F(0)), ("DET([[0,1],[1,0]])", F(-1)), ("DET([[1,2],[2,4]])", F(0)),
    ("DET([[0,0,1],[0,1,0],[1,0,0]])", F(-1)),
    # §8's mark, each branch, by the exact text (each value worked by hand; "=" is the answer printed as it is):
    # a product of 1 or 0 unmarked, -1 marked; a sum of 0 unmarked, of 1 marked; - and TRANSPOSE keep it; DET of a 1×1
    ("[[0.5,1]]×[[2],[1÷4]]", "=[[5÷4]]"), ("[[-0.5,1]]×[[2],[1÷4]]", "=[[-0.75]]"),
    ("DET([[0.5,0.5],[0.5,0.5]])+1÷4", "=1÷4"), ("DET([[0.5,0],[0,2]])+1÷4", "=5÷4"),
    ("DET([[0.5,0],[0,3]])+1÷4", "=1.75"), ("2×[[0.5]]+[[1÷4]]", "=[[5÷4]]"), ("3×[[0.5]]+[[1÷4]]", "=[[1.75]]"),
    ("[[0.5]]÷0.5+[[1÷4]]", "=[[5÷4]]"), ("[[0.5]]-[[0.5]]+[[1÷4]]", "=[[1÷4]]"),
    ("[[0.5]]+[[0.5]]+[[1÷4]]", "=[[1.25]]"), ("-[[0.5]]+[[1]]", "=[[0.5]]"), ("TRANSPOSE([[0.5,1÷4]])", "=[[0.5],[1÷4]]"),
    ("DET([[1.0]])+1÷4", "=1.25"), ("[[1.0]]×[[1]]+[[1÷4]]", "=[[5÷4]]"), ("[[1.0]]+[[1÷4]]", "=[[1.25]]"),
    ("[[0.5,0.5]]×[[2],[-2]]+[[1÷4]]", "=[[1÷4]]"), ("[[0.25,1]]×[[2],[1]]", "=[[1.5]]"), ("[[0.5,1]]×[[0],[1÷4]]", "=[[1÷4]]"),
    ("DET([[0,2,0,0],[0,0,0,3],[5,0,0,0],[0,0,7,0]])", det([[F(x) for x in r] for r in [[0, 2, 0, 0], [0, 0, 0, 3], [5, 0, 0, 0], [0, 0, 7, 0]]])),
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
    """the printed answer: a number, or rows of numbers' texts"""
    if not out.startswith("["):
        return out
    if not (out.startswith("[[") and out.endswith("]]")):
        return None
    return [r.split(",") for r in out[2:-2].split("],[")]


def judge(case, st, out, forms_out, lens):
    """None when right, else why not"""
    text, want, forms = case
    if want == "SIMPLIFY":
        s_st, s_out = forms_out
        if s_st == "OK" and read_num(s_out) is not None:
            return None if (st, out) == ("OK", s_out) else f"{st} {out}, simplify's {s_out}"
        return None if st in ("TOO_LONG", "NOT_NUMERIC") else f"{st} {out} where simplify gives {s_st} {s_out}"
    if isinstance(want, str) and want.startswith("="):
        return None if (st, out) == ("OK", want[1:]) else f"want {want[1:]}, got {st} {out}"
    if isinstance(want, str):
        got = st + (" " + out if st in ("NOT_DIFFERENTIABLE", "SYNTAX") else "")
        return None if got == want else f"want {want}, got {got}"
    if st == "TOO_LONG":
        if lens is not None and lens[0] > 191 and lens[1] > 191:
            return None
        return f"TOO_LONG for an answer the rule prints (as fractions {lens and lens[0]} B, as decimals {lens and lens[1]} B)"
    if st not in ("OK", "DECIMAL_FORM"):
        return f"{st} {out}"
    if len(out.encode()) > 191:
        return "past 191 bytes"
    got = read(out)
    if isinstance(want, F):
        v = read_num(got) if isinstance(got, str) else None
        if v != want:
            return f"value {got}, want {ftext(want)}"
        if forms_out is not None and st == "OK" and forms_out != out:
            return f"form {out}, simplify's {forms_out}"
        return None
    if not isinstance(got, list) or len(got) != len(want) or any(len(r) != len(want[0]) for r in got):
        return f"shape {out}"
    for i, row in enumerate(got):
        for j, s in enumerate(row):
            if read_num(s) != want[i][j]:
                return f"entry ({i},{j}) {s}, want {ftext(want[i][j])}"
            if forms_out is not None and st == "OK" and forms_out[i][j] is not None and forms_out[i][j] != s:
                return f"entry ({i},{j}) form {s}, simplify's {forms_out[i][j]}"
    return None


def main():
    random_cases(1600)
    built_cases(400)
    line_cases(600)
    for t, w in FIXED:
        cases.append((t, w, None))
        FIXED_TEXTS.add(t)
    rows = [("matrix", 1, a, t) for t, _, _ in cases for a in ARENAS]
    res = gc(rows)
    by = {a: [res[k * len(ARENAS) + i] for k in range(len(cases))] for i, a in enumerate(ARENAS)}
    if LEAST:
        tries = (512, 768, 1024, 1536, 2048, 3072, 4096, 6144, 8800, 12288, 16384)
        at = {a: gc([("matrix", 1, a, t) for t, _, _ in cases]) for a in tries}
        worst = {}
        for k, (t, _, _) in enumerate(cases):
            ref = by[16384][k]
            if ref[0] == "NO_ROOM":
                continue
            least = next(a for a in tries if all(at[b][k] == ref for b in tries if b >= a))
            key = ("at most 191 bytes" if len(t.encode()) <= 191 else "longer", "printed" if ref[0] in ("OK", "DECIMAL_FORM") else "refused")
            if least > worst.get(key, (0, ""))[0]:
                worst[key] = (least, t)
        for key in sorted(worst):
            print(f"least arena, texts {key[0]}, {key[1]}: {worst[key][0]} ({worst[key][1][:70]})")
        # the line's cases past 2,048 B, each to the byte by the CLI's --min-arena
        cli = os.path.join(os.path.dirname(GOLDEN), "casim")
        exact = []
        for k, (t, _, _) in enumerate(cases):
            ref = by[16384][k]
            if len(t.encode()) <= 191 and ref[0] != "NO_ROOM" and at[2048][k] != ref:
                o = subprocess.run([cli, "--min-arena", "--arena", "16384", "matrix", t, "RAD"], capture_output=True, text=True).stdout
                m = re.search(r"arena (\d+)", o)
                exact.append((int(m.group(1)) if m else -1, ref[0], t))
        for a, st, t in sorted(exact, reverse=True)[:6]:
            print(f"  {a} B {st}: {t[:90]}")
        print(f"  {len(exact)} line texts need more than 2,048 B")
        return
    # the forms: simplify of each expansion, and each answer's entries as fractions and as →DEC for the line's lengths
    srows, sidx = [], []
    for k, (t, w, forms) in enumerate(cases):
        if w == "SIMPLIFY":
            sidx.append((len(srows), -1))
            srows.append(("simplify", 1, 65536, t))
            continue
        if forms is None or isinstance(w, str):
            sidx.append(None)
            continue
        flat = [forms] if isinstance(forms, str) else [x for r in forms for x in r]
        sidx.append((len(srows), len(flat)))
        srows += [("simplify", 1, 65536, x) for x in flat]
    lrows, lidx = [], []
    for k, (t, w, forms) in enumerate(cases):
        if isinstance(w, str):
            lidx.append(None)
            continue
        flat = [w] if isinstance(w, F) else [x for r in w for x in r]
        lidx.append((len(lrows), len(flat)))
        lrows += [("simplify", a, 65536, ftext(x)) for x in flat for a in (1, 1 | DEC)]
    sres, lres = gc(srows) if srows else [], gc(lrows) if lrows else []

    def forms_out(k):
        if sidx[k] is None:
            return None
        i, n = sidx[k]
        if n < 0:
            return sres[i]
        got = [o if s == "OK" and read_num(o) is not None else None for s, o in sres[i:i + n]]
        w = cases[k][1]
        if isinstance(w, F):
            return got[0]
        cols = len(w[0])
        return [got[r * cols:(r + 1) * cols] for r in range(len(w))]

    def lens(k):
        if lidx[k] is None:
            return None
        i, n = lidx[k]
        w = cases[k][1]
        cols = 1 if isinstance(w, F) else len(w[0])
        rows_ = 1 if isinstance(w, F) else len(w)
        frac = [lres[i + 2 * q][1] for q in range(n)]
        dec = [lres[i + 2 * q + 1][1] for q in range(n)]
        if isinstance(w, F):
            return len(frac[0].encode()), len(dec[0].encode())
        f = lambda xs: len(mtext([xs[r * cols:(r + 1) * cols] for r in range(rows_)]).encode())
        return f(frac), f(dec)

    # controls: the judge must catch each
    ctl = 0
    for k, (t, w, forms) in enumerate(cases):
        st, out = by[16384][k]
        if not isinstance(w, list) or st != "OK" or judge(cases[k], st, out, forms_out(k), lens(k)):
            continue
        g = read(out)
        bad = []
        if len(g) > 1 and len(g[0]) > 1 and any(g[i][j] != g[j][i] for i in range(min(len(g), len(g[0]))) for j in range(min(len(g), len(g[0])))):
            if len(g) == len(g[0]):
                bad.append(mtext([[g[j][i] for j in range(len(g))] for i in range(len(g[0]))]))
        nz = [(i, j) for i in range(len(g)) for j in range(len(g[0])) if read_num(g[i][j]) != 0]
        if nz:
            i, j = nz[0]
            h = [r[:] for r in g]
            h[i][j] = h[i][j][1:] if h[i][j].startswith("-") else "-" + h[i][j]
            bad.append(mtext(h))
        dm = [(i, j) for i in range(len(g)) for j in range(len(g[0])) if "." in g[i][j]]
        if dm and forms is not None:
            i, j = dm[0]
            h = [r[:] for r in g]
            h[i][j] = ftext(read_num(h[i][j]))
            if h[i][j] != g[i][j]:
                bad.append(mtext(h))
        for b in bad:
            if judge(cases[k], "OK", b, forms_out(k), lens(k)) is None:
                print(f"FAIL scripts/matrix-values.py: the control {b[:80]} for {t[:60]} was judged right")
                sys.exit(1)
            ctl += 1
        if judge(cases[k], "TOO_LONG", "", forms_out(k), lens(k)) is None and lens(k)[0] <= 191:
            print(f"FAIL scripts/matrix-values.py: the control TOO_LONG for {t[:80]} was judged right")
            sys.exit(1)
        ctl += 1
    if ctl < 100:
        print(f"FAIL scripts/matrix-values.py: only {ctl} controls ran")
        sys.exit(1)

    wrong = 0
    # the other operations read no matrix (§11): each refuses the "[" as before
    other = [(op, t) for op in ("simplify", "derive", "expand") for t in ("[[1]]", "[1,2]", "2×[[1,2]]", "[[1,2],[3,4]]+1")]
    for (op, t), (st2, out2) in zip(other, gc([(op, 1, 8800, t) for op, t in other])):
        if (st2, out2) != ("NOT_DIFFERENTIABLE", "["):
            wrong += 1
            print(f"FAIL scripts/matrix-values.py: {op} {t}: {st2} {out2[:40]}, not NOT_DIFFERENTIABLE [")
    count = {}
    for k, case in enumerate(cases):
        st, out = by[16384][k]
        why = judge(case, st, out, forms_out(k), lens(k))
        for a in ARENAS[1:]:
            # an answer printed at 16,384 B is printed at LINE_GATE for a generated line and at ANY_ARENA for any; a
            # refusal past 2^62 may be NO_ROOM where its work doesn't fit; nothing else may change
            s2 = by[a][k]
            need = LINE_GATE if len(case[0].encode()) <= 191 and case[0] not in FIXED_TEXTS else ANY_ARENA
            if s2 != by[16384][k] and not (s2[0] == "NO_ROOM" and (st == "TOO_LONG" or a < need)):
                why = why or f"at {a} B: {s2[0]} {s2[1][:40]}, at 16,384 B: {st} {out[:40]}"
        key = st if isinstance(case[1], str) or st != "OK" else "OK"
        count[key] = count.get(key, 0) + 1
        if why:
            wrong += 1
            if wrong <= 8:
                print(f"FAIL scripts/matrix-values.py: {case[0][:100]}: {why}")
    print(f"matrix values: {len(cases)} cases at {', '.join(map(str, ARENAS))} B, {wrong} wrong; {ctl} controls caught; "
          + ", ".join(f"{k} {v}" for k, v in sorted(count.items())))
    sys.exit(1 if wrong else 0)


main()
