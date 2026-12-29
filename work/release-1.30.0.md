Casimir 1.30.0: the five known families of wrong answers in 1.29.0 are fixed (CAS 067), all of them under the complex bit. `casim --complex solve '(X+2)÷(LN(X)-2)=0' X RAD` was `NO SOLUTION` and is `SOLVED: X=-2`. The price is that `EVERY X` is now printed under the bit only where it can be shown for complex X too, and 1,825 of 17,530 test lines that were right are refused. Two kinds of answer under the bit are still wrong, and older than this release: the complex X of an EXP, and of an ABS, aren't searched (Still wrong under the complex bit, below). **Corrected after the release:** where a root, LN or LOG of X stands inside the ABS or EXP, real X are left out too: `--complex solve 'ABS(SQRT(X))=2'` is `SOLVED: X=4`, and X=-4 solves it as well (same section).

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` is `NO SOLUTION`, and X=0 solves it. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong, found on 2026-12-24:** an integral with LN(ABS(a×X+b)) beside a factor in X can be off by a function of X. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`; show steps' `CHECK` line passes there and is wrong too. Also `limit '-X' X -∞ ''` is `-∞`, and should be `∞`; `solve 'X+0^X=0^X-1'` is `SOLVED: X=-1`, though 0^X has no value there; and `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π`, which isn't real. Fixed in [1.35.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.35.0.md).

**Known wrong, found on 2026-12-24:** a whole number from 2147483648×10^9 up, typed or made by casim on the way, is read with the wrong sign or size: `solve 'SQRT(X)=2E9'` is `NO SOLUTION`, though X=4000000000000000000 solves it; `limit '3E18×X' X ∞ ''` is `-∞`, and `simplify 'ABS(3E18×π)'` is `-3000000000000000000×π`. Fixed in [1.34.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.34.0.md).

**Known wrong, found on 2026-12-24, with the complex bit off:** a quadratic or a pure power of X can be `SOLVED` where it has no real root, if the number under the root is below 0 and holds π: `casim solve 'X^2=-π' X RAD` is `SOLVED: X=SQRT(-π); X=-SQRT(-π)`, and no real X solves it. Fixed in [1.33.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.33.0.md).

**Known wrong, found on 2026-12-23, with the complex bit off or on:** where a divisor holds a root or ABS plus something, such as SQRT(u)+a or ABS(u)+a, a root of the line at which SQRT(u) or ABS(u) equals a is lost. `casim --arena 16384 solve 'X÷(ABS(X)+1)=1÷2' X RAD` is `NO SOLUTION`, though X=1 solves it. With the bit off, a root is lost as well where it makes a radicand with a base power 0: `(X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0` is `SOLVED: X=1`, without X=LN(3)÷LN(2). **With the bit on, this release often prints a false X** where a line has an ABS in a divisor: `4÷(2÷(ABS(X-1)+1)+2)=1` is `SOLVED: X=0; X=1; X=2`, and only X=1 is right, and `1÷((ABS(X)+1)×(X+2))+1÷((ABS(X)+1)×(X+3))=0` is `SOLVED: X=-5÷2; X=-1; X=1`, and only X=-5÷2 is right. One fraction is enough: `X^2÷(ABS(X^2-1)+1)=10-X^2` is `SOLVED: X=-3; X=0; X=3`, and X=0 is false. It can also do so where a typed divisor is 0, with a root or an ABS: `(X-1)÷(X÷(ABS(X)+1)-1÷2)=0` is `SOLVED: X=1`, and nothing solves it. 1.32.0 fixes this; its notes say more.

## What's new since 1.29.0

Without the complex bit nothing moves. With it, five families are fixed (CAS 067, accepted at 5fe7ccb, abacus #28060). Each line below is run by script on both versions, at 16,384 B (the calculator's arena) and at 8,800 B (the command line's default); the two print alike but where 8,800 B is named.

**a. A real root over a divisor whose LN, LOG or SQRT is of a number below 0.** Under the bit LN(-2) has a value, so the divisor does too, and the root stays.

| `--complex solve` | 1.29.0 | 1.30.0 |
|---|---|---|
| `(X+2)÷(LN(X)-2)=0` | `NO SOLUTION` | `SOLVED: X=-2` |
| `(X^2-3)÷(SQRT(X)-3)=0` (`NO_ROOM` in both at 8,800 B) | `SOLVED: X=SQRT(3)` | `SOLVED: X=-SQRT(3); X=SQRT(3)` |
| `(X-2)÷(LN(-X)-2)=0` | `NO SOLUTION` | `SOLVED: X=2` |

**b. `EVERY X` for a line that some complex X breaks.** ABS(X)^2 isn't X^2 at X=0i1. Such a line is refused now.

| `--complex solve` | 1.29.0 | 1.30.0 |
|---|---|---|
| `ABS(X)^2=X^2` | `EVERY X` | `NOT_POLYNOMIAL` |
| `LN(EXP(X))=X` | `EVERY X` | `NOT_POLYNOMIAL` |
| `LN(X^2)=2×LN(ABS(X))` | `EVERY X; X≠0; ABS(X)>0` | `NOT_POLYNOMIAL` |

**c. The complex X where an ABS is 0.** ABS(u) is 0 exactly where u is.

| `--complex solve` | 1.29.0 | 1.30.0 |
|---|---|---|
| `ABS(X^2+1)=0` | `NO SOLUTION` | `SOLVED: X=-0i1; X=0i1` |
| `ABS(X^2+1)×EXP(X)=0` | `NO SOLUTION` | `SOLVED: X=-0i1; X=0i1` |
| `ABS(X^4+1)=0` | `NO SOLUTION` | `PARTIAL, DEGREE 4 LEFT` |

**d. A real root of an ABS beside a SQRT of a number below 0, in a sum.** The second line is one of CAS 065's own documented examples (work/065-examples.txt), which recorded the wrong answer as right. It is corrected.

| `--complex solve` | 1.29.0 | 1.30.0 |
|---|---|---|
| `SQRT(X)×ABS(X)-3×SQRT(X)=0` (at 8,800 B 1.30.0 is `PARTIAL, DEGREE 1 LEFT: X=0; X=3`) | `SOLVED: X=0; X=3` | `SOLVED: X=-3; X=0; X=3` |
| `SQRT(X)×ABS(X)-2×ABS(X)-3×SQRT(X)+6=0` (`NO_ROOM` in both at 8,800 B) | `SOLVED: X=3; X=4` | `SOLVED: X=-3; X=3; X=4` |

**e. `EVERY X` with no word of the complex X where the line has no value.** A divisor, or the argument of a LN or LOG, can be 0 at a complex X only. It is a row of the answer now.

| `--complex solve` | 1.29.0 | 1.30.0 |
|---|---|---|
| `(X^2+1)÷(X^2+1)=1` | `EVERY X` | `EVERY X; X^2+1≠0` |
| `LN(X^2+1)=LN(1+X^2)` | `EVERY X` | `EVERY X; X^2+1≠0` |
| `X÷(X^4-1)=X÷(X^4-1)` | `EVERY X; X≠-1; X≠1` | `EVERY X; X^4-1≠0` |

The unit's sweep, judged by a separate evaluator (mpmath): of 17,530 lines 1.29.0 answers 6,293 wrongly, and ~~this release 2~~ this release at least 16. **Corrected after the release:** the judge tried only X's it knew from the line's own polynomials, and small whole numbers. A search of every real X from -50 to 50, made since, finds 14 more lines that leave out a real X, 6 with an ABS and 8 with an EXP (below). 1.29.0 wasn't searched that way. Complex X have had no such search, and an ABS's or EXP's complex X weren't counted as missing where the kinds below name them. The first two, `--complex solve 'ABS(X^2+X+1)^2-ABS(X^2+X+1)=0'` and `--complex solve 'ABS(X^2+X+1)+(X^2+X+1)^2=0'`, leave out X=-0i1 and X=0i1, where the ABS is 1 and not 0 (below).

## Weaker than 1.29.0

All under the bit. Counts are of the same 17,530 lines at 16,384 B, but where another set is named.

- **1,825 right `EVERY X` lines are refused**, `NOT_POLYNOMIAL`. `EVERY X` stands where a row a×X+b>0 or a×X+b≥0 makes X real (`--complex solve 'LN(X)+LN(X)=2×LN(X)'` is still `EVERY X; X>0`), or where the line has no ABS and only functions for which casim has a proof (work/067-status.md, section 3). Any other is refused, true or not:

| Lines | Kind | One of them |
|---|---|---|
| 567 | an ABS | `ABS(X-1)=ABS(1-X)` |
| 518 | LN, LOG or roots of two or more arguments | `LN(1÷(X^2+1))=-LN(X^2+1)` |
| 331 | an argument that isn't rational | `SQRT(X^2+π)^2=X^2+π` |
| 330 | LN or LOG in an exponent | `EXP(LN(X^2-1))=X^2-1` |
| 61 | a repeated factor under a root, or a degree too high to check for one | `SQRT(X^2-2×X+1)^2=(X-1)^2` |
| 9 | an index above 2 | `(X^2+1)^(1÷3)×(X^2+1)^(2÷3)=X^2+1` |
| 9 | a base below 0 | `(-8)^(X)=(-8)^X` |

- **A coefficient that is 0 without casim seeing it.** LOG(2)×LN(10)-LN(2) is 0. With it for X's coefficient a, a row a×X+b>0 doesn't make X real, so the line is refused unless the proof covers it: `--complex solve 'SQRT((LOG(2)×LN(10)-LN(2))×X+2)^2=(LOG(2)×LN(10)-LN(2))×X+2'` was `EVERY X; -X×(LN(2)-LN(10)×LOG(2))+2≥0` and is `NOT_POLYNOMIAL`. 952 lines were written to try this, 840 of them with such a coefficient. 1.29.0 prints `EVERY X` for them all, wrongly for 283. This release prints none wrongly, and refuses 255 that were right, 251 of them with such a coefficient. (114 of the 251 are the cost of 5fe7ccb's fix alone.) None of the 17,530 is such a line.
- **7 lines over a divisor that is 0 for every X** were `NO SOLUTION`, which is right, and are PARTIAL, as casim can't show that the divisor is 0: `--complex solve '(X+2)÷(LOG(X)×LN(10)-LN(X))=0'` is `PARTIAL, DEGREE 1 LEFT`.
- **Room.** Of 5,000 of the lines, 104 that were right are `NO_ROOM` at 8,800 B, 13 at 10,240 B and 1 at 12,288 B. At 16,384 B none of the 17,530 is.

**Not weaker, but longer:** 711 right `EVERY X` lines have one more row, which a row they had already implies. `--complex solve 'LN(X^2×(X^2+1))÷(X^2+1)=LN(X^2×(X^2+1))÷(X^2+1)'` was `EVERY X; X^2×(X^2+1)>0` and is `EVERY X; X^2×(X^2+1)>0; X^2+1≠0`. Rows don't take each other into account, as before.

**The guarantee is unchanged:** an exact answer, or a status that says why not. Never an approximation presented as an answer. The next section's lines break it, and are listed for that reason.

## Still wrong under the complex bit

These are wrong answers, not only gaps. They are older than this release: 1.29.0 prints the same. ~~Without the bit X is real, and the same lines are right.~~ Without the bit the same lines are right in this sense: they give the real X where the typed line has a real value.

**The complex X of an EXP, ALOG or b^X.** Only the real ones are searched, and the answer doesn't say so.

- `--complex solve 'EXP(X^2+1)=1'` is `NO SOLUTION`. That is false: X=0i1 solves it, as EXP(0) is 1. So is `--complex solve 'EXP(X)=-1'`, `NO SOLUTION`, which X=π×0i1 solves.
- `--complex solve 'EXP(X)=2'` is `SOLVED: X=LN(2)`, and leaves out X=LN(2)+2×K×π×0i1 for every other whole K.

1.31.0 changes this. Where the exponent is of degree 1 in X, it is planned to print the whole family (`EXP(X)=2` as X=LN(2)+2×K×π×0i1 with K INTEGER), and a line like EXP(X^2+1)=1 is refused, not called NO SOLUTION.

**The complex X of an ABS that isn't 0.** ABS(u)=c holds on a whole curve of complex X, which casim can't write, and the answer doesn't say so.

- `--complex solve 'ABS(X)=3'` is `SOLVED: X=-3; X=3`, and leaves out X=3×0i1 and every other X at distance 3 from 0.
- `--complex solve 'ABS(X^2+1)=1÷2'` is `NO SOLUTION`. That is false: X=SQRT(2)÷2×0i1 solves it.

~~1.31.0 doesn't change the ABS part.~~ 1.31.0 is planned to refuse the ABS lines of the next kind.

**Real X, where a root, LN or LOG of X stands inside an ABS, EXP, ALOG or b^X** (added after the release). At X=-4 SQRT(X) is 2×0i1, and its ABS is 2. casim solves the ABS or the EXP by the rules of real numbers, as if what stands inside were real at every real X, so an X where it is complex is lost:

| Line, with `--complex` | Prints | Leaves out |
|---|---|---|
| `ABS(SQRT(X))=2` | `SOLVED: X=4` | X=-4 |
| `ABS(SQRT(X)-1)=2` | `SOLVED: X=9` | X=-3 |
| `ABS(LN(X))=4` | `SOLVED: X=EXP(-4); X=EXP(4)` | X=-EXP(SQRT(16-π^2)) and X=-EXP(-SQRT(16-π^2)) |
| `ABS(X^(1÷3))=2` | `SOLVED: X=8` | X=-8 |
| `EXP(SQRT(X))=1` | `SOLVED: X=0` | X=-4×π^2 |
| `EXP(SQRT(X))=-1` | `NO SOLUTION` | X=-π^2 |
| `EXP(2×LN(X))=4` | `SOLVED: X=2` | X=-2 |

A `PARTIAL` line can count too few for the same reason: `--complex solve 'EXP(SQRT(X^3-2))-1=0'` is `PARTIAL, DEGREE 2 LEFT: X=2^(1÷3)`, and many negative X solve it. Such an ABS set equal to 0 is right (`ABS(LN(X))=0` is `SOLVED: X=1`). 1.31.0 is planned to refuse these lines, but for an EXP that undoes a LN, as in the last row.

**A LN, LOG, root or power that isn't whole, of an EXP or ALOG whose exponent has a root, LN or LOG of X** (added after the release). LN(EXP(u)) is read as u, and EXP(u)^k as EXP(k×u). At a real X where u is complex that can fail: at X=-3, EXP(2×LN(X)) is 9 and its root is 3, but EXP(LN(X)) is -3. So a real X is lost, or, where the LN or LOG stands in a divisor, a false one is let through:

| Line, with `--complex` | Prints | Right |
|---|---|---|
| `SQRT(EXP(2×LN(X)))=3` | `SOLVED: X=3` | X=-3 too |
| `EXP(2×LN(X))^(3÷2)=8` | `SOLVED: X=2` | X=-2 too |
| `LN(EXP(2×LN(X)))=2` | `SOLVED: X=EXP(1)` | X=-EXP(1) too |
| `LN(EXP(SQRT(X)))=0` | `SOLVED: X=0` | X=-4×π^2 too, and more |
| `(X+1)÷LN(EXP(2×LN(X)))=0` | `SOLVED: X=-1` | no solution: at X=-1 the divisor is LN(1), 0 |

Each has printed this since 1.26.0, the first release whose complex bit reaches such lines. Without the bit they are right: the first four print the same X, which is each real X where the line's parts are all real, and the last is `NO SOLUTION`. 1.31.0 is planned to read the root and the power from the inside and to refuse the LN and LOG.

**A false complex X, where a root or a power that isn't whole of an EXP, ALOG or b^X is merged with another** (added after the release). EXP(u)^k is read as EXP(k×u), also where u is a plain polynomial. That holds at every real X, and at a complex X where u's imaginary part is above -π and at most π (for b^u and ALOG, times the base's LN). Past that it can fail. At X=2×SQRT(10)×0i1 the imaginary part of X is about 6.3, and there SQRT(EXP(X)) is -EXP(X÷2). So casim cancels the two EXPs, solves X^2+40=0, and prints X that don't solve the typed line:

| Line, with `--complex`, at 16,384 B | Prints | Right |
|---|---|---|
| `X^2×EXP(X÷2)+40×SQRT(EXP(X))=0` | `SOLVED: X=-2×SQRT(10)×0i1; X=2×SQRT(10)×0i1` | neither solves it |
| `X^2×2^(X÷2)+40×SQRT(2^X)=0` | the same | neither solves it |
| `X^2×EXP(X)^(1÷3)+40×EXP(X÷3)=0` | the same | neither solves it |

1.29.0 is the first to print these, as the first that gives a polynomial's complex X beside an EXP. 1.28.0 says `NO SOLUTION`, and so does this release without the bit, where that is right: no real X solves them. 1.31.0 is planned to print such an X only where the reading is shown to hold.

What was searched for others: the 17,530 lines above, 952 with an unseen 0, and the reviewer's own sets (below). They hold sums, products and quotients of polynomials, EXP, LN, LOG, roots and ABS in one variable. ~~No other wrong answer is known in them.~~ The real X above were found after the release, 14 lines of the 17,530. The LN, LOG, root or power of an EXP was found later still, in lines written for it, and then the false complex X, by the reviewer, in lines whose X has a large imaginary part. The first searches held none of those shapes. ~~No other wrong answer is known.~~ Every wrong answer known on 2026-12-23 is of a kind listed in this section. A line of another shape hasn't been tried, and may be wrong too.

## What moves, and the measures

- **What moves**, against 1.29.0: only lines under the complex bit. In the golden corpus nothing, and of 827 documented and golden solve lines two, both CAS 065's own examples: d's second line above, and `--complex solve '(X^2+2)÷(SQRT(ABS(X)-SQRT(2)-2)+X)=0'`, `PARTIAL, DEGREE 2 LEFT` before and `SOLVED: X=SQRT(2)×0i1` now. Of 76,657 older records the reviewer keeps, 166 moved, all under the bit and all for a right reason (abacus #28049, at a7fb93e). Every code span in these notes was run through 1.29.0's binary and this tag's at 8,800 B, 16,384 B and 65,536 B: 85 of 1,233 runs move, on 28 lines. 27 are named in the sections above. The other is `SQRT(X^2+2×X+1)=ABS(X+1)`, from the older items below: under the bit it was `EVERY X; 2×X+X^2+1≥0` and is `NOT_POLYNOMIAL`, for its ABS.
- **Measured:** S3 code 382,892 bytes, 3,607 more than 1.29.0's 379,285, and 10,324 B under decision 107's 393,216 B line (scripts/size-s3.sh's flags, at 5fe7ccb's code). No function's frame is larger, on the S3 (702 functions) or on the host (702). eq_tower's is smaller on both. The ESP-IDF component's code is 508,218 bytes (1.29.0: 505,228).

## How it's tested (at this tag)

- `make test`: 21 programs with 123,531 checks, 7 more than 1.29.0's 123,524, in tests/solve_test.c.
- `make check`'s standalone programs: 8 with 173,231 checks, as at 1.29.0.
- The golden corpus, 10,822 calls compared byte for byte, and the complex golden's 10,299 lines and 523 solve lines; none moved.
- Frame and symbol gates: no frame over 1 KiB, no `pow` linked, and every function's frame against the recorded table.
- The docs: every `casim` row of docs/language.md and the units' example files is run, each again through the value check's build: 2,486 commands, 95 more than 1.29.0's 2,391 (most from work/067-examples.txt).
- The equations solve used to refuse, judged by scripts/eq-check.py's own parser and evaluator at 110 digits: 400 equations in 10 classes, 395 judged right and 5 refused, and 220 of 220 planted wrong lines caught. New: an `EVERY X` under the bit is tried at complex X too.
- CI on every push: `make check` under gcc and clang, `make test`, CMake under gcc and clang, WebAssembly, the ESP-IDF component for the ESP32-S3, and the ESP32-P4 compile with riscv gcc at -Werror.
- Mutants (scripts/mutants.py): 1,006 deliberate faults, 38 of them new with CAS 067. **This release is tagged before the full run.** What has been run:
  - on the unit's first code, a7fb93e: 46, namely 37 of the new ones, the 8 older ones whose text the unit changed, and one more older one. `make test` caught all 46;
  - on this release's code, 5fe7ccb: the 11 on the `EVERY X` rule, the one part of the code that changed after a7fb93e. One is new and 10 are among the 46. All 11 are caught. The other 36 weren't run again on it;
  - the other 959 not on this code at all. The full run on 1.29.0's code ended after this release: 958 of 968 caught, and the ten survivors are the ten known from 1.28.0's (work/v1.29.0-mutants.txt).
- Hidden sets kept by the project's reviewer, independent of this repository. For CAS 067: 1,477 lines, with the bit and without, at 3 arenas, with no failure, and 1,079 more written against the proof, which found the one fault fixed in 5fe7ccb (abacus #28049).

## Not yet, after 1.30.0

New with CAS 067, each a refusal or PARTIAL, never a wrong value:

- **The right lines refused** above, first of all those with an ABS or with LN, LOG or roots of two arguments.
- **A LN, a root or an EXP of a number that isn't real** isn't read in a condition: the root is counted left. `--complex solve '(X^2+1)÷(LN(X)-2)=0'` is `PARTIAL, DEGREE 2 LEFT`, though X=-0i1 and X=0i1 solve it.

Carried from 1.29.0, with CAS 065, each PARTIAL, never a wrong value:

- **An EXP in a condition at a complex X** isn't decided: `--complex solve '(X^2+1)÷(EXP(X)-1)=0'` is `PARTIAL, DEGREE 2 LEFT`, though X=-0i1 and X=0i1 solve it, and so is `--complex solve '(X^2+π^2)÷(EXP(X)+1)=0'`, though nothing solves it.
- **A SQRT factor multiplied through an ABS** has its complex roots counted, not solved, and may count too many: `--complex solve 'SQRT(X^2+X+5)×ABS(X)+2×ABS(X)=0'` is `PARTIAL, DEGREE 2 LEFT: X=0` at 16,384 B, though X=0 is its only answer.
- ~~**A SQRT in a condition beside an ABS:** `--complex solve '(X^2+2)÷(SQRT(ABS(X)-SQRT(2)-2)+X)=0'` is `PARTIAL, DEGREE 2 LEFT`, as at 1.28.0 (but for 8,800 B, where 1.28.0 was `NO_ROOM`). A root of a number below 0 is itself complex, so the condition isn't read as two real parts.~~ Fixed by CAS 067: this line is `SOLVED: X=SQRT(2)×0i1`.

Carried from 1.28.0, with CAS 064, each PARTIAL, a refusal, or as at 1.27.0, never a wrong value:

- **A count that knows u's narrower range:** SQRT(X^2+1) is at least 1, but its polynomial's roots are counted from 0 up, so a root between 0 and 1 keeps the line PARTIAL. 1.28.0's weaker line is one: `(X^2+1)×SQRT(X^2+1)+2×(X^2+1)+3×SQRT(X^2+1)-2=0` is `PARTIAL, DEGREE 3 LEFT` at 16,384 B, though no X solves it.
- **The rest of the line where t = 0 is a root:** with every power positive, t = 0 is solved for itself and the other roots aren't tried, as at 1.27.0. At 16,384 B, `--complex solve '(3-X)^(7÷3)-3×(3-X)^(4÷3)-4×(3-X)^(1÷3)=0'` is `PARTIAL, DEGREE 5 LEFT: X=3`, which leaves out X=-1 and X=4, though both solve it. (At the command line's default 8,800 B it is NO_ROOM, as at 1.27.0.)
- **The complex X of s^p = c:** they are counted left, not printed, since casim has no text for such an X yet.
- **A complex t counts once,** however many principal X it gives: `--complex solve 'X^3+X^(3÷2)+1=0'` is `PARTIAL, DEGREE 2 LEFT`, though four complex X solve it, and `--complex solve 'X^(4÷3)+X^(2÷3)+1=0'` is `PARTIAL, DEGREE 2 LEFT`, though X = −1 alone does.
- **More than 12 terms:** a line whose expansion in X has more than 12 terms isn't read in u, and prints as at 1.27.0.
- **SQRT(LN(X)) beside LN(X):** `SQRT(LN(X))^3+LN(X)+1=0` is `NOT_POLYNOMIAL`, as at 1.27.0.
- **An odd power of u beside ABS(u),** and ABS under the complex bit: these print as at 1.27.0 (`ABS(X-1)^3+X+4=0` is `PARTIAL, DEGREE 6 LEFT`), since |u| = u only for u at or above 0.
- **Room:** at 8,800 B, the command line's default, some of these lines have no room for the new reading and print as at 1.27.0; they answer at the calculator's 16,384 B.

Carried from 1.27.0, with CAS 063, each as at 1.26.0 or PARTIAL, never a wrong value:

- ~~**An even power of SQRT(u) with u ≠ X**, or SQRT(LN(X))^2 beside SQRT(LN(X)): solve reads each term as a number times one kernel, and SQRT(u)^2 = u comes back as a polynomial in X (or a LN term), which it doesn't read in u. `SQRT(X-1)^3+SQRT(X-1)^2+1=0` is `PARTIAL, DEGREE 3 LEFT`, though no X solves it, and `3×SQRT(LN(X))^4-3×SQRT(LN(X))^3+2×SQRT(LN(X))^2+2×SQRT(LN(X))+4=0` is `NOT_POLYNOMIAL`. With odd powers only, `SQRT(X-1)^3+SQRT(X-1)+1=0` is `NO SOLUTION`.~~ Fixed by CAS 064 (1.28.0's notes) for u a polynomial in X: `SQRT(X-1)^3+SQRT(X-1)^2+1=0` is `NO SOLUTION`. The LN(X) line is still `NOT_POLYNOMIAL` (above).
- **P(0) = 0 with an X at t = 0:** `X^2+X×SQRT(X)+SQRT(X)=0` is `PARTIAL, DEGREE 3 LEFT: X=0`, though X = 0 is its only answer.
- **An odd root's complex t that isn't a principal root:** `--complex solve 'X^(2÷3)+X^(1÷3)+1=0'` and `--complex solve '2×X^(1÷3)-X^(2÷3)=5'` are `PARTIAL, DEGREE 2 LEFT`, and `--complex solve 'X+X^(1÷3)=0'` is `PARTIAL, DEGREE 2 LEFT: X=0`, as at 1.27.0; each needs a branch test for odd roots.
- **ABS under the complex bit** at odd degree: `--complex solve 'ABS(X)^3+ABS(X)+1=0'` is `PARTIAL, DEGREE 3 LEFT`, as at 1.26.0.

Carried from 1.26.0, with CAS 061, each PARTIAL where NO SOLUTION is true, never a wrong value:

- ~~**The root and ABS kernels:** a kernel t = SQRT(...) or ABS(...) is at least 0, so only P's roots at or above 0 count there too; that is its own unit, since a wrong NO SOLUTION would hide at t = 0. `X^2+X×SQRT(X)+2×SQRT(X)+1=0` is `PARTIAL, DEGREE 4 LEFT`.~~ Fixed by CAS 063 (above): it is `NO SOLUTION`.
- **A typed product whose factors are solved apart:** `(EXP(X)+1)×(EXP(4×X)+EXP(X)+1)=0` is `PARTIAL, DEGREE 4 LEFT`, by CAS 059's rule for factors solved apart.
- **A positive root beside a rest with none:** `(EXP(X)-2)×(EXP(4×X)+EXP(X)+1)=0` is `PARTIAL, DEGREE 4 LEFT: X=LN(2)`.
- **A kernel's narrower range:** EXP(X^2) is at least 1, but its P is counted over (0, ∞), so a root in (0, 1) keeps such a line PARTIAL.
- **A relation:** `EXP(3×X)+EXP(X)+1>0` is NOT_POLYNOMIAL, as at 1.25.0.

Carried from 1.26.0, with CAS 062, under the complex bit, each PARTIAL or as at 1.25.0, never a wrong value:

- **EXP of a complex number:** a LN or LOG kernel's complex t is counted left. Where every complex t has |Im t| > π (> π÷LN(10) for LOG), no X comes from it, so 1.25.0's answer was complete: `LN(X)^3+64=0` is `PARTIAL, DEGREE 2 LEFT: X=EXP(-4)` and `LN(X)^2+16=0` `PARTIAL, DEGREE 2 LEFT`. Keeping only the t inside that strip is a later unit (abacus #26412).
- **A root kernel's complex t:** `X^3-SQRT(X^3)+1=0` is ~~`PARTIAL, DEGREE 6 LEFT`~~ `PARTIAL, DEGREE 2 LEFT` since CAS 064, which reads it in t = SQRT(X^3) and counts its two complex t (above); X = t² still isn't put back.
- **Two square roots other than SQRT(A)=SQRT(B):** a sum or difference of two roots with complex candidates is PARTIAL.
- **A quartic that doesn't split:** `--complex solve 'SQRT(X)=X^2+1'` is `PARTIAL, DEGREE 4 LEFT`.
- ~~**Odd roots:** `--complex solve 'X^(2÷3)-X^(1÷3)+1=0'` is `NO SOLUTION`, as at 1.25.0. X = −1 holds on the principal cube root, the one the docs give u^(1÷3) for u < 0, so this NO SOLUTION is a wrong answer, from before 1.26.0 (e^(2πi÷3) − e^(πi÷3) + 1 = 0; abacus #26665).~~ Answered by CAS 063 (above) as `PARTIAL, DEGREE 2 LEFT`, which is sound, though the answer isn't found.
- **The exponentials, ABS and constant logs stay real:** `--complex solve 'EXP(2×X)+EXP(X)+1=0'` is `NO SOLUTION`, though X = ±2πi÷3 solves it; `LN(X^2)=LN(-4)` prints as at 1.25.0.
- **Room:** under the bit, a few lines that 1.25.0 answered at 8,800 B, the command line's default, are NO_ROOM there and answer at the calculator's 16,384 B (1.26.0's notes).

Carried from 1.25.0, with CAS 060, each PARTIAL where NO SOLUTION or NO REAL ROOTS is true, never a wrong value:

- **A relation:** `X^4+X+1>0` is `PARTIAL, DEGREE 4 LEFT`, though it holds for every X; what an inequality answers when its polynomial has no real root is a question of its own.
- **The complex bit:** `casim --complex solve 'X^4+X+1=0' X RAD` is `PARTIAL, DEGREE 4 LEFT`, since its complex roots aren't found, and `casim --complex solve 'LN(X^4+1)-LN(X)=0' X RAD` is `PARTIAL, DEGREE 4 LEFT`, where without the bit it is NO SOLUTION. 1.24.0 already prints NO SOLUTION under the bit for degree-2 lines like these (`LN(X^2+1)-LN(X)=0`, `EXP(2×X)+EXP(X)+1=0`, and CAS 059's `SQRT(X)=X^2+1`); what the bit means on such lines is a question for the reviewer, apart from this release. Answered for LN, LOG and SQRT by CAS 062 (above): under the bit `LN(X^2+1)-LN(X)=0` is `SOLVED: X=(1-SQRT(3)×0i1)÷2; X=(1+SQRT(3)×0i1)÷2` and `SQRT(X)=X^2+1` `PARTIAL, DEGREE 4 LEFT`; `EXP(2×X)+EXP(X)+1=0` stays `NO SOLUTION`, and the two quartics are as at 1.25.0.
- ~~**Real roots only where the kernel can't be:** `casim --arena 16384 solve 'EXP(4×X)-5×EXP(3×X)+4×EXP(2×X)+6×EXP(X)+1=0' X RAD` is `PARTIAL, DEGREE 4 LEFT`. In t = e^X it is t^4-5×t^3+4×t^2+6×t+1, whose two real roots are below 0, where e^X never is. (At the command line's default 8,800 B it is NO_ROOM, as at 1.24.0.)~~ Fixed by CAS 061 (above): `NO SOLUTION` at 16,384 B; still NO_ROOM at 8,800 B.
- **A root found beside a rootless rest, on the LN, LOG and exponential lines:** `(EXP(X)-2)×(EXP(4×X)+EXP(X)+1)=0` is `PARTIAL, DEGREE 4 LEFT: X=LN(2)`; plain solve answers the same shape (`SOLVED, n CPLX`), these paths don't yet.
- **A kernel t = LN(X):** `LN(X)^4+LN(X)+1=0` is `PARTIAL, DEGREE 4 LEFT`, though t^4+t+1 has no real root.
- **A real root that solves nothing:** the count is of the polynomial's real roots, not the line's, so a line whose polynomial has a real root outside the line's domain stays PARTIAL, as at 1.24.0.
- **No steps page shows the count:** `steps solve X^4+X+1=0` ends `ANSWER: NO REAL ROOTS` after its `LEFT: X^4+X+1=0: DEGREE 4 LEFT` page.
- **Two texts for one state:** plain solve prints `NO REAL ROOTS` and the LN, LOG and exponential lines `NO SOLUTION`, as each already did at degree 2 (`X^2+1=0`, `EXP(2×X)+EXP(X)+1=0`). Making them one would change earlier units' lines.
- **Room:** where the count runs out of room, the line is as at 1.24.0: `casim --arena 5120 solve '4×X^8-X^7-4×X^6-X^5+8×X^3+9×X^2+7×X-7=0' X RAD` is `PARTIAL, DEGREE 8 LEFT` (it has two real roots, and at 5,120 B the count can't tell).

CAS 060 changes only lines that 1.24.0 printed PARTIAL (solve, steps solve, EIGENVALUES, EIGENVECTORS) or NOT_INTEGRABLE (integrate and steps integrate, through rule 8). Every code span in the items below was run again at this tag through 1.24.0's binary and this one, as the command it names (a line with = or a relation through solve, with the complex bit and without; a matrix through matrix; the rest through integrate), and every span with no = through solve as well, with the complex bit and without: three items move, each struck where it moves. Everything else prints as at 1.24.0. (The first version of these notes said two: it sent the spans with no = through integrate, and through solve only a list of polynomials chosen by hand, which missed 1.17.0's `X^4+X^3+X^2+X+1`. The reviewer's check found it; every such span now goes through solve, and the third item is struck.)

Carried from 1.24.0, with CAS 059, each PARTIAL where NO SOLUTION is true, never a wrong value:

- **A real root that solves nothing:** the count is of the polynomial's real roots, not the line's, so ~~`SQRT(X+6)=3×X-X^2` is `PARTIAL, DEGREE 4 LEFT`, though both of its polynomial's real roots fail the line~~. Fixed by CAS 064 for a square root of a linear u beside a polynomial (above): that line is `NO SOLUTION`.
- ~~**Real roots only where the kernel can't be:** `X^2+X×SQRT(X)+2×SQRT(X)+1=0` is `PARTIAL, DEGREE 4 LEFT`. In t = SQRT(X) it is t^4+t^3+2×t+1, whose two real roots are below 0, where SQRT(X) never is.~~ Fixed by CAS 063 (above): it is `NO SOLUTION`.
- **Factors solved apart:** `(SQRT(X)-X^2-1)×(X+5)=0` is `PARTIAL, DEGREE 4 LEFT`. The first factor has no real solution and X=-5 has no value in the second; joining the factors' answers, each with its own domain, is a question of its own. Under the complex bit it is `PARTIAL, DEGREE 4 LEFT: X=-5` since 1.26.0, since SQRT(-5) has a value there.
- ~~**Plain solve's polynomials and the lines that reach them:** `X^4+X+1` is `PARTIAL, DEGREE 4 LEFT`, as at 1.23.1, though it has no real root, and so are `LN(X^4+1)-LN(X)=0`, `LOG(X^4+1)=LOG(X)`, `X^3+1÷X=-1` and `EXP(4×X)+EXP(X)+1=0`, which have no solution either. Under `--complex` such a polynomial has complex roots, so its line there couldn't be NO SOLUTION.~~ Fixed by CAS 060 (above): each of these is NO REAL ROOTS or NO SOLUTION; under `--complex` they stay PARTIAL.

Carried from 1.23.0, with CAS 057, each a refusal or a form, as at 1.23.0. CAS 059 changes only lines that 1.23.1 printed PARTIAL, and every example below and in the older items that 1.23.1 printed PARTIAL prints the same at 1.24.0's tag, but the one struck:

- **The shapes still refused** (above): trig, the variable inside and outside a function, two kinds of function, a function beside its own root, three or more square roots, a base with a letter, and L−R 0 on an interval or nowhere. `X×EXP(X)=3` needs a function casim doesn't have (Lambert's W); `SIN(X)=0.5` has infinitely many roots, which a line of roots can't list.
- **No steps:** show steps is BAD_ARG on these lines, as ruled for this unit.
- **An identity with a letter is refused:** `EXP(X)×EXP(-X)=A` is NOT_POLYNOMIAL, though it is EVERY X where A=1 and NO SOLUTION elsewhere.
- **UNDECIDED where a decimal128 bound can't decide** (above), though a sharper bound would: `LOG(LOG(X))=4`, `(2^X-3)×(4^X-9)=0`.
- ~~**A degree-4 polynomial from two square roots is left PARTIAL,** as solve leaves such a quartic, even where it has no real root: `SQRT(X)=X^2+1` is `PARTIAL, DEGREE 4 LEFT`, with the complex bit too.~~ Fixed by CAS 059 for these lines: `SQRT(X)=X^2+1` is `NO SOLUTION`, with the complex bit too. Plain solve's quartic is still PARTIAL (above).
- **The complex bit reaches the rational shape only;** roots, ABS and logs are real, and `SQRT(X)=-2` is NO SOLUTION either way.
- **Rows that always hold, where their form hides it:** on CAS 057's lines a > or ≥ row that always holds is left out where its form shows it (a positive constant, an even power), but `SQRT(X^2+2×X+1)=ABS(X+1)` is `EVERY X; 2×X+X^2+1≥0`, the square expanded. 1.22.0's lines print theirs as before: CAS 041's `X^2=EXP(B)^3` keeps `EXP(B)^3≥0`. Whether to print or drop these rows everywhere is a display question for Michael.
- **Room:** at 8,800 B, 166 of 800 seeded equations were NO_ROOM (70 with two square roots); at 16,384 B none.

Carried from 1.22.0, with CAS 056, each a refusal or a form, as at 1.22.0:

- **No vectors for a root of degree 3 or 4:** `EIGENVECTORS([[0,0,2],[1,0,0],[0,1,0]])` gives `X=2^(1÷3), NO VECTOR: DEGREE 3`, and a biquadratic's nested roots `NO VECTOR: DEGREE 4`, since their entries would need a field past one square root. A factor solve leaves whole gets no page at all, as it has no root on page 0.
- **The plain line is TOO_LONG past 191 bytes,** where the pages fit: `casim matrix "EIGENVECTORS([[1,2,0,0],[3,4,0,0],[0,0,1,2],[0,0,3,4]])" RAD` is TOO_LONG; `casim steps matrix` and the calculator's show steps page it.
- **Each page works the whole answer again,** so a page of a 4×4 can take 80 ms on the S3, and the plain line, which works every page, 395 ms for the same matrix (TOO_LONG there).
- **A matrix carrying a root is refused,** NOT_NUMERIC, as EIGENVALUES refuses it: `EIGENVECTORS([[1,1],[1,1]]×NORM([[1,1]]))`.
- **EIGENVECTORS( is the whole text:** `EIGENVECTORS([[1,2],[3,4]])+1` is `NOT_DIFFERENTIABLE EIGENVECTORS`, since the answer is pages, not a value.
- **Model 33 shows no complex eigenvectors,** as it shows no complex eigenvalues: `casim --model 33 --complex steps matrix "EIGENVECTORS([[0,-1],[1,0]])" X RAD` is `ANSWER: NO REAL ROOTS`.
- **Under →DEC a pure power's root stays a power on every page,** as solve prints it: `X=3^0.25, NO VECTOR: DEGREE 4`; the vectors print exact.
- **Room:** at least 5,560 B of arena, so at 2,048 B every EIGENVECTORS text that reaches solve is NO_ROOM; a refusal found before it still prints.

Carried from 1.21.0, with CAS 055, each a refusal or a form, as at 1.21.0:

- **No numbers for a factor that doesn't split:** `EIGENVALUES([[1,2,3],[4,5,6],[7,8,10]])` is `PARTIAL, DEGREE 3 LEFT; X^3-16×X^2-12×X+3=0`, as solve leaves `X^3-16×X^2-12×X+3`; the polynomial is there for the calculator's numeric solver. Under `--complex` a cubic's complex pair isn't counted either: `EIGENVALUES([[0,0,5],[1,0,-2],[0,1,0]])` is `PARTIAL, DEGREE 3 LEFT; X^3+2×X-5=0`.
- ~~**No eigenvectors:** they may need entries of the form a+b×SQRT(k), which a value can't hold (1.20.0's unlike roots, below).~~ Fixed by CAS 056 (above), as pages of text: the entries a+b×SQRT(k) print, and a value still carries one root.
- **A matrix carrying a root is refused,** NOT_NUMERIC: `EIGENVALUES([[1,1],[1,1]]×NORM([[1,1]]))`, though its eigenvalues are 0 and 2×SQRT(2).
- **EIGENVALUES( is the whole text:** `EIGENVALUES([[1,2],[3,4]])+1` is `NOT_DIFFERENTIABLE EIGENVALUES`, since the answer is a line, not a value.
- **TOO_LONG on the way:** `EIGENVALUES([[2147483647,1],[1,2147483647]])` is TOO_LONG, though its polynomial's coefficients fit below 2^62, since a product on the way passes it.
- **solve's limit holds where the answer is plain:** `EIGENVALUES([[3037000499,0],[0,1]])` is NO_ROOM, as solve's coefficient limit (10^7) refuses its polynomial, though a triangular matrix's eigenvalues are its diagonal.
- **Typed decimals print unmarked:** `EIGENVALUES([[1.5,0],[0,2]])` is `SOLVED: X=3÷2; X=2`, as solve prints its roots; marking them would be a change to solve.
- **Model 33 never shows complex eigenvalues,** as its solve doesn't: `casim --model 33 --complex matrix "EIGENVALUES([[0,-1],[1,0]])" RAD` is `NO REAL ROOTS`.
- **Room:** at least 4,360 B of arena, solve's floor, so at 2,048 B every EIGENVALUES text that reaches solve is NO_ROOM; a refusal found before it still prints.

Carried from 1.20.0, with CAS 054, each a refusal or a form, as at 1.20.0:

- **A sum of unlike roots is refused,** UNLIKE_RADICALS: `NORM([[1,1]])+1` is SQRT(2)+1, which the matrix call can't hold, since each value carries one root; simplify prints `1+SQRT(14)` as `SQRT(14)+1`. ~~Phase 5's eigenvectors may need a+b×SQRT(k) entries, which would answer these.~~ CAS 056's vectors print such entries as text on a page; a value still carries one root, so these stay refused.
- **A root can't be typed as an entry:** `[[SQRT(2),1]]` is NOT_NUMERIC, as at 1.19.0; a root comes in through NORM(.
- **An answer with a root prints entry by entry,** so it can pass the line where the same answer without the root fits: `INVERSE([[1,2,3,4],[5,6,7,8],[2,6,4,8],[3,1,1,2]]×NORM([[1,1]]))` is TOO_LONG (222 bytes), while the inverse without the root prints over one number.
- **A length whose entry is 2^31 or more is refused,** since its square is counted: `NORM([[2147483648]])` is TOO_LONG, though the answer is the entry.
- **Under →DEC a root stays a root,** as in simplify: `NORM([[1,2,3]])` prints `SQRT(14)` under `--decimal`, not 3.74165738677.
- ~~**CAS 052's and 053's matrix lines are slower on the S3 than at 1.19.0, and the cause isn't traced:** over the bench's 25 matrix lines above 2 ms the median ratio is 1.157, and the most a 4×4 of fractions ÷ -9, 2,583 µs to 4,408 µs (b317f5a, 16,384 B); the 907 other lines above 2 ms have a median of 0.997. Every answer is the same, and on the host the line runs 0.1% more instructions in the same time. Where the code sits in flash is one explanation, untested. It is to be traced on the chip, one line at 1.19.0 against 1.20.0, before the eigenvalue units add matrix code.~~ Traced since 1.20.0 (above): misses in the 16 KB instruction cache.
- **No power of a length:** `NORM([[1,2]])^2` is `NOT_DIFFERENTIABLE ^`, as any ^ of a value the matrix call works is; `DOT([[1,2]],[[1,2]])` is `5`.

Carried from 1.19.0, with CAS 053, each a refusal:

- **`casim_matrix` called directly keeps the TOO_LONG** where the one-number form's number passes 2^62 while every entry fits: `INVERSE([[3037000507,0],[0,3037000537]])` is TOO_LONG there. `casim_run`, and so the command line and the calculator, prints it entry by entry (above).
- **INVERSE(A)×B can pass the line where LINSOLVE(A,B) fits,** since a product prints entry by entry and LINSOLVE over one number. Both are exact; the second is the shorter way to write it.
- **Up to 4×4, so a 4-unknown system that has many solutions gets the name, not the solutions:** RREF( of [A|B] would need 4 rows by 5 columns. Up to 3 unknowns, `RREF(` of [A|B] shows them.
- **No power of -1:** `[[1,2],[3,4]]^-1` is `NOT_DIFFERENTIABLE ^`; `INVERSE(` is the way.
- ~~**Eigenvalues aren't there yet:** they're a later matrix unit.~~ Fixed by CAS 055 (above).
Carried from 1.18.0, with CAS 052, each a refusal:

- ~~**No inverse, rank, row reduction or A×X=B yet:** `[[1]]÷[[2]]` is `NOT_DIFFERENTIABLE ÷`.~~ Fixed by CAS 053 (above); `÷` by a matrix is still `NOT_DIFFERENTIABLE ÷`.
- **No letters in a matrix:** `[[X,1]]` is NOT_NUMERIC. Letters get a ruling of their own.
- **No power of a matrix:** `[[1,2],[3,4]]^2` is `NOT_DIFFERENTIABLE ^`; `[[1,2],[3,4]]×[[1,2],[3,4]]` is `[[7,10],[15,22]]`.
- **Values between operations are held to 62 bits,** so a chain can be refused where the whole would fit: `[[2^61]]×[[4]]÷8` is TOO_LONG, grouped as ([[2^61]]×[[4]])÷8, while `[[2^61]]×([[4]]÷8)` is `[[1152921504606846976]]`.
- **A bare row isn't a matrix:** `[1,2,3]` is `NOT_DIFFERENTIABLE [`; `[[1,2,3]]` is one. Kept with vectors (A233): DOT(, CROSS(, NORM( and PROJ( take `[[1,2,3]]` or `[[1],[2],[3]]`.
- **Up to 4×4:** `DET([[2,0,0,0,0]])` is SIZE_MISMATCH.
- **Below 8,800 B, NO_ROOM may come before an answer the rule prints.** The room above is measured, not proven.
- **The calculator can't type a matrix yet:** its entry and display screens are a firmware unit after this one.

CAS 056 reaches only the matrix call and its pages, and nothing moved in the golden corpus, the examples or the reviewer's older sets, so the items below are carried from 1.21.0's notes as written there, but one label: since decision 88 the calculator's arena is 16,384 B, so 1.5.0's refusal that changes kind with the arena names 8,800 B; where one says it was run again, that was at the tag it names.

Carried from 1.17.0, with CAS 051, each a refusal, as at 1.17.0:

- **Cubics aren't solved by formula:** `X^3-2×X-5` is `PARTIAL, DEGREE 3 LEFT`, as at 1.16.0.
- **A complex Y with a×c not a square, under `--complex`:** `X^4+X^2+2` is `PARTIAL, DEGREE 4 LEFT`, since its roots need a fourth root of a complex number; without `--complex` it is `NO REAL ROOTS`.
- **Only a×X^4+b×X^2+c is read:** two biquadratics that factoring leaves as one degree-8 factor stay whole, `(X^4-10×X^2+1)×(X^4-4×X^2+2)` is `PARTIAL, DEGREE 8 LEFT`; a quadratic in X^3 too, `X^6-4×X^3+1` is `PARTIAL, DEGREE 6 LEFT`; and ~~a quartic with an odd term, `X^4+X^3+X^2+X+1`, is `PARTIAL, DEGREE 4 LEFT`~~ fixed by CAS 060 for this example, which has no real root: it is `NO REAL ROOTS` (a quartic with an odd term and real roots, `X^4-X-1`, is still `PARTIAL, DEGREE 4 LEFT`).
- **Large coefficients can pass the line:** `9999991×X^4-9999973×X^2+1` is TOO_LONG, its four nested roots longer than 191 bytes.

Carried from 1.16.0, with CAS 050, each a refusal, as at 1.16.0:

- **Letters and π in an inequality are refused,** NOT_NUMERIC: `A×X>B` and `X^2<π`. The answer turns on a letter's sign, which one line can't say without cases.
- **Quotients and ABS aren't solved as inequalities:** `(X-1)÷(X+2)>0` and `ABS(2×X-1)<5` are NOT_POLYNOMIAL. ~~as their equations are~~ Since CAS 057 their equations answer (`ABS(2×X-1)=5` is `SOLVED: X=-2; X=3`, `(X-1)÷(X+2)=0` is `SOLVED: X=1`); the inequalities are still refused.
- **A chain and ≠ aren't read:** `1<X<2` is SYNTAX 3, and `X≠2` SYNTAX 1.
- **A factor of degree 3 or more that doesn't split gives no set:** `X^3+X+1>0` is `PARTIAL, DEGREE 3 LEFT`, though its one real root decides it.
- **Show steps has no page for an inequality:** `steps solve "X^2<1" X` is BAD_ARG.
- **The calculator can't type a relation yet:** the keys for `<`, `>`, `≤` and `≥` are a firmware unit after this one.

Carried from 1.15.0, with CAS 048, each exact and each printing the same text when simplified again:

- **Roots of different numbers aren't combined:** `2^(5÷6)×5^(1÷6)÷2` stays two roots, and `SQRT(2)×SQRT(3)` stays as written. Where a coefficient overflows only in an intermediate step, the apart form shows it: `(2÷3)^(-77÷2)` is `1350851717672992089×SQRT(2)×SQRT(3)÷549755813888`, which is 3^38×SQRT(6)÷2^39.
- **A radicand whose power holds an n-th power isn't reduced:** `4^(4÷5)` stays, though it is `2×8^(1÷5)`.
- **A root's index isn't reduced:** `9^(1÷4)` stays, though it is `SQRT(3)`. True at 1.14.0 too, but CAS 048 now prints such roots: `(9÷256)^(1÷4)` is `9^(1÷4)÷4`.
- **A product of numbers past 2^62 prints as separate factors:** `10985^(-9÷2)` is `SQRT(65)×(1÷189296941620158125)×(1÷65)`.
- **One row printed twice, in two forms:** limit `((X+K)×ACOS(K))÷(SQRT(1÷3)-K×X)` at -1 prints `3×K+SQRT(3)≠0` beside `K+SQRT(3)÷3≠0`.
- **solve's steps print a pure power's roots before simplify:** for `X^4=9÷2` the PURE POWER line has `X=SQRT(3)÷2^(1÷4)` and the ANSWER line `X=2^(3÷4)×SQRT(3)÷2`. One value in two forms.
- **A longer exact form can pass the line:** taylor `(1+X)^(1÷3)` at 1÷2 to order 6 is TOO_LONG at 8,800 B, 16,384 B and 65,536 B, in RAD and in GRAD, with a 192 B cap or without one, where 1.14.0 printed DECIMAL_FORM with its exact text at each. taylor's 191 B line refuses the rationalized terms whatever the cap, so the answer is gone at every arena measured.

Carried from 1.14.0, with CAS 047, each a refusal, as at 1.14.0:

- **LN of ALOG and LOG of EXP stay refused, even alone,** in integrate and defint: `LN(ALOG(SIN(X)^2×COS(X)))` from 0 to 1 is NOT_INTEGRABLE, where `SIN(X)^2×COS(X)×LN(10)` is `LN(10)×SIN(1)^3÷3`. The refusal isn't the domain check's, and it is conservative.
- **SQRT or a fractional power of EXP isn't read as positive:** `SQRT(EXP(X))^2` in integrate stays NOT_INTEGRABLE, though it is `EXP(X)`, and so do the carried item's `COS(LN(SQRT(EXP(X))^2))` and `SQRT(EXP(X))^2` in defint. Reading them as positive too answers them, but in a measurement of that shape it also made some defint sums NO_ROOM at 2,048 B that are NOT_INTEGRABLE with room (the 2,048 B group item below), so it waits for that item.

Carried from 1.13.0, with CAS 046, each a refusal, as at 1.13.0:

- **integrate doesn't mix its paths term by term:** `COS(X)^2+X^2` is NOT_INTEGRABLE in integrate, and defint answers it from 0 to 1 (`SIN(2)÷4+5÷6`). Both are right; only the coverage differs. integrate answers `SIN(X)^3×COS(X)+X` (`X^2÷2+SIN(X)^4÷4`) because CAS 017's substitution takes it.
- **A group inside a sum is one term:** `X-(SIN(X)^3×COS(X)+X^2)` from 0 to 1 is NOT_INTEGRABLE, since neither way takes `SIN(X)^3×COS(X)+X^2` alone. An outer minus is read through: `-(SIN(X)^3×COS(X)-X)` answers.
- **SIN and COS terms of two angles in one sum are refused,** as CAS 042's method refuses them together: `SIN(X)^3×COS(X)+X+SIN(X+1)^2` from 0 to 1. A term of another angle that the table takes is answered: `COS(X+1)+-SIN(X)×SIN(2×X)` from -1 to 1 is `-SIN(-3)÷6+SIN(-1)÷2-SIN(1)÷2+SIN(2)+SIN(3)÷6`.
- **Where only the group's last step refuses, a small arena says NO_ROOM:** `-(A×SIN(X)^2+COS(X+1)^3)` from 0.5 to 2 is NO_ROOM at 2,048 B and NOT_INTEGRABLE at 65,536 B, since the two angles are seen only once every term is in.

Carried from 1.12.0, with CAS 045, each a refusal, the same at 1.17.0's tag except where struck:

- **LN(EXP(u)) and SQRT(EXP(u))^2 outside CAS 042's form stay NOT_INTEGRABLE:** `LN(EXP(X))` from -1 to 1, `SQRT(EXP(X))^2` from 0 to 1 and `COS(LN(SQRT(EXP(X))^2))` from 0 to 1. integrate's twin has no antiderivative for them through CAS 042's form, and the table reads them as typed.
- ~~**LN(EXP(u)) with u a product or a sum, times another factor, is NOT_INTEGRABLE** in integrate and defint alike~~ Fixed by CAS 047: `2×LN(EXP(SIN(X)^2×COS(X)))` from 0 to 1 is `2×SIN(1)^3÷3`, and the item's other examples answer (above).
- ~~**A sum of a polynomial and a SIN and COS product is NOT_INTEGRABLE in defint, though integrate answers it**~~ Fixed by CAS 046: `SIN(X)^3×COS(X)+X` from -1 to 2 is `COS(-1)^2÷2-COS(-1)^4÷4-COS(2)^2÷2+COS(2)^4÷4+3÷2`.
- **A condition on an argument that isn't linear, and that CAS 045 doesn't decide, is still refused IMPROPER**, as at 1.11.0 (ruled to stay until a row integrate can answer reaches it).

Carried from 1.11.0, with definite SIN and COS integrals (CAS 044), each right in value, printed in canon's form, and the same at 1.17.0's tag:

- **An odd function at a negative bound keeps its sign inside:** `SIN(X)^2` from -1 to 2 is `SIN(-2)÷4-SIN(4)÷4+3÷2`.
- ~~**A radical's power isn't combined with its root:** `SIN(X)^3` from 0 to π÷6 is `-SQRT(3)÷2+3^(3÷2)÷24+2÷3`, which is 2÷3-3×SQRT(3)÷8.~~ Fixed by CAS 048: it is `-3×SQRT(3)÷8+2÷3`.
- **A 0 by symmetry over bounds off the table prints as its terms,** since COS(-1) isn't taken to COS(1): `SIN(X)^3` from -1 to 1 is `COS(-1)-COS(1)-COS(-1)^3÷3+COS(1)^3÷3`, exactly 0. Over the table's bounds the 0 is seen: from -π to π it is `0`.
- **Substitution and parts don't reach defint:** `X×SIN(X)^2` from 0 to π is NOT_INTEGRABLE, as the integrand outside CAS 042's form is.
- ~~**LN(EXP(u)) with X inside u is refused IMPROPER on a finite integrand,** where the right refusal is NOT_INTEGRABLE~~ Fixed by CAS 045, and the right result was the answer, not NOT_INTEGRABLE: 1.11.0's line here was wrong on that point. `COS(LN(EXP(X+1)))` from 1 to 2 is `-SIN(2)+SIN(3)`.

Carried from 1.10.0. With x^n = c under the bit (CAS 043), each the line without the bit, never a wrong value; CAS 044, CAS 045 and CAS 046 reach defint only and CAS 047 LN and LOG of EXP or ALOG only. CAS 051 reaches solve, so these were run again at 1.17.0's tag (deeeab7) and print as written, the 199 and 263 included:

- **Every root doesn't fit the line for most n past 6:** `X^7=1` is `SOLVED, 6 CPLX: X=1` and `X^9=64` `SOLVED, 8 CPLX: X=4^(1÷3)`, with the bit or without it. Of x^n = c for n 2 to 12 over 14 values of c in three modes (462 lines), 199 give every root and 263 the line without the bit.
- **Only a pure power of the variable:** `(X+1)^3=2` is `PARTIAL, DEGREE 3 LEFT` under the bit, as without it. Letters stay as at 1.9.0 (`X^3=A` is `SOLVED: X=A^(1÷3); A≥0` with the bit).

With SIN and COS integrals (CAS 042), each a refusal, never a wrong value, as at 1.10.0 (CAS 044, 045 and 046 change defint's path, not integrate's; CAS 047 changes integrate's domain check for LN and LOG of EXP or ALOG only, and these examples print at 1.17.0's tag as at 1.13.0):

- **A sum with letter or π coefficients runs out of room** at the calculator's 16,384 B more often than one with numbers, since each such coefficient is kept as an expression: `A×SIN(X)^8` needs 17,808 B, `A×SIN(X)^6+π×COS(X)^4` 20,704 B.
- **The degree is 24 in COS(θ) over the whole integrand,** so `SIN(24×X)×SIN(X)` and `SIN(X)^25` are refused though each argument is within 24 times θ.
- **expand doesn't cancel a rational coefficient in letters once π is multiplied in** (π÷(π+A^2×π) beside 1÷(A^2+1)). integrate's check works around it by checking the answer as built; the cause is expand's.
- **Refused, as outside the unit:** a letter in an argument (`SIN(A×X)^2`), arguments with no common angle (`SIN(X)×SIN(X+1)`, `SIN(X)^2+SIN(SQRT(2)×X)^2`), a power of SIN or COS times X (`X×SIN(X)^2`), a quotient (`SIN(X)^2÷COS(X)`), and powers of TAN (`TAN(X)^2`). Their definite integrals are CAS 044's (above).
- **Where substitution and parts run out of room first,** NO_ROOM stands when this path doesn't fit either: `COS(3×X)^4×SIN(2×X)` is NO_ROOM at 8,800 B and answers at 16,384 B. Since CAS 047, `(X+1)×LN(EXP(LN(X)×X))` is NO_ROOM at 8,800 B and NOT_INTEGRABLE at 65,536 B, where 1.13.0 refused it NOT_INTEGRABLE at both.

With quadratics and pure powers (CAS 041), as at 1.10.0 and run again at 1.17.0's tag, each a refusal or a row, never a wrong value:

- **A D below 0 everywhere is refused, not answered.** `X^2+X+A^2+1=0`, whose D is -4×A^2-3, is NOT_NUMERIC, where NO REAL ROOTS would be true. No value is taken from digits for letters.
- **A row the 22 points can't witness refuses.** A letter's sign at the 16 added points is its position mod 4, so E shares A's sign at each of them: `X^2=-A×E` is NOT_NUMERIC, though `X^2=-A×B` is `SOLVED: X=SQRT(-A×B); X=-SQRT(-A×B); -A×B≥0`.
- **Square content left inside the root.** Only numbers' squares and single letters' even powers come out: `X^2=(A-1)^2×B` is `SOLVED: X=SQRT(B-2×A×B+A^2×B); X=-SQRT(B-2×A×B+A^2×B); B-2×A×B+A^2×B≥0`.
- **An odd root with letters asks r≥0,** though a negative r has a real odd root: `X^3=A` prints `A≥0`.
- **An even root of a perfect power is left as a power:** `X^4=A^4` is `SOLVED: X=(A^4)^(1÷4); X=-(A^4)^(1÷4)`, where ABS(A) is the plain form.
- **A row for nothing:** `X^2=A×SQRT(A)` prints `A^(3÷2)≥0` beside `A≥0`.
- **Refused, as outside the unit:** a pure power of a linear u (`(X+1)^3=A` is NOT_NUMERIC), a letter in an exponent (`A=P×(1+R)^N` for R), and degree 3 or more with letters but a pure power. With `--complex`, a letter quadratic prints as without it.

Carried from 1.7.0: CAS 042 reaches integrate only, CAS 043 solve under the complex bit only and CAS 044, 045 and 046 defint only, CAS 047 LN and LOG of EXP or ALOG only, and none of these is any of them; CAS 051 reaches solve, so the solve rows below were run again at 1.17.0's tag (deeeab7) and print as written. New with the zero test (CAS 040), each a refusal or 1.6.0's line, never a wrong value:

- **Refused, though X's coefficient isn't 0.** The coefficient reads 0 at every one of the six points where it has a value: 0 on a region holding them all (`(ABS(A+40)-(A+40))×X=1`, 0 for A≥-40, whose 1.6.0 answer held for A<-40); a factor built to vanish at the points; a part under about 1E-31 of its terms (`(SIN(A)^2+COS(A)^2-1+10^-40)×X=1`); or read at one point only, 0 there (`(4×A-147)×SQRT(A-30)×X=1`, which has a value only at A = 147/4 among the points).
- **A 0 coefficient no point reads prints 1.6.0's line,** SOLVED with a row that never holds: functions the bound doesn't read (`(IP(A)+FP(A)-A)×X=1`, `(10^LOG(A)-A)×X=1`), and a domain holding no point (`(2×LN(A-60)-LN((A-60)^2))×X=1`).
- **canon doesn't multiply out (A-B)×(A+B) where a sum holds it:** `(A^2-(A-B)×(A+B)-B^2)×X=1` printed SOLVED at 1.6.0, and 1.7.0 refuses it only because the point test reads its 0. canon's form is unchanged.

With letters as coefficients (CAS 038 and 039):

- **canon's forms, not a student's:** `(X+A)÷B=C` is `X=B×(C-A÷B); B≠0`, `A×X+B=C` is `X=-(B-C)÷A; A≠0`, `F=9÷5×C+32` for C is `C=5×F÷9-160÷9`, and steps' BOTH SIDES for `V=I×R` is `-I×R+V=0`.
- **A row in the expanded coefficient's form:** `A=(B+C)×H÷2` for H has `-B÷2-C÷2≠0`, and `(A×B-A)×X=B` has `-A+A×B≠0`.
- **A row that always holds, or one left unsolved:** `(SQRT(A)+1)×(X+1)=B` has `SQRT(A)+1≠0`, `(SQRT(A)-1)×X=1` has `SQRT(A)-1≠0` (A≠1), `ACOSH(A)×X=1` has `A≥1; ACOSH(A)≠0` (A>1), and `(A^3-1)×X=1` has `A^3-1≠0`.
- **Refused, NOT_NUMERIC as 1.5.0 refuses them:** var dropping out (`A×(X-1)=A×X`), degree 3 or more with a letter but a pure power (`A×X^3+X=1`), var inside a function or a denominator (`A×SIN(X)=B`; ~~`A÷X=1`~~ since CAS 057 `SOLVED: X=A; A≠0`, as is one function with one value, `A×EXP(X)=B` `SOLVED: X=LN(B÷A); A≠0; B÷A>0`), a condition no row writes (ASIN's ABS(u)≤1, ATANH's ABS(u)<1), model 33's variable i, a constant with neither a letter nor π (`SIN(1)×X=1`), and an answer where the typed text has no value (`X×(X-A)÷(X-A)=A`). ~~pw's first refusal decides whether letters are read at all: `X^2÷X×A=1` is NOT_POLYNOMIAL, and `A×X^2÷X=1` is `SOLVED: X=1÷A; A≠0`.~~ Since CAS 057 both are `SOLVED: X=1÷A; A≠0`. Past six conditions, NO_ROOM (`A×B×C×D×E×F×G×X=1`).

Carried from 1.5.0. CAS 051 reaches solve only, so of these only solve's two (a note that doesn't fit, and the complex roots of a factor of degree 3 or more) were run again at 1.17.0's tag and print as written; the others, not run again, are no unit's above:

- **The typed domain, stricter than it needs to be** (CAS 035):
  - limit's letter conditions at the edge: `SQRT(Y)^2×X` at 1 prints `Y; Y>0`, though Y = 0 has a value, and `ASIN(Y)×X` at 1 prints `ASIN(Y); ABS(Y)<1`, though |Y| = 1 has one;
  - `SQRT(X^2×Y)^2` at 0 gives `0; Y>0`, though Y = 0 has a value;
  - limit's degenerate divisor tries k = 0 only for k linear in one letter: `(SIN((Y-Z)×X)+1)÷(SIN((Y-Z)×X)+1)` at 0 prints `1; Y-Z≠0`, though at Y = Z it is 1 everywhere, and `Y×Z-1` and `Y^2-1` (`1; Y≠-1; Y≠1`) the same.
- **The typed domain, refused where it could be answered** (CAS 035):
  - an X×Y-form limit at ±∞ is UNDECIDED: its sign is Y's, and no row is given (`SQRT(X×Y)÷SQRT(X×Y)` at ∞);
  - a divisor 0 for every X at a letter's value that casim can't rule out is UNDECIDED: `(Y×SIN(X)-SIN(Y×X))÷(Y×SIN(X)-SIN(Y×X))` at 0, whose divisor is 0 for every X at Y = ±1;
  - rows count toward the 191 bytes, so some lines with them are TOO_LONG: `K×(1+Z×G)^K` from 1 to ∞, where G is u written as `SQRT(u)^2`, `(u^(1÷4))^4`, `EXP(LN(u))` or `ALOG(LOG(u))` and u is Y+1, Y-2 or W-1, and `(K-1)×(F(Z)×Y)^K÷F(Z)` from 1 to N for ACOSH, ASINH and ATANH, and LN from 2.
- **Older checks beside the typed rows** (found by 1.4.0's mutant search; 1.3.0 prints the same):
  - which refusal a constant with no value gets beside a pole on the interval: `X^(-2)×ACOS(3)` over 0..1 is IMPROPER, where UNDEFINED would be just as lawful (CAS 009's interval check answers first);
  - limit rows from the answer's own walk and f's (CAS 023 sites 6 and 7) that restate a typed row (`K×π+4≠0` beside `K×π÷2+2≠0`) or can't fail (`EXP(K^2)≠0`), and 69 limit lines found TOO_LONG where the line without site 6's rows fits.
- **A quotient that canon cancels, or whose divisor falls in K, is still refused.** `X^(2×K)÷X^K` is NO_CLOSED_FORM: canon reads it as `X^K`, which has a value at X = 0, where its terms are 0÷0. So is `X^K÷Y^(-K)`: its divisor has no value at Y = 0, while canon's `(X×Y)^K` has one. Answering them needs a row that `(X÷Y)^K`-style twins don't print (`X≠0`, `Y≠0`). So are `Y^K÷Y^K` (where `Y^K×Y^(-K)` prints `N; Y≠0`) and a divisor in K inside an exponent: `(-8)^(1÷(K-1))` from 0 is NO_CLOSED_FORM, though the term at K = 1 has no value (UNDEFINED would say why).
- **A divisor of degree 2 or more in K that canon cancels** is read by no CAS 037 rule. The shapes found are refused (`((K^2-1)×K)÷(K^2-1)` from 0 to N is NO_CLOSED_FORM) or UNDEFINED already.
- **UNDEFINED for a whole sum to N whose divisor is 0 mid-range** (CAS 037's (C), as for a divisor canon keeps): `((K+1)^2-1)÷((K+1)-1)` from -2 to N is UNDEFINED, though the sum has a value for N = -2 and -1, as `1÷(K-2)` from 0 to N is UNDEFINED, though the sum has one for N = 0 and 1.
- **A refusal that changes kind with the arena.** CAS 037's rows take arena, so a line too long at every arena can run out of room first at a smaller one: `(1+Z×(Y-1)^2)^(-K)` from -2 to N is NO_ROOM at 8,800 B and TOO_LONG at 16,384 B, where 1.4.0 was TOO_LONG at both.
- **The `÷` spelling reaches the rows of the `×` one.** A quotient prints the answer its canon spelling did in 1.1.0, rows for nothing and missing values included. At a letter's 0, a quotient's terms whose power of the letter is 0 or less have values (0^0 = 1), and there the letter's row excludes the sum's value. `X^K÷Y^K` from 0 to N prints `-1÷(X÷Y-1)+(X÷Y)^(N+1)÷(X÷Y-1); Y≠0; X÷Y≠1`, though at Y = 0 and N = 0 the sum is 1, as `X^K×Y^(-K)` printed in 1.1.0. `X^(K-1)÷Y^(K+2)` from 1 to N prints `X≠0`, though at X = 0 the sum is 1÷Y^3 for every N ≥ 1. Where the factor is one of CAS 030's functions of a letter, its row excludes the point now: `Y^K÷SIN(Z)^K` from 0 to N prints `SIN(Z)≠0`, though at Z = π and N = 0 the sum is 1 (rows for nothing, below). They're the class below, where the shift that clears a rational ratio's row is refused past a letter at a negative power.
- **A note that doesn't fit.** Where the line with the note would pass solve's 191 B, solve prints the line as 1.0.1 did, with no note, never TOO_LONG for it and with no root dropped. `(7×X-2)×(3×X^2-9×X-7)×(8×X^2+3×X-2)×(8×X-3)×(X^2-3×X+8)×(8×X^2+6×X-1)×(1×X^2+9×X+3)` prints its ten real roots in 184 B as `SOLVED: …`, and `, 2 CPLX` would make it 192 B. With `--complex` the same input is TOO_LONG. In a family of degree-12 polynomials built to reach the cap, 59 of 1,416 noted answers give way at one seed and 69 of 1,403 at another (measured at 1.5.0, not run again); none in the golden corpus does.
- ~~**The complex roots of a factor of degree 3 or more** aren't counted where solve doesn't find them, with the bit or without it: `X^4+X+1` is `PARTIAL, DEGREE 4 LEFT`. Since CAS 051 a biquadratic's are found and counted (`X^4-2×X^2-1` is `SOLVED, 2 CPLX: …`). (1.7.0's example, `X^4+1`, is a pure power and is `NO REAL ROOTS` now.)~~ Fixed by CAS 060 without the bit, where the factor has no real root: `X^4+X+1` is `NO REAL ROOTS`. With the bit it is still `PARTIAL, DEGREE 4 LEFT`, since its complex roots aren't found.
- **Rows for nothing.** Each is excluded where the sum has a value, while the answer has none there:
  - CAS 036's rows, at the empty sum: `X^(-K)` from 1 to N prints `X≠0`, while at X = 0 and N = 0 the sum is 0;
  - from a LO of 0, CAS 036's row also excludes N = 0, where the one term is u^0 = 1: `X^K÷(Y+1)^K` from 0 to N prints `Y≠-1`, though at Y = -1 and N = 0 the sum is 1. CAS 037's rows do the same at N = LO where the exponent is 0 there: `Y^K×Y^(-K)` from 0 to N prints `N+1; Y≠0`, though at Y = 0 and N = 0 the sum is 1;
  - a CAS 037 row read from an exponent that falls toward negative excludes its point before it gets there: `Y^(2-K)×Y^K` from 0 to N prints `Y^2+N×Y^2; Y≠0`, though at Y = 0 the sum is 0 for N up to 2 (1.4.0 printed no row, and a value from N = 3, where the term is 0^(-1)×0^3);
  - a function factor's row to N, at an N before the first term that divides by the factor (CAS 030, as a letter's row): `(Y÷SIN(Z))^K` from 1 to N prints `SIN(Z)≠0`, which excludes Z = π at N = 0, where the sum is 0, as its twin's `X≠0` excludes X = 0. For every N from 1 the sum has no value there, and the row is the one it needs;
  - a divisor's row to N, at the empty sum: `(X÷Y)^K÷X` from 1 to N prints `X≠0`, which excludes X = 0 at N = 0, where the sum is 0. For every N from 1 each term divides by 0 there, and the row is the one it needs;
  - a row that excludes no point: casim doesn't know a polynomial's real zeros here, so to ∞ a divisor inside the ratio that has none gets its row all the same (CAS 033): `(Z÷(Y^2+1)+1)^K` from 0 to ∞ prints `Y^2+1≠0`, true everywhere;
  - past an irrational constant, to N, the shift that clears a rational ratio's row is refused: `X^(K-1)×(SQRT(2)×Y)^K` from 1 to N prints `…; X≠0; X×Y×SQRT(2)≠1`, though at X = 0 the sum is SQRT(2)×Y for every N from 1, and `X^(K-1)×(2×Y)^K` prints no `X≠0`. To ∞ it prints none.
- **A redundant row the rule doesn't reach.** Where the row beside it holds another letter under a division or inside a function with no value somewhere (TAN, LN, LOG, ASIN, ACOS, ACOSH, ATANH), the letter's row stays though it may exclude nothing more: `(1+TAN(Y)×Z)^K` from 0 to N keeps `Z≠0` beside `Z×TAN(Y)+1≠1`. A give-way row beside a hard letter's row prints both: `K×(SQRT(Z)×Y)^K÷SQRT(Z)` from 0 to N prints `Z≠0; Z≥0`, which `Z>0` says together.
- **A row less plain than the one it replaces.** Where a function's row says a letter's, the letter's goes: `(Y÷ASIN(Z))^K` from 1 to N prints `ABS(Z)≤1; ASIN(Z)≠0` in place of 1.4.0's `Z≠0`.
- **A missing value.** Each has no value at a point where the sum has one, and no row excludes that point. What CAS 036 leaves:
  - a line within its rows of the cap. The rows give way together, so a line with room for one keeps none: `K×Y^K÷TAN(Z)` from 1 to N is 170 B, with room for `TAN(Z)≠0` alone (182 B) but not with `COS(Z)≠0` too (194 B). `(K-1)×(COS(Z)×Y)^K÷COS(Z)` from 0 to N prints its 181 B line as 1.2.0 did, with no value at Z = π÷2 for N = -1, where the sum is 0;
  - an exponent linear in K that isn't K: `SIN(2×Z)^(2×K-1)×Y^K` from 0 to N has no value at Z = π÷2 for N = -1, where the sum is 0. The same holds from -2 and -1, and for 3×K-1;
  - the closed form's own hole, where the typed summand has none: `X^(K+2)×Y^(-2×K)` from -2 to N has no value at X = 0 for N = -3, where the sum is 0, and `X^(K+1)×Y^(-K)` from -1 likewise. `(Y÷TAN(Z))^(K+1)` from -1 to N has no value at Y = 0 for N = -2, and so do ACOS, ACOSH and TAN(W) in its place.
- A letter-free constant that is exactly 0 but isn't seen to be is printed as written:
  - in a finite sum's terms, Σ 1÷c^K for K = 1 to 3, where the line divides by c and so shows the hole;
  - in a factor 1÷c pulled out of a limit, SIN(X)÷(c×X) at 0.

  Here c = SIN(1)^2+COS(1)^2-1. simplify prints 1÷c the same way.
- The least arena a case needs isn't monotone in the arena it's given: at rc6, two bench cases needed less at 16,384 B than at 12,288 B, with the same answer. Not yet traced.

Also not on 1.0's list: trigonometric identities (but integrate's SIN and COS polynomials), matrices (but CAS 052's to 056's, of numbers), letters as coefficients past degree 2 (but pure powers), and implied products (`2X`).
