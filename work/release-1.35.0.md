Casimir 1.35.0: answers that lacked a condition, or stood where there is no real value, and an integral that was off by a function of X (CAS 072). `casim integrate 'LN(ABS(2×X+2))' X RAD` was `-X+LN(ABS(X+1))+X×LN(ABS(X+1))` and is `-X+LN(ABS(X+1))+X×LN(ABS(2×X+2))`. Every release before this one is affected: please update.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` is `NO SOLUTION`, and X=0 solves it. `solve 'X^2+SQRT(1-π)×X=0' X` is `NO REAL ROOTS`, and should be `UNDEFINED`. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong in every release to 1.34.0, found on 2026-12-24.** If you kept an integral with LN(ABS(a×X+b)) beside a factor in X, run it again: show steps' `CHECK` line passed there and was wrong too.

## What was wrong, and since when

One line a kind, at 16,384 B, with the complex bit off unless it says so:

| Kind | Example | 1.34.0 | 1.35.0 | Wrong since |
|---|---|---|---|---|
| a wrong integral | `integrate 'LN(ABS(2×X+2))' X` | `-X+LN(ABS(X+1))+X×LN(ABS(X+1))` | `-X+LN(ABS(X+1))+X×LN(ABS(2×X+2))` | 1.0.0 |
| no condition at NO SOLUTION | `solve 'A×SQRT(X)=-A'` | `NO SOLUTION` | `NO SOLUTION; A≠0` | 1.23.0 |
| a condition that allows what can't be | `solve 'X=LN(-A^2)'` | `SOLVED: X=LN(-A^2); A<0` | `SOLVED: X=LN(-A^2); -A^2>0` | 1.6.0 |
| a false NO SOLUTION, with the bit on | `--complex solve 'EXP(X+A)=-1'` | `NO SOLUTION` | `NOT_POLYNOMIAL` | 1.23.0 |
| the same for a power above 1 | `--complex solve '(X+A)^(3÷2)=-1'` | `NO SOLUTION` | `NOT_NUMERIC` | 1.23.0 |
| a false root, with the bit on | `--complex solve 'LN(X)=(-2)^π'` | `SOLVED: X=EXP((-2)^π)` | `UNDECIDED` | 1.23.0 |
| a root where the line has no value | `solve 'X+0^X=0^X-1'` | `SOLVED: X=-1` | `NOT_POLYNOMIAL` | 1.23.0 |
| EVERY X where it isn't | `solve 'X^X=X^X'` | `EVERY X` | `NOT_POLYNOMIAL` | 1.23.0 |
| the same with X^π | `solve 'X+X^π=X^π-1'` | `SOLVED: X=-1` | `NO SOLUTION` | 1.23.0 |
| a root that isn't real | `solve 'X=(-2)^π'` | `SOLVED: X=(-2)^π` | `UNDEFINED` | 1.6.0 |
| no condition on a letter's power | `solve 'X+A^π=A^π+1'` | `SOLVED: X=1` | `SOLVED: X=1; A≥0` | 1.6.0 |
| a limit where there is none | `limit 'X^π' X -2 ''` | `(-2)^π` | `UNDEFINED` | 1.0.0 |
| a definite integral where there is none | `defint '(-2)^(π-4)' X 0 1` | `(-2)^(π-4)` | `UNDEFINED` | 0.9.0 |
| a long sum without its condition | `sum 'Y^K×Y^(-K)' K 1 100` | `100` | `100; Y≠0` | 1.0.0 |
| the wrong sign at -∞ | `limit '-X' X -∞ ''` | `-∞` | `∞` | 1.0.0 |
| MULT 2 for a single root | `solve 'ABS(X-A)=0'` | `SOLVED: X=A (MULT 2)` | `SOLVED: X=A` | 1.23.0 |

The limit at -∞ was wrong for whatever comes down to -X alone, such as `X÷(-1)` and `X-2×X`; `-2×X` and `1-X` were right.

MULT is printed for rational equations only, and now with letters too: `EXP((X-A)^2)=1` and `SQRT((X-A)^2)=0` are `SOLVED: X=A`, without MULT 2. `ABS(X^2-A)=0`, refused before, is `SOLVED: X=SQRT(A); X=-SQRT(A); A≥0`.

## Weaker than 1.34.0

A power with X in it is now answered only where casim can say where it has a value: where its exponent is a whole number or shown not to be one, or its base is shown to be above 0. So some lines that were right are refused:

- `X+X^X=X^X-2` was `SOLVED: X=-2`; `(X^2+X+1)^X=(X^2+X+1)^X` was `EVERY X`; `X+X^A=X^A+B` was `SOLVED: X=B`. All are `NOT_POLYNOMIAL`. `2^X=2^X` stays `EVERY X`.
- `X+X^(LN(8)÷LN(2))=X^(LN(8)÷LN(2))-1` was `SOLVED: X=-1` and is `NOT_POLYNOMIAL`: LN(8)÷LN(2) is 3, but casim can't show that it is whole.

Two more say less than they did:

- With the complex bit on, a letter's power such as A^π now gives A≥0 too, as SQRT(A) and A^(1÷3) always have: `X-A^SQRT(2)=0` was `SOLVED: X=A^SQRT(2)` and is `SOLVED: X=A^SQRT(2); A≥0`. For A<0 the power has a complex value, so that root is left out.
- `defint 'A^π-A^π+X' X 0 1` was `1÷2` and is `BAD_ARG`, as it was with SQRT(A) in place of A^π: there is a value only for A≥0, and defint refuses a condition on a letter unless the answer shows where it comes from. A^π×X still gives `A^π÷2`.

## How it was checked

- **Powers.** 21,120 lines in solve, from 20 bases, 24 exponents and six shapes, judged with mpmath. 3,376 answers were wrong in 1.34.0. 116 are flagged now, none of them moved: eight are right, and the others are `X+A^A=A^A+1` and its like, below. 3,056 right answers are refused now, as above.
- **Integrals with LN(ABS).** 166,674 lines, differentiated numerically: 27,488 were wrong, none is now. Of 28,790 CHECK lines in show steps, 2,167 were wrong and none is now.
- **The complex bit with letters.** 944 lines of powers, SQRT, EXP and 2^u, their complex roots worked out by branches: 188 were a false `NO SOLUTION`; all are refused now.
- **Limits.** scripts/limit-values.py now judges 21 plain forms of X, -X and 1÷X at both ends. Of 14,000 random limits and series 20 move, each of them -X at -∞.
- **Rows.** 225 new ones in work/072-examples.txt, 104 of them moved.
- **Measured:** S3 code 392,314 B, 418 more than 1.34.0 (scripts/size-s3.sh's flags), and 902 under the limit. No released function's frame is larger, on the S3 or on the host. The ESP-IDF component's code is 517,025 bytes (1.34.0: 516,725).
- `make test`: 21 programs with 123,938 checks, as at 1.34.0.
- The golden corpus, 10,822 calls compared byte for byte; one moved, to `UNDEFINED` (tests/golden/moved/cas-072.txt).
- Mutants: 52 new ones, 51 caught by the rows and scripts/limit-values.py; the last takes away a guard that none of 7,481 lines reached. There was no full run on this code: the last is on 1.33.0's (work/v1.33.0-mutants.txt), and the next is on 1.36.0's.
- **Hidden sets,** written by a second reader before the change was seen, and judged by value. 1.34.0's 6,000 lines again: none wrong. 3,050 new ones: 1,487 right, 1,443 refused, no root lost, and 10 wrong, all of them a power whose exponent holds a letter, below. The other 110 couldn't be judged. In 1.33.0, 389 are wrong and 371 leave out a root.

## Known wrong in 1.35.0

- **With the complex bit,** a root or LN of a constant below 0 that isn't a plain number makes a line `UNDEFINED`: `X+SQRT(1-π)=SQRT(1-π)+1`, though X=1 solves it (since 1.6.0).
- **solve** doesn't say where a power without X has a value when its exponent holds a letter: `X+A^B=A^B+1` and `X+(-1)^A=(-1)^A+1` are `SOLVED: X=1`, without a word on where A^B and (-1)^A have a value (since 1.6.0). **sum and defint** don't either, when the power cancels out: `(-1)^A-(-1)^A+K` from 1 to 10 sums to `55` (since 1.0.0), and the integral of `(-1)^A-(-1)^A+X` from 0 to 1 is `1÷2` (since 0.9.0).
- **limit and taylor** leave conditions out, and are wrong at some points: 0^X and K^X at 0 are `1`, and the series of `A^π×X` at 0 has no A>0. Since 1.4.0 `LN(SQRT(K×X))` at 0 from above, `LN(ABS(K×X))` at 0 and `SQRT(ABS(K×X))` at 0 are `UNDEFINED`; the last one's limit is 0, and the first two go to -∞ or have no value, by K.
- **A number below 0 to a power that is whole only once it is worked out,** such as `(-2)^(LN(4)÷LN(2))`, which is 4, is taken as not real. solve can then leave out a root or say `NO SOLUTION` (since 1.23.0): `X÷(X-(-2)^(LN(4)÷LN(2)))=0` is `NO SOLUTION`, though X=0 solves it, and `X×SQRT(X+(-2)^(LN(4)÷LN(2)))=0` gives only `X=-(-2)^(LN(4)÷LN(2))` and leaves out X=0. taylor says `UNDEFINED` (since 1.0.0), as for `X+(-2)^(LN(4)÷LN(2))` at 1, and as a bound or a point such a number is refused.
- **taylor** also says `UNDEFINED` where a constant that is 0, but doesn't fold to 0, comes out on the wrong side of a function's domain by rounding: `X+ASIN(1+(π÷2-ATAN(2)-ATAN(1÷2)))` at 0, whose series is π÷2+X (since 1.0.0).
- **solve** of `X^2+SQRT(1-π)×X=0` is `NO REAL ROOTS` with the complex bit off. SQRT(1-π) has no real value, so it should be `UNDEFINED`, as it was from 1.8.0 to 1.32.0 (since 1.33.0).
- **taylor** can say `UNDEFINED` where the function has a series and only the derivative's formula breaks down at the point: `X^2×(X^(3÷2)-EXP(X))` at 0 to order 2, whose series is -X^2, and `(X^2)^(X+1)` at 0 to order 1, whose series is 0 (since 1.0.0). It takes a root, a power that isn't whole or a LN whose argument is 0 at the point. Of order 0, `(-2)^X` at 0 is `1`, though it has no real value just beside 0 (since 1.0.0).
- **A number below 0 to a power that isn't whole** has no real value, and gets one where Casimir can't show that the exponent isn't whole: `A×X=(-2)^(2^π)` is `SOLVED: X=(-2)^(2^π)÷A; A≠0` (since 1.6.0), and the limit of `X^(2^π)` at -2 is `(-2)^(2^π)` (since 1.0.0).
- **solve** can give a solution under a condition that never holds: `(10^LOG(A)-A)×X=1` is `SOLVED: X=-1÷(A-10^LOG(A)); A>0; -A+10^LOG(A)≠0`, and 10^LOG(A) is A for every A>0 (since 1.6.0).
- **solve** keeps a power of 0 whose exponent is below 0 when it can't show that: `X+0^(-(1-π)^(LN(4)÷LN(2)))=2` is `SOLVED: X=-0^(-(-π+1)^(LN(4)÷LN(2)))+2`. The exponent is -(1-π)^2, so the power has no value, and neither has the line (since 1.6.0).
- **taylor** takes ABS(X) for a corner at 0 also where the function has a value on one side only: `X^(5÷3)+ABS(X)` at 0 to order 1 is `UNDEFINED`, and its series is X (since 1.0.0).
- **With the complex bit, solve** drops a root where ASIN, ACOS, ACOSH or ATANH of it is a complex number: `X-2+0×ASIN(X)=0` is `NO SOLUTION`, and X=2 solves it (since 1.23.0).
- **solve** can take a power for a number above 0 where its base is 0 and doesn't fold to 0: `X^2=-(π÷2-ATAN(2)-ATAN(1÷2))^(1÷1000000)` is `NO REAL ROOTS`, but the right side is 0 and X=0 solves it (since 1.33.0). It takes an exponent below about 1÷1000 in size.
