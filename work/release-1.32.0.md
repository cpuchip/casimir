Casimir 1.32.0: solve no longer loses roots, or prints false ones, where a divisor holds a root or ABS plus something (CAS 069). `casim --arena 16384 solve 'X÷(ABS(X)+1)=1÷2' X RAD` was `NO SOLUTION` and is `SOLVED: X=1`. If you use solve in 1.23.0 to 1.31.0, update.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` is `NO SOLUTION`, and X=0 solves it. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong, found on 2026-12-24:** an integral with LN(ABS(a×X+b)) beside a factor in X can be off by a function of X. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`; show steps' `CHECK` line passes there and is wrong too. Also `limit '-X' X -∞ ''` is `-∞`, and should be `∞`; `solve 'X+0^X=0^X-1'` is `SOLVED: X=-1`, though 0^X has no value there; and `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π`, which isn't real. Fixed in [1.35.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.35.0.md).

**Known wrong, found on 2026-12-24:** a whole number from 2147483648×10^9 up, typed or made by casim on the way, is read with the wrong sign or size: `solve 'SQRT(X)=2E9'` is `NO SOLUTION`, though X=4000000000000000000 solves it; `limit '3E18×X' X ∞ ''` is `-∞`, and `simplify 'ABS(3E18×π)'` is `-3000000000000000000×π`. Fixed in [1.34.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.34.0.md).

**Known wrong in 1.23.0 to 1.31.0, found on 2026-12-23, with the complex bit off or on:** where a divisor holds a root or ABS plus something, such as SQRT(u)+a or ABS(u)+a, a root of the line at which SQRT(u) or ABS(u) equals a is lost. `casim --arena 16384 solve 'X÷(ABS(X)+1)=1÷2' X RAD` is `NO SOLUTION`, though X=1 solves it. A root is lost as well (in 1.30.0 and 1.31.0 only with the bit off) where it makes a radicand with a base power 0: `(X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0` is `SOLVED: X=1`, without X=LN(3)÷LN(2). **With the bit on, a false X is often printed** where a line has an ABS in a divisor, in 1.30.0 and 1.31.0, and in fewer lines in 1.29.0: `4÷(2÷(ABS(X-1)+1)+2)=1` is `SOLVED: X=0; X=1; X=2`, and only X=1 is right. One fraction is enough: `X^2÷(ABS(X^2-1)+1)=10-X^2` is `SOLVED: X=-3; X=0; X=3`, and X=0 is false. A false X can also come where a typed divisor is 0, with a root or an ABS: `(X-1)÷(X÷(ABS(X)+1)-1÷2)=0` is `SOLVED: X=1`, and nothing solves it. With the bit off no false X is known. All of this is fixed here, but for the radicand with a base power, where the line is `UNDECIDED` now. If you kept answers to such lines from those versions, solve them again.

**Known wrong in this release, found on 2026-12-24, with the complex bit off:** a quadratic or a pure power of X with π in it is `SOLVED` where it has no real root. `casim --arena 16384 solve 'X^2=-π' X RAD` is `SOLVED: X=SQRT(-π); X=-SQRT(-π)`, and `X^2+X+π=0` is `SOLVED: X=-SQRT(-4×π+1)÷2-1÷2; X=SQRT(-4×π+1)÷2-1÷2`. No real X solves either: both should be `NO REAL ROOTS`, as `X^2=-2` is. The sign of a radicand that holds π and no letter isn't read. Every release since 1.8.0 has the fault. Fixed in [1.33.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.33.0.md).

## What's fixed

All at 16,384 B, the calculator's arena. At the command line's default of 8,800 B these lines are `NO_ROOM`, as before, all but the last line of the third table, which prints there what it prints at 16,384 B.

**Roots lost, with the complex bit off or on.**

| `solve` | 1.31.0 | 1.32.0 |
|---|---|---|
| `1÷(SQRT(X)+1)=1÷2` | `NO SOLUTION` | `SOLVED: X=1` |
| `1÷(ABS(X)+1)=(3-X)÷4` | `SOLVED: X=2-SQRT(5)` | `SOLVED: X=2-SQRT(5); X=1` |
| `(X-1)÷(X÷(ABS(X)+1)-1÷4)=0`, with the bit off | `NO SOLUTION` | `SOLVED: X=1` |
| `1÷ABS(SQRT(X)÷(SQRT(X)+1))=2`, with the bit off | `NO SOLUTION` | `SOLVED: X=1` |

**False X, with the bit on.**

| `--complex solve` | 1.31.0 | 1.32.0 |
|---|---|---|
| `4÷(2÷(ABS(X-1)+1)+2)=1` | `SOLVED: X=0; X=1; X=2` | `SOLVED: X=1` |
| `X^2÷(ABS(X^2-1)+1)=10-X^2` | `SOLVED: X=-3; X=0; X=3` | `SOLVED: X=-3; X=3` |
| `5÷(4÷(ABS(X+6)+1)+1)=3` | `SOLVED: X=-7; X=-5` | `SOLVED: X=-11; X=-1` |
| `(X-1)÷(X÷(ABS(X)+1)-1÷2)=0` | `SOLVED: X=1` | `NO SOLUTION` |

**Wrong before, UNDECIDED now.** Where a root makes a radicand 0 in a way that casim can't see, it says so. 3-2^X is 0 at X=LN(3)÷LN(2), but its rounded value can come out below 0:

| `solve`, with the bit off | 1.31.0 | 1.32.0 |
|---|---|---|
| `(X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0` | `SOLVED: X=1`, without X=LN(3)÷LN(2) | `UNDECIDED` |
| `(EXP(X-(LOG(2)×LN(10)-LN(2)))-1)÷(SQRT(X)-3)=0` | `NO SOLUTION`, though X=0 solves it | `UNDECIDED` |

**The cause.** To clear 1÷(SQRT(X)+1), solve multiplies above and below by SQRT(X)-1, which is 0 at X=1. It took that for a line with no value there. Now, where such a factor is 0, solve reads the line as it was typed.

**Lines that ran out of room.** The sign test takes less room, so some lines are solved that weren't:

| `solve` | 1.31.0 | 1.32.0 |
|---|---|---|
| `(X^3+X^2-2×X-2)÷(SQRT(X)-SQRT(3))=0`, with the bit off | `NO_ROOM` | `SOLVED: X=SQRT(2)` |
| `ABS(X^2-4)×SQRT(X-1)-ABS(X^2-4)×X-3×SQRT(X-1)+3×X=0`, with the bit off | `NO_ROOM` | `SOLVED: X=1; X=SQRT(7)` |

## Weaker than 1.31.0

- **With the bit on, some lines that were solved and right are PARTIAL.** They list every X they did, and count complex candidates that casim can't rule out: `1÷(SQRT(X-1)+X)=1÷(SQRT(2)+3)` was `SOLVED: X=3` and is `PARTIAL, DEGREE 4 LEFT: X=3`. Most of those found have SQRT(X-1)+X in a divisor.
- **With the bit on, a root inside a root in a divisor** can do the same: `1÷(SQRT(X-SQRT(X)+3)+1)=1÷4` was answered in full, `SOLVED: X=9`, and is `PARTIAL, DEGREE 6 LEFT: X=9`, with more room too.
- **With the bit on, a hidden 0 in a radicand** makes a line `UNDECIDED` that was PARTIAL and right: `(X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0` was `PARTIAL, DEGREE 1 LEFT: X=1`, and X=1 isn't listed now.
- **With the bit on, a few need more room:** `SQRT(X÷(5×ABS(X)-6))=SQRT((1-SQRT(5))÷2÷(5×ABS((1-SQRT(5))÷2)-6))` was solved at 16,384 B and is `NO_ROOM`.
- **With little room, a few lines are UNDECIDED** that were solved: `ABS(X÷SQRT((2×X^2-X-5)÷3))=ABS(-4÷SQRT(31÷3))` at 16,384 B (solved at 20,000 B), and `SQRT(X^2-X-11)÷(X^2-X-11)=1÷3` at 8,800 B (solved at 10,000 B).
- **With the bit off,** some lines with a hidden 0 in a divisor's LN are UNDECIDED and were right: `(EXP(X-(LOG(2)×LN(10)-LN(2)))-1)÷(LN(X)-2)=0` was `NO SOLUTION`.

## How it was checked

- **Planted roots.** 92,680 lines f(X)=f(x0), or with f(X)-f(x0) as a divisor, x0 exact, at 16,384 B, bit off and on. 1.31.0 loses the planted root in 2,033 of them with the bit off and 1,232 with it on, and prints a false X in 2,333 with it on. 1.32.0 does neither in any. 37 that were right are PARTIAL or `NO_ROOM` now, all with the bit on. 145,744 more, with a root alone in a divisor or with free nesting, at 16,384 B and 65,536 B: no root lost and no false X; 1 right line is unfinished with the bit off and 4 with it on.
- **Older lines.** Of 47,084 sweep lines at 16,384 B, 26 move with the bit off: 14 from `NO_ROOM` to an answer, and 12 to `UNDECIDED`, all with LOG(2)×LN(10)-LN(2) in them (6 of those were wrong). 16 move with it on: 15 get more of an answer, and one is `UNDECIDED`.
- **Measured:** S3 code 391,704 B, 2,001 more than 1.31.0 (scripts/size-s3.sh's flags), and 1,512 under the limit. No released function's frame is larger, on the S3 or on the host. The ESP-IDF component's code is 516,585 bytes (1.31.0: 514,771).
- `make test`: 21 programs with 123,888 checks, 215 more than 1.31.0's 123,673, in tests/solve_test.c.
- `make check`'s standalone programs: 8 with 173,231 checks, as at 1.31.0.
- The golden corpus, 10,822 calls compared byte for byte, and the complex golden's 10,299 lines and 523 solve lines; none moved.
- The docs: every `casim` row of docs/language.md and the units' example files is run, each again through the value check's build: 2,809 commands, 140 more than 1.31.0's 2,669.
- Mutants (scripts/mutants.py): 1,144 deliberate faults, 46 of them new since 1.31.0. **This release is tagged before the full run.** The 46 and five older ones whose code changed were run against the solve tests and the example rows of CAS 065 to 069, not all of `make test`: 44 of the 51 are caught. The other seven are named in work/069-status.md.
- Hidden sets kept by the project's reviewer, independent of this repository: about 1.3 million planted lines with the bit off and on, and no root lost and no false X (abacus #29226, #29417). About 250,000 comparisons of older lines with 1.31.0: 47 different lines move, each to more of an answer, and no SOLVED line loses an X (abacus #29503).
- CI on every push: `make check` under gcc and clang, `make test`, CMake under gcc and clang, WebAssembly, the ESP-IDF component for the ESP32-S3, and the ESP32-P4 compile with riscv gcc at -Werror.

## Not yet, after 1.32.0

- What [1.31.0's notes](https://github.com/cpuchip/casimir/blob/main/work/release-1.31.0.md) list under "Real answers only, under the complex bit" stands: `ABS(X)=3` with the bit is `SOLVED: X=-3; X=3`, and leaves out X=3×0i1 and every other X at distance 3 from 0.
- **A power of X equal to a number with π, or to a letter,** gives only its real roots with the bit on: `X^3=π` is `SOLVED: X=π^(1÷3)` and `X^3=Y` is `SOLVED: X=Y^(1÷3); Y≥0`, both without the two complex roots, while `X^3=2` lists all three. `X^4=π` and `X^5=π` are of the same kind. 1.24.0 and 1.28.0 answer the same, and 1.31.0's table doesn't name this shape.
- **A hidden 0 in a radicand** stays `UNDECIDED`, as at X=LN(3)÷LN(2) in SQRT(3-2^X).
- **Code space:** 1,512 B are left under the line on the S3.
- The older items stand as 1.31.0's notes list them.
