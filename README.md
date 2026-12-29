# Casimir

Exact computer algebra in portable C11: derivatives, simplification, expansion, solving, integrals, factoring and
partial fractions, from text to text. It was written for a calculator, the STU-32 (an ESP32-S3), and runs anywhere C
does: as a C library, as an ESP-IDF component, and in the browser through WebAssembly. Version 1.38.0.

```
$ build/casim derive "X^2×SIN(X)" X RAD
2×X×SIN(X)+X^2×COS(X)
$ build/casim solve "X^3-3×X+2" X RAD
SOLVED: X=-2; X=1 (MULT 2)
$ build/casim defint "SIN(X)" X 0 π RAD
2
```

Named by Michael Stufflebeam: "I like casimir related to kasimir: proclaimer of peace".

## What it does

| Operation | |
|---|---|
| derive | the derivative of an expression or an equation |
| simplify | one canonical text for each expression, with exact numbers and exact values (SIN(π÷6) is 0.5) |
| expand, collect, subst | distribute and multiply out; gather the powers of a variable; replace a variable |
| solve | the real roots of a polynomial equation of degree ≤ 12, exactly (X=(1+SQRT(13))÷2), and a count of the complex roots it leaves out (`SOLVED, 2 CPLX: X=2`); an equation linear in its variable with letters as coefficients, with where the answer holds (V=I×R for R is `R=V÷I; I≠0`); the variable in a denominator, under a square root, in ABS or in EXP, LN, LOG or a base power, each candidate checked in the equation as typed (SQRT(X+3)=X-3 is `SOLVED: X=6`) |
| integrate, defint | an antiderivative from a table of forms, of a rational function through its partial fractions, and by substitution and by parts (`X×EXP(X)` is `-EXP(X)+X×EXP(X)`); a definite integral, exactly |
| factor | a polynomial over the rationals, each factor proven irreducible |
| pdiv, pgcd, cancel | polynomial division, greatest common divisor, and a quotient reduced by it |
| partfrac | partial fractions over the rationals (`(X^4+1)÷(X^3+1)` is `X+2÷(3×(X+1))-(2×X-1)÷(3×(X^2-X+1))`) |
| taylor | a Taylor polynomial to order 12 about a point, exact (`LN(X)` about 1 to 3 is `(X-1)-(X-1)^2÷2+(X-1)^3÷3`) |
| limit | a limit at a point from either side or both, or at ∞ and -∞, exact (`(1+3÷X)^X` at ∞ is `EXP(3)`) |
| sum | a sum in closed form, to N or to ∞ (`K×2^K` from 1 to N is `-2^(N+1)+N×2^(N+1)+2`, `1÷(K×(K+1))` from 1 to ∞ is `1`), or exactly, term by term, between whole bounds |
| matrix | sums, differences and products of matrices of numbers up to 4×4, a number times or ÷ a matrix, -A, TRANSPOSE(, DET(, INVERSE(, RANK(, RREF( and LINSOLVE(A,B) for A×X=B, on vectors DOT(, CROSS(, NORM( (the length) and PROJ(, EIGENVALUES( as solve gives the roots of det(X·I-A), and EIGENVECTORS( as pages, each eigenvalue's vectors checked, exactly (`DET([[1÷2,1÷3],[1÷4,1÷5]])` is `1÷60`, `INVERSE([[1,2],[3,4]])` is `[[-4,2],[3,-1]]÷2`, `NORM([[1,2,3]])` is `SQRT(14)`, `EIGENVALUES([[1,2],[3,4]])` is `SOLVED: X=(5-SQRT(33))÷2; X=(5+SQRT(33))÷2`) |
| steps | the working of derive, integrate (a rational function through its partial fractions too), solve and partfrac, a step a page, as a student walks it, each ending on the op's answer (`casim_step`) |

docs/language.md is the input language, with every operation's statuses and examples.
docs/how-this-was-built.md says who built Casimir, a team of AI agents with Michael, and how each unit ran.

**What it doesn't do (yet):** complex roots beyond a quadratic's (solve's `--complex` gives those), a sum with no
closed form of the kinds above (Σ 1÷K), trigonometric identities (so not SIN(X)^2's integral), matrices with
letters, eigenvectors of an eigenvalue of degree 3 or 4, and letters as coefficients past degree 2 other than a power alone (X^3+A×X=1), trigonometric equations (SIN(X)=1÷2), and
equations with the variable both inside and outside a function (X×EXP(X)=3). The input uses the calculator's notation (`×`, `÷`, `π`,
upper-case names) and doesn't read implied products (`2X`).

## The guarantee

Casimir prints an exact answer or a status that says why it can't, never an approximation dressed as an answer.

- **The operations that search for an answer check it before printing it, and refuse when the check can't close.**
  integrate differentiates its answer and compares it with the integrand exactly, or, for a substitution or a part,
  proves it from pieces each checked that way, by the chain and product rules. solve divides out every root it
  prints, and keeps a candidate of an equation it used to refuse only where the equation as typed is shown to be
  exactly 0 there. factor proves each factor irreducible and reads the product back as the input. pdiv checks f = q×g + r.
  pgcd and cancel accept a gcd only when it divides both polynomials exactly. partfrac multiplies its terms back
  over the denominator and requires the numerator exactly. defint uses integrate's checked answer.
- **The rewriting operations** (derive, simplify, expand, collect, subst) apply only rules that keep the value
  wherever the input is defined. Tests show they do (below).
- **Every limit is a status:** too long for the output (TOO_LONG), too deep or too big for the memory given
  (NO_ROOM), a factor it can't prove irreducible (PARTIAL, with the correct factorization so far).

## Quick start in C

```sh
make                  # build/libcasim.a, build/casim, build/hello; fetches Intel's decimal library once
make check            # the standalone checks
```

```c
#include "casim.h"

static unsigned char arena[16384];      /* all of Casimir's working memory, given by the caller: the calculator's */

int derivative(char out[192])
{
    /* {op, text, model, var (0-25 for A-Z), repl, repl_model, angle, repl2} */
    casim_req rq = {CASIM_DERIVE, "X^2×SIN(X)", CASIM_MODEL_35, 'X' - 'A', NULL, 0, CASIM_RAD, NULL};
    return casim_run(&rq, out, 192, arena, sizeof arena) == CASIM_OK;  /* out: "2×X×SIN(X)+X^2×COS(X)" */
}
```

```sh
cc -std=c11 -Isrc examples/hello.c build/libcasim.a -lm
```

With CMake: `add_subdirectory(casimir)` and `target_link_libraries(app PRIVATE casim)`, or build it alone:
`cmake -B build-cmake && cmake --build build-cmake && ctest --test-dir build-cmake`.

In an ESP-IDF project, depend on it from `main/idf_component.yml` (idf_component.yml says how). On the ESP32-S3 the
library builds with ESP-IDF 5.4. It takes about 2.2 MB of flash (503,112 bytes of code, 1,765,639 of read-only data,
most of it the decimal library's tables) and 32,512 bytes of RAM for initialised data (the S3 bench's build).

src/casim.h is the whole interface. Nothing allocates: the caller gives the output buffer and an arena (16,384 bytes is the
calculator's budget), and casim keeps no global state.

## Quick start in JavaScript

```sh
scripts/wasm.sh       # build/wasm/casim.mjs, casim.js, casim.wasm (emscripten; docker if emcc isn't installed)
```

```js
import { loadCasimir } from "./casim.mjs";
const cas = await loadCasimir();
cas.derive("X^2×SIN(X)");                    // {status: "OK", out: "2×X×SIN(X)+X^2×COS(X)"}
cas.solve("X^2-2=0");                        // {status: "OK", out: "SOLVED: X=-SQRT(2); X=SQRT(2)"}
cas.defint("1÷X", "-1", "1");                // {status: "IMPROPER", out: ""}
```

wasm/casim.mjs documents the options (var, angle, model, arena, cap, decimal). examples/web/index.html is a page that uses it.
Serve the repository's root (`python3 -m http.server`) and open /examples/web/. casim.wasm is 2.21 MB (1.89 MB
gzipped), most of it the decimal library's tables.

## Limits

- An equation slot on the calculator is 191 bytes. Every operation but derive and simplify stops at 191 bytes with
  TOO_LONG.
- Polynomials have degree ≤ 12 and coefficients ≤ 10^7. Numbers are exact rationals below 2^62.
- matrix works in wide integers and prints an answer when every number in it, and in each value made on the way as the
  text groups ((A×B)×C) that holds a matrix or a name, is below 2^62; past that it is TOO_LONG, or NO_ROOM when the
  arena runs out first. A part with no matrix or name in it is one number, folded whole by simplify as an entry is, so
  `[[1]]×(2^40×2^40÷2^30)` prints while `[[1]]×2^40×2^40÷2^30` is TOO_LONG.
  A matrix nested in parentheses that each carry an operation (`[[1]]+(…)`, `2×(…)`, `TRANSPOSE(…)`) answers to 42
  deep and is NO_ROOM from 43; a minus sign and plain parentheses aren't levels (95 answer). A part with no matrix
  nests to 22, as in simplify, and an entry to 21. At
  8,800 bytes (the calculator gives 16,384, decision 88) every calculator line (191 bytes) the rule prints got its answer in every case measured.
  That is a measurement, not a proven bound. The lines built to need the most were the densest: 32 of `[[1]]` summed
  (2,704 bytes), a 1×1 whose entry is 31 of -1÷3 summed (5,952), and 32 of -1÷3 summed with no matrix (6,080, what
  simplify needs for them). Below 8,800, NO_ROOM may come first. A longer text (the library takes any) that prints got
  its answer at 8,800 too; a refusal past 2^62 can come as NO_ROOM there.
- INVERSE(, RANK(, RREF( and LINSOLVE( (CAS 053) work by the same rule, the one number under INVERSE's and
  LINSOLVE's integers counted as one of the answer's numbers, so `INVERSE([[3037000507,0],[0,3037000537]])` (that
  number is their product, past 2^62) is printed again by →DEC's rule, entry by entry, through casim_run, and is
  TOO_LONG through casim_matrix. At 8,800 bytes each of the 4,869 calculator lines scripts/matrix-solve.py makes
  for the four gave what it gives at 16,384; the most any needed was 3,616 bytes, a 4×4 LINSOLVE( with a 4×4 B, all
  fractions, and 974 need more than 2,048. A measurement, as above, not a proven bound.
- DOT(, CROSS(, NORM( and PROJ( (CAS 054) work by the same rule, a length's sum of squares counted as one of its
  numbers, so `NORM([[2147483648]])` is TOO_LONG as that entry squared is. At 8,800 bytes each of the 9,029 lines
  scripts/vector-check.py makes (the four, and square roots carried through 052's and 053's operations) gave what it
  gives at 16,384; of its 7,381 answers the most any needed was 2,024 bytes, a 4×4 LINSOLVE( whose roots cancel, and
  none needed more than 2,048. A
  measurement, as above, not a proven bound.
- EIGENVALUES( (CAS 055) prints solve's line for det(X·I-A), so solve's limits hold (coefficients ≤ 10^7 once cleared
  to integers, else NO_ROOM), and the polynomial is worked in rationals below 2^62, else TOO_LONG. It needs the arena
  solve needs for that polynomial: at least 4,360 bytes, so at 2,048 each that reaches solve is NO_ROOM (a refusal
  found before it still prints), and up to 5,896 under the complex bit (four complex roots, X^4+9). At 8,800 bytes
  each of the 6,128 lines scripts/eigen-check.py makes (1,532 matrices in four settings) gave what it gives at 16,384.
  A measurement, as above, not a proven bound.
- EIGENVECTORS( (CAS 056) is EIGENVALUES' line and a page for each root on it, so EIGENVALUES' limits hold, and the
  vectors are worked in rationals below 2^62, else TOO_LONG; a page past 191 bytes is TOO_LONG alone. Each page works
  the answer again: 5,560 bytes at least (a 1×1), so at 2,048 each that reaches solve is NO_ROOM, and at most 6,072
  measured at 4×4. At 8,800 bytes each plain line scripts/eigvec-check.py makes (578 matrices in four settings) gave
  what it gives at 16,384. A measurement, as above, not a proven bound.
- The equations solve used to refuse (CAS 057) take solve's limits for the polynomial they reduce to (degree ≤ 12,
  coefficients that fit 63 bits on the way, else NO_ROOM), at most two square roots and six functions deep. They need
  more of the arena than a polynomial: SQRT(X+3)=X-3 needs 7,296 bytes. At 16,384 bytes none of 800 seeded equations
  (work/057-eqcheck.py's eight classes, 100 a class) was NO_ROOM; at 8,800, 166 were, 70 of them with two square
  roots, and the most any needed was 11,370. A measurement, not a proven bound.
- **Give the task 20 KB of stack on the ESP32-S3.** Up to 1.37.0 this said 12 KB, which was too little. The deepest line read
  on a board took 16,512 bytes with a 16,384-byte arena, an integral with 22 brackets around a nest of functions, and
  17,440 in 1.33.0. With 400 for interrupts and 624, the most that our estimate for other lines has been too low, that makes
  18,464. A search over all commands found nothing deeper, also at an arena of 65,536 bytes, but it is no proof:
  nesting deeper than 44 levels is NO_ROOM, and not every walk counts its levels yet (docs/language.md, "The depth guard").
- Built and tested with gcc and clang on Linux, emscripten, and ESP-IDF 5.4 on the ESP32-S3. Compiled, not run, with
  ESP-IDF 5.4's riscv gcc for the ESP32-P4 at -Werror (scripts/p4-compile.sh). macOS and MSVC are untested. Intel's library needs a different configuration on Windows.

## How it's tested

- **The developer tests** (`make test`; 21 programs, 123,938 checks) read every answer back through an
  independent evaluator and compare values. That evaluator is the calculator firmware's own core
  (cpuchip/stu32-firmware), so these tests need its clone (CORE_REPO, default ../stu32-firmware) at the commit in
  CORE_PIN. They are bq, collect, core_link, defint, derive, exact, examples, expand, factor, fuzz, integrate, opaque,
  pairs, partfrac, poly, series, simplify, solve, stamp, subst and syntax
  (tests/*_test.c). CI runs them too, on the firmware fetched by its sha at exactly CORE_PIN (scripts/ci-test.sh).
- **The standalone checks** (`make check`, and CI) need only this repository:
  - the golden test, 10,822 calls whose exact answers were recorded from earlier sources, so a change shows up;
  - the frame and symbol gates, and the table of every function's frame against the one recorded for its compiler,
    where one is;
  - a gcd check on small primes, partfrac's rule-7 check reached by spoiling a numerator, and the rational integrals'
    check reached by spoiling a term;
  - check-abn, and check-intel: a valid copy of Intel's tarball with one source byte changed is refused by the fetch
    script and by CMake on its pinned SHA-256 (scripts/intel-tgz-control.sh);
  - the examples in docs/language.md and the units' rows and walks in work/0NN-examples.txt (scripts/doc-examples.py,
    3,861 commands, each again with the series route compiled out).
  - Taylor polynomials judged exactly against power series over fractions, the opposite method, in the calculator's
    arena and in 65,536 bytes; and ABS's corners, X^j×ABS(X)^m, by their truth (scripts/taylor-values.py).
  - limits judged against truths built from those power series (a quotient's limit from its first nonzero terms, at
    a point, at ∞ and at -∞), not from derivatives, read back to 45 digits (scripts/limit-values.py).
  - integrals by substitution and by parts judged by differentiating the answer numerically at 90 digits against the
    integrand, at seeded points in every angle mode, with integrands that have no elementary antiderivative refused
    (scripts/integrate-values.py).
  - sums judged by adding the summand itself, term by term at 60 digits, against the answer read at each N, and to ∞
    against a sum run until its terms vanish or the telescoping construction's own value (scripts/sum-values.py); the
    antidifference's check reached by spoiling its answer (tests/smcheck_check.c).
  - inequalities judged against seeded products of known factors: every endpoint a true root at 60 digits and
    membership right at every root and inside every interval and ray (scripts/ineq-values.py); the order's bound and
    the check by points reached by construction and by spoiling the walk (tests/incheck_check.c).
  - biquadratics judged by the text they print, not the value they computed: each root's text read back at 60 digits
    against the formula's roots, in order, counted, real and with the complex bit, and as relations
    (scripts/bq-values.py), and the same through the core with seeded draws (tests/bq_test.c); both refuse a root
    printed with one sign turned or one ÷D dropped.
  - matrices judged by their text against answers worked in Python's fractions, not by casim: sums, products and DET
    by their definitions and Gaussian elimination (scripts/matrix-values.py); INVERSE, RANK, RREF and LINSOLVE by
    Gauss-Jordan (scripts/matrix-solve.py); vectors and their square roots by that file's own square-free split
    (scripts/vector-check.py); EIGENVALUES as solve on the polynomial worked by cofactor expansion, each root read
    back to 40 digits (scripts/eigen-check.py); and EIGENVECTORS' pages by property in each root's own field: the
    count, the reduced basis and (A-λ·I)×v = 0 (scripts/eigvec-check.py). scripts/matrix-asan.sh runs all five
    under AddressSanitizer.
  - the equations solve used to refuse, judged by their own parser and evaluator at 110 digits, not by casim: each
    answer put back in the equation as typed and its domain, no root a scan finds left out, and an identity read as
    one (scripts/eq-check.py, ten classes of seeded equations, the tenth CAS 059's root quartics); with letters, at
    random values where every row holds
    (scripts/eq-letters.py). Both refuse an answer added or taken away, and matrix-asan.sh runs both under
    AddressSanitizer.
  - CAS 059's count of a polynomial's real roots, against 3,259 polynomials within solve's bound whose counts
    scripts/nreal-cases.py makes two ways apart from casim, Sturm's chain over fractions and Descartes' rule with
    bisection (tests/nrcheck_check.c), each again in too little room, where it must give no count and change nothing.

  The golden test is regression only: it shows nothing moved, not that an answer is right. What makes an answer right
  is the library's own checks above and the developer tests.
- **Mutants** (scripts/mutants.py, run locally because it is slow): 1,328 deliberate faults, each of which the tests must
  catch, but for those named in the notes. 1.31.0, 1.32.0, 1.34.0 and 1.35.0 are tagged before a full run, and their
  notes (work/release-1.31.0.md and so on) say which were run on their code.
  The last full run is on 1.38.0's code but for its last changes, how limit reads a nest of ABS: 1,305 of 1,327 were
  caught (work/v1.38.0-mutants.txt) and twenty-two survived. Nineteen of them were left on 1.37.0's code too, and the
  other three change no answer that was tried.
  On 1.37.0's code 1,256 of 1,278 were caught (work/v1.37.0-mutants.txt) and twenty-two survived.
  Three of them were put right after it and are caught. Of the nineteen left eighteen were left on 1.36.0's code too, and
  one swaps two words that mean the same since CAS 075.
  On 1.36.0's code 1,227 of 1,247 were caught (work/v1.36.0-mutants.txt), nineteen survived and
  one didn't compile. Two of the twenty were put right after it and are caught. Of the eighteen left sixteen were left
  on 1.33.0's code too, one is in a line that newer code has made superfluous, and one changes no answer that was tried.
  On 1.33.0's code `make test` caught 1,133 of 1,153 (work/v1.33.0-mutants.txt). Of the twenty
  left ten are 1.29.0's, three were missing tests and have examples since, and seven are guards that no line tried has
  reached. On 1.29.0's code it caught 958 of 968 (work/v1.29.0-mutants.txt), and the ten left are
  1.28.0's, each moving exactly the lines it moved there. At 1.28.0's version commit
  (74353dc) `make test` caught 938 of 949 (work/v1.28.0-mutants.txt):
  ten of the eleven left are 1.27.0's, and searched again there each moves exactly the lines it moved at 1.27.0's tree;
  the eleventh, CAS 064's bu064-room, was a missing test, and two examples added after it (3602569) catch it; CAS 064's
  other 26 are caught. At 1.27.0's tree (009414f) `make test` caught 912 of 922 (work/v1.27.0-mutants.txt), and at
  1.26.0's 906 of 917 (work/v1.26.0-mutants.txt): the ten and the eleven left are 1.25.0's eight and guards of CAS 062's
  that no test reached. At 1.25.0's tree (1523d56) `make test` caught 871 of 879 (work/v1.25.0-mutants.txt): the
  eight are 1.24.0's, and searched again there each moves exactly the lines it moved at 1.24.0's tree; CAS 060's 9
  are caught. At 1.24.0's tree (8799abb) `make test` caught 862 of 870 (work/v1.24.0-mutants.txt): the
  eight are 1.23.1's, and searched again there each moves exactly the lines it moved at 1.23.1's tree; CAS 059's 12
  are caught. At 1.23.1's tree (456cf21) `make test` caught 850 of 858 (work/v1.23.1-mutants.txt): the
  eight are 1.23.0's, and searched again there each moves exactly the lines it moved at 1.23.0's tree; CAS 058's 3
  are caught. At 1.23.0's tree (b20f874) `make test` caught 846 of 855 (work/v1.23.0-mutants.txt): the
  eight are 1.22.0's, and searched again there each moves exactly the lines it moved at 1.22.0's tree; CAS 057's 34
  are caught, and lq041-off, which didn't build there, is caught once rewritten (2752772). At 1.22.0's tree (8f359c2)
  `make test` caught 813 of 821 (work/v1.22.0-mutants.txt). The records of the releases between are
  work/v1.18.0-mutants.txt to work/v1.21.0-mutants.txt.
  At CAS 051's accepted tree (f9fef1d) `make test` caught its 12 new and the four it re-anchored; at 131e748 the three
  of abacus's condition (1), bq051-bound-off, -bound-zero and -bound-im-off, by
  tests/incheck_check.c (work/051-biquadratics.md §14). At 1.17.0's tree (deeeab7) `make test` caught 700 of 708 (work/v1.17.0-mutants.txt):
  the eight are 1.16.0's, and searched again there each moves exactly the lines it moved at 1.16.0's tree. At CAS 050's accepted tree (4cace99) `make test` caught its 12 new, and ls038-off,
  re-anchored; at 1414e32 abacus's in050-typed-le-strict (work/050-inequalities.md). At 1.16.0's tree (aaab7a1)
  `make test` caught 685 of 693 (work/v1.16.0-mutants.txt): the eight are 1.15.0's, and searched again there each
  moves exactly the lines it moved at 1.15.0's tree. At CAS 048's accepted tree (2cd9069) `make test` caught its 14 new, the five for its bound in
  both directions among them (work/048-radicals-in-simplify.md). At CAS 049's accepted tree (3887c62) `make test`
  caught its 1 new, and td035-defint-letter, re-anchored (work/049-gate-no-room.md). At 1.15.0's tree (822fc8d)
  `make test` caught 672 of 680 (work/v1.15.0-mutants.txt): the eight are 1.14.0's, and searched again there each
  moves exactly the lines it moved at 1.14.0's tree. At CAS 047's accepted tree (5178e41) `make test` caught its 4 new, abacus's among them
  (work/047-ln-exp-rule2.md). At 1.14.0's tree (1b4d146) `make test` caught 657 of 665 (work/v1.14.0-mutants.txt):
  the eight are 1.13.0's, and searched again there each moves exactly the lines it moved at 1.13.0's tree. At 1.13.0's tree (0b1a937) `make test` caught 653 of 661 (work/v1.13.0-mutants.txt): the
  eight are 1.12.0's, and searched again there each moves exactly the lines it moved at 1.12.0's tree. At CAS 046's
  accepted tree (554d230) `make test` caught its 9 new, abacus's five among them (work/046-defint-sum.md). At 1.12.0's tree (e7b2c51) `make test` caught 644 of 652 (work/v1.12.0-mutants.txt): the
  eight are 1.11.0's, and searched again there each moves exactly the lines it moved at 1.11.0's tree. At CAS 045's
  accepted tree (d04d654) `make test` caught its 3 new, and abacus's F2 after it as cas045-never0
  (work/045-typed-domain-positive.md). At 1.11.0's tree (84da80f) `make test` caught 640 of 648 (work/v1.11.0-mutants.txt): the eight
  are 1.10.0's, and searched again there each moves exactly the lines it moved at 1.10.0's tree. At CAS 044's accepted
  tree (dd5edb1) `make test` caught its 4 new (work/044-trig-definite-integrals.md). At CAS 043's accepted tree (a938637) `make test` caught its 12 new and
  pp041-off at its new anchor (work/043-complex-pure-powers.md). At 1.10.0's tree (2e62056) `make test` caught 636 of 644 (work/v1.10.0-mutants.txt):
  the eight are 1.9.0's, and searched again there each moves exactly the lines it moved at 1.9.0's tree. At CAS 042's accepted tree (2977838) `make test` caught its 17 new (work/042-trig-integrals.md).
  At 1.9.0's tree (cf11f9f) `make test` caught 624 of 632 (work/v1.9.0-mutants.txt): the eight are 1.8.0's, and searched
  again there each moves exactly the lines it moved at 1.8.0's tree. At CAS 041's accepted tree (610c81b) `make test` caught 25 of its 27 new and the four CAS 038
  and 039 mutants whose anchors it moved; lq041-check-d-off and lq041-check-root-off are equivalent there: each drops one of the
  two identity checks on the roots, and each identity holds by construction (work/041-quadratics-with-letters.md). At 1.8.0's tree (c564e41) `make test`
  caught 607 of 615 (work/v1.8.0-mutants.txt): six are 1.7.0's and two CAS 041's, and searched again there each of the
  six moves exactly the lines it moved at 1.7.0's tree, and the two none. At CAS 040's accepted tree (69b97e6) `make test` caught its 12 new and the three CAS 038
  mutants whose anchors it moved (work/cas040.md). At 1.7.0's tree (8a76a80) `make test` caught 582 of 588
  (work/v1.7.0-mutants.txt): the six are 1.6.0's, and searched again there each moves exactly the lines it moved at
  1.6.0's tree. At 1.6.0's tree (175c160) `make test` caught 570 of 576
  (work/v1.6.0-mutants.txt): the six are 1.5.0's, and searched again there each moves exactly the lines it moved at 1.5.0's tree. At CAS 038's accepted
  tree (eedbf16) `make test` caught its 25 (work/038-letters-in-solve.md), and at CAS 039's (771fdbd) 34 of the 35
  run on 038's and 039's; the one that survived, ls038-steps-fallback, is equivalent there (work/039-letter-steps.md)
  and is retired. At 1.5.0's tree (cd7db86) `make test` caught 537 of 543 (work/v1.5.0-mutants.txt), which
  names the six with what masks each: 1.4.0's five, four of which move the same searched lines as at 1.4.0, and
  factor026-letter-off, whose row CAS 037's row on a power with K in its exponent prints too. At CAS 036's accepted
  tree (ead17ba) `make test` caught its 10 new (work/036-missing-values.md), and at CAS 037's (8b6f1d7) the 17 run
  on CAS 037's reading (work/037-wrong-values.md).
  ratio025-negpow-row-off was among those 17: CAS 036 moved its pin, work/033-examples.txt:55, to the line the mutant
  prints, so it survived at ead17ba, and CAS 037 put the row back. At 1.4.0's tree (6090b8c) `make test` caught 514 of
  519 (work/v1.4.0-mutants.txt), which names the five with what masks each: cancel-rewind-keeps-cache, as at 1.3.0,
  and four older checks beside CAS 035's
  typed walk (cond-site2-lhopital, ser-root-of-negative and ser-ln-no-value, which no searched line separates from the
  build, and div-letter-off, which drops only rows the kept rows imply). At the version commit (9eaab97) it caught 509;
  of the nine older checks that survived there beside cancel-rewind-keeps-cache, 6090b8c pins the lines where five
  alone decide. At CAS 034's accepted tree (4c0523b) `make test` caught 480 of 482, the 5 new on CAS 034's
  total functions (work/034-total-functions.md) among them: said-whole-fn, which CAS 034's own branch made inert, is
  retargeted at 8512c5a and caught there, and cancel-rewind-keeps-cache survived. At CAS 035's accepted tree
  (a6836d0) it caught the 37 on CAS 035's typed domain (work/035-typed-domain.md). At 1.3.0's tree `make test` caught
  475 of the 477 (work/v1.3.0-mutants.txt), the 8 new on CAS
  032's rows (work/032-redundant-row.md) and the 5 on CAS 033's (work/033-divisor-rows.md) among them. The two that
  survived there differ from the build on no known input: cancel-rewind-keeps-cache (CAS 031's), the one named, and
  ratio025-negpow-mono-row (CAS 025's), whose fault CAS 032 made invisible. That one is retargeted since at a fault a
  line shows (a monomial at a negative power kept from the probe as well as the row), and the golden corpus catches
  it. At CAS 032's and CAS 033's accepted trees
  (fde2bc3, 63b9215) it caught 470 of 472 and 474 of 477; the third survivor there, ratio025-negpow-row-off, is caught
  by a pin added at 951151b. It caught 463 of 464 at 1.2.0's tree (work/v1.2.0-mutants.txt), the first of those named,
  and all 456 at 1.1.2's tree (work/v1.1.2-mutants.txt), as it caught all 450 at 1.1.1's tree
  (work/v1.1.1-mutants.txt), all 445 at 1.1.0's tree (work/v1.1.0-mutants.txt), all 435 at 1.0.1's tree
  (work/v1.0.1-mutants.txt) and all 428 of 1.0.0-rc7's at rc7's tree (work/rc7-mutants.txt). At 1.1.1 one survived at
  first: CAS 029's rule took over the case that had caught it, and three rows now reach it.
  After the arena move to 8,800 B, two faults survived, one in the run of
  the 62 near the change and one in the full run (290 of 291): noroom-start-unnoted and limit-sides-share-arena had
  been caught only by rows that ran out of room at 8,192 and fit at 8,800. Each gained a row that reaches it at its
  new arena, and both are caught again. Each mutant's copy
  re-records its frame table first,
  so a fault that only moves a frame isn't counted as caught; the one fault whose catch is the frame table itself (the
  rational-integral hook moved into do_integrate) is named in the script. When there were 80, the standalone checks
  first caught 64. The other 16 changed answers only where the developer tests looked, so their inputs that expose
  each fault were added to the golden corpus, 34 lines found by scripts/golden-harvest.py, and the standalone checks
  then caught 80 of 80. Those lines were chosen because they catch those 16 faults, so a fault unlike them can still
  need the developer tests.
- **Acceptance.** Each unit of work was accepted against hidden test sets that a separate reviewer ran, comparing
  against other systems as black boxes. Every unit's sets are rerun at each acceptance.
- **The S3 bench** (scripts/device.sh) runs 1,636 cases on the chip, through the ESP-IDF component, and requires every
  answer to be byte-identical to the host's.

## How it was made

Casimir was written by an AI coding agent (Claude) in units of work set and reviewed by a second agent, under Michael
Stufflebeam's direction. work/ holds those units, CAS 001 onward: each rule's reason and its visible examples, as the
history of the design. They name abacus (the reviewer's units, decisions and hidden test sets), which is private, so
its paths won't open for you. They also name abacus-firmware, the calculator's firmware: it is now public as
cpuchip/stu32-firmware, its history rewritten once, so a firmware commit id in work/ is an old one (its
docs/commit-map.txt maps each to the new). docs/canonical-form.md is the output form's contract.

**Clean room.** Every algorithm is written from the mathematics and its published description (textbooks, papers,
encyclopedia articles), or from a unit's rules. No source code of any computer algebra system or calculator
implementation was read. Other CAS programs served only as black boxes in the reviewer's tests: run and compared,
never read. Casimir links no big-number library. Its numbers are exact rationals in 64-bit integers. It reads
decimal literals, and evaluates a constant where a sign or a pole's place is needed, in decimal128 through the number
layer below. solve and factor find candidate roots in binary floating point and keep only what divides exactly.

## The number layer and Intel's library

- third_party/abn is the number interface Casimir is written against: IEEE 754 decimal128 through Intel's library.
  It's vendored unedited from the calculator firmware, which owns it. `make check-abn` verifies it against the SHA-256s
  in third_party/abn/PIN (and, with a firmware clone, byte for byte against the firmware).
- Intel's Decimal Floating-Point Math Library is fetched from Intel's distribution at netlib, by URL and SHA-256
  (scripts/fetch-intel-dfp.sh; cmake/intel-dfp.cmake). It isn't committed here. CI keeps the tarball in its cache, keyed on that SHA-256 and
  checked against it like a download; on a cache hit the jobs run with CASIM_INTEL_OFFLINE=true, under which the
  fetch script, CMake and make test's copy for the firmware's core refuse to fetch.

## Licences

Casimir, including third_party/abn: MIT (LICENSE). Intel's Decimal Floating-Point Math Library: BSD-3-Clause, its
notice in third_party/intel-dfp/LICENSE, which every distribution of a build must carry.
