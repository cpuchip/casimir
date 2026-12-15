#!/usr/bin/env python3
"""CAS 056 prototype: the least arena (--min-arena) at 4x4, per class. Run from the tree: python3 work/056-arena.py build/casim 40"""
import random, subprocess, sys
g = {}; exec(open('work/056-classes.py').read(), g); CLASSES, text = g['CLASSES'], g['text']
C = sys.argv[1]; N = int(sys.argv[2])
best = []
for name, gen, ns in CLASSES:
    r = random.Random(4242 + len(name)); mx = (0, '')
    for _ in range(N):
        t = text(gen(4, r))
        for cx in (False, True):
            a = [C] + (['--complex'] if cx else []) + ['--min-arena', 'matrix', 'EIGENVECTORS(' + t + ')', 'RAD']
            o = subprocess.run(a, capture_output=True, text=True).stdout.strip()
            n = next((int(l.split()[1]) for l in o.splitlines() if l.startswith('arena ')), -1)
            if n > mx[0]: mx = (n, ('cx ' if cx else '') + t + ' -> ' + o[:120])
    print(f"{name:22} 4x4 max {mx[0]}  {mx[1]}", flush=True)
