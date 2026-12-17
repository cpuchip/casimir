#!/usr/bin/env python3
"""CAS 057 letters: at random letter values where every printed row holds, each answer satisfies the typed equation and
the scan finds no root the answers miss. python3 work/057-lettercheck.py build/casim N"""
import sys, re, random, collections, subprocess
import importlib.util, os
_s = importlib.util.spec_from_file_location('eqcheck', os.path.join(os.path.dirname(os.path.abspath(__file__)), '057-eqcheck.py'))
Q = importlib.util.module_from_spec(_s); _s.loader.exec_module(Q)
from decimal import Decimal as D
C, N = sys.argv[1], int(sys.argv[2])
FORMULAS = ['1÷F=1÷U+1÷V @V', '1÷F=1÷U+1÷V @U', 'V=I×R÷(R+S) @R', 'T=2×π×SQRT(L÷G) @L', 'T=2×π×SQRT(L÷G) @G',
 'V=U×EXP(-T÷(R×C)) @T', 'D=SQRT(X^2+Y^2) @X', 'SQRT(X+A)=B @X', 'ABS(X-A)=B @X', 'A×EXP(K×X)=B @X', 'Y=LN(X+A) @X',
 'F=G×M×N÷R^2 @R', 'V=SQRT(2×G×H) @H', 'LOG(X)=A @X', 'A÷X+B÷X^2=0 @X', '(X-A)÷(X-B)=2 @X', 'SQRT(X)+A=B @X',
 'X÷A=B÷X @X', 'Q=M×L÷(T-S) @T', '1÷(X-A)=B @X', 'X÷A+X÷B=1 @X', 'P=A×EXP(R×T) @T', 'P=A×EXP(R×T) @R', 'Y=A×B^X @X',
 'N=N0×2^(-T÷H) @T', 'Y=A×LN(B×X) @X', 'E=M×C^2÷SQRT(1-V^2÷C^2) @V', 'K=SQRT(A^2-X^2) @X', 'ABS(2×X-A)=B @X',
 'LN(X)+LN(A)=B @X', 'S=A÷(1-R) @R', 'F=K×Q×P÷D^2 @D', 'Z=SQRT(R^2+(W×L-1÷(W×C))^2) @R', 'Y=EXP(X)+A @X', 'A=P×(1+R)^2 @R']
def gen(r):
    a, b = r.randint(1, 5), r.randint(-4, 4)
    return r.choice([lambda: f'SQRT({a}×X+A)=B @X', lambda: f'A÷(X+{a})=B @X', lambda: f'EXP({a}×X)=A @X', lambda: f'ABS(X+A)={a} @X',
                     lambda: f'LN(A×X)={b} @X', lambda: f'X÷(X-A)={a} @X', lambda: f'{a}^X=A @X', lambda: f'SQRT(X)=A×{a} @X',
                     lambda: f'1÷X+1÷A={a} @X', lambda: f'A×SQRT(X+{a})=B @X'])()
def rows_hold(rows, env):
    for row in rows:
        m = re.match(r'(.+?)(≠|≥|≤|>|<)(.+)$', row)
        if not m: return None
        try: l, r = Q.ev(Q.parse(m.group(1)), env), Q.ev(Q.parse(m.group(3)), env)
        except Exception: return False
        o, d = m.group(2), l - r
        tol = D(10) ** -30
        if not {'≠': abs(d) > tol, '≥': d >= -tol, '≤': d <= tol, '>': d > tol, '<': d < -tol}[o]: return False
    return True
tot = collections.Counter(); r = random.Random(57)
cases = FORMULAS + [gen(r) for _ in range(N)]
for f in cases:
    eq, v = f.rsplit(' @', 1)
    out = subprocess.run([C, 'solve', eq, v, 'RAD'], capture_output=True, text=True).stdout.strip()
    if out.startswith('NO SOLUTION') and ';' not in out: out = 'SOLVED: '       # no answer and no row: every point is checked
    if not out.startswith('SOLVED'):
        tot['refused ' + out.split()[0]] += 1
        print('  refused', f, '->', out); continue
    parts = [p for p in out.split(': ', 1)[1].split('; ') if p]
    ans = [p.split('=', 1)[1] for p in parts if p.startswith(v + '=')]
    rows = [p for p in parts if not p.startswith(v + '=')]
    letters = sorted(set(re.findall(r'(?<![A-Z])[A-Z](?![A-Z(])', eq)) - {v})
    tested = 0; verdict = 'ok'
    for k in range(60):
        env = {L: D(r.choice([1, -1]) * r.randint(1, 40)) / D(r.randint(1, 9)) for L in letters}
        h = rows_hold(rows, env)
        if h is None: verdict = 'row?'; break
        if not h: continue
        tested += 1
        try: vals = [Q.ev(Q.parse(x), env) for x in ans]
        except Exception: verdict = 'answer has no value where its rows hold'; break
        a = Q.parse(eq)
        if not all(Q.good(a, v, x, env) for x in vals): verdict = 'WRONG at ' + str({k2: str(x) for k2, x in env.items()}); break
        miss = [z for z in Q.scan(a, v, env) if Q.near_ok(a, v, z, env) and not any(abs(z - x) < D(10) ** -5 * (1 + abs(x)) for x in vals)]
        if miss: verdict = 'MISSED %s at %s' % (str(miss[0])[:14], {k2: str(x) for k2, x in env.items()}); break
        if tested >= 12: break
    tot[verdict.split()[0] + (' untested' if not tested and verdict == 'ok' else '')] += 1
    if verdict != 'ok' or not tested: print(' ', verdict, f, '->', out[:150])
print(dict(tot))
