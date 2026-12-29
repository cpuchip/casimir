Casimir 1.20.0: vectors of numbers, and square roots in the matrix call. `casim matrix "NORM([[1,2,3]])" RAD` is `SQRT(14)`, `CROSS([[1,2,3]],[[4,5,6]])` is `[[-3,6,-3]]`, and the unit vector `[[1,2]]÷NORM([[1,2]])` is `[[SQRT(5)÷5,2×SQRT(5)÷5]]`. The new names are read only in the matrix call; no other operation's answer moves.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong, found on 2026-12-24:** an integral with LN(ABS(a×X+b)) beside a factor in X can be off by a function of X. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`; show steps' `CHECK` line passes there and is wrong too. Also `limit '-X' X -∞ ''` is `-∞`, and should be `∞`; and `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π`, which isn't real. Fixed in [1.35.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.35.0.md).

**Known wrong, found on 2026-12-24:** a whole number from 2147483648×10^9 up, typed or made by casim on the way, is read with the wrong sign or size: `solve 'X^2=-1E18×π'` is `SOLVED`, though no real X solves it; `limit '3E18×X' X ∞ ''` is `-∞`, and `simplify 'ABS(3E18×π)'` is `-3000000000000000000×π`. Fixed in [1.34.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.34.0.md).

**Known wrong, found on 2026-12-24, with the complex bit off:** a quadratic or a pure power of X can be `SOLVED` where it has no real root, if the number under the root is below 0 and holds π: `casim solve 'X^2=-π' X RAD` is `SOLVED: X=SQRT(-π); X=-SQRT(-π)`, and no real X solves it. Fixed in [1.33.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.33.0.md).

## What's new since 1.19.0

- **DOT(, CROSS(, NORM( and PROJ(** (CAS 054), in `casim_matrix`, `CASIM_MATRIX` and `casim matrix`, on vectors of numbers: a row or a column of 1 to 4 entries. The names, a new status, how a root prints and the refusal of a bare `[1,2,3]` are Michael's choices, as recommended (A233):
  - `DOT(u,v)` is u·v, a number; `CROSS(u,v)`, 3 entries each, is the cross product, shaped as u; `NORM(u)` is the length, a number; `PROJ(u,v)` is the projection of u onto v, (u·v÷v·v)×v, shaped as v. u and v have as many entries, either shape, and mix freely: `DOT([[1,2,3]],[[4],[5],[6]])` is `32`, `CROSS([[1],[2],[3]],[[4,5,6]])` is `[[-3],[6],[-3]]`, `PROJ([[1,2]],[[3,4]])` is `[[33÷25,44÷25]]`. Sizes are checked before any work: unequal lengths, CROSS( not at 3 entries, and a name on a matrix that isn't a vector or on a number are SIZE_MISMATCH;
  - **the square root:** NORM's is simplify's since CAS 048, square factors pulled out and no root left under a ÷: `NORM([[2,4,4,6]])` is `6×SQRT(2)`, `NORM([[1÷2,1÷3]])` is `SQRT(13)÷6`, and `NORM([[3,4]])` is `5`;
  - **one root per value,** carried through the matrix call: products multiply roots, `NORM([[1,1]])×NORM([[1,2]])` is `SQRT(10)`; a ÷ rationalizes, `1÷NORM([[1,1]])` is `SQRT(2)÷2`; `DET(` of an n×n multiplies by the root to the n, `DET([[1,2],[3,4]]×NORM([[1,1]]))` is `-4`; `INVERSE(`, `LINSOLVE(`, `TRANSPOSE(` and a minus carry it, and `RANK(` and `RREF(` drop it. Like roots add, `NORM([[1,1]])+NORM([[2,2]])` is `3×SQRT(2)`, and a value of zeros has none and takes the other's in a sum, `NORM([[-4,2,3]])-0` is `SQRT(29)`. A triangle's area and the cosine of an angle come out exact: `NORM(CROSS([[1,2,3]],[[4,5,6]]))÷2` is `3×SQRT(6)÷2`, and `DOT([[1,2]],[[3,4]])÷(NORM([[1,2]])×NORM([[3,4]]))` is `11×SQRT(5)÷25`;
  - **the form:** an answer with a root prints entry by entry, `INVERSE([[1,2],[3,4]]×NORM([[1,1]]))` is `[[-SQRT(2),SQRT(2)÷2],[3×SQRT(2)÷4,-SQRT(2)÷4]]`; one whose roots cancel keeps CAS 053's form, `LINSOLVE([[1,2],[3,4]]×NORM([[1,1]]),[[1],[2]]×NORM([[1,1]]))` is `[[0],[1]]÷2`;
  - **the statuses:** UNLIKE_RADICALS (19) for a sum of unlike roots, which the matrix call can't hold: `NORM([[1,1]])+1` and `NORM([[1,1]])+NORM([[1,2]])`. `PROJ(` onto the zero vector is UNDEFINED, as a ÷ 0 is. `CASIM_UNLIKE_RADICALS` is appended after the existing values, so no number moves. The calculator's firmware, read in its code (not run), would show the matrix call's statuses 15 to 19 as INVALID DATA, or UNSUPPORTED in show steps; none can reach it until the matrix screen exists;
  - **typed decimals and →DEC:** CAS 019's mark, entry by entry: `NORM([[0.5,1]])` is `0.5×SQRT(5)`, as simplify's `SQRT(0.5^2+1^2)` is. Under →DEC the numbers print as decimals and the root stays, as in simplify: `casim --decimal matrix "NORM([[1,2,3]])" RAD` is `SQRT(14)`;
  - **the rule:** 1.19.0's, with a length's sum of squares and a root's radicand counted among a value's numbers, so `NORM([[2147483647]])` is `2147483647` and `NORM([[2147483648]])` TOO_LONG, as that entry squared is;
  - **room:** at the calculator's 8,800 B, each of the 9,029 lines casim's own check makes gave what it gives at 16,384 B; of its 7,381 answers the most any needed was 2,024 B, a 4×4 LINSOLVE( whose roots cancel, and none more than 2,048 B. That's a measurement, not a proven bound;
  - **nesting:** each name is a level, as `TRANSPOSE(` is: `CROSS(` and `PROJ(` nested 42 deep answer and 43 is NO_ROOM;
  - the other operations are unchanged: `NORM(2)` and `DOT(1,2)` are SYNTAX in simplify and derive, as `DET(` is.
- **What moves**, against 1.19.0: nothing. The golden corpus 0 of 10,822; the documented examples 0 (CAS 054 adds 83 rows and 7 in docs/language.md); the developer tests 0; and the reviewer's hidden sets of the earlier units 0 of 45,135 records and lines.
- **Measured:** S3 code 334,078 bytes (4,256 more than 1.19.0's 329,822), under decision 106's 362,496 B line (Michael's, another 30 KiB on decision 105's 331,776, for vectors and then eigenvalues), with 28,418 B left. No accepted frame moved, on the host or the S3. On the S3, CAS 054's slowest calculator line, PROJ( nested 42 deep, takes 28.2 ms. Against 1.19.0 on the chip, CAS 052's and 053's matrix lines run up to 1.71 times slower, though the host does the same work; every other case over 2 ms is within 1.17 times (below).

**The guarantee is unchanged:** an exact answer, or a status that says why not. Never an approximation presented as an answer.

## The known wrong answers

None. CAS 054's hidden set (581 rows, 1,743 records at 2,048, 8,800 and 16,384 B, with SymPy's exact roots as the reference and a second path by a reader that never saw the generator, which disagrees with SymPy on none of its 543 rows) found no wrong answer in its second run; its 12 NO_ROOM are all at 2,048 B, within the stated room. Its first run, at the build before this one, found two: a LINSOLVE( whose roots cancel printed entry by entry, and a root plus zero was refused UNLIKE_RADICALS. Both were fixed before this release, and casim's own check now makes both shapes. That check, scripts/vector-check.py, judges 9,029 lines at 16,384, 8,800 and 2,048 B in `make check`, each answer worked in Python's fractions with its own square-free split and compared byte for byte: none wrong, and its 19,107 controls (a sign turned, a root dropped, a TOO_LONG where the answer fits) all caught.

## How it's tested (at this tag)

- `make test`: 21 programs with 122,657 checks. They read every answer back through an independent evaluator (the calculator firmware's core) and compare values.
- The golden corpus, 10,822 calls compared byte for byte; none moved.
- Frame and symbol gates: no frame over 1 KiB, no `pow` linked, and every function's frame against the recorded table; none of the accepted moved, and nine are new (the root carried around the unchanged operations, the four names, and the rooted print).
- Value checks beside the corpus judge Taylor polynomials, limits, integrals, sums, inequalities, biquadratics, matrices and solve's and integrate's steps against independent constructions. New: scripts/vector-check.py (above), which scripts/matrix-asan.sh now runs under AddressSanitizer too (clean, its control stopped). Every plain NORM( there is also compared with simplify's SQRT of the sum of squares, byte for byte.
- The docs: every `casim` row of docs/language.md and the units' example files is run, each again with the series route compiled out, and every backticked answer in docs/language.md's prose must be in one of them or in the golden corpus. New: work/054-examples.txt's 83 rows, each value worked again in Python's fractions with its own square-free split, and 7 in docs/language.md.
- CI on every push: `make check` under gcc and clang, `make test`, CMake under gcc and clang, WebAssembly, and the ESP-IDF component for the ESP32-S3.
- Mutants (scripts/mutants.py): 775 deliberate faults, and at this tag's tree `make test` catches 767 (work/v1.20.0-mutants.txt). The eight that survive are 1.19.0's eight, and searched again at this tree each moves exactly the lines it moved at 1.19.0's. CAS 054's 19 are caught, every one by the documented examples. The reviewer's hidden set catches 17 of them. Each of the two it passes is caught by one example row alone: one drops the typed-decimal mark from a rooted inverse, which shows only on an entry that is 0 or 1 before its root (`INVERSE([[0.5,0],[0,1]]×NORM([[1,1]]))` is `[[SQRT(2),0],[0,0.5×SQRT(2)]]`, and with the fault `SQRT(2)÷2` in place of `0.5×SQRT(2)`); the other keeps a root on a value of zeros, which since a zero takes the other's root in a sum shows only in a product (`0×NORM([[2147483647,1]])×NORM([[1,1,1]])` is `0`, and with the fault TOO_LONG). Every shard ran to its end inside its 9 h with its log kept. In the same search the build's own lines moved in none.
- Hidden sets kept by the project's reviewer, independent of this repository, rerun at each unit's acceptance. At CAS 054's: its own, 1,743 records, none wrong, and the earlier units', 45,135 records and lines, none moved.
- On the ESP32-S3, at this tag's source (b317f5a, whose code is this tag's; 2026-12-13 08:23:15Z to 08:45:26Z), every one of the bench's 1,599 cases is byte-identical to the host, and the steps of the 313 derivatives, integrals, solves and partial fractions page as the host's:
  - with a 16,384 B arena, the size the calculator runs it with;
  - 13 cases are new, CAS 054's: each of the four once, CROSS( and PROJ( nested 42 deep, a rooted DET(, INVERSE( and 4×4 LINSOLVE(, a unit vector, the length of [[2147483647,1]], a rooted inverse refused TOO_LONG, and UNLIKE_RADICALS. The slowest, PROJ( nested 42 deep, takes 28.2 ms; the most arena, CROSS( nested 42 deep, 7,112 B; the deepest stack, those two, 5,440 B. Over every matrix row the most stack is now CAS 054's 5,440 B, and the most arena still CAS 052's 8,160 B;
  - against 1.19.0's run, over the 1,558 cases both list by name: the arena moved in 12, all CAS 052's and 053's matrix lines, each up 8 B for every matrix value it holds (8 to 32 B), since a value now carries its root; the stack in three, two RREF( lines by 64 B (RREF( now passes through the new frame that carries the root) and `tn SIN nest 42` by a byte (3,823 B to 3,824 B, 1.18.0's figure; not traced). Time over the 932 cases above 2 ms: median ratio 0.998 (0.790 to 1.707). Of these, the 907 that aren't matrix lines have a median of 0.997 and at most 1.166. The 25 matrix lines have a median of 1.157, and 14 are more than 1.13 times slower, the most a 4×4 of fractions ÷ -9, 2,583 µs to 4,408 µs. That isn't more work: on the host that line runs 15,441,422 instructions over 100 calls against 1.19.0's 15,427,032 (0.1% more) in the same time. On the chip it isn't traced; where the code sits in flash is one explanation, and it hasn't been tested;
  - worst stack 11,360 B read with interrupts masked, plus a 400 B interrupt allowance (the most measured over the masked reading in this run, more than two frames' 384 B), 11,760 of a 12 KiB task;
  - nesting deeper than 44 levels is refused (NO_ROOM);
  - about 334 KB of Casimir's code at -O2 (334,078 B), 28,418 B under decision 106's 362,496 B line.

## Not yet, after 1.20.0

These print a line without the note it could have, print a row the answer doesn't need, have no value where the sum has one, refuse, or print a constant as written. None of them is a wrong value.

New with CAS 054, each a refusal, a form or a time:

- **A sum of unlike roots is refused,** UNLIKE_RADICALS: `NORM([[1,1]])+1` is SQRT(2)+1, which the matrix call can't hold, since each value carries one root; simplify prints `1+SQRT(14)` as `SQRT(14)+1`. Phase 5's eigenvectors may need a+b×SQRT(k) entries, which would answer these.
- **A root can't be typed as an entry:** `[[SQRT(2),1]]` is NOT_NUMERIC, as at 1.19.0; a root comes in through NORM(.
- **An answer with a root prints entry by entry,** so it can pass the line where the same answer without the root fits: `INVERSE([[1,2,3,4],[5,6,7,8],[2,6,4,8],[3,1,1,2]]×NORM([[1,1]]))` is TOO_LONG (222 bytes), while the inverse without the root prints over one number.
- **A length whose entry is 2^31 or more is refused,** since its square is counted: `NORM([[2147483648]])` is TOO_LONG, though the answer is the entry.
- **Under →DEC a root stays a root,** as in simplify: `NORM([[1,2,3]])` prints `SQRT(14)` under `--decimal`, not 3.74165738677.
- **CAS 052's and 053's matrix lines are slower on the S3 than at 1.19.0, and the cause isn't traced:** over the bench's 25 matrix lines above 2 ms the median ratio is 1.157, and the most a 4×4 of fractions ÷ -9, 2,583 µs to 4,408 µs (b317f5a, 16,384 B); the 907 other lines above 2 ms have a median of 0.997. Every answer is the same, and on the host the line runs 0.1% more instructions in the same time. Where the code sits in flash is one explanation, untested. It is to be traced on the chip, one line at 1.19.0 against 1.20.0, before the eigenvalue units add matrix code.
- **No power of a length:** `NORM([[1,2]])^2` is `NOT_DIFFERENTIABLE ^`, as any ^ of a value the matrix call works is; `DOT([[1,2]],[[1,2]])` is `5`.

Carried from 1.19.0, with CAS 053, each a refusal:

- **`casim_matrix` called directly keeps the TOO_LONG** where the one-number form's number passes 2^62 while every entry fits: `INVERSE([[3037000507,0],[0,3037000537]])` is TOO_LONG there. `casim_run`, and so the command line and the calculator, prints it entry by entry (above).
- **INVERSE(A)×B can pass the line where LINSOLVE(A,B) fits,** since a product prints entry by entry and LINSOLVE over one number. Both are exact; the second is the shorter way to write it.
- **Up to 4×4, so a 4-unknown system that has many solutions gets the name, not the solutions:** RREF( of [A|B] would need 4 rows by 5 columns. Up to 3 unknowns, `RREF(` of [A|B] shows them.
- **No power of -1:** `[[1,2],[3,4]]^-1` is `NOT_DIFFERENTIABLE ^`; `INVERSE(` is the way.
- **Eigenvalues aren't there yet:** they're a later matrix unit.

Carried from 1.18.0, with CAS 052, each a refusal:

- ~~**No inverse, rank, row reduction or A×X=B yet:** `[[1]]÷[[2]]` is `NOT_DIFFERENTIABLE ÷`.~~ Fixed by CAS 053 (above); `÷` by a matrix is still `NOT_DIFFERENTIABLE ÷`.
- **No letters in a matrix:** `[[X,1]]` is NOT_NUMERIC. Letters get a ruling of their own.
- **No power of a matrix:** `[[1,2],[3,4]]^2` is `NOT_DIFFERENTIABLE ^`; `[[1,2],[3,4]]×[[1,2],[3,4]]` is `[[7,10],[15,22]]`.
- **Values between operations are held to 62 bits,** so a chain can be refused where the whole would fit: `[[2^61]]×[[4]]÷8` is TOO_LONG, grouped as ([[2^61]]×[[4]])÷8, while `[[2^61]]×([[4]]÷8)` is `[[1152921504606846976]]`.
- **A bare row isn't a matrix:** `[1,2,3]` is `NOT_DIFFERENTIABLE [`; `[[1,2,3]]` is one. Kept with vectors (A233): DOT(, CROSS(, NORM( and PROJ( take `[[1,2,3]]` or `[[1],[2],[3]]`.
- **Up to 4×4:** `DET([[2,0,0,0,0]])` is SIZE_MISMATCH.
- **Below 8,800 B, NO_ROOM may come before an answer the rule prints.** The room above is measured, not proven.
- **The calculator can't type a matrix yet:** its entry and display screens are a firmware unit after this one.


CAS 054 reaches only the matrix call, and nothing moved in the golden corpus, the examples or the reviewer's older sets, so the items below are carried from 1.19.0's notes as written there; where one says it was run again, that was at the tag it names.

Carried from 1.17.0, with CAS 051, each a refusal, as at 1.17.0:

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
- **Refused, NOT_NUMERIC as 1.5.0 refuses them:** var dropping out (`A×(X-1)=A×X`), degree 3 or more with a letter but a pure power (`A×X^3+X=1`), var inside a function or a denominator (`A×SIN(X)=B`, `A÷X=1`), a condition no row writes (ASIN's ABS(u)≤1, ATANH's ABS(u)<1), model 33's variable i, a constant with neither a letter nor π (`SIN(1)×X=1`), and an answer where the typed text has no value (`X×(X-A)÷(X-A)=A`). pw's first refusal decides whether letters are read at all: `X^2÷X×A=1` is NOT_POLYNOMIAL, and `A×X^2÷X=1` is `SOLVED: X=1÷A; A≠0`. Past six conditions, NO_ROOM (`A×B×C×D×E×F×G×X=1`).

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

Also not on 1.0's list: trigonometric identities (but integrate's SIN and COS polynomials), matrices (but CAS 052's to 054's, of numbers), letters as coefficients past degree 2 (but pure powers), and implied products (`2X`).
