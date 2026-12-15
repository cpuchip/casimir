#!/usr/bin/env python3
"""CAS 056 prototype, checked by property: each page's λ and vectors parsed into Q(√s), then (A-λI)v = 0 exactly, the
count = n - rank(A-λI), the vectors' first nonzero entries 1 at distinct places where the others are 0, and λ a root of
det(X·I-A) worked by cofactors. Controls: one entry changed per page must fail.
Run from the tree: python3 work/056-vcheck.py build/casim 60"""
import random, re, subprocess, sys
from fractions import Fraction as F
g = {}; exec(open('work/056-classes.py').read(), g); CLASSES, text = g['CLASSES'], g['text']
class Q:
    s = 0
    def __init__(s_, u, w=0): s_.u, s_.w = F(u), F(w)
    def _c(o): return o if isinstance(o, Q) else Q(o)
    def __add__(a, b): b = Q._c(b); return Q(a.u + b.u, a.w + b.w)
    __radd__ = __add__
    def __neg__(a): return Q(-a.u, -a.w)
    def __sub__(a, b): return a + (-Q._c(b))
    def __rsub__(a, b): return Q._c(b) - a
    def __mul__(a, b): b = Q._c(b); return Q(a.u * b.u + Q.s * a.w * b.w, a.u * b.w + a.w * b.u)
    __rmul__ = __mul__
    def inv(a):
        n = a.u * a.u - Q.s * a.w * a.w; assert n != 0; return Q(a.u / n, -a.w / n)
    def __truediv__(a, b): return a * Q._c(b).inv()
    def __rtruediv__(a, b): return Q._c(b) * a.inv()
    def z(a): return a.u == 0 and a.w == 0
    def __eq__(a, b): b = Q._c(b); return a.u == b.u and a.w == b.w
def num(t):
    t = re.sub(r'SQRT\((\d+)\)×0i1', 'T', t); t = re.sub(r'SQRT\((\d+)\)', 'T', t); t = t.replace('0i1', 'T')
    t = t.replace('÷', '/').replace('×', '*')
    return eval(t, {'T': Q(0, 1)}) if 'T' in t else Q(eval(re.sub(r'(\d+)', r'F(\1)', t), {'F': F}))
def field(lam):
    m = re.search(r'SQRT\((\d+)\)', lam)
    if m: return -int(m.group(1)) if '0i1' in lam else int(m.group(1))
    return -1 if '0i1' in lam else 0
def rank(M):
    M = [r[:] for r in M]; n, m = len(M), len(M[0]); rk = 0
    for c in range(m):
        p = next((i for i in range(rk, n) if not Q._c(M[i][c]).z()), None)
        if p is None: continue
        M[rk], M[p] = M[p], M[rk]; k = Q._c(M[rk][c]).inv(); M[rk] = [k * x for x in M[rk]]
        for i in range(n):
            if i != rk and not Q._c(M[i][c]).z():
                f = M[i][c]; M[i] = [a - f * b for a, b in zip(M[i], M[rk])]
        rk += 1
    return rk
def det(M):
    if len(M) == 1: return Q._c(M[0][0])
    return sum(((-1) ** j) * M[0][j] * det([r[:j] + r[j + 1:] for r in M[1:]]) for j in range(len(M)) if not Q._c(M[0][j]).z()) or Q(0)
def vecs(t): return [[num(e) for e in re.findall(r'\[([^\[\]]+)\]', v)] for v in re.findall(r'\[(?:\[[^\[\]]+\],?)+\]', t)]
def check(A, page, ctl=False):
    m = re.match(r'X=(.*?)(?: \(MULT (\d+)\))?, (\d+) VECTORS?: (.*)$', page)
    if not m: return 'form'
    lam_t, g = m.group(1), int(m.group(3)); Q.s = field(lam_t); lam = num(lam_t); V = vecs(m.group(4)); n = len(A)
    if ctl: V[0][-1] = V[0][-1] + 1
    B = [[Q(A[i][j]) - (lam if i == j else 0) for j in range(n)] for i in range(n)]
    if not det(B).z(): return 'not a root'
    if len(V) != g or g != n - rank(B): return 'count'
    if any(len(v) != n for v in V) or rank([list(v) for v in V]) != g: return 'independence'
    lead = []
    for v in V:
        k = next(i for i, x in enumerate(v) if not x.z())
        if not v[k] == 1: return 'not 1'
        lead.append(k)
    if len(set(lead)) != g or any(not V[a][lead[b]].z() for a in range(g) for b in range(g) if a != b): return 'echelon'
    for v in V:
        for i in range(n):
            if not sum((B[i][j] * v[j] for j in range(n)), Q(0)).z(): return 'not a vector'
    return 'ok'
C = sys.argv[1]; N = int(sys.argv[2]); res = {}
for name, gen, ns in CLASSES:
    for n in ns:
        r = random.Random(777 + n + len(name))
        for _ in range(N):
            A = gen(n, r)
            for cx in (False, True):
                o = subprocess.run([C] + (['--complex'] if cx else []) + ['steps', 'matrix', 'EIGENVECTORS(' + text(A) + ')', 'X', 'RAD'], capture_output=True, text=True).stdout.splitlines()
                for l in o[1:]:
                    p = l.split(': ', 1)[1]
                    for ctl in (False, True):
                        k = ('control ' if ctl else '') + check(A, p, ctl); res[k] = res.get(k, 0) + 1
                        if (k != 'ok') != ctl: print('FAIL', k, text(A), cx, p)
print(res)
