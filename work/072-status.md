# CAS 072: conditions that were missing, and an integral that was off

Faults in integrate, solve, sum, limit and defint, found by abacus's blind testers and by the sweeps for CAS 071. Rulings:
abacus #30863, #30882, #30884; its review of the first build, #32395, found §2's negative quadratic and powers of letters.

## 1. The faults

| | Line | Up to 1.34.0 | Now | Since |
|---|---|---|---|---|
| 1 | ∫LN(ABS(2×X+2)) | `-X+LN(ABS(X+1))+X×LN(ABS(X+1))` | `-X+LN(ABS(X+1))+X×LN(ABS(2×X+2))` | 1.0.0 |
| 2 | A×SQRT(X)=-A | `NO SOLUTION` | `NO SOLUTION; A≠0` | 1.23.0 |
| 3 | X=LN(-A^2) | `SOLVED: X=LN(-A^2); A<0` | `SOLVED: X=LN(-A^2); -A^2>0` | 1.6.0 |
| 4 | EXP(X+A)=-1, complex bit on | `NO SOLUTION` | `NOT_POLYNOMIAL` | 1.23.0 |
| 4b | (X+A)^(3÷2)=-1, complex bit on | `NO SOLUTION` | `NOT_NUMERIC` | 1.23.0 |
| 4c | LN(X)=(-2)^π, complex bit on | `SOLVED: X=EXP((-2)^π)` | `UNDECIDED` | 1.23.0 |
| 5 | X+0^X=0^X-1 | `SOLVED: X=-1` | `NOT_POLYNOMIAL` | 1.23.0 |
| 6 | X+X^π=X^π-1 | `SOLVED: X=-1` | `NO SOLUTION` | 1.23.0 |
| 7 | X=(-2)^π | `SOLVED: X=(-2)^π` | `UNDEFINED` | 1.6.0 |
| 8 | Σ Y^K×Y^(-K), K from 1 to 100 | `100` | `100; Y≠0` | 1.0.0 |
| 9 | limit of X^π at -2 | `(-2)^π` | `UNDEFINED` | 1.0.0 |
| 10 | ∫(-2)^(π-4) dX from 0 to 1 | `(-2)^(π-4)` | `UNDEFINED` | 0.9.0 |
| 11 | ABS(X-A)=0 | `SOLVED: X=A (MULT 2)` | `SOLVED: X=A` | 1.23.0 |
| 12 | limit of -X at -∞ | `-∞` | `∞` | 1.0.0 |

## 2. The fixes

- **LN(ABS(a×X+b)) (1).** integrate writes LN(ABS(2×X+2)) as LN(ABS(X+1)), which differs by a constant. That is right
  for a term on its own and wrong beside a factor in X, or in a power. There the argument now stays as typed. It loses
  its ABS only where it is above 0 for every X: LN(ABS(-4×X^2-4)) keeps it.
- **Conditions (2, 3).** NO SOLUTION prints its rows. A row -A^2>0 can't be read as one on A, as an even power has no
  sign of A's; it stands as it is.
- **The complex bit (4).** With letters in the line, an EXP or b^X that would have to be negative has complex answers,
  so the line is refused. So it is for u^(p÷q) with p above q, such as (X+A)^(3÷2)=-1; SQRT(X+A)=-1 and
  (X+A)^(1÷3)=-1 have no complex answer either and stay `NO SOLUTION`. LN(X)=t has a root only where t's imaginary part
  is from -π to π, and (-2)^π's is -3.80; a t with such a part is refused (4c).
- **Powers with X in them (5).** Where the exponent isn't known to be whole or not, no row can say where u^v has a
  value. The line is answered only where u is shown above 0, or, with the bit on, below 0. So X^X=X^X, `EVERY X` until
  now, is refused, and 2^X=2^X is still `EVERY X`.
- **Exponents such as π (6, 7, 9, 10).** u^π has the condition of u^0.5, and u^(-π) that of u^(-0.5), in solve, sum, limit
  and defint.
  With the bit on, (-2)^π has a value and X=(-2)^π stays solved; with a letter in the base the row
  stays too: X+(-A-1)^π=(-A-1)^π+1 is `SOLVED: X=1; A≤-1`.
- **Exponents that are whole but don't look it.** LN(8)÷LN(2) is 3. An exponent counts as not whole only where its value
  is shown to be away from every whole number. Where that isn't shown, solve refuses the line (5); limit and sum answer
  as they did.
- **Long sums (8).** Past 64 terms a sum lost the conditions of factors that cancel. It has the rows of a short one now.
- **ABS(u)=0 (11)** is solved as u=0, and ABS(X^2-A)=0 has an answer. MULT is for rational equations only, as
  docs/language.md says; with letters it was printed behind any function: EXP((X-A)^2)=1 and SQRT((X-A)^2)=0 are
  `SOLVED: X=A` now.
- **limit of -X at -∞ (12).** limit takes f(-X) at ∞ there. The X that -(-X) laid bare was replaced a second time, so
  whatever comes down to -X alone gave -∞: X÷(-1), X-2×X, -Y+Y-X. The substitution ends before the result is simplified
  now, in limit, in its series route (1÷X at ∞, seen only in the test build) and in taylor, by the one helper integrate
  has. That saves 516 B on the S3.

## 3. What is lost

Lines that were right and are refused now, because the same shape is wrong elsewhere: X+X^X=X^X-2 (X=-2 holds),
(X^2+X+1)^X=(X^2+X+1)^X, X+X^A=X^A+2, X+X^(LN(8)÷LN(2))=X^(LN(8)÷LN(2))-1. Above, §2.

## 4. Left as it is

- With the bit on, SQRT(1-π), LN(1-π) and (1-π)^0.5 make a line UNDEFINED: X+SQRT(1-π)=SQRT(1-π)+1, though X=1 solves it.
  A trial that let them stand answered LN(X)=SQRT(1-9×π), which has no solution.
- X+A^B=A^B+1 is `SOLVED: X=1`, without a word on where A^B has a value.
- The series of A^π×X at 0 has no A>0, though that of A^0.5×X has it. That belongs with taylor's faults, CAS 073.
- Rows aren't compared with each other: a set such as A<0; A>0 would be printed.

## 5. Checks

- **Powers.** 21,120 lines, made of 20 bases, 24 exponents and six shapes, judged with mpmath at sample values. 3,376
  answers were wrong before; 116 are flagged now, none of them moved. Eight have X in the power and are right (e^64 and
  more is past the judge's precision); the rest are the first line of §4. 3,056 right answers are refused now, §3.
- **Integrals with LN(ABS).** 50,679 lines differentiated numerically: 10,270 wrong before, none now. They had no quadratic
  that is always below 0, and the first build was wrong there. 115,995 more, most with a quadratic without a real root,
  two in three of those below 0: 17,218 wrong before, none now. The judge finds no value to compare in 3,949; the sixteen
  looked at have a typed LN of a number below 0.
- **The CHECK lines of steps.** 28,790 read back from 8,899 walks: 2,167 wrong before, none now.
- **The bit and letters.** 944 lines u^(p÷q)=t, SQRT, EXP and 2^u, their complex roots found by their branches: 188 were a
  false NO SOLUTION; all are refused now, and none is left.
- **Long sums.** Sums of 64 to 150 terms against the same sum of 20: the rows agree in all of 44,443 random draws.
- **Other lines.** Random lines in all operations against 1.34.0: what moves is of §1's kinds.
- **Example rows.** 225 in work/072-examples.txt, 104 of them moved; no older row moves.
- **The golden corpus.** One line moves, to UNDEFINED: the integral of (-2)^TANH(π-4), as 10.
- **Mutants.** 52 new ones, one or more for each condition in the new code; the example rows catch 50, and
  scripts/limit-values.py's series run one more. The one left,
  cx072-neg-below, takes away the sign of an exponent such as -3÷2, which casim turned positive before that point in all of
  7,481 lines.
- **Limits.** scripts/limit-values.py judges 21 plain forms of X, -X and 1÷X at both ends now, by casim's normal route
  and by the series route alone: the 1.34.0 build fails 6 and 10 of them. Of 14,000 random limits and series 20 move,
  each a -X at -∞.
- `make test` is green.

## 6. Size

ESP32-S3 code 392,830 B, 934 more than CAS 071, with 386 B left under the limit of 393,216 B. No stack frame of an
existing function grows, on the S3 or on the host; `td_open`, `kn_neg` and `kn_real` are new, with 32 B
each on the S3. The ESP-IDF component's code is 517,617 B (CAS 071: 516,725).
