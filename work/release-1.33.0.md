Casimir 1.33.0: solve no longer prints roots that aren't real, with the complex bit off, where the number under the root is below 0 and holds π (CAS 070). `casim solve 'X^2=-π' X RAD` was `SOLVED: X=SQRT(-π); X=-SQRT(-π)` and is `NO REAL ROOTS`. If you use solve in 1.8.0 to 1.32.0, update.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,440 bytes for `defint`, read on a board, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` is `NO SOLUTION`, and X=0 solves it. `solve 'X^2+SQRT(1-π)×X=0' X` is `NO REAL ROOTS`, and should be `UNDEFINED`. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong, found on 2026-12-24:** an integral with LN(ABS(a×X+b)) beside a factor in X can be off by a function of X. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`; show steps' `CHECK` line passes there and is wrong too. Also `limit '-X' X -∞ ''` is `-∞`, and should be `∞`; `solve 'X+0^X=0^X-1'` is `SOLVED: X=-1`, though 0^X has no value there; and `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π`, which isn't real. Fixed in [1.35.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.35.0.md).

**Known wrong, found on 2026-12-24:** a whole number from 2147483648×10^9 up, typed or made by casim on the way, is read with the wrong sign or size: `solve 'SQRT(X)=2E9'` is `NO SOLUTION`, though X=4000000000000000000 solves it; `limit '3E18×X' X ∞ ''` is `-∞`, and `simplify 'ABS(3E18×π)'` is `-3000000000000000000×π`. Fixed in [1.34.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.34.0.md).

**Known wrong in 1.8.0 to 1.32.0, found on 2026-12-24, with the complex bit off:** a quadratic or a pure power of X is `SOLVED` where it has no real root, if the number under the root holds π, or if a letter stands in the line and the number is one like LN(2) or SQRT(2). `X^2+X+π=0` is `SOLVED: X=-SQRT(-4×π+1)÷2-1÷2; X=SQRT(-4×π+1)÷2-1÷2`, and no real X solves it. For an odd power the root was printed with the minus inside, X=(-π)^(1÷3) for `X^3=-π`, which is a complex number if it's read as the main value of the root. If you kept answers from those versions with a root of a number below 0 in them, solve the lines again.

## What's fixed

With the complex bit off, at 8,800 B and at 16,384 B:

| `solve` | 1.32.0 | 1.33.0 |
|---|---|---|
| `X^2=-π` | `SOLVED: X=SQRT(-π); X=-SQRT(-π)` | `NO REAL ROOTS` |
| `X^2=3-π` | `SOLVED: X=SQRT(-π+3); X=-SQRT(-π+3)` | `NO REAL ROOTS` |
| `X^4=-π` | `SOLVED: X=(-π)^(1÷4); X=-(-π)^(1÷4)` | `NO REAL ROOTS` |
| `X^2+2×Y×X+Y^2+π=0` | `SOLVED: X=-Y+SQRT(-π); X=-Y-SQRT(-π)` | `NO REAL ROOTS` |
| `Y×X^4+π×Y=0` | `SOLVED: X=(-π)^(1÷4); X=-(-π)^(1÷4); Y≠0` | `NO REAL ROOTS; Y≠0` |
| `X^3=-π` | `SOLVED: X=(-π)^(1÷3)` | `SOLVED: X=-π^(1÷3)` |
| `X^3=2-π` | `SOLVED: X=(-π+2)^(1÷3)` | `SOLVED: X=-(π-2)^(1÷3)` |

**The cause.** What stands under an even root has to be 0 or more. Where it holds a letter, solve prints that as a condition: `X^2=-π×Y` has `Y≤0`. Where it held no letter there was no condition to print, and it was dropped without a look at its sign. Now the sign is read.

**Answered now, refused before:** `X^2=-π^2` was `NOT_NUMERIC` and is `NO REAL ROOTS`.

## What else moves

- **With the complex bit on, an odd power prints its real root.** `X^3=-π` was `SOLVED: X=(-π)^(1÷3)`, one of the two complex roots, and is `SOLVED: X=-π^(1÷3)`. The complex roots are still left out, as they are for `X^3=π`. Even powers and quadratics are as in 1.32.0.
- **A few lines go from `NO SOLUTION` to `NO REAL ROOTS`,** with the bit off: `X^2+4×π^2+LN(EXP(X))-(X)=0`. Both are true.

## Weaker than 1.32.0

- **A number under the root that is 0, but isn't seen to be,** is refused with the bit off, because nothing shows that the roots are real: `X^2=π×(LOG(2)×LN(10)-LN(2))` was `SOLVED: X=SQRT(-π×LN(2)+π×LN(10)×LOG(2)); X=-SQRT(-π×LN(2)+π×LN(10)×LOG(2))`, which is right, and is `NOT_NUMERIC`.

## How it was checked

- **Judged lines.** 3,313 equations of degree 2 to 12 with constants such as π-4, 1-π and LN(2)×π, with and without Y, at 16,384 B, against a judge outside casim. With the bit off, 1.32.0 is wrong in 1,184 of them and 1.33.0 in none. 53 right answers are refused now, all with LOG(2)×LN(10)-LN(2) in them; 52 lines that were refused are answered. With the bit on, 170 change, all with an odd power, and all are right.
- **Older lines.** 8,400 equations with EXP, LN, roots, ABS and powers, at 16,384 B, bit off and on: none moves.
- **The same slip elsewhere.** Eight other places in casim hand conditions to the function that dropped this one. Over 13,565 commands none of them lost a constant that is below 0 or whose sign isn't known. work/070-status.md has the reason for each.
- **Measured:** S3 code 391,940 B, 236 more than 1.32.0 (scripts/size-s3.sh's flags), and 1,276 under the limit. No released function's frame is larger, on the S3 or on the host. The ESP-IDF component's code is 516,747 bytes (1.32.0: 516,585).
- `make test`: 21 programs with 123,938 checks, 50 more than 1.32.0's 123,888, in tests/solve_test.c.
- `make check`'s standalone programs: 8 with 173,231 checks, as at 1.32.0.
- The golden corpus, 10,822 calls compared byte for byte, and the complex golden's 10,299 lines and 523 solve lines; none moved.
- The docs: every `casim` row of docs/language.md and the units' example files is run, each again through the value check's build: 2,857 commands, 48 more than 1.32.0's 2,809.
- Mutants (scripts/mutants.py): 1,153 deliberate faults, 9 of them new since 1.32.0. **This release is tagged before the full run.** The 9 and two older ones whose code changed were run, and all 11 are caught. The full run ended after this release: 1,133 of 1,153 caught (work/v1.33.0-mutants.txt). Of the twenty survivors ten are 1.29.0's, three were missing tests and have examples since, and seven are guards that no line tried has reached.
- Hidden sets kept by the project's reviewer, independent of this repository: 2,200 lines at two arena sizes, 701 false in 1.32.0 with the bit off and none in 1.33.0. 40,830 older lines at three arena sizes, bit off and on: 6 move, all from `NO SOLUTION` to `NO REAL ROOTS` (abacus #29788).
- CI on every push: `make check` under gcc and clang, `make test`, CMake under gcc and clang, WebAssembly, the ESP-IDF component for the ESP32-S3, and the ESP32-P4 compile with riscv gcc at -Werror.

## Not yet, after 1.33.0

- What [1.31.0's notes](https://github.com/cpuchip/casimir/blob/main/work/release-1.31.0.md) list under "Real answers only, under the complex bit" stands: `ABS(X)=3` with the bit is `SOLVED: X=-3; X=3`, and leaves out X=3×0i1 and every other X at distance 3 from 0.
- **A power of X above 2 equal to a number with π, or to a letter,** doesn't list all its complex roots with the bit on, and doesn't say so: `X^3=π`, `X^3=-π` and `X^3=Y` print one root, `X^4=π` and `X^4=-π` two. `X^3=2` lists all three.
- **`X^2=-π^2` with the bit on** is `NOT_NUMERIC`; its roots are X=π×0i1 and X=-π×0i1.
- **A hidden 0 in a radicand** stays `UNDECIDED` or `NOT_NUMERIC`.
- **Code space:** 1,276 B are left under the line on the S3.
- The older items stand as 1.32.0's notes list them.
