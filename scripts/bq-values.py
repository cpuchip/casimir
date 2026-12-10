#!/usr/bin/env python3
"""CAS 051's roots judged by their text (make check; work/051-biquadratics.md, abacus #21697 ruling 1): seeded
biquadratics a×X^4+b×X^2+c, half with a×c a square (the denested form) and half not (the nested form), some times a
linear factor or X^k, some negated or typed with = between two sides, each solved through golden_check --record
without the complex bit, with it, and as a relation without and with it (CAS 050: the bit doesn't apply, so
the two must print the same). Every printed root's TEXT is evaluated here, in 60-digit decimal
with its own small reader (numbers, SQRT, ×, ÷, +, -, ^, parentheses and 0i1), not by casim, and compared with the
true roots from the formula: each printed root is a true root, each true root is printed with its multiplicity, in
CAS 020's order (the reals ascending, then by real part, |imaginary part|, the negative one first), and the count
says what the bit adds. Relations are judged by scripts/ineq-values.py's judge. PARTIAL is right only where ruling 2
keeps it (the bit, d < 0, a×c not a square); NO_ROOM and TOO_LONG may refuse. Controls first: an answer with one sign
of a term turned, and one with a ÷D dropped, must each fail.

    scripts/bq-values.py [golden_check]"""
import decimal
import os
import random
import re
import subprocess
import sys
import tempfile
from decimal import Decimal as D
from math import gcd, isqrt

decimal.getcontext().prec = 80
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GOLDEN = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "golden_check")
N = 2000
COMPLEX = 32                        # casim.h's CASIM_COMPLEX, OR'd into the angle
TOL = D("1e-40")
rnd = random.Random(51)

_iv = {"__file__": os.path.join(ROOT, "scripts", "ineq-values.py")}
exec(open(_iv["__file__"], encoding="utf-8").read().rsplit("\nmain()", 1)[0], _iv)   # its judge, not its run


# ---- complex numbers in Decimal: (re, im) ----
def cadd(x, y): return (x[0] + y[0], x[1] + y[1])
def csub(x, y): return (x[0] - y[0], x[1] - y[1])
def cmul(x, y): return (x[0] * y[0] - x[1] * y[1], x[0] * y[1] + x[1] * y[0])


def cdiv(x, y):
    n = y[0] * y[0] + y[1] * y[1]
    return ((x[0] * y[0] + x[1] * y[1]) / n, (x[1] * y[0] - x[0] * y[1]) / n)


def csqrt(z):
    """the principal square root (a real's exactly real or imaginary)"""
    if z[1] == 0:
        return (z[0].sqrt(), D(0)) if z[0] >= 0 else (D(0), (-z[0]).sqrt())
    m = (z[0] * z[0] + z[1] * z[1]).sqrt()
    re = max((m + z[0]) / 2, D(0)).sqrt()          # |z| ± re(z) is 0 or more; rounding may dip below
    im = max((m - z[0]) / 2, D(0)).sqrt()
    return (re, im if z[1] >= 0 else -im)


def cabs(z): return (z[0] * z[0] + z[1] * z[1]).sqrt()


# ---- the reader: a root's text as a value ----
def read(text):
    toks = re.findall(r"0i1|\d+|SQRT|[()×÷+\-^]", text)
    if "".join(toks) != text:
        raise ValueError(f"unread text {text}")
    pos = [0]

    def peek(): return toks[pos[0]] if pos[0] < len(toks) else None

    def take(t=None):
        tok = peek()
        if t is not None and tok != t:
            raise ValueError(f"{text}: wanted {t} at {pos[0]}")
        pos[0] += 1
        return tok

    def expr():
        v = term()
        while peek() in ("+", "-"):
            v = cadd(v, term()) if take() == "+" else csub(v, term())
        return v

    def term():
        v = unary()
        while peek() in ("×", "÷"):
            v = cmul(v, unary()) if take() == "×" else cdiv(v, unary())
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
            n = int(take())
            r = (D(1), D(0))
            for _ in range(n):
                r = cmul(r, v)
            v = r
        return v

    def atom():
        t = take()
        if t == "0i1":
            return (D(0), D(1))
        if t == "SQRT":
            take("(")
            v = expr()
            take(")")
            return csqrt(v)
        if t == "(":
            v = expr()
            take(")")
            return v
        if t and t.isdigit():
            return (D(t), D(0))
        raise ValueError(f"{text}: {t}")

    v = expr()
    if pos[0] != len(toks):
        raise ValueError(f"{text}: trailing")
    return v


# ---- the cases ----
def biquadratic():
    while True:
        a = rnd.choice([1, 1, 1, 2, 3, rnd.randint(1, 40)])
        if rnd.random() < 0.5:                              # a×c a square
            k = rnd.randint(1, 15)
            c = a * k * k * rnd.choice([1, 1, 1, -1])
        else:
            c = rnd.randint(-90, 90)
        b = rnd.randint(-120, 120)
        d = b * b - 4 * a * c
        if not b or not c or not d or gcd(gcd(a, abs(b)), abs(c)) != 1 or (d > 0 and isqrt(d) ** 2 == d):
            continue
        return a, b, c


def roots_of(a, b, c):
    out = []
    sd = csqrt((D(b * b - 4 * a * c), D(0)))
    for s in (-1, 1):
        y = cdiv(((D(-b) + s * sd[0]), s * sd[1]), (D(2 * a), D(0)))
        r = csqrt(y)
        out += [r, (-r[0], -r[1])]
    return out


def pmul(p, q):
    r = [0] * (len(p) + len(q) - 1)
    for i, x in enumerate(p):
        for j, y in enumerate(q):
            r[i + j] += x * y
    return r


def draw():
    a, b, c = biquadratic()
    txt = f"{'' if a == 1 else f'{a}×'}X^4{'+' if b > 0 else '-'}{abs(b)}×X^2{'+' if c > 0 else '-'}{abs(c)}"
    coef, roots = [c, 0, b, 0, a], roots_of(a, b, c)
    u = rnd.random()
    if u < 0.25:
        p, q = rnd.randint(-9, 9), rnd.choice([1, 1, 2, 3])
        g = gcd(abs(p), q) or 1
        p, q = p // g, q // g
        txt = f"({'' if q == 1 else f'{q}×'}X{'-' if p >= 0 else '+'}{abs(p)})×({txt})"
        coef, roots = pmul(coef, [-p, q]), roots + [(D(p) / D(q), D(0))]
    elif u < 0.35:
        k = rnd.randint(1, 3)
        txt = f"X^{k}×({txt})"
        coef, roots = pmul(coef, [0] * k + [1]), roots + [(D(0), D(0))] * k
    if rnd.random() < 0.15:
        txt, coef = f"-({txt})" if not txt.startswith("(") else f"-{txt}", [-x for x in coef]
    return txt, (a, b, c), coef, roots


def is_real(z): return abs(z[1]) <= TOL * (1 + cabs(z))


def before(x, y):
    """x may print before y: CAS 020's order"""
    cx_, cy = not is_real(x), not is_real(y)
    if cx_ != cy:
        return not cx_
    if abs(x[0] - y[0]) > TOL:
        return x[0] < y[0]
    if not cx_:
        return False
    if abs(abs(x[1]) - abs(y[1])) > TOL:
        return abs(x[1]) < abs(y[1])
    return x[1] < y[1]


def judge(case, cx, st, ans):
    """the first fault in an equation's answer, or None"""
    _, (a, b, c), _, truth = case
    if st in ("NO_ROOM", "TOO_LONG"):
        return None
    if st != "OK":
        return f"status {st}"
    real = [z for z in truth if is_real(z)]
    want = truth if cx else real
    if ans.startswith("PARTIAL"):
        square = a * c > 0 and isqrt(a * c) ** 2 == a * c
        return None if cx and b * b - 4 * a * c < 0 and not square else "PARTIAL"
    if ans == "NO REAL ROOTS":
        return None if not want else "said no real roots"
    m = re.fullmatch(r"SOLVED(?:, (\d+) CPLX)?: (.*)", ans)
    if not m:
        return f"unread {ans}"
    if int(m.group(1) or 0) != (0 if cx else len(truth) - len(real)):
        return f"count {m.group(1)}"
    got = []
    for part in m.group(2).split("; "):
        mm = re.fullmatch(r"X=(.+?)(?: \(MULT (\d+)\))?", part)
        if not mm:
            return f"unread {part}"
        try:
            v = read(mm.group(1))
        except (ValueError, decimal.InvalidOperation, ZeroDivisionError) as e:
            return f"unread {e}"
        got += [v] * int(mm.group(2) or 1)
    left = list(want)
    for g in got:
        j = min(range(len(left)), key=lambda i: cabs(csub(left[i], g))) if left else None
        if j is None or cabs(csub(left[j], g)) > TOL * (1 + cabs(g)):
            return f"{g[0]:.12}{g[1]:+.12}i is no root left"
        left.pop(j)
    if left:
        return f"{len(left)} roots missing"
    seen = []
    for g in got:
        if not seen or cabs(csub(seen[-1], g)) > TOL:
            seen.append(g)
    for x, y in zip(seen, seen[1:]):
        if not before(x, y):
            return "order"
    return None


def record(rows):
    with tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False, encoding="utf-8") as t:
        t.write("".join(f"solve\t35\t23\t{angle}\t35\t65536\t65536\t{text}\t\\N\t\\N\n" for text, angle in rows))
    try:
        p = subprocess.run([GOLDEN, "--record", t.name], capture_output=True, text=True)
    finally:
        os.unlink(t.name)
    out = [ln.split("\t") for ln in p.stdout.split("\n") if ln and not ln.startswith("#")]
    if p.returncode != 0 or len(out) != len(rows):
        sys.exit(f"FAIL scripts/bq-values.py: golden_check --record gave {len(out)} of {len(rows)} (exit {p.returncode})")
    return [(f[10], f[11] if len(f) > 11 else "") for f in out]


def typed(txt):
    """a fifth typed with = between two sides: the X^2 term moved right"""
    if rnd.random() < 0.2 and not txt.startswith(("(", "-", "X^")):
        m = re.fullmatch(r"(.*X\^4)([+-]\d+×X\^2)([+-]\d+)", txt)
        if m:
            t = m.group(2)
            return f"{m.group(1)}{m.group(3)}={'-' if t[0] == '+' else ''}{t[1:]}"
    return txt


def main():
    cases = [draw() for _ in range(N)]
    ops = [rnd.choice(["<", ">", "≤", "≥"]) for _ in cases]
    texts = [typed(c[0]) for c in cases]
    rels = [f"{c[0]}{op}0" for c, op in zip(cases, ops)]
    rows = [(t, 1) for t in texts] + [(t, 1 | COMPLEX) for t in texts] + [(t, 1) for t in rels] + [(t, 1 | COMPLEX) for t in rels]
    got = record(rows)
    real, cx, rel, rcx = got[:N], got[N:2 * N], got[2 * N:3 * N], got[3 * N:]

    # the controls, on a fixed case and not on casim's answers: the right text passes, and the same with one term's
    # sign turned, or one ÷D dropped, fails
    case = ("X^4-4×X^2+1", (1, -4, 1), [1, 0, -4, 0, 1], roots_of(1, -4, 1))
    good = "SOLVED: X=(-SQRT(2)-SQRT(6))÷2; X=(SQRT(2)-SQRT(6))÷2; X=(-SQRT(2)+SQRT(6))÷2; X=(SQRT(2)+SQRT(6))÷2"
    if judge(case, False, "OK", good) is not None:
        sys.exit(f"FAIL scripts/bq-values.py: the control's right answer ({good}) was refused")
    for name, bad in (("a term's sign turned", good.replace("X=(SQRT(2)-SQRT(6))÷2", "X=(SQRT(2)+SQRT(6))÷2", 1)),
                      ("a ÷D dropped", good.replace("X=(SQRT(2)-SQRT(6))÷2", "X=(SQRT(2)-SQRT(6))", 1))):
        if judge(case, False, "OK", bad) is None:
            sys.exit(f"FAIL scripts/bq-values.py: the control ({name}: {bad}) passed, so it judges nothing")

    bad, counts = 0, {}
    for mode, outs in (("real", real), ("cx", cx)):
        for case, (st, ans) in zip(cases, outs):
            key = mode + ":" + (st if st != "OK" else ans.split(":")[0])
            counts[key] = counts.get(key, 0) + 1
            why = judge(case, mode == "cx", st, ans)
            if why:
                bad += 1
                if bad <= 20:
                    print(f"FAIL scripts/bq-values.py: {mode} solve {case[0]}: {ans or st}: {why}")
    for case, op, (st, ans) in zip(cases, ops, rel):
        key = "rel:" + (st if st != "OK" else ans.split(":")[0])
        counts[key] = counts.get(key, 0) + 1
        rr = sorted((z[0] for z in case[3] if is_real(z)))
        roots = []
        for r in rr:
            if roots and abs(roots[-1][0] - r) < TOL:
                roots[-1] = (roots[-1][0], roots[-1][1] + 1)
            else:
                roots.append((r, 1))
        why = _iv["judge"]((case[0], op, roots, case[2]), st, ans)
        if why:
            bad += 1
            if bad <= 20:
                print(f"FAIL scripts/bq-values.py: solve {case[0]}{op}0: {ans or st}: {why}")
    # the complex bit doesn't apply to a relation (CAS 050): with it, each relation prints what it prints without
    for t, a, b in zip(rels, rel, rcx):
        if a != b:
            bad += 1
            if bad <= 20:
                print(f"FAIL scripts/bq-values.py: solve {t} with the complex bit: {b[1] or b[0]}, without: {a[1] or a[0]}")
    nested = sum(1 for _, ans in real if "SQRT(" in ans and re.search(r"SQRT\([^()]*SQRT|SQRT\(\(", ans))
    denested = sum(1 for _, ans in real if ans.startswith("SOLVED") and re.search(r"SQRT\(\d+\)[+-]", ans)
                   and not re.search(r"SQRT\([^()]*SQRT|SQRT\(\(", ans))
    if nested < 100 or denested < 100:
        bad += 1
        print(f"FAIL scripts/bq-values.py: too few of a form judged ({nested} nested, {denested} denested)")
    print(f"bq-values: {N} biquadratics x 4 ({nested} nested and {denested} denested answers without the bit), "
          + ", ".join(f"{v} {k}" for k, v in sorted(counts.items())) + f"; each relation the same with the complex bit; {bad} wrong; both controls were refused")
    sys.exit(1 if bad else 0)


main()
