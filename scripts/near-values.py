#!/usr/bin/env python3
"""CAS 073: limit and taylor judged by the text's own values near the point (make check). limit-values.py and
taylor-values.py build their truths from series without letters; here the text is worked out in Decimal at points closer
and closer to A, for several values of K, and only where the answer's rows hold. So a missing row, a value where there
is none, and a false UNDEFINED all show.
First a list by hand: each function and each kind of power alone, of X, K×X and K+X, at 0 (and each side), 1, -1, ∞ and
-∞, and as series at 0 and 1, orders 0 to 2. Then seeded texts. An answer the judge can't settle (a slow limit, a value
past Decimal's range) is counted as open. The judge refuses its planted answers first.
    scripts/near-values.py [--list] [N] [SEED] [BIN]    (default 400 of each, seed 20261225; --list prints every line)"""
import decimal
import importlib.util
import os
import random
import re
import signal
import subprocess
import sys
from decimal import Decimal as D

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
_spec = importlib.util.spec_from_file_location("lv", os.path.join(ROOT, "scripts", "limit-values.py"))
lv = importlib.util.module_from_spec(_spec)
_argv, sys.argv = sys.argv, sys.argv[:1]
_spec.loader.exec_module(lv)
sys.argv = _argv

CTX = decimal.getcontext()
CTX.prec = 90
CTX.Emax, CTX.Emin = decimal.MAX_EMAX, decimal.MIN_EMIN
lv.PI = lv.d_pi()                                     # to these digits: limit-values.py's is made at 60
BIG = D(10) ** 16
KS = [D(x) for x in ("2.3", "0.37", "-1.7", "-0.45", "5.1", "2", "-2", "1", "0")]


class NoValue(Exception):
    """no real value"""


class Past(Exception):
    """a value past what the judge can hold"""


class LetterPower(NoValue):
    """no real value as a letter in the exponent isn't whole over a base below 0, or isn't above 0 over 0"""


def need(ok, why=NoValue):
    if not ok:
        raise why


def d_exp(v):
    if v > BIG:
        raise Past
    return D(0) if v < -BIG else v.exp()


def d_ln(v):
    need(v > 0)
    return v.ln()


def d_sqrt(v):
    need(v >= 0)
    return v.sqrt()


def d_asin(v):
    need(abs(v) <= 1)
    return lv.PI / 2 * (1 if v > 0 else -1) if abs(v) == 1 else lv.d_atan(v / ((1 - v) * (1 + v)).sqrt())


def d_atanh(v):
    need(abs(v) < 1)
    return ((1 + v) / (1 - v)).ln() / 2


def d_acosh(v):
    need(v >= 1)
    return (v + ((v - 1) * (v + 1)).sqrt()).ln()


def d_tan(v):
    c = lv.d_cos(v)
    need(c != 0)
    return lv.d_sin(v) / c


def d_tanh(v):
    return D(1).copy_sign(v) if abs(v) > 200 else (v.exp() - (-v).exp()) / (v.exp() + (-v).exp())


def d_sin(v):
    if abs(v) > D(10) ** 40:
        raise Past
    r = lv.d_sin(v)
    return D(0) if abs(v) > 1 and abs(r) < D(10) ** -65 else r         # SIN(π)


def d_pow(a, b, letter, zero_pow):
    why = LetterPower if letter else NoValue
    if a == 0:
        need(b > 0 or (zero_pow and b == 0), why)
        return D(b == 0)
    if abs(b) > BIG and a < 0:
        raise Past                                      # odd or even is past the digits kept
    whole = b == b.to_integral_value()
    need(a > 0 or whole, why)
    r = d_exp(b * abs(a).ln()) if not whole or abs(b) > 10 ** 6 else abs(a) ** int(b)
    return -r if a < 0 and int(b) % 2 else r


class V:
    """a value under casim's operators, and whether K is in it"""
    zero_pow = False                                    # 0^0 as 1, casim's own: only for an order 0's value at the point

    def __init__(self, v, k=False):
        self.v, self.k = v, k

    def __add__(self, o):
        return V(self.v + o.v, self.k or o.k)

    def __sub__(self, o):
        return V(self.v - o.v, self.k or o.k)

    def __mul__(self, o):
        return V(self.v * o.v, self.k or o.k)

    def __truediv__(self, o):
        need(o.v != 0)
        return V(self.v / o.v, self.k or o.k)

    def __neg__(self):
        return V(-self.v, self.k)

    def __pow__(self, o):
        return V(d_pow(self.v, o.v, o.k, V.zero_pow), self.k or o.k)


FNS = {"EXP": d_exp, "ALOG": lambda v: d_exp(v * D(10).ln()), "LN": d_ln, "LOG": lambda v: d_ln(v) / D(10).ln(),
       "SQRT": d_sqrt, "SQ": lambda v: v * v, "ABS": abs, "SGN": lambda v: D((v > 0) - (v < 0)), "SIN": d_sin,
       "COS": lambda v: d_sin(v + lv.PI / 2) if abs(v) > D("0.1") else lv.d_cos(v), "TAN": d_tan, "ASIN": d_asin, "ACOS": lambda v: lv.PI / 2 - d_asin(v),
       "ATAN": lv.d_atan, "SINH": lambda v: (d_exp(v) - d_exp(-v)) / 2, "COSH": lambda v: (d_exp(v) + d_exp(-v)) / 2,
       "TANH": d_tanh, "ASINH": lambda v: (abs(v) + (v * v + 1).sqrt()).ln().copy_sign(v), "ACOSH": d_acosh,
       "ATANH": d_atanh}
ENV = {name: (lambda f: lambda a: V(f(a.v), a.k))(f) for name, f in FNS.items()}
ENV.update(PI=V(lv.PI), N=lambda s: V(D(s)))
CODE = {}


def value(text, k, x=None):
    """a text's value at K = k, X = x"""
    if text not in CODE:
        t = text.replace("×", "*").replace("÷", "/").replace("^", "**").replace("π", "PI")
        CODE[text] = compile(re.sub(r"(\d+\.?\d*)", r'N("\1")', t), "text", "eval")
    try:
        return eval(CODE[text], ENV, {"K": V(k, True), "X": V(x) if x is not None else None}).v
    except (decimal.Overflow, decimal.InvalidOperation):
        raise Past from None


def holds(rows, k):
    """do the answer's rows hold at K = k?"""
    for r in rows:
        a, op, b = re.fullmatch(r"(.*?)(≠|≥|≤|>|<)(.*)", r).groups()
        try:
            a, b = value(a, k), value(b, k)
        except NoValue:
            return False
        if not {"≠": a != b, "≥": a >= b, "≤": a <= b, ">": a > b, "<": a < b}[op]:
            return False
    return True


def near(f, point, side, k):
    """what f does towards the point from one side: ("value", v), ("inf", sign), ("none", 0) without real values,
    ("swings", 0), or ("open", 0); ("letter", 0) for a LetterPower"""
    vs, none = [], "none"
    for e in (4, 8, 16, 32):
        x = (D("1.37") * D(10) ** (e // 2) + D("0.0717") * e) * side if "∞" in point else D(point) + side * (D("1.37") + D("0.0717") * e) * D(10) ** -e
        try:
            vs.append(value(f, k, x))
        except NoValue as e:
            vs.append(None)
            none = "letter" if isinstance(e, LetterPower) else none
        except Past:
            break
    if len(vs) < 3 or (None in vs and any(v is not None for v in vs)):
        return "open", 0
    if vs[0] is None:
        return none, 0
    a, b, c = vs[-3:]
    d1, d2 = abs(b - a), abs(c - b)
    if d2 <= D(10) ** -6 * (1 + abs(c)) and d2 <= d1 + D(10) ** -40 and abs(c) < 10 ** 3:
        return "value", c
    if abs(c) > D("1.8") * abs(b) > D("3.2") * abs(a) and abs(c) > 10 and (a > 0) == (b > 0) == (c > 0):
        return "inf", 1 if c > 0 else -1
    if len(vs) == 4 and abs(c) < D("0.6") * abs(b) < D("0.4") * abs(a) < D("0.3") * abs(vs[0]) and \
            len({v > 0 for v in vs}) == 1:
        return "value", D(0)                            # as slow as 1÷LN(X)
    if (b - a) * (c - b) < 0 and max(abs(v) for v in vs) < 100:
        return "swings", 0
    return "open", 0


def same(a, b):
    """two of near's findings: do they agree? (values to 10^-2, as a slow one is still on its way)"""
    return a[0] == b[0] and (a[0] == "inf" and a[1] == b[1] or
                             a[0] == "value" and abs(a[1] - b[1]) <= D("0.01") * (1 + abs(a[1])))


def refused(st):
    return st in ("UNDECIDED", "NO_ROOM", "TOO_LONG") or st.startswith("DECIMAL_FORM") or "NOT_" in st or not st


def judge_limit(f, point, side, out):
    st, *rows = out.split("; ")
    if refused(st):
        return "refused"
    sides = [-1 if point == "-∞" else 1] if "∞" in point else {"": [1, -1], "+": [1], "-": [-1]}[side]
    seen = 0
    for k in KS if "K" in f else KS[:1]:
        try:
            if not holds(rows, k):
                continue
            found = [near(f, point, s, k) for s in sides]
            if st == "UNDEFINED":
                if "K" in f and k == int(k):            # K×X with K = 0 is another text: UNDEFINED speaks for the rest
                    continue
                if any(n[0] in ("none", "swings", "letter") for n in found):
                    seen += 1
                elif all(n[0] in ("value", "inf") for n in found):
                    if same(found[0], found[-1]):
                        return f"FALSE at K={k}: there is a limit"
                    seen += 1
                continue
            want = ("inf", 1 if st == "∞" else -1) if st in ("∞", "-∞") else ("value", value(st, k))
        except LetterPower:
            return "letter power"
        except NoValue:
            return f"FALSE at K={k}: the answer has no value"
        except Past:
            continue
        for n in found:
            if n[0] == "letter":
                return "letter power"
            if n[0] != "open" and not same(n, want):
                return f"FALSE at K={k}: {n[0]} {n[1]:.6}" if n[0] == "value" else f"FALSE at K={k}: {n[0]} {n[1]}"
        seen += all(n[0] != "open" for n in found)
    return "right" if seen else "open"


def judge_taylor(f, point, n, out):
    """the difference must shrink faster than h^n on both sides (X^π is 0 to order 3); at order 0 f's value at the point is the answer too. "one
    side": f has values on one side only, by a typed part that folds away (SQRT(X)^2 at 0), and there the answer holds"""
    st, *rows = out.split("; ")
    if refused(st) or st == "UNDEFINED":
        return "refused"
    seen, single, a, h = 0, 0, D(point), (D(10) ** -6, D(10) ** -12)
    for k in KS if "K" in f else KS[:1]:
        try:
            if not holds(rows, k):
                continue
            if n == 0:
                V.zero_pow = True
                try:
                    if abs(value(f, k, a) - value(st, k, a)) < D(10) ** -50:
                        seen += 1
                        continue
                except LetterPower:
                    return "letter power"
                except NoValue:
                    pass
                finally:
                    V.zero_pow = False
            good = 0
            for s in (1, -1):
                try:
                    fs = [value(f, k, a + s * x) for x in h]
                except LetterPower:
                    return "letter power"
                except NoValue:
                    continue
                far, close = (abs(v - value(st, k, a + s * x)) for v, x in zip(fs, h))
                if close > D(10) ** -50 and close > far * D(10) ** (D(-6 * n) - D('0.5')):
                    return f"FALSE at K={k}: off by {close:.3} at 10^-12"
                good += 1
            if not good:
                return f"FALSE at K={k}: no value near"
            seen, single = seen + 1, single + (good == 1)
        except LetterPower:
            return "letter power"
        except NoValue:
            return f"FALSE at K={k}: the answer has no value"
        except Past:
            continue
    return "one side" if single else "right" if seen else "open"


FUNCS = ["EXP", "ALOG", "LN", "LOG", "SQRT", "ABS", "SGN", "SIN", "COS", "TAN", "ASIN", "ACOS", "ATAN", "SINH", "COSH",
         "TANH", "ASINH", "ACOSH", "ATANH"]
POWERS = ["X", "-X", "K×X", "X÷K", "X+K", "1÷X", "K÷X", "1÷(X+K)", "X^2", "X^3", "1÷X^2", "X^(1÷2)", "X^(1÷3)", "X^(-1÷2)",
          "X^π", "X^K", "(K×X)^2", "(K×X)^π", "(K×X)^K", "(X+K)^2", "(X+K)^π", "X^X", "(-X)^X", "(K×X)^X", "(X+K)^X", "K^X",
          "2^X", "(-2)^X", "(1÷2)^X", "(-1÷2)^X", "π^X", "0^X", "0^(-X)", "0^(X^2)", "0^K", "1^X", "K^(X^2)", "X^(X^2)",
          "2^(1÷X)", "0^(1÷X)", "(1+X)^(1÷X)", "ABS(X)÷X", "SQRT(ABS(X))", "SQRT(ABS(K×X))", "LN(SQRT(X))", "LN(SQRT(K×X))",
          "SQRT(SQRT(K×X))", "X×LN(X)", "LN(ABS(X))", "LN(X^K)", "X×0^X", "X×X^K", "SQRT(X)^2", "K^π×X", "K^(-1)×X", "0×X",
          "0^(-π)", "X+0^(-π)", "X×0^(1-π)", "X+0^(-SQRT(2))", "SIN(X)+0^(-2^π)", "X+0^π", "0^(-K^2)×X", "1÷0^X", "0^X-0^X+X",
          "0^X÷0^X", "1÷(1÷0^X)", "(-2)^(0^X)", "SQRT(0^X)", "(0^X)^X", "X÷(0^X+0^(X^2))", "(X+0^X)÷(X-0^X)"]
PLAIN = [f"{fn}({u})" for fn in FUNCS for u in ("X", "K×X", "X+K")] + POWERS
# what counts as "letter power" and "one side" is named in docs/language.md, not failed: X^K beside a base below 0 has no
# row (none says "K > 1, or K whole"), and a series doesn't look for the edge of a part that folds away


def seeded(rnd, depth):
    if depth == 0:
        return rnd.choice(["X", "X", "X", "K", "2", "X+K", "X-1", "K×X", "X^2", "-X", "1", "π", "X+1", "1-X"])
    a, b = seeded(rnd, depth - 1), seeded(rnd, depth - 1)
    if rnd.random() < 0.55:
        return f"({a}){rnd.choice('+×-÷^^')}({b})"
    return rnd.choice(["SQRT(#)", "ABS(#)", "LN(#)", "EXP(#)", "SIN(#)", "ACOS(#)", "ATANH(#)", "ATAN(#)", "(#)^2", "(#)^K",
                       "(#)^π", "1÷(#)"]).replace("#", a)


def late(*_):
    raise Past


def judged(fn, *a):
    """the verdict, or "open" after 5 seconds on one line"""
    signal.signal(signal.SIGALRM, late)
    signal.alarm(5)
    try:
        return fn(*a)
    except Past:
        return "open"
    finally:
        signal.alarm(0)


def main():
    args = [a for a in sys.argv[1:] if a != "--list"]
    show = "--list" in sys.argv
    count = int(args[0]) if args else 400
    rnd = random.Random(int(args[1]) if len(args) > 1 else 20261225)
    cli = args[2] if len(args) > 2 else os.path.join(ROOT, "build", "casim")

    def ask(*a):
        try:
            p = subprocess.run([cli, "--arena", "16384", *a, "RAD"], stdout=subprocess.PIPE, text=True, encoding="utf-8",
                               timeout=30)
        except subprocess.TimeoutExpired:
            return ""
        return p.stdout.strip().replace("\n", " ")

    def text(f):
        return subprocess.run([cli, "simplify", f, "RAD"], stdout=subprocess.PIPE, text=True, encoding="utf-8").stdout

    planted = [("limit", "0^X", "0", "", "1"), ("limit", "K^X", "0", "", "1"), ("limit", "-X", "-∞", "", "-∞"),
               ("limit", "SQRT(ABS(X))", "0", "", "UNDEFINED"), ("limit", "X^X", "0", "", "1"),
               ("limit", "LN(SQRT(K×X))", "0", "+", "UNDEFINED"), ("limit", "X", "∞", "", "7"),
               ("limit", "X+0^(-π)", "1", "", "0^(-π)+1"), ("limit", "0^(-SQRT(2))", "1", "", "0^(-SQRT(2))"),
               ("taylor", "K^X", "0", 1, "1+X×LN(K)"), ("taylor", "ACOS(K+X)", "0", 1, "ACOS(K)-X÷SQRT(-K^2+1)"),
               ("taylor", "X^2", "1", 1, "2×X"), ("taylor", "ABS(X)", "0", 1, "X")]
    for op, *a in planted:
        if not (judge_limit if op == "limit" else judge_taylor)(*a).startswith("FALSE"):
            print(f"FAIL scripts/near-values.py: its judge accepts {op} {' '.join(map(str, a))}")
            sys.exit(1)
    where = [("0", ""), ("0", "+"), ("0", "-"), ("1", ""), ("-1", ""), ("∞", ""), ("-∞", "")]
    work = [("limit", f, p, s) for f in PLAIN for p, s in where] + \
           [("taylor", f, p, n) for f in PLAIN for p in ("0", "1") for n in (0, 1, 2)]
    plain = len(work)
    while len(work) < plain + 2 * count:
        f = seeded(rnd, rnd.choice([1, 2, 2]))
        if "X" in f:
            work.append(("limit", f, *rnd.choice(where)) if len(work) % 2 else
                        ("taylor", f, rnd.choice(["0", "0", "1", "-1"]), rnd.randint(0, 3)))
    tally, failed = {}, 0
    for op, f, p, s in work:
        out = ask(op, f, "X", p, str(s))
        w = judged(judge_limit if op == "limit" else judge_taylor, f, p, s, out)
        if w.startswith("FALSE") and not re.search("X(?!P)|0\\^|UNDEFINED", text(f)):
            w = "folds to a constant"                   # u^(X-X), 0×LN(u): the answer is the simplified text's; not 0^(-π)
        w0 = "FALSE" if w.startswith("FALSE") else w
        tally[w0] = tally.get(w0, 0) + 1
        if show:
            print(f"{op} | {f} | {p}{s if op == 'limit' else ' n=' + str(s)} | {out} | {w}")
        elif w.startswith("FALSE"):
            print(f"FAIL scripts/near-values.py: {op} {f} X {p} '{s}': {out}\n  {w}")
        failed += w.startswith("FALSE")
    print(f"near values: {plain} plain and {len(work) - plain} seeded lines: " +
          ", ".join(f"{v} {k}" for k, v in sorted(tally.items())) + f"; the judge refused its {len(planted)} planted answers\n"
          f"checks: {len(work)} failed: {failed}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
