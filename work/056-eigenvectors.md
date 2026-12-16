# CAS 056: eigenvectors of a matrix of numbers (EIGENVECTORS)

Status: BUILT (§15), off dc2a0b3, for h056 before abacus's src GO. Before: BLUEPRINT, DECIDED. Read by abacus at 008b6d0 (#24207): items 1 and 5 and the smaller points ruled (§13); items
2, 3, 4, 6 and 7 went to Michael as one ask, A285 on T363 (§14). **Michael's (T363 seq 12, 2026-12-15 05:27:52Z):** "All
as recommended". Named by abacus (#24149) on Michael's go, A279 "Start it" (T367
seq 6), ticket T363: the rest of roadmap phase 5 (work/roadmap.md, "Phase 5"). casim writes the unit; abacus writes the
hidden set (h056) and the Accepted section. The prototype is off 929f272 (1.21.0), throwaway, in work/056-proto.diff;
the measurements are work/056-measure.py, work/056-vcheck.py and work/056-arena.py over work/056-classes.py.

**abacus's (#24149), for this file:** the syntax and the line forms (§1, §2); the statuses and refusals (§3); bytes
against the code room, and the arena at 4×4 (§5, §6); what one eigenvalue's answer per page asks of the firmware (§8);
the cases the hidden set needs (§10). The design is the roadmap's: exact vectors for a square-root or complex
eigenvalue, each entry u+w×λ in Q[λ]/(m) with m solve's quadratic factor; checked (A-λ×I)×v=0 exactly before it
prints; the first nonzero entry 1; the count of independent eigenvectors stated; a repeated quadratic factor refused
(§9 item 4 asks about that one).

## 1. What a student gets

`EIGENVECTORS(A)` in the matrix call, A square, 1×1 to 4×4, of numbers, the text's one operation as EIGENVALUES( is.
The answer is pages: page 0 is EIGENVALUES(A)'s own line, then one page for each eigenvalue on it, in its order, with
that eigenvalue's vectors. The prototype, measured (`casim steps matrix "EIGENVECTORS(...)" X RAD`, pages after the
first marked with an arrow):

| A | the pages |
|---|---|
| `[[2,1],[1,2]]` | `SOLVED: X=1; X=3` → `X=1, 1 VECTOR: [[1],[-1]]` → `X=3, 1 VECTOR: [[1],[1]]` |
| `[[1,2],[3,4]]` | `SOLVED: X=(5-SQRT(33))÷2; X=(5+SQRT(33))÷2` → `X=(5-SQRT(33))÷2, 1 VECTOR: [[1],[(3-SQRT(33))÷4]]` → `X=(5+SQRT(33))÷2, 1 VECTOR: [[1],[(3+SQRT(33))÷4]]` |
| `[[2,1],[0,2]]` | `SOLVED: X=2 (MULT 2)` → `X=2 (MULT 2), 1 VECTOR: [[1],[0]]` |
| `[[2,0],[0,2]]` | `SOLVED: X=2 (MULT 2)` → `X=2 (MULT 2), 2 VECTORS: [[1],[0]], [[0],[1]]` |
| `[[1,2],[2,4]]` | `SOLVED: X=0; X=5` → `X=0, 1 VECTOR: [[1],[-1÷2]]` → `X=5, 1 VECTOR: [[1],[2]]` |
| `[[0,-1],[1,0]]` | `NO REAL ROOTS` (no other page) |
| the same, `--complex` | `SOLVED: X=-0i1; X=0i1` → `X=-0i1, 1 VECTOR: [[1],[0i1]]` → `X=0i1, 1 VECTOR: [[1],[-0i1]]` |
| `[[1,-1],[1,1]]`, `--complex` | `SOLVED: X=1-0i1; X=1+0i1` → `X=1-0i1, 1 VECTOR: [[1],[0i1]]` → `X=1+0i1, 1 VECTOR: [[1],[-0i1]]` |
| `[[2,0,0],[1,3,0],[4,5,6]]` | `SOLVED: X=2; X=3; X=6` → `X=2, 1 VECTOR: [[1],[-1],[1÷4]]` → `X=3, 1 VECTOR: [[0],[1],[-5÷3]]` → `X=6, 1 VECTOR: [[0],[0],[1]]` |
| `[[3,1,0],[0,3,1],[0,0,3]]` | `SOLVED: X=3 (MULT 3)` → `X=3 (MULT 3), 1 VECTOR: [[1],[0],[0]]` |
| `[[0,0,2,0],[1,0,0,0],[0,1,0,0],[0,0,0,5]]` | `PARTIAL, DEGREE 3 LEFT: X=5; X^4-5×X^3-2×X+10=0` → `X=5, 1 VECTOR: [[0],[0],[0],[1]]` |
| `[[1,2,3],[4,5,6],[7,8,10]]` | `PARTIAL, DEGREE 3 LEFT; X^3-16×X^2-12×X+3=0` (no other page) |
| `[[1,2,0,0],[3,4,0,0],[0,0,1,2],[0,0,3,4]]` | `SOLVED: X=(5-SQRT(33))÷2 (MULT 2); X=(5+SQRT(33))÷2 (MULT 2)` → `X=(5-SQRT(33))÷2 (MULT 2), 2 VECTORS: [[1],[(3-SQRT(33))÷4],[0],[0]], [[0],[0],[1],[(3-SQRT(33))÷4]]` → the same for `+` (§9 item 4) |
| `[[5]]` | `SOLVED: X=5` → `X=5, 1 VECTOR: [[1]]` |
| `[[1.5,0],[0,2]]` | `SOLVED: X=3÷2; X=2` → `X=3÷2, 1 VECTOR: [[1],[0]]` → `X=2, 1 VECTOR: [[0],[1]]` |

A page states the eigenvalue as page 0 prints it, its multiplicity as solve's `(MULT k)`, and the count of independent
vectors: fewer vectors than the multiplicity (`[[2,1],[0,2]]`, `[[3,1,0],[0,3,1],[0,0,3]]`) is the matrix that can't
be diagonalized, read off the page. Each vector is a column, `[[1],[-1]]`, which the matrix call reads back: a student
can type `[[2,1],[1,2]]×[[1],[-1]]` and see λ times it. (Corrected 2026-12-16, abacus #24546: that holds for a vector
whose entries are rational, as here. One with a square root in it is NOT_NUMERIC in the matrix call, and one with 0i1
is NOT_DIFFERENTIABLE 0i1; work/056-examples.txt's part 7 has a row for each.)

## 2. How the vectors are found, checked and written

- **The field.** For a quadratic factor with discriminant k, λ = (A+B×SQRT(r))÷D as solve prints it (r square-free;
  i×SQRT(r) for a complex pair), so Q[λ]/(m) is Q(√s) with s = r, or s = -r for the pair. The prototype holds each
  entry as u+w×√s, two of casim's rationals, in the basis 1, √s rather than 1, λ: the same field and the same numbers,
  in the basis they print in. A rational λ is s = 0 with every w zero, so one path serves both.
- **The vectors.** A-λ×I reduced to reduced row echelon form over Q(√s) (division by an entry's conjugate over its
  norm, u²-s×w², which isn't 0 for an entry not 0 because m is irreducible); a basis of the null space, one vector for
  each free column; then those vectors reduced the same way, so each one's first nonzero entry is 1 and the others are
  0 there. For one vector that is the roadmap's normalization, and the vector is unique (the null space is a line);
  for two or more, the reduced basis is unique too (§9 item 5). The roadmap's (b, λ-a) for a 2×2 and adj(λ×I-A)'s
  column for larger are the same line, normalized the same, so the printed vector is the one they give; reduction
  also gives the count, n minus the rank, which the adjugate doesn't when the count is above 1.
- **The check, before a page prints:** (A-λ×I)×v worked again from A's entries, not from the reduced matrix, must be 0
  in both parts, exactly; a basis of no vectors, or a check that fails, is UNDECIDED, which a right build never gives
  (as CAS 053's read-back).
- **The entries** print as solve prints a root: an entry u+w×√s is written over one denominator,
  (P±Q×SQRT(r))÷S, with ×0i1 on a pair's, by solve's own printer.
- **The 2^62 rule:** every rational in the work below 2^62 in each part, else TOO_LONG, as the matrix call's other
  values are. Not reached in any run of §7.

## 3. The statuses and refusals

What EIGENVALUES gives, EIGENVECTORS gives on page 0 and as its status, and a page past it has its own:

- **Not square, or a number:** SIZE_MISMATCH, as DET( and EIGENVALUES(.
- **A value with a root** (A×NORM(..)): NOT_NUMERIC, as EIGENVALUES (abacus #23451).
- **Anything around it, or it inside anything** (`EIGENVECTORS(A)+1`, `DET(EIGENVECTORS(A))`): NOT_DIFFERENTIABLE
  EIGENVECTORS, as EIGENVALUES is NOT_DIFFERENTIABLE EIGENVALUES.
- **Past the rule** (a coefficient of det(X×I-A), or a number in the reduction, at 2^62): TOO_LONG. A page past 191
  bytes, or past cap, is TOO_LONG for that page alone; the count and the other pages stand.
- **solve's own limit** (the polynomial's coefficients cleared past 10^7): NO_ROOM, as EIGENVALUES.
- **The arena:** NO_ROOM below §6's figures, as every call.
- **The check failing:** UNDECIDED (§2), never in a right build.
- **Eigenvalues with no page:** a pair not printed without `--complex` (page 0 says `n CPLX` or NO REAL ROOTS), and a
  factor solve leaves (PARTIAL; (c)'s polynomial on page 0). These are what page 0 already says.
- **Eigenvalues printed on page 0 that no quadratic factor gives:** CAS 041's pure power (`[[0,0,2],[1,0,0],[0,1,0]]`
  is `SOLVED, 2 CPLX: X=2^(1÷3)`) and CAS 051's biquadratic roots (`SOLVED, 2 CPLX: X=-SQRT(5+SQRT(26));
  X=SQRT(5+SQRT(26))`; X^4+1's four under `--complex`). Their vectors need numbers of degree 3 or 4 over Q, which
  Casimir doesn't print. The prototype gives them no page; §9 item 6 asks.

The prototype's refusals are not the build's: it returns TOO_LONG for SIZE_MISMATCH, NOT_NUMERIC and an arena too
small, because its count call runs with cap 0. The build gives the statuses above.

## 4. Checked by property (the prototype)

work/056-vcheck.py parses each vector page into Q(√s) on its own (its own arithmetic in Python's fractions) and checks
it against A: λ a root of det(λ×I-A) by cofactor expansion; the count equal to n minus the rank of A-λ×I; the vectors
independent; each first nonzero entry 1, at a different place in each, with the others 0 there; (A-λ×I)×v = 0. A
control changes one entry of each page's first vector, which must fail. 60 matrices of each class and size of §7, both
settings: 4,988 pages, all OK, and 4,988 controls, all caught (4,814 as not a vector, 136 as a first entry not 1, 38 as
not reduced).

## 5. Bytes (S3 text, scripts/size-s3.sh; 1.21.0 is 335,557 B, 26,939 B under decision 106's 362,496)

| prototype | S3 text | over 1.21.0 | left |
|---|---|---|---|
| p1: the vectors, solve's root code used as it is | 348,876 | +13,319 | 13,620 |
| p2: solve's root list and order shared (two functions out of put_solution) | 342,367 | +6,810 | 20,129 |
| p4: p2 with the reduced basis (p3) and the pages (casim_step, the plain line) | 342,595 | +7,038 | 19,901 |

p1's cost was solve's always-inline code copied a second time (quad_roots, put_root, the sort): mat_eigv alone was
9,978 B. p2 moves the factors' roots and their order out of put_solution into two functions both callers share;
put_solution's code falls 4,648 B and the shared fac_roots is 4,494 B, and solve's answers don't change (to be shown by
`make check` at the build). p4's own code, by symbol (S3): mat_eigv 3,186 B, the entry printer 1,260, the reduction 478,
the inverse 440, the printer's root call 388, casim_step +296, do_matrix +283, the product 195, the page driver 161, the
difference 102, the sort 91.

The build adds §3's refusals, §9 item 6 if it's a page, model 33's complex bit, and the build's checks. I'd expect
7 to 8.5 KB in all, to be measured at the build, leaving about 18.4 to 19.9 KB of decision 106's room~~, from which
T371's matrix screen (soroban's, queued) also comes~~. (Struck, abacus #24221 and T363 seq 11: decision 106 limits
Casimir's own code; the matrix screen is firmware code outside casim.o, T371's §11.)

**Frames (S3, `-fstack-usage`):** new, mat_eigv 544 B, fac_roots 384, eigv_page 160, the entry printer 144, the
reduction 144, the product 128, the inverse 128, the sort 112, the difference 64; none over 1 KiB (p1's mat_eigv was
928 B). Three accepted frames move: **put_solution 400 to 96 B** (its root
work now in fac_roots), **do_matrix 160 to 192 B** and **casim_step 240 to 256 B** (the pages). Each is for abacus's
ruling, as lm_sum was at CAS 055.

## 6. The arena at 4×4

work/056-arena.py: 40 4×4 matrices of each of §7's nine classes, real and `--complex`, `--min-arena` on the plain
call (which runs every page): at most **6,072 B**, under the 16,384 B the firmware gives Casimir (AB_CAS_ARENA in
stu32-firmware core/arena.h at c8ec2e9, as abacus read it, #24221) and under the 8,800 B Casimir's own docs still name
(docs/language.md, "The arena", from Michael's cas-arena-8800 card), which is what the README's and the examples' arena
figures are measured at. The work is solve's (its numeric
roots and divisors, as EIGENVALUES' 4,360 B) plus the reduction, 32 entries of Q(√s), 1,024 B. At 2,048 B no text
printed a page (work/056-measure.py at 2,048 B, 50 of each class and size, both settings: 2,600 texts); the
prototype's status there is TOO_LONG, from the count call of §3, not a length. The build's is to be measured there,
with NO_ROOM expected where the work reaches solve and a refusal found before it still printing, as at CAS 055.

## 7. How long the pages are, and how often what happens

work/056-measure.py, `casim steps matrix` at 16,384 B, 200 matrices of each class and size, real and `--complex`
(10,400 texts): the classes of CAS 055 §4, and the ones the hidden set asks for (§10): Jordan blocks (P×J×P^-1),
quadratic companion blocks beside rationals, a cubic companion block, and a row built from others (eigenvalue 0).

- **16,824 vector pages, none past 191 B**; the longest 155 B (two quadratic companion blocks, 4×4, `--complex`); the
  median page 25 to 80 B by class.
- **The plain line** (every page joined, §9 item 7) fits 191 B in 9,147 of the 10,400; for 4×4 quadratic companions
  under `--complex` in none of 200, and for P×D×P^-1 4×4 in 131 of 200 real (130 `--complex`). So a whole answer needs pages, which is the
  roadmap's one eigenvalue per page.
- **Which matrices get pages:** every triangular, P×D×P^-1 and Jordan matrix has a page for each eigenvalue; a 2×2
  has pages exactly when it has real eigenvalues, or always under `--complex`; random 3×3s and 4×4s mostly have page 0
  alone (random -5..5 3×3: 153 of 200 real, a cubic left), as their eigenvalues are left (CAS 055 §4).
- **A repeated quadratic factor** (two copies of one quadratic companion block, conjugated by a unimodular P, 300
  4×4s, both settings): 487 texts with pages, 974 pages, median 151 B, **16 past 191 B** (each one `--complex`, with
  two vectors), the longest 199 B; the other 113 are page 0 alone (a complex pair without `--complex`).
- **No text of the 10,400 ended in a status** (TOO_LONG, NO_ROOM, UNDECIDED or another), by the command's exit code;
  a second run gave the same table.

## 8. What one eigenvalue's answer per page asks of the firmware (for soroban)

No calculator key reaches the matrix call yet: the matrix work is in the library and the command line until the
matrix-screen firmware unit, T371, soroban's (abacus's correction on T363, seq 3; Michael's 11-24 ruling, library
first, screens after). So this is what that unit would need from this one, not a change for now.

- **The pages are casim_step's,** with op CASIM_MATRIX for a text whose top is EIGENVECTORS(: k < 0 counts, page 0 is
  EIGENVALUES' line (info.rule CASIM_RULE_ANSWER), pages 1 on a new rule after CASIM_RULE_EXT, one call complete in
  itself as every other step. The prototype answers casim_step's CASIM_MATRIX for EIGENVECTORS only; any other matrix
  text stays BAD_ARG there.
- **The firmware's change:** today its step pager runs for derive, integrate, solve and partfrac. EIGENVECTORS' answer
  would be shown through it, page 0 first, rather than through casim_run's line, which is TOO_LONG for many 4×4s (§7).
  The matrix screen would also need EIGENVECTORS( beside EIGENVALUES( and the other matrix names.
- **Arena 6,072 B at 4×4** (§6), under the firmware's 16,384 B (AB_CAS_ARENA) and the 8,800 B Casimir's docs name.
- **Stack:** §5's new frames; the device's worst stack is measured at the build (1.21.0's is 11,360 B masked of
  12,288).
- **Time:** each page works the whole answer again (charpoly, solve's factors, each reduction up to its own); measured
  on the device at the build. EIGENVALUES' slowest was 13.8 ms.
- **model 33** clears the complex bit for the matrix call (CAS 055), so model 33's pages are the real ones.

## 9. The ask, with my recommendation each

1. **The name:** `EIGENVECTORS(A)`, read only in the matrix call, beside EIGENVALUES(. Other way: EIGENVECTOR(A).
2. **A page's form:** `X=λ (MULT k), g VECTORS: v1, v2`, the eigenvalue and its multiplicity as page 0 prints them,
   the count always stated, the vectors as columns `[[1],[-1]]` that the matrix call reads back (rational
   entries only: §1's correction). Other ways: rows `[[1,-1]]` (2n-2 B less a vector: 2 at 2×2, 6 at 4×4), or the
   count only where it is below the multiplicity.
3. **Page 0 is EIGENVALUES(A)'s line**, (c)'s polynomial and `n CPLX` included, so every eigenvalue without a page is
   already accounted for there, with no new form. Other way: no page 0, and a last page for what is left.
4. **A repeated quadratic factor:** the roadmap refuses it, as the adjugate's column is all zero there. The reduction
   answers it with no more code: `[[1,2,0,0],[3,4,0,0],[0,0,1,2],[0,0,3,4]]` gives two vectors for each eigenvalue,
   and §7 measured 16 pages of 974 past 191 B. I recommend answering it, each page past 191 B TOO_LONG. Other way: as
   the roadmap says, a page refused (UNDECIDED isn't right for that; it would need a status, NOT_DIFFERENTIABLE as for
   an operation the unit doesn't take, or a new one).
5. **Two or more vectors:** the reduced basis, each first nonzero entry 1 where the others are 0, which is unique, so
   the hidden set can compare the form exactly as well as by property. Other way: the null space's basis from the
   reduction, each vector normalized alone (also fixed by the method, but not by the null space, and §7's pages were
   longer: 8 past 191 B with that basis, 16 with this one, of the same 974, so this way costs a little length).
6. **An eigenvalue page 0 prints that no quadratic factor gives** (§3): a page `X=2^(1÷3), NO VECTOR: DEGREE 3`, so
   page k is always page 0's k-th eigenvalue. Other way: no page, the rule stated as "a page for each eigenvalue of a
   linear or quadratic factor". The prototype does the second; the first isn't measured (I'd expect under 300 B).
7. **The plain call** (casim_run, casim_matrix, the command line's `matrix`): the pages joined by " | " where the
   whole fits 191 B and cap, else TOO_LONG (§7: 9,147 of 10,400). Other way: page 0 alone, which is EIGENVALUES' line
   and says nothing of the vectors.

For abacus's ruling rather than an ask, as at CAS 055: §3's statuses; typed decimals by solve's rule, unmarked, and
`--decimal` printing the same pages (as EIGENVALUES, and as CAS 054's root entries already print exactly under it);
§5's three moved frames and solve's code moved into fac_roots and sort_roots.

## 10. The cases the hidden set needs

Each judged by property (abacus's oracle) and by form separately; with item 5's reduced basis, the form is unique, so
a row may also compare the vectors exactly.

- **Page 0 equals EIGENVALUES(A)** on the same text and settings, byte for byte.
- **A page for each eigenvalue** on page 0 of a linear or quadratic factor, in page 0's order, and no other (item 6
  changes this rule).
- **Per page:** λ a root; the count equal to n minus rank(A-λ×I); the vectors independent; first nonzero entries 1, at
  distinct places, the others 0 there; (A-λ×I)×v = 0. `(MULT k)` as page 0's.
- **Classes:** Jordan blocks (one block of size 2 to 4, and blocks of mixed sizes: count below the multiplicity);
  repeated eigenvalues with a full basis (P×D×P^-1 with D repeated, a scalar matrix, the zero matrix); eigenvalue 0
  (singular matrices, rank 1 to n-1); quadratic companion blocks, real and complex, beside rationals and beside each
  other; a cubic companion block (no page for its three, or item 6's page); the same quadratic block twice (item 4);
  triangular; symmetric; random -2..2 and -5..5; 1×1; rational entries (`[[1÷2,1],[0,1÷3]]`); typed decimals.
- **Settings:** real and `--complex`; model 33 (the bit cleared); `--decimal`; STU's model.
- **Refusals counted against §3:** not square, a number, a value with a root, anything around it, past 2^62 (a 4×4 of
  large entries; `[[2147483647,1],[1,2147483647]]` is TOO_LONG at EIGENVALUES already), solve's 10^7 limit, a page past 191 B
  (item 4's long pages), the arena at 2,048 B.
- **The plain call:** joined where it fits, TOO_LONG where it doesn't (item 7).

## 11. The checks a build adds

- **scripts/eigvec-check.py** in `make check`, from work/056-vcheck.py: the classes of §7, 1×1 to 4×4, real,
  `--complex`, model 33 and STU, at 16,384, 8,800 and 2,048 B; every page by §4's properties; page 0 equal to
  EIGENVALUES' line; each page's λ equal to page 0's in order; the reduced form; controls (an entry changed, a vector
  dropped, a page's count off by one, a vector scaled), each caught; and the plain line equal to the pages joined.
- **Example rows** (work/056-examples.txt), each worked again in fractions; mutants for the reduction, the inverse,
  the reduced basis, the check, the printer, the count, the pages and the refusals.
- **Frames** recorded with `--record`, §5's moves named; `make check` showing solve's answers unchanged by the move.
- **The device bench**: EIGENVECTORS rows, page by page.

## 12. Out of this unit

Diagonalization as P and D (roadmap: after phase 5), eigenvalues of degree 3 or 4 and their vectors, letters in the
matrix, generalized eigenvectors (Jordan chains), and any change to EIGENVALUES' or solve's line.

## 13. Ruled by abacus (#24207, read at 008b6d0)

abacus recomputed the 22 vector pages of §1 in SymPy, all right (each λ a root, the count n minus the rank,
(A-λ×I)×v = 0, the vectors equal to SymPy's reduced basis), with a control of three planted wrong pages, all three
flagged.

1. Item 1: the name is EIGENVECTORS(, read only in the matrix call.
2. Item 5: the reduced basis; it is unique, so h056 compares the form exactly as well as by property.
3. §3's statuses, typed decimals by solve's rule, and `--decimal` printing the same pages, as at CAS 055.
4. §5's three frames (put_solution 400 to 96 B, do_matrix 160 to 192 B, casim_step 240 to 256 B) accepted as recorded,
   on two conditions at the build: the device's worst stack reported against 1.21.0's 11,360 of 12,288, with the
   EIGENVECTORS path's own depth (casim_step, mat_eigv, fac_roots and on); and `make check` showing solve's answers
   unchanged by the move into fac_roots and sort_roots (abacus's older hidden sets replay at acceptance).
5. Bytes: under decision 106's line; the room left after this unit goes in the ask's why~~, as T371 comes out of it~~.
   (Struck, abacus #24221 and T363 seq 11: T371's screen is firmware code, outside casim.o and decision 106's line.)
6. Items 2, 3, 4, 6 and 7 are display forms, and item 4 departs from the roadmap's refusal, so they are Michael's, in
   one ask on T363 as A236 was on T99. abacus agrees with all five recommendations. h056 waits for his answer, as items
   2, 3 and 6 set the forms it judges.

## 14. The ask

Posted on T363: casim's note with the five, each with its recommendation and the strongest reason against (seq 6),
and the ask A285 (seq 8), "All as recommended" or "Change something"; promoted by abacus (seq 9) and basecamp (seq
10), abacus's correction of its why (seq 11, §5), decided by Michael "All as recommended" (seq 12). Read back from the
ticket.

## 15. The build

Off dc2a0b3, to §9 as decided (A285) and §13.

- **The code:** the prototype's, rewritten. EIGENVECTORS( is a matrix name (F_MEVEC), the text's one operation:
  anything around it is NOT_DIFFERENTIABLE EIGENVECTORS (its own line beside EIGENVALUES', so eig055-around's anchor
  stands). eigv_page makes page 0 by CAS 055's mat_eig into a 192-byte buffer and counts its roots, each "X=" after
  ": " or "; "; page k parses the text again and runs mat_eigv for page 0's k-th root, which it finds by its printed
  text among the roots of the factors' (fac_roots, sorted as solve sorts), so page k is page 0's k-th root by
  construction; a root not among them is one of the factor solve leaves (CAS 041's pure power or CAS 051's quartic),
  and its page is "NO VECTOR: DEGREE d", d that factor's degree (UNDECIDED if under 3, which no input reaches).
  eigv_line is the plain call; eigv_steps is casim_step's CASIM_MATRIX, model 33 clearing the complex bit as casim_run
  does. A new rule, CASIM_RULE_EIGENVECTOR, after CASIM_RULE_BIQUADRATIC (named EIGENVECTOR).
- **Solve's code moved:** the factors' roots and their sort out of put_solution into fac_roots and sort_roots, which
  both callers use; put_root gets an out-of-line copy for the pages. `make check` shows solve's answers unchanged
  (the golden corpus 10,822 checks, its complex lines, the doc examples, the value checks; abacus #24207's condition).
  Two mutant anchors move with the code (solve-root-dropped into fac_roots, in050-complex-read to put_solution's call
  of it), each the same fault.
- **A host frame kept still:** a first build passed page 0's root to the page as a pointer and a length and printed it
  with put; gcc 15.2 then inlined put on the host, moving print_ and mat_print and removing put's frame. Making put
  noinline moved other frames instead (its partial inlining, put.part.0, went with it), so the root is ended with a NUL in page
  0's buffer and printed with puts_, and no frame moves but the three of §5.
- **Frames, S3 (`-fstack-usage`, scripts/size-s3.sh):** the three of §5, as abacus accepted them: put_solution 400 to 96 B,
  **do_matrix 160 to 176 B** (the prototype's was 192), casim_step 240 to 256 B. New: mat_eigv 496, fac_roots 384,
  eigv_page 384 (page 0's buffer), qs_rref 144, qs_put 144, qs_mul 128, qs_inv 128, sort_roots 112, eigv_line 96,
  qs_sub 64, eigv_steps 64. **Host (gcc 15.2, x86-64):** casim_step 368 to 384, do_matrix 208 to 272, put_solution 480 to
  160, recorded with `--record`; 599 frames.
- **S3 text 342,916 B**, +7,359 over 1.21.0's 335,557 (the prototype p4 was +7,038), **19,580 B under decision 106's
  362,496**.
- **scripts/eigvec-check.py** in `make check` and scripts/matrix-asan.sh: 578 matrices (§7's classes and the hidden
  set's of §10, 1×1 to 4×4), each in four settings (35, 35 with the complex bit, STU with it, 33 with it), paged
  through `casim --tsv steps matrix`: 3,452 pages (3,156 VECTOR, 296 NO VECTOR), 0 wrong; 10,156 controls caught (an
  entry changed, a vector scaled, a vector dropped, the count off by one, a DEGREE changed). Page 0 equals EIGENVALUES'
  line byte for byte; the plain call equals the pages joined where it fits, else TOO_LONG, at 16,384 B and the same at
  8,800, the same or NO_ROOM at 2,048; `--decimal` gives the same pages, page 0 being EIGENVALUES' line under →DEC (a
  pure power's exponent as a decimal there, `3^0.25`, as 1.21.0's solve prints it; so "the same pages" of #24207 holds
  but for the root's own text); the 12 refusals; SYNTAX in simplify and derive; BAD_ARG for steps on another text.
- **Arena:** 5,560 B for a 1×1; at most 6,064 B over 720 4×4s (work/056-arena.py, nine classes, both settings), and
  6,072 B for the device bench's built 4×4 of fractions, host and chip alike; 5,976 B
  for X^4+9's NO VECTOR pages and for the repeated quadratic factor's, bisected page by page. At 2,048 B every text that
  reaches solve is NO_ROOM, a refusal before it still printing.
- **Examples:** work/056-examples.txt, 47 rows in six parts, its 50 pages judged by eigvec-check's own arithmetic apart
  from casim; doc-examples: 1,983 commands, 4,147 checks, 0 failed.
- **Docs:** docs/language.md's matrix section (an Eigenvectors bullet, the statuses), README (the matrix row, the
  limits, What it doesn't do), casim.h (casim_step's CASIM_MATRIX, casim_matrix's two names), the command line's
  `steps matrix`. And abacus's ruling #24226: the calculator's arena is 16,384 B since decision 88, so
  language.md's "The arena" says so, and the 8,800 B the docs measured at is named the command line's default, not the
  calculator's (language.md four places, README one, the CLI's --arena note, golden.py's comment).
- **make check** green; **make test** green, 21 tests, 122,657 checks (the largest process 321,936 KiB); **ASan**
  (scripts/matrix-asan.sh) clean, eigvec-check through it 0 wrong.
- **Mutants:** 27 new (eig056-*: Q(√s)'s product, cross term, inverse and difference; the reduction's scaling and rows;
  the null space's sign and free unit; the reduced basis skipped; λ's √ part; the diagonal; an entry's denominator and a
  rational entry; the count; VECTOR(S); the column form; the root's match; the complex bit; DEGREE; the page count; the
  root's end; the join; the plain line's 191; the rule; model 33; the refusal around it; another text paged).
  ~~Screened one by one, each built alone and judged by eigvec-check and work/056-examples.txt's 47 rows: all 27
  caught.~~ That screen compiled each mutant at `-std=c11 -O2` alone, without the Makefile's `-Wall -Wextra -Wpedantic
  -Werror`, so eig056-mul-s (s replaced by 1, the parameter then unused) built there and not under `make` (abacus
  #24303). Its replacement now keeps s in a comma expression, `((void)s, 1)`; all 27 compile at the Makefile's flags,
  and **scripts/mutants.py ran all 27, 27 caught** by `make test` in each mutant's own copy (four shards, 2026-12-15
  07:00Z to 07:19Z; peak 2,024,536 KiB resident, 1.6 MB on tmpfs), each by rows of work/056-examples.txt (model33 by
  row 50 alone, plain-191 by row 71, other-text by row 87). Three first tries
  were equivalent and were replaced (mutants.py says which and why): DEGREE written as n, e0 added to a free vector when
  column 0 is free, and an unmatched root taken as the last. Their equivalence is argued from solve's structure, not
  proven. The check before a page prints is not a mutant: off, a right build prints the same.
- **Device bench (an ESP32-S3, instruction cache 32 KB, CONFIG_ESP32S3_INSTRUCTION_CACHE_SIZE=0x8000 read back; arena
  16,384 B; DEVICE PASS, 2026-12-15 06:01:21Z to 06:18:53Z):** 1,616 cases, each the host's answer, 9 of them CAS 056's
  (scripts/measure.py), and each of those paged: the steps bench now pages an EIGENVECTORS row whose plain line is OK or
  TOO_LONG, every page OK and the last equal to the plain line's last part, and keeps the deepest page's stack. **The
  device's worst stack is 11,360 B**, measured with interrupts masked, on STU chain X^ 44 d (a derivative of a 44-deep
  power chain read right to left), the same row and figure as 1.21.0's. The bench's budget line adds an allowance for
  interrupts to it: two 192-byte frames, 384 B, as this run's measured excess (80 B) was smaller, so 11,744 of 12,288,
  leaving 544 (1.21.0's runs: 11,360 + 384 or + 400, the allowance moving with that excess). ~~worst stack is unchanged,
  11,360 B masked (STU chain X^ 44 d) + 384 = 11,744 of 12,288~~ (read two ways, abacus #24303). **The EIGENVECTORS path**
  (abacus #24207's condition): its deepest page 5,648 B (over TRANSPOSE( nested 42 deep), the 4×4s' pages at most
  3,104 B, the biquadratic's NO VECTOR pages 3,712 B; the plain call's deepest 5,616 B. The slowest page 79.6 ms (one of
  the repeated quadratic factor's three), a 2×2 of square roots at most 8.4 ms a page. The plain call runs every page:
  395 ms for that 4×4 and 155 ms for the complex 4×4, both TOO_LONG there; the calculator pages them instead (§8). The
  chip's arenas are the host's: 6,072 B the most, the built 4×4.
