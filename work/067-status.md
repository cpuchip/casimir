# CAS 067: five families of older wrong answers under the complex bit

1.24.0 to 1.29.0 give these alike, and only with the complex bit. The first three are abacus's (#27778, found reviewing
CAS 065), the fourth soroban's (#27934), the fifth abacus's (#27946). work/release-1.29.0.md has each one's lines.
Rulings: abacus #27778, #27845, #27946 and #27952; its hidden set was frozen before this build was sent.
EXP at a complex X (EXP(a+bi)), and EXP's own complex answers, are CAS 066's.

## 1. The families and their causes

- **a. A real root lost over a divisor.** (X+3)÷(LN(X)-2)=0 was NO SOLUTION. A condition with no real value at the root
  was read as failed, though with the bit LN(-3)-2 is LN(3)-2+πi, which isn't 0.
- **b. EVERY X false at a complex X.** SQRT(X^2)=ABS(X) was EVERY X, and it is false at X=0i1. The line was shown to hold
  by the rules of real numbers.
- **c. ABS(u)=0 without u's complex roots.** ABS(X^2+1)=0 was NO SOLUTION. Beside an ABS a line stays real, but |u| is 0
  exactly where u is.
- **d. A real root of a sum holding a SQRT and an ABS lost**, where the SQRT is of a number below 0:
  SQRT(X)×ABS(X)-3×SQRT(X)=0 lost X=-3. The check that reads such a root was off beside an ABS. CAS 065's own example
  list had one of these lines, recorded as right.
- **e. EVERY X with no word of a complex X where the line has no value.** (X^2+1)÷(X^2+1)=1 was EVERY X, and it has no
  value at X=0i1. The row printer leaves out a condition that holds at every real X.

## 2. What it does, all of it under the bit only

- **Conditions (a).** One evaluator, eq_cv, reads a typed condition at X = a+bi as a real and an imaginary part on the
  principal branch: LN(-r) is LN(r)+πi, SQRT(-r) is SQRT(r)×i, ABS is the modulus. It takes real and complex X alike and
  replaces CAS 065's eq_cxab and eq_cxri. A LN, root or EXP of a number that isn't real isn't read, and the root is
  counted left. A condition counted left at a root gives way to a later one that fails there: (X+2)÷(1÷(X+2)+LN(X))=0 is
  NO SOLUTION, as X+2 is 0.
- **ABS(u)=0 (c).** eq_strip takes |u|=0 and u^k=0 (k > 0) to u=0 with the complex roots on, wherever that equation comes
  up, inside an EXP too. In a sum, the tower solves for the common roots of its terms, each surd counted as 0 where its
  own polynomial is: ABS(X^2+1)+ABS(X^4-1)=0. Each is a candidate, kept where the line itself is 0.
- **The sum (d).** eq_twneg, which reads SQRT(-r) as SQRT(r)×i, now runs beside an ABS too. |t| of a t that isn't real
  isn't read there: |SQRT(X)| at X=-9 is 3, not SQRT(-9).
- **EVERY X (b)** is printed where section 3 proves it, and refused otherwise (NOT_POLYNOMIAL).
- **Its rows (e).** Each typed divisor and each argument of a LN or LOG is a condition. Where the row printer would print
  nothing for one, or only the real ones of its zeros, the row is u≠0 itself: X^2+1≠0, and X^4-1≠0 for X≠-1; X≠1. The
  printer is asked, not copied: a copy of its test missed LN(π×(X^2+1)). A condition whose zeros are all real keeps its
  rows byte for byte.

## 3. When EVERY X holds at a complex X

The line has been shown to hold at every real X where it has a value. Then one of two things carries it to complex X.

1. **A row makes X real**: u>0 or u≥0 with u = a×X+b, a and b real and a not 0. u is real only for a real X. No other
   row does it: ABS(X)≥2 and X^2-2≥0 are both met by complex X. a has to be shown not 0: LOG(2)×LN(10)-LN(2) is 0, which
   casim can't see, and with it for a the row is 1>0. The first build took such an a for a number that isn't 0 and printed
   EVERY X for ABS(X)^2+LN(a×X+1)=X^2+LN(a×X+1), as 1.29.0 does, which is false at X=0i1 (found by abacus, #28049).
2. **The typed text is of a kind where the identity is one of formulas.** No ABS; EXP, ALOG and b^v only of a rational v
   and with b > 0; and LN, LOG and square roots of one rational u, not constant, which has no repeated factor if there is
   a root. Take the functions of X in the line:
   - each b^v is e^(v×LN(b)). Pick exponentials that are algebraically independent over C(X), with the others algebraic
     in them. All are single-valued and analytic away from v's poles;
   - L = LN(u) is transcendental over the field of C(X), those exponentials and √u together. That is the
     Kolchin-Ostrowski theorem: a logarithm of a u that isn't constant isn't algebraic over exponentials and algebraic
     functions. LOG(u) is L÷LN(10);
   - √u has degree 2 over C(X) and the exponentials when u is no square, which holds where u has no repeated factor.

   So the line, cleared of divisors, is a polynomial in L and √u, of degree below 2 in √u after √u² = u. It is 0 on an
   interval of real X, so each coefficient is 0 there, and those are analytic in X, so they are 0 everywhere. Then the line
   holds whatever values L and √u take with √u² = u, those of the principal branch among them.

The condition on √u is needed: SQRT((X^2+1)^2)=X^2+1 holds at every real X, and at X=2×0i1 it says 3 = -3 (abacus
#27845). So is "one u": LN(X^2+1)+LN(X^2+4)=LN((X^2+1)×(X^2+4)) fails at X=-3×0i1.

A line with no value at any real X, such as LN(-X^2-1)=LN(-X^2-1), has no such interval. The argument then starts from a
curve of complex X where u > 0, as the rules that showed the line use no more than u > 0; the sweep has these lines too.

An index above 2 isn't taken, nor a LN inside an exponent. Those lines may be true, and are refused all the same (§4).

## 4. What is weaker than 1.29.0

Counted on the sweep below, with the bit only; nothing without it changed.

- **1,824 of its 13,228 EVERY X lines were right and are refused now** (NOT_POLYNOMIAL), as section 3 doesn't prove them:

| Lines | Kind | One of them |
|---|---|---|
| 566 | an ABS | `ABS(X-1)=ABS(1-X)` |
| 518 | LN, LOG or roots of two or more arguments | `LN(1÷(X^2+1))=-LN(X^2+1)` |
| 331 | an argument that isn't rational | `SQRT(X^2+π)^2=X^2+π` |
| 330 | LN or LOG in an exponent | `EXP(LN(X^2-1))=X^2-1` |
| 61 | a repeated factor under a root, or a degree too high to check for one | `SQRT(X^2-2×X+1)^2=(X-1)^2` |
| 9 | an index above 2 | `(X^2+1)^(1÷3)×(X^2+1)^(2÷3)=X^2+1` |
| 9 | a base below 0 | `(-8)^(X)=(-8)^X` |

- **ABS(X-1×X)=0** was EVERY X, and is refused for its ABS. That makes 1,825 right EVERY X lines refused, of the sweep's
  17,530 lines.
- **7 lines over a divisor that is always 0**, LOG(X)×LN(10)-LN(X), were NO SOLUTION and are PARTIAL now, as the bound
  can't show that number is 0: (X+2)÷(LOG(X)×LN(10)-LN(X))=0.
- **711 right EVERY X lines gained a row that an older row already implies**: LN(X^2×(X^2+1))÷(X^2+1) over itself has
  X^2×(X^2+1)>0, and now X^2+1≠0 too. Rows don't take each other into account in 1.29.0 either:
  1÷X+SQRT(X-1)=SQRT(X-1)+1÷X is `EVERY X; X≠0; X≥1`.
  The row is true, and abacus accepts it: a right row may gain a true row, and none is lost or changed (#28027).
- **A coefficient that is 0 without casim seeing it**: SQRT(a×X+2)^2=a×X+2 with a = LOG(2)×LN(10)-LN(2) was EVERY X, which is
  right, and is refused: its row doesn't make X real, and u has to be rational for the other rule. The sweep has no such line.
- **Room**: at the command line's default of 8,800 B, 104 of 5,000 sweep lines that were right are NO_ROOM now, 13 at
  10,240 and 1 at 12,288. At the calculator's 16,384 none of the 17,530 is.
- No line of the golden corpus is among these, and no documented example, of 827 lines compared at 8,800 and 16,384 B. Two
  documented lines moved, both CAS 065's own, one to the right answer it lacked and one from PARTIAL to SOLVED.

## 5. The checks

**Corrected after 1.30.0:** the sweep tried only X's it knew from the line's own polynomials, and small whole numbers. A
search of every real X from -50 to 50 finds 14 more of its lines wrong, all with a root or LN of X inside an ABS or EXP:
ABS(SQRT(X))=2 leaves out X=-4. They are older than this unit (work/release-1.30.0.md, Still wrong under the complex bit).

- **The sweep**, against 1.29.0, judged by a separate evaluator (mpmath, principal branch) at every root of every factor
  and at sampled complex X. 17,530 lines at 16,384 B; "wrong" is a wrong or missing X, or an EVERY X that fails at a
  complex X its rows allow:

| Family | Lines | 1.29.0 wrong | CAS 067 wrong |
|---|---|---|---|
| a | 1,827 | 1,076 | 0 |
| b and e | 13,228 | 4,608 | 0 |
| c | 1,335 | 398 | 2 |
| d | 1,140 | 211 | 0 |

  The two are ABS(X^2+X+1)^2-ABS(X^2+X+1)=0 and ABS(X^2+X+1)+(X^2+X+1)^2=0, which leave out X=±0i1, where |u| is 1 and
  not 0: ABS's own other complex answers aren't searched, as before (abacus #27952). Of 5,000 of the lines at 8,800,
  10,240 and 12,288 B, none is wrong but those. No line moved without the bit, at any size.
- **Unseen zeros** (after abacus's #28049): 952 lines, 7 pairs of equal sides with 17 conditions, 15 of them holding such an a,
  in 8 functions. The first build printed EVERY X wrongly for 117; now none is wrong. 231 lines moved, every one with an
  a for X's coefficient: the 117, and 114 right ones that are refused. None of the sweep's 17,530 lines moved, at 8,800 or
  16,384 B.
- scripts/eq-check.py (make check) now holds EVERY X with the bit to a complex X that breaks it, and a refusal to one
  that does. It fails on 1.29.0.
- work/067-examples.txt has each family's lines, run by scripts/doc-examples.py, and tests/solve_test.c one of each.
- Mutants: 47 written or rewritten for this unit, 47 caught. Two of them first left a function unused and didn't build; they
  were rewritten and run again.

## 6. The cost

- **Code on the S3**: 382,892 B, 3,607 more than 1.29.0's 379,285 (approved, abacus #28011); 10,324 B are left under
  the line.
- **Frames on the S3**: none grows. eq_tower goes from 384 to 288 B, eq_cxab, eq_cxri and one compiler copy of eq_coefs
  are gone, and the new ones' largest are eq_rows 192, eq_miss 160 and eq_every 80.
- **Stack**: estimated, not measured on the chip: each function on the host's call chain is given its S3 frame. The
  method puts LN(LN(LN(LN(LN(X)))))=0 at 4,848 B, and the bench once measured 5,312 (work/057-equations.md §14), as it
  leaves out the decimal library. The deepest solve line of the bench's is 9,344 B, the same as in 1.29.0. The deepest of
  2,061 lines nested up to 43 deep is 8,976 B, the same. A line that now reads a condition it used to give up on goes
  deeper than before by up to 1,120 B, from 1,904 to 3,024 in the sweep's worst case.
- **Arena**: the unit's work comes out of the same 16,384 B.
