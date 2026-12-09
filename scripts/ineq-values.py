#!/usr/bin/env python3
"""CAS 050's sets judged against the truth (make check; work/050-inequalities.md §10): 3,000 seeded inequalities built
from known roots, each solved once through golden_check --record, and each answer judged at 60 digits: every printed
endpoint is a true root, and membership agrees with f's sign at every true root and at a point inside every interval
between them and on both rays. The draws: products of up to four linear and quadratic factors over Q, each to a power
up to 3, leads of both signs, every relation, a fifth typed as `0 op f`, and an eighth whole pure powers a×X^n+k.
NO_ROOM (solve's 10^7 bound) and TOO_LONG may refuse; any other status, UNDECIDED and PARTIAL included, fails: none of
these needs one. The control first: the answers with one set's relation turned round must fail.

    scripts/ineq-values.py [golden_check]"""
import decimal
import os
import random
import re
import subprocess
import sys
import tempfile
from decimal import Decimal as D
from fractions import Fraction as F
from math import gcd, isqrt

decimal.getcontext().prec = 80
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GOLDEN = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "golden_check")
N = 3000
EPS = D("1e-45")
rnd = random.Random(50)


def factor():
    """a factor: its text, its real roots, its coefficients (low to high), primitive with a positive lead"""
    if rnd.random() < 0.5:
        q = rnd.choice([1, 1, 1, 2, 3, 5, rnd.randint(1, 50)])
        p = rnd.randint(-60, 60)
        g = gcd(p, q) or 1
        p, q = p // g, q // g
        lead = "" if q == 1 else f"{q}×"
        txt = f"{lead}X{'-' if p >= 0 else '+'}{abs(p)}" if p else f"{lead}X"
        return txt, [D(p) / D(q)], [-p, q]
    while True:
        a, b, c = rnd.choice([1, 1, 2, 3, rnd.randint(1, 20)]), rnd.randint(-30, 30), rnd.randint(-40, 40)
        d = b * b - 4 * a * c
        if gcd(gcd(a, abs(b)), abs(c)) != 1 or (d >= 0 and isqrt(d) ** 2 == d):
            continue                                    # reducible over Q: the linear factors cover it
        roots = [] if d < 0 else [(D(-b) - D(d).sqrt()) / (2 * a), (D(-b) + D(d).sqrt()) / (2 * a)]
        lead = "" if a == 1 else f"{a}×"
        return f"{lead}X^2{'+' if b >= 0 else '-'}{abs(b)}×X{'+' if c >= 0 else '-'}{abs(c)}", roots, [c, b, a]


def pmul(a, b):
    r = [0] * (len(a) + len(b) - 1)
    for i, x in enumerate(a):
        for j, y in enumerate(b):
            r[i + j] += x * y
    return r


def draw():
    """(text of f, its real roots with multiplicities ascending, its coefficients)"""
    if rnd.random() < 0.125:
        n, a = rnd.randint(3, 12), rnd.choice([1, -1, 2, -3, 5])
        k = rnd.choice([1, -1, 2, -2, 8, -8, 16, -27, 3, 81])
        c = F(-k, a)
        r = abs(D(c.numerator) / D(c.denominator)) ** (D(1) / D(n))
        roots = ([r if c > 0 else -r] if n % 2 else [-r, r] if c > 0 else [])
        return f"{a}×X^{n}{'+' if k >= 0 else '-'}{abs(k)}", [(x, 1) for x in roots], [k] + [0] * (n - 1) + [a]
    fs, roots, coef, deg = [], {}, [1], 0
    for _ in range(rnd.randint(1, 4)):
        txt, rs, cf = factor()
        m = rnd.choice([1, 1, 1, 2, 3])
        if deg + (len(cf) - 1) * m > 12:
            break
        deg += (len(cf) - 1) * m
        fs.append(f"({txt})" + (f"^{m}" if m > 1 else ""))
        for _ in range(m):
            coef = pmul(coef, cf)
        for r in rs:
            roots[round(r, 50)] = roots.get(round(r, 50), 0) + m
    lead = rnd.choice([1, 1, -1, 2, -3])
    return (("-" if lead == -1 else "" if lead == 1 else f"{lead}×") + "×".join(fs), sorted(roots.items()),
            [lead * x for x in coef])


def value(text):
    e = re.sub(r"(\d+)", r"D(\1)", text.replace("×", "*").replace("÷", "/").replace("^", "**").replace("SQRT", "sq"))
    return eval(e, {"D": D, "sq": lambda v: v.sqrt()})


def pieces(ans):
    """the printed set as (lo, lo closed, hi, hi closed) pieces, None for an infinite end; its endpoints' values"""
    if ans == "EVERY X":
        return [(None, False, None, False)], []
    if ans == "NO SOLUTION":
        return [], []
    if not ans.startswith("SOLVED: "):
        raise ValueError(ans)
    out, ends = [], []
    for p in ans[8:].split("; "):
        m = re.fullmatch(r"(.+?)(<|≤)X(<|≤)(.+)", p)
        if m:
            lo, hi = value(m.group(1)), value(m.group(4))
            out.append((lo, m.group(2) == "≤", hi, m.group(3) == "≤"))
            ends += [lo, hi]
            continue
        m = re.fullmatch(r"X(<|≤|>|≥|=)(.+)", p)
        if not m:
            raise ValueError(p)
        v = value(m.group(2))
        ends.append(v)
        out.append({"<": (None, False, v, False), "≤": (None, False, v, True), ">": (v, False, None, False),
                    "≥": (v, True, None, False), "=": (v, True, v, True)}[m.group(1)])
    return out, ends


def inside(ps, x):
    for lo, lc, hi, hc in ps:
        if (lo is None or (x >= lo - EPS if lc else x > lo + EPS)) and (hi is None or (x <= hi + EPS if hc else x < hi - EPS)):
            return True
    return False


def fval(coef, x):
    s = D(0)
    for a in reversed(coef):
        s = s * x + a
    return s


def judge(case, st, ans):
    """the first fault in one answer, or None"""
    _, op, roots, coef = case
    if st in ("NO_ROOM", "TOO_LONG"):
        return None
    if st != "OK":
        return f"status {st} {ans}"
    try:
        ps, ends = pieces(ans)
    except (ValueError, SyntaxError) as e:
        return f"unread {e}"
    rv = [r for r, _ in roots]
    for v in ends:
        if not any(abs(v - r) < D("1e-40") for r in rv):
            return f"endpoint {v} is no root"
    pts = []
    for j, r in enumerate(rv):
        pts.append((r, True))
        if j + 1 < len(rv):
            pts.append(((r + rv[j + 1]) / 2, False))
    pts += [(rv[0] - 1, False), (rv[-1] + 1, False)] if rv else [(D(0), False)]
    for x, at_root in pts:
        truth = op in "≤≥" if at_root else (fval(coef, x) > 0) == (op in ">≥")
        if inside(ps, x) != truth:
            return f"at {float(x):.6g} the set says {not truth}"
    return None


def record(cases):
    with tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False, encoding="utf-8") as t:
        t.write("".join(f"solve\t35\t23\t1\t35\t65536\t65536\t{c[0]}\t\\N\t\\N\n" for c in cases))
    try:
        p = subprocess.run([GOLDEN, "--record", t.name], capture_output=True, text=True)
    finally:
        os.unlink(t.name)
    out = [ln.split("\t") for ln in p.stdout.split("\n") if ln and not ln.startswith("#")]
    if p.returncode != 0 or len(out) != len(cases):
        sys.exit(f"FAIL scripts/ineq-values.py: golden_check --record gave {len(out)} of {len(cases)} "
                 f"(exit {p.returncode})")
    return [(f[10], f[11] if len(f) > 11 else "") for f in out]


def main():
    cases = []
    for _ in range(N):
        txt, roots, coef = draw()
        op = rnd.choice(["<", ">", "≤", "≥"])
        if rnd.random() < 0.2:
            typed, coef = f"0{op}{txt}", [-x for x in coef]
        else:
            typed = f"{txt}{op}0"
        cases.append((typed, op, roots, coef))
    got = record(cases)
    turn = {"<": ">", ">": "<", "≤": "≥", "≥": "≤"}
    k = next(i for i, (st, a) in enumerate(got) if st == "OK" and a.startswith("SOLVED: X") and a[9] in turn)
    planted = got[k][1][:9] + turn[got[k][1][9]] + got[k][1][10:]
    if judge(cases[k], "OK", planted) is None:
        sys.exit(f"FAIL scripts/ineq-values.py: the control ({planted} for {cases[k][0]}) passed, so it judges nothing")
    bad, counts = 0, {}
    for case, (st, ans) in zip(cases, got):
        key = st if st != "OK" else ans.split(":")[0]
        counts[key] = counts.get(key, 0) + 1
        why = judge(case, st, ans)
        if why:
            bad += 1
            if bad <= 20:
                print(f"FAIL scripts/ineq-values.py: solve {case[0]}: {ans or st}: {why}")
    print(f"ineq-values: {N} inequalities, " + ", ".join(f"{v} {k}" for k, v in sorted(counts.items()))
          + f"; {bad} wrong; the control was refused")
    sys.exit(1 if bad else 0)


main()
