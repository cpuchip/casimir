# CAS 069: roots lost, and false ones printed, where a cleared divisor is 0

A wrong answer in every release from 1.23.0 to 1.31.0, found by casim on 2026-12-23. Rulings: abacus #28992, #28996,
#29000, #29012 and #29014; its hidden set was frozen before this build was sent. The release notes of 1.29.0 to 1.31.0
have the lines under "Known wrong".

## 1. The faults and their cause

To read 1÷(SQRT(X)+1), solve multiplies above and below by the conjugate SQRT(X)-1. That conjugate is 0 at X=1, where the
typed text is 1÷2. Solve read "the divisor is 0 here" as "the line has no value here".

- **a. A root lost, bit off or on.** X÷(ABS(X)+1)=1÷2 was NO SOLUTION; X=1 solves it.
- **b. A condition misread, bit on.** Where a typed divisor holds such a fraction, its value at the root couldn't be read,
  and the root was kept: (X-1)÷(X÷(ABS(X)+1)-1÷2)=0 was SOLVED: X=1, where the divisor is 0.
- **c. A false root beside an ABS, bit on, from 1.29.0.** Clearing the divisors can give all parts of a line a common
  factor. Its real roots were taken for roots of the line unchecked: 4÷(2÷(ABS(X-1)+1)+2)=1 was SOLVED: X=0; X=1; X=2, and
  only X=1 is right.
- **d. A radicand that is 0 read as below 0.** 3-2^X at X=LN(3)÷LN(2) is 0, but rounds to a number just below it, and the
  root was dropped as "not real".

## 2. What it does

- **Where the cleared divisor and the part above it are both 0**, the typed text decides (eq_typed). Where only the divisor
  is 0, the text has no value there, as before. The part above is the text's value times the divisor at every X, so this
  test is exact.
- **Reading the text (tw_pair).** The text is read again as one numerator over one divisor with no conjugate. Each typed
  divisor is tested at the root by itself: if one is 0 the line has no value there; if all are shown not 0 the numerator
  decides. A root is kept only then. Where this can't be read, the root is put into the text and that is evaluated.
- **Conditions** go the same way (eq_at).
- **The common roots beside an ABS** are each checked as any other root (eq_twab).
- **Not real (eq_nreal)** is now said only where an argument is shown to be below 0, never from a rounded value.
- **Where nothing decides**, the line is UNDECIDED; with the bit a complex candidate is counted left. 3-2^X's root is one:
  (X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0 is UNDECIDED.

## 3. Where else a factor casim brought in could drop a root

Every reader of "no real value" (tw_sgn's 3) was read: eq_at, eq_sg1, eq_twat, eq_twneg with eq_twim, eq_twcx's own test,
and eq_twab, which had none. All are covered by section 2. The other places:

- EXP, LN and odd roots of X in a divisor go to the kernel path, which refuses such a divisor and clears nothing.
- In a line with no root or ABS the cleared divisors are the typed ones, and a root at which one is 0 is rightly dropped.
- A squared side adds roots and never drops one, and each root is checked in the unsquared line.
- A limit or a constant with d's rounding is UNDECIDED or refused, not wrong.

## 4. Checks

- **Planted lines.** Take f(X) and an exact x0 at which f has a value, and solve f(X)=f(x0): x0 has to be listed, or the
  answer mustn't claim to be whole. Each printed X is put into the line as well. f holds roots and ABS in divisors, some
  inside each other, inside LN, EXP and SQRT, and with a base power for X. At 16,384 B, 92,680 lines that f can be
  computed for, each with the bit off and on:

  | | 1.31.0 | CAS 069 |
  |---|---|---|
  | a root lost, bit off | 2,033 | 0 |
  | a root lost, bit on | 1,232 | 0 |
  | a false X, bit on | 2,333 | 0 |
  | right before, unfinished or refused now, bit off | | 0 |
  | the same, bit on | | 37 |

  Three more rows were flagged in both versions (two lines, one of them with the bit off and on): the value there is too
  small for the judge to tell from 0, and the answers are right.
- **The 37**: 32 PARTIAL and 5 NO_ROOM. The PARTIAL ones list every X that 1.31.0 does. 30 have SQRT(X-1)+X in a divisor and a
  constant with its own root on the other side: 1÷(SQRT(X-1)+X)=1÷(SQRT(2)+3) is PARTIAL, DEGREE 4 LEFT: X=3. There a
  complex candidate needs the sign of a sum of two different roots. The NO_ROOM ones have SQRT(5) in the constant.
- **Older lines**: 47,084 lines of the earlier units at 16,384 B, against 1.31.0. Bit off, 12 move, all to UNDECIDED, and
  all hold LOG(2)×LN(10)-LN(2), a 0 that casim can't see. Six of the 12 were wrong: with h for that 0,
  (EXP(X-h)-1)÷(SQRT(X)-3)=0 was NO SOLUTION, and X=h solves it. Six were right, over LN(X)-2. Bit on, 8 move: the last
  of the 12, one from NO_ROOM to its roots, and six PARTIAL lines whose number left goes down.
- **Tests**: tests/solve_test.c has the rows, work/069-examples.txt the same lines as commands.
- **Mutants**: 42, the 38 of this unit and four older ones whose code it changed, each run against tests/solve_test.c and
  the example rows of CAS 065 to 069 (not all of make test). 38 are caught. Not caught:
  - cx069-pole-room, cx069-pair-open and cx069-pair-keep: guards for no room, and for a divisor that can't be decided. No
    line in about 45,000 shows them. A typed divisor is also checked as a condition of its own.
  - cx067-neg-abs: not caught in 1.31.0 either. With the bit on, ABS of a root is refused before that test is reached.

## 5. Size

ESP32-S3 code 391,427 B, 1,724 more than 1.31.0, with 1,789 B left under the limit of 393,216 B. No existing function's
stack frame grows, on the S3 or on the host. New ones on the S3: tw_pair 80 B a level, eq_typed and eq_cxp4 48, and
eq_val, eq_nreal and eq_neg 32.
