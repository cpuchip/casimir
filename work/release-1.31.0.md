Casimir 1.31.0: with the complex bit, an EXP, ALOG or b^X equation now gives all its complex answers, as families with a whole number K (CAS 066). `casim --complex solve 'EXP(X)=2' X RAD` was `SOLVED: X=LN(2)` and is `SOLVED: X=LN(2)+2×K×π×0i1; K INTEGER`. Lines that left out real X because a root, LN or LOG of X stands inside an EXP or ABS are refused, and so are some lines whose answer was right. Some lines that 1.30.0 solved and got right come back PARTIAL now, because a false complex X could stand in the same place (Weaker than 1.30.0, below). Without the bit nothing moves.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` is `NO SOLUTION`, and X=0 solves it. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong, found on 2026-12-24:** an integral with LN(ABS(a×X+b)) beside a factor in X can be off by a function of X. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`; show steps' `CHECK` line passes there and is wrong too. Also `limit '-X' X -∞ ''` is `-∞`, and should be `∞`; `solve 'X+0^X=0^X-1'` is `SOLVED: X=-1`, though 0^X has no value there; and `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π`, which isn't real. Fixed in [1.35.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.35.0.md).

**Known wrong, found on 2026-12-24:** a whole number from 2147483648×10^9 up, typed or made by casim on the way, is read with the wrong sign or size: `solve 'SQRT(X)=2E9'` is `NO SOLUTION`, though X=4000000000000000000 solves it; `limit '3E18×X' X ∞ ''` is `-∞`, and `simplify 'ABS(3E18×π)'` is `-3000000000000000000×π`. Fixed in [1.34.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.34.0.md).

**Known wrong, found on 2026-12-24, with the complex bit off:** a quadratic or a pure power of X can be `SOLVED` where it has no real root, if the number under the root is below 0 and holds π: `casim solve 'X^2=-π' X RAD` is `SOLVED: X=SQRT(-π); X=-SQRT(-π)`, and no real X solves it. Fixed in [1.33.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.33.0.md).

**Known wrong, found on 2026-12-23, with the complex bit off or on:** where a divisor holds a root or ABS plus something, such as SQRT(u)+a or ABS(u)+a, a root of the line at which SQRT(u) or ABS(u) equals a is lost. `casim --arena 16384 solve 'X÷(ABS(X)+1)=1÷2' X RAD` is `NO SOLUTION`, though X=1 solves it. Every release from 1.23.0 on has this fault. **With the bit on, a false X is often printed** where a line has an ABS in a divisor: `4÷(2÷(ABS(X-1)+1)+2)=1` is `SOLVED: X=0; X=1; X=2`, and only X=1 is right, and `1÷((ABS(X)+1)×(X+2))+1÷((ABS(X)+1)×(X+3))=0` is `SOLVED: X=-5÷2; X=-1; X=1`, and only X=-5÷2 is right. One fraction is enough: `X^2÷(ABS(X^2-1)+1)=10-X^2` is `SOLVED: X=-3; X=0; X=3`, and X=0 is false. 1.30.0 prints the same, and 1.29.0 has the fault too, in fewer lines. A false X can also come where a typed divisor is 0, with a root or an ABS: `(X-1)÷(X÷(ABS(X)+1)-1÷2)=0` is `SOLVED: X=1`, and nothing solves it. With the bit off no false X is known.

Roots are lost in four ways, all shown at 16,384 B:

| `solve` | It prints | It should also list |
|---|---|---|
| `1÷(SQRT(X)+1)=1÷2` | `NO SOLUTION` | X=1 |
| `1÷(ABS(X)+1)=(3-X)÷4` | `SOLVED: X=2-SQRT(5)` | X=1 |
| `(X-1)÷(X÷(ABS(X)+1)-1÷4)=0`, with the bit off | `NO SOLUTION` | X=1 |
| `(X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0`, with the bit off | `SOLVED: X=1` | X=LN(3)÷LN(2) |

Solve clears such a divisor by multiplying above and below by SQRT(u)-a. That is 0 at the lost root, and solve then takes the line to have no value there. In the last line, 3-2^X is 0 at the lost root, but its rounded value can come out below 0, and solve then takes the square root to have no real value. [1.32.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.32.0.md) fixes this. In this version, check an answer to a line of these shapes by putting each X in, and don't take the list to be whole.

**For a program that reads the answers:** `K INTEGER` is a row of its own, always the last one, and isn't an X= row. Skip it when reading roots. A row that holds K stands for infinitely many X.

## What's new since 1.30.0

Each line is run by script on both versions, at 16,384 B (the calculator's arena) and at 8,800 B (the command line's default), and prints alike at both.

**Families with K** (CAS 066). The exponent is of degree 1 in X. K is any whole number, and N where K is the unknown.

| `--complex solve` | 1.30.0 | 1.31.0 |
|---|---|---|
| `EXP(X)=2` | `SOLVED: X=LN(2)` | `SOLVED: X=LN(2)+2×K×π×0i1; K INTEGER` |
| `EXP(X)=-1` | `NO SOLUTION`, which was false | `SOLVED: X=(π+2×K×π)×0i1; K INTEGER` |
| `2^X=8` | `SOLVED: X=3` | `SOLVED: X=3+2×K×π÷LN(2)×0i1; K INTEGER` |
| `EXP(2×X)-3×EXP(X)+2=0` | `SOLVED: X=0; X=LN(2)` | `SOLVED: X=2×K×π×0i1; X=LN(2)+2×K×π×0i1; K INTEGER` |
| `(EXP(X)-2)×(X^2+1)=0` | `SOLVED: X=LN(2); X=-0i1; X=0i1` | `SOLVED: X=LN(2)+2×K×π×0i1; X=-0i1; X=0i1; K INTEGER` |

A typed condition has to hold for every K, or the line is refused: `(EXP(X)-1)÷X=0` was `NO SOLUTION`, though X=2×π×0i1 solves it, and is `NOT_POLYNOMIAL`, as its divisor is 0 at K=0.

**An EXP that undoes a LN.** EXP(q×LN(v)) and ALOG(q×LOG(v)), with q a number, are read as v^q, which they equal. `EXP(2×LN(X))=4` was `SOLVED: X=2` and is `SOLVED: X=-2; X=2`. In a root, or a power that isn't whole, the inside is read first: `SQRT(EXP(2×LN(X)))=3` was `SOLVED: X=3` and is `SOLVED: X=-3; X=3`.

**An EXP in a condition at a complex X** is decided: `(X^2+1)÷(EXP(X)-1)=0` was `PARTIAL, DEGREE 2 LEFT` and is `SOLVED: X=-0i1; X=0i1`.

**Wrong answers of 1.30.0 that are refused now.** SQRT(X) isn't real at X=-4, so solving by the rules of real numbers lost real X:

| `--complex solve` | 1.30.0 | It left out | 1.31.0 |
|---|---|---|---|
| `EXP(SQRT(X))=1` | `SOLVED: X=0` | X=-4×π^2 | `NOT_POLYNOMIAL` |
| `ABS(SQRT(X))=2` | `SOLVED: X=4` | X=-4 | `NOT_POLYNOMIAL` |
| `ABS(LN(X))=4` | `SOLVED: X=EXP(-4); X=EXP(4)` | X=-EXP(SQRT(16-π^2)) and one more | `NOT_POLYNOMIAL` |
| `LN(EXP(2×LN(X)))=2` | `SOLVED: X=EXP(1)` | X=-EXP(1) | `NOT_POLYNOMIAL` |
| `EXP(X^2)=-1` | `NO SOLUTION` | every answer: all are complex | `NOT_POLYNOMIAL` |

And one that let a false X through: `(X+1)÷LN(EXP(2×LN(X)))=0` was `SOLVED: X=-1`, where the divisor is LN(1), 0. It is `NOT_POLYNOMIAL`.

**False complex X of 1.29.0 and 1.30.0.** SQRT(EXP(X)) is EXP(X÷2) only where X's imaginary part is between -π and π. Solve used it everywhere:

| `--complex solve` | 1.30.0 | 1.31.0 |
|---|---|---|
| `X^2×EXP(X÷2)+40×SQRT(EXP(X))=0` | `SOLVED: X=-2×SQRT(10)×0i1; X=2×SQRT(10)×0i1`, both false | `PARTIAL, DEGREE 2 LEFT` |

Every root or power that isn't whole of an EXP, ALOG or b^u is read this way, and LN(EXP(u)) and LOG(ALOG(u)) too: a complex X is printed only where that imaginary part is shown to be in range, and is counted left otherwise (work/066d-status.md).

## Weaker than 1.30.0

All under the bit, and most are refused, `NOT_POLYNOMIAL`. The last two kinds are `PARTIAL`, and `NO_ROOM` or `TOO_LONG`. The same lines with the bit off print what they did.

**An ABS that isn't 0, or an EXP, with a root, LN or LOG of X inside, is refused by its form,** also where its answer was right. Four kinds of right answer are lost this way:

| Kind | One of them | 1.30.0 |
|---|---|---|
| an exponent with a root of X | `EXP(SQRT(X))=2` | `SOLVED: X=LN(2)^2` |
| an exponent with a LN or LOG of X, but for the reading above | `2^LN(X)=2` | `SOLVED: X=EXP(1)` |
| an ABS with a root of X | `ABS(SQRT(X^2+1))=2` | `SOLVED: X=-SQRT(3); X=SQRT(3)` |
| an ABS with a LN or LOG of X | `ABS(LN(X)-1)=1` | `SOLVED: X=1; X=EXP(2)` |

Of 6,000 lines written to try exponents, 1.30.0 is wrong on 2,223. 1,133 of its answers in which no fault was found are refused, 770 of them SOLVED. Of 7,000 written to try ABS, 5,137 have such an ABS. 1.30.0's finished answer leaves out a real X in 617 of them, and 1,264 right SOLVED lines are refused.

**An EXP line whose condition can't be decided for every K is refused.** In the unit's sweep of 11,937 lines this costs 194 right answers, all PARTIAL or NO SOLUTION: `(EXP(X)+2)÷SQRT(EXP(X)+2)=0` was `NO SOLUTION`. 1,009 more lines were SOLVED with every X right but others left out, such as `(2^X-π)÷(EXP(X)-1)=0`. 945 of them print the same real answers with the bit off. For 55 the bit was needed for a real X, so that X is lost: `(EXP(X+1)-1)÷(LN(X)-1)=0` was `SOLVED: X=-1`.

**A LN, LOG, root or power that isn't whole, of an EXP or ALOG with a root, LN or LOG of X in its exponent,** loses right answers. The LN and LOG are refused, and so is the root or power unless the exponent is a number times one LN(v) (LOG(v) for ALOG). That one is read from the inside, and a PARTIAL line can take the place of a SOLVED one. Against the unit's code before that rule, 13,000 lines written for the shape lose 504 right answers, 440 of them SOLVED (work/066c-status.md):

| Kind | Right answers lost | One of them | Its answer before the rule |
|---|---|---|---|
| a LN or LOG, the exponent a number times one LN(v) | 260 | `LN(EXP(LN(X)÷2))=2` | `SOLVED: X=EXP(4)` |
| a LN or LOG, any other such exponent | 183 | `LN(EXP(LN(X)+1))=2` | `SOLVED: X=EXP(1)` |
| a root or power, the exponent a number times one LN(v) | 50 | `EXP(-3×LN(2×X)÷2)^(1÷3)-X=0` | `SOLVED: X=2^(2÷3)÷2` (1.30.0: `NOT_POLYNOMIAL`) |
| a root or power, any other such exponent | 11 | `SQRT(EXP(LN(X)+X))^(-1)=0` | `NO SOLUTION` |

Against 1.30.0 itself, the 4,000 of these lines with a division lose 281 right answers: 263 are refused, 203 of them SOLVED before, and 18 went from SOLVED to PARTIAL.

**A complex X past π beside a LN, LOG, root or power of an EXP is counted left, so some lines that were solved and right are PARTIAL now:** `(X^2+40)×SQRT(EXP(X))=0` was `SOLVED: X=-2×SQRT(10)×0i1; X=2×SQRT(10)×0i1`, and is `PARTIAL, DEGREE 2 LEFT`. Those two X do solve it. Solve merges SQRT(EXP(X)) into EXP(X÷2), which isn't true at such an X, and it has no way to tell a line where that matters from one where it doesn't: it counts the X left in both. Of 30,000 lines written for the shape, 3,793 that were SOLVED and right are PARTIAL now, and none of the 2,220 with a false X has one now. The lines are built around roots past π, so that isn't a rate for ordinary lines. Without the EXP in the line, `X^2+40=0`, both X are printed.

**More room is needed.** Families take room, so at the calculator's 16,384 B some lines are `NO_ROOM` that weren't: `(X^2+3×X+1)×EXP(X)÷(4×SQRT(2×X)-SQRT(X-1))=0` was `SOLVED: X=(-3-SQRT(5))÷2; X=(-3+SQRT(5))÷2`, and still is with 24,576 B. With the calculator's 16,384 B and its line of 192 B, 62 of 47,084 sweep lines that 1.30.0 answers, in full or in part, are `NO_ROOM` now: 42 of the unit's own 14,097, 11 of the 6,000 for exponents and 9 of the 8,989 with an EXP inside a root, power, LN or LOG. 107 of the unit's own are `TOO_LONG`, as a family's row is longer.

## Real answers only, under the complex bit

These lines still list real answers and don't say that complex ones exist. They have no `K INTEGER` row. Where there is no real answer they are refused, so none is a false `NO SOLUTION`, but for the ABS lines at the end and lines with a whole number from 2147483648×10^9 up (above).

| Shape | Example |
|---|---|
| an exponent not of degree 1 | `EXP(X^2)=2` is `SOLVED: X=-SQRT(LN(2)); X=SQRT(LN(2))` |
| an EXP inside another function | `SQRT(EXP(X))-1=0` is `SOLVED: X=0` |
| an exponent whose root, LN or LOG of X cancels | `EXP(SQRT(X)^2)=2` is `SOLVED: X=LN(2)` |
| a LN or LOG of an EXP, ALOG or b^u | `LN(EXP(X^2))=-30` is `SOLVED: X=-SQRT(30)×0i1; X=SQRT(30)×0i1` (at 16,384 B): it lists its real X and the complex X of X^2=-30, and more solve it |
| two unlike bases in a sum | `2^(X+1)=3^X` is `SOLVED: X=-LN(2)÷LN(2÷3)` |
| an ABS beside the EXP | `(EXP(X)-2)×(ABS(X)-1)=0` is `SOLVED: X=-1; X=LN(2); X=1` (at 16,384 B) |
| beside the EXP, a root of index above 2, or LN, LOG or roots of two arguments | `(EXP(X)-2)×X^(1÷3)=0` is `SOLVED: X=0; X=LN(2)` |
| an EXP of a LN beside the EXP | `(EXP(LN(X)÷2)-3)×(EXP(X)-2)=0` is `SOLVED: X=LN(2); X=9` (at 16,384 B; at 8,800 B it is `NO_ROOM`, where 1.30.0 answers) |

**An ABS that isn't 0** holds on a whole curve of complex X, which casim can't write. This is as in 1.30.0:

- `ABS(X)=3` is `SOLVED: X=-3; X=3`, and leaves out X=3×0i1 and every other X at distance 3 from 0.
- `ABS(X^2+1)=1÷2` is `NO SOLUTION`. That is false: X=SQRT(2)÷2×0i1 solves it.
- `ABS(X^2+X+1)^2-ABS(X^2+X+1)=0` and `ABS(X^2+X+1)+(X^2+X+1)^2=0` leave out X=-0i1 and X=0i1. `ABS(X^2+1)+(X^2+1)^2=0` is of the same kind: it is `SOLVED: X=-0i1; X=0i1`, and the four X with X^2=-1+0i1 or X^2=-1-0i1 solve it too.

**The guarantee,** an exact answer or a status that says why not, is broken by the lines of this section, as in 1.30.0, and they are listed for that reason. Every X that is printed solves its line, but for the known wrong shapes at the top. For real X a search from -50 to 50 over 36,467 lines (17,530, 11,937 and 7,000) finds none left out of a finished answer now. 1.30.0 leaves one out in 14, 38 and 617 of them. None of these lines was written to have a root where SQRT(u) or ABS(u) equals a (the known wrong shape at the top), so the search says nothing about that shape. The same search over 13,000 lines with an EXP, ALOG or 2^u inside a root, power, LN or LOG finds none either, where 1.30.0 leaves one out in 445 of the first 9,000.

## What moves, and the measures

- **What moves**, against 1.30.0: only lines under the complex bit. In the golden corpus nothing, and of the documented examples of 1.30.0 fourteen, all of them lines with an EXP, ALOG or b^X. With the bit off, 47,084 sweep lines at 16,384 B print what 1.30.0 prints, all of them. Every code span in these notes was run through both versions' binaries at 8,800 B, 16,384 B and 65,536 B, 465 runs: 92 move, on 31 lines, all of them named here.
- **Measured:** S3 code 389,703 B, 6,811 more than 1.30.0 (scripts/size-s3.sh's flags). No released function's frame is larger, on the S3 or on the host. The ESP-IDF component's code is 514,771 bytes (1.30.0: 508,218).

## How it's tested (at this tag)

- `make test`: 21 programs with 123,673 checks, 142 more than 1.30.0's 123,531, in tests/solve_test.c.
- `make check`'s standalone programs: 8 with 173,231 checks, as at 1.30.0.
- The golden corpus, 10,822 calls compared byte for byte, and the complex golden's 10,299 lines and 523 solve lines; none moved.
- Frame and symbol gates: no frame over 1 KiB, no `pow` linked, and every function's frame against the recorded table.
- The docs: every `casim` row of docs/language.md and the units' example files is run, each again through the value check's build: 2,669 commands, 183 more than 1.30.0's 2,486.
- The equations solve used to refuse, judged by scripts/eq-check.py's own parser and evaluator at 110 digits: 400 equations in 10 classes, 395 judged right and 5 refused, and 220 of 220 planted wrong lines caught.
- CI on every push: `make check` under gcc and clang, `make test`, CMake under gcc and clang, WebAssembly, the ESP-IDF component for the ESP32-S3, and the ESP32-P4 compile with riscv gcc at -Werror.
- Mutants (scripts/mutants.py): 1,098 deliberate faults, 92 of them new since 1.30.0. **This release is tagged before the full run.** What has been run:
  - on this release's code, dc43ec7: 78, namely 55 of the new ones and 23 older ones. `make test` caught all 78;
  - on the first of the four commits that make this release's code, f905b9a: the other 37 new ones, all caught (work/066-status.md). They weren't run again on dc43ec7;
  - the older ones not among the 23 not on dc43ec7 at all. The full run on 1.29.0's code ended after this release: 958 of 968 caught, and the ten survivors are the ten known from 1.28.0's (work/v1.29.0-mutants.txt).
- Hidden sets kept by the project's reviewer, independent of this repository: 10,672 lines in nine sets, with the bit and without, and a sweep of 14 arenas from 6,144 to 16,384 B. No false X, and nothing moves with the bit off (abacus #28813, #28814).

## Not yet, after 1.31.0

- **A finer rule for the refused lines:** SQRT(ABS(X)) and LN(ABS(X)) are real wherever they have a value, so `ABS(SQRT(ABS(X)))=2` could be answered. So could many conditions at every K, by size: where 2^X=π, |EXP(X)| is never 1.
- **Steps:** `steps solve` has no pages for an EXP or ABS line of this kind: it is BAD_ARG, as in 1.30.0. Where solve now refuses the line, steps with the bit gives the same `NOT_POLYNOMIAL`.
- **SINH and COSH:** `SINH(X)=1` is `NOT_POLYNOMIAL`, as in 1.30.0.
- **Code space:** 3,513 B are left under the line on the S3, so the next unit starts with an estimate of its size.
- The older items stand as listed in [1.30.0's notes](https://github.com/cpuchip/casimir/blob/main/work/release-1.30.0.md), but for two that this release fixes: an EXP in a condition at a complex X, and `EXP(2×X)+EXP(X)+1=0`, which was `NO SOLUTION` and is `SOLVED: X=(-2×π÷3+2×K×π)×0i1; X=(2×π÷3+2×K×π)×0i1; K INTEGER`.
