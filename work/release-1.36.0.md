Casimir 1.36.0: limits and series that had a value where the text has none, or lacked what they need of a letter (CAS 073). `casim limit 'X^X' X 0 '' RAD` was `1` and is `UNDEFINED`, because X^X has no real value just below 0; from above it is still `1`. Every release since 1.0.0 is affected: please update.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. `limit '(-2)^(0^X)' X 1 ''` is `UNDEFINED` and should be `1`; `taylor '2+0^X' X 0 0` is `UNDEFINED` and should be `3`; and `limit '(-2)^(SQRT((X-3)^2)-X)' X ∞ ''` is `UNDEFINED`, though it is -1÷8. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` is `NO SOLUTION`, and X=0 solves it. `solve 'X^2+SQRT(1-π)×X=0' X` is `NO REAL ROOTS`, and should be `UNDEFINED`. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

## What was wrong, and since when

One line a kind, at 16,384 B, with the complex bit off:

| Kind | Example | 1.35.0 | 1.36.0 | Wrong since |
|---|---|---|---|---|
| a limit where there is none | `limit 'X^X' X 0 ''` | `1` | `UNDEFINED` | 1.0.0 |
| the same, a base below 0 | `limit '(-2)^X' X 2 ''` | `4` | `UNDEFINED` | 1.0.0 |
| a power of 0 | `limit '0^X' X 0 +` | `1` | `0` | 1.0.0 |
| a limit that hangs on K | `limit 'SIN(X)×X^K' X 0 ''` | `0` | `UNDECIDED` | 1.0.0 |
| a limit without its condition | `limit 'K^X' X 0 ''` | `1` | `1; K>0` | 1.0.0 |
| the same at a corner | `limit '(ABS(X+K)-ABS(K))÷X' X 0 ''` | `SGN(K)` | `SGN(K); K≠0` | 1.0.0 |
| a false UNDEFINED | `limit 'SQRT(ABS(K×X))' X 0 ''` | `UNDEFINED` | `0` | 1.4.0 |
| the same under LN | `limit 'LN(SQRT(K×X))' X 0 +` | `UNDEFINED` | `UNDECIDED` | 1.4.0 |
| a series where there is none | `taylor 'X^K' X 0 1` | `0^K+K×X×0^(K-1)` | `UNDECIDED` | 1.0.0 |
| a series without its condition | `taylor 'K^X' X 0 1` | `1+X×LN(K)` | `1+X×LN(K); K>0` | 1.0.0 |

**X runs through all real numbers here.** Many people read (-1÷2)^X as a sequence, with X = 1, 2, 3 and so on, and expect the limit 0 at ∞. Between the whole numbers it has no real value, so the answer is `UNDEFINED`.

ABS, ASINH and ACOSH have limits at ∞ and -∞ now: `limit 'ABS(X)' X ∞ ''` was `UNDECIDED` and is `∞`. The condition of ACOS(K+X) at 0 is written `ABS(K)<1`, as taylor writes it, and no longer `-ABS(K)+1>0`.

## Weaker than 1.35.0

- A power with X in its exponent under another such power, as in `((X^2)^(1-X))^(2+X)` at 0, was `0` and is `UNDECIDED`.
- `X×LN(X^K)` at 0 from above was `0; 0^K>0`. The 0 was right and the condition means nothing; it is `UNDECIDED` now.
- `X×0^X` at -1 and at -∞ was `UNDEFINED`, which is right, and is `UNDECIDED`.
- A condition can make a long series too long for the screen's line: `1÷ACOS(K-X^2)` at 1, order 2, is `TOO_LONG`.

## How it was checked

- **A judge of its own.** scripts/near-values.py, now in `make check`, compares each limit and series with the text's own values near the point, for several values of each letter. It refuses its 11 planted wrong answers.
- **A list by hand,** each function and each power alone, at 0, 1, -1, ∞ and -∞ and from each side: 1,469 lines. 1.35.0 had 135 false answers there, and 1.36.0 has none. The list has no constant power of 0 and no division by 0^X, and the hidden sets and a wider list of our own found wrong answers there (below, under Known wrong).
- **Rows.** 131 new ones in work/073-examples.txt, 79 of them moved.
- **Measured:** S3 code 393,100 B, 786 more than 1.35.0 (scripts/size-s3.sh's flags), and 116 under the limit. No released function's frame is larger, on the S3 or on the host. The deepest stack of 20,160 nested limits and series, estimated from the S3's frames and not read on a board, went down by 16 B. The ESP-IDF component's code is 517,740 bytes (1.35.0: 517,025).
- `make test`: 21 programs with 123,938 checks, as at 1.35.0.
- The golden corpus, 10,822 calls compared byte for byte: none moved.
- Mutants: 37 new ones, all caught: 35 by the rows, two by scripts/istep-values.py. The full run on CAS 073's last commit caught 1,227 of 1,247; nineteen survived and one didn't compile (work/v1.36.0-mutants.txt). After it, in this version's commit, the text of review-lnform-in-search was repaired and an example was added for eq057-rows-kept, and both are caught. That leaves eighteen: sixteen that survived on 1.33.0's code too; cx072-neg-below, which changes none of 5,676 random solve lines; and cond-site6-answer, whose line CAS 073 made superfluous.
- **Hidden sets,** written by a second reader and judged by value: 1.34.0's and 1.35.0's before the change was seen, the new one after reading the plan and a trial version of the change, before the finished code. 1.34.0's 6,000 lines again: none wrong. 1.35.0's set: the same 10 wrong as there. In the new set, 4,098 limits and series, 1.35.0 has 461 false answers and 1.36.0 has 28: two are the power of 0 below, which 1.35.0 had right, and 26 are of kinds named below.

## Known wrong in 1.36.0

- **limit** gives back a power of 0 whose exponent is a number below 0 and not a fraction: `X+0^(-π)` at 1 is `0^(-π)+1`, and at ∞ it is `∞`. 0^(-π) has no value, so it should be `UNDEFINED`. **1.35.0 had this right**; the releases before it did not (since 1.0.0). solve and taylor say `UNDEFINED`.
- **limit** doesn't see that 0^X has a value only for X>0 when it is divided by or cancels: `1÷0^X` at -1 is `0` and `0^X-0^X+X` at -1 is `-1`; both should be `UNDEFINED` (since 1.0.0). `1÷0^X` at -∞ is `0` in 1.36.0 only, and was `UNDEFINED`. Where 0^X itself is the divisor, it is 0 or has no value: `0^X÷0^X` at 1 is `1` and should be `UNDEFINED` (since 1.0.0).
- **limit** says `UNDEFINED` for a number below 0 to a power that is 0 near the point: `(-2)^(0^X)` at 1 is 1, and 1.35.0 said so (since 1.36.0).
- **taylor** gives the series 0 to a power that has a value at the point alone: `(-X^2)^(5÷2)` at 0 to order 2 is `0` and should be `UNDEFINED` (since 1.0.0).
- **With the complex bit,** a root or LN of a constant below 0 that isn't a plain number makes a line `UNDEFINED`: `X+SQRT(1-π)=SQRT(1-π)+1`, though X=1 solves it (since 1.6.0).
- **solve** doesn't say where a power without X has a value when its exponent holds a letter: `X+A^B=A^B+1` and `X+(-1)^A=(-1)^A+1` are `SOLVED: X=1`, without a word on where A^B and (-1)^A have a value (since 1.6.0). **sum and defint** don't either, when the power cancels out: `(-1)^A-(-1)^A+K` from 1 to 10 sums to `55` (since 1.0.0), and the integral of `(-1)^A-(-1)^A+X` from 0 to 1 is `1÷2` (since 0.9.0).
- **limit and taylor** say nothing about a letter in an exponent without X: `(X+K)^K` at -1 is `(K-1)^K`, which has a real value only for K>1 or a whole K, and `X^K×X^(-K)` at 0 is `1`, though below 0 it has a real value only for some K. The answers don't say so. The series of `(-1)^A-(-1)^A+X` at 0 is `X`, though (-1)^A has no real value at A=1÷2 (since 1.0.0).
- **A number below 0 to a power that isn't whole** has no real value, and gets one where Casimir can't show that the exponent isn't whole: `A×X=(-2)^(2^π)` is `SOLVED: X=(-2)^(2^π)÷A; A≠0` (since 1.6.0), and the limit of `X^(2^π)` at -2 is `(-2)^(2^π)` (since 1.0.0).
- **taylor** of order 0 takes 0^0 as 1. So `(SIN(X)^2+COS(X)^2-1)^X` at 0 is `1`, though its base is 0 for every X and it has no value below 0; order 1 is `UNDEFINED` (since 1.0.0).
- **A number below 0 to a power that is whole only once it is worked out,** such as `(-2)^(LN(4)÷LN(2))`, which is 4, is taken as not real. solve can then leave out a root or say `NO SOLUTION` (since 1.23.0): `X÷(X-(-2)^(LN(4)÷LN(2)))=0` is `NO SOLUTION`, though X=0 solves it, and `X×SQRT(X+(-2)^(LN(4)÷LN(2)))=0` gives only `X=-(-2)^(LN(4)÷LN(2))` and leaves out X=0. taylor says `UNDEFINED` (since 1.0.0), as for `X+(-2)^(LN(4)÷LN(2))` at 1, and as a bound or a point such a number is refused.
- **taylor** also says `UNDEFINED` where a constant that is 0, but doesn't fold to 0, comes out on the wrong side of a function's domain by rounding: `X+ASIN(1+(π÷2-ATAN(2)-ATAN(1÷2)))` at 0, whose series is π÷2+X (since 1.0.0).
- **solve** of `X^2+SQRT(1-π)×X=0` is `NO REAL ROOTS` with the complex bit off. SQRT(1-π) has no real value, so it should be `UNDEFINED`, as it was from 1.8.0 to 1.32.0 (since 1.33.0).
- **taylor** can say `UNDEFINED` where the function has a series and only the derivative's formula breaks down at the point: `X^2×(X^(3÷2)-EXP(X))` at 0 to order 2, whose series is -X^2, and `(X^2)^(X+1)` at 0 to order 1, whose series is 0 (since 1.0.0). It takes a root, a power that isn't whole or a LN whose argument is 0 at the point. Of order 0, `(-2)^X` at 0 is `1`, though it has no real value just beside 0 (since 1.0.0).
- **solve** can give a solution under a condition that never holds: `(10^LOG(A)-A)×X=1` is `SOLVED: X=-1÷(A-10^LOG(A)); A>0; -A+10^LOG(A)≠0`, and 10^LOG(A) is A for every A>0 (since 1.6.0).
- **solve** keeps a power of 0 whose exponent is below 0 when it can't show that: `X+0^(-(1-π)^(LN(4)÷LN(2)))=2` is `SOLVED: X=-0^(-(-π+1)^(LN(4)÷LN(2)))+2`. The exponent is -(1-π)^2, so the power has no value, and neither has the line (since 1.6.0).
- **taylor** takes ABS(X) for a corner at 0 also where the function has a value on one side only: `X^(5÷3)+ABS(X)` at 0 to order 1 is `UNDEFINED`, and its series is X (since 1.0.0).
- **With the complex bit, solve** drops a root where ASIN, ACOS, ACOSH or ATANH of it is a complex number: `X-2+0×ASIN(X)=0` is `NO SOLUTION`, and X=2 solves it (since 1.23.0).
- **solve** can take a power for a number above 0 where its base is 0 and doesn't fold to 0: `X^2=-(π÷2-ATAN(2)-ATAN(1÷2))^(1÷1000000)` is `NO REAL ROOTS`, but the right side is 0 and X=0 solves it (since 1.33.0). It takes an exponent below about 1÷1000 in size.

## Refused, though it has an answer

A power of a number above 0 with an exponent that isn't rational, where the limit is the power's own value: `X^π` at 2 and `2^X` at π are `UNDECIDED`, not 2^π, and so is their series (since 1.0.0). Casimir gives such a value only when it can bound its rounding error, and it has no bound for these powers yet.
