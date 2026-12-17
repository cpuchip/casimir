#!/usr/bin/env python3
"""CAS 057 (make check; work/057-equations.md §4, §8): solve for one letter with others as coefficients, where the
variable is in a divisor, under a root, in ABS or in EXP, LN, LOG or a base power. At random values of the other letters
where every printed row holds (up to 12 points each), each answer must satisfy the typed equation and scripts/eq-check.py's
scan must find no root the answers miss; a NO SOLUTION is checked at every point where its rows hold. Textbook formulas and
seeded ones, at the calculator's 16,384 B. Its controls: an answer added to SOLVED lines and one taken away, each judged
WRONG or MISSED.
    scripts/eq-letters.py [N]       N seeded formulas besides the textbook ones (default 40)"""
import os, sys, re, random, subprocess, collections, importlib.util
from decimal import Decimal as D
HERE = os.path.dirname(os.path.abspath(__file__))
_s = importlib.util.spec_from_file_location("eq_check", os.path.join(HERE, "eq-check.py"))
Q = importlib.util.module_from_spec(_s)
_s.loader.exec_module(Q)
C = os.environ.get("CASIM_CLI") or os.path.join(os.path.dirname(HERE), "build", "casim")   # matrix-asan.sh: its ASan build
FORMULAS = ['1÷F=1÷U+1÷V @V', '1÷F=1÷U+1÷V @U', 'V=I×R÷(R+S) @R', 'T=2×π×SQRT(L÷G) @L', 'T=2×π×SQRT(L÷G) @G',
 'V=U×EXP(-T÷(R×C)) @T', 'D=SQRT(X^2+Y^2) @X', 'SQRT(X+A)=B @X', 'ABS(X-A)=B @X', 'A×EXP(K×X)=B @X', 'Y=LN(X+A) @X',
 'F=G×M×N÷R^2 @R', 'V=SQRT(2×G×H) @H', 'LOG(X)=A @X', 'A÷X+B÷X^2=0 @X', '(X-A)÷(X-B)=2 @X', 'SQRT(X)+A=B @X',
 'X÷A=B÷X @X', 'Q=M×L÷(T-S) @T', '1÷(X-A)=B @X', 'X÷A+X÷B=1 @X', 'P=A×EXP(R×T) @T', 'P=A×EXP(R×T) @R', 'Y=A×B^X @X',
 'N=M×2^(-T÷H) @T', 'Y=A×LN(B×X) @X', 'E=M×C^2÷SQRT(1-V^2÷C^2) @V', 'K=SQRT(A^2-X^2) @X', 'ABS(2×X-A)=B @X',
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


def judge(eq, v, out, r):
    """ok, untested, or what is wrong: the line's answers at random letters where its rows hold"""
    if out.startswith("NO SOLUTION"):                   # no answer: every point where its rows (if any) hold
        out = "SOLVED: " + out[len("NO SOLUTION"):].lstrip("; ")
    parts = [p for p in out.split(": ", 1)[1].split("; ") if p]
    ans = [p.split("=", 1)[1] for p in parts if p.startswith(v + "=")]
    rows = [p for p in parts if not p.startswith(v + "=")]
    letters = sorted(set(re.findall(r"(?<![A-Z])[A-Z](?![A-Z(])", eq)) - {v})
    a, tested = Q.parse(eq), 0
    for _ in range(60):
        env = {L: D(r.choice([1, -1]) * r.randint(1, 40)) / D(r.randint(1, 9)) for L in letters}
        h = rows_hold(rows, env)
        if h is None:
            return "a row it can't read"
        if not h:
            continue
        tested += 1
        try:
            vals = [Q.ev(Q.parse(x), env) for x in ans]
        except Exception:
            return "an answer with no value where its rows hold"
        if not all(Q.good(a, v, x, env) for x in vals):
            return "WRONG at " + str({k: str(x) for k, x in env.items()})
        miss = [z for z in Q.scan(a, v, env) if Q.near_ok(a, v, z, env) and
                not any(abs(z - x) < D(10) ** -5 * (1 + abs(x)) for x in vals)]
        if miss:
            return "MISSED %s at %s" % (str(miss[0])[:14], {k: str(x) for k, x in env.items()})
        if tested >= 12:
            break
    return "ok" if tested else "untested"


def main():
    N = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    r = random.Random(57)
    tot, failed, solved = collections.Counter(), 0, []
    for f in FORMULAS + [gen(r) for _ in range(N)]:
        eq, v = f.rsplit(" @", 1)
        p = subprocess.run([C, "--arena", "16384", "solve", eq, v, "RAD"], capture_output=True, text=True)
        out = p.stdout.strip()
        if p.returncode < 0 or not out:
            failed += 1
            print(f"FAIL scripts/eq-letters.py: {f}: exit {p.returncode}")
            continue
        if not out.startswith(("SOLVED", "NO SOLUTION")):
            tot["refused"] += 1
            continue
        verdict = judge(eq, v, out, random.Random(f))
        tot[verdict.split()[0]] += 1
        if verdict not in ("ok", "untested"):
            failed += 1
            print(f"FAIL scripts/eq-letters.py: {f} -> {out}: {verdict}")
        elif verdict == "ok" and out.startswith("SOLVED"):
            solved.append((eq, v, out))
    caught = 0
    for eq, v, out in solved[:30]:                   # the controls
        h, t = out.split(": ", 1)
        L = t.split("; ")
        ans = [x for x in L if x.startswith(v + "=")]
        rest = [x for x in L if not x.startswith(v + "=")]
        drop = h + ": " + "; ".join(ans[1:] + rest) if len(ans) > 1 else "NO SOLUTION" + ("; " if rest else "") + "; ".join(rest)
        for planted in (drop, h + ": " + "; ".join(ans + [v + "=77÷3"] + rest)):
            if judge(eq, v, planted, random.Random(eq)).split()[0] in ("WRONG", "MISSED"):
                caught += 1
            else:
                failed += 1
                print(f"FAIL scripts/eq-letters.py: a planted line passed: {eq} for {v} -> {planted}")
    n = sum(tot.values())
    print(f"eq-letters: {n} formulas ({len(FORMULAS)} textbook, {N} seeded): {tot['ok']} judged right at random letters, "
          f"{tot['untested']} with no point where the rows hold, {tot['refused']} refused; {caught} of "
          f"{2 * min(len(solved), 30)} planted lines caught\nchecks: {n} failed: {failed}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
