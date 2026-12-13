#!/usr/bin/env python3
"""linelen.py: for (c), the PARTIAL line plus "; <det(X·I-A)>=0", its bytes, over §4's classes (seeds as freq.py's)."""
import random, collections, sys
src = open('work/055-freq.py').read().split('\nN, LO, HI')[0]; g = {}; exec(src, g)
charpoly, text, run = g['charpoly'], g['text'], g['run']
exec(open('work/055-classes.py').read(), g)
for name, gen, N, seed in g['CLASSES']:
    for n in (3, 4):
        r = random.Random(seed); fit = tot = 0; lens = []
        for _ in range(N):
            A = gen(n, r); p = text(charpoly(A)); line = run(['solve', p, 'X', 'RAD'])
            if not line.startswith('PARTIAL'): continue
            L = len((line + '; ' + p + '=0').encode()); lens.append(L); tot += 1; fit += L <= 191
        if tot: print(f'{name}, n={n}: {tot} PARTIAL, {fit} fit 191 B with the polynomial; longest {max(lens)} B, median {sorted(lens)[len(lens)//2]} B')
