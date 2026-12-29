Casimir 1.34.0: whole numbers from 2147483648×10^9 up were read with the wrong sign or size, and are read exactly now (CAS 071). `casim solve 'EXP(X)=3E18' X RAD` was `NO SOLUTION` and is `SOLVED: X=LN(3000000000000000000)`. Every release before this one is affected: please update.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` is `NO SOLUTION`, and X=0 solves it. `solve 'X^2+SQRT(1-π)×X=0' X` is `NO REAL ROOTS`, and should be `UNDEFINED`. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong, found on 2026-12-24:** an integral with LN(ABS(a×X+b)) beside a factor in X can be off by a function of X. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`; show steps' `CHECK` line passes there and is wrong too. Also `limit '-X' X -∞ ''` is `-∞`, and should be `∞`; `solve 'X+0^X=0^X-1'` is `SOLVED: X=-1`, though 0^X has no value there; and `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π`, which isn't real. Fixed in [1.35.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.35.0.md).

**Known wrong in every release to 1.33.0, found on 2026-12-24.** A whole number from 2147483648×10^9 to 4294967296×10^9 was read as a number below 0, and one from there to 2^62 as far too small. So solve could say `NO SOLUTION` or `NO REAL ROOTS` for a line that has a solution, and could print roots that don't solve the line, with the complex bit off too. **The number doesn't have to be typed.** casim makes such numbers itself: `SQRT(X)=2E9` was `NO SOLUTION`, because its root is (2×10^9)^2. If you kept answers from lines with numbers above about 10^9, run them again.

## What was wrong, and since when

One line a kind, at 16,384 B, with the complex bit off unless it says so:

| Kind | Example | 1.33.0 | 1.34.0 | Wrong since |
|---|---|---|---|---|
| a false NO SOLUTION | `solve 'SQRT(X)=2E9'` | `NO SOLUTION` | `SOLVED: X=4000000000000000000` | 1.23.0 |
| a false NO REAL ROOTS | `solve 'X^2=1E18×π'` | `NO REAL ROOTS` | `SOLVED: X=-1000000000×SQRT(π); X=1000000000×SQRT(π)` | 1.33.0 |
| false roots of a quadratic | `solve 'X^2=-1E18×π'` | `SOLVED: X=-1000000000×SQRT(-π); X=1000000000×SQRT(-π)` | `NO REAL ROOTS` | 1.8.0 |
| other false roots | `solve 'EXP(X)+3E18=0'` | `SOLVED: X=LN(-3000000000000000000)` | `NO SOLUTION` | 1.23.0 |
| a false family, with the bit on | `--complex solve '2^X=2^61'` | `SOLVED: X=LN(-2305843009213693952)÷LN(2)+(2×K×π÷LN(2)+π÷LN(2))×0i1; K INTEGER` | `SOLVED: X=61+2×K×π÷LN(2)×0i1; K INTEGER` | 1.31.0; `NO SOLUTION` from 1.23.0 |
| ABS with the wrong sign | `simplify 'ABS(3E18×π)'` | `-3000000000000000000×π` | `3000000000000000000×π` | 0.9.0 |
| a definite integral refused | `defint '1÷X' X 1 3E18` | `IMPROPER` | `LN(3000000000000000000)` | 0.9.0 |
| a value for an integral that has none | `defint '1÷X' X -1 3E18` | `LN(3000000000000000000)` | `IMPROPER` | 0.9.0 |
| a limit with the wrong sign | `limit '3E18×X' X ∞ ''` | `-∞` | `∞` | 1.0.0 |
| a limit said not to exist | `limit 'SQRT(X)' X 3E18 ''` | `UNDEFINED` | `1000000000×SQRT(3)` | 1.4.0 |
| a series said not to exist | `taylor 'LN(X+3E18)' X 0 1` | `UNDEFINED` | `LN(3000000000000000000)+X÷3000000000000000000` | 1.0.0 |
| a series where there is none | `taylor 'LN(X-3E18)' X 0 1` | `LN(-3000000000000000000)-X÷3000000000000000000` | `UNDEFINED` | 1.0.0 |
| a sum said not to exist | `sum 'SQRT(3E18)×K' K 1 10` | `UNDEFINED` | `55000000000×SQRT(3)` | 1.4.0 |
| a sum where there is none | `sum 'LN(-3E18)×K' K 1 10` | `55×LN(-3000000000000000000)` | `UNDEFINED` | 1.0.0 |

**The cause.** To read a number's sign casim makes a decimal of it, in two parts: v÷10^9 and the rest. The first part was cast to 32 bits. Now there are three parts, exact for every 64-bit whole number, and a number that fits in 32 bits goes in one step.

## Weaker than 1.33.0

These were right only because of the misread sign, and are refused as their neighbours always were:

- `solve 'LN(X^2)=4294967296000000000'` was `SOLVED` and is `UNDECIDED`, as `LN(X^2)=1E5` is: the answer is past a decimal's range.
- With the complex bit on, `EXP(X^2)=-3E18` was `SOLVED: X=-SQRT(LN(-3000000000000000000)); X=SQRT(LN(-3000000000000000000))` and is `NOT_POLYNOMIAL`, as `EXP(X^2)=-3` is.
- The series of `SQRT(X^2)` at X=2000000000 to order 3 was `2000000000+(X-2000000000)` and is `TOO_LONG`, as it is at 10^9.

And `X^2=1.04^13×π` is `NOT_NUMERIC`, as in 1.32.0; 1.33.0's `NO REAL ROOTS` was false.

## What stays

- **From 2^62 up,** 4611686018427387904, a number is kept as typed and its sign isn't read: `EXP(X)=5E18` is `UNDECIDED`, as before.
- No answer moves in the documented examples or the golden corpus.

## How it was checked

- **Judged lines.** 224,416 random lines in solve, simplify, limit, defint, taylor and sum, many of their numbers of 10 to 19 digits, at 65,536 B, against 1.33.0. 4,695 move, and mpmath judged those. It flagged 20 of the new answers; each was read by hand and is right.
- **The edges.** The conversion is compared with one made digit by digit, for 19 numbers and their negatives on both sides of 2^31, 2147483648×10^9, 4294967296×10^9 and 2^62, and at both ends of the 64-bit range.
- **Rows.** 109 new ones in work/071-examples.txt, 60 of them moved.
- **Measured:** S3 code 391,896 B, 44 less than 1.33.0 (scripts/size-s3.sh's flags), and 1,320 under the limit. No released function's frame is larger, on the S3 or on the host. The ESP-IDF component's code is 516,725 bytes (1.33.0: 516,747).
- README's stack figure is measured with a 16,384-byte arena; it now says so, and advises a 16 KB task with a larger one.
- `make test`: 21 programs with 123,938 checks, as at 1.33.0. `make check`'s standalone programs: 8 with 173,324 checks, 93 more than 1.33.0's 173,231, in tests/incheck_check.c.
- The golden corpus, 10,822 calls compared byte for byte; none moved.
- The docs: every `casim` row of docs/language.md and the units' example files is run, each again through the value check's build: 2,970 commands, 109 more than 1.33.0's tree had at 76566b9 (2,861).
- Mutants: CAS 071's five are caught, each run alone on this code. The full run on 1.33.0's code caught 1,133 of 1,153 (work/v1.33.0-mutants.txt). Ten of the twenty left are 1.29.0's; three were missing tests, and have examples now; seven are guards that no line tried has reached.
- **A hidden set,** written by a second reader before the change was seen, and judged by value: 6,000 lines, 4,151 right, 1,849 refused, none wrong. In 1.33.0, 329 of them are wrong.

## Known wrong in 1.34.0

Found on 2026-12-24 and 2026-12-25 and not fixed here; the next releases take them:

- **limit** of -X, however it is written (`X÷(-1)`, `X-2×X`), at -∞ is `-∞` and should be `∞` (since 1.0.0). `-2×X` and `1-X` are right.
- **integrate,** since 1.0.0: an answer in which LN(ABS(a×X+b)) stands beside a factor in X, or in a power, can be wrong, because a is left out. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`. Show steps' `CHECK` line passes there.
- **solve with X in an exponent,** since 1.23.0: `X+0^X=0^X-1` is `SOLVED: X=-1` and `X^X=X^X` is `EVERY X`, where 0^X and X^X have no real value at every such X. `X+X^π=X^π-1` is `SOLVED: X=-1` too.
- **A number below 0 to a power such as π** has no real value, and gets one: `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π` and `A×X=(-2)^(2^π)` is `SOLVED: X=(-2)^(2^π)÷A; A≠0` (since 1.6.0), the limit of `X^π` at -2 is `(-2)^π` and the sum of `(-2)^π×K` from 1 to 100 is `5050×(-2)^π` (since 1.0.0), and the integral of `(-2)^(π-4)` from 0 to 1 is `(-2)^(π-4)` (since 0.9.0).
- **solve with letters:** `A×SQRT(X)=-A` is `NO SOLUTION` and leaves out A≠0 (since 1.23.0); `X=LN(-A^2)` gives the condition A<0, but no real A works (since 1.6.0). With the complex bit, `EXP(X+A)=-1` and `(X+A)^(3÷2)=-1` are `NO SOLUTION`, and both have complex answers; and `LN(X)=(-2)^π` is `SOLVED: X=EXP((-2)^π)`, which isn't a root (these three since 1.23.0); `X+SQRT(1-π)=SQRT(1-π)+1` is `UNDEFINED`, though X=1 solves it (since 1.6.0).
- **sum** of 65 terms or more loses a condition: `Y^K×Y^(-K)` from 1 to 100 is `100`, without Y≠0 (since 1.0.0).
- **MULT** with letters: a root inside a function can carry a false (MULT 2). `ABS(X-A)=0` and `EXP((X-A)^2)=1` are both `SOLVED: X=A (MULT 2)`; the root is right (since 1.23.0).
- **solve** doesn't say where a power without X has a value when its exponent holds a letter, or is a number such as π: `X+A^B=A^B+1` and `X+(-1)^A=(-1)^A+1` are `SOLVED: X=1`, and so is `X+A^π=A^π+1`, which needs A≥0 (since 1.6.0). **sum and defint** don't either, when the power cancels out: `(-1)^A-(-1)^A+K` from 1 to 10 sums to `55` (since 1.0.0), and the integral of `(-1)^A-(-1)^A+X` from 0 to 1 is `1÷2` (since 0.9.0).
- **limit and taylor** leave conditions out, and are wrong at some points: 0^X at 0 is `1`, and so is K^X, without K>0 (since 1.0.0). Since 1.4.0 `LN(SQRT(K×X))` at 0 from above, `LN(ABS(K×X))` at 0 and `SQRT(ABS(K×X))` at 0 are `UNDEFINED`; the last one's limit is 0, and the first two go to -∞ or have no value, by K.
- **A number below 0 to a power that is whole only once it is worked out,** such as `(-2)^(LN(4)÷LN(2))`, which is 4, is taken as not real. solve can then leave out a root or say `NO SOLUTION` (since 1.23.0): `X÷(X-(-2)^(LN(4)÷LN(2)))=0` is `NO SOLUTION`, though X=0 solves it, and `X×SQRT(X+(-2)^(LN(4)÷LN(2)))=0` gives only `X=-(-2)^(LN(4)÷LN(2))` and leaves out X=0. taylor says `UNDEFINED` (since 1.0.0), as for `X+(-2)^(LN(4)÷LN(2))` at 1, and as a bound or a point such a number is refused.
- **taylor** also says `UNDEFINED` where a constant that is 0, but doesn't fold to 0, comes out on the wrong side of a function's domain by rounding: `X+ASIN(1+(π÷2-ATAN(2)-ATAN(1÷2)))` at 0, whose series is π÷2+X (since 1.0.0).
- **solve** of `X^2+SQRT(1-π)×X=0` is `NO REAL ROOTS` with the complex bit off. SQRT(1-π) has no real value, so it should be `UNDEFINED`, as it was from 1.8.0 to 1.32.0 (since 1.33.0).
- **taylor** can say `UNDEFINED` where the function has a series and only the derivative's formula breaks down at the point: `X^2×(X^(3÷2)-EXP(X))` at 0 to order 2, whose series is -X^2, and `(X^2)^(X+1)` at 0 to order 1, whose series is 0 (since 1.0.0). It takes a root, a power that isn't whole or a LN whose argument is 0 at the point. Of order 0, `(-2)^X` at 0 is `1`, though it has no real value just beside 0 (since 1.0.0).
- **solve** can give a solution under a condition that never holds: `(10^LOG(A)-A)×X=1` is `SOLVED: X=-1÷(A-10^LOG(A)); A>0; -A+10^LOG(A)≠0`, and 10^LOG(A) is A for every A>0 (since 1.6.0).
- **solve** keeps a power of 0 whose exponent is below 0 when it can't show that: `X+0^(-(1-π)^(LN(4)÷LN(2)))=2` is `SOLVED: X=-0^(-(-π+1)^(LN(4)÷LN(2)))+2`. The exponent is -(1-π)^2, so the power has no value, and neither has the line (since 1.6.0).
- **taylor** takes ABS(X) for a corner at 0 also where the function has a value on one side only: `X^(5÷3)+ABS(X)` at 0 to order 1 is `UNDEFINED`, and its series is X (since 1.0.0).
- **With the complex bit, solve** drops a root where ASIN, ACOS, ACOSH or ATANH of it is a complex number: `X-2+0×ASIN(X)=0` is `NO SOLUTION`, and X=2 solves it (since 1.23.0).
- **solve** can take a power for a number above 0 where its base is 0 and doesn't fold to 0: `X^2=-(π÷2-ATAN(2)-ATAN(1÷2))^(1÷1000000)` is `NO REAL ROOTS`, but the right side is 0 and X=0 solves it (since 1.33.0). It takes an exponent below about 1÷1000 in size.
