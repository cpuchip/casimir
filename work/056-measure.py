#!/usr/bin/env python3
"""CAS 056 prototype: EIGENVECTORS' pages over the classes, by `casim steps matrix` (page 0 is EIGENVALUES' line).
Run from the tree: python3 work/056-measure.py build/casim 200 [arena]; a text whose steps end in a status counts as that status"""
import random, subprocess, sys, collections
g = {}; exec(open('work/056-classes.py').read(), g); CLASSES, text = g['CLASSES'], g['text']
C = sys.argv[1]; N = int(sys.argv[2]) if len(sys.argv) > 2 else 200; ARENA = sys.argv[3] if len(sys.argv) > 3 else '16384'
def pages(t, cx):
    a = [C] + (['--complex'] if cx else []) + ['--arena', ARENA, 'steps', 'matrix', 'EIGENVECTORS(' + t + ')', 'X', 'RAD']
    p = subprocess.run(a, capture_output=True, text=True)
    return [l.split(': ', 1)[1] if ': ' in l else l for l in p.stdout.splitlines()], p.stdout + p.stderr, p.returncode
tot = collections.Counter()
for name, gen, ns in CLASSES:
    for n in ns:
        r = random.Random(sum(map(ord, name)) * 10 + n)
        for cx in (False, True):
            st = collections.Counter(); L = []; joined = []
            for _ in range(N):
                t = text(gen(n, r)); ps, raw, rc = pages(t, cx)
                if rc: st['status ' + ps[-1] if ps else 'status ?'] += 1; continue
                if not ps: st['none: ' + raw.strip()[:30]] += 1; continue
                vp = ps[1:]; st['pages %d' % len(vp) if vp else 'header only'] += 1
                for p in vp:
                    if not p.startswith('X='): st['page: ' + p[:20]] += 1
                    else: L.append(len(p.encode()))
                joined.append(len(' | '.join(ps).encode()))
            L.sort(); joined.sort()
            q = lambda X: f"{X[len(X)//2]}/{X[-1]}" if X else '-'
            fit = sum(j <= 191 for j in joined)
            tot['vector pages'] += len(L); tot['over 191'] += sum(x > 191 for x in L)
            print(f"{name:22} {n} {'cx' if cx else 're'} {dict(sorted(st.items()))} vector page med/max {q(L)} >191 {sum(x>191 for x in L)}; joined fits {fit}/{len(joined)}", flush=True)
print(dict(tot))
