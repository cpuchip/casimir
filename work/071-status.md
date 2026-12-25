# CAS 071: whole numbers of 2147483648×10^9 and more, read with the wrong sign or size

A wrong answer in every release to 1.33.0. Found by abacus's blind testers on 2026-12-24. Rulings: abacus #30366 and
#30581; its hidden set was ready before this build was sent.

## 1. The fault

casim holds a whole number in 64 bits. To read its sign or size it makes a decimal of it, in two parts: v÷10^9 and the
rest. The first part was cast to 32 bits:

| v | What was read |
|---|---|
| up to 2147483647999999999 | v |
| from 2147483648×10^9 | a number below 0 |
| from 4294967296×10^9 to 2^62 | the right sign, but 4294967296×10^9 too small |

The numbers didn't have to be typed. SQRT(X)=2E9 squares 2×10^9, and X^2=1E18×π has the discriminant 4×10^18×π. A
denominator was read the same way: EXP(X)=1÷3E18.

## 2. The fix

`abn_of` is the only conversion now. A number that fits in 32 bits, as most do, goes in one step; any other in three
parts of 10^9. It is exact for every int64. `rat_abn`, which reads each number in a line, calls it for the top and the
bottom.

## 3. What moves

- **solve:** NO SOLUTION or NO REAL ROOTS becomes the answer (EXP, b^X, SQRT, ABS, X^2=k×π). Roots that aren't real, or
  don't solve the line, are gone: X^2=-1E18×π, EXP(X)+3E18=0, SQRT(X)=-3E18. With the complex bit on, 2^X=4E18 gives its
  true family.
- **simplify:** ABS of such a number times π, or plus something, has its sign.
- **limit, defint, taylor, sum:** infinite limits have their sign; IMPROPER and UNDEFINED become values where there is
  one; and where there is none, a value becomes IMPROPER or UNDEFINED: 1÷X from -1 to 3E18, LN(X-3E18) at 0, the sum of
  LN(-3E18)×K.
- **Refused now, right before:** LN(X^2)=4294967296000000000 is UNDECIDED, as LN(X^2)=1E5 always was: EXP of it is past
  a decimal's range. With the bit on, EXP(X^2)=-3E18 is NOT_POLYNOMIAL, as EXP(X^2)=-3 is. The series of SQRT(X^2) at
  X=2E9 to order 3 is TOO_LONG, as at 1E9; the misread sign had led to a shorter way.
- **From 2^62 up** nothing changes. Such a number stays as typed and its sign isn't read: EXP(X)=5E18 is UNDECIDED.
- X^2=1.04^13×π is NOT_NUMERIC, as in 1.32.0; 1.33.0 said NO REAL ROOTS.

## 4. Checks

- **Judged lines.** Random lines in solve, simplify, limit, defint, taylor and sum, many of their numbers of 10 to 19
  digits, at 65,536 B, against 1.33.0; mpmath judges what moves. 224,416 lines, 4,695 moved. The judge flagged 20 of the
  new answers, and each was read by hand and is right: a limit or an integral of SIN(k×X^n) with k near 10^18, a LN that
  grows too slowly for its step, a series at 10^-18.
- **The one step changes nothing.** The three parts alone against the one step for short numbers: 81,699 lines, none
  differ. The first two of the three judged runs had it in another form; that form against this one: 69,549 lines, none
  differ.
- **The edges.** tests/incheck_check.c rebuilds 19 numbers and their negatives digit by digit, INT64_MAX and INT64_MIN
  with them.
- **Example rows.** 109 in work/071-examples.txt, 60 of them moved; no older row moves.
- **Mutants.** Five new ones: the old two parts, each part left out, and the one step taken too widely. All five fail
  the edge check, and four of them fail example rows too.
- `make test` is green.

## 5. Size

ESP32-S3 code 391,896 B, 44 less than 1.33.0, with 1,320 B left under the limit of 393,216 B. No stack frame grows, on
the S3 or on the host.
