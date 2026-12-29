Casimir 1.37.0: a power such as 2^π has a sign now (CAS 075), and the library is smaller (CAS 074). `casim limit 'X^π' X 2 '' RAD` was `UNDECIDED` and is `2^π`. It also mends sixteen kinds of wrong answers, the oldest in every release since 1.0.0.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. `limit '(-2)^(0^X)' X 1 ''` is `UNDEFINED` and should be `1`; `taylor '2+0^X' X 0 0` is `UNDEFINED` and should be `3`; and `limit '(-2)^(SQRT((X-3)^2)-X)' X ∞ ''` is `UNDEFINED`, though it is -1÷8. `taylor '(-X^2)^π' X 0 2` is `0` too. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 15,700 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

## What was wrong, and since when

One line a kind, at 16,384 B, with the complex bit off unless it says so:

| Kind | Example | 1.36.0 | 1.37.0 | Wrong since |
|---|---|---|---|---|
| a limit that isn't real | `limit 'X^(2^π)' X -2 ''` | `(-2)^(2^π)` | `UNDEFINED` | 1.0.0 |
| the same as a solution | `solve 'A×X=(-2)^(2^π)' X` | `SOLVED: X=(-2)^(2^π)÷A; A≠0` | `UNDEFINED` | 1.6.0 |
| a solution under a condition that never holds | `solve '(10^LOG(A)-A)×X=1' X` | `SOLVED: X=-1÷(A-10^LOG(A)); A>0; -A+10^LOG(A)≠0` | `NOT_NUMERIC` | 1.6.0 |
| a base that is 0, taken for a number above 0 | `solve 'X^2=-(π÷2-ATAN(2)-ATAN(1÷2))^(1÷1000000)' X` | `NO REAL ROOTS` | `NOT_NUMERIC` | 1.33.0 |
| a root left out | `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` | `NO SOLUTION` | `UNDECIDED` | 1.23.0 |
| a series said not to exist | `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` | `UNDEFINED` | `UNDECIDED` | 1.0.0 |
| the same, by rounding | `taylor 'X+ASIN(1+(π÷2-ATAN(2)-ATAN(1÷2)))' X 0 1` | `UNDEFINED` | `UNDECIDED` | 1.0.0 |
| the same, where only the derivative's formula breaks down | `taylor 'X^2×(X^(3÷2)-EXP(X))' X 0 2` | `UNDEFINED` | `UNDECIDED` | 1.0.0 |
| a corner that isn't one | `taylor 'X^(5÷3)+ABS(X)' X 0 1` | `UNDEFINED` | `UNDECIDED` | 1.0.0 |
| a value where there is none beside the point | `taylor '(-2)^X' X 0 0` | `1` | `UNDECIDED` | 1.0.0 |
| the same, for a base that is 0 | `taylor '(LOG(2)×LN(10)-LN(2))^X' X 0 0` | `1` | `UNDECIDED` | 1.0.0 |
| a complex value not seen | `--complex solve 'X-2+0×ASIN(X)=0' X` | `NO SOLUTION` | `UNDECIDED` | 1.23.0 |
| a line without a value | `solve 'X^2+SQRT(1-π)×X=0' X` | `NO REAL ROOTS` | `UNDEFINED` | 1.33.0 |
| a line with a value, called undefined | `--complex solve 'X+SQRT(1-π)=SQRT(1-π)+1' X` | `UNDEFINED` | `NOT_NUMERIC` | 1.6.0 |
| a power of 0 that has no value | `limit 'X+0^(-π)' X 1 ''` | `0^(-π)+1` | `UNDEFINED` | 1.0.0; 1.35.0 had it right |
| a power of 0 with X in the exponent | `limit '1÷0^X' X -1 ''` | `0` | `UNDEFINED` | 1.0.0 |

(-2)^(LN(4)÷LN(2)) is 4: the exponent is 2, which shows only once it is worked out. Casimir took such a power for a number that isn't real. Now it says so only when it can show it, and refuses the line when it can't.

Where 1.37.0 refuses a line, Casimir can't settle it yet. The right answers are `NO SOLUTION` in the third row, as 10^LOG(A) is A; X=0 in the fourth and the fifth; the series 5+(X-1), π÷2+X and -X^2 in the next three; X for the one with ABS (it is real for X≥0 only); `UNDEFINED` for the two after it, (-2)^X and the base that is 0; X=2 for the line with ASIN; and X=1 for the last line with the complex bit.

## Weaker than 1.36.0

- A power such as (-2)^(LN(4)÷LN(2)) is refused in limit too, where 1.36.0 was right: the limit of `X+(-2)^(LN(4)÷LN(2))` at 1 was `(-2)^(LN(4)÷LN(2))+1` and is `UNDECIDED`.
- taylor is `UNDECIDED` where a sum holds two poles, also where it was right to say `UNDEFINED`: `SQRT(X)+X^(1÷3)` at 0, order 1. It is also `UNDECIDED` where the point is moved by a number that is 0 and isn't shown to be: `LN(X+(2^π)^2-4^π)`.
- A limit at ∞ or -∞ that needs the sign of a letter for a power of 0 is `UNDECIDED`: `0×0^(K×X)` at -∞ was `0`, without the K<0 it takes.
- taylor gives `(-X^2)^π` at 0 the series `0`; it was `UNDECIDED`, and that power has a value at 0 alone (see Known wrong).
- With the complex bit, `LN(X^2)=LN(-4)` is `NOT_POLYNOMIAL` and was `UNDEFINED`. Its answer is complex.

## What it answers now

| Line | 1.36.0 | 1.37.0 |
|---|---|---|
| `limit 'X^π' X 2 ''` | `UNDECIDED` | `2^π` |
| `taylor 'X^π' X 2 1` | `UNDECIDED` | `2^π+π×(X-2)×2^(π-1)` |
| `sum '((1÷2)^π)^K' K 1 '∞'` | `UNDECIDED` | `-(1÷2)^π÷((1÷2)^π-1)` |
| `solve 'X^2=9-2^π' X` | `NOT_NUMERIC` | `SOLVED: X=SQRT(-2^π+9); X=-SQRT(-2^π+9)` |
| `solve 'X^2=2^π-9' X` | `NOT_NUMERIC` | `NO REAL ROOTS` |
| `solve 'SQRT(X)=2^π-9' X` | `UNDECIDED` | `NO SOLUTION` |
| `simplify 'ABS(2^π-9)'` | `ABS(2^π-9)` | `-2^π+9` |
| `simplify '0^π'` | `0^π` | `0` |
| `simplify '0^(-π)'` | `0^(-π)` | `UNDEFINED` |

Casimir uses such a sign only when the number is more than eight times its largest rounding error away from 0. So `4^π-2^(2×π)`, which is 0, gets no sign, and its ABS stays an ABS.

## How it was checked

- **The bound, against 60 digits.** `ABS(X)=b^e-c` with c set 10^-20 to 10^-35 away from the power, 12,000 lines: Casimir answered 4,548, all rightly.
- **The lines that move.** 2,816 lines, 32 constants in 52 shapes: 1,148 have a new answer. Each was judged by substitution in 60 or more digits or by hand; none is false.
- **A second reader** who hadn't written the code read it twice and found no fault in the bound, but wrong answers where its result is used; they are in the first table. After the repairs a generator tried 14,000 equations: no wrong root and none left out, and four lines `SOLVED` that have no value, as in 1.36.0 (see Known wrong). Of 15,000 series, one that exists is still called `UNDEFINED`, a sum that holds `X^(X+1)` twice so that it cancels.
- **Rows.** 371 new ones in work/075-examples.txt. Ten older rows moved. In one of them a condition goes: `sum 'A^(-LN(8)÷LN(2))×K' K 1 100` was `5050×A^(-LN(8)÷LN(2)); A≠0` and is `5050×A^(-LN(8)÷LN(2))`. The answer itself has no value at A=0, and Casimir sees that now, as 0 to a power below 0 is `UNDEFINED`.
- **Measured:** S3 code 373,610 B, 1.36.0 had 393,100 B, and the component 498,328 B, 1.36.0 had 517,740 B. No released function's frame is larger, on the S3 or on the host. The deepest stack of 56,084 nested lines, estimated from the S3's frames and not read on a board, is as before. On an ESP32-S3 at 240 MHz with an arena of 16,384 B all of the bench's 1,647 lines and 321 step listings give the host's answers; the lines' times add up to 25.35 s, 1.36.0's code took 25.42 s, and no line of more than 100 ms is more than 1.7 % slower. The deepest stack read there is 11,344 B, 1.36.0's 11,360 B. With an arena of 65,536 B four deep lines were read as well: 11,616 B at most, where 1.34.0 took 11,952 B. The board read these times and depths on the code before the last two fixes, both to limit, which add 159 B and make no frame larger.
- **A wider list for the judge.** scripts/near-values.py has constant powers of 0 and divisions by 0^X now, 2,386 lines in all and none false. Before that it missed the last two kinds in the table; the hidden sets and this list found them.
- **Slower:** equations between powers of two bases, because the value of a power with an irrational exponent is worked out now: 2^(4×X)-5×2^(3×X)+5×2^(2×X)+5×2^X-6=0 takes 60 ms on the board and took 34, 2^(X+1)=3^X takes 34 and took 20.
- `make test`: 21 programs with 123,938 checks, as at 1.36.0.
- The golden corpus, 10,822 calls compared byte for byte: 3 moved, all 0 to a power like `0^SIN(1)`.
- Mutants: 31 new ones, all caught by the rows or the corpus. The full run on this code caught 1,256 of 1,278. Of the 22 it left, three have an example row now that catches them, and the other nineteen are explained in work/v1.37.0-mutants.txt; eighteen of those were left on 1.36.0's code too.
- **Hidden sets,** written by a second reader and judged by value: the first two before the change was seen, the last two after reading the plan and a trial version of the change, before the finished code. The sets of 1.34.0, 1.35.0 and 1.36.0 again: no false answer among the 6,000 lines of the first, the same 10 as before in the second, and in the third no right answer has become a false one. The new set for powers has 2,610 lines, and 172 of its answers are false in 1.33.0. What the judge still marks there in 1.37.0 was read line by line: series that hold on one side only, such as X^(π÷2) at 0, points and bounds that are refused, powers of a number below 0 that simplify gives back (see Known wrong), and two slips of the judge. 25 lines of the last two sets that were right are refused now. For the fix of 0^u with X in u, 2,800 more lines: 368 false before it and none after.

## Known wrong in 1.37.0

- **limit** says `UNDEFINED` for a number below 0 to a power that is 0 near the point: `(-2)^(0^X)` at 1 is 1 (since 1.36.0).
- **limit** takes a divisor that is 0^X for a hole at single points, but it is 0 or has no value: `0^X÷0^X` at 1 is `1` and `1÷(1÷0^X)` is `0`; both should be `UNDEFINED` (since 1.0.0).
- **taylor** gives the series 0 to a power that has a value at the point alone: `(-X^2)^(5÷2)` at 0 to order 2 is `0` and should be `UNDEFINED` (since 1.0.0), and so is `(-X^2)^π` (since 1.37.0).
- **simplify** gives a power of a number below 0 back as it stands, also where it can be shown to have no value: `(-5)^SQRT(2)` and `ABS((-5)^SQRT(2))` (since 1.0.0). `0^(-π)` is `UNDEFINED` now.
- **solve** doesn't say where a power without X has a value when its exponent holds a letter: `X+A^B=A^B+1` and `X+(-1)^A=(-1)^A+1` are `SOLVED: X=1`, without a word on where A^B and (-1)^A have a value (since 1.6.0). **sum and defint** don't either, when the power cancels out: `(-1)^A-(-1)^A+K` from 1 to 10 sums to `55` (since 1.0.0), and the integral of `(-1)^A-(-1)^A+X` from 0 to 1 is `1÷2` (since 0.9.0).
- **solve** keeps a power of 0 whose exponent is below 0 when it can't show that: `X+0^(-(1-π)^(LN(4)÷LN(2)))=2` is `SOLVED: X=-0^(-(-π+1)^(LN(4)÷LN(2)))+2`. The exponent is -(1-π)^2, so the power has no value, and neither has the line (since 1.6.0).
- **limit and taylor** say nothing about a letter in an exponent without X: `(X+K)^K` at -1 is `(K-1)^K`, which has a real value only for K>1 or a whole K, and `X^K×X^(-K)` at 0 is `1`, though below 0 it has a real value only for some K. The answers don't say so. The series of `(-1)^A-(-1)^A+X` at 0 is `X`, though (-1)^A has no real value at A=1÷2 (since 1.0.0).
- **taylor** of order 0 takes 0^0 as 1. So `(SIN(X)^2+COS(X)^2-1)^X` at 0 is `1`, though its base is 0 for every X and it has no value below 0; order 1 is `UNDEFINED` (since 1.0.0).
