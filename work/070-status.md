# CAS 070: roots printed that aren't real, where the number under the root is below 0

A wrong answer in every release from 1.8.0 (CAS 041) to 1.32.0, found by casim on 2026-12-24. 1.7.0 refuses these lines.
Ruling: abacus #29694; its hidden set was frozen before this build was sent.

## 1. The fault

A line of degree 2, or a×X^n+k, whose coefficients hold a letter or π is solved by lq_quad and lq_pow. What stands under
the root has to be 0 or more, and that is printed as a row: X^2=-π×Y has Y≤0. Where it holds no letter there is nothing to
print a row about, and cd_note dropped the condition without reading it. So X^2=-π was
`SOLVED: X=SQRT(-π); X=-SQRT(-π)` with the complex bit off, two roots that aren't real. X^3=-π printed (-π)^(1÷3), which
is a complex number to a calculator, for the real root -π^(1÷3).

## 2. What it does

With the bit off, and r what stands under the root, with no letter in it:

| r | n even (and degree 2) | n odd |
|---|---|---|
| shown below 0 | NO REAL ROOTS, with a's rows | the real root, minus outside: X^3=-π is X=-π^(1÷3) |
| shown above 0 | as before | as before |
| its sign not shown, or a hidden 0 | refused | refused |

- r decides, not the line: X^2+2×Y×X+Y^2+π=0 is NO REAL ROOTS, as X^2+2×Y×X+Y^2+1=0 was.
- A hidden 0 is a constant that is 0 but isn't seen to be, such as LOG(2)×LN(10)-LN(2). X^2=π×(LOG(2)×LN(10)-LN(2)) printed
  true roots before, and is NOT_NUMERIC now, because nothing shows that they are real.
- Rows for letters stay as they were: X^2=-π×Y with Y≤0, Y×X^2=-π with Y<0.
- **With the bit on** only an odd n changes: X^3=-π prints the real root in place of one complex root. The other complex
  roots of a power above 2 are still not listed (X^3=-π, X^3=π, X^4=-π).

## 3. The other callers of cd_note

A build of the library that reports every constant cd_note drops, with its sign and the place it came from, was run on
13,565 commands: the documented examples, and limits, series, derivatives, integrals and equations made from constants that
are below 0, 0, or a hidden 0. No constant below 0 and none of unknown sign was dropped anywhere else. The reasons:

- **ls_note** (solve's typed conditions): td_const reads each constant first, and one that fails ends the line.
- **cd_at** (limit and series): the conditions of the text are read before the walk, so a constant below 0 is UNDEFINED
  and one of unknown sign UNDECIDED or UNDEFINED. What does arrive is an exact 0 under a root, at the edge of where it is
  real. The side has been read by then: SQRT(X) at 0 from above is 0, from below and from both sides UNDEFINED.
- **lm_note** (the limit's walk): the same, for LN at 0: LN((X+Y)-Y) at 0 from above is -∞, from below UNDEFINED.
- **td_note**: takes the conditions that hold a letter; constants are decided beside it.
- **td_mixed**, three places: each is reached only when any_letter has just said there is one.
- **kn_back** (EXP, LN, powers, ABS in solve): only with a letter. Without one, eq_sgn reads the sign, and a value
  that can't be reached is NO SOLUTION: EXP(X)=-π.

derive and integrate don't call it. They keep such a constant in the answer: SQRT(-π)×X has derivative SQRT(-π), and
neither has a real value.

## 4. Checks

- **Judged lines.** 3,313 equations at 16,384 B with constants such as π-4, 1-π, LN(2)×π and a hidden 0 as coefficients,
  degree 2 to 12, with and without Y. mpmath decides: each printed root has to be real (bit off) and solve the line, and no
  sign change of the line on a grid from -25 to 25 may be missing.

  | bit off | 1.32.0 | CAS 070 |
  |---|---|---|
  | wrong | 1,184 | 0 |
  | right | 1,935 | 3,118 |
  | refused, or no room for the text | 192 | 193 |
  | not judged | 2 | 2 |

  53 right answers became refusals, each with the hidden 0 in it. 52 lines that were refused are answered. With the bit on
  170 lines changed, all with an odd n, and all are right.
- **The other direction.** 8,400 equations from an earlier survey (EXP, LN, roots, ABS, powers), with the bit off and on:
  the same bytes as 1.32.0.
- **Mutants.** Nine new ones in lq_none, lq_nroot and their two callers, and the two of CAS 041 whose text moved: all 11 are
  caught by the example rows. The full run follows on the release's code.
- `make test` is green.

## 5. Size

ESP32-S3 code 391,940 B, 236 more than 1.32.0, with 1,276 B left under the limit of 393,216 B. No existing function's stack
frame grows, on the S3 or on the host (lq_typed's shrinks from 256 to 240 B on the S3). lq_none is new: 96 B there.
