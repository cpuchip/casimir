#!/usr/bin/env python3
"""CAS 048's idempotence sweep (make check; abacus #19802): 20,000 drawn powers of numbers, each simplified, and each
answer simplified again, which must print the same text. The draws (seeded, so every run has the same 20,000):
(p÷q)^(m÷n), p^(m÷n) and p^(1÷n)÷q^(1÷n) or 1÷(p÷q)^(k÷n), n from 2 to 13, m from -13 to 13 with no whole exponent,
p and q up to 10^12, some rich in n-th powers, some primes or near 2^62; with abacus's N^(-k÷2) rows and (1÷9)^(-1÷4).
At ef3198d (before §7's bound in both directions) 262 of them weren't idempotent, all negative exponents.
The control first: an answer list with one answer swapped for a text that simplifies to another (SQRT(8)) must fail.

    scripts/radical-idem.py [golden_check]"""
import math
import os
import random
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GOLDEN = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "golden_check")
PRIMEISH = [1, 2, 3, 5, 7, 12, 16, 18, 32, 51, 81, 243, 1001, 1009, 50086131, 991 * 991 * 51, 1000003, 999999937,
            4 * 1000003, 4611686018427387903, 999999999999999989, 2 * 1000003 * 1000003, 3 ** 20]


def draws():
    rnd = random.Random(48)

    def num():
        t = rnd.random()
        if t < 0.3:
            return rnd.randint(1, 60)
        if t < 0.5:
            return rnd.choice(PRIMEISH)
        if t < 0.7:
            return rnd.randint(2, 30) ** rnd.randint(2, 6) * rnd.randint(1, 40)
        if t < 0.85:
            return rnd.randint(1, 10 ** 6)
        return rnd.randint(1, 10 ** 12)
    rows = set()
    for big in [50086131, 1000003 * 4, 9, 1001, 81, 243, 16, 1009 ** 2 * 3]:
        for k in [1, 3, 5]:
            rows.add(f"{big}^(-{k}÷2)")
    rows.add("(1÷9)^(-1÷4)")
    while len(rows) < 20000:
        n = rnd.randint(2, 13)
        m = rnd.choice([x for x in range(-13, 14) if x and math.gcd(x, n) == 1 and x % n])
        p, q = num(), num()
        g = math.gcd(p, q)
        p, q = p // g, q // g
        if p >= 2 ** 62 or q >= 2 ** 62:
            continue
        s = rnd.random()
        if q == 1 or s < 0.3:
            rows.add(f"{p}^({m}÷{n})")
        elif s < 0.6:
            rows.add(f"({p}÷{q})^({m}÷{n})")
        else:
            rows.add(f"{p}^(1÷{n})÷{q}^(1÷{n})" if m > 0 else f"1÷({p}÷{q})^({-m}÷{n})")
    return sorted(rows)


def record(texts):
    with tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False, encoding="utf-8") as t:
        t.write("".join(f"simplify\t35\t23\t1\t35\t65536\t65536\t{x}\t\\N\t\\N\n" for x in texts))
    try:
        p = subprocess.run([GOLDEN, "--record", t.name], capture_output=True, text=True)
    finally:
        os.unlink(t.name)
    out = [ln.split("\t") for ln in p.stdout.split("\n") if ln and not ln.startswith("#")]
    if p.returncode != 0 or len(out) != len(texts):
        sys.exit(f"FAIL scripts/radical-idem.py: golden_check --record gave {len(out)} of {len(texts)} (exit "
                 f"{p.returncode})")
    return [(f[10], f[11] if len(f) > 11 else "") for f in out]


def unstable(firsts):
    """the answers whose second simplify prints another text"""
    again = record([a for _, a in firsts])
    return [(a, b) for (_, a), b in zip(firsts, again) if b != ("OK", a)]


def main():
    texts = draws()
    first = [(x, a) for x, (st, a) in zip(texts, record(texts)) if st == "OK"]
    planted = list(first)
    planted[0] = (planted[0][0], "SQRT(8)")
    if not unstable(planted):
        sys.exit("FAIL scripts/radical-idem.py: the control (an answer SQRT(8), which simplifies to 2×SQRT(2)) passed, "
                 "so the sweep checks nothing")
    bad = unstable(first)
    for a, b in bad[:20]:
        print(f"FAIL scripts/radical-idem.py: {a} simplifies again to {b[1] if b[0] == 'OK' else b[0]}")
    print(f"radical-idem: {len(texts)} powers, {len(first)} answers, {len(bad)} not idempotent; the control was refused")
    sys.exit(1 if bad else 0)


main()
