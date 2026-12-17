#!/usr/bin/env python3
"""solve's steps judged by value (make check; work/steps-solve.md, oracle 2 to 4). Every solve the golden corpus and
docs/language.md hold, and seeded random polynomials built from known factors, go through `build/casim --tsv steps
solve`, both ways. A step's polynomials are evaluated exactly here (fractions, and a root's a+b·SQRT(r) in Q(SQRT(r))),
by a reader that shares no code with casim; what was typed is evaluated by casim itself (subst at a point), since its
reading of the typed text is the one that counts:
  - each depth-0 line's left side is the typed L-R times one constant, the same at every point;
  - INTEGER COEFFICIENTS' template equals its result, a division template is exact and divides what the line before
    left, a discriminant line's arithmetic is b^2-4ac of its factor and is negative;
  - every root on any line makes its factor and the whole polynomial zero, exactly; a quadratic's template roots are
    its result's;
  - the factors at depth 1 are the last product line's, in the same order, with the same multiplicities; each factor
    line adds one factor; the order is the root 0, the linear factors ascending by root, the quadratics ascending by
    (a, b, c), then a factor left;
  - each side of every line, read back by casim (subst at a point), has this reader's value (abacus #6288, D2);
  - the last step is plain solve's answer byte for byte, k runs 0..count-1, the one-line steps are the two-line
    steps' results, a second run is identical, and a refusal is plain solve's status;
  - CAS 039: an equation solve answers with another letter or π as typed (letters as coefficients, CAS 038) pages as
    BOTH SIDES (or POLYNOMIAL; left out when it is the text as typed), LINEAR at depth 1 and ANSWER, both ways alike:
    BOTH SIDES's left side is the typed L-R at random letter and var values (the typed text read by casim's subst, the
    step by this reader), LINEAR has its equation and solve's value, ANSWER is solve's line, and LINEAR's rows hold
    wherever ANSWER's do and fail at each one-letter row of ANSWER's where var's coefficient is 0.
    scripts/ssteps-values.py [N] [SEED]     (default 300 random equations, seed 20261010)"""
import importlib.util
import math
import os
import random
import re
import subprocess
import sys
from fractions import Fraction as F

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CLI = os.path.join(ROOT, "build", "casim")
spec = importlib.util.spec_from_file_location("stepvalues", os.path.join(ROOT, "scripts", "step-values.py"))
sv = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sv)
POINTS = [F(3, 7), F(-5, 11), F(13, 9), F(17, 5), F(-29, 13)]
ANGLE = {"0": "DEG", "1": "RAD", "2": "GRAD"}
MODEL = {"35": "35", "33": "33", "1": "STU"}


class QR:
    """a + b·SQRT(r), a and b fractions, r a square-free integer > 1 (or b = 0)"""

    def __init__(self, a, b=F(0), r=1):
        self.a, self.b, self.r = F(a), F(b), r if b else 1

    @staticmethod
    def lift(x):
        return x if isinstance(x, QR) else QR(x)

    def _r(self, o):
        if self.r != 1 and o.r != 1 and self.r != o.r:
            raise ValueError("two different square roots")
        return self.r if self.r != 1 else o.r

    def __add__(self, o):
        o = QR.lift(o)
        return QR(self.a + o.a, self.b + o.b, self._r(o))

    def __neg__(self):
        return QR(-self.a, -self.b, self.r)

    def __sub__(self, o):
        return self + -QR.lift(o)

    def __mul__(self, o):
        o = QR.lift(o)
        r = self._r(o)
        return QR(self.a * o.a + self.b * o.b * r, self.a * o.b + self.b * o.a, r)

    def inv(self):
        n = self.a * self.a - self.b * self.b * self.r
        if n == 0:
            raise ZeroDivisionError
        return QR(self.a / n, -self.b / n, self.r)

    def __truediv__(self, o):
        return self * QR.lift(o).inv()

    def __pow__(self, n):
        out, base = QR(1), self if n >= 0 else self.inv()
        for _ in range(abs(n)):
            out = out * base
        return out

    def zero(self):
        return self.a == 0 and self.b == 0

    def __eq__(self, o):
        return (self - QR.lift(o)).zero()

    def float(self):
        return float(self.a) + float(self.b) * math.sqrt(self.r)


def sqrt_of(n):
    """SQRT(n) for a whole n >= 0 as a QR: k·SQRT(m), m square-free"""
    if n < 0:
        raise ValueError("SQRT of a negative")
    k, m, p = 1, n, 2
    while p * p <= m:
        while m % (p * p) == 0:
            m //= p * p
            k *= p
        p += 1
    return QR(k) if m == 1 else QR(0, k, m)


class Reader:
    """a step's text: whole numbers, X, + - × ÷ ^ (whole exponents), parentheses, SQRT(whole); the usual precedence
    (^ above unary minus: -X^2 is -(X^2)), left to right"""

    def __init__(self, text, x):
        self.t, self.i, self.x = text, 0, x

    def peek(self):
        return self.t[self.i] if self.i < len(self.t) else ""

    def eat(self, s):
        if self.t.startswith(s, self.i):
            self.i += len(s)
            return True
        return False

    def read(self):
        v = self.sum()
        if self.i != len(self.t):
            raise ValueError(f"unread: {self.t[self.i:]!r} in {self.t!r}")
        return v

    def sum(self):
        v = self.term()
        while True:
            if self.eat("+"):
                v = v + self.term()
            elif self.eat("-"):
                v = v - self.term()
            else:
                return v

    def term(self):
        v = self.unary()
        while True:
            if self.eat("×"):
                v = v * self.unary()
            elif self.eat("÷"):
                v = v / self.unary()
            else:
                return v

    def unary(self):
        if self.eat("-"):
            return -self.unary()
        return self.power()

    def power(self):
        v = self.atom()
        if self.eat("^"):
            neg = self.eat("-")
            m = re.match(r"\d+", self.t[self.i:])
            if not m:
                raise ValueError(f"an exponent in {self.t!r}")
            self.i += m.end()
            v = v ** (-int(m.group()) if neg else int(m.group()))
        return v

    def atom(self):
        if self.eat("("):
            v = self.sum()
            if not self.eat(")"):
                raise ValueError(f"a parenthesis in {self.t!r}")
            return v
        if self.eat("SQRT("):
            m = re.match(r"-?\d+", self.t[self.i:])
            if not m:
                raise ValueError(f"SQRT in {self.t!r}")
            self.i += m.end()
            if not self.eat(")"):
                raise ValueError(f"SQRT in {self.t!r}")
            return sqrt_of(int(m.group()))
        if self.eat("X"):
            return QR.lift(self.x)
        m = re.match(r"\d+", self.t[self.i:])
        if not m:
            raise ValueError(f"at {self.i} in {self.t!r}")
        self.i += m.end()
        return QR(int(m.group()))


def ev(text, x):
    return Reader(text, x).read()


def top_split(text, sep):
    """text split at sep outside parentheses"""
    out, depth, start, i = [], 0, 0, 0
    while i < len(text):
        c = text[i]
        depth += c == "("
        depth -= c == ")"
        if depth == 0 and text.startswith(sep, i):
            out.append(text[start:i])
            i += len(sep)
            start = i
            continue
        i += 1
    out.append(text[start:])
    return out


def closing(text):
    """the index of the parenthesis closing text's first"""
    depth = 0
    for i, c in enumerate(text):
        depth += (c == "(") - (c == ")")
        if depth == 0:
            return i
    raise ValueError(f"unclosed: {text!r}")


def factors_of(lhs):
    """a product line's left side as [(factor text, exponent)], each factor unparenthesized"""
    out = []
    for f in top_split(lhs, "×"):
        m = re.fullmatch(r"\((.*)\)\^(\d+)", f) or re.fullmatch(r"\((.*)\)()", f) or re.fullmatch(r"(X)\^(\d+)", f) \
            or re.fullmatch(r"(X)()", f)
        if not m:
            return None
        out.append((m.group(1), int(m.group(2) or 1)))
    return out


def coeffs(poly, deg=12):
    """a polynomial text's coefficients, exactly (by evaluation at 0..deg and solving: Lagrange through deg+1 points)"""
    xs = list(range(deg + 1))
    ys = [ev(poly, F(x)).a for x in xs]
    # Newton's divided differences, then expand
    d = ys[:]
    for j in range(1, len(xs)):
        for i in range(len(xs) - 1, j - 1, -1):
            d[i] = (d[i] - d[i - 1]) / (xs[i] - xs[i - j])
    c = [F(0)] * (deg + 1)
    basis = [F(1)]
    for j in range(len(xs)):
        for k, b in enumerate(basis):
            c[k] += d[j] * b
        nb = [F(0)] * (len(basis) + 1)
        for k, b in enumerate(basis):
            nb[k + 1] += b
            nb[k] -= xs[j] * b
        basis = nb
    while len(c) > 1 and c[-1] == 0:
        c.pop()
    return c


def casim_value(text, x, var="X", model="35"):
    """text at var = x, as casim reads it: subst, then the result's value (None when casim refuses)"""
    p = subprocess.run([CLI, "--model", model, "subst", text, var, f"{x.numerator}÷{x.denominator}", "RAD"],
                       stdout=subprocess.PIPE, text=True, encoding="utf-8")
    if p.returncode != 0:
        return None
    return sv.value(p.stdout.strip().replace(var, "X"), 0.0, False)


def typed_values(e, var, model):
    """the typed L-R at POINTS, as casim reads it; None at a point casim refuses"""
    sides = top_split(e, "=")
    out = []
    for x in POINTS:
        vals = [casim_value(s, x, var, model) for s in sides]
        out.append(None if None in vals else vals[0] - (vals[1] if len(vals) > 1 else 0))
    return out


def proportional(vals, ref, exact=False):
    """vals = c·ref for one constant c != 0 at every point both have (ref's zeros skipped); 0 for a typed 0 (EVERY X)"""
    if all(r is not None and r == 0 for r in ref):
        return all(v == 0 for v in vals)
    ratios = [v / r for v, r in zip(vals, ref) if v is not None and r is not None and (r != 0 if exact else abs(r) > 1e-12)]
    if not ratios or ratios[0] == 0:
        return False
    if exact:
        return all(q == ratios[0] for q in ratios)
    return all(abs(q - ratios[0]) <= 1e-9 * abs(ratios[0]) for q in ratios)


def roots_of(text):
    """'X=r; X=s (MULT k)' as [(r text, k)]"""
    out = []
    for part in text.split("; "):
        m = re.fullmatch(r"X=(.+?)(?: \(MULT (\d+)\))?", part)
        if not m:
            return None
        out.append((m.group(1), int(m.group(2) or 1)))
    return out


def power_of(c):
    """k >= 2 when the polynomial with coefficients c (ascending) is some r^k over Q, else 1"""
    n = len(c) - 1
    for k in range(n, 1, -1):
        if n % k:
            continue
        m, lead = n // k, c[-1]
        root = round(float(abs(lead)) ** (1.0 / k)) if lead > 0 else None
        for r0 in ([root - 1, root, root + 1] if root else []):
            if r0 <= 0 or F(r0) ** k != lead:
                continue
            r = [F(0)] * m + [F(r0)]
            for j in range(1, m + 1):              # the coefficient of X^(n-j) fixes r's at X^(m-j)
                q = [F(1)]
                for _ in range(k):
                    q = pmul(q, r)
                r[m - j] = (c[n - j] - q[n - j]) / (k * F(r0) ** (k - 1))
            q = [F(1)]
            for _ in range(k):
                q = pmul(q, r)
            if q == c:
                return k
    return 1


def key(f):
    """the order (#6288, D1): X, then linear by root, then quadratics by (a, b, c); a factor left last"""
    if f == "X":
        return (0,)
    c = coeffs(f)
    if len(c) == 2:
        return (1, -c[0] / c[1])
    if len(c) == 3:
        return (2, c[2], c[1], c[0])
    return (3,)


def judge(rows, e, var, model, plain, tv):
    """why rows (k, depth, line, rule, text) are wrong for e; [] when right"""
    why = []
    if [int(r[0]) for r in rows] != list(range(len(rows))):
        why.append("k is not 0..count-1")
    last = rows[-1]
    if (last[1], last[2], last[3]) != ("0", "R", "ANSWER") or last[4] != plain:
        why.append(f"the last step {last[3]}: {last[4]} is not solve's answer {plain}")
    res = [r for r in rows if r[2] == "R"]          # the one-line steps: no result repeats the one before it
    for a, b in list(zip(rows, rows[1:])) + list(zip(res, res[1:])):
        if a[4] == b[4]:
            why.append(f"step {b[0]} repeats step {a[0]}: {b[4]}")
    if any(r[3] in ("BOTH SIDES", "POLYNOMIAL") and r[4] in (e, e + "=0") for r in rows):
        why.append("the move repeats the text as typed")
    d0 = [r for r in rows if r[1] == "0" and r[2] == "R" and r[3] not in ("ANSWER", "PURE POWER", "BIQUADRATIC")]
    d1 = [r for r in rows if r[1] == "1" and r[2] == "R"]
    prods, prev = [], None
    for r in rows:
        k, depth, line, rule, text = r
        try:
            if rule == "PURE POWER":
                why += pure_power(rows, int(k), text, plain)
            elif rule == "BIQUADRATIC":
                why += biquadratic(rows, int(k), text, plain)
            elif depth == "0" and line == "R" and rule != "ANSWER":
                lhs = text.removesuffix("=0")
                vals = [ev(lhs, x).a for x in POINTS]
                if not proportional([float(v) for v in vals], tv):
                    why.append(f"step {k} {rule}: {text} is not the typed L-R times one constant")
                if prev is not None and not proportional(vals, prev, exact=True):
                    why.append(f"step {k} {rule}: {text} is not the line before times one constant, exactly")
                prev = vals
                fs = factors_of(lhs)
                if rule in ("LINEAR FACTOR", "QUADRATIC FACTOR", "COMMON FACTOR"):
                    prods.append((k, fs))
            elif rule == "INTEGER COEFFICIENTS" and line == "T":
                nxt = rows[int(k) + 1][4].removesuffix("=0")
                if any(ev(text.removesuffix("=0"), x) != ev(nxt, x) for x in POINTS):
                    why.append(f"step {k}: {text} is not its result {nxt}")
                inner = text[1:closing(text)] if text.startswith("(") else None
                before = rows[int(k) - 1] if int(k) > 0 else None
                if inner is None:
                    why.append(f"step {k}: {text} is not (P)×m=0")
                elif before and before[1] == "0" and before[2] == "R":
                    if inner != before[4].removesuffix("=0"):
                        why.append(f"step {k}: {text} does not clear the line before, {before[4]}")
                elif not all(t is None or abs(float(ev(inner, x).a) - t) <= 1e-9 * max(1.0, abs(t)) for x, t in zip(POINTS, tv)):
                    why.append(f"step {k}: {text} does not clear the typed L-R")
                cs = coeffs(nxt)
                g = 0
                for v in cs:
                    g = math.gcd(g, v.numerator) if v.denominator == 1 else -1
                if g != 1 or cs[-1] <= 0:
                    why.append(f"step {int(k) + 1}: {nxt}: not whole coefficients with no common factor, the first positive")
            elif rule in ("LINEAR FACTOR", "QUADRATIC FACTOR") and line == "T":
                left, q = top_split(text, "=")
                a, f = top_split(left, "÷")
                if a == f:
                    why.append(f"step {k}: {text} divides a factor by itself (the line before shows it)")
                dv = factors_of(f)
                nxt = rows[int(k) + 1]
                after = factors_of(nxt[4].removesuffix("=0")) if nxt[2] == "R" else None
                if not dv or len(dv) != 1 or len(coeffs(dv[0][0])) - 1 != (1 if rule == "LINEAR FACTOR" else 2):
                    why.append(f"step {k} {rule}: {text}: its divisor is not one factor of that degree")
                elif nxt[3] != rule or after is None:
                    why.append(f"step {k}: {text}: the next step is not its product, {rule}")
                elif (q == "1" and after[-1] != dv[0]) or (q != "1" and (after[-1] != (factors_of(q) or [(q, 1)])[0] or
                                                                  after[-2] != dv[0])):
                    why.append(f"step {k}: {text}: the next line {nxt[4]} does not add {f} and leave {q}")
                for x in POINTS:
                    fv = ev(f, x)
                    if not fv.zero() and ev(a, x) / fv != ev(q, x):
                        why.append(f"step {k}: {text} is not an exact division")
                        break
                before = rows[int(k) - 1] if int(k) > 0 else None
                had = None
                if before and before[1] == "0" and before[2] == "R" and before[3] != "ANSWER":
                    fl = factors_of(before[4].removesuffix("=0"))
                    had = fl[-1][0] if fl and len(fl) > 1 else before[4].removesuffix("=0")
                    if a.strip("()") != had:
                        why.append(f"step {k}: {text} divides {a}, not what the line before left, {had}")
                elif not proportional([float(ev(a, x).a) for x in POINTS], tv):
                    why.append(f"step {k}: {text} divides {a}, not the typed L-R")
            elif depth == "1":
                fpart, rest = text.split("=0: ", 1) if "=0: " in text else (None, None)
                if fpart is not None and re.fullmatch(r"X(\^\d+)?", fpart):
                    n = int(fpart[2:] or 1)
                    if rest != "X=0" + (f" (MULT {n})" if n > 1 else ""):
                        why.append(f"step {k}: {text}: not the root 0 of {fpart}")
                    continue
                if fpart is None:
                    why.append(f"step {k}: {text} is not 'F=0: ...'")
                    continue
                c = coeffs(fpart)
                if rule == "LEFT":
                    m = re.fullmatch(r"DEGREE (\d+) LEFT", rest)
                    if not m or int(m.group(1)) != len(c) - 1 or len(c) < 4:
                        why.append(f"step {k}: {text}: not its degree, or below 3")
                    base = (factors_of(fpart) or [(fpart, 1)])[0][0]
                    if power_of(coeffs(base)) > 1:
                        why.append(f"step {k}: {text}: what is left is a power, not printed as one")
                elif rule == "QUADRATIC FORMULA" and line == "T" and rest.endswith("<0"):
                    arith, dv = rest.removesuffix("<0").split("=")
                    if len(c) != 3 or ev(arith, F(0)) != QR(int(dv)) or int(dv) >= 0 or \
                            F(int(dv)) != c[1] * c[1] - 4 * c[2] * c[0]:
                        why.append(f"step {k}: {text}: not b^2-4ac of {fpart}, or not negative")
                elif rest == "NO REAL ROOTS":
                    if len(c) != 3 or c[1] * c[1] - 4 * c[2] * c[0] >= 0:
                        why.append(f"step {k}: {text}: it has real roots")
                else:
                    rs = roots_of(rest)
                    if rs is None:
                        why.append(f"step {k}: {text}: roots not read")
                        continue
                    for rt, _ in rs:
                        if not ev(fpart, ev(rt, F(0))).zero():
                            why.append(f"step {k}: {text}: {rt} is not a root of {fpart}")
                    if rule == "QUADRATIC FORMULA" and line == "T":
                        res = roots_of(rows[int(k) + 1][4].split("=0: ", 1)[1]) or []
                        if [ev(r, F(0)).float() for r, _ in rs] != [ev(r, F(0)).float() for r, _ in res]:
                            why.append(f"step {k}: {text}: not the roots its result has")
                    elif len(rs) != (1 if len(c) == 2 else 2 if c[1] ** 2 != 4 * c[2] * c[0] else 1):
                        why.append(f"step {k}: {text}: not every root of {fpart}")
        except (ValueError, ZeroDivisionError, IndexError) as x:
            why.append(f"step {k} {rule}: {text}: not read ({x})")
    # the factors: the last product line's, at depth 1, in the order, each line adding one
    try:
        whole = d0[-1][4].removesuffix("=0") if d0 else None
        product = bool(d0) and d0[-1][3] in ("COMMON FACTOR", "LINEAR FACTOR", "QUADRATIC FACTOR")
        fl = factors_of(whole) if product else []
        listed = []
        for r in d1:
            if r[2] != "R":
                continue
            f, rest = r[4].split("=0: ", 1)
            m = re.fullmatch(r"X(?:\^(\d+))?", f)
            if m:
                listed.append(("X", int(m.group(1) or 1)))
                continue
            if r[3] == "LEFT":                  # a power left prints as (F)^k
                listed.append((factors_of(f) or [(f, 1)])[0])
                continue
            rs = roots_of(rest)
            if rs and len({m for _, m in rs}) != 1:
                why.append(f"step {r[0]}: {r[4]}: its roots differ in multiplicity")
            listed.append((f, rs[0][1] if rs else None))
        if fl and fl[0] == ("X", 1) and (not listed or listed[0][0] != "X"):
            fl = fl[1:]                         # X alone has no line of its own: the product shows its root 0
        if fl:
            if [f for f, _ in fl] != [f for f, _ in listed]:
                why.append(f"the depth-1 factors {[f for f, _ in listed]} are not the product's {[f for f, _ in fl]}")
            for (f, n), (_, m) in zip(fl, listed):
                if m is not None and m != n:
                    why.append(f"{f}: (MULT {m}) at depth 1, ^{n} in the product")
        elif listed:                            # no product line: the factors, multiplied, are the typed L-R
            vals = []
            for x in POINTS:
                v = 1.0
                for f, m in listed:
                    v *= float(ev(f, x).a) ** (m or 1)
                vals.append(v)
            if not proportional(vals, tv):
                why.append(f"the factors {listed} are not the typed L-R")
        keys = [key(f) for f, _ in listed]
        if keys != sorted(keys):
            why.append(f"the factors are not in the order: {[f for f, _ in listed]}")
        # a product line is the factors so far and what is left (its last one): the next keeps the factors so far and
        # adds one, what it left being the last again (or nothing left)
        if prods and prods[0][1] is not None and len(prods[0][1]) - (prods[0][1][0][0] == "X") > 2:
            why.append(f"step {prods[0][0]} takes out more than one factor")
        for (k0, a), (k1, b) in zip(prods, prods[1:]):
            if a is None or b is None or b[:len(a) - 1] != a[:-1] or len(b) - len(a) not in (0, 1):
                why.append(f"step {k1} does not add one factor to step {k0}")
        # every root zeroes the whole polynomial
        full = whole if whole else (listed[0][0] if len(listed) == 1 else None)   # a polynomial all roots zero
        if full:
            for r in d1:
                rest = r[4].split("=0: ", 1)[1] if "=0: " in r[4] else ""
                for rt, _ in (roots_of(rest) or []) if rest.startswith("X=") else []:
                    if not ev(full, ev(rt, F(0))).zero():
                        why.append(f"{rt} is not a root of {full}")
    except (ValueError, ZeroDivisionError, IndexError) as x:
        why.append(f"the factors not read ({x})")
    return why


PURE_SEEN = [0]


def root_value(s):
    """a pure power's printed root (±b, SQRT(b), b^(1÷k), one ÷ between two of them) as a float, by this reader"""
    py = s.replace("SQRT(", "sqrt(").replace("^", "**").replace("÷", "/").replace("×", "*")
    if not re.fullmatch(r"[-0-9sqrt()*/ ]+", py):
        raise ValueError(s)
    return eval(py, {"__builtins__": {}}, {"sqrt": math.sqrt})


def pure_power(rows, k, text, plain):
    """CAS 041 (abacus #16786): PURE POWER is the page just before ANSWER, at depth 0, after a factor left; it reads
    x^n = c, which is the typed L-R's; and its body is NO REAL ROOTS (n even, c < 0: the answer's too), NO OTHER REAL ROOT
    (the answer SOLVED with all the real roots x^n = c has, found on the pages above), or those roots as the answer
    prints them, each a real n-th root of c by value"""
    why = []
    PURE_SEEN[0] += 1
    m = re.fullmatch(r"X\^(\d+)=(-?\d+(?:÷\d+)?): (.+)", text)
    if k != len(rows) - 2 or rows[k][1] != "0" or not any(r[3] == "LEFT" for r in rows[:k]) or not m:
        return [f"step {k} PURE POWER: {text} is not x^n = c just before ANSWER, after a factor left"]
    n, c, body = int(m.group(1)), F(m.group(2).replace("÷", "/")), m.group(3)
    want = 1 if n % 2 else (2 if c > 0 else 0)
    answer_roots = plain.split(": ", 1)[1].split("; ") if ": " in plain else []
    if body == "NO REAL ROOTS":
        if want or plain != "NO REAL ROOTS":
            why.append(f"step {k}: NO REAL ROOTS for X^{n}={c}, answer {plain}")
    elif body == "NO OTHER REAL ROOT":
        if not plain.startswith("SOLVED") or len(answer_roots) != want:
            why.append(f"step {k}: NO OTHER REAL ROOT, answer {plain}")
    else:
        roots = body.split("; ")
        if [r.removeprefix("X=") for r in roots] != [r.removeprefix("X=") for r in answer_roots] or len(roots) != want:
            why.append(f"step {k}: {body} is not the answer's {want} root(s) {plain}")
        for r in roots:
            v = root_value(r.removeprefix("X="))
            if abs(v ** n - float(c)) > 1e-9 * max(1.0, abs(float(c))):
                why.append(f"step {k}: {r} to the {n} is {v ** n}, not {c}")
    return why


BQ_SEEN = [0]


def biquadratic(rows, k, text, plain):
    """CAS 051 (work/051-biquadratics.md §7): BIQUADRATIC is the page just before ANSWER, at depth 0, after the LEFT page
    of the same a×X^4+b×X^2+c; its body is NO REAL ROOTS (b^2-4ac < 0) or X^2's two values, each a root of a×Y^2+b×Y+c
    exactly, the smaller first; and the answer it reaches is not PARTIAL"""
    BQ_SEEN[0] += 1
    m = re.fullmatch(r"(.+)=0: (.+)", text)
    if k != len(rows) - 2 or rows[k][1] != "0" or not m or not any(r[3] == "LEFT" and r[4] == f"{m.group(1)}=0: DEGREE 4 LEFT"
                                                                     for r in rows[:k]):
        return [f"step {k} BIQUADRATIC: {text} is not the factor left, just before ANSWER"]
    p, body = m.group(1), m.group(2)
    v = [ev(p, F(x)).a for x in (0, 1, 2, 3, -1)]
    c, a = v[0], (v[2] - 4 * v[1] + 3 * v[0]) / 12
    b = v[1] - c - a
    if v[3] != 81 * a + 9 * b + c or v[4] != v[1] or a == 0:
        return [f"step {k}: {p} is not a×X^4+b×X^2+c"]
    if plain.startswith("PARTIAL"):
        return [f"step {k}: the page reaches a PARTIAL answer {plain}"]
    if body == "NO REAL ROOTS":
        return [] if b * b - 4 * a * c < 0 else [f"step {k}: NO REAL ROOTS, but X^2 has real values"]
    ys = body.split("; ")
    if len(ys) != 2 or not all(y.startswith("X^2=") for y in ys):
        return [f"step {k}: {body} is not X^2's two values"]
    y = [ev(t.removeprefix("X^2="), F(0)) for t in ys]
    why = [f"step {k}: X^2={t} is not a root of a×Y^2+b×Y+c" for t, q in zip(ys, y)
           if not (q * q * QR(a, 0, 1) + q * QR(b, 0, 1) + QR(c, 0, 1)).zero()]
    if not why and y[0].float() >= y[1].float():
        why.append(f"step {k}: {body} is not ascending")
    return why


def bq_control():
    """biquadratic's control: a right page passes, a wrong value fails"""
    rows = [["0", "1", "R", "LEFT", "X^4-10×X^2+1=0: DEGREE 4 LEFT"],
            ["1", "0", "R", "BIQUADRATIC", "X^4-10×X^2+1=0: X^2=5-2×SQRT(6); X^2=5+2×SQRT(6)"],
            ["2", "0", "R", "ANSWER", "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)"]]
    bad = [r[:4] + [r[4].replace("5+2×", "5+3×")] for r in rows]
    return not biquadratic(rows, 1, rows[1][4], rows[2][4]) and bool(biquadratic(bad, 1, bad[1][4], bad[2][4]))


def pure_control():
    """pure_power's control: a page whose root is not the answer's, or not an n-th root of c, is refused"""
    rows = [["0", "1", "R", "LEFT", "X^3-2=0: DEGREE 3 LEFT"], ["1", "0", "R", "PURE POWER", "X^3=2: X=3^(1÷3)"],
            ["2", "0", "R", "ANSWER", "SOLVED, 2 CPLX: X=3^(1÷3)"]]
    good = [r[:4] + [r[4].replace("3^", "2^")] for r in rows]
    return bool(pure_power(rows, 1, rows[1][4], rows[2][4])) and not pure_power(good, 1, good[1][4], good[2][4])


def run(args):
    p = subprocess.run([CLI] + args, stdout=subprocess.PIPE, text=True, encoding="utf-8")
    return p.returncode, p.stdout


def readback(rows, var, model):
    """each side of every line, read by casim (subst at a point) and by this reader, agree (D2)"""
    why, x = [], F(3, 7)
    for r in rows:
        if r[3] in ("ANSWER", "PURE POWER", "BIQUADRATIC"):   # judged by pure_power and biquadratic, by value
            continue
        sides = []
        for part in re.split(r"=0: |; |=|<0", r[4]):
            part = re.sub(r" \(MULT \d+\)$", "", part).removeprefix("X=").strip()
            if part and part not in ("0", "NO REAL ROOTS") and not part.startswith("DEGREE"):
                sides.append(part)
        for s in sides:
            mine = ev(s, x).float()
            theirs = casim_value(s.replace("X", var), x, var, model)
            if theirs is None or abs(theirs - mine) > 1e-9 * max(1.0, abs(mine)):
                why.append(f"step {r[0]}: {s} reads back in casim as {theirs}, here {mine}")
    return why


LETTER = re.compile(r"(?<![A-Z])[A-Z](?![A-Z(])|π")      # a letter as typed (not in a name), or π: CAS 038's
ROW = re.compile(r"^(.*?)(≠|≥|≤|>|<)(.*)$")


def lv(text, d):
    """casim's text at the letters' values d (this reader's; None where it has none)"""
    try:
        v = eval(sv.py(text), d)
        return None if isinstance(v, complex) or not math.isfinite(float(v)) else float(v)
    except (ValueError, ZeroDivisionError, OverflowError, TypeError, NameError, SyntaxError):
        return None


def holds(rows, d):
    """whether every row holds at d (None where one can't be read)"""
    for r in rows:
        m = ROW.match(r)
        a, b = (lv(m.group(1), d), lv(m.group(3), d)) if m else (None, None)
        if a is None or b is None:
            return None
        if not {"≠": abs(a - b) > 1e-12, "≥": a >= b - 1e-12, "≤": a <= b + 1e-12, ">": a > b + 1e-12,
                "<": a < b - 1e-12}[m.group(2)]:
            return False
    return True


def typed_at(e, var, model, vals):
    """the typed L-R at vals (letter: Fraction), as casim reads it: subst letter by letter"""
    sides = []
    for side in top_split(e, "="):
        t = side
        for L, x in vals.items():
            p = subprocess.run([CLI, "--model", model, "subst", t, L, f"({x.numerator}÷{x.denominator})", "RAD"],
                               stdout=subprocess.PIPE, text=True, encoding="utf-8")
            if p.returncode != 0:
                return None
            t = p.stdout.strip()
        sides.append(lv(t, sv.env(0.0, False)))
    return None if None in sides else sides[0] - (sides[1] if len(sides) > 1 else 0)


def letter_page(e, var, model, rows, pout, rnd):
    """CAS 039: the reasons a letter solve's page fails"""
    why = []
    eq = top_split(e, "=")[1:] != []
    names = sorted(set(LETTER.findall(e)) - {var, "π"})
    want = [("0", "BOTH SIDES" if eq else "POLYNOMIAL")] * (len(rows) == 3) + [("1", "LINEAR"), ("0", "ANSWER")]
    if [(r[1], r[3]) for r in rows] != want or any(r[2] != "R" for r in rows):
        return [f"the page's depths and rules: {[(r[1], r[3]) for r in rows]}"]
    if rows[-1][4] != pout:
        why.append(f"ANSWER {rows[-1][4]!r} is not solve's line {pout!r}")
    m = re.fullmatch(rf"(.+)=0: {var}=([^;]+)((?:; .+)*)", rows[-2][4])
    ans = pout[len(f"SOLVED: {var}="):].split("; ")
    if not m:
        return why + [f"LINEAR {rows[-2][4]!r} is not 'S=0: {var}=x; rows'"]
    S, x, lrows = m.group(1), m.group(2), m.group(3).split("; ")[1:]
    if len(rows) == 3 and rows[0][4] != S + "=0":
        why.append("LINEAR's equation is not BOTH SIDES's")
    if x != ans[0]:
        why.append(f"LINEAR's value {x!r} is not the answer's {ans[0]!r}")
    for _ in range(4):                          # S is the typed L-R
        vals = {L: F(rnd.choice([-7, -3, -2, 2, 3, 5, 7]), rnd.choice([2, 3, 5])) for L in names + [var]}
        d = sv.env(0.0, False)
        d.update({L: float(v) for L, v in vals.items()})
        t, sval = typed_at(e, var, model, vals), lv(S, d)
        if t is not None and sval is not None and abs(t - sval) > 1e-9 * max(1.0, abs(t)):
            why.append(f"BOTH SIDES at {vals}: {sval}, the typed L-R {t}")
    for _ in range(12):                         # LINEAR's rows hold where ANSWER's do
        d = sv.env(0.0, False)
        d.update({L: rnd.choice([-2.5, -0.5, 0.75, 1.5, 3.25, 4.5]) for L in names})
        if holds(ans[1:], d) and holds(lrows, d) is False:
            why.append(f"LINEAR's rows fail where ANSWER's hold: {d and {L: d[L] for L in names}}")
            break
    for r in ans[1:]:                           # and fail where the coefficient of var is 0
        m = re.fullmatch(r"([A-Z])≠(-?\d+(?:÷\d+)?)", r)
        if not m or m.group(1) == var:
            continue
        d = sv.env(0.0, False)
        d.update({L: 1.37 + 0.11 * i for i, L in enumerate(names)})
        d[m.group(1)] = lv(m.group(2), d)
        d[var], s1 = 1.0, None
        s1 = lv(S, d)
        d[var] = 0.0
        s0 = lv(S, d)
        if s1 is not None and s0 is not None and abs(s1 - s0) < 1e-12 and holds(lrows, d):
            why.append(f"LINEAR's rows allow {m.group(1)}={m.group(2)}, where {var}'s coefficient is 0")
    return why


RELATION = re.compile(r"[<>≤≥]")


def operand(t, i):
    """the operand of an operator that starts at t[i]: a sign, then a group, a name's call, a number or a letter"""
    j = i
    while j < len(t) and t[j] in "+-":
        j += 1
    k = j
    while k < len(t) and (t[k].isalnum() or t[k] in ".π"):
        k += 1
    if k < len(t) and t[k] == "(":                     # a group, or a name's call
        depth = 0
        for m in range(k, len(t)):
            depth += {"(": 1, ")": -1}.get(t[m], 0)
            if depth == 0:
                return t[i:m + 1]
    return t[i:k]


def shape057(e, var):
    """CAS 057's shapes, as typed: var in a divisor, in a function's argument, or in an exponent (or under a power
    that isn't a whole number)"""
    v = re.compile(rf"(?<![A-Z]){var}(?![A-Z(])")
    for m in re.finditer(r"÷|\^|(?<![A-Z])(SQRT|ABS|EXP|ALOG|LN|LOG)\(", e):
        if m.group(0) == "÷" and v.search(operand(e, m.end())):
            return True
        if m.group(0) == "^":
            ex = operand(e, m.end())
            if v.search(ex) or re.search(r"[÷.]", ex) or ex.startswith("-"):
                return True
        if m.group(1) and v.search(operand(e, m.start())):
            return True
    return False


def check(e, var, angle, model, counts):
    """e through plain solve and both steps; the reasons it fails"""
    pc, pout = run(["--model", model, "solve", e, var, angle])
    pout = pout.strip()
    why = []
    outs = {}
    letters = pc == 0 and LETTER.search(re.sub(rf"(?<![A-Z]){var}(?![A-Z(])", "", e)) is not None
    deg = 1
    is057 = False                               # CAS 057: aimed at it, or its shape where steps refuses
    if pc == 0 and shape057(e, var):
        is057 = e in EQ057 or run(["--tsv", "--model", model, "steps", "solve", e, var, angle])[0] != 0
    if letters:                                 # CAS 041: a quadratic or a pure power with letters has no page
        sides = top_split(e, "=")
        _, col = run(["--model", model, "collect", f"({sides[0]})-({sides[1]})" if len(sides) > 1 else e, var, angle])
        deg = max([1] + [int(k) for k in re.findall(rf"(?<![A-Z]){var}\^(\d+)", col)])
    for one in (False, True):
        rc, out = run(["--tsv", "--model", model] + (["--one-line"] if one else []) + ["steps", "solve", e, var, angle])
        outs[one] = (rc, out)
        if RELATION.search(e):                  # CAS 050: an inequality has no page (abacus #21255, condition 3)
            counts["relations"] = counts.get("relations", 0) + (not one)
            if rc == 0 or out.strip() != "BAD_ARG":
                why.append(f"steps {'one line' if one else 'two lines'} of an inequality: exit {rc} {out.strip()[-60:]!r}")
        elif is057:
            counts["eq057"] = counts.get("eq057", 0) + (not one)   # CAS 057: its answers have no page this unit
            if rc == 0 or out.strip() != "BAD_ARG":
                why.append(f"steps {'one line' if one else 'two lines'} of a CAS 057 solve: exit {rc} {out.strip()[-60:]!r}")
        elif letters and deg >= 2:
            counts["letters041"] = counts.get("letters041", 0) + (not one)
            if rc == 0 or out.strip() != "BAD_ARG":
                why.append(f"steps {'one line' if one else 'two lines'} of a CAS 041 solve: exit {rc} {out.strip()[-60:]!r}")
        elif letters:
            if rc != 0:
                why.append(f"steps {'one line' if one else 'two lines'} of a letter solve: exit {rc} {out.strip()[-60:]!r}")
            else:
                why += letter_page(e, var, model, [r.split("\t") for r in out.rstrip("\n").split("\n")], pout,
                                   random.Random(e))
        elif (rc == 0) != (pc == 0) or (rc != 0 and out.strip() != pout):
            why.append(f"steps {'one line' if one else 'two lines'}: exit {rc} {out.strip()[-60:]!r}, solve {pc} {pout!r}")
        if run(["--tsv", "--model", model] + (["--one-line"] if one else []) + ["steps", "solve", e, var, angle])[1] != out:
            why.append("a second run differs")
    if RELATION.search(e) or is057:
        return why
    if pc != 0 or why or letters:
        counts["letters"] = counts.get("letters", 0) + letters
        return why
    rows = [r.split("\t") for r in outs[False][1].rstrip("\n").split("\n")]
    ones = [r.split("\t") for r in outs[True][1].rstrip("\n").split("\n")]
    if [r[1:] for r in ones] != [r[1:] for r in rows if r[2] == "R"]:
        why.append("the one-line steps are not the two-line steps' results")
    tv = typed_values(e, var, model)
    if var != "X":
        alone = re.compile(rf"(?<![A-Z]){var}(?![A-Z])")
        rows = [[r[0], r[1], r[2], r[3], alone.sub("X", r[4])] for r in rows]
        pout = alone.sub("X", pout)
    why += judge(rows, e, var, model, pout, tv)
    why += readback(rows, var, model)
    counts["lines"] += len(rows)
    return why


EQ057_AIMED = [("1÷X+1÷(X-1)=2", "X"), ("SQRT(X+3)=X-3", "X"), ("ABS(2×X-1)=5", "X"), ("2^X=8", "X"), ("X^-1=2", "X"),
               ("LN(X)+LN(X-1)=LN(2)", "X"), ("X^(2÷3)=4", "X"), ("T=2×π×SQRT(L÷G)", "L"), ("EXP(X)=-1", "X")]
EQ057 = {e for e, _ in EQ057_AIMED}


# solves the corpus lacks: a step line past 191 bytes, bounded by the caller's cap and not by solve's (D5), and
# quadratics to a power (the hidden set's (MULT 5), abacus #6288), with and without real roots
LONG = ("(X-1)×(X^11+1234567×X^10-1345678×X^9+1456789×X^8-1567891×X^7+1678912×X^6-1789123×X^5+1891234×X^4-1912345×X^3"
        "+1123456×X^2-1234561×X+1345671)")
AIMED = [(LONG, "X", "RAD", "35"), ("X^4-10×X^2+1", "X", "RAD", "35"), ("(X-1)×(X^4-4×X^2+2)", "X", "RAD", "35"),
         ("X^4+X^2+2", "X", "RAD", "35"), ("X^4-2×X^2-1", "X", "RAD", "35"), ("29×X^4-77×X^2+43", "X", "RAD", "35"),
         ("X^8+X^2", "X", "RAD", "35"), ("(X^2-2)^5", "X", "RAD", "35"), ("(X^2+X+1)^3×(X-2)^2", "X", "RAD", "35"),
         ("X^3×(3×X^2-5)^2=0", "X", "RAD", "35"), ("(2×X+1)^4×(X^2-3)^3", "X", "RAD", "35"),
         # a power left (abacus #6311: H01143's shape) and X alone beside other factors
         ("(X^3+6×X^2+6×X+3)^4", "X", "RAD", "35"), ("(X-1)×(X^3+X+1)^2", "X", "RAD", "35"),
         ("X^3×(X^3+2)^2", "X", "RAD", "35"), ("(2×X^3+X+1)^3=1", "X", "RAD", "35"), ("X×(X^2-4)", "X", "RAD", "35"),
         # CAS 039: letter solves' pages (CAS 038's shapes: both sides, a product, a sum coefficient, typed rows)
         ("A×X+B=C×X+D", "X", "RAD", "35"), ("P×V=N×R×T", "T", "RAD", "35"), ("V=I×R", "R", "RAD", "STU"),
         ("(A^2-1)×X=A+1", "X", "RAD", "35"), ("SQRT(A)×X=1", "X", "RAD", "35"), ("X×Y÷Y=3", "X", "RAD", "35"),
         ("(X+A)÷B=C", "X", "RAD", "35"), ("(1÷2)×X+3=B×X+5", "X", "RAD", "35"), ("A×X+B=0", "X", "RAD", "35"),
         ("A×X+B", "X", "DEG", "33"), ("(A-1)×(X+B)=LN(C)", "X", "RAD", "35"), ("X=TAN(A)", "X", "DEG", "35"),
         # CAS 057: the equations solve refused answer, with no page (BAD_ARG), letters or not
         ] + [(e, v, "RAD" if i % 3 else "DEG", ("35", "33", "STU")[i % 3]) for i, (e, v) in enumerate(EQ057_AIMED)]


def known_inputs():
    """(text, var, angle, model) of every solve in the golden corpus, docs/language.md and AIMED"""
    out = set(AIMED)
    for line in open(os.path.join(ROOT, "tests", "golden", "corpus.txt"), encoding="utf-8"):
        f = line.rstrip("\n").split("\t")
        if f[0] == "solve" and "\\" not in f[7]:
            out.add((f[7], chr(65 + int(f[2])), ANGLE[f[3]], MODEL.get(f[1], "35")))
    for m in re.finditer(r'`casim (?:steps )?solve "([^"]+)" ([A-Z]) (RAD|DEG|GRAD)`',
                         open(os.path.join(ROOT, "docs", "language.md"), encoding="utf-8").read()):
        out.add((m.group(1), m.group(2), m.group(3), "35"))
    return sorted(out)


def poly_text(c):
    """coefficients as casim's input: descending, p÷q after the power"""
    out = ""
    for k in range(len(c) - 1, -1, -1):
        v = c[k]
        if v == 0:
            continue
        a = abs(v)
        s = "-" if v < 0 else "+" if out else ""
        body = ("" if a.numerator == 1 and k else str(a.numerator)) + ("×" if a.numerator != 1 and k else "")
        body += ("X" + (f"^{k}" if k > 1 else "")) if k else ""
        body += f"÷{a.denominator}" if a.denominator != 1 else ""
        out += s + body
    return out or "0"


def pmul(a, b):
    out = [F(0)] * (len(a) + len(b) - 1)
    for i, x in enumerate(a):
        for j, y in enumerate(b):
            out[i + j] += x * y
    return out


def random_case(rnd):
    """a polynomial from known factors (linear, quadratic, a cubic left, X^k), multiplicities, a rational content;
    typed as the product, multiplied out, or an equation with terms moved"""
    fs, deg = [], 0
    while deg < rnd.randint(1, 9):
        r = rnd.random()
        if r < 0.5:
            f = [F(rnd.choice([-1, 1]) * rnd.randint(0, 9)), F(rnd.randint(1, 4))]
        elif r < 0.85:
            f = [F(rnd.randint(-9, 9)), F(rnd.randint(-6, 6)), F(rnd.randint(1, 3))]
        elif r < 0.95:
            f = [F(-5), F(-2), F(0), F(1)]               # X^3-2X-5: no rational root, left
        else:
            f = [F(0), F(1)]
        m = rnd.choice([1, 1, 1, 2, 3])
        if deg + m * (len(f) - 1) > 12:
            break
        fs.append((f, m))
        deg += m * (len(f) - 1)
    if not fs:
        fs = [([F(-2), F(1)], 1)]
    k = F(rnd.choice([1, 1, 2, -1, -3]), rnd.choice([1, 1, 2, 3]))
    style = rnd.random()
    if style < 0.4:
        text = ("" if k == 1 else f"({poly_text([k])})×") + "×".join(
            f"({poly_text(f)})" + (f"^{m}" if m > 1 else "") for f, m in fs)
        return text
    p = [k]
    for f, m in fs:
        for _ in range(m):
            p = pmul(p, f)
    if style < 0.7:
        return poly_text(p)
    # an equation: some terms on the right
    left, right = p[:], [F(0)] * len(p)
    for i in range(len(p)):
        if rnd.random() < 0.4:
            right[i], left[i] = -p[i], F(0)
    return poly_text(left) + "=" + poly_text(right)


def planted():
    """the judge refuses wrong steps, each changed from a right run: returns the ones it accepts"""
    e = "X^3-3×X+2"
    rc, out = run(["--tsv", "steps", "solve", e, "X", "RAD"])
    rows = [r.split("\t") for r in out.rstrip("\n").split("\n")]
    plain = run(["solve", e, "X", "RAD"])[1].strip()
    tv = typed_values(e, "X", "35")
    accepted = []
    control = judge(rows, e, "X", "35", plain, tv)
    if control:
        return [], control
    changes = [
        ("a product line times X", lambda t: t.replace("(X+2)×(X^2-2×X+1)=0", "X×(X+2)×(X^2-2×X+1)=0")),
        ("a wrong root", lambda t: t.replace("X+2=0: X=-2", "X+2=0: X=2")),
        ("a multiplicity dropped", lambda t: t.replace("(X-1)^2=0", "(X-1)=0")),
        ("a division not exact", lambda t: t.replace("÷(X+2)=X^2-2×X+1", "÷(X+2)=X^2-2×X+2")),
        ("a divisor and its quotient swapped", lambda t: t.replace("÷(X+2)=X^2-2×X+1", "÷(X^2-2×X+1)=X+2")),
        ("a division short of its multiplicity", lambda t: t.replace("÷(X-1)^2=1", "÷(X-1)=X-1")),
        ("the depth-1 order", lambda t: t),
    ]
    for name, change in changes:
        bad = [r[:4] + [change(r[4])] for r in rows]
        if name == "the depth-1 order":
            i = [j for j, r in enumerate(bad) if r[1] == "1"]
            bad[i[0]], bad[i[1]] = bad[i[1]][:1] + bad[i[0]][1:], bad[i[0]][:1] + bad[i[1]][1:]
        if bad == rows or not judge(bad, e, "X", "35", plain, tv):
            accepted.append(name)
    q = [["0", "1", "T", "QUADRATIC FORMULA", "X^2+X+1=0: 1^2-4×1×1=-5<0"],
         ["1", "1", "R", "QUADRATIC FORMULA", "X^2+X+1=0: NO REAL ROOTS"], ["2", "0", "R", "ANSWER", "NO REAL ROOTS"]]
    if not judge(q, "X^2+X+1", "X", "35", "NO REAL ROOTS", typed_values("X^2+X+1", "X", "35")):
        accepted.append("a wrong discriminant")
    e = "(X^3+X+1)^2"
    p = [["0", "0", "R", "POLYNOMIAL", "X^6+2×X^4+2×X^3+X^2+2×X+1=0"],
         ["1", "1", "R", "LEFT", "X^6+2×X^4+2×X^3+X^2+2×X+1=0: DEGREE 6 LEFT"], ["2", "0", "R", "ANSWER", "PARTIAL, DEGREE 6 LEFT"]]
    if not judge(p, e, "X", "35", "PARTIAL, DEGREE 6 LEFT", typed_values(e, "X", "35")):
        accepted.append("a power left printed expanded")
    return accepted, []


def main():
    rc, out = run(["--tsv", "steps", "solve", LONG, "X", "RAD"])
    if rc != 0 or max(len(r.split("\t")[4].encode()) for r in out.rstrip("\n").split("\n")) <= 191:
        print(f"FAIL scripts/ssteps-values.py: no step line past 191 bytes pages (exit {rc}): the cap is not tested")
        sys.exit(1)
    acc, control = planted()
    if acc:
        print(f"FAIL scripts/ssteps-values.py: its judge accepts: {', '.join(acc)}")
        sys.exit(1)
    if control:                         # the planted faults' own case is wrong: say why, then judge the rest
        print("FAIL scripts/ssteps-values.py: X^3-3×X+2, the planted faults' case\n  " + "\n  ".join(control[:6]))
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    rnd = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 20261010)
    cases = known_inputs() + [(random_case(rnd), "X", "RAD", "35") for _ in range(n)]
    counts = {"lines": 0}
    failed = 0
    for e, var, angle, model in cases:
        why = check(e, var, angle, model, counts)
        if why:
            failed += 1
            print(f"FAIL scripts/ssteps-values.py: {e} ({var}, {angle}, model {model})\n  " + "\n  ".join(why[:6]))
    # the letter judge's own control: a page with BOTH SIDES's sign changed, and one with LINEAR's row taken out
    good = [r.split("\t") for r in run(["--tsv", "steps", "solve", "A×X+B=C", "X", "RAD"])[1].rstrip("\n").split("\n")]
    pa = run(["solve", "A×X+B=C", "X", "RAD"])[1].strip()
    bad1 = [r[:4] + [r[4].replace("+(B-C)", "-(B-C)")] for r in good]
    bad2 = [r[:4] + [r[4].replace("; A≠0", "")] if r[3] == "LINEAR" else r for r in good]
    if letter_page("A×X+B=C", "X", "35", good, pa, random.Random(1)) or \
            not letter_page("A×X+B=C", "X", "35", bad1, pa, random.Random(1)) or \
            not letter_page("A×X+B=C", "X", "35", bad2, pa, random.Random(1)):
        failed += 1
        print("FAIL scripts/ssteps-values.py: the letter judge's control (a right page passes, two wrong ones fail)")
    if not counts.get("relations"):
        failed += 1
        print("FAIL scripts/ssteps-values.py: no inequality among the inputs, so CAS 050's BAD_ARG is checked on none")
    if not counts.get("eq057"):
        failed += 1
        print("FAIL scripts/ssteps-values.py: no CAS 057 solve among the inputs, so its BAD_ARG is checked on none")
    if not counts.get("letters"):
        failed += 1
        print("FAIL scripts/ssteps-values.py: no letter solve among the inputs, so CAS 038's BAD_ARG is checked on none")
    bq = BQ_SEEN[0]
    if not bq_control():
        failed += 1
        print("FAIL scripts/ssteps-values.py: the BIQUADRATIC judge's control (a right page passes, a wrong value fails)")
    if not bq:
        failed += 1
        print("FAIL scripts/ssteps-values.py: no BIQUADRATIC page among the inputs (CAS 051)")
    seen = PURE_SEEN[0]
    if not pure_control():
        failed += 1
        print("FAIL scripts/ssteps-values.py: the PURE POWER judge's control (a right page passes, a wrong root fails)")
    PURE_SEEN[0] = seen
    if not seen:
        failed += 1
        print("FAIL scripts/ssteps-values.py: no PURE POWER page among the inputs (CAS 041)")
    print(f"solve steps: {len(cases)} equations ({len(cases) - n} from the corpus, the docs and aimed ones), {counts['lines']} "
          f"steps judged exactly and read back by casim (one line past 191 bytes), {PURE_SEEN[0]} PURE POWER pages, {bq} BIQUADRATIC pages, {counts.get('letters', 0)} letter solves' "
          f"pages judged by value both ways, {counts.get('relations', 0)} inequalities BAD_ARG, {counts.get('eq057', 0)} CAS 057 solves BAD_ARG; the judge refused its nine planted faults and the letter judge its two\n"
          f"checks: {len(cases)} failed: {failed}")
    sys.exit(1 if failed or control else 0)


if __name__ == "__main__":
    main()
