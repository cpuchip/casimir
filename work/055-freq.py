#!/usr/bin/env python3
"""freq.py N LO HI SEED: random n×n integer matrices (n 2..4, entries LO..HI), each characteristic polynomial det(XI-A)
worked exactly (Faddeev-LeVerrier in Fractions), then casim's own solve on it, real and --complex; counts each outcome.
A measurement for CAS 055's blueprint; casim's CLI is the oracle of what solve answers today."""
import random, subprocess, sys, collections
from fractions import Fraction as F
CLI = 'build/casim'

def charpoly(A):
    n = len(A); I = [[F(int(i == j)) for j in range(n)] for i in range(n)]
    M = [[F(0)] * n for _ in range(n)]; c = [F(1)]          # c[k]: coefficient of X^(n-k)
    for k in range(1, n + 1):
        M = [[sum(F(A[i][t]) * M[t][j] for t in range(n)) + c[-1] * I[i][j] for j in range(n)] for i in range(n)]
        AM = [[sum(F(A[i][t]) * M[t][j] for t in range(n)) for j in range(n)] for i in range(n)]
        c.append(-sum(AM[i][i] for i in range(n)) / k)
    assert all(x.denominator == 1 for x in c)
    return [int(x) for x in c]

def text(c):
    n = len(c) - 1; s = ''
    for k, a in enumerate(c):
        if a == 0: continue
        p = n - k; sg = '-' if a < 0 else ('+' if s else ''); a = abs(a)
        mon = '' if p == 0 else ('X' if p == 1 else f'X^{p}')
        body = str(a) if p == 0 else (mon if a == 1 else f'{a}×{mon}')
        s += sg + body
    return s or '0'

def kind(out):
    head = out.split(':')[0].split(';')[0].strip()
    if head.startswith('SOLVED'): return 'SOLVED, CPLX' if 'CPLX' in head else 'SOLVED'
    return head.split(',')[0] + (', ' + head.split(',')[1].strip() if head.startswith('PARTIAL') else '')

def run(args):
    return subprocess.run([CLI, '--arena', '16384'] + args, capture_output=True, text=True).stdout.strip().split('\n')[0]

N, LO, HI, SEED = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
rnd = random.Random(SEED)
for n in (2, 3, 4):
    real, cplx, both = collections.Counter(), collections.Counter(), collections.Counter()
    for _ in range(N):
        A = [[rnd.randint(LO, HI) for _ in range(n)] for _ in range(n)]
        p = text(charpoly(A))
        r = kind(run(['solve', p, 'X', 'RAD'])); c = kind(run(['--complex', 'solve', p, 'X', 'RAD']))
        real[r] += 1; cplx[c] += 1; both[(r, c)] += 1
    print(f'n={n}, {N} matrices, entries {LO}..{HI}')
    print('  real:     ', dict(real.most_common()))
    print('  --complex:', dict(cplx.most_common()))
