Casimir 1.23.0: solve answers the equations it refused, with the variable in a denominator, under a square root, in ABS, or in EXP, ALOG, LN, LOG or a base power. `casim solve 'SQRT(X+3)=X-3' X RAD` is `SOLVED: X=6`, `casim solve 'EXP(2×X)-3×EXP(X)+2=0' X RAD` is `SOLVED: X=0; X=LN(2)`, and `casim solve 'V=U×EXP(-T÷(R×C))' T RAD` is `SOLVED: T=-C×R×LN(V÷U); C≠0; R≠0; U≠0; V÷U>0`. Every answer is exact and is put back in the equation as typed before it prints; where that can't be decided the line says UNDECIDED. Of the lines solve answered at 1.22.0, only CAS 041's roots of a function's power move, to the root itself: `X^2=EXP(B)^2` is `SOLVED: X=EXP(B); X=-EXP(B)`.

**Known wrong, found on 2026-12-28:** limit and taylor misread a power of 0 with X in the exponent, and ABS near a point. `limit '0^X÷0^X' X 1 ''` is `1` and `limit '0÷(X-ABS(X))' X 1 ''` is `0`, though neither has a value; `taylor '(-X^2)^(5÷2)' X 0 2` is `0`, though the power has a value at 0 alone; and `taylor '(K×X^2)^(5÷2)' X 0 1` is `0` without the K>0 it needs. Fixed in [1.38.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.38.0.md), whose notes list all eleven kinds.

**Give Casimir's task 20 KB of stack on the ESP32-S3, not the 12 KB this release's documents name:** found on 2026-12-29. A sum with 43 nested brackets under integrate, `X+(X+(…(X^3+X+1)…))`, takes about 17,100 bytes, by estimate, and it can overflow a smaller stack before it is refused. 1.38.0's notes say more.

**Known wrong, found on 2026-12-26 and 27:** a power or a root of a number below 0 can be misread. `limit 'X^(2^π)' X -2 ''` is `(-2)^(2^π)`, which isn't real; `taylor '(-2)^X' X 0 0` is `1`, though (-2)^X has no series in real numbers; and `taylor 'X+(-2)^(LN(4)÷LN(2))' X 1 1` is `UNDEFINED`, though the power is 4 and the series is there. `limit '1÷0^X' X -1 ''` is `0`, though 0^(-1) has no value. `solve 'A×X=(-2)^(2^π)' X` is `SOLVED: X=(-2)^(2^π)÷A; A≠0`, which isn't real either. `solve 'X÷(X-(-2)^(LN(4)÷LN(2)))=0' X` is `NO SOLUTION`, and X=0 solves it. Fixed in [1.37.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.37.0.md), whose notes list all sixteen kinds.

**Known wrong, found on 2026-12-25:** a limit or a series can have a value where the text has none, or leave out what it needs of a letter. `limit 'X^X' X 0 ''` is `1`, though X^X has no real value just below 0; `limit '0^X' X 0 +` is `1`, and should be `0`; and `taylor 'K^X' X 0 1` is `1+X×LN(K)`, without K>0. `limit 'SQRT(ABS(K×X))' X 0 ''` is `UNDEFINED`, and should be `0`. Fixed in [1.36.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.36.0.md).

**Known wrong, found on 2026-12-24:** an integral with LN(ABS(a×X+b)) beside a factor in X can be off by a function of X. `integrate 'LN(ABS(2×X+2))' X` ends in `X×LN(ABS(X+1))` and should end in `X×LN(ABS(2×X+2))`; show steps' `CHECK` line passes there and is wrong too. Also `limit '-X' X -∞ ''` is `-∞`, and should be `∞`; `solve 'X+0^X=0^X-1'` is `SOLVED: X=-1`, though 0^X has no value there; and `solve 'X=(-2)^π'` is `SOLVED: X=(-2)^π`, which isn't real. Fixed in [1.35.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.35.0.md).

**Known wrong, found on 2026-12-24:** a whole number from 2147483648×10^9 up, typed or made by casim on the way, is read with the wrong sign or size: `solve 'SQRT(X)=2E9'` is `NO SOLUTION`, though X=4000000000000000000 solves it; `limit '3E18×X' X ∞ ''` is `-∞`, and `simplify 'ABS(3E18×π)'` is `-3000000000000000000×π`. Fixed in [1.34.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.34.0.md).

**Known wrong, found on 2026-12-24, with the complex bit off:** a quadratic or a pure power of X can be `SOLVED` where it has no real root, if the number under the root is below 0 and holds π: `casim solve 'X^2=-π' X RAD` is `SOLVED: X=SQRT(-π); X=-SQRT(-π)`, and no real X solves it. Fixed in [1.33.0](https://github.com/cpuchip/casimir/blob/main/work/release-1.33.0.md).

**Known wrong, found on 2026-12-23, with the complex bit off or on:** where a divisor holds a root or ABS plus something, such as SQRT(u)+a or ABS(u)+a, a root of the line at which SQRT(u) or ABS(u) equals a is lost. `casim --arena 16384 solve 'X÷(ABS(X)+1)=1÷2' X RAD` is `NO SOLUTION`, though X=1 solves it. A root is lost as well where it makes a radicand with a base power 0: `(X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0` is `SOLVED: X=1`, without X=LN(3)÷LN(2). 1.32.0 fixes this; its notes say more.

## What's new since 1.22.0

- **solve reads the equations it refused** (CAS 057), in `casim_solve`, `CASIM_SOLVE`, `casim solve` and the calculator's solve, as L−R = 0 read canonically, with the typed text's conditions (each divisor ≠ 0, LN's and LOG's argument > 0, SQRT's ≥ 0). The forms and the statuses are Michael's choices, as recommended (A317):
  - **the variable in a denominator:** cleared to one polynomial, a factor shared with a typed divisor taken out exactly, then solved as before, MULT, the CPLX note and the complex bit included. `1÷X+1÷(X-1)=2` is `SOLVED: X=(2-SQRT(2))÷2; X=(2+SQRT(2))÷2`, and `X÷(X-2)=2÷(X-2)` is NO SOLUTION, since 2 has no value there;
  - **at most two square roots,** ABS(u) read as SQRT(u^2) and u^(k÷2) as a power of one, nested or not: L−R times its conjugates is a polynomial whose real roots are the candidates, and each is kept only where L−R is shown to be 0 there exactly. `SQRT(X+3)=X-3` is `SOLVED: X=6` (1 is dropped: SQRT(4) isn't −2), and `ABS(2×X-1)=5` is `SOLVED: X=-2; X=3`. A dropped candidate isn't printed;
  - **one function of the variable,** EXP, ALOG, a base power b^u (b a positive number), LN, LOG, ABS or u^(p÷q), with L−R a polynomial in it: each root goes back through the function's inverse where that has a value, and the inside is solved again by the same rules, at most six deep, so `SQRT(LN(X))=1` is `SOLVED: X=EXP(1)`. A sum of logs is one log of a product (`LN(X)+LN(X-1)=LN(2)` is `SOLVED: X=2`), and two unlike bases with no other term are solved by logs (`2^(X+1)=3^X` is `SOLVED: X=-LN(2)÷LN(2÷3)`). An exponential's answer is LN over LN in its base as typed, exact where it is a rational, and LOG for base 10: `4^X=5` is `SOLVED: X=LN(5)÷LN(4)`;
  - **a product is 0 where a factor is:** `X×LN(X)=0` is `SOLVED: X=1`;
  - **NO SOLUTION and EVERY X:** where nothing solves it, NO SOLUTION (`SQRT(X)=-2`, `EXP(X)=-1`); where every X with a value solves it, `EVERY X` with the typed conditions as rows: `1÷X=1÷X` is `EVERY X; X≠0`, `(X^2-1)÷(X-1)=X+1` is `EVERY X; X≠1`, and `EXP(X)×EXP(-X)=1` is `EVERY X`;
  - **letters as coefficients,** for the rational shape cleared of every denominator and for one function with one value: rows at the answer for each typed divisor, each function's condition and the function's own (EXP's > 0), where they hold a letter. `T=2×π×SQRT(L÷G)` for L is `SOLVED: L=G×T^2÷4÷π^2; G≠0; T≥0`. A row that always holds is left out on these lines (`LN(X)=A` is `SOLVED: X=EXP(A)`); on the lines solve answered at 1.22.0 each row is as it was, except where the root it was written for is now printed as a plain value (What moves, below);
  - **UNDECIDED** where a candidate's sign, a condition or the order of the roots can't be decided, and where a number in the equation is 0 but not shown 0, which could hide an identity: `LOG(LOG(X))=4`, whose answer 10^10000 is past a decimal128's range, `(2^X-3)×(4^X-9)=0`, whose two candidates LN(3)÷LN(2) and LN(9)÷LN(4) are one root that the bound can't show equal, and `EXP(X)×EXP(1)-EXP(X+1)=0`. UNDECIDED is new on solve's lines, though docs/language.md allowed it since CAS 050;
  - **still refused, as at 1.22.0** (NOT_POLYNOMIAL, or NOT_NUMERIC with letters): trig, the variable both inside and outside a function (`X×EXP(X)=3`), two functions of different kinds, a function beside its own root (`SQRT(LN(X))+LN(X)=6`), three or more square roots, a base holding a letter, and the shape where L−R is 0 on a whole interval or nowhere (`ABS(X)=X`). A relation with these is refused as before (`ABS(2×X-1)<5`), and show steps has no page for any of these lines (BAD_ARG), as was ruled for this unit;
  - **room:** these need more arena than a polynomial: `SQRT(X+3)=X-3` needs 7,296 bytes. At the calculator's 16,384 bytes none of 800 seeded equations was NO_ROOM; at the command line's 8,800, 166 were, 70 of them with two square roots, and the most any needed was 11,370. That's a measurement, not a proven bound.
- **A correction in the docs** (9edb596): a vector typed back into the matrix call reads only where its entries are rational; one carrying a square root is NOT_NUMERIC and one carrying 0i1 `NOT_DIFFERENTIABLE 0i1` (work/056-examples.txt, Part 7).
- **What moves**, against 1.22.0: two of CAS 041's lines, answered at 1.22.0, whose root is a power of a function, now printed as that root (`X^2=EXP(B)^2` was `SOLVED: X=SQRT(EXP(B)^2); X=-SQRT(EXP(B)^2); EXP(B)^2≥0` and is `SOLVED: X=EXP(B); X=-EXP(B)`; `X^3=EXP(B)^3` was `SOLVED: X=(EXP(B)^3)^(1÷3); EXP(B)^3≥0` and is `SOLVED: X=EXP(B)`), accepted by the reviewer and in none of the corpus, the docs or the hidden sets; four more of the same kind among the mutant search's inputs, letter quadratics whose root is a perfect power of SIN(A), each the same pair of roots wherever SIN(A)≠0 (`SIN(A)×X^2=SIN(A)` was `SOLVED: X=SQRT(SIN(A)^2)÷SIN(A); X=-SQRT(SIN(A)^2)÷SIN(A); SIN(A)≠0; SIN(A)^2≥0` and is `SOLVED: X=-1; X=1; SIN(A)≠0`; work/v1.23.0-mutants.txt lists the four); every other move is a refusal that now answers: in the golden corpus 3 of 10,822 lines and their 3 →DEC lines, one input, `solve X^2÷X`, NOT_POLYNOMIAL to NO SOLUTION (X^2÷X is X where X≠0, so it is 0 nowhere it has a value; tests/golden/moved/cas-057.txt); in the documented examples, work/005's V0021 the same, and CAS 038's `A÷X=1` and `X^2÷X×A=1`, NOT_NUMERIC and NOT_POLYNOMIAL to `SOLVED: X=A; A≠0` and `SOLVED: X=1÷A; A≠0`; in the developer tests, ten pinned refusals in tests/solve_test.c, each now checked against its answer; and in the reviewer's hidden sets of the earlier units, 438 of 49,268 records, each a 1.22.0 refusal that now answers and was judged right.
- **Measured:** S3 code 366,230 bytes (23,314 more than 1.22.0's 342,916), under decision 107's 393,216 B line (Michael's A318, which raised it by 30 KiB for this unit), with 26,986 B left. On the S3 the accepted frames moved in one place, ls_solve 272 B to 80 B, and CAS 057's 54 functions are new, the largest eq_plain's 416 B; on the host lq_nroot 320 to 304, ls_solve 432 to 112, ls_note 288 to 272 and put_solution 160 to 144 (work/057-equations.md §14 to §16). On the S3 a CAS 057 line takes at most 56.7 ms in the bench (`LN(X)+LN(X-1)=2`) and at most 5,392 B of stack (LN five deep); against 1.22.0 on the chip only V0021's arena moved, from a refusal to 4,616 B, and the time of the cases over 2 ms is a median of 1.007 times (below).

**The guarantee is unchanged:** an exact answer, or a status that says why not. Never an approximation presented as an answer.

## The known wrong answers

None. CAS 057's hidden sets (h057 1,476 records, h057b 348, h057c 124, at 8,800 and 16,384 B and under the complex bit and the models) were judged by the reviewer apart from this repository over three rounds; at the accepted build none is wrong, 36 of h057's and 2 of h057b's are NO_ROOM at 8,800 B, within the stated room, and the 8 h057b records the reviewer's own judge marked were ruled lawful (two rows: `SQRT(LN(X))=LN(X)`, two kernels of different kinds, and `SQRT(X)=X^2+1` with the complex bit, PARTIAL as without it). Before acceptance the reviewer's rounds found wrong lines in the build: identities printed NO SOLUTION (`(X^2-1)÷(X-1)=X+1` among them), and `EXP(X)×EXP(-X)=1` printed UNDEFINED. casim's own checks, widened after the first, found siblings: `EXP(3×X+4)×EXP(X-3)=EXP(3×X+4+X-3)` printed NO SOLUTION and `LN(X)×(EXP(1)×EXP(-1)-1)=0` printed `X=1`. Each was fixed before acceptance (work/057-equations.md §15 and §16). casim's own checks, scripts/eq-check.py and scripts/eq-letters.py, judge every answer apart from casim's arithmetic (below).

A status fault known in CAS 050's inequalities, found by reading the code while building this unit: where the depth guard runs out while an interval's sign is read, the line can print UNDECIDED where it should print NO_ROOM. Both are refusals and no value is wrong; no line reaching it is known yet. The reviewer ruled it a unit of its own after this one, with a row that reaches it. CAS 057's own lines had the same overwrite and it is fixed here (`4^(X^2+2×X-5)=6` is NO_ROOM at 8,800 B).

## How it's tested (at this tag)

- `make test`: 21 programs with 122,657 checks. They read every answer back through an independent evaluator (the calculator firmware's core) and compare values.
- The golden corpus, 10,822 calls compared byte for byte; 3 moved, with their 3 →DEC lines (above).
- Frame and symbol gates: no frame over 1 KiB, no `pow` linked, and every function's frame against the recorded table; the moved ones above, accepted with their cause.
- Value checks beside the corpus, as at 1.22.0, and new: scripts/eq-check.py, which judges 360 seeded equations in nine classes (rational, one root, two roots, ABS, exponentials, two bases, logs, powers, identities) with its own parser and evaluator at 110 digits: each answer put back in the equation as typed and in its domain, no root a scan finds left out, and an identity read as one; each again at 8,800 B, in DEG, under models 33 and STU and with the complex bit. Its 220 planted lines (an answer dropped or added, EVERY X on a solved line, NO SOLUTION on an identity) are all caught. scripts/eq-letters.py judges 75 formulas with letters at random values where every row holds, and its 60 planted lines are caught. scripts/matrix-asan.sh runs both under AddressSanitizer (clean).
- The docs: every `casim` row of docs/language.md and the units' example files is run, each again with the series route compiled out, and every backticked answer in docs/language.md's prose must be in one of them or in the golden corpus: 2,132 commands. New: work/057-examples.txt's rows, each SOLVED, NO SOLUTION and EVERY X row without the complex bit judged by eq-check's evaluator and each with letters by eq-letters'.
- CI on every push: `make check` under gcc and clang, `make test`, CMake under gcc and clang, WebAssembly, and the ESP-IDF component for the ESP32-S3.
- Mutants (scripts/mutants.py): 855 deliberate faults, and at b20f874's tree, whose code is this tag's, `make test` catches 846 (work/v1.23.0-mutants.txt). The eight that survive are 1.22.0's eight, and searched again at this tree each moves exactly the lines it moved at 1.22.0's. CAS 057's 34 are caught, 29 of them by the documented examples (work/057-examples.txt and docs/language.md's solve rows), 2 by the golden corpus and 3 by scripts/eq-check.py. One, lq041-off, didn't build there, since CAS 057 moved the loop it rewrites into a function of its own; rewritten to the same effect (2752772), it is caught by the three corpus lines that caught it at 1.22.0.
- Hidden sets kept by the project's reviewer, independent of this repository, rerun at each unit's acceptance. At CAS 057's: its own three, 1,948 records, none wrong (above), and the earlier units', 49,268 records, 438 moved, each a 1.22.0 refusal now answered and judged right.
- On the ESP32-S3, at de31e27 (2026-12-17), whose code is this tag's (the commit since changes the version text), every one of the bench's 1,636 cases is byte-identical to the host, and the pages of the 321 derivatives, integrals, solves, partial fractions and eigenvector answers page as the host's:
  - with a 16,384 B arena, the size the calculator runs it with, and a 32 KB instruction cache, as the Rev A board runs;
  - 20 cases are new, CAS 057's: LN five deep, SQRT and ABS four deep, a degree-12 PARTIAL, two square roots apart and nested, a rational equation, the reviewer's three controls, an exponential cubic, a base quartic, two bases, a log sum, a fractional power, an EVERY X, three with letters and a refusal. The slowest 56.7 ms (the log sum); the most arena 13,176 B (ABS four deep); the deepest stack 5,392 B (LN five deep);
  - against 1.22.0 run the same way, over the 1,616 cases both list: the arena moved in one, V0021, from its refusal to 4,616 B; the stack in 71, all solve lines: 60 down by 16 to 192 B, and 11 up, each a line refused as at 1.22.0 (checked on the host) that now reaches CAS 057's path before its refusal, the most `SIN(X)=0.5` by 1,024 B. Time over the 746 cases above 2 ms: median ratio 1.007 (0.877 to 1.329); the 131 solve lines among them a median of 1.000 and at most 1.071. 24 cases are more than 1.1 times 1.22.0's, none a solve line (13 Taylor polynomials, 4 integrals, 2 definite integrals, 2 sums, 2 matrix lines and a limit), the most `T0015`, 2,035 µs to 2,705 µs; every answer is the same, and the cause isn't traced;
  - worst stack 11,360 B read with interrupts masked, as at 1.22.0, plus a 384 B interrupt allowance (two frames), 11,744 of a 12 KiB task;
  - about 366 KB of Casimir's code at -O2 (366,230 B), 26,986 B under decision 107's 393,216 B line.

## Not yet, after 1.23.0

These print a line without the note it could have, print a row the answer doesn't need, have no value where the sum has one, refuse, or print a constant as written. None of them is a wrong value.

New with CAS 057, each a refusal or a form:

- **The shapes still refused** (above): trig, the variable inside and outside a function, two kinds of function, a function beside its own root, three or more square roots, a base with a letter, and L−R 0 on an interval or nowhere. `X×EXP(X)=3` needs a function casim doesn't have (Lambert's W); `SIN(X)=0.5` has infinitely many roots, which a line of roots can't list.
- **No steps:** show steps is BAD_ARG on these lines, as ruled for this unit.
- **An identity with a letter is refused:** `EXP(X)×EXP(-X)=A` is NOT_POLYNOMIAL, though it is EVERY X where A=1 and NO SOLUTION elsewhere.
- **UNDECIDED where a decimal128 bound can't decide** (above), though a sharper bound would: `LOG(LOG(X))=4`, `(2^X-3)×(4^X-9)=0`.
- **A degree-4 polynomial from two square roots is left PARTIAL,** as solve leaves such a quartic, even where it has no real root: `SQRT(X)=X^2+1` is `PARTIAL, DEGREE 4 LEFT`, with the complex bit too.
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
- **Only a×X^4+b×X^2+c is read:** two biquadratics that factoring leaves as one degree-8 factor stay whole, `(X^4-10×X^2+1)×(X^4-4×X^2+2)` is `PARTIAL, DEGREE 8 LEFT`; a quadratic in X^3 too, `X^6-4×X^3+1` is `PARTIAL, DEGREE 6 LEFT`; and a quartic with an odd term, `X^4+X^3+X^2+X+1`, is `PARTIAL, DEGREE 4 LEFT`.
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

Also not on 1.0's list: trigonometric identities (but integrate's SIN and COS polynomials), matrices (but CAS 052's to 056's, of numbers), letters as coefficients past degree 2 (but pure powers), and implied products (`2X`).
