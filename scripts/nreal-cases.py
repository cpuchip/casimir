#!/usr/bin/env python3
"""CAS 059 (work/059-status.md): the cases tests/nrcheck_check.c holds ip_nreal to, written to tests/nreal-cases.txt.
Each is an integer polynomial within solve's bound (|a_i| <= 10^7, as eq_clear leaves a norm) and its number of
distinct real roots, counted two ways that share nothing with casim or each other: Sturm's chain over fractions, and
Descartes' rule of signs with bisection on the square-free part. A case is written only where the two agree; any
disagreement stops the script. One line a case: the count, the degree, then a_0 .. a_n.
    scripts/nreal-cases.py [seed]       (default 59)"""
import math, os, random, sys
from fractions import Fraction as F
BOUND = 10 ** 7


def trim(p):
    p = list(p)
    while len(p) > 1 and p[-1] == 0: p.pop()
    return p
def deriv(p): return trim([i * p[i] for i in range(1, len(p))] or [0])
def zero(p): return len(p) == 1 and p[0] == 0
def mul(a, b):
    r = [0] * (len(a) + len(b) - 1)
    for i, x in enumerate(a):
        for j, y in enumerate(b): r[i + j] += x * y
    return trim(r)
def sub(a, b):
    n = max(len(a), len(b)); a = list(a) + [0] * (n - len(a)); b = list(b) + [0] * (n - len(b))
    return trim([x - y for x, y in zip(a, b)])
def frem(a, b):
    a = [F(x) for x in a]
    while len(a) >= len(b) and not zero(a):
        k, d = a[-1] / F(b[-1]), len(a) - len(b)
        for i in range(len(b)): a[i + d] -= k * b[i]
        a = trim(a)
    return a
def fquo(a, b):                                     # a / b exactly, fractions
    a, q = [F(x) for x in a], [F(0)] * (len(a) - len(b) + 1)
    while len(a) >= len(b) and not zero(a):
        k, d = a[-1] / F(b[-1]), len(a) - len(b)
        q[d] = k
        for i in range(len(b)): a[i + d] -= k * b[i]
        a = trim(a)
    return q
def integral(p):                                    # a positive multiple with integer coefficients
    l = 1
    for x in p: l = l * F(x).denominator // math.gcd(l, F(x).denominator)
    q = [int(F(x) * l) for x in p]; g = 0
    for x in q: g = math.gcd(g, x)
    return [x // g for x in q]


def sturm(f):
    """distinct real roots: sign changes of the chain at −∞ less those at +∞"""
    ch = [[F(x) for x in f], [F(x) for x in deriv(f)]]
    while len(ch[-1]) > 1:
        r = frem(ch[-2], ch[-1])
        if zero(r): break
        ch.append([-x for x in r])
    def V(s):
        s = [x for x in s if x]
        return sum(s[i] != s[i - 1] for i in range(1, len(s)))
    sg = lambda x: (x > 0) - (x < 0)
    return V([sg(p[-1]) * (-1) ** (len(p) - 1) for p in ch]) - V([sg(p[-1]) for p in ch])


def descartes(f):
    """distinct real roots: the square-free part's roots at 0, in (0, ∞) and in (−∞, 0), each half by bisection of
    (0, B) under Descartes' rule (Vincent's transform), in integers"""
    g = [F(x) for x in f]; h = [F(x) for x in deriv(f)]
    while not zero(h):
        g, h = h, frem(g, h)
    q = integral(fquo(f, g)) if len(g) > 1 else list(f)
    n0 = 0
    if q[0] == 0: n0, q = 1, trim(q[1:])
    def var(p):
        s = [x for x in p if x]
        return sum((s[i] > 0) != (s[i - 1] > 0) for i in range(1, len(s)))
    def shift1(p):                                  # p(x + 1)
        p = list(p)
        for i in range(len(p) - 1):
            for j in range(len(p) - 2, i - 1, -1): p[j] += p[j + 1]
        return p
    def in01(p):                                    # roots of p in (0, 1), p square-free
        if len(p) == 1: return 0
        v = var(shift1(list(reversed(p))))
        if v < 2: return v
        n = len(p) - 1
        left = [p[i] * 2 ** (n - i) for i in range(len(p))]                 # 2^n p(x/2): (0, 1/2)
        right = shift1(left)                                                 # 2^n p((x+1)/2): (1/2, 1)
        mid = 1 if right[0] == 0 else 0
        if mid: right = trim(right[1:])
        return in01(left) + in01(right) + mid
    def pos(p):
        b = 1 + max(abs(F(x, p[-1])) for x in p[:-1]) if len(p) > 1 else 1
        k = 0
        while 2 ** k < b: k += 1
        return in01([p[i] * 2 ** (k * i) for i in range(len(p))])           # p(2^k x): (0, 2^k) as (0, 1)
    return n0 + pos(q) + pos([x * (-1) ** i for i, x in enumerate(q)])


def cases(seed):
    r = random.Random(f'nreal{seed}')
    R = lambda k: r.randint(-k, k)
    def lu(k): return r.choice([-1, 1]) * int(10 ** (r.random() * math.log10(k)))
    out = []
    def keep(p, why):
        p = trim(p)
        if len(p) < 2: return
        g = 0
        for x in p: g = math.gcd(g, x)
        p = [x // g for x in p]
        if p[-1] < 0: p = [-x for x in p]
        if max(abs(x) for x in p) <= BOUND: out.append((why, p))
    for _ in range(400):                            # the norms of root lines: u − v², K to 1000 and to 50
        K = r.choice([5, 20, 100, 1000])
        keep(sub([R(K), R(K) or 1], mul(*[[R(K), R(K), R(K) or 1]] * 2)), 'lin=quad')
        keep(sub([R(K), R(K), R(K) or 1], mul(*[[R(K), R(K), R(K) or 1]] * 2)), 'quad=quad')
        K = r.choice([5, 20, 50])
        keep(sub([R(K), R(K) or 1], mul(*[[R(K), R(K), R(K), R(K) or 1]] * 2)), 'lin=cubic')
        keep(sub([R(K), R(K), R(K) or 1], mul(*[[R(K), R(K), R(K), R(K) or 1]] * 2)), 'quad=cubic')
        K = r.choice([3, 5, 10])
        a, b, q = [R(K), R(K) or 1], [R(K), R(K) or 1], [R(K), R(K), R(K) or 1]
        t = sub(sub(mul(q, q), a), b)
        keep(sub(mul(t, t), [4 * x for x in mul(a, b)]), 'two roots')                # √a + √b = q, squared twice
    for _ in range(400):                            # any degree to 12, coefficients to 10^7
        n = r.choice([2, 3, 4, 4, 5, 6, 6, 8, 8, 10, 12])
        keep([lu(BOUND) for _ in range(n)] + [abs(lu(BOUND)) or 1], 'random')
    for _ in range(200):                            # repeated roots, rootless squares, near-tangent pairs, quadratic products
        q = [R(30) for _ in range(r.choice([2, 3, 4]))] + [r.choice([1, 2, 3])]
        keep(mul(q, q), 'square')
        keep(sub(mul(q, q), [-r.randint(1, 9)]), 'square plus')
        a = r.randint(-50, 50)
        keep(mul([a * a + r.choice([1, -1, 0]), -2 * a, 1], [R(9), R(9), 1]), 'tangent')
        p = [1]
        for _ in range(r.choice([2, 3, 4])):
            b = R(20); p = mul(p, [b * b + r.randint(1, 30), 2 * b, 1])
        keep(p, 'cplx quads')
        keep(mul(p, [R(9), 1]), 'cplx quads, a root')
    return out


def main():
    seed = int(sys.argv[1]) if len(sys.argv) > 1 else 59
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    rows, seen = [], set()
    for why, p in cases(seed):
        if tuple(p) in seen: continue
        seen.add(tuple(p))
        a, b = sturm(p), descartes(p)
        if a != b: sys.exit(f'nreal-cases: the two counts differ on {p} ({why}): Sturm {a}, Descartes {b}')
        rows.append(f'{a} {len(p) - 1} ' + ' '.join(map(str, p)))
    with open(os.path.join(here, 'tests', 'nreal-cases.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(f'# scripts/nreal-cases.py {seed}: count, degree, a_0 .. a_n (each count by Sturm and by Descartes)\n')
        f.write('\n'.join(rows) + '\n')
    print(f'nreal-cases: {len(rows)} cases, both counts equal on each')


if __name__ == '__main__':
    main()
