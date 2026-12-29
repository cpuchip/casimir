Casimir 1.17.0: solve answers biquadratics. `solve "X^4-10×X^2+1" X` is `SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)`, where 1.16.0 said `PARTIAL, DEGREE 4 LEFT`. Only answers that were PARTIAL with such a factor left over move.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong, found on 2026-12-24:** an integral with LN(ABS(a×X+b)) beside a factor in X can be off by a function of X. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`; show steps' `CHECK` line passes there and is wrong too. Also `limit '-X' X -∞ ''` is `-∞`, and should be `∞`; and `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π`, which isn't real. Fixed in [1.35.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.35.0.md).

**Known wrong, found on 2026-12-24:** a whole number from 2147483648×10^9 up, typed or made by casim on the way, is read with the wrong sign or size: `solve 'X^2=-1E18×π'` is `SOLVED`, though no real X solves it; `limit '3E18×X' X ∞ ''` is `-∞`, and `simplify 'ABS(3E18×π)'` is `-3000000000000000000×π`. Fixed in [1.34.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.34.0.md).

**Known wrong, found on 2026-12-24, with the complex bit off:** a quadratic or a pure power of X can be `SOLVED` where it has no real root, if the number under the root is below 0 and holds π: `casim solve 'X^2=-π' X RAD` is `SOLVED: X=SQRT(-π); X=-SQRT(-π)`, and no real X solves it. Fixed in [1.33.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.33.0.md).

## What's new since 1.16.0

- **Biquadratics in solve** (CAS 051). Where factoring leaves a×X^4+b×X^2+c whole (a, b, c and b²−4ac not 0), its roots come from X^2 = Y, with Y from the quadratic formula. Each root prints as ±SQRT(Y), Y written exactly as solve writes a quadratic's root, and the square root comes out where a×c is a perfect square:
  - a positive Y, nested: `X^4-4×X^2+2` is `SOLVED: X=-SQRT(2+SQRT(2)); X=-SQRT(2-SQRT(2)); X=SQRT(2-SQRT(2)); X=SQRT(2+SQRT(2))`, and with a denominator, `29×X^4-77×X^2+43` is `SOLVED: X=-SQRT((77+SQRT(941))÷58); X=-SQRT((77-SQRT(941))÷58); X=SQRT((77-SQRT(941))÷58); X=SQRT((77+SQRT(941))÷58)`;
  - a positive Y where a×c is a square, two square roots added: `X^4-10×X^2+1` above, and `X^4-4×X^2+1` is `SOLVED: X=(-SQRT(2)-SQRT(6))÷2; X=(SQRT(2)-SQRT(6))÷2; X=(-SQRT(2)+SQRT(6))÷2; X=(SQRT(2)+SQRT(6))÷2`;
  - a negative Y gives two imaginary roots, printed with `--complex` and counted without it: `X^4-2×X^2-1` is `SOLVED, 2 CPLX: X=-SQRT(1+SQRT(2)); X=SQRT(1+SQRT(2))`, and with `--complex` adds `X=-SQRT(-1+SQRT(2))×0i1; X=SQRT(-1+SQRT(2))×0i1`; `X^4+10×X^2+1` with `--complex` is `SOLVED: X=(SQRT(2)-SQRT(3))×0i1; X=(-SQRT(2)+SQRT(3))×0i1; X=(-SQRT(2)-SQRT(3))×0i1; X=(SQRT(2)+SQRT(3))×0i1`;
  - a complex Y (b² < 4ac) gives four complex roots, printed with `--complex` where a×c is a square: `X^4-X^2+1` is `SOLVED: X=(-SQRT(3)-0i1)÷2; X=(-SQRT(3)+0i1)÷2; X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2`. Where a×c isn't a square, the line with `--complex` stays 1.16.0's `PARTIAL, DEGREE 4 LEFT` (`X^4+X^2+2`); without `--complex` both are `NO REAL ROOTS`, where 1.16.0 said `PARTIAL, DEGREE 4 LEFT`;
  - the roots take their places among other factors' roots in solve's order: `(X-1)×(X^4-10×X^2+1)` is `SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=1; X=SQRT(2)+SQRT(3)`;
  - inequalities read them too: `X^4-10×X^2+1<0` is `SOLVED: -SQRT(2)-SQRT(3)<X<SQRT(2)-SQRT(3); -SQRT(2)+SQRT(3)<X<SQRT(2)+SQRT(3)`, and `--complex` changes no inequality's answer;
  - show steps adds a BIQUADRATIC page before ANSWER with X^2's two values, smaller first: `X^4-10×X^2+1=0: X^2=5-2×SQRT(6); X^2=5+2×SQRT(6)`, or NO REAL ROOTS;
  - a pure power keeps its 1.16.0 answer (`X^4-2`, and `X^6+1` with `--complex`), and X^8+X^2 is read whole: with `--complex` its six roots and `X=0 (MULT 2)`;
  - every root is read back before it prints, a×z^4+b×z^2+c against 0 within 1E-24 of its terms. Beside another factor's root, the order is taken by value only past 8 times their error bounds, else UNDECIDED; no input found comes that close.
- **What moves**, against 1.16.0: only lines that were PARTIAL with a biquadratic left over. The golden corpus 2 of 10,822 (and 2 of 10,788 under →DEC), both `solve X^4-10×X^2+1` (at 65,536 B, and at 8,800 B with the 192 B cap); the documented examples 0 (CAS 051 adds rows); the developer tests 2 rows of tests/solve_test.c (that polynomial, and it times (2×X+1)×(X^2-3)); the reviewer's hidden sets of the earlier units 8 of 40,685 runs, from three inputs, each right against the reviewer's reference, steps included: `X^4-4×X^2+2` (h041 Q0092, both arenas, answer and steps), `(1÷2)×(X+10)×(X^4+X^2-5)×(X+(7÷6))` (h005 H02287) and `(5×X-9)^5×(2-2×X^2+X^4)` (h005 H02802); and the survivor search 0 of its 2,250,409 lines (0 of 1,011,613 through the series-only build): none of its inputs leaves a biquadratic whole.
- **Measured:** S3 code 316,524 bytes (9,200 more than 1.16.0's 307,324), under decision 105's 331,776 B line, with 15,252 B left. Each unit still brings its measured cost and its scope to Michael: the room isn't a budget. No accepted frame moved, on the host or the S3. A biquadratic takes 4,360 B of arena, 4,552 B with `--complex` and 4,712 B as an inequality; the calculator's default is 8,800 B.

**The guarantee is unchanged:** an exact answer, or a status that says why not. Never an approximation presented as an answer.

## The known wrong answers

None. CAS 051's hidden set (267 rows, 952 runs at 8,800 B with the 192 B cap and at 65,536 B, without and with `--complex`, every root compared at 60 digits) found no wrong value, no NO_ROOM and no TOO_LONG; 1.16.0 fails 808 of its 952 runs. casim's own check reads each printed root's text back at 60 digits against the formula's roots: none wrong in 8,000 (2,000 biquadratics, each as an equation and an inequality, without and with `--complex`) in `make check`, and 2,142 more through the firmware's core in the developer tests.

## How it's tested (at this tag)

- `make test`: 21 programs with 122,657 checks. They read every answer back through an independent evaluator (the calculator firmware's core) and compare values.
- The golden corpus, 10,822 calls compared byte for byte; the two that moved are recorded with their 1.16.0 answers (tests/golden/moved/cas-051.txt).
- Frame and symbol gates: no frame over 1 KiB, no `pow` linked, and every function's frame against the recorded table; none of the accepted moved.
- Value checks beside the corpus judge Taylor polynomials, limits, integrals, sums, inequalities and solve's and integrate's steps against independent constructions. New: scripts/bq-values.py, which judges each root by the text it prints, not the value it computed, with two controls that must fail (a sign turned, a ÷D dropped); planted in the source, those two faults pass the 1E-24 read-back and this check catches them. tests/bq_test.c does the same through the core, and tests/incheck_check.c reaches the order's bound beside a biquadratic, which no input found reaches, by construction. The steps check now judges the BIQUADRATIC page.
- The docs: every `casim` row of docs/language.md and the units' example files is run, each again with the series route compiled out, and every backticked answer in docs/language.md's prose must be in one of them or in the golden corpus. New: work/051-examples.txt's 30 rows and 7 in docs/language.md.
- CI on every push: `make check` under gcc and clang, `make test`, CMake under gcc and clang, WebAssembly, and the ESP-IDF component for the ESP32-S3.
- Mutants (scripts/mutants.py): 708 deliberate faults, and at this tag's tree `make test` catches 700 (work/v1.17.0-mutants.txt). The eight that survive are 1.16.0's eight, and searched again at this tree each moves exactly the lines it moved at 1.16.0's. CAS 051's 15 are caught, the reviewer's own among them (`if (!bq_sorted(…))` made dead, which the hidden set, the developer tests and the values check all missed, since no input found reaches the order's bound; tests/incheck_check.c now reaches it by construction). Four shards ran out their 6 h and lost their logs; the record says how each of their results was recovered or run again. In the same search the build's own lines moved in none.
- Hidden sets kept by the project's reviewer, independent of this repository, rerun at each unit's acceptance. At CAS 051's: its own, 952 runs, none failing, and the earlier units', 8 moved, each right.
- On the ESP32-S3, at this tag's tree (deeeab7, 2026-12-10 16:01:45Z to 16:24:45Z), every one of the bench's 1,558 cases is byte-identical to the host, and the steps of the 313 derivatives, integrals, solves and partial fractions page as the host's:
  - with a 16,384 B arena, the size the calculator runs it with;
  - 11 cases are new, CAS 051's: nested, denested, with a denominator, a negative Y and a complex Y under `--complex`, ruling 2's PARTIAL, beside other factors, X^8+X^2, large coefficients that fit and one that is TOO_LONG, and an inequality. A biquadratic alone takes 28 ms to 33 ms (3 ms for ruling 2's PARTIAL), X^8+X^2 39 ms, 66 ms beside two other factors and as an inequality, and the TOO_LONG one 132 ms. A biquadratic's stack is at most 2,976 B;
  - against 1.16.0's run, over the 1,491 cases both list once: the arena moved in none and the stack in two, `X^4-10×X^2+1` as an equation (1,760 B to 2,976 B) and `≤0` (2,864 B to 2,976 B), the two that 1.16.0 left PARTIAL; they now take 33 ms and 58 ms (1.16.0: 4 ms and 5 ms). Time over the other 887 cases above 2 ms, median ratio 1.023 (0.878 to 1.351). The most, a collect of 191 products, takes 10.1 ms (1.16.0: 7.5 ms), the same in a second run at 32,768 B; none of CAS 051's code runs in it, and the cause is not yet traced;
  - worst stack 11,360 B read with interrupts masked, plus a 384 B interrupt allowance (two frames, or the most measured over the masked reading where that is larger: 336 B in this run), 11,744 of a 12 KiB task;
  - nesting deeper than 44 levels is refused (NO_ROOM);
  - about 317 KB of Casimir's code at -O2 (316,524 B), 15,252 B under decision 105's 331,776 B line.

## Not yet, after 1.17.0

These print a line without the note it could have, print a row the answer doesn't need, have no value where the sum has one, refuse, or print a constant as written. None of them is a wrong value.

New with CAS 051, each a refusal:

- **Cubics aren't solved by formula:** `X^3-2×X-5` is `PARTIAL, DEGREE 3 LEFT`, as at 1.16.0.
- **A complex Y with a×c not a square, under `--complex`:** `X^4+X^2+2` is `PARTIAL, DEGREE 4 LEFT`, since its roots need a fourth root of a complex number; without `--complex` it is `NO REAL ROOTS`.
- **Only a×X^4+b×X^2+c is read:** two biquadratics that factoring leaves as one degree-8 factor stay whole, `(X^4-10×X^2+1)×(X^4-4×X^2+2)` is `PARTIAL, DEGREE 8 LEFT`; a quadratic in X^3 too, `X^6-4×X^3+1` is `PARTIAL, DEGREE 6 LEFT`; and a quartic with an odd term, `X^4+X^3+X^2+X+1`, is `PARTIAL, DEGREE 4 LEFT`.
- **Large coefficients can pass the line:** `9999991×X^4-9999973×X^2+1` is TOO_LONG, its four nested roots longer than 191 bytes.

Carried from 1.16.0, with CAS 050, each a refusal, as at 1.16.0:

- **Letters and π in an inequality are refused,** NOT_NUMERIC: `A×X>B` and `X^2<π`. The answer turns on a letter's sign, which one line can't say without cases.
- **Quotients and ABS aren't solved as inequalities:** `(X-1)÷(X+2)>0` and `ABS(2×X-1)<5` are NOT_POLYNOMIAL, as their equations are.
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

Carried from 1.12.0, with CAS 045, each a refusal, the same at this tag except where struck:

- **LN(EXP(u)) and SQRT(EXP(u))^2 outside CAS 042's form stay NOT_INTEGRABLE:** `LN(EXP(X))` from -1 to 1, `SQRT(EXP(X))^2` from 0 to 1 and `COS(LN(SQRT(EXP(X))^2))` from 0 to 1. integrate's twin has no antiderivative for them through CAS 042's form, and the table reads them as typed.
- ~~**LN(EXP(u)) with u a product or a sum, times another factor, is NOT_INTEGRABLE** in integrate and defint alike~~ Fixed by CAS 047: `2×LN(EXP(SIN(X)^2×COS(X)))` from 0 to 1 is `2×SIN(1)^3÷3`, and the item's other examples answer (above).
- ~~**A sum of a polynomial and a SIN and COS product is NOT_INTEGRABLE in defint, though integrate answers it**~~ Fixed by CAS 046: `SIN(X)^3×COS(X)+X` from -1 to 2 is `COS(-1)^2÷2-COS(-1)^4÷4-COS(2)^2÷2+COS(2)^4÷4+3÷2`.
- **A condition on an argument that isn't linear, and that CAS 045 doesn't decide, is still refused IMPROPER**, as at 1.11.0 (ruled to stay until a row integrate can answer reaches it).

Carried from 1.11.0, with definite SIN and COS integrals (CAS 044), each right in value, printed in canon's form, and the same at this tag:

- **An odd function at a negative bound keeps its sign inside:** `SIN(X)^2` from -1 to 2 is `SIN(-2)÷4-SIN(4)÷4+3÷2`.
- ~~**A radical's power isn't combined with its root:** `SIN(X)^3` from 0 to π÷6 is `-SQRT(3)÷2+3^(3÷2)÷24+2÷3`, which is 2÷3-3×SQRT(3)÷8.~~ Fixed by CAS 048: it is `-3×SQRT(3)÷8+2÷3`.
- **A 0 by symmetry over bounds off the table prints as its terms,** since COS(-1) isn't taken to COS(1): `SIN(X)^3` from -1 to 1 is `COS(-1)-COS(1)-COS(-1)^3÷3+COS(1)^3÷3`, exactly 0. Over the table's bounds the 0 is seen: from -π to π it is `0`.
- **Substitution and parts don't reach defint:** `X×SIN(X)^2` from 0 to π is NOT_INTEGRABLE, as the integrand outside CAS 042's form is.
- ~~**LN(EXP(u)) with X inside u is refused IMPROPER on a finite integrand,** where the right refusal is NOT_INTEGRABLE~~ Fixed by CAS 045, and the right result was the answer, not NOT_INTEGRABLE: 1.11.0's line here was wrong on that point. `COS(LN(EXP(X+1)))` from 1 to 2 is `-SIN(2)+SIN(3)`.

Carried from 1.10.0. With x^n = c under the bit (CAS 043), each the line without the bit, never a wrong value; CAS 044, CAS 045 and CAS 046 reach defint only and CAS 047 LN and LOG of EXP or ALOG only. CAS 051 reaches solve, so these were run again at this tag (deeeab7) and print as written, the 199 and 263 included:

- **Every root doesn't fit the line for most n past 6:** `X^7=1` is `SOLVED, 6 CPLX: X=1` and `X^9=64` `SOLVED, 8 CPLX: X=4^(1÷3)`, with the bit or without it. Of x^n = c for n 2 to 12 over 14 values of c in three modes (462 lines), 199 give every root and 263 the line without the bit.
- **Only a pure power of the variable:** `(X+1)^3=2` is `PARTIAL, DEGREE 3 LEFT` under the bit, as without it. Letters stay as at 1.9.0 (`X^3=A` is `SOLVED: X=A^(1÷3); A≥0` with the bit).

With SIN and COS integrals (CAS 042), each a refusal, never a wrong value, as at 1.10.0 (CAS 044, 045 and 046 change defint's path, not integrate's; CAS 047 changes integrate's domain check for LN and LOG of EXP or ALOG only, and these examples print at this tag as at 1.13.0):

- **A sum with letter or π coefficients runs out of room** at the calculator's 16,384 B more often than one with numbers, since each such coefficient is kept as an expression: `A×SIN(X)^8` needs 17,808 B, `A×SIN(X)^6+π×COS(X)^4` 20,704 B.
- **The degree is 24 in COS(θ) over the whole integrand,** so `SIN(24×X)×SIN(X)` and `SIN(X)^25` are refused though each argument is within 24 times θ.
- **expand doesn't cancel a rational coefficient in letters once π is multiplied in** (π÷(π+A^2×π) beside 1÷(A^2+1)). integrate's check works around it by checking the answer as built; the cause is expand's.
- **Refused, as outside the unit:** a letter in an argument (`SIN(A×X)^2`), arguments with no common angle (`SIN(X)×SIN(X+1)`, `SIN(X)^2+SIN(SQRT(2)×X)^2`), a power of SIN or COS times X (`X×SIN(X)^2`), a quotient (`SIN(X)^2÷COS(X)`), and powers of TAN (`TAN(X)^2`). Their definite integrals are CAS 044's (above).
- **Where substitution and parts run out of room first,** NO_ROOM stands when this path doesn't fit either: `COS(3×X)^4×SIN(2×X)` is NO_ROOM at 8,800 B and answers at 16,384 B. Since CAS 047, `(X+1)×LN(EXP(LN(X)×X))` is NO_ROOM at 8,800 B and NOT_INTEGRABLE at 65,536 B, where 1.13.0 refused it NOT_INTEGRABLE at both.

With quadratics and pure powers (CAS 041), as at 1.10.0 and run again at this tag, each a refusal or a row, never a wrong value:

- **A D below 0 everywhere is refused, not answered.** `X^2+X+A^2+1=0`, whose D is -4×A^2-3, is NOT_NUMERIC, where NO REAL ROOTS would be true. No value is taken from digits for letters.
- **A row the 22 points can't witness refuses.** A letter's sign at the 16 added points is its position mod 4, so E shares A's sign at each of them: `X^2=-A×E` is NOT_NUMERIC, though `X^2=-A×B` is `SOLVED: X=SQRT(-A×B); X=-SQRT(-A×B); -A×B≥0`.
- **Square content left inside the root.** Only numbers' squares and single letters' even powers come out: `X^2=(A-1)^2×B` is `SOLVED: X=SQRT(B-2×A×B+A^2×B); X=-SQRT(B-2×A×B+A^2×B); B-2×A×B+A^2×B≥0`.
- **An odd root with letters asks r≥0,** though a negative r has a real odd root: `X^3=A` prints `A≥0`.
- **An even root of a perfect power is left as a power:** `X^4=A^4` is `SOLVED: X=(A^4)^(1÷4); X=-(A^4)^(1÷4)`, where ABS(A) is the plain form.
- **A row for nothing:** `X^2=A×SQRT(A)` prints `A^(3÷2)≥0` beside `A≥0`.
- **Refused, as outside the unit:** a pure power of a linear u (`(X+1)^3=A` is NOT_NUMERIC), a letter in an exponent (`A=P×(1+R)^N` for R), and degree 3 or more with letters but a pure power. With `--complex`, a letter quadratic prints as without it.

Carried from 1.7.0: CAS 042 reaches integrate only, CAS 043 solve under the complex bit only and CAS 044, 045 and 046 defint only, CAS 047 LN and LOG of EXP or ALOG only, and none of these is any of them; CAS 051 reaches solve, so the solve rows below were run again at this tag (deeeab7) and print as written. New with the zero test (CAS 040), each a refusal or 1.6.0's line, never a wrong value:

- **Refused, though X's coefficient isn't 0.** The coefficient reads 0 at every one of the six points where it has a value: 0 on a region holding them all (`(ABS(A+40)-(A+40))×X=1`, 0 for A≥-40, whose 1.6.0 answer held for A<-40); a factor built to vanish at the points; a part under about 1E-31 of its terms (`(SIN(A)^2+COS(A)^2-1+10^-40)×X=1`); or read at one point only, 0 there (`(4×A-147)×SQRT(A-30)×X=1`, which has a value only at A = 147/4 among the points).
- **A 0 coefficient no point reads prints 1.6.0's line,** SOLVED with a row that never holds: functions the bound doesn't read (`(IP(A)+FP(A)-A)×X=1`, `(10^LOG(A)-A)×X=1`), and a domain holding no point (`(2×LN(A-60)-LN((A-60)^2))×X=1`).
- **canon doesn't multiply out (A-B)×(A+B) where a sum holds it:** `(A^2-(A-B)×(A+B)-B^2)×X=1` printed SOLVED at 1.6.0, and 1.7.0 refuses it only because the point test reads its 0. canon's form is unchanged.

With letters as coefficients (CAS 038 and 039):

- **canon's forms, not a student's:** `(X+A)÷B=C` is `X=B×(C-A÷B); B≠0`, `A×X+B=C` is `X=-(B-C)÷A; A≠0`, `F=9÷5×C+32` for C is `C=5×F÷9-160÷9`, and steps' BOTH SIDES for `V=I×R` is `-I×R+V=0`.
- **A row in the expanded coefficient's form:** `A=(B+C)×H÷2` for H has `-B÷2-C÷2≠0`, and `(A×B-A)×X=B` has `-A+A×B≠0`.
- **A row that always holds, or one left unsolved:** `(SQRT(A)+1)×(X+1)=B` has `SQRT(A)+1≠0`, `(SQRT(A)-1)×X=1` has `SQRT(A)-1≠0` (A≠1), `ACOSH(A)×X=1` has `A≥1; ACOSH(A)≠0` (A>1), and `(A^3-1)×X=1` has `A^3-1≠0`.
- **Refused, NOT_NUMERIC as 1.5.0 refuses them:** var dropping out (`A×(X-1)=A×X`), degree 3 or more with a letter but a pure power (`A×X^3+X=1`), var inside a function or a denominator (`A×SIN(X)=B`, `A÷X=1`), a condition no row writes (ASIN's ABS(u)≤1, ATANH's ABS(u)<1), model 33's variable i, a constant with neither a letter nor π (`SIN(1)×X=1`), and an answer where the typed text has no value (`X×(X-A)÷(X-A)=A`). pw's first refusal decides whether letters are read at all: `X^2÷X×A=1` is NOT_POLYNOMIAL, and `A×X^2÷X=1` is `SOLVED: X=1÷A; A≠0`. Past six conditions, NO_ROOM (`A×B×C×D×E×F×G×X=1`).

Carried from 1.5.0. CAS 051 reaches solve only, so of these only solve's two (a note that doesn't fit, and the complex roots of a factor of degree 3 or more) were run again at this tag and print as written; the others, not run again, are no unit's above:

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
- **A refusal that changes kind with the arena.** CAS 037's rows take arena, so a line too long at every arena can run out of room first at the calculator's: `(1+Z×(Y-1)^2)^(-K)` from -2 to N is NO_ROOM at 8,800 B and TOO_LONG at 16,384 B, where 1.4.0 was TOO_LONG at both.
- **The `÷` spelling reaches the rows of the `×` one.** A quotient prints the answer its canon spelling did in 1.1.0, rows for nothing and missing values included. At a letter's 0, a quotient's terms whose power of the letter is 0 or less have values (0^0 = 1), and there the letter's row excludes the sum's value. `X^K÷Y^K` from 0 to N prints `-1÷(X÷Y-1)+(X÷Y)^(N+1)÷(X÷Y-1); Y≠0; X÷Y≠1`, though at Y = 0 and N = 0 the sum is 1, as `X^K×Y^(-K)` printed in 1.1.0. `X^(K-1)÷Y^(K+2)` from 1 to N prints `X≠0`, though at X = 0 the sum is 1÷Y^3 for every N ≥ 1. Where the factor is one of CAS 030's functions of a letter, its row excludes the point now: `Y^K÷SIN(Z)^K` from 0 to N prints `SIN(Z)≠0`, though at Z = π and N = 0 the sum is 1 (rows for nothing, below). They're the class below, where the shift that clears a rational ratio's row is refused past a letter at a negative power.
- **A note that doesn't fit.** Where the line with the note would pass solve's 191 B, solve prints the line as 1.0.1 did, with no note, never TOO_LONG for it and with no root dropped. `(7×X-2)×(3×X^2-9×X-7)×(8×X^2+3×X-2)×(8×X-3)×(X^2-3×X+8)×(8×X^2+6×X-1)×(1×X^2+9×X+3)` prints its ten real roots in 184 B as `SOLVED: …`, and `, 2 CPLX` would make it 192 B. With `--complex` the same input is TOO_LONG. In a family of degree-12 polynomials built to reach the cap, 59 of 1,416 noted answers give way at one seed and 69 of 1,403 at another (measured at 1.5.0, not run again); none in the golden corpus does.
- **The complex roots of a factor of degree 3 or more** aren't counted where solve doesn't find them, with the bit or without it: `X^4+X+1` is `PARTIAL, DEGREE 4 LEFT`. Since CAS 051 a biquadratic's are found and counted (`X^4-2×X^2-1` is `SOLVED, 2 CPLX: …`). (1.7.0's example, `X^4+1`, is a pure power and is `NO REAL ROOTS` now.)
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

Also not on 1.0's list: trigonometric identities (but integrate's SIN and COS polynomials), matrices, letters as coefficients past degree 2 (but pure powers), and implied products (`2X`).
