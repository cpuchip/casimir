# An ABS with a root, LN or LOG of X inside

With the complex bit, `ABS(SQRT(X))=2` was `SOLVED: X=4`, though X=-4 solves it too: ABS of a complex number is its size, and
|SQRT(-4)| = |2i| = 2. ABS(u) = c was solved as u = c and u = -c, which finds every real X only where u is real. Ruling: abacus
#28103 and #28144. Nothing changes with the bit off.

## 1. The rule

- With the bit, ABS(u) = c with c not 0 is refused, NOT_POLYNOMIAL, where u holds a root, LN or LOG of X. The same goes for
  a polynomial in ABS(u) with a factor left unsolved, whose count of answers left was too small in the same way.
- **What stays.** ABS(u) = 0 is u = 0 for every complex u, so `ABS(SQRT(X)-1)=0` is still X=1. So is a line whose ABS equals
  only values an ABS can't have: `ABS(SQRT(X))=-1` is NO SOLUTION.
- A LN, LOG or root in an exponent inside the ABS counts too: ABS(2^SQRT(X)-3)=1 is refused.

## 2. What it costs

The rule looks at the form of u, not at its values, so it also refuses lines whose answer was right. In a sweep of 7,000 lines
(§3) 1,071 SOLVED ones are such, and 40 NO SOLUTION and 3 EVERY X. The commonest kinds of u, with an example of each:

| u | SOLVED lines refused | One of them | Its answer before |
|---|---|---|---|
| SQRT(ABS(v)) | 174 | `ABS(SQRT(ABS(X)))=2` | `X=-4; X=4` |
| SQRT(v), less 0, 1 or 2 | 325 | `ABS(SQRT(X^2+1))=2` | `X=-SQRT(3); X=SQRT(3)` |
| LN(v) or LOG(v), less 0 or 1 | 228 | `ABS(LN(X)-1)=1` | `X=1; X=EXP(2)` |
| LN(ABS(v)) | 94 | `ABS(LN(ABS(X)))=2` | `X=-EXP(2); X=-EXP(-2); X=EXP(-2); X=EXP(2)` |

With the bit off each still has that answer. SQRT(ABS(v)) and LN(ABS(v)) are real wherever they have a value, so those two
kinds could be let through by a finer rule later.

## 3. Checks

- **Sweep**: 7,000 lines, 5,137 of them with a root, LN or LOG of X in an ABS (16 forms of u, 8 of v, 20 equations in ABS(u),
  7 other factors) and 1,863 with none. Every real X from -50 to 50 was searched for numerically in each line. Before, 551 of
  the 5,137 left one out of a SOLVED or NO SOLUTION, and now none does. The 1,863 others print what they did, and so do all 7,000 with the
  bit off.
- **Real X in the older sweeps**: CAS 067's 17,530 lines and CAS 066's 11,937, searched the same way. 1.30.0 leaves out a real X in
  14 and 38 of them, CAS 066 in 6 and 0, and now it is 0 and 0. The search also names X=LN(2) in ten lines over
  (EXP(X)-2)^(-1), which have no value there.
- **GRAD**: 14,099 lines of CAS 066's sweep and 3,000 of this one, on this code at 16,384 B. All but 13 print as in RAD, and the
  13 do at 65,536 B: in GRAD the degree factors take room, as they do in DEG. With the bit off, all print what 1.30.0
  prints in GRAD.
- **Left as it was**: 24 lines of the sweep are a cubic in ABS(w), such as `ABS(X^2-1)^3+ABS(X^2-1)-1=0`, PARTIAL, DEGREE 3 LEFT.
  The 3 is the degree in ABS(w), and 4 real X solve that line. The bit doesn't matter there.
- **Cost on the S3**: 389,093 B, 101 more than CAS 066 and 6,201 more than 1.30.0. 4,123 B are left under the line. No function's frame
  moved.
- **Mutants**: 17 run on this code: 7 new ones on this rule, and 10 older ones on the lines it changes or rests on. 16 were
  caught at once. cx066-irr-in, which doesn't look for a root inside a power, survived: no test had one inside an ABS. The code was
  right: ABS((SQRT(X)+1)^2)=4 is refused, as X=-3 solves it beside X=1. That line is a test now and catches it.
