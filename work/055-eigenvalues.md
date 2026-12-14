# CAS 055: eigenvalues of a matrix of numbers (EIGENVALUES)

Status: BUILT (§14), off 329a204 on abacus's src GO (#23519); h055 frozen by abacus (#23541), not run here. Before: BLUEPRINT, DECIDED. abacus read it at 4d7ef36 (#23451): §12's three ruled as recommended, and §9's four went
to Michael in one ask (§13), item 3 with a third way, (c), measured in §9. **Michael's (A236 on T99: casim's note seq
211, the ask seq 213, abacus's note and promotion seq 214 and 215, basecamp's promotion seq 216, decided seq 217,
2026-12-13 23:16:31Z):** "All four as recommended": the name EIGENVALUES(A), solve's line as the printed form, (c) for
a polynomial that doesn't factor, and complex eigenvalues under the complex setting only. Waiting on abacus's src GO. Nothing on main but this file, the prototypes' diffs
(work/055-proto.diff, and work/055-proto-c.diff with (c)) and the measurement scripts (work/055-freq.py,
work/055-linelen.py with work/055-classes.py). Named by abacus #23430 (2026-12-13), "CAS 055 = eigenvalues of a matrix of
numbers", next by A63's ranking on T99 and Michael's A231 ("vectors, then eigenvalues"). casim writes the unit; abacus
writes the hidden set (h055, SymPy as the oracle, casim gets only its hash) and the Accepted section. The prototype is
off 08c8862, whose src is 1.20.0's (9515b3a).

**abacus's (#23430), for this file:** (1) bytes first, measured against decision 106's room, stopping if over (§2);
(2) what the answers can be, by size, and how often each happens over random small integer matrices (§3, §4); (3)
whether eigenvalues need a+b×SQRT(k) as a value or only as a printed list (§5); (4) the name and the printed form, the
list's order, repeated roots and complex ones, laid out as an ask with a recommendation each (§9); (5) what
EIGENVALUES(A)+1 or ×2 gives (§6); (6) eigenvectors stay out (§10).

## 1. What a student gets

`EIGENVALUES(A)` in the matrix call, A square, 1×1 to 4×4, of numbers. The answer is the line solve gives for A's
characteristic polynomial det(X·I-A) in X, because that is what the eigenvalues are, and solve already prints every
form they take that Casimir can print exactly:

| text | answer (the prototype, measured) |
|---|---|
| `EIGENVALUES([[2,1],[1,2]])` | `SOLVED: X=1; X=3` |
| `EIGENVALUES([[1,2],[3,4]])` | `SOLVED: X=(5-SQRT(33))÷2; X=(5+SQRT(33))÷2` |
| `EIGENVALUES([[2,1],[0,2]])` | `SOLVED: X=2 (MULT 2)` |
| `EIGENVALUES([[2,0,0],[1,3,0],[4,5,6]])` | `SOLVED: X=2; X=3; X=6` |
| `EIGENVALUES([[4,1,0,0],[1,4,0,0],[0,0,2,0],[0,0,0,3]])` | `SOLVED: X=2; X=3 (MULT 2); X=5` |
| `EIGENVALUES([[1,2,0,0],[2,1,0,0],[0,0,1,3],[0,0,3,1]])` | `SOLVED: X=-2; X=-1; X=3; X=4` |
| `EIGENVALUES([[0,1,0,0],[0,0,1,0],[0,0,0,1],[1,0,10,0]])` | `SOLVED, 2 CPLX: X=-SQRT(5+SQRT(26)); X=SQRT(5+SQRT(26))` |
| `EIGENVALUES([[0,-1],[1,0]])` | `NO REAL ROOTS` |
| `casim --complex matrix "EIGENVALUES([[0,-1],[1,0]])" RAD` | `SOLVED: X=-0i1; X=0i1` |
| `EIGENVALUES([[1,2,3],[4,5,6],[7,8,10]])` | `PARTIAL, DEGREE 3 LEFT` |
| `EIGENVALUES([[1÷2,1],[0,1÷3]])` | `SOLVED: X=1÷3; X=1÷2` |
| `EIGENVALUES(INVERSE([[2,1],[1,2]]))` | `SOLVED: X=1÷3; X=1` |
| `EIGENVALUES([[1,2,3]])` | `SIZE_MISMATCH` |

The 4×4 with `SOLVED, 2 CPLX` is a biquadratic, X^4-10×X^2-1, through CAS 051. `0i1` is solve's own spelling of i
under `--complex` today.

## 2. Bytes (the prototype, p1, throwaway)

S3 text 335,731 B (scripts/size-s3.sh at the prototype), +1,653 over 1.20.0's 334,078, leaving 26,765 B of decision
106's 362,496. Its largest new frame is mat_eig's, 560 B on the S3 (the polynomial's text, 240 B, and five rationals);
no frame over 1 KiB. The cost is small because solve does the work: the prototype adds the name, a characteristic
polynomial by Faddeev-LeVerrier in casim's own rationals (two n×n products a step, n steps, the coefficient c_k as
-trace÷k), the polynomial written as text, and the call to do_solve. Arena: every prototype row above needs 4,360 B
(`--min-arena`), solve's own floor for these polynomials, under the calculator's 8,800; so at 2,048 B every
EIGENVALUES line is NO_ROOM (abacus #23451: in the notes, not a choice).

A build would add the refusals of §6, CAS 019's mark (§7) and the checks (§11); I'd expect under 2.5 KB in all, to be
measured at the build.

## 3. What the answers can be, by size

- **1×1:** the entry.
- **2×2:** a quadratic: two rationals, a repeated one, (a±SQRT(k))÷b, or a complex pair (NO REAL ROOTS without
  `--complex`, the pair with it). solve answers every 2×2: in the measurements of §4 every 2×2 is SOLVED or NO REAL
  ROOTS, and SOLVED under `--complex`.
- **3×3:** a cubic. solve answers it when it has a rational root, leaving a quadratic (rational, a±SQRT(k) forms, or a
  complex pair), as `X^3-X^2-3×X+3` is `SOLVED: X=-SQRT(3); X=1; X=SQRT(3)`. A cubic with no rational root is
  `PARTIAL, DEGREE 3 LEFT`: Casimir doesn't solve a cubic by formula (1.20.0's Not yet).
- **4×4:** a quartic. solve answers it when rational roots leave at most a quadratic, or when it is a biquadratic
  (a×X^4+b×X^2+c, CAS 051), as the 4×4 rows of §1 are. Otherwise `PARTIAL, DEGREE 4 LEFT`, or `PARTIAL, DEGREE 3
  LEFT: X=r` with the rational root found.

What the rest gives: PARTIAL, solve's line, with each root found printed after it
(`PARTIAL, DEGREE 3 LEFT: X=1` for (X-1)×(X^3-2×X-5)). No new status. `--decimal` doesn't add numeric roots to it:
solve under →DEC prints the same PARTIAL line.

## 4. How often, measured

work/055-freq.py: each n×n integer matrix's characteristic polynomial worked exactly in Python's fractions, then
1.20.0's own `casim solve` on it at 16,384 B, real and `--complex`. Seed 1 and 7, 200 or 300 a class.

| matrices | n | real: SOLVED (incl. with CPLX) | real: NO REAL ROOTS | real: PARTIAL | `--complex`: SOLVED |
|---|---|---|---|---|---|
| random, entries -5..5 (300) | 2 | 214 | 86 | 0 | 300 |
| | 3 | 63 (25 with CPLX) | 0 | 237 | 63 |
| | 4 | 2 (2 with CPLX) | 0 | 298 | 2 |
| random, entries -2..2 (200) | 2 | 158 | 42 | 0 | 200 |
| | 3 | 90 (34 with CPLX) | 0 | 110 | 90 |
| | 4 | 27 (12 with CPLX) | 3 | 170 | 29 |
| triangular, entries -5..5 (200) | 2, 3, 4 | 200 each | 0 | 0 | 200 each |
| symmetric, entries -5..5 (200) | 2 | 200 | 0 | 0 | 200 |
| | 3 | 29 | 0 | 171 | 29 |
| | 4 | 4 | 0 | 196 | 4 |
| P×D×P^-1, D integers -4..4, P unimodular (200) | 2, 3, 4 | 200 each | 0 | 0 | 200 each |

So: every 2×2 answers; a 3×3 or 4×4 answers when it was built to (triangular, or from chosen eigenvalues, which is how a
textbook's exercises are made), and mostly doesn't when it is drawn at random, even a symmetric one, whose eigenvalues
are all real but are usually the roots of an irreducible cubic. Between the two, random -2..2 3×3s answer 45% of the
time. No line in these runs was TOO_LONG or NO_ROOM, including P×D×P^-1's entries up to 11,850.

**The tension, for the ask (§9 item 3):** EIGENVALUES on a 3×3 drawn at random is PARTIAL four times in five. The way
past it is a cubic by formula, a unit of its own: Cardano's form needs complex cube roots when all three roots are real
(the symmetric case), so the real form there is the trigonometric one, 2×SQRT(-p÷3)×COS(ACOS(...)÷3-2×π×k÷3), exact
but long, and its cost isn't measured. I'd keep it out of CAS 055.

## 5. Representation: a printed list, not a value

Eigenvalues need a+b×SQRT(k), nested roots (SQRT(5+SQRT(26))) and complex pairs, none of which CAS 054's value (entries
times one SQRT(rad)) holds. They don't need to be a value, because nothing in the matrix call takes a list of them
(§6). So the answer is solve's printed line, and the matrix call's value model is unchanged: no a+b×SQRT(k) entry, no
new value type, and no cost for one. The other way, a+b×SQRT(k) as a value, is phase 5's question for eigenvectors (CAS
054 §6 named it), and its cost isn't measured.

## 6. Composition and refusals

EIGENVALUES is the text's one operation, as solve's equation is the whole text:

- **Inside anything, or anything around it, is refused:** `EIGENVALUES(A)+1`, `EIGENVALUES(A)×2`,
  `DET(EIGENVALUES(A))`. I'd give `NOT_DIFFERENTIABLE EIGENVALUES`, the matrix call's refusal of an operation where it
  can't be (as `^` is `NOT_DIFFERENTIABLE ^`). The prototype says `SYNTAX 0` there; that is what the build changes.
- **Its argument is any matrix expression:** `EIGENVALUES(INVERSE(A))`, `EIGENVALUES(A×B)`, `EIGENVALUES(A+2×I)` with I
  typed, all evaluated by the matrix call as today, then the polynomial.
- **Not square, or a number:** SIZE_MISMATCH, as DET is. 1×1 is allowed (`EIGENVALUES([[2]])` is `SOLVED: X=2`).
- **A value with a root** (A×NORM(..)): its eigenvalues are SQRT(k) times A's, and the polynomial's odd coefficients
  carry SQRT(k), which solve's text can't take. Refused. The prototype says UNLIKE_RADICALS, which names a sum; I'd
  give NOT_NUMERIC (an entry isn't a rational here). abacus's ruling.
- **A coefficient past the 2^62 rule** (a 4×4 of large entries): TOO_LONG, as the matrix call's other values are, and
  casim_run's rerun under →DEC as for every TOO_LONG (what that rerun prints is to be measured at the build).
- **What solve refuses, EIGENVALUES refuses the same:** `EIGENVALUES([[3037000499,0],[0,1]])` is NO_ROOM, as
  `casim solve "X^2-3037000500×X+3037000499" X` is, at 16,384 and at 65,536 B: solve's stated limit, a polynomial
  whose coefficients, cleared to a primitive integer polynomial, pass 10^7 (casim.h, casim_solve). That is solve's,
  not this unit's, and goes under Not yet with solve's name on it.

## 7. Typed decimals and →DEC

solve's rule, which is the line it prints: `EIGENVALUES([[1.5,0],[0,2]])` is `SOLVED: X=3÷2; X=2`, as
`casim solve "X^2-3.5×X+3" X` is. CAS 019's mark doesn't reach solve's roots today, for a typed polynomial either. The
other way: write a marked matrix's polynomial with decimal coefficients and mark the roots, which would be a change to
solve's printing, outside this unit. Under `--decimal` the line is solve's under `--decimal`, the same line (§3).

## 8. Order, repeats, complex

All solve's, unchanged: real roots ascending (`X=-2; X=-1; X=3; X=4`), a repeated one once with `(MULT k)`, complex
ones counted (`SOLVED, 2 CPLX`) or `NO REAL ROOTS` without `--complex`, and printed with it, as solve prints them today.
The variable is solve's X. These are item 2 of §9.

## 9. The ask (Michael's, by abacus's #23430), with my recommendation each

1. **The name:** `EIGENVALUES(A)`, read only in the matrix call, as DET( and the others are. Other way: a shorter
   EIGEN(A), less to type, which says less.
2. **The printed form:** solve's line for det(X·I-A), unchanged: `SOLVED: X=1; X=3`, real roots ascending, a repeated
   one with `(MULT 2)`, the same screen solve already has. Other way: the values alone, `1; 3`, which reads as a list of
   eigenvalues rather than a solve, at the cost of a second display form for the same roots.
3. **What a 3×3 or 4×4 gives when its polynomial doesn't factor** (four in five random 3×3s, §4; none of a
   textbook's built ones). Three ways, abacus's (c) added at #23451:
   - (a) solve's `PARTIAL, DEGREE 3 LEFT` with any roots found, as solve gives for the same polynomial;
   - (b) a cubic by formula first (§4's tension), a unit of its own, cost not measured;
   - (c) (a) plus the characteristic polynomial as an equation the calculator's numeric SOLVE can take:
     `EIGENVALUES([[1,2,3],[4,5,6],[7,8,10]])` is `PARTIAL, DEGREE 3 LEFT; X^3-16×X^2-12×X+3=0`, and with a root found
     `PARTIAL, DEGREE 3 LEFT: X=1; X^4-17×X^3+4×X^2+15×X-3=0`. Where the line with it would pass 191 B the polynomial
     is left off, as solve's note is (CAS 005), so (c) never makes a line TOO_LONG.
   **(c) measured** (work/055-proto-c.diff, work/055-linelen.py): S3 text 335,872 B, +141 over (a)'s prototype and
   +1,794 over 1.20.0, 26,624 B left. Over §4's random and symmetric classes, drawn again with each size seeded on its
   own (so the counts differ by a few from §4's), every PARTIAL line fits with its polynomial: random -5..5, 242 3×3s
   (longest 47 B, median 45) and 298 4×4s (61, 54); random -2..2, 106 (45, 40) and 170 (59, 51); symmetric -5..5, 169
   (47, 45) and 198 (60, 55). None was left off. I recommend (c): exact where Casimir can be, and a way on where it
   can't, for 141 B.
4. **Complex eigenvalues:** as solve, under `--complex` only; without it the count (`SOLVED, 2 CPLX`) or `NO REAL
   ROOTS`. Other way: always print them, which changes nothing else in the matrix call but makes EIGENVALUES read the
   complex setting differently from solve.

Facts, not choices: the prototype costs 1,653 B and leaves 26,765 B under decision 106's line; every 2×2 answers;
eigenvectors are a later unit.

## 10. Out of this unit

Eigenvectors (a later unit; they need a+b×SQRT(k) entries or a basis of a null space); a cubic by formula; letters in
the matrix; any change to solve's printing or its marks.

## 11. The checks a build adds

- **scripts/eigen-check.py** in `make check`: random and built matrices (the classes of §4, 1×1 to 4×4) through
  `casim matrix`, each printed root parsed and worked to 50 digits with Python's decimal (its own square roots;
  complex roots as pairs), A's characteristic polynomial worked exactly in fractions and evaluated there, near 0 to 40
  digits; the multiplicities plus PARTIAL's degree left (plus `n CPLX`) must equal n; for a built matrix the printed
  roots must be D's, by value. Controls: a root moved by 1, a multiplicity dropped, a root printed for PARTIAL's left
  part, each must be caught. And each line must equal `casim solve` on the polynomial written independently, byte for
  byte.
- **Example rows** (work/055-examples.txt), each worked again by hand or in fractions; mutants for the polynomial (a
  sign, c_k's ÷k, the trace), the text (a dropped term, a coefficient's sign), the refusals, and the size check.
- Frames: mat_eig's recorded with `--record`; no existing frame moves (the prototype only adds a name, a branch in
  do_matrix and mat_ev_, and two functions).

## 12. Ruled by abacus (#23451)

1. EIGENVALUES is the whole text only; anything around it is `NOT_DIFFERENTIABLE EIGENVALUES`, as `^` is.
2. A value with a root is NOT_NUMERIC, as a typed SQRT(2) entry already is (CAS 054).
3. Typed decimals by solve's rule, unmarked; a mark on solve's roots would be a change to solve, outside this unit.
4. All four of §9 go to Michael in one ask, as A227 and A233 did, item 3 with (c), and the frequencies stated plainly.

## 13. The ask

Posted on T99 as a note (seq 211, the four with examples) and the ask A236 (seq 213), read by abacus and promoted (seq
214, 215); the text is in the ticket. My recommendations: §9's 1, 2 and 4 as written, and 3 (c). Decided seq 217:
"All four as recommended".

## 14. The build

Off 329a204, on abacus's src GO (#23519), to §11 with A236 and §12.

- **The code:** mat_charpoly (Faddeev-LeVerrier in rationals; M and A·M in the arena, 32 rationals) and mat_eig (the
  polynomial as text through i64_text, solve's line, (c)). do_matrix sends a text whose top is EIGENVALUES( to mat_eig;
  mat_ev_ refuses it anywhere else, NOT_DIFFERENTIABLE EIGENVALUES (§12). A value with a root is NOT_NUMERIC; not
  square, SIZE_MISMATCH, as DET( is. run_ clears the complex bit for model 33's matrix call, as solve_flags does for
  its solve.
- **The angle, and the frames:** mat_eig needs the call's whole angle (CX and →DEC) for solve. As an argument it moved
  do_matrix's host frame (208 to 224 B); as a new field at ctx's end it sat in the tail padding on the host and grew ctx
  on the S3, moving nine S3 frames. It shares storage with subst's count instead (an anonymous union; the matrix call
  never runs subst). Host: none moved, two new recorded (mat_charpoly 192 B, mat_eig 464 B). S3: mat_charpoly 128 B,
  mat_eig 400 B, and one accepted frame moved, **lm_sum 80 to 96 B**, for abacus's ruling: gcc inlines one more call of
  `small` into it once the two functions are reachable. Bisected by applying this build's nine hunks to 329a204 one at
  a time: lm_sum is 80 B through the eighth and 96 B with the ninth, the do_matrix branch that makes the two functions
  live; lm_sum's code calls `num` directly in place of one `small` call. The device's worst stack is unchanged (below).
- **scripts/eigen-check.py** (make check, and scripts/matrix-asan.sh): 1,532 seeded matrices (the classes of §4, 1×1
  to 4×4), each in four settings (35 real, 35 complex, STU complex, 33 with the complex bit), at 16,384, 8,800 and
  2,048 B: 0 wrong. Each line, less (c)'s part, equals `solve` on the polynomial worked by cofactor expansion in
  fractions and written by the script; each printed root, parsed and worked to 60 digits (§11 said 50), is a root of
  that polynomial to 40 digits, k-fold for (MULT k); each root once, real ones strictly ascending; built matrices give
  D's values; (c)'s polynomial equals the script's, present exactly where the line fits. 1,509 controls caught (a root
  moved by 1, a multiplicity dropped, a root added to PARTIAL, (c)'s coefficient changed). OK SOLVED 4,176, SOLVED
  with CPLX 222, PARTIAL 3 left 836, 4 left 676, NO REAL ROOTS 218; (c) on 1,512 lines. Every line at 8,800 B is the
  line at 16,384; at 2,048 B every line is NO_ROOM. 60 lines with (c) print whole at their length + 1 as cap and as
  solve's line alone at their length. The ten refusals, and EIGENVALUES( as SYNTAX in simplify and derive.
- **Arena:** solve's for the same polynomial: 4,360 B for every real line measured; under the complex bit up to
  5,896 B (X^4+9, `[[0,0,0,-9],[1,0,0,0],[0,1,0,0],[0,0,1,0]]`), which is `casim solve`'s own figure for X^4+9.
- **TOO_LONG** (§6): a value on the way past 2^62. `EIGENVALUES([[2147483647,1],[1,2147483647]])` is TOO_LONG while its
  polynomial's coefficients would fit; casim_run's →DEC rerun prints TOO_LONG too (measured through golden_check).
- **(c)'s 191 bytes:** not reached in any run; the longest (c) line seen is 87 B. Counting the widest coefficients
  and roots solve's 10^7 limit lets through, a degree-4 line stays under it (counted, not measured), so the cap is the
  half that works, and eig055-c-cap is its mutant.
- **Examples:** work/055-examples.txt, 42 rows; docs/language.md's section (the matrix heading, an Eigenvalues bullet,
  the statuses). doc-examples.py: 4,049 checks, 0 failed.
- **ASan** (scripts/matrix-asan.sh): clean; matrix values, matrix solve, vector check and eigen check each 0 wrong.
- **make check** green; **make test** green, 21 tests, 122,657 checks (the largest process 317 MB).
- **Mutants:** 19 new (eig055-*: the polynomial's sign, ÷k, trace, shift and product; the text's dropped term, sign,
  denominator and ±1; not square, rooted, around, overflow; the complex bit, the angle, model 33; (c) off, past the cap,
  on a SOLVED line), 19 caught, 18 by example rows and eig055-c-cap by eigen-check's cap rows. The first eig055-product
  (A's entries read transposed) survived: the recurrence then runs on A^T throughout, and det(X·I-A^T) is A's
  polynomial, so it is no fault; it is now A·M^T, caught. Run in five shards beside the device bench; their summed
  peak wasn't captured (the sampler matched its own command line and never stopped).
- **S3 text** 335,557 B, +1,479 over 1.20.0's 334,078 (the prototype (c) was +1,794), 26,939 B under decision 106's
  362,496.
- **Device bench (an ESP32-S3, instruction cache 32 KB, CONFIG_ESP32S3_INSTRUCTION_CACHE_SIZE=0x8000 read back; DEVICE
  PASS, 2026-12-13 23:49:46Z to 2026-12-14 00:07:46Z):** 1,607 cases, each the host's answer, 8 of them CAS 055's
  (scripts/measure.py): the deepest stack EIGENVALUES( over TRANSPOSE( nested 42 deep, 5,024 B; the slowest the 4×4
  biquadratic under the bit, 13.8 ms (median); the most arena 4,552 B, the two complex rows. The worst stack is
  unchanged, 11,360 B masked. A ninth row, EIGENVALUES(A)+1, was skipped by the bench, as T0035's NOT_DIFFERENTIABLE is,
  and is out of the list.
