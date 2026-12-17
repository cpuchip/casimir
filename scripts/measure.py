#!/usr/bin/env python3
"""What a derivative costs, through the host CLI (build/casim): the smallest arena each case needs
(--min-arena; a node is 24 bytes on the host and on the ESP32-S3, so the figure holds on the chip),
and the derivative's length against the equation's, in characters as the calculator shows them.

The cases: unit CAS 001's visible examples, and equations of about 100 characters (the unit's
budget case) shaped to make the derivative large: long products, quotients, powers and nests of
functions in DEG, where every level carries the angle factor.
"""
import os
import shlex
import statistics
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CLI = os.path.join(ROOT, "build", "casim")


# CAS 002b: probes past the depth guard, one for each kind of recursion (longer than 192 bytes: the guard
# must bound any input the API takes). Each must return TOO_LONG or OK, never more than 12 KB of stack.
PROBES = {
    "probe X^( nest": ("X^(" * 150 + "X" + ")" * 150, "RAD"),
    "probe SIN nest": ("SIN(" * 150 + "X" + ")" * 150, "DEG"),
    "probe SQ nest": ("SQ(" * 150 + "X" + ")" * 150, "RAD"),
    "probe X+Y×( nest": ("X+Y×(" * 150 + "X" + ")" * 150, "RAD"),
    "probe X^X^ chain 400": ("^".join(["X"] * 400), "RAD"),
    "probe deep compare": ("SIN(" * 100 + "X" + ")" * 100 + "+" + "SIN(" * 100 + "Y" + ")" * 100, "RAD"),
    "probe -(X+( nest": ("-(X+" * 150 + "X" + ")" * 150, "RAD"),
    "probe SQRT(1+ nest": ("SQRT(1+" * 150 + "X" + ")" * 150, "RAD"),
    "probe 1÷(1+1÷( nest": ("1÷(1+" * 150 + "X" + ")" * 150, "RAD"),
}


# The sweep: each nested shape at depths around the guard, so some case of every kind reaches it exactly
# where its walk is deepest (a probe far past the guard stops early, in the canonical form, and would not
# show the derivative's deeper recursion).
SWEEP = {}
for _n in range(36, 58, 2):
    SWEEP[f"sweep X^( {_n}"] = ("X^(" * _n + "X" + ")" * _n, "RAD")
    SWEEP[f"sweep SIN {_n}"] = ("SIN(" * _n + "X" + ")" * _n, "DEG")
    SWEEP[f"sweep X+Y×( {_n}"] = ("X+Y×(" * _n + "X" + ")" * _n, "RAD")
    SWEEP[f"sweep 1÷(1+ {_n}"] = ("1÷(1+" * _n + "X" + ")" * _n, "RAD")
    SWEEP[f"sweep SQRT(1+ {_n}"] = ("SQRT(1+" * _n + "X" + ")" * _n, "RAD")
    SWEEP[f"sweep -(X+ {_n}"] = ("-(X+" * _n + "X" + ")" * _n, "RAD")


def chain(op, n):
    return op.join(["X"] * n)


def nest(f, n, inner="X"):
    return f + "(" if n == 0 else f"{f}(" * n + inner + ")" * n


def to_len(make, limit=100):
    """The largest n whose make(n) has at most limit characters."""
    n = 1
    while len(make(n + 1)) <= limit:
        n += 1
    return make(n)


def to_bytes(make, limit=191):
    """The largest n whose make(n) fits the core's equation slot: AB_EQN_LEN, 192 bytes with the NUL."""
    n = 1
    while len(make(n + 1).encode()) <= limit:
        n += 1
    return make(n)


# CAS 001's budget case: about 100 characters, shaped to make the derivative large.
SHAPES = {
    "product X×X×…": (to_len(lambda n: chain("×", n)), "RAD"),
    "quotient X÷X÷…": (to_len(lambda n: chain("÷", n)), "RAD"),
    "power X^X^…": (to_len(lambda n: chain("^", n)), "RAD"),
    "SIN nest, DEG": (to_len(lambda n: "SIN(" * n + "X" + ")" * n), "DEG"),
    "ASIN nest, DEG": (to_len(lambda n: "ASIN(" * n + "X" + ")" * n), "DEG"),
    "TAN nest, GRAD": (to_len(lambda n: "TAN(" * n + "X" + ")" * n), "GRAD"),
    "SQRT(X)÷… quotients": (to_len(lambda n: "÷".join(["SQRT(X)"] * n)), "RAD"),
    "(X+1)÷(X-1)×…": (to_len(lambda n: "×".join(["(X+1)÷(X-1)"] * n)), "RAD"),
    "X×SIN(X)÷COS(X)^X…": (to_len(lambda n: "+".join(["X×SIN(X)÷COS(X)^X"] * n)), "DEG"),
    "equation, mixed": (to_len(lambda n: "+".join(["SQ(ASIN(X)-SIN(Y))÷(0.25+SQRT(X))"] * n) + "=X^X"), "DEG"),
}

# CAS 002's budget case: a full equation slot, 191 bytes, at the nesting and chain shapes that cost
# stack and arena the most (measured for CAS 001's parser: 24.6 KB for the parentheses, 30.7 KB for the
# minus signs), and realistic mixed ones.
SHAPES192 = {
    "192 parens": (to_bytes(lambda n: "(" * n + "X" + ")" * n), "RAD"),
    "192 minus": (to_bytes(lambda n: "-" * n + "X"), "RAD"),
    "192 -( nest": (to_bytes(lambda n: "-(" * n + "X" + ")" * n), "RAD"),
    "192 SQ nest": (to_bytes(lambda n: "SQ(" * n + "X" + ")" * n), "RAD"),
    "192 SIN nest, DEG": (to_bytes(lambda n: "SIN(" * n + "X" + ")" * n), "DEG"),
    "192 X^(X^( nest": (to_bytes(lambda n: "X^(" * n + "X" + ")" * n), "RAD"),
    "192 X^X^… chain": (to_bytes(lambda n: chain("^", n)), "RAD"),
    "192 X×Y×… product": (to_bytes(lambda n: "×".join("XY"[i % 2] for i in range(n))), "RAD"),
    "192 X÷Y÷… quotient": (to_bytes(lambda n: "÷".join("XY"[i % 2] for i in range(n))), "RAD"),
    "192 X+Y-… sum": (to_bytes(lambda n: "".join(("+" if i % 2 else "-") + "XY"[i % 3 % 2] for i in range(n))[1:]), "RAD"),
    "192 (X+1)÷(X-1)×…": (to_bytes(lambda n: "×".join(["(X+1)÷(X-1)"] * n)), "RAD"),
    "192 mixed, DEG": (to_bytes(lambda n: "+".join(["SQ(ASIN(X)-SIN(Y))÷(0.25+SQRT(X))"] * n) + "=X"), "DEG"),
    "192 pairs S0005+…": (to_bytes(lambda n: "+".join(["(Y)-((((Y)^3)×((Y)+(X)+(X)))×(SQRT((1)-(X))))"] * n)), "RAD"),
}


def cli_args(expr, var, angle, op, repl=None, model="35"):
    """The CLI's arguments for one case (model: the text's stamp, CAS 004; the replacement's too)."""
    m = ["--model", model, "--repl-model", model]
    if angle.endswith("+C"):                            # CAS 043: the complex bit, as --complex
        m, angle = m + ["--complex"], angle[:-2]
    if op in ("derive", "collect", "solve", "integrate", "factor", "cancel", "partfrac"):
        return m + [op, expr, var, angle]
    if op in ("subst", "pdiv", "pgcd"):
        return m + [op, expr, var, repl, angle]
    if op in ("defint", "taylor", "limit", "sum"):     # CAS 009, 018: repl holds "lo|hi"; 014: "point|n"; 015: "point|side"
        return m + [op, expr, var] + repl.split("|", 1) + [angle]
    return m + [op, expr, angle]


# CAS 003: 191-byte and short-but-heavy inputs for expand, collect and subst (the unit's budgets are for a
# 192-byte input; a short power can cost more than a long text).
def _upto(make, limit=191):
    n = 1
    while len(make(n + 1).encode()) <= limit:
        n += 1
    return make(n)


SHAPES003 = [
    ("e (X+1)^20", "(X+1)^20", "X", "RAD", "expand", None),
    ("e (X+Y)^10", "(X+Y)^10", "X", "RAD", "expand", None),
    ("e (X+Y+Z+1)^3", "(X+Y+Z+1)^3", "X", "RAD", "expand", None),
    ("e 191 binomials", _upto(lambda n: "×".join(f"(X+{i % 9 + 1})" for i in range(n))), "X", "RAD", "expand", None),
    ("e 191 sum of products", _upto(lambda n: "+".join(f"(X+{i % 9 + 1})×(Y-{i % 7 + 1})" for i in range(n))), "X",
     "RAD", "expand", None),
    ("e 191 SIN of squares", _upto(lambda n: "+".join(f"SIN((X+{i % 9 + 1})^2)" for i in range(n))), "X", "RAD",
     "expand", None),
    ("e 191 quotients", _upto(lambda n: "+".join(f"X÷((X+{i % 9 + 1})×(X-{i % 7 + 1}))" for i in range(n))), "X",
     "RAD", "expand", None),
    ("c (X+SIN(Y))^8", "(X+SIN(Y))^8", "X", "RAD", "collect", None),
    ("c 191 products", _upto(lambda n: "+".join(f"(X+Y+{i % 9 + 1})×(X-{i % 7 + 1})" for i in range(n))), "X",
     "RAD", "collect", None),
    ("c 191 with a remainder", _upto(lambda n: "+".join(f"(X+{i % 9 + 1})^2+SIN(X×{i % 5 + 1})" for i in range(n))),
     "X", "RAD", "collect", None),
    ("u 191 powers", _upto(lambda n: "+".join(f"X^{i % 6 + 1}×{i % 9 + 1}" for i in range(n))), "X", "RAD", "subst",
     "Y+1"),
    ("u 191 nested", _upto(lambda n: "SIN(" * n + "X" + ")" * n), "X", "RAD", "subst", "X^2+Y"),
]


# CAS 003 review: expand's and collect's walks at depth, swept across the guard (each nest wraps a square
# of a sum, so the deepest level still has an expansion to do).
for _n in range(36, 58, 4):
    SHAPES003.append((f"e sweep IP( {_n}", "IP(" * _n + "(X+1)^2" + ")" * _n, "X", "RAD", "expand", None))
    SHAPES003.append((f"e sweep X×(Y+ {_n}", "X×(Y+" * _n + "(X+1)^2" + ")" * _n, "X", "RAD", "expand", None))
    SHAPES003.append((f"c sweep X×(Y+ {_n}", "X×(Y+" * _n + "(X+1)^2" + ")" * _n, "X", "RAD", "collect", None))
    SHAPES003.append((f"e sweep SIN( {_n}", "SIN(" * _n + "(X+1)^2" + ")" * _n, "X", "RAD", "expand", None))


def run(expr, var, angle, op="derive", repl=None, model="35"):
    args = cli_args(expr, var, angle, op, repl, model)
    p = subprocess.run([CLI, "--arena", "65536", "--min-arena"] + args,
                       stdout=subprocess.PIPE, text=True)
    lines = p.stdout.splitlines()
    if p.returncode != 0:
        return None, None, lines[0] if lines else "?"
    return int(lines[1].split()[1]), lines[0], None


def all_cases():
    """(name, expression, variable, angle, op) for every case the measurements and the bench use."""
    rows = []
    with open(os.path.join(ROOT, "work", "001-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            parts = [p.strip() for p in line.split(" | ")]
            rows.append((parts[0], parts[1], parts[2], parts[3], "derive"))
    for name, (expr, angle) in SHAPES.items():
        rows.append((name, expr, "X", angle, "derive"))
    with open(os.path.join(ROOT, "work", "002-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            parts = [p.strip() for p in line.split(" | ")]
            rows.append((parts[0], parts[1], "X", parts[3], "simplify"))
    for name, (expr, angle) in list(SHAPES192.items()) + list(PROBES.items()) + list(SWEEP.items()):
        rows.append((name + " S", expr, "X", angle, "simplify"))
        rows.append((name + " D", expr, "X", angle, "derive"))
    rows = [r + (None,) for r in rows]
    with open(os.path.join(ROOT, "work", "003-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            if p[1] == "expand":
                rows.append((p[0], p[2], "X", p[4], "expand", None))
            elif p[1] == "collect":
                rows.append((p[0], p[2], p[3], p[4], "collect", None))
            elif p[1] == "subst":
                rows.append((p[0], p[2], p[3], p[5], "subst", p[4]))
    # CAS 005: solve, its visible examples and the prototype's slow shapes (high multiplicities, a divisor-rich
    # leading coefficient, twelve quadratic roots)
    with open(os.path.join(ROOT, "work", "005-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], p[3], "RAD", "solve", None, p[4]))
    for name, expr in [("v (X^2+X+6)^6", "(X^2+X+6)^6"), ("v (X-1)^12", "(X-1)^12"),
                       ("v (2X-3)^4(X^2-2)^4", "(2×X-3)^4×(X^2-2)^4"),
                       ("v divisor-rich lead", "8648640×X^12+X^11+X+8648640"),
                       ("v X^12-1", "X^12-1"), ("v X^12-2", "X^12-2"), ("v X^4-10X^2+1", "X^4-10×X^2+1"),
                       ("v (X-1)..(X-9)", "(X-1)×(X-2)×(X-3)×(X-4)×(X-5)×(X-6)×(X-7)×(X-8)×(X-9)"),
                       ("v (2X^2+X+3)^6", "(2×X^2+X+3)^6")]:
        rows.append((name, expr, "X", "RAD", "solve", None, "35"))
    # CAS 006: integrate, its visible examples and the heaviest forms
    with open(os.path.join(ROOT, "work", "006-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], p[3], p[4], "integrate", None, p[5]))
    for name, expr, angle in [("i poly deg 11", "+".join(f"{k + 1}×X^{k}" for k in range(12)), "RAD"),
                              ("i (X+1)^5×(X-1)^6", "(X+1)^5×(X-1)^6", "RAD"),
                              ("i seven forms DEG", "SIN(2×X)+COS(3×X+1)+TAN(X÷2)+EXP(X)+ALOG(2×X)+SINH(X)+1÷(2×X+1)", "DEG"),
                              ("i (2X+1)^(5÷3)", "(2×X+1)^(5÷3)", "RAD")]:
        rows.append((name, expr, "X", angle, "integrate", None, "35"))
    # CAS 007: factor, its visible examples and the heaviest forms (the exhaustive monic degree 12, a
    # twelve-real-root input that spends the whole budget, repeated factors of every degree)
    with open(os.path.join(ROOT, "work", "007-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], p[3], "RAD", "factor", None, p[4]))
    for name, expr in [("f prod(X-i)-1, i=-5..6", "×".join(f"(X{-i:+d})" if i else "X" for i in range(-5, 7)) + "-1"),
                       ("f budget spent", "129600×X^12-440640×X^11-696096×X^10+3529728×X^9-155628×X^8-9280476×X^7"
                        "+5112900×X^6+9705420×X^5-7759512×X^4-3970224×X^3+3990816×X^2+456192×X-622083"),
                       ("f window decides", "1152000×X^12+960000×X^11-3160320×X^10-2505600×X^9+3068160×X^8+2248320×X^7"
                        "-1278720×X^6-827520×X^5+234240×X^4+132480×X^3-15360×X^2-7680×X-2"),
                       ("f divisor-rich lead", "8648640×X^12+873×X^10-747×X^4+2"),
                       ("f X^12-1", "X^12-1"), ("f (X-1)^12", "(X-1)^12"), ("f (X^3-2)^4", "(X^3-2)^4"),
                       ("f (X^2+X+6)^6", "(X^2+X+6)^6"), ("f (X^6+X+1)^2", "(X^6+X+1)^2"),
                       ("f 12 linear", "×".join(f"(X{-i:+d})" if i else "X" for i in range(-5, 7)))]:
        rows.append((name, expr, "X", "RAD", "factor", None, "35"))
    # CAS 008: exact values, its visible examples and a mixed constant expression in each mode
    with open(os.path.join(ROOT, "work", "008-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], "X", p[3], "simplify", None, p[4]))
    for angle, expr in [("RAD", "SIN(π÷4)×COS(π÷3)+TAN(π÷3)^2+SQRT(0.25)-8^(1÷3)+ATAN(1)"),
                        ("DEG", "SIN(30)+COS(225)×TAN(60)+ASIN(-0.5)+EXP(3×LN(2))"),
                        ("GRAD", "COS(50)^2+SIN(100÷3)+ACOS(-1)+4^(3÷2)")]:
        rows.append((f"x mixed {angle}", expr, "X", angle, "simplify", None, "35"))
    # CAS 009: definite integrals, its visible examples and the heaviest forms (a 12-term polynomial, a long chain
    # of forms with π bounds, TAN near its poles in each mode)
    with open(os.path.join(ROOT, "work", "009-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], "X", p[5], "defint", p[3] + "|" + p[4], p[6]))
    for name, expr, lo, hi, angle in [
            ("n poly deg 11", "+".join(f"{k + 1}×X^{k}" for k in range(12)), "-1", "2", "RAD"),
            ("n seven forms", "SIN(2×X)+COS(3×X+1)+EXP(X)+1÷(2×X+1)+SQRT(X+1)+TAN(X÷2)+X^3", "0", "π÷3", "RAD"),
            ("n TAN DEG", "TAN(X)", "-89", "89", "DEG"), ("n TAN GRAD", "TAN(X)", "101", "299", "GRAD"),
            ("n (2X+1)^(5÷3)", "(2×X+1)^(5÷3)", "0", "13÷2", "RAD")]:
        rows.append((name, expr, "X", angle, "defint", lo + "|" + hi, "35"))
    # CAS 010: polynomial division, GCD and cancelling, the visible examples and the heaviest forms
    with open(os.path.join(ROOT, "work", "010-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], "X", "RAD", p[1], None if p[3] == "-" else p[3], p[4]))
    for name, op, f_, g_ in [
            ("q deg 12 by 1", "pdiv", "+".join(f"{k + 1}×X^{k}" for k in range(13)), "3×X-2"),
            ("q deg 12 by 6", "pdiv", "+".join(f"{(k % 5) + 1}×X^{k}" for k in range(13)), "X^6+2×X^3-X+5"),
            ("g deg 12 common 6", "pgcd", "(X^6+X+1)×(X^6-2×X^2+3)", "(X^6+X+1)×(2×X^6+X^5-7)"),
            ("g coprime deg 12", "pgcd", "X^12+X+1", "X^12-X^7+3"),
            ("k deg 12 over deg 12", "cancel", "(X^12-1)÷(X^12+X^6-X^4-X^2+1)", None),
            ("k (X-1)..(X-6)", "cancel", "(X-1)×(X-2)×(X-3)×(X-4)×(X-5)×(X-6)÷((X-1)×(X-3)×(X-5)×(X+7))", None)]:
        rows.append((name, f_, "X", "RAD", op, g_, "35"))
    # CAS 012: partial fractions, the visible examples, the heaviest forms, and n÷d nested across the guard in each side
    # (the reading's frame is the one a deep input carries; the arithmetic runs after the parse returns, rule 11)
    with open(os.path.join(ROOT, "work", "012-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], "X", "RAD", "partfrac", None, p[4]))
    for name, expr in [
            ("r 12 linear", "1÷(" + "×".join(f"(X{-i:+d})" if i else "X" for i in range(-5, 7)) + ")"),
            ("r 10 linear", "1÷((X^2-1)×(X^2-4)×(X^2-9)×(X^2-16)×(X^2-25))"),
            ("r (X^3-2)^4", "(X^11+1)÷(X^3-2)^4"),
            ("r (X^2+X+1)^6", "(X^5-3)÷(X^2+X+1)^6"),
            ("r mixed deg 12", "(X^12+1)÷((X-1)^3×(X^2+X+1)^2×(X+2)×(X^2+3))"),
            ("r cancel deg 12", "(X^6-1)×(X+5)÷((X^6-1)×(X-2)^3×(X^2+2)×(X+1))"),
            ("r non-monic powers", "(X^4+1)÷((3×X+7)^3×(5×X-11)^3)")]:
        rows.append((name, expr, "X", "RAD", "partfrac", None, "35"))
    # CAS 014: Taylor polynomials, the visible examples and the heaviest forms (the derivatives' swell grows with the
    # order: TAN, ASIN and LN(COS(X)) to 12, a nested composition to the arena's edge, a point with SQRT in it)
    with open(os.path.join(ROOT, "work", "014-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], p[3], p[6], "taylor", p[4] + "|" + p[5], p[7]))
    for name, expr, point, n in [
            ("t TAN to 12", "TAN(X)", "0", "12"), ("t ASIN to 12", "ASIN(X)", "0", "12"),
            ("t LN(COS(X)) to 12", "LN(COS(X))", "0", "12"), ("t EXP(SIN(X)) to 7", "EXP(SIN(X))", "0", "7"),
            ("t 1÷(1+X^2) to 12", "1÷(1+X^2)", "0", "12"), ("t COS at π÷3 to 8", "COS(X)", "π÷3", "8"),
            ("t SQRT(X) at SQRT(2)", "SQRT(X)", "SQRT(2)", "3")]:
        rows.append((name, expr, "X", "RAD", "taylor", point + "|" + n, "35"))
    # the value check's walk down the typed tree, with canon below it, at the depth guard's edge (CAS 014's review)
    for name, pre, mid, post, deep in [("t SIN nest", "SIN(", "X", ")", 43), ("t 1÷(2+ nest", "1÷(2+", "X", ")", 21),
                                       ("t LN(2+ nest", "LN(2+", "X", ")", 21), ("t SQRT(1+ nest", "SQRT(1+", "X", ")", 21)]:
        rows.append((f"{name} {deep}", pre * deep + mid + post * deep, "X", "RAD", "taylor", "0|0", "35"))
    # CAS 015: limits, the visible examples and the heaviest walks (L'Hôpital to the step cap, a quotient whose
    # derivatives swell, the rewrites at ∞, a two-sided pole that walks both sides)
    with open(os.path.join(ROOT, "work", "015-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], p[3], p[6], "limit", p[4] + "|" + ("" if p[5] == "both" else p[5]), p[7]))
    for name, expr, point, side in [
            ("l X^12÷EXP(X) at ∞", "X^12÷EXP(X)", "∞", ""), ("l X^13÷EXP(X) at ∞", "X^13÷EXP(X)", "∞", ""),
            ("l (TAN(X)-SIN(X))÷X^3", "(TAN(X)-SIN(X))÷X^3", "0", ""),
            ("l SIN(X)-X+X^3÷6 ÷X^5", "(SIN(X)-X+X^3÷6)÷X^5", "0", ""),
            ("l (1-COS(X))^2÷X^4", "(1-COS(X))^2÷X^4", "0", ""),
            ("l EXP(SIN(X))-1-X ÷X^2", "(EXP(SIN(X))-1-X)÷X^2", "0", ""),
            ("l (1+2÷X)^(3×X)", "(1+2÷X)^(3×X)", "∞", ""), ("l SQRT(X^2+5×X)-X", "SQRT(X^2+5×X)-X", "∞", ""),
            ("l 1÷SIN(X)^3 both", "1÷SIN(X)^3", "0", ""), ("l X^X at 0+", "X^X", "0", "+")]:
        rows.append((name, expr, "X", "RAD", "limit", point + "|" + side, "35"))
    # CAS 021: the series route, where the derivatives and the walk refuse: the unit's debt list, the two sides, ±∞, a
    # π-power row that stays NO_ROOM (TAN in DEG), and the series' deepest walks (SQRT(1+ nested 20 reaches 43 levels with
    # the bound's 8 under it)
    for name, expr, angle, op, repl in [
            ("ser EXP(SIN(X)) to 12", "EXP(SIN(X))", "RAD", "taylor", "0|12"),
            ("ser SIN(COS(X)) to 10", "SIN(COS(X))", "RAD", "taylor", "0|10"),
            ("ser TAN(X) to 11 DEG", "TAN(X)", "DEG", "taylor", "0|11"),
            ("ser SQRT(1+X)÷(2+X^2) to 11", "(SQRT(1+X))÷(2+X^2)", "RAD", "taylor", "0|11"),
            ("ser LN(1+X)×TAN(X) to 9", "(LN(1+X))×(TAN(X))", "RAD", "taylor", "0|9"),
            ("ser EXP(K×X)÷(2+X^2) DEG", "(EXP(K×X))÷(2+X^2)", "DEG", "taylor", "0|7"),
            ("ser ABS(X)^3 to 2", "ABS(X)^3", "RAD", "taylor", "0|2"),
            ("ser ABS(ATAN(X))^2 to 2", "ABS(ATAN(X))^2", "RAD", "taylor", "0|2"),
            ("ser SQRT(X^2) to 1", "SQRT(X^2)", "RAD", "taylor", "0|1"),
            ("ser K×ABS(X) to 1", "K×ABS(X)", "RAD", "taylor", "0|1"),
            ("ser ASIN(COS(X)) to 2", "ASIN(COS(X))", "RAD", "taylor", "0|2"),
            ("ser SIN nest 40 to 3", "SIN(" * 40 + "X" + ")" * 40, "RAD", "taylor", "0|3"),
            ("ser ATAN nest 30 to 3", "ATAN(" * 30 + "X" + ")" * 30, "RAD", "taylor", "0|3"),
            ("ser LN(1+ nest 20 to 2", "LN(1+" * 20 + "X" + ")" * 20, "RAD", "taylor", "0|2"),
            ("ser SQRT(1+ nest 20 to 2", "SQRT(1+" * 20 + "X" + ")" * 20, "RAD", "taylor", "0|2"),
            ("ser 1÷X^2-1÷SIN(X)^2", "1÷X^2-1÷SIN(X)^2", "RAD", "limit", "0|"),
            ("ser TAN(X)-1÷COS(X) π÷2-", "TAN(X)-1÷COS(X)", "RAD", "limit", "π÷2|-"),
            ("ser (1÷X-SIN(1÷X))×X -∞", "((1÷X)-SIN((1÷X)))×(X)", "DEG", "limit", "-∞|"),
            ("ser SIN(K×(1÷X))×(2×X+1)", "SIN(K×(1÷X))×(2×X+1)", "RAD", "limit", "-∞|")]:
        rows.append((name, expr, "X", angle, op, repl, "35"))
    # CAS 022: signs decided by value. The deepest constants the bound sizes (21-deep nests at 0: taylor_hole's 8 levels
    # refuse them; a deep constant under limit's walk), and the census rows (work/022-signs.md)
    Z, Z1 = "(10^25×SIN(1)^2+10^25×COS(1)^2-10^25)", "(SIN(1)^2+COS(1)^2-1)"
    for name, expr, angle, op, repl in [
            ("sign LN(2+ nest 21 to 0", "LN(2+" * 21 + "X" + ")" * 21, "RAD", "taylor", "0|0"),
            ("sign SQRT(1+ nest 21 to 0", "SQRT(1+" * 21 + "X" + ")" * 21, "RAD", "taylor", "0|0"),
            ("sign LN(2+ nest 21 to 2", "LN(2+" * 21 + "X" + ")" * 21, "RAD", "taylor", "0|2"),
            ("sign (LN(2+ nest 21+X)÷X", "(" + "LN(2+" * 21 + "1" + ")" * 21 + "+X)÷X", "RAD", "limit", "0|+"),
            ("sign (Z+X)÷X", "(" + Z + "+X)÷X", "RAD", "limit", "0|"),
            ("sign (Z+X^2)÷X^2 0+", "(" + Z + "+X^2)÷X^2", "RAD", "limit", "0|+"),
            ("sign Z×ABS(X)÷X", Z + "×ABS(X)÷X", "RAD", "limit", "0|"),
            ("sign TAN(SIN)-SIN(TAN)+Z1×X^3", "(TAN(SIN(X))-SIN(TAN(X))+" + Z1 + "×X^3)÷X^7", "RAD", "limit", "0|"),
            ("sign 1÷(Z+X) to 1", "1÷(" + Z + "+X)", "RAD", "taylor", "0|1"),
            ("sign ABS(Z+X) to 1", "ABS(" + Z + "+X)", "RAD", "taylor", "0|1"),
            ("sign TAN(Z+π÷2+X) to 1", "TAN(" + Z + "+π÷2+X)", "RAD", "taylor", "0|1"),
            ("sign 1÷(EXP(-20000)+X) to 1", "1÷(EXP(-20000)+X)", "RAD", "taylor", "0|1")]:
        rows.append((name, expr, "X", angle, op, repl, "35"))
    # CAS 023: conditions shown under the answer. The deepest letter inputs that still answer: taylor's typed-f walk
    # down a 40-deep chain to 1÷(K+X), and limit's walk down 36 SINs to L'Hôpital's K (work/023-conditions.md,
    # abacus #9493's condition 3); UNDEFINED with its rows, a pole's and a domain's rows, and rule 6's sums
    Z30 = "(10^30×SIN(1)^2+10^30×COS(1)^2-10^30)"
    for name, expr, var, op, repl in [
            ("cond (1÷(K+X)+X) chain 40 to 0", "(" * 40 + "1÷(K+X)" + "+X)" * 40, "X", "taylor", "0|0"),
            ("cond SIN nest 36 of SIN(K×X)÷(K×X)", "SIN(" * 36 + "SIN(K×X)÷(K×X)" + ")" * 36, "X", "limit", "0|"),
            ("cond K×ABS(X)÷X", "K×ABS(X)÷X", "X", "limit", "0|"),
            ("cond (K^2-1)×ABS(X)÷X", "(K^2-1)×ABS(X)÷X", "X", "limit", "0|"),
            ("cond TAN(K+X) to 1", "TAN(K+X)", "X", "taylor", "0|1"),
            ("cond LN(K+X) to 1", "LN(K+X)", "X", "taylor", "0|1"),
            ("cond (1+Z30)^K", "(1+" + Z30 + ")^K", "K", "sum", "0|N")]:
        rows.append((name, expr, var, "RAD", op, repl, "35"))
    # CAS 024: the shift for a ratio in two letters or more (work/024-ratio-shift.md, abacus #9560 (6)): a shift by 1, a
    # degree-1 and a degree-2 q (the binomials; s = 6 is TOO_LONG past the cap), three letters with W's row, a shift by a
    # negative lo, and the heaviest the arena refuses (NO_ROOM)
    for name, expr, repl in [
            ("ratio Y^K×X^(K-1) from 1", "Y^K×X^(K-1)", "1|N"),
            ("ratio K×X^(K-1)×Y^K from 1", "K×X^(K-1)×Y^K", "1|N"),
            ("ratio K^2×X^(K-6)×Y^K from 6", "K^2×X^(K-6)×Y^K", "6|N"),
            ("ratio X^(K-1)×Y^(K-1)×W^(K-2) from 1", "X^(K-1)×Y^(K-1)×W^(K-2)", "1|N"),
            ("ratio X^(K+2)×Y^(K+1) from -2", "X^(K+2)×Y^(K+1)", "-2|N"),
            ("ratio (K^2+K)×X^(2×K-3)×Y^(K-1)×W^K from 2", "(K^2+K)×X^(2×K-3)×Y^(K-1)×W^K", "2|N")]:
        rows.append((name, expr, "K", "RAD", "sum", repl, "35"))
    # CAS 025 (work/025-every-ratio-rows.md, abacus #9687): the rows read past an irrational constant, a letter in a
    # function and a letter at a negative power, in one letter to three, to ∞ and to N, and the heaviest of p1's set
    for name, expr, repl in [
            ("ratio K×(SQRT(2)×X×Y)^K÷Y to ∞", "K×(SQRT(2)×X×Y)^K÷Y", "0|∞"),
            ("ratio K×(π×Y)^K÷Y to ∞", "K×(π×Y)^K÷Y", "0|∞"),
            ("ratio K×(SIN(Z)×Y)^K÷Y to ∞", "K×(SIN(Z)×Y)^K÷Y", "0|∞"),
            ("ratio (X÷Y)^K÷Y to ∞", "(X÷Y)^K÷Y", "0|∞"),
            ("ratio K×(X×Z÷Y)^K÷X to ∞", "K×(X×Z÷Y)^K÷X", "0|∞"),
            ("ratio K×(SQRT(2)×Y)^K÷Y to N", "K×(SQRT(2)×Y)^K÷Y", "0|N"),
            ("ratio (K^2-K)×(SQRT(2)×Y)^K÷Y^2 to ∞", "(K^2-K)×(SQRT(2)×Y)^K÷Y^2", "0|∞")]:
        rows.append((name, expr, "K", "RAD", "sum", repl, "35"))
    # CAS 026 (work/026-factor-rows.md, decision 90): a row on a function factor, the merged root's letter row, rule 2's
    # skip (to N, the answer's own hole) and rule 3's (EXP)
    for name, expr, repl in [
            ("factor K×(SIN(Z)×Y)^K÷SIN(Z) to ∞", "K×(SIN(Z)×Y)^K÷SIN(Z)", "0|∞"),
            ("factor (Y÷SQRT(Z))^K to ∞", "(Y÷SQRT(Z))^K", "1|∞"),
            ("factor K×SQRT(Z)^(2×K-1)×Y^K to ∞", "K×SQRT(Z)^(2×K-1)×Y^K", "0|∞"),
            ("factor K×SIN(Z)^(K-1) from -1 to N", "K×SIN(Z)^(K-1)", "-1|N"),
            ("factor K×(EXP(Z)×Y)^K÷EXP(Z) to ∞", "K×(EXP(Z)×Y)^K÷EXP(Z)", "0|∞")]:
        rows.append((name, expr, "K", "RAD", "sum", repl, "35"))
    # CAS 027 (work/027-function-factor-shift.md): the shift past a function factor, from 1 to ∞ and to N, at LN's zero,
    # a negative shift from -1 (rule 4), and a sum that was TOO_LONG at 1.0.0
    for name, expr, repl in [
            ("shift K×(SIN(Z)×Y)^K÷SIN(Z) from 1 to ∞", "K×(SIN(Z)×Y)^K÷SIN(Z)", "1|∞"),
            ("shift SIN(Z)^(2×K-1)×Y^K to N", "SIN(Z)^(2×K-1)×Y^K", "1|N"),
            ("shift K×LN(Z)^(2×K-1)×Y^K to ∞", "K×LN(Z)^(2×K-1)×Y^K", "1|∞"),
            ("shift (SIN(Z)×Y)^K×SIN(Z) from -1 to N", "(SIN(Z)×Y)^K×SIN(Z)", "-1|N"),
            ("shift K×SIN(Z)^(K-1) from 1 to N", "K×SIN(Z)^(K-1)", "1|N")]:
        rows.append((name, expr, "K", "RAD", "sum", repl, "35"))
    # CAS 029 (work/029-quotient-ratio.md): a quotient of powers in K read as one ratio, to N and to ∞, beside another
    # term, with a function letter; and one the rule still refuses (canon's cancel to X^K)
    for name, expr, repl in [
            ("quot X^K÷Y^K from 1 to N", "X^K÷Y^K", "1|N"),
            ("quot K×X^K÷Y^K from 0 to ∞", "K×X^K÷Y^K", "0|∞"),
            ("quot (X^K+1)÷Y^K from 0 to N", "(X^K+1)÷Y^K", "0|N"),
            ("quot SIN(Z)^K÷Y^K from 1 to N", "SIN(Z)^K÷Y^K", "1|N"),
            ("quot X^(2×K)÷X^K refused", "X^(2×K)÷X^K", "1|N")]:
        rows.append((name, expr, "K", "RAD", "sum", repl, "35"))
    # CAS 030 (work/030-factor-row-to-n.md): a function factor's row to N, as a letter's, in each angle mode; one that
    # gives way at the cap; and a factor 0 only at its letter's 0, left to that row
    for name, expr, repl, angle in [
            ("row (Y÷SIN(Z))^K from 1 to N", "(Y÷SIN(Z))^K", "1|N", "RAD"),
            ("row (Y÷COS(Z))^K from 1 to N, GRAD", "(Y÷COS(Z))^K", "1|N", "GRAD"),
            ("row TAN(Z)^(3×K-1)×Y^K from 0 to N, DEG", "TAN(Z)^(3×K-1)×Y^K", "0|N", "DEG"),
            ("row K×SIN(Z)^(K-1) from -1 to N, at the cap", "K×SIN(Z)^(K-1)", "-1|N", "RAD"),
            ("row (Y÷ASIN(Z))^K from 1 to N, none", "(Y÷ASIN(Z))^K", "1|N", "RAD")]:
        rows.append((name, expr, "K", angle, "sum", repl, "35"))
    # CAS 031 (work/031-common-factor-cancel.md): the closed form's common factor cancelled, to ∞ from a negative lo in
    # two angle modes, past a constant beside the factor, a line it brings under the cap, and one whose rows need the
    # cancel's room back (the compact)
    for name, expr, repl, angle in [
            ("cancel (K+1)×SIN(Z)^(K+1)×Y^K from -1 to ∞", "(K+1)×SIN(Z)^(K+1)×Y^K", "-1|∞", "RAD"),
            ("cancel (K+1)×COS(Z)^(K+1)×Y^K from -1 to ∞, GRAD", "(K+1)×COS(Z)^(K+1)×Y^K", "-1|∞", "GRAD"),
            ("cancel K×(SQRT(5)÷3×Y×SIN(Z))^K÷SIN(Z) from 1 to ∞", "K×(SQRT(5)÷3×Y×SIN(Z))^K÷SIN(Z)", "1|∞", "RAD"),
            ("cancel K×EXP(Z)^(K-1) from 1 to N, under the cap", "K×EXP(Z)^(K-1)", "1|N", "RAD"),
            ("cancel (K+1)×(Z^2-1)^(K+1)×Y^K from -2 to ∞, compacted", "(K+1)×(Z^2-1)^(K+1)×Y^K", "-2|∞", "RAD")]:
        rows.append((name, expr, "K", angle, "sum", repl, "35"))
    # CAS 032 (work/032-redundant-row.md): a letter's row another row says, left out: by a ratio's row, by a '?' row in
    # DEG, with room made for the '?' rows, a line where the '?' row gives way and the row it said comes back, and a
    # row that says nothing (its other letter under a division)
    for name, expr, repl, angle in [
            ("said COS(Z)^K from 1 to N", "COS(Z)^K", "1|N", "RAD"),
            ("said (Y÷SIN(Z))^K from 1 to N, DEG", "(Y÷SIN(Z))^K", "1|N", "DEG"),
            ("said SIN(Z)^(K-2)×Y^K+COS(Z)^K from -2 to N, room made", "SIN(Z)^(K-2)×Y^K+COS(Z)^K", "-2|N", "RAD"),
            ("said (2×Y÷SIN(Z))^K+(COS(Z)÷2)^K from -2 to N, given way", "(2×Y÷SIN(Z))^K+(COS(Z)÷2)^K", "-2|N", "RAD"),
            ("said (1+Z÷(Y-1))^K from 0 to N, kept", "(1+Z÷(Y-1))^K", "0|N", "RAD")]:
        rows.append((name, expr, "K", angle, "sum", repl, "35"))
    # CAS 033 (work/033-divisor-rows.md): to ∞, a divisor inside the ratio: a letter's row from B's own probe, a
    # polynomial's and a function's row in two angle modes, and one the answer's own hole leaves out (near the cap)
    for name, expr, repl, angle in [
            ("div (Z÷Y+1)^K from 0 to ∞", "(Z÷Y+1)^K", "0|∞", "RAD"),
            ("div (Z÷(Y-1)+1)^K from 0 to ∞", "(Z÷(Y-1)+1)^K", "0|∞", "RAD"),
            ("div (Z÷SIN(Y)+1)^K from 0 to ∞, DEG", "(Z÷SIN(Y)+1)^K", "0|∞", "DEG"),
            ("div K×(Z÷COS(Y)+1)^K from 0 to ∞", "K×(Z÷COS(Y)+1)^K", "0|∞", "RAD"),
            ("div K×(Z÷(Y-1)+1)^K from 1 to ∞, its own hole", "K×(Z÷(Y-1)+1)^K", "1|∞", "RAD"),
            ("total (1+ABS(Y)×Z)^K from 0 to ∞", "(1+ABS(Y)×Z)^K", "0|∞", "RAD"),
            ("total (1+Z×Y)^K from 0 to ∞", "(1+Z×Y)^K", "0|∞", "RAD"),
            ("total (ATAN(Y×Z+1)÷45)^K from 0 to N, DEG", "(ATAN(Y×Z+1)÷45)^K", "0|N", "DEG"),
            ("total (1+EXP(COS(Y×W))×Z)^K from 0 to N", "(1+EXP(COS(Y×W))×Z)^K", "0|N", "RAD"),
            ("total (2×Y÷SIN(Z))^K+(1+ABS(W)×Z)^K from -1 to N, at the cap", "(2×Y÷SIN(Z))^K+(1+ABS(W)×Z)^K", "-1|N",
             "RAD"),
            ("typed (Z×EXP(LN(Y))+1)^K from 0 to ∞", "(Z×EXP(LN(Y))+1)^K", "0|∞", "RAD"),
            ("typed Z^K×SQRT(4-Y^2)^2 from 0 to ∞", "Z^K×SQRT(4-Y^2)^2", "0|∞", "RAD"),
            ("typed (Z×SQRT(Y)^2+1)^K from 1 to 3", "(Z×SQRT(Y)^2+1)^K", "1|3", "RAD"),
            ("typed Z^K×1÷(1÷( nest 40", "Z^K×" + "1÷(" * 40 + "Y" + ")" * 40, "0|∞", "RAD")]:
        rows.append((name, expr, "K", angle, "sum", repl, "35"))
    # CAS 035 (work/035-typed-domain.md): defint's and limit's typed checks, a letter's condition, and the walk at depth
    for name, expr, op, repl in [
            ("typed SQRT(X)^2 over -2..-1", "SQRT(X)^2", "defint", "-2|-1"),
            ("typed X×Y÷Y over 0..1", "X×Y÷Y", "defint", "0|1"),
            ("typed EXP(LN(X×Y)) at 0+", "EXP(LN(X×Y))", "limit", "0|+"),
            ("typed LN(K+SIN(X)÷X) at 0", "LN(K+SIN(X)÷X)", "limit", "0|"),
            ("typed SQRT( nest 40 at 2", "SQRT(" * 40 + "X+2" + ")" * 40, "limit", "2|"),
            ("typed SIN(K×X)÷SIN(K×X) at 0", "SIN(K×X)÷SIN(K×X)", "limit", "0|"),
            ("typed SIN( nest 40 of Y×X over itself at 0", "(" + "SIN(" * 40 + "Y×X" + ")" * 41 + "÷(" + "SIN(" * 40 +
             "Y×X" + ")" * 41, "limit", "0|"),
            ("typed SIN( nest 40 of X+Y over itself at 1", "(" + "SIN(" * 40 + "X+Y" + ")" * 41 + "÷(" + "SIN(" * 40 +
             "X+Y" + ")" * 41, "limit", "1|"),
            ("typed Y×SIN(X)-SIN(Y×X) over itself at 0", "(Y×SIN(X)-SIN(Y×X))÷(Y×SIN(X)-SIN(Y×X))", "limit", "0|")]:
        rows.append((name, expr, "X", "RAD", op, repl, "35"))
    # CAS 028 (work/028-complex-left-out.md): ", n CPLX" beside PARTIAL's factor with no root, in model 33, the widest
    # status, and the cap: a line the note takes to 191 B, and one it would take to 192 B, which keeps its bytes
    for name, expr, model in [
            ("cplx PARTIAL with the pair", "(X^2+1)×(X^3-2×X-5)", "35"),
            ("cplx model 33", "(X-2)×(X^2+1)", "33"),
            ("cplx widest status", "(X^2+1)×(X^10+X+1)", "35"),
            ("cplx 191 B with the note", "(4×X^2+4×X-6)×(8×X^2-7×X-9)×(4×X^2-2×X-7)×(3×X^2-2×X-9)×(X^2+1)×(3×X+2)×(7×X-9)", "35"),
            ("cplx 184 B, no room", "(7×X-2)×(3×X^2-9×X-7)×(8×X^2+3×X-2)×(8×X-3)×(X^2-3×X+8)×(8×X^2+6×X-1)×(1×X^2+9×X+3)",
             "35")]:
        rows.append((name, expr, "X", "RAD", "solve", None, model))
    for n in (40, 43):              # the walk's own depth: nests continuity can't settle, up to the guard
        rows.append((f"l EXP nest {n} at ∞", "EXP(" * n + "X" + ")" * n, "X", "RAD", "limit", "∞|", "35"))
        rows.append((f"l LN nest {n} at ∞", "LN(" * n + "X" + ")" * n, "X", "RAD", "limit", "∞|", "35"))
        rows.append((f"l SIN nest {n} 1÷X at 0", "SIN(" * n + "1÷X" + ")" * n, "X", "RAD", "limit", "0|", "35"))
        rows.append((f"l 1÷( nest {n} at 0+", "1÷(" * n + "X" + ")" * n, "X", "RAD", "limit", "0|+", "35"))
    for n in range(20, 58, 4):
        rows.append((f"r nest num {n}", "(" * n + "X" + "+1)" * n + f"÷(X^2-{n * n})", "X", "RAD", "partfrac", None, "35"))
        rows.append((f"r nest den {n}", "1÷(" + "(" * n + "X" + "+1)" * n + f"-{n})", "X", "RAD", "partfrac", None, "35"))
    for n in range(36, 58, 2):      # nests the reading walks down, across the guard (NOT_POLYNOMIAL or NO_ROOM)
        rows.append((f"r sweep X^( {n}", "1÷(" + "X^(" * n + "X" + ")" * n + ")", "X", "RAD", "partfrac", None, "35"))
        rows.append((f"r sweep 1÷(1+ {n}", "1÷(1+" * n + "X" + ")" * n, "X", "RAD", "partfrac", None, "35"))
    # CAS 016 (poles in every op, ABS's corner, ∞-∞ of quotients) and CAS 017 (integrals by substitution and by parts):
    # the visible examples (each `casim ...` row as the bench runs it; a row's --arena goes, the bench bisecting its own,
    # and steps rows are the steps bench's)
    for unit, tag in (("016", "p"), ("017", "17:"), ("018", "18:")):
      with open(os.path.join(ROOT, "work", unit + "-examples.txt"), encoding="utf-8") as f:
        for i, line in enumerate(f):
            if not line.startswith("| `casim "):
                continue
            a = shlex.split(line.split("`")[1])[1:]
            if a[0] == "--arena":
                a = a[2:]
            op, t = a[0], a[1:]
            name = f"{tag} {i} {op}"
            if op == "steps":
                continue
            if op in ("simplify", "expand"):
                rows.append((name, t[0], "X", t[1], op, None, "35"))
            elif op in ("subst", "pdiv", "pgcd"):
                rows.append((name, t[0], t[1], t[3], op, t[2], "35"))
            elif op in ("taylor", "limit", "sum"):
                rows.append((name, t[0], t[1], t[4], op, t[2] + "|" + t[3], "35"))
            else:
                rows.append((name, t[0], t[1], t[2], op, None, "35"))
    # CAS 017's recursion over a deep subtree: parts, the parts chain and a substitution, each beside a constant nest
    # canon walks at every level (the stack gate through the keys: each level counts twice against the depth guard)
    for n in (30, 34, 38, 40):
        for name, pre, fn_ in (("parts", "X×EXP(X)×", "SIN"), ("LN^4", "LN(X)^4×", "COS"), ("sub", "X×EXP(X^2)×", "SIN")):
            rows.append((f"17: {name} beside a {n} nest", pre + (fn_ + "(") * n + "1" + ")" * n, "X", "RAD", "integrate",
                         None, "35"))
    # CAS 013: integrals of rational functions, the visible examples and the heaviest forms
    with open(os.path.join(ROOT, "work", "013-examples.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = [x.strip() for x in line.split(" | ")]
            rows.append((p[0], p[2], p[3], p[4], "integrate", None, p[5]))
    for name, expr, angle in [
            ("j mixed deg 11", "(X^11+1)÷((X-2)^3×(X^2+X+1)×(X+3)^2×(X^2+4)×(2×X-5)^2)", "RAD"),
            ("j three quadratics", "(X^5+1)÷((X^2+1)×(X^2+X+1)×(2×X^2-X+3))", "DEG"),
            ("j linear to the 6th", "(X^5+X+1)÷(3×X-2)^6", "RAD"),
            ("j six linear", "1÷((X^2-1)×(X^2-4)×(X^2-9))", "GRAD")]:
        rows.append((name, expr, "X", angle, "integrate", None, "35"))
    # the typed tree's walk at depth (the guard): ((((X+1)+1)+1)...-n, nested groups, swept across the limit
    for n in range(20, 58, 4):
        rows.append((f"v nest {n}", "(" * n + "X" + "+1)" * n + f"-{n}", "X", "RAD", "solve", None, "35"))
    rows.append(("v STU chain X^1^1^...", "X^" + "^".join(["1"] * 40) + "-2", "X", "RAD", "solve", None, "STU"))
    # CAS 038 (work/038-letters-in-solve.md): letters as coefficients at depth, across the guard. canon, the answer's
    # print and the typed conditions read at the answer all run below ls_solve's frame, 448 bytes more than simplify's
    # above canon on the S3: STU's right chain prints as it nests, and a condition holding var is read at the answer
    for n in range(34, 48):
        nest = "SIN(" * n + "A" + ")" * n
        rows.append((f"ls STU chain A^ {n}", "X=" + "^".join(["A"] * n), "X", "RAD", "solve", None, "STU"))
        rows.append((f"ls SIN nest {n}", "X=" + nest, "X", "RAD", "solve", None, "35"))
        rows.append((f"ls var SIN nest {n}", "X×(X+" + nest + ")÷(X+" + nest + ")=B", "X", "RAD", "solve", None, "35"))
    # CAS 041 (work/041-quadratics-with-letters.md): quadratics and pure powers with letters at depth, across the
    # guard: the discriminant's square root (lq_sqrt) and its square content (lq_out) run canon and expand_fully inside
    # their own frames below ls_solve's, and the witness reads every row at 22 points; and a perfect square of a long
    # sum, which runs lq_sqrt's long division to its end
    for n in range(34, 48):
        nest = "SIN(" * n + "A" + ")" * n
        rows.append((f"lq SIN nest {n}", "X^2=" + nest, "X", "RAD", "solve", None, "35"))
        rows.append((f"lq pow SIN nest {n}", "X^3=" + nest, "X", "RAD", "solve", None, "35"))
        rows.append((f"lq STU chain A^ {n}", "X^2=" + "^".join(["A"] * n), "X", "RAD", "solve", None, "STU"))
    rows.append(("lq square of a sum", "X^2-2×(A+B+C+D+E)×X+(A+B+C+D+E)^2=0", "X", "RAD", "solve", None, "35"))
    rows.append(("lq formula", "A×X^2+B×X+C=0", "X", "RAD", "solve", None, "35"))
    rows.append(("lq x^n = c", "X^9=8", "X", "RAD", "solve", None, "35"))
    # CAS 043 (work/043-complex-pure-powers.md): x^n = c under the complex bit, its pass (cx_fix) building each pair
    # from canon's table and reading it back in abn, where every root fits, off the table, and the line without the bit
    rows.append(("cx X^8=1", "X^8=1", "X", "RAD+C", "solve", None, "35"))
    rows.append(("cx X^5=32", "X^5=32", "X", "RAD+C", "solve", None, "35"))
    rows.append(("cx X^3=2 DEG", "X^3=2", "X", "DEG+C", "solve", None, "35"))
    rows.append(("cx X^6=-1", "X^6=-1", "X", "RAD+C", "solve", None, "35"))
    rows.append(("cx X^9=64 floor", "X^9=64", "X", "RAD+C", "solve", None, "35"))
    rows.append(("cx X^12=4096", "X^12=4096", "X", "GRAD+C", "solve", None, "35"))
    # CAS 044 (work/044-trig-definite-integrals.md): defint through CAS 042's form, F's check and the substitution at
    # the bounds, CAS 008's table at π's multiples and a plain bound
    rows.append(("dt SIN^2 0..π", "SIN(X)^2", "X", "RAD", "defint", "0|π", "35"))
    rows.append(("dt SIN^5 0..π÷3", "SIN(X)^5", "X", "RAD", "defint", "0|π÷3", "35"))
    rows.append(("dt SIN^3×COS^2 -1..2", "SIN(X)^3×COS(X)^2", "X", "RAD", "defint", "-1|2", "35"))
    rows.append(("dt COS^3 30..60 DEG", "COS(X)^3", "X", "DEG", "defint", "30|60", "35"))
    rows.append(("dt SIN(3X)^2×COS(X)", "SIN(3×X)^2×COS(X)", "X", "RAD", "defint", "π÷4|π÷3", "35"))
    # CAS 042 (work/042-trig-integrals.md): a polynomial in SIN and COS through tn_form, the one recursive function, and
    # the check's expand_fully: a constant factor nested past the guard, a power of a sum (tn_form's power over its sum),
    # the degree-12 power in DEG, a product of angles that differ, and the parity split
    for n in range(30, 46, 3):
        rows.append((f"tn SIN nest {n}", "SIN(X)^2×" + "SIN(" * n + "A" + ")" * n, "X", "RAD", "integrate", None, "35"))
    rows.append(("tn power of a sum", "(SIN(X)+COS(X)+SIN(2×X))^4", "X", "RAD", "integrate", None, "35"))
    rows.append(("tn SIN^12 DEG", "SIN(X)^12", "X", "DEG", "integrate", None, "35"))
    rows.append(("tn angles differ", "SIN(3×X)^2×COS(X)×SIN(2×X)", "X", "RAD", "integrate", None, "35"))
    rows.append(("tn parity", "SIN(X)^5×COS(X)^4", "X", "RAD", "integrate", None, "35"))
    rows.append(("tn SIN^2", "SIN(X)^2", "X", "RAD", "integrate", None, "35"))
    # CAS 050 (work/050-inequalities.md): CAS 005's heavy shapes as inequalities (the order, the walk and the check by
    # points over solve's own work), and §3's rows
    for expr, op in [("(X^2+X+6)^6", ">"), ("(X-1)^12", "≥"), ("(2×X-3)^4×(X^2-2)^4", "<"),
                     ("8648640×X^12+X^11+X+8648640", "≤"), ("X^12-1", ">"), ("X^12-2", "<"), ("X^4-10×X^2+1", "≤"),
                     ("(X-1)×(X-2)×(X-3)×(X-4)×(X-5)×(X-6)×(X-7)×(X-8)×(X-9)", "≤"), ("(2×X^2+X+3)^6", "<"),
                     ("(X^2-2)×(X^2-3)×(X^2-5)×(X^2-6)×(X^2-7)×(X^2-10)", "<")]:
        rows.append(("in " + expr + op + "0", expr + op + "0", "X", "RAD", "solve", None, "35"))
    for t in ["X^2-3×X+2<0", "X^2-3×X+2≥0", "2×X+3>7", "-X^2+4>0", "X^2×(X-2)×(X-3)≤0", "(X-1)^2>0", "(X-1)^2≤0",
              "(X^2-2)×(X^2-3)<0", "X^3<2", "X^4>2", "X^3+X+1>0", "X^2+1<0", "X^2+1>0", "0≤0", "X<=2",
              "(X^2-4×X+1)×(X^2-2)>0"]:
        rows.append(("in " + t, t, "X", "RAD", "solve", None, "35"))
    # CAS 051 (work/051-biquadratics.md): a×X^4+b×X^2+c left whole, nested, denested, complex under the bit, beside
    # other factors' roots (the order bound), as a relation, and the near-limit coefficients
    for name, expr, ang in [("bq nested", "X^4-4×X^2+2", "RAD"), ("bq denested", "X^4-10×X^2+1", "RAD"),
                            ("bq ÷D", "29×X^4-77×X^2+43", "RAD"), ("bq Y<0", "X^4-2×X^2-1", "RAD+C"),
                            ("bq complex Y", "X^4-X^2+1", "RAD+C"), ("bq partial", "X^4+X^2+2", "RAD+C"),
                            ("bq product", "(X-1)×(X^2-3)×(X^4-10×X^2+1)", "RAD"),
                            ("bq X^8+X^2", "X^8+X^2", "RAD+C"), ("bq big", "9973×X^4-99991×X^2+997", "RAD"),
                            ("bq too long", "9999991×X^4-9999973×X^2+1", "RAD"),
                            ("bq relation", "X^4-4×X^2+2>0", "RAD")]:
        rows.append((name, expr, "X", ang, "solve", None, "35"))
    # CAS 052 (work/052-matrices.md §10): the deepest right nesting the guard lets each leaf answer at, each operation at
    # 4×4, and for time the slowest calculator lines found on the host (a DET that prints, one refused past 2^62, the
    # densest chain, (A×B)×(C×D))
    def nest(leaf, link, d):
        for _ in range(d):
            leaf = f"{link}({leaf})"
        return leaf
    m4 = "[[2,-1,0,3],[1,4,-2,5],[0,3,1,-1],[7,2,6,-3]]"
    f4 = "[[1÷2,1÷3,1÷5,1÷7],[1÷11,1÷13,1÷17,1÷19],[1÷23,1÷29,1÷31,1÷37],[1÷41,1÷43,1÷47,1÷53]]"
    for name, expr in [("mat nest 42", nest("[[1]]", "[[1]]+", 42)), ("mat nest det2 41", nest("DET([[1,2],[3,4]])", "[[1]]×", 41)),
                       ("mat nest det4 40", nest(f"DET({m4})", "[[1]]×", 40)),
                       ("mat nest prod 41", nest("[[1,2],[3,4]]×[[5,6],[7,8]]", "[[1,0],[0,1]]×", 41)),
                       ("mat 4x4 ×", f"{f4}×{m4}"), ("mat 4x4 +", f"{f4}+{m4}"), ("mat 4x4 -", f"{f4}-{m4}"),
                       ("mat 4x4 k×", f"(-7÷3)×{f4}"), ("mat 4x4 ÷k", f"{f4}÷(-9)"), ("mat 4x4 neg", f"-{f4}"),
                       ("mat 4x4 T", f"TRANSPOSE({f4})"), ("mat 4x4 det", f"DET({f4})"), ("mat 4x4 det int", f"DET({m4})"),
                       ("mat line det", "DET([[-1982÷983,-4915÷941,4705÷929,3716÷991],[-2973÷983,-2949÷941,-4705÷929,2787÷991],"
                                        "[-3964÷983,-4915÷941,-2823÷929,-2787÷991],[-8919÷983,3932÷941,-1882÷929,-6503÷991]])"),
                       ("mat line det refused", "DET([[513653999,244272509,160721575,355512575],[353454709,768835601,951842431,447712782],"
                                                "[343423564,597150363,713538868,585738843],[609566391,378108254,214706269,324390934]])"),
                       ("mat line chain", "[[1]]" + "+[[1]]" * 31),
                       ("mat line (AB)(CD)", "([[9,9,-7,2],[4,9,8,6],[-4,-6,-1,5],[6,-9,-1,1]]×[[5,-2,3,5],[2,6,7,4],[2,4,7,8],[5,8,4,2]])×"
                                             "([[-2,6,6,-1],[5,9,0,-7],[-6,-9,-9,2],[-6,5,-5,3]]×[[9,6,5,3],[4,1,-8,-8],[7,0,8,7],[2,8,6,6]])")]:
        rows.append((name, expr, "X", "RAD", "matrix", None, "35"))
    # CAS 053 (work/053-matrix-solve.md §10): each name nested 42 deep, as TRANSPOSE( is; each of the four at 4×4; and
    # the heaviest calculator lines found on the host: the most arena (a 4×4 LINSOLVE( with a 4×4 B, fractions, 3,616 B),
    # the widest integers (a 4×4 INVERSE( of 10-digit entries, TOO_LONG), the lawful TOO_LONG and the marked line
    b4 = "[[1,2,3,4],[5,6,7,8],[9,10,11,12],[13,14,15,16]]"
    i9 = ("[[-951443620,668789612,375348900,-746593826],[920705355,676117057,827256475,-610509666],"
          "[566925522,661634142,-894491472,868722517],[908726325,436604316,837021739,-890745343]]")
    for name, expr in [("mat53 nest inverse 42", nest("[[2]]", "INVERSE", 42)),
                       ("mat53 nest linsolve 42", "LINSOLVE([[2]]," * 42 + "[[1]]" + ")" * 42),
                       ("mat53 4x4 inverse", f"INVERSE({f4})"), ("mat53 4x4 rank", f"RANK({b4})"), ("mat53 4x4 rref", f"RREF({f4})"),
                       ("mat53 4x4 linsolve", f"LINSOLVE({f4},{m4})"),
                       ("mat53 line linsolve arena", "LINSOLVE([[7÷9,6÷7,6÷9,7÷7],[6÷8,6÷8,2÷5,3÷9],[1÷5,8÷1,9÷3,9÷2],[8÷5,7÷9,9÷8,1÷8]],"
                                                     "[[9÷9,8÷8,9÷6,2÷1],[8÷5,7÷2,7÷9,1÷4],[3÷2,8÷8,7÷2,2÷3],[8÷8,4÷8,7÷1,3÷3]])"),
                       ("mat53 line inverse wide", f"INVERSE({i9})"), ("mat53 line rref wide", f"RREF({i9})"),
                       ("mat53 lawful too long", "INVERSE([[3037000507,0],[0,3037000537]])"),
                       ("mat53 marked too long", "INVERSE([[63.5,29,60,93],[16,19,78,22],[56,84,17,74],[37,14,21,65]])")]:
        rows.append((name, expr, "X", "RAD", "matrix", None, "35"))
    # CAS 054 (work/054-vectors.md §8): CROSS( and PROJ( nested 42 deep, each of the four at 4 entries, and the heaviest
    # lines found on the host: a rooted 4×4 LINSOLVE( (1,984 B, the most arena), a rooted 3×3 INVERSE( and 4×4 DET(,
    # the unit vector, a root past 2^31 squared, and the rooted 4×4 inverse that is TOO_LONG (222 B)
    for name, expr in [("mat54 nest cross 42", "CROSS(" * 42 + "[[1,2,3]]" + ",[[1,0,0]])" * 42),
                       ("mat54 nest proj 42", "PROJ(" * 42 + "[[1,2,3]]" + ",[[1,0,0]])" * 42),
                       ("mat54 dot", "DOT([[1,2,3,4]],[[5],[6],[7],[8]])"), ("mat54 cross", "CROSS([[1,2,3]],[[4,5,6]])"),
                       ("mat54 norm", "NORM([[2,4,4,6]])"), ("mat54 proj", "PROJ([[1,2,3,4]],[[5,6,7,8]]×NORM([[1,1]]))"),
                       ("mat54 line linsolve rooted", "LINSOLVE([[1,-1,-4,3],[2,5,1,-5],[-3,-3,-3,-3],[1,-1,-3,-1]]×NORM([[1,1]]),"
                                                      "[[-9÷5],[7÷4],[-8],[-7]]×NORM([[1],[2],[2],[1]]))"),
                       ("mat54 inverse rooted", "INVERSE([[1,2,3],[4,5,6],[7,8,10]]×NORM([[1,1]]))"),
                       ("mat54 det rooted", "DET([[1,2,3,4],[5,6,7,8],[2,6,4,8],[3,1,1,2]]×NORM([[1,2]]))"),
                       ("mat54 unit vector", "[[1,2]]÷NORM([[1,2]])"), ("mat54 wide root", "NORM([[2147483647,1]])"),
                       ("mat54 rooted too long", "INVERSE([[1,2,3,4],[5,6,7,8],[2,6,4,8],[3,1,1,2]]×NORM([[1,1]]))"),
                       ("mat54 unlike", "NORM([[1,1]])+1")]:
        rows.append((name, expr, "X", "RAD", "matrix", None, "35"))
    # CAS 055 (work/055-eigenvalues.md): EIGENVALUES( over TRANSPOSE( nested 42 deep, each kind of answer at 4×4 (a quartic
    # left whole, a root beside a cubic, a built matrix of fractions, complex pairs and a biquadratic's under the bit), the
    # fraction 4×4 whose polynomial passes 2^62 on the way (TOO_LONG), and the rooted refusal (NOT_DIFFERENTIABLE
    # EIGENVALUES isn't a status the bench carries, as T0035's NOT_DIFFERENTIABLE isn't)
    for name, expr, angle in [("eig55 nest transpose 42", "EIGENVALUES(" + "TRANSPOSE(" * 42 + "[[2,1],[1,2]]" + ")" * 43, "RAD"),
                              ("eig55 4x4 quartic left", "EIGENVALUES([[9,9,-7,2],[4,9,8,6],[-4,-6,-1,5],[6,-9,-1,1]])", "RAD"),
                              ("eig55 4x4 root and cubic", f"EIGENVALUES({m4})", "RAD"),
                              ("eig55 4x4 built", "EIGENVALUES([[-176,-10,-185÷2,41],[-85,-6,-45,20],[345,20,363÷2,-81],[-10,0,-5,1]])", "RAD"),
                              ("eig55 4x4 complex", "EIGENVALUES([[-1,-4,0,0],[1,3,0,0],[0,0,0,-4],[0,0,1,2]])", "RAD+C"),
                              ("eig55 4x4 biquadratic", "EIGENVALUES([[0,1,0,0],[0,0,1,0],[0,0,0,1],[1,0,10,0]])", "RAD+C"),
                              ("eig55 4x4 too long", f"EIGENVALUES({f4})", "RAD"),
                              ("eig55 rooted", "EIGENVALUES([[1,1],[1,1]]×NORM([[1,1]]))", "RAD")]:
        rows.append((name, expr, "X", angle, "matrix", None, "35"))
    # CAS 056 (work/056-eigenvectors.md): EIGENVECTORS(, its pages paged by the steps bench (each page's stack, the
    # deepest kept): over TRANSPOSE( nested 42 deep, square roots at 2×2, 4×4s whose plain line is TOO_LONG (complex
    # pairs under the bit, a repeated quadratic factor), a Jordan matrix, a built matrix of fractions, the zero 4×4's
    # four vectors, a biquadratic's NO VECTOR pages, and the rooted refusal
    for name, expr, angle in [("eig56 nest transpose 42", "EIGENVECTORS(" + "TRANSPOSE(" * 42 + "[[2,1],[1,2]]" + ")" * 43, "RAD"),
                              ("eig56 2x2 roots", "EIGENVECTORS([[1,2],[3,4]])", "RAD"),
                              ("eig56 4x4 complex", "EIGENVECTORS([[-1,-4,0,0],[1,3,0,0],[0,0,0,-4],[0,0,1,2]])", "RAD+C"),
                              ("eig56 4x4 quadratic twice", "EIGENVECTORS([[1,2,0,0],[3,4,0,0],[0,0,1,2],[0,0,3,4]])", "RAD"),
                              ("eig56 4x4 jordan", "EIGENVECTORS([[55,87,38,15],[-20,-31,-14,-6],[-26,-42,-18,-6],[-14,-24,-8,-4]])", "RAD"),
                              ("eig56 4x4 built", "EIGENVECTORS([[-176,-10,-185÷2,41],[-85,-6,-45,20],[345,20,363÷2,-81],[-10,0,-5,1]])", "RAD"),
                              ("eig56 4x4 zero", "EIGENVECTORS([[0,0,0,0],[0,0,0,0],[0,0,0,0],[0,0,0,0]])", "RAD"),
                              ("eig56 4x4 biquadratic", "EIGENVECTORS([[0,1,0,0],[0,0,1,0],[0,0,0,1],[1,0,10,0]])", "RAD+C"),
                              ("eig56 rooted", "EIGENVECTORS([[1,1],[1,1]]×NORM([[1,1]]))", "RAD")]:
        rows.append((name, expr, "X", angle, "matrix", None, "35"))
    # CAS 057 (work/057-equations.md §7): the equations solve used to refuse. The inverse's recursion at its deepest, a
    # norm of degree 12 left PARTIAL, two square roots, the slowest found on the host per class, the letters' rows, and
    # a refusal
    for name, expr, var in [("eq57 ln 5 deep", "LN(LN(LN(LN(LN(X)))))=0", "X"),
                            ("eq57 sqrt 4 deep", "SQRT(1+SQRT(1+SQRT(1+SQRT(X))))=2", "X"),
                            ("eq57 abs 4 deep", "ABS(ABS(ABS(ABS(X)-1)-1)-1)=1", "X"),
                            ("eq57 degree 12", "SQRT(X^2+X+1)+SQRT(X^3-X+2)=X^3", "X"),
                            ("eq57 two roots", "SQRT(2×X+3)×SQRT(2×X-5)=9÷4", "X"),
                            ("eq57 two roots nested", "SQRT(SQRT(X^3+X+1)+X^2)=X^2-X", "X"),
                            ("eq57 rational", "1÷(X^3-2)+1÷(X^4+X-1)=1÷(X^2+3)", "X"),
                            ("eq57 control 1", "1÷X+1÷(X-1)=2", "X"), ("eq57 control 2", "SQRT(X+3)=X-3", "X"),
                            ("eq57 control 3", "ABS(2×X-1)=5", "X"),
                            ("eq57 expo cubic", "EXP(3×X)-6×EXP(2×X)+11×EXP(X)-6=0", "X"),
                            ("eq57 base quartic", "2^(4×X)-5×2^(3×X)+5×2^(2×X)+5×2^X-6=0", "X"),
                            ("eq57 two bases", "2^(X+1)=3^X", "X"), ("eq57 log sum", "LN(X)+LN(X-1)=2", "X"),
                            ("eq57 power", "X^(-1÷2)=8÷3", "X"), ("eq57 every", "1÷X=1÷X", "X"),
                            ("eq57 letters exp", "V=U×EXP(-T÷(R×C))", "T"), ("eq57 letters root", "T=2×π×SQRT(L÷G)", "L"),
                            ("eq57 letters none", "EXP(X)=-EXP(Y)", "X"), ("eq57 refused", "X×EXP(X)=3", "X")]:
        rows.append((name, expr, var, "RAD", "solve", None, "35"))
    rows = [r if len(r) == 7 else r + ("35",) for r in rows + SHAPES003]
    # CAS 004: the heavy shapes again, read as STU (^ right to left), and STU's right chains across the guard
    for r in rows[:]:
        if r[0].startswith(("192 ", "probe ", "sweep ", "e ", "c ", "u ")):
            rows.append((r[0] + " STU",) + r[1:6] + ("STU",))
    for n in range(36, 58, 2):
        for op in ("simplify", "derive", "expand"):
            rows.append((f"STU chain X^ {n} {op[0]}", "^".join(["X"] * n), "X", "RAD", op, None, "STU"))
    return rows


def main():
    if not os.path.exists(CLI):
        sys.exit("build/casim missing: run make first")
    print(f"{'case':<26} {'op':<3} {'chars':>5} {'bytes':>5} {'arena':>6} {'out':>5} {'ratio':>6}")
    ratios, worst = [], {op: 0 for op in ("derive", "simplify", "expand", "collect", "subst", "solve", "integrate", "factor",
                                          "defint", "pdiv", "pgcd", "cancel", "taylor", "limit", "sum")}
    for name, expr, var, angle, op, repl, model in all_cases():
        arena, out, err = run(expr, var, angle, op, repl, model)
        if err:
            print(f"{name:<26} {op[0]:<3} {len(expr):>5} {len(expr.encode()):>5}  {err}")
            continue
        ratio = len(out) / len(expr)
        if op == "derive":
            ratios.append(ratio)
        if len(expr.encode()) >= 150:
            worst[op] = max(worst[op], arena)
        print(f"{name:<26} {op[0]:<3} {len(expr):>5} {len(expr.encode()):>5} {arena:>6} {len(out):>5} {ratio:>6.2f}")
    q = statistics.quantiles(ratios, n=4)
    print(f"\nderivative length ratio over {len(ratios)} cases: min {min(ratios):.2f}, quartiles "
          f"{q[0]:.2f} / {q[1]:.2f} / {q[2]:.2f}, max {max(ratios):.2f}")
    print(f"largest arena for a 150-191 byte equation: simplify {worst['simplify']}, derive {worst['derive']} "
          f"bytes (budget 8800)")


if __name__ == "__main__":
    main()
