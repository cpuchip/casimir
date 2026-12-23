# A LN, LOG, root or power of an EXP at a complex X

solve reads LN(EXP(u)) and LOG(ALOG(u)) as u, and EXP(u)^k, ALOG(u)^k and (b^u)^k as one EXP, ALOG or b^ of k×u. At a complex X that
holds only where the imaginary part of u (times LN(10) for ALOG, LN(b) for b^u) is in (-π, π]. Where u has a root, LN or LOG of X
it can fail at a real X too, and work/066c-status.md deals with that. Where u has none it fails at a complex X only, and casim
printed such an X as an answer: `LN(EXP(X))^2=-25` was `SOLVED: X=-5×0i1; X=5×0i1`, and LN(EXP(5×0i1)) is (5-2×π)×0i1. Found by
abacus on d7550e3; ruling: #28665. 1.29.0 and 1.30.0 print false ones for a root or power, `X^2×EXP(X÷2)+40×SQRT(EXP(X))=0` for one.
Nothing changes with the bit off.

## 1. The rule, with the bit

- **A complex X is printed only where that imaginary part is shown to be between -π and π.** Anywhere else it is counted left:
  `LN(EXP(X))^2=-9` is `SOLVED: X=-3×0i1; X=3×0i1`, and `LN(EXP(X))^2=-25` is `PARTIAL, DEGREE 2 LEFT`.
- An imaginary part of exactly π, where the merge still holds, is counted left as well.
- It is asked of every complex X of the line, also where the merge plays no part: `(X^2+40)×SQRT(EXP(X))=0` was SOLVED and right,
  and is PARTIAL now. abacus accepted that (#28665).
- A real X, a family (K) and a refusal stay as they were. So does a line whose LN, root or divisor holds more than the one EXP
  (`(X^2+40)÷LN(EXP(X)+1)=0`), as nothing is merged there, and a divisor EXP(u) on its own.
- `LN(EXP(X^2))=-30` prints two complex X, and more solve it: solve doesn't look for those that the merged line leaves out.

## 2. The code

`eq_dom` lists the typed text's conditions. LN(EXP(u)) gives EXP(u) > 0 and a root EXP(u) ≥ 0, which hold at every real X; it gives
them a kind of their own, 'e'. `eq_at` answers 1 for an 'e' at a real X. At a complex one `eq_cv` finds u's value there, and
`eq_cexp` tests π-ABS(its imaginary part×LN(b)) > 0. `eq_lnexp`, which refused a LN of an EXP(u) with a root or LN in u, is gone:
`eq_dom` refuses it in the same loop.

Two things came with that:

- With a root, LN or LOG of X in u, a root or power's own condition EXP(u) ≥ 0 or > 0 isn't kept, as an EXP is never 0. So more
  complex X are read: `EXP(4×LN(X+1))^(-1÷2)-1=0` was `PARTIAL, DEGREE 2 LEFT: X=-2; X=0` and is
  `SOLVED: X=-2; X=0; X=-1-0i1; X=-1+0i1`.
- `LN(EXP(X))×(X^4-10×X^2+1)=0` was UNDECIDED and is SOLVED with its five real X, as an 'e' needs no reading at a nested root. With
  the bit off it is still UNDECIDED.

## 3. What it costs

30,000 lines were written for the shape: LN, LOG and 8 roots or powers of 5 bases, 12 plain exponents, beside polynomials with
complex roots (some past π). 20,000 ran at 65,536 B and 10,000 at 16,384 B.

| Against | Lines SOLVED before and PARTIAL now, their answer right | A false X before | Now |
|---|---|---|---|
| d7550e3 | 5,350 | 2,818 | 0 |
| 1.30.0 | 3,793 | 2,220 | 0 |

The lines are made to have complex roots past π, so these counts say what kind of line changes, not how often one is met. No
complex X that d7550e3 printed is missing where the imaginary part, as above, is between -π and π.

## 4. Checks

- **The sweep above.** Every printed X (K from -2 to 2) was put into the typed line on principal branches. 2 lines were named
  false, and are right: a real X makes ALOG(u) about 1E-364 in one and EXP(u) 2E-25658 in the other, which the judge took
  for 0. At 900 digits both hold to 1E-894. No line went to a refusal, and no real X or family is
  missing. 170 lines went from UNDECIDED to SOLVED, all with a nested root (§2).
- **At 8,800 B**, the CLI's own arena, 6,000 more lines: none refused that d7550e3 answers, and none of its X in range missing.
- **Lines not merged**: 16,000 with EXP(u)+1, 3×EXP(u), COSH(u) and the like inside a LN, root or ASIN, or in a divisor: all print
  what d7550e3 prints. This list was written after an earlier form of the fix lost `(X^2+40)÷LN(EXP(X)+1)=0`, and it names that.
- **Older sweeps**: of the 9,000 and 4,000 lines of work/066c-status.md, 16 and 3 print more complex X than before, all right, and
  none prints less. A second set of the same two sizes finds one line that goes from SOLVED to PARTIAL, by the rule. The lists
  of CAS 066 and 067, of ABS and of exponents (34,097 lines) print what they printed.
- **The bit off**: 47,084 lines at 16,384 B and 36,000 of the lines above print what d7550e3 prints, all of them.
- **Cost on the S3**: 389,703 B, 250 more than d7550e3 and 6,811 more than 1.30.0; 3,513 B are left under the line. No released
  function's frame is larger.
- **Tests**: 36 rows with the bit and one without in tests/solve_test.c, and work/066d-examples.txt.
- **Mutants**: 17 are new and 9 changed. The solve tests alone catch all 26. One of the 9, `cx067-at-left`, wasn't caught by them
  before: a row for it is there now (`(X^2+3×X+1)÷(X^(1÷3)-2)=0`). `make test` was run on 78 with this code, the 26 among
  them: 55 are new since 1.30.0 and 23 are older. It caught all 78. The full 1,098 haven't been run on it.
