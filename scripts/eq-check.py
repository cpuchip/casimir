#!/usr/bin/env python3
"""CAS 057 (make check; work/057-equations.md §8): solve's answers to the equations it used to refuse, judged by a path
that shares nothing with casim. The text is parsed and evaluated here (110-digit decimals, and floats for the scan).
Every printed answer must satisfy the equation as typed and lie in its domain; a line that claims all of them (SOLVED,
NO SOLUTION, NO REAL ROOTS, EVERY X) must miss no root the scan finds. Ten classes of seeded equations (root
quartics is CAS 059's: a root line whose squared polynomial may have no real root, NO SOLUTION then), judged at the
calculator's 16,384 B; at the command line's 8,800 B the same line or NO_ROOM (h057's ruling 4); the same line in DEG,
under models 33 and STU, and with the complex bit where the line isn't a rational equation's (§4: the bit reaches those
only, and only they print NO REAL ROOTS or n CPLX; CAS 062 adds LN, LOG, SQRT and half powers, judged with the bit
by its census and h062, and CAS 063 every fractional power (an odd root's complex t, counted left), by h063; so they're
left out of this comparison; CAS 067: an EVERY X that a complex X breaks is refused with it). Its controls: an answer added to SOLVED lines and one taken away, each judged wrong or missed.
    scripts/eq-check.py [N] [seed]      N equations a class (default 40), seed 57"""
import os, sys, re, math, cmath, random, subprocess, collections
from decimal import Decimal as D, getcontext, InvalidOperation, Overflow, DivisionByZero
getcontext().prec = 110
getcontext().Emax = 999999; getcontext().Emin = -999999
EPS = D(10) ** -42
class NV(Exception): pass
TOK = re.compile(r'\s*(LN|LOG|EXP|ALOG|SQRT|ABS|SQ|INV|\d+\.?\d*|\.\d+|π|[A-Z]|[-+×÷^()=])')
def parse(t):
    toks, i = [], 0
    while i < len(t):
        m = TOK.match(t, i)
        if not m: raise ValueError('token ' + t[i:i+8] + ' in ' + t)
        toks.append(m.group(1)); i = m.end()
    pos = [0]
    def pk(): return toks[pos[0]] if pos[0] < len(toks) else None
    def nx(): pos[0] += 1; return toks[pos[0]-1]
    def eq():
        a = sm()
        if pk() == '=': nx(); return ('-', a, sm())
        return a
    def sm():
        neg = False
        if pk() == '-': nx(); neg = True
        a = pr()
        if neg: a = ('neg', a)
        while pk() in ('+', '-'): o = nx(); a = (o, a, pr())
        return a
    def pr():
        a = pw()
        while pk() in ('×', '÷'): o = nx(); a = (o, a, pw())
        return a
    def pw():
        a = at()
        while pk() == '^': nx(); a = ('^', a, at())
        return a
    def at():
        k = nx()
        if k == '(' : a = sm(); assert nx() == ')'; return a
        if k == '-': return ('neg', pw())
        if k == 'π': return ('pi',)
        if re.match(r'[\d.]', k): return ('n', k)
        if len(k) == 1 and k.isalpha() : return ('v', k)
        assert nx() == '('; a = sm(); assert nx() == ')'; return ('f', k, a)
    a = eq(); assert pos[0] == len(toks), t
    return a
PI = D('3.14159265358979323846264338327950288419716939937510582097494459230781640628620899862803')
def dpow(a, b):
    r = b.to_integral_value()
    if abs(b - r) < EPS:
        n = int(r)
        if abs(a) < EPS:
            if n < 0: raise NV
            return D(1) if n == 0 else D(0)
        if abs(n) > 100000: raise NV
        return a ** n
    if a < -EPS: raise NV
    if a < EPS:
        if b < 0: raise NV
        return D(0)
    return (b * a.ln()).exp()
def ev(a, env):
    k = a[0]
    if k == 'n': return D(a[1])
    if k == 'v': return env[a[1]]
    if k == 'pi': return PI
    if k == 'neg': return -ev(a[1], env)
    if k == 'f':
        x, f = ev(a[2], env), a[1]
        if f == 'ABS': return abs(x)
        if f == 'SQ': return x * x
        if f == 'SQRT':
            if x < -EPS: raise NV
            return D(0) if x < EPS * EPS else x.sqrt()
        if f in ('LN', 'LOG'):
            if x < EPS: raise NV
            return x.ln() if f == 'LN' else x.log10()
        if f == 'INV':
            if abs(x) < EPS: raise NV
            return 1 / x
        if abs(x) > 200000: raise NV
        return x.exp() if f == 'EXP' else D(10) ** x
    x, y = ev(a[1], env), ev(a[2], env)
    if k == '+': return x + y
    if k == '-': return x - y
    if k == '×': return x * y
    if k == '÷':
        if abs(y) < EPS: raise NV
        return x / y
    return dpow(x, y)
def mag(a, env):                    # the size of the terms, for a relative test
    if a[0] in '+-' and len(a) == 3: return mag(a[1], env) + mag(a[2], env)
    return abs(ev(a, env))
def fpow(a, b):
    r = round(b)
    if abs(b - r) < 1e-13: 
        if a == 0 and r < 0: raise NV
        return a ** r
    if a < 0 or (a == 0 and b < 0): raise NV
    return a ** b
def py(a):
    k = a[0]
    if k == 'n': return '(' + a[1].lstrip('0').rstrip('.') + '+0.0)' if a[1].strip('0.') else '0.0'
    if k == 'v': return a[1]
    if k == 'pi': return 'math.pi'
    if k == 'neg': return f'(-{py(a[1])})'
    if k == 'f': return {'LN':'math.log','LOG':'math.log10','EXP':'math.exp','ALOG':'_al','SQRT':'math.sqrt','ABS':'abs','SQ':'_sq','INV':'_iv'}[a[1]] + f'({py(a[2])})'
    if k == '^': return f'_pw({py(a[1])},{py(a[2])})'
    return f"({py(a[1])}{ {'+':'+','-':'-','×':'*','÷':'/'}[k]}{py(a[2])})"
ENV = {'math': math, '_pw': fpow, '_al': lambda x: 10.0 ** x, '_sq': lambda x: x * x, '_iv': lambda x: 1 / x, 'abs': abs}
def ffun(a, v, env={}):
    g = dict(ENV); g.update(env)
    f = eval(f'lambda {v}: {py(a)}', g)
    def h(x):
        try:
            y = f(x)
            return y if isinstance(y, float) and y == y and abs(y) < 1e300 else (float(y) if isinstance(y, int) else None)
        except (NV, ValueError, ZeroDivisionError, OverflowError): return None
    return h
CENV = {'math': type('M', (), {'log': cmath.log, 'log10': cmath.log10, 'exp': cmath.exp, 'sqrt': cmath.sqrt, 'pi': math.pi}),
        '_pw': lambda a, b: a ** b, '_al': lambda x: 10.0 ** x, '_sq': lambda x: x * x, '_iv': lambda x: 1 / x, 'abs': abs}
CGRID = [complex(a / 4 + .1, b / 4 + .05) for a in range(-14, 15) for b in range(-14, 15)]
def cx_false(eq, v='X'):                        # CAS 067: a complex X where both sides have a value and differ, or None
    f, g = (eval(f'lambda {v}: {py(parse(t))}', dict(CENV)) for t in eq.split('='))
    for z in CGRID:
        try: a, b = f(z), g(z)
        except (ValueError, ZeroDivisionError, OverflowError): continue
        if abs(a - b) > 1e-9 * (1 + abs(a) + abs(b)): return z
    return None
def cx_roots(eq, v='X'):                        # CAS 066: complex roots of an EXP line, by Newton from a grid of starts
    f, g = (eval(f'lambda {v}: {py(parse(t))}', dict(CENV)) for t in eq.split('='))
    h = lambda z: f(z) - g(z)
    R = []
    for s in (complex(a, b + .3) for a in (-6, -3, -1, 0, 1, 2, 4, 7) for b in (-9, -6, -4, -2, 0, 2, 4, 6, 9)):
        z = s
        try:
            for _ in range(60):
                step = 2e-6 * h(z) / (h(z + 1e-6) - h(z - 1e-6))        # e^z alone near -∞ steps by 1: no root there
                z -= step
                if abs(step) < 1e-11 * (1 + abs(z)): break
        except (ValueError, ZeroDivisionError, OverflowError): continue
        if abs(step) < 1e-9 and abs(z) < 40 and not any(abs(z - r) < 1e-6 for r in R): R.append(z)
    return R
def cx_rows(out, ks, v='X'):                    # its rows' values, a list each, a family's for the K in ks
    L = out.split(': ', 1)[1].split('; ') if ': ' in out else []
    F = [eval(f'lambda K, I: {py(parse(r.split("=", 1)[1].replace("0i1", "I")))}', dict(CENV)) for r in L if r.startswith(v + '=')]
    return [sorted({complex(f(float(k), 1j)) for k in ks}, key=lambda z: z.imag) for f in F]
def cx_judge(eq, out, o2, v='X'):               # CAS 066: o2, the line with the bit, against out, without it; None where it's right
    L = o2.split('; ')
    fam = any('K' in r for r in L[:-1]) or L[-1] == 'K INTEGER'
    U = re.findall(r'(EXP|ALOG|\(1÷2\)\^|\d+\^)\(((?:[^()]|\([^()]*\))*)\)', eq)        # each EXP's base and exponent
    plain = len({b for b, u in U}) == 1 and not any('X^2' in u or 'SQRT' in u for b, u in U)
    if fam:
        if L[-1] != 'K INTEGER' or not any('K' in r for r in L[:-1]) or 'INTEGER' in o2[:-7]: return 'its K row'
        f, g = (eval(f'lambda {v}: {py(parse(t))}', dict(CENV)) for t in eq.split('='))
        for row in cx_rows(o2, range(-3, 4)):
            for z in row:
                a, b = f(z), g(z)
                if abs(a - b) > 1e-8 * (1 + abs(a) + abs(b)): return f'not a root: {z}'
    elif o2 not in (out, 'NOT_POLYNOMIAL'): return 'no family, and not the line without the bit'
    if o2.startswith('PARTIAL') or (o2.startswith('SOLVED') and not fam and not plain): return None     # real answers only, by rule
    have = [z for row in cx_rows(o2, range(-90, 91)) for z in row] if o2 != 'NOT_POLYNOMIAL' else []
    real = [z for row in cx_rows(out, (0,)) for z in row] if out.startswith('SOLVED') else []
    lost = [z for z in real + cx_roots(eq) if not any(abs(z - w) < 1e-6 * (1 + abs(z)) for w in have)]
    if o2 == 'NOT_POLYNOMIAL': return None if lost and not real and not plain else 'refused, and it needn\'t be'
    return f'without the root {lost[0]}' if lost else None
GRID = [i * 0.0137 - 31.003 for i in range(4526)] + [s * 31 * 1.03 ** i for i in range(350) for s in (1, -1)] + [s * 1.1 ** -i * 0.0137 for i in range(1, 60) for s in (1, -1)]
GRID.sort()
def val(a, v, x, env):
    e = dict(env); e[v] = x
    try: return ev(a, e)
    except (NV, InvalidOperation, Overflow, DivisionByZero): return None
def good(a, v, x, env):
    f = val(a, v, x, env)
    if f is None: return False
    e = dict(env); e[v] = x
    return abs(f) <= D(10) ** -38 * (1 + mag(a, e))
def scan(a, v, env):
    """real roots the typed text has on the grid: sign changes, domain edges, touching minima"""
    h = ffun(a, v, {k: float(x) for k, x in env.items()}); Y = [h(x) for x in GRID]; out = []
    def dv(x): return val(a, v, x, env)
    def zero(x):
        f = dv(x)
        return f is not None and abs(f) < D(10) ** -14
    for i in range(len(GRID) - 1):
        x0, x1, y0, y1 = GRID[i], GRID[i+1], Y[i], Y[i+1]
        if y0 == 0: out.append(D(x0)); continue
        if (y0 is None) != (y1 is None):                        # a domain edge
            lo, hi = (D(x0), D(x1)) if y0 is not None else (D(x1), D(x0))
            for _ in range(300):
                m = (lo + hi) / 2
                if dv(m) is None: hi = m
                else: lo = m
            for c in (lo, hi, ):
                f = dv(c)
                if f is not None and abs(f) < D(10) ** -12 and near_ok(a, v, c, env): out.append(c)
            # a sign change beside the edge
            yl = dv(lo); ys = dv(D(x0) if y0 is not None else D(x1))
            if yl is not None and ys is not None and yl * ys < 0:
                p, q = (D(x0) if y0 is not None else D(x1)), lo
                r = bis(dv, p, q)
                if r is not None: out.append(r)
            continue
        if y0 is None: continue
        if y0 * y1 < 0:
            r = bis(dv, D(x0), D(x1))
            if r is not None: out.append(r)
        elif 0 < i and Y[i-1] is not None and abs(y0) <= abs(Y[i-1]) and abs(y0) <= abs(y1):     # |f|'s local minimum
            lo, hi = GRID[i-1], x1
            for _ in range(90):
                m1, m2 = lo + (hi-lo) * .382, lo + (hi-lo) * .618
                f1, f2 = h(m1), h(m2)
                if f1 is None or f2 is None: break
                if abs(f1) < abs(f2): hi = m2
                else: lo = m1
            m = (lo + hi) / 2; f = h(m)
            if f is not None and abs(f) < 1e-11 * (1 + abs(y0)):          # a touching root: found again in decimals
                p, q = D(m) - D(10) ** -6 * (1 + abs(D(m))), D(m) + D(10) ** -6 * (1 + abs(D(m)))
                for _ in range(260):
                    m1, m2 = p + (q - p) * D('0.382'), p + (q - p) * D('0.618')
                    f1, f2 = dv(m1), dv(m2)
                    if f1 is None or f2 is None: break
                    if abs(f1) < abs(f2): q = m2
                    else: p = m1
                out.append((p + q) / 2)
            elif f is not None and f * y0 < 0:
                for p, q in ((GRID[i-1], m), (m, x1)):
                    r = bis(dv, D(p), D(q))
                    if r is not None: out.append(r)
    return out
def open_tight(a, env):
    """an open condition (LN's, LOG's, a divisor's, a negative power's, EXP's range) holds only just at this point:
    the typed text has no value at the edge itself, so a small value here is a limit, not a root"""
    k = a[0]
    try:
        if k == 'f':
            x = ev(a[2], env)
            if a[1] in ('LN', 'LOG', 'INV') and abs(x) < D(10) ** -30: return True
            if a[1] in ('EXP', 'ALOG') and abs(x) > 199000: return True
            return open_tight(a[2], env)
        if k == 'neg': return open_tight(a[1], env)
        if k in '+-×÷^' and len(a) == 3:
            if k == '÷' and abs(ev(a[2], env)) < D(10) ** -30: return True
            if k == '^' and abs(ev(a[1], env)) < D(10) ** -30 and ev(a[2], env) < 0: return True
            return open_tight(a[1], env) or open_tight(a[2], env)
    except (NV, InvalidOperation, Overflow, DivisionByZero): return True
    return False
def near_ok(a, v, c, env):      # small beside its neighbours a step away (2^X underflows far out, and is as small there)
    f = val(a, v, c, env)
    if f is None: return False
    d = D(10) ** -8 * (1 + abs(c)); nb = [abs(y) for y in (val(a, v, c - d, env), val(a, v, c + d, env)) if y is not None]
    e = dict(env); e[v] = c
    return bool(nb) and max(nb) > 0 and abs(f) <= D(10) ** -9 * max(nb) and not open_tight(a, e)
def bis(dv, p, q):
    fp, fq = dv(p), dv(q)
    if fp is None or fq is None or fp * fq > 0: return None
    if fp == 0 or fq == 0: return p if fp == 0 else q       # a root on the grid, where the float isn't 0 (X=-1 in 1÷(1+1÷(3×X)))
    for _ in range(110):
        m = (p + q) / 2; f = dv(m)
        if f is None: return None
        if f == 0: return m
        if f * fp < 0: q = m
        else: p, fp = m, f
    f = dv(p)
    return p if f is not None and abs(f) < D(10) ** -12 else None       # a pole changes sign too
def line(C, eq, v='X', arena='16384', cx=False, ang='RAD'):
    p = subprocess.run([C] + (['--complex'] if cx else []) + ['--arena', arena, 'solve', eq, v, ang], capture_output=True, text=True)
    if p.returncode < 0: return 'CRASH %d' % p.returncode
    return (p.stdout.strip() or p.stderr.strip())
def identity(a, v, env):                        # 0 at every grid point where it has a value, relative to its terms
    xs = [D(x) for x in GRID[::37] if val(a, v, D(x), env) is not None]
    return len(xs) >= 5 and all(good(a, v, x, env) for x in xs)


def judge(eq, out, v='X', env={}):
    """(verdict, detail): ok, refused, wrong, missed"""
    a = parse(eq)
    st = out.split(':')[0]
    if not re.match(r'SOLVED|NO SOLUTION|NO REAL ROOTS|EVERY|PARTIAL', out): return 'refused', st.split()[0]
    if st.startswith('EVERY'):
        bad = [x for x in GRID[::37] if val(a, v, D(x), env) is not None and not good(a, v, D(x), env)]
        return ('wrong', 'EVERY, not at %s' % bad[0]) if bad else ('ok', 'EVERY')
    if not st.startswith('PARTIAL') and identity(a, v, env):    # 0 wherever it has a value: no sign change to scan for
        return 'wrong', 'an identity, not EVERY'
    ans = []
    for part in (out.split(': ', 1)[1].split('; ') if ': ' in out else []):
        m = re.match(v + r'=(.*?)( \(MULT \d+\))?$', part)
        if not m: continue                                      # a condition row
        x = ev(parse(m.group(1)), env); ans.append(x)
        if not good(a, v, x, env): return 'wrong', part
    for i in range(len(ans)):
        for j in range(i):
            if abs(ans[i] - ans[j]) < D(10) ** -30: return 'wrong', 'twice ' + str(ans[i])[:12]
    if not env and ans != sorted(ans): return 'wrong', 'order'
    if st.startswith('PARTIAL'): return 'ok', 'PARTIAL'
    for r in scan(a, v, env):
        if not near_ok(a, v, r, env): continue
        if not any(abs(r - x) < D(10) ** -5 * (1 + abs(x)) for x in ans): return 'missed', str(r)[:20]
    return 'ok', re.sub(r', \d+ CPLX', '', st)

# ---- the classes ----
def lin(r, k=6):
    a = r.choice([1, 1, 1, 2, 3, -1, -2]); b = r.randint(-k, k)
    s = {1: 'X', -1: '-X'}.get(a, f'{a}×X')
    return s + (f'+{b}' if b > 0 else f'{b}' if b < 0 else '')
def quad(r, k=5):
    b, c = r.randint(-k, k), r.randint(-k, k)
    return 'X^2' + (f'{b:+}×X' if b else '') + (f'{c:+}' if c else '')
def num(r, k=6): return str(r.randint(-k, k)) if r.random() < .8 else f'{r.randint(1, 9)}÷{r.randint(2, 5)}'
def side(r): return r.choice([num, num, lin, lin])(r)
def rat1(r): return f'{r.choice([num, lin])(r)}'
def par(s): return f'({s})'
def times(r):                                   # (a1 X + b1)(a2 X + b2) expanded, and the second factor: canon can't fold
    a1, b1, a2, b2 = r.choice([1, 2, 3]), r.randint(-5, 5), r.choice([1, 1, 2]), r.choice([i for i in range(-5, 6) if i])
    c2, c1, c0 = a1 * a2, a1 * b2 + a2 * b1, b1 * b2
    t = f'{c2}×X^2' if c2 != 1 else 'X^2'
    t += (f'{c1:+}×X' if c1 not in (0, 1, -1) else '+X' if c1 == 1 else '-X' if c1 == -1 else '') + (f'{c0:+}' if c0 else '')
    l1 = (f'{a1}×X' if a1 != 1 else 'X') + (f'{b1:+}' if b1 else '')
    l2 = (f'{a2}×X' if a2 != 1 else 'X') + f'{b2:+}'
    return t, l1, l2
G = {
 'rational': lambda r: r.choice([
    lambda: f'{r.randint(1,5)}÷({lin(r)})+{r.randint(1,5)}÷({lin(r)})={num(r)}', lambda: f'({lin(r)})÷({lin(r)})={side(r)}',
    lambda: f'({quad(r)})÷({lin(r)})={side(r)}', lambda: f'({lin(r)})÷({quad(r)})={num(r)}',
    lambda: f'{r.randint(1,5)}÷({lin(r)})-{r.randint(1,5)}÷({lin(r)})=({lin(r)})÷({quad(r)})',
    lambda: f'X÷({lin(r)})+1÷(1+1÷({lin(r)}))={num(r)}', lambda: f'{num(r)}÷X^{r.randint(1,4)}={num(r)}'])(),
 'one root': lambda r: r.choice([
    lambda: f'SQRT({lin(r)})={side(r)}', lambda: f'SQRT({quad(r)})={side(r)}', lambda: f'({lin(r)})×SQRT({lin(r)})={num(r)}',
    lambda: f'X÷SQRT({lin(r)})={num(r)}', lambda: f'{r.randint(1,4)}÷SQRT({lin(r)})={side(r)}',
    lambda: f'X+{r.randint(1,5)}×SQRT({lin(r)})={num(r)}', lambda: f'SQRT({r.randint(1,5)}÷({lin(r)})+{r.randint(0,4)})={num(r)}'])(),
 'two roots': lambda r: r.choice([
    lambda: f'SQRT({lin(r)})+SQRT({lin(r)})={num(r)}', lambda: f'SQRT({lin(r)})-SQRT({lin(r)})={num(r)}',
    lambda: f'SQRT({lin(r)})=SQRT({lin(r)})+{num(r).lstrip("-")}', lambda: f'SQRT({r.randint(1,9)}+SQRT({lin(r)}))={num(r)}',
    lambda: f'SQRT(X+SQRT({lin(r)}))={side(r)}', lambda: f'SQRT({lin(r)})×SQRT({lin(r)})={num(r)}'])(),
 'ABS': lambda r: r.choice([
    lambda: f'ABS({lin(r)})={side(r)}', lambda: f'ABS({quad(r)})={side(r)}', lambda: f'ABS({lin(r)})=ABS({lin(r)})',
    lambda: f'ABS({lin(r)})+ABS({lin(r)})={num(r, 12)}', lambda: f'ABS(ABS({lin(r)})-{r.randint(1,6)})={num(r)}',
    lambda: f'X×ABS({lin(r)})={num(r)}', lambda: f'ABS({lin(r)})÷({lin(r)})={num(r)}', lambda: f'ABS(X)^2-{r.randint(1,6)}×ABS(X)+{r.randint(1,6)}=0',
    lambda: f'ABS({lin(r)})=SQRT({lin(r)})'])(),
 'expo': lambda r: (lambda b: r.choice([
    lambda: f'{b(lin(r))}={num(r, 30)}', lambda: f'{r.randint(2,5)}×{b(lin(r))}-{r.randint(1,9)}={num(r, 20)}',
    lambda: f'{b("2×X")}{r.randint(-6,6):+}×{b("X")}{r.randint(-8,8):+}=0', lambda: f'{b(quad(r))}={num(r)}',
    lambda: f'{b("X")}+{b("-X")}={num(r)}', lambda: f'({lin(r)})×{b("X")}=0', lambda: f'X^2×{b("X")}-{r.randint(1,9)}×{b("X")}=0',
    lambda: f'{b(lin(r))}={b(lin(r))}', lambda: f'{b("X+1")}+{b("X")}={num(r, 20)}', lambda: f'{b("SQRT(X)")}={num(r)}'])())(
        r.choice([lambda u: f'EXP({u})', lambda u: f'2^({u})', lambda u: f'{r.choice([3,4,5,8,10])}^({u})', lambda u: f'ALOG({u})', lambda u: f'(1÷2)^({u})'])),
 'identity': lambda r: (lambda t, l1, l2: r.choice([
    lambda: f'({t})÷({l2})={l1}', lambda: f'({t})÷({l1 if l1 != "X" else l2})={l2 if l1 != "X" else l1}',
    lambda: f'({t})÷({l2})-({l1})=0', lambda: f'({t})÷({l2})={l1}{r.choice([1, 2, -3]):+}',
    lambda: f'SQRT(({l1})^2)=ABS({l1})', lambda: f'ABS({l1})^2=({l1})^2', lambda: f'SQRT({l2})^2={l2}',
    lambda: f'EXP({l1})×EXP({l2})=EXP({l1}+{l2})', lambda: f'LN(EXP({l1}))={l1}', lambda: f'({t})÷({l2})=SQRT(({l1})^2)'])())(*times(r)),
 'two bases': lambda r: f'{r.choice([2,3,5,6])}^({lin(r,3)})={r.choice(["","2×","3×"])}{r.choice([2,3,7,9])}^({lin(r,3)})',
 'logs': lambda r: (lambda F: r.choice([
    lambda: f'{F}({lin(r)})={num(r, 3)}', lambda: f'{F}({lin(r)})+{F}({lin(r)})={r.choice([F+"("+str(r.randint(1,12))+")", num(r, 2)])}',
    lambda: f'{F}({lin(r)})-{F}({lin(r)})={F}({r.randint(1,9)})', lambda: f'{F}({quad(r)})={r.choice(["0", F+"(3)", "1"])}',
    lambda: f'{F}(X)^2{r.randint(-4,4):+}×{F}(X){r.randint(-4,4):+}=0', lambda: f'2×{F}({lin(r)})={F}({lin(r)})', lambda: f'({lin(r)})×{F}({lin(r)})=0',
    lambda: f'{F}({lin(r)})={F}({lin(r)})', lambda: f'{F}(ABS({lin(r)}))={num(r,2)}', lambda: f'{F}({F}(X))={num(r,1)}'])())(r.choice(['LN', 'LOG'])),
 'root quartics': lambda r: r.choice([
    lambda: f'SQRT({lin(r)})={quad(r)}', lambda: f'SQRT(X)=X^2{r.randint(-6,6):+}', lambda: f'SQRT({quad(r)})={quad(r)}',
    lambda: f'SQRT({lin(r)})=X^3{r.randint(-6,6):+}', lambda: f'SQRT(X+SQRT({lin(r)}))={lin(r)}',
    lambda: f'SQRT({lin(r)})+SQRT({lin(r)})={quad(r)}', lambda: f'ABS({lin(r)})=X^4{r.randint(-6,6):+}',
    lambda: f'X^(1÷2)={quad(r)}', lambda: f'({lin(r)})×SQRT({lin(r)})={quad(r)}'])(),
 'powers': lambda r: r.choice([
    lambda: f'X^({r.choice([1,2,3,4,5])}÷{r.choice([2,3,4,5])})={num(r)}', lambda: f'({lin(r)})^(1÷{r.choice([2,3,4])})={num(r)}',
    lambda: f'X^(2÷3){r.randint(-4,4):+}×X^(1÷3){r.randint(-6,6):+}=0', lambda: f'X{r.randint(-5,5):+}×SQRT(X){r.randint(-6,6):+}=0',
    lambda: f'X^(-1÷2)={num(r)}', lambda: f'({lin(r)})^(3÷2)={num(r, 30)}', lambda: f'SQRT(X^3)={num(r)}'])(),
}
def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    C = os.environ.get("CASIM_CLI") or os.path.join(here, "build", "casim")   # scripts/matrix-asan.sh: its ASan build
    N = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 57
    tot, failed, refused, solved, every, fams = collections.Counter(), 0, 0, [], [], []
    for name, g in G.items():
        r = random.Random(f"{name}{seed}")
        ct = collections.Counter()
        for _ in range(N):
            eq = g(r)
            out = line(C, eq)
            try:
                v, d = judge(eq, out)
            except Exception as x:                  # the checker's own failure is a failure, not a pass
                v, d = "checker", repr(x)
            why = []
            if v in ("wrong", "missed", "checker") or out.startswith("CRASH"):
                why.append(f"{v} {d}")
            small = line(C, eq, arena="8800")
            if small != out and small != "NO_ROOM":
                why.append(f"at 8,800 B {small!r}")
            for alt, args in (("DEG", dict(ang="DEG")), ("the bit", dict(cx=True))):
                if alt == "the bit" and (name == "rational" or out.startswith("NO REAL ROOTS") or "CPLX" in out):
                    continue                        # a rational equation's: solve's own path, which reads the bit
                if alt == "the bit" and re.search(r'LN\(|LOG\(|SQRT\(|÷\d+\)', eq if name != "expo" else re.sub("ALOG|\\(1÷2\\)", "", eq)):
                    continue                        # CAS 062, 063: the bit gives these complex answers (h062, h063)
                o2 = line(C, eq, **args)
                if alt == "the bit" and out.startswith("EVERY") and o2 in (out, "NOT_POLYNOMIAL"):
                    # CAS 067: EVERY X is every complex X there, so it's refused where a complex X breaks it, and only there
                    z = cx_false(eq)
                    refused += o2 != out
                    if (o2 != out) != (z is not None):
                        why.append(f"{alt}: {o2!r}, and " + (f"false at X={z}" if z is not None else "no complex X tried breaks it"))
                    continue
                if alt == "the bit" and name in ("expo", "two bases") and re.match("SOLVED|NO SOL|PARTIAL", out):
                    z = cx_judge(eq, out, o2)       # CAS 066: an EXP's families, judged at K -3 to 3 and by Newton's roots
                    if z:
                        why.append(f"{alt}: {o2!r}: {z}")
                    elif o2.endswith("K INTEGER"):
                        fams.append((eq, out, o2))
                    continue
                if o2 != out:
                    why.append(f"{alt}: {o2!r}")
            for model in ("33", "STU"):
                p = subprocess.run([C, "--model", model, "--arena", "16384", "solve", eq, "X", "RAD"],
                                   capture_output=True, text=True)
                if (p.stdout.strip() or p.stderr.strip()) != out:
                    why.append(f"model {model}: {p.stdout.strip()!r}")
            if why:
                failed += 1
                print(f"FAIL scripts/eq-check.py: {eq} -> {out}: " + "; ".join(why))
            ct[v if v not in ("ok", "refused") else f"{v} {d}"] += 1
            tot[v] += 1
            if v == "ok" and out.startswith("SOLVED"):
                solved.append((eq, out))
            if v == "ok" and out.startswith("EVERY"):
                every.append(eq)
        print(f"  {name:10} {dict(sorted(ct.items()))}")
    caught = 0                                      # the controls: every planted line must be judged wrong or missed
    for eq, out in solved[:60]:
        h, t = out.split(": ", 1)
        L = t.split("; ")
        drop = "NO SOLUTION" if len(L) == 1 else h + ": " + "; ".join(L[1:])
        extra = h + ": " + "; ".join(L + ["X=77÷3"])
        for planted in (drop, extra, "EVERY X"):
            if judge(eq, planted)[0] in ("wrong", "missed"):
                caught += 1
            else:
                failed += 1
                print(f"FAIL scripts/eq-check.py: a planted line passed: {eq} -> {planted}")
    if not solved:
        failed += 1
        print("FAIL scripts/eq-check.py: no SOLVED line, so the controls checked nothing")
    for eq in every[:20]:                           # an identity printed as anything else
        for planted in ("NO SOLUTION", "SOLVED: X=0"):
            if judge(eq, planted)[0] in ("wrong", "missed"):
                caught += 1
            else:
                failed += 1
                print(f"FAIL scripts/eq-check.py: a planted line passed: {eq} -> {planted}")
    if not every:
        failed += 1
        print("FAIL scripts/eq-check.py: no EVERY line, so the identity control checked nothing")
    kc = 0                                          # CAS 066's controls: a family with half its members, and one with its index row gone
    for eq, out, o2 in fams[:20]:
        for planted in (o2.replace("K×π", "2×K×π"), o2.replace("; K INTEGER", ""), "NOT_POLYNOMIAL", out):
            if cx_judge(eq, out, planted):
                kc += 1
            else:
                failed += 1
                print(f"FAIL scripts/eq-check.py: a planted family passed: {eq} -> {planted}")
    if len(fams) < 20:
        failed += 1
        print(f"FAIL scripts/eq-check.py: {len(fams)} lines with a family, too few to control")
    if not refused or cx_false("X+X=2×X") or not cx_false("ABS(X)^2=X^2"):
        failed += 1
        print("FAIL scripts/eq-check.py: no EVERY X refused with the bit, or its complex check can't tell the two kinds apart")
    n = sum(tot.values())
    print(f"eq-check: {n} equations in {len(G)} classes ({tot['ok']} judged right, {tot['refused']} refused), each again "
          f"at 8,800 B, in DEG, under models 33 and STU and with the bit; {caught} of {3 * min(len(solved), 60) + 2 * min(len(every), 20)} planted "
          f"lines caught; {refused} EVERY X refused with the bit, each false at a complex X; {len(fams)} lines with a family for every K, {kc} planted ones caught\nchecks: {n} failed: {failed}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
