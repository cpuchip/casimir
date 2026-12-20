#!/usr/bin/env python3
"""CAS 061 (work/061-status.md): the cases tests/nrcheck_check.c holds ip_nreal's second count to (pos, the distinct
roots in (0, ∞)), written to tests/npos-cases.txt. Each is an integer polynomial within solve's bound (|a_i| <= 10^7)
and its number of distinct roots above 0, counted two ways that share nothing with casim or each other: the counts of
scripts/nreal-cases.py (Sturm's chain over fractions, and Descartes' rule with bisection) of all real roots of p(s^2)
with p's factor t^m taken out first, halved (p(s^2)'s real roots are ±√t for each root t > 0 of p, and none is 0). A
case is written only where the two agree; any disagreement stops the script. A fifth of the cases carry a factor t or
t^2, which the count must take out (a root at 0 isn't above 0). One line a case: the count, the degree, then a_0 .. a_n.
    scripts/npos-cases.py [seed]        (default 61)"""
import importlib.util, math, os, random, sys
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location('nreal_cases', os.path.join(here, 'scripts', 'nreal-cases.py'))
nr = importlib.util.module_from_spec(spec); spec.loader.exec_module(nr)
BOUND, DEG = nr.BOUND, 12


def npos(p, count):
    m = 0
    while p[m] == 0: m += 1
    q = p[m:]
    if len(q) < 2: return 0
    s = [0] * (2 * len(q) - 1)
    for i, x in enumerate(q): s[2 * i] = x
    n = count(s)
    assert n % 2 == 0, (p, n)
    return n // 2


def cases(seed):
    r = random.Random(f'npos{seed}')
    R = lambda k: r.randint(-k, k)
    out = []
    def keep(p, why):
        p = nr.trim(p)
        if len(p) - 1 > DEG or len(p) - next(i for i, x in enumerate(p) if x) < 2: return   # nothing left without t^m
        g = 0
        for x in p: g = math.gcd(g, x)
        p = [x // g for x in p]
        if p[-1] < 0: p = [-x for x in p]
        if max(abs(x) for x in p) <= BOUND: out.append((why, p))
    def rootless():
        b = R(20); return [b * b + r.randint(1, 30), 2 * b, 1]
    for why, p in nr.cases(seed):                   # CAS 059's cases, the same shapes, a fifth times t or t^2
        if r.random() < 0.2 and len(p) - 1 <= DEG - 2: p = [0] * r.choice([1, 2]) + p
        keep(p, why)
    for _ in range(300):                            # real roots, all below 0: (t + a) factors times rootless quadratics
        p = [r.randint(1, 50), 1]
        for _ in range(r.choice([0, 1, 2])): p = nr.mul(p, rootless())
        for _ in range(r.choice([0, 1, 2])): p = nr.mul(p, [r.randint(1, 50), r.choice([1, 2, 3])])
        keep(p, 'negative roots')
        keep(nr.mul(p, [-r.randint(1, 50), 1]), 'negative roots, one positive')
        keep(nr.mul(p, nr.mul([-1, 1], [-1, 1])), 'negative roots, a double at 1')
        keep(nr.mul(p, [-1, 997]), 'negative roots, one near 0')
        keep([0] + p, 'negative roots, one at 0')
        keep([0, 0] + nr.mul(p, [-r.randint(1, 9), 1]), 'a double at 0, one positive')
    for _ in range(300):                            # odd degrees, 3 to 11, small and large coefficients
        n = r.choice([3, 5, 7, 9, 11]); k = r.choice([9, 1000, BOUND])
        keep([R(k) or 1 for _ in range(n)] + [r.randint(1, k)], 'odd')
    return out


def main():
    seed = int(sys.argv[1]) if len(sys.argv) > 1 else 61
    rows, seen = [], set()
    for why, p in cases(seed):
        if tuple(p) in seen: continue
        seen.add(tuple(p))
        a, b = npos(p, nr.sturm), npos(p, nr.descartes)
        if a != b: sys.exit(f'npos-cases: the two counts differ on {p} ({why}): Sturm {a}, Descartes {b}')
        rows.append(f'{a} {len(p) - 1} ' + ' '.join(map(str, p)))
    with open(os.path.join(here, 'tests', 'npos-cases.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(f'# scripts/npos-cases.py {seed}: count of roots above 0, degree, a_0 .. a_n (each count by Sturm and by '
                f'Descartes on p(s^2))\n')
        f.write('\n'.join(rows) + '\n')
    print(f'npos-cases: {len(rows)} cases, both counts equal on each')


if __name__ == '__main__':
    main()
