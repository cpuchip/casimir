# CAS 072: conditions that were missing, and an integral that was off

Faults in integrate, solve, sum, limit and defint, found by abacus's blind testers and by the sweeps for CAS 071. Rulings:
abacus #30863, #30882, #30884.

## 1. The faults

| | Line | Up to 1.34.0 | Now | Since |
|---|---|---|---|---|
| 1 | ∫LN(ABS(2×X+2)) | `-X+LN(ABS(X+1))+X×LN(ABS(X+1))` | `-X+LN(ABS(X+1))+X×LN(ABS(2×X+2))` | 1.0.0 |
| 2 | A×SQRT(X)=-A | `NO SOLUTION` | `NO SOLUTION; A≠0` | 1.23.0 |
| 3 | X=LN(-A^2) | `SOLVED: X=LN(-A^2); A<0` | `SOLVED: X=LN(-A^2); -A^2>0` | 1.6.0 |
| 4 | EXP(X+A)=-1, complex bit on | `NO SOLUTION` | `NOT_POLYNOMIAL` | 1.23.0 |
| 5 | X+0^X=0^X-1 | `SOLVED: X=-1` | `NOT_POLYNOMIAL` | 1.23.0 |
| 6 | X+X^π=X^π-1 | `SOLVED: X=-1` | `NO SOLUTION` | 1.23.0 |
| 7 | X=(-2)^π | `SOLVED: X=(-2)^π` | `UNDEFINED` | 1.6.0 |
| 8 | Σ Y^K×Y^(-K), K from 1 to 100 | `100` | `100; Y≠0` | 1.0.0 |
| 9 | limit of X^π at -2 | `(-2)^π` | `UNDEFINED` | 1.0.0 |
| 10 | ∫(-2)^(π-4) dX from 0 to 1 | `(-2)^(π-4)` | `UNDEFINED` | 0.9.0 |
| 11 | ABS(X-A)=0 | `SOLVED: X=A (MULT 2)` | `SOLVED: X=A` | 1.23.0 |

## 2. The fixes

- **LN(ABS(a×X+b)) (1).** integrate writes LN(ABS(2×X+2)) as LN(ABS(X+1)), which differs by a constant. That is right
  for a term on its own and wrong beside a factor in X, or in a power. There the argument now stays as typed.
- **Conditions (2, 3).** NO SOLUTION prints its rows. A row -A^2>0 can't be read as one on A, as an even power has no
  sign of A's; it stands as it is.
- **The complex bit (4).** With letters in the line, an EXP or b^X that would have to be negative has complex answers,
  so the line is refused.
- **Powers with X in them (5).** Where the exponent isn't known to be whole or not, no row can say where u^v has a
  value. The line is answered only where u is shown above 0, or, with the bit on, below 0. So X^X=X^X, `EVERY X` until
  now, is refused, and 2^X=2^X is still `EVERY X`.
- **Exponents such as π (6, 7, 9, 10).** u^π has the condition of u^0.5, and u^(-π) that of u^(-0.5), in solve, sum, limit
  and defint.
  With the bit on, (-2)^π has a value and X=(-2)^π stays solved.
- **Exponents that are whole but don't look it.** LN(8)÷LN(2) is 3. An exponent counts as not whole only where its value
  is shown to be away from every whole number. Where that isn't shown, solve refuses the line (5); limit and sum answer
  as they did.
- **Long sums (8).** Past 64 terms a sum lost the conditions of factors that cancel. It has the rows of a short one now.
- **ABS(u)=0 (11)** is solved as u=0: no MULT 2, and ABS(X^2-A)=0 has an answer.

## 3. What is lost

Lines that were right and are refused now, because the same shape is wrong elsewhere: X+X^X=X^X-2 (X=-2 holds),
(X^2+X+1)^X=(X^2+X+1)^X, X+X^A=X^A+2, X+X^(LN(8)÷LN(2))=X^(LN(8)÷LN(2))-1. Above, §2.

## 4. Left as it is

- X+A^B=A^B+1 is `SOLVED: X=1`, without a word on where A^B has a value.
- The series of A^π×X at 0 has no A>0, though that of A^0.5×X has it. That belongs with taylor's faults, CAS 073.
- Rows aren't compared with each other: a set such as A<0; A>0 would be printed.

## 5. Checks

- **Powers.** 21,120 lines, made of 20 bases, 24 exponents and six shapes, judged with mpmath at sample values. 3,376
  answers were wrong before; 116 are flagged now, none of them moved. Eight have X in the power and are right (e^64 and
  more is past the judge's precision); the rest are the first line of §4. 3,056 right answers are refused now, §3.
- **Integrals with LN(ABS).** 41,530 lines differentiated numerically: 8,432 wrong before, none now.
- **The CHECK lines of steps.** 27,596 read back from 8,524 walks: 2,082 wrong before, none now.
- **Long sums.** Sums of 64 to 150 terms against the same sum of 20: the rows agree in all of 34,697 random draws.
- **Other lines.** Random lines in all operations against 1.34.0: what moves is of §1's kinds.
- **Example rows.** 132 in work/072-examples.txt, 64 of them moved; no older row moves.
- **The golden corpus.** One line moves, to UNDEFINED: the integral of (-2)^TANH(π-4), as 10.
- **Mutants.** 31 new ones, one or more for each condition in the new code; the example rows catch all of them.
- `make test` is green.

## 6. Size

ESP32-S3 code 392,610 B, 714 more than CAS 071, with 606 B left under the limit of 393,216 B. No stack frame of an
existing function grows, on the S3 or on the host; `td_open` is new, with 32 B on the S3. The ESP-IDF component's code
is 517,493 B (CAS 071: 516,725).
