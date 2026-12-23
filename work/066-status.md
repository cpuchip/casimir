# CAS 066: an exponential's complex answers, as families with K

With the complex bit, EXP(X)=2 was `SOLVED: X=LN(2)` and EXP(X)=-1 was NO SOLUTION, though each has infinitely many complex
answers. Now each is printed as a family, one X for each whole number K:

| Line | Before | Now |
|---|---|---|
| `EXP(X)=2` | `SOLVED: X=LN(2)` | `SOLVED: X=LN(2)+2×K×π×0i1; K INTEGER` |
| `EXP(X)=-1` | `NO SOLUTION` | `SOLVED: X=(π+2×K×π)×0i1; K INTEGER` |

The form is Michael's choice (A331, A386). Rulings: abacus #27696, #28027, #28038, #28095, #28103. Nothing changes without the bit.

## 1. What it does

- **Which lines.** An EXP, ALOG or b^u (b > 0) with u of degree 1 in X, no letters, and any polynomial in it whose roots
  solve can write. The typed text must be of the kind CAS 067 shows to hold as a formula (work/067-status.md §3): no ABS,
  EXP only of rational exponents, and LN, LOG and square roots of one rational u. Such a line equals its rewritten form
  at every complex X, so each X that solves the EXP factor and meets the conditions solves the line as typed.
- **The family.** b^(g×u) = t gives g×LN(b)×u = LN|t| + (θ+2×K×π)i, θ the angle of t, solved for X. A complex t whose angle is a
  multiple of π÷6 or π÷4 has it written out; any other keeps LN(t): `X=LN(1-2×0i1)+2×K×π×0i1`.
- **A root, LN or LOG of X in the exponent.** EXP(q×LN(v)) and ALOG(q×LOG(v)), q a plain number, are v^q for every complex v
  but 0, on principal values, and are read so. EXP(2×LN(X))=4 was X=2 and is `SOLVED: X=-2; X=2`; at v = 0 the line still
  has no value. Any other such EXP, ALOG or b^u is refused where u has to be solved for: u isn't real at every real X, so
  real answers were lost. EXP(SQRT(X))=1 was `SOLVED: X=0`, and X=-4×π^2 solves it. EXP(SQRT(X))×(X-4)=0 is still X=4, as
  an EXP is never 0. Such a refusal can cost a right answer (§3).
- **K INTEGER** is the last row whenever a row holds K, on a PARTIAL line too. It isn't an X= row, and a program that
  reads the roots must skip it. If K is the unknown, the letter is N.
- **Conditions** are read with K in them. e^(a+bi) loses its K where the step is a whole number of turns. A part b1×K+b0, b1
  shown not 0, is 0 at one K at most, and there the other part is read. So (EXP(X)-1)÷(X^2-X-2)=0 is solved, and (EXP(X)-1)÷X=0 is refused, as its
  divisor is 0 at K=0. A condition that fails at some K, or can't be decided, refuses the line, NOT_POLYNOMIAL.
- **Order.** Families stand among the real answers by real part, then by imaginary part at K=0. The other complex roots follow.
- **One X in two rows.** A row shown to lie inside another isn't printed: (EXP(X)-1)×X=0 has one row. Rows that only
  overlap are both printed: (2^X-1)×(EXP(X)-1)=0 has X=0 in both.

## 2. Lines that list real answers only

Their complex answers aren't searched, and there is no K row, so SOLVED there means the real answers (and a polynomial
factor's complex ones). Where there is no such answer the line is refused, as NO SOLUTION would be false: EXP(X^2)=-1.

| Shape | Example |
|---|---|
| an ABS beside the EXP | `(EXP(X)-2)×(ABS(X)-1)×(X^2+1)=0` is `SOLVED: X=-1; X=LN(2); X=1; X=-0i1; X=0i1` |
| an exponent not of degree 1 | `EXP(X^2)=2` is `SOLVED: X=-SQRT(LN(2)); X=SQRT(LN(2))` |
| an EXP inside another function | `SQRT(EXP(X))-1=0` is `SOLVED: X=0` |
| two unlike bases in a sum | `2^(X+1)=3^X` is `SOLVED: X=-LN(2)÷LN(2÷3)` |
| a LN or root beside the EXP that CAS 067's rule 2 doesn't take | `(EXP(X)-2)×X^(1÷3)=0` is `SOLVED: X=0; X=LN(2)` |
| an EXP of a LN beside the EXP | `(EXP(LN(X)÷2)-3)×(EXP(X)-2)=0` is `SOLVED: X=LN(2); X=9` (at 16,384 B) |
| one of these beside an EXP that has a family | `(EXP(X^2)-2)×(EXP(X)-3)=0` is `SOLVED: X=-SQRT(LN(2)); X=SQRT(LN(2)); X=LN(3)` |

The LN or root one covers an index above 2, two different arguments ((EXP(X)-2)×LN(X)×LN(X+1)=0) and a root of a u with a
repeated factor or a coefficient that isn't rational ((EXP(X)-2)×SQRT(X-π)=0). The last row is all or nothing: a family
beside real answers alone would read as complete.

## 3. The sweep

11,937 lines at 16,384 B, against CAS 067, on this commit's source: 25 polynomials in the EXP, over 10 exponents and 6 bases
(not every combination), their products and quotients with each other and with 23 other factors, and 27 shapes left out.
A separate evaluator (mpmath, 60 digits) puts each printed member for K from -3 to 3 into the typed line, and looks for
each known root for K from -4 to 4 in the answer. It also checks that no row lies inside another.

| | Lines |
|---|---|
| wrong | 0 |
| moved without the bit | 0 |
| CAS 067 leaves out an X | 7,443 |
| SOLVED with families | 4,298 (12 more in decimals) |
| PARTIAL with families | 358 |
| real answers only (§2) | 827 |
| refused now, and CAS 067 leaves out an X | 2,368 |
| refused now, and CAS 067's answer is right | 194 |

**The 2,368.** 1,356 were NO SOLUTION, which was false, and 3 were PARTIAL and left out an X they didn't count. The other
1,009 were SOLVED, each X right and others left out:

| Lines | Kind | One of them |
|---|---|---|
| 572 | over an EXP factor | `(2^X-π)÷(EXP(X)-1)=0` |
| 165 | over another factor | `(2^X-1)÷(X^2+π^2)=0` |
| 112 | times a LN or root factor | `(2^(-X)-1)×LN(X)=0` |
| 78 | the families don't fit: TOO_LONG 58, NO_ROOM 20 | `((3÷2)^(X+1)^2-(3÷2)^(X+1)-1)×(X^2+X+1)=0` |
| 74 | with an exponent not of degree 1 | `EXP(SQRT(X))-1=0` |
| 4 | over two bases in a sum | `(EXP(2×X)-1)÷(2^X+3^X)=0` |
| 4 | over an EXP written as a power | `((EXP(X)-2)^(-1))×(EXP(π×X)-π)=0` |

With the bit off, 945 of the 1,009 print the same real answers. 9 had complex answers only, and are NO SOLUTION. **The other 55
drop a real X** at which a LN or root in the line has a negative argument, so the line isn't real there:
(EXP(X+1)-1)÷(LN(X)-1)=0 was X=-1 with the bit, and is NO SOLUTION without it.

**The 194.** These lose a right answer, none of them SOLVED:

| Lines | Kind | One of them |
|---|---|---|
| 136 | PARTIAL, over an EXP factor | `(2^X+2)×(X^2+1)÷(EXP(1-X)-1)=0` |
| 24 | PARTIAL, times a LN or root factor | `(EXP(-X)^2-1)×(LN(X)^2+1)=0` |
| 17 | NO SOLUTION, over an EXP factor | `(EXP(X)+2)÷SQRT(EXP(X)+2)=0` |
| 8 | NO SOLUTION, with an ABS | `(EXP(ABS(X))-1)÷(2^(-X)-1)=0` |
| 7 | PARTIAL, the families don't fit | `((3÷2)^(2×X)+2)×(2^X^2-2^X-1)×(X^2+π^2)=0` |
| 2 | NO SOLUTION, a root of an EXP | `SQRT(EXP(X))+1=0` |

Many of the 572 could be decided by size: at (2^X-π)=0, |EXP(X)| isn't 1 whatever K is. That is left for a later unit (abacus
#28038).

**Smaller arenas**: these lines and the 2,160 of §4's unseen zeros, at 8,800, 10,240 and 12,288 B. Each prints what it
prints at 16,384 B, or NO_ROOM (4,582, 2,269 and 659 lines), or doesn't decide what it has no room for: NOT_POLYNOMIAL on 206,
278 and 159 lines, and PARTIAL on 23, 10 and 1, with the number of X left. In DEG all but 13 print as in RAD at 16,384 B.
The 13 are refused or NO_ROOM, as the degree factors take room, and print as in RAD at 65,536 B.

## 4. The checks

- scripts/eq-check.py (make check) held an EXP line to be the same with the bit. It now judges the families: each member for
  K from -3 to 3 in the typed line, each real answer in a family, and no complex root found by Newton's method from 72 starts
  missing. Its controls (a family with half its members, one without its K row, a refusal, the line without the bit) are
  each caught, 80 of 80.
- work/066-examples.txt, run by scripts/doc-examples.py, and new lines in tests/solve_test.c. 13 documented lines of CAS 062 and
  065 moved to their families; each of the 41 rows was checked for K from -6 to 6.
- **Exponents with a root or LN**: 6,000 more lines, 1,932 of them with EXP(q×LN(v)) or ALOG(q×LOG(v)), the others with a
  root, a LN of another shape or another base. Each printed X was put into the typed line, and every X that Newton's
  method finds from 72 starts, |X| under 40, had to be in a SOLVED line. No X printed is wrong, and none is left out but by
  the shapes of §2. CAS 067 is wrong on 2,223 of the lines. 322 it refused are answered. 1,133 of its answers with no fault found
  that way are refused, 770 of them SOLVED: `2^LN(X)=2` was X=EXP(1), and `EXP(SQRT(X))=2` was X=LN(2)^2. With the bit
  off all 6,000 are as before.
- **Real X**: each line answered in the sweep above and in CAS 067's was searched for every real X from -50 to 50. With CAS 067,
  38 and 14 of them leave one out. Now 0 and 6 do, and the 6 have an ABS with a root of X inside, which is not this unit's.
- **Unseen zeros**: LOG(2)×LN(10)-LN(2) is 0, which casim can't see. With it for a, X = -a+2×K×π×0i1 makes the imaginary part
  of X^2 a×K, which isn't 0 "at one K at most" but at every K. An earlier build of this unit printed that family for
  (EXP(X+a)-1)÷(X^2+4×π^2)=0, whose divisor is 0 at K=1. b1's sign has to be known now, and the line is refused. The sweep
  above had no such line, and now ends with 2,160 more: 1,500 of its own with an X made X+a, X-a, (1+a)×X or X+a×X^2, and 660
  families shifted by a, each over a factor that is 0 at one K or at none. The earlier build is wrong on 48 of them, this one
  on none. In one a row lies inside another without casim seeing it, and both are printed.
- **Mutants**: 63 run on this code (scripts/mutants.py), 57 of them new with this unit and 6 older ones whose text it changed.
  62 were caught at once. One survived, cx066-z-angle-mode, which reads an angle in radians when the calculator is in DEG:
  no example had such a line in DEG. The code was right. Two DEG rows in work/066-examples.txt now catch it.

## 5. The cost

- **Code on the S3**: 388,992 B, 6,100 more than CAS 067's 382,892. 4,224 B are left under the line.
- **Frames on the S3 and on the host**: no released function's grows. The new ones' largest are kn_fam 288 and eq_fput 272.
- **Stack**, estimated as in work/067-status.md §6: solve's deepest bench line is 9,344 B and the deepest nested line 8,976 B, both
  unchanged. Some lines go deeper than they did, by at most 1,184 B in the sweep (1,968 to 3,152).
- **Arena**: the unit's work comes out of the same 16,384 B.
