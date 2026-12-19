# CAS 060: plain solve's polynomials with no real root

The reviewer's frame: abacus #25965; rulings #25967 (the texts, roots found beside a rootless rest) and #25969 (steps,
the complex bit, the plan). Hidden set h060 frozen before this build ran (#25970: 574 rows, sha256 db5aa8ac…c65632).

## 1. The unit

A solve line that 1.24.0 printed PARTIAL, where the solver already holds a polynomial with integer coefficients and that
polynomial has no real root (counted exactly by CAS 059's count, ip_nreal), now answers. No new reduction: the count
runs only where the polynomial was already held. Three places hold one (the scope read, #25966):

- put_solution (plain solve's printer): what factoring left, after the rational and quadratic factors are taken out.
  X^4+X+1=0 reaches it from do_solve, X^3+1÷X=-1 through eq_plain (cleared by X; X = 0 is divided out first).
- eq_tower with no square root (was = 0): LN(A)=LN(B) and LOG(A)=LOG(B) read as A = B, a tower with no surd.
- eq_kern with an exponential kernel (KN_EXPO): EXP(4×X)+EXP(X)+1=0 is P(t) = t^4+t+1 for t = e^X; b^X alike.

What each prints is the text that path already prints for the same state at a lower degree (ruling Q1):

- put_solution: NO REAL ROOTS where no root was found (as X^2+1=0 and X^4+X^2+1=0 print); SOLVED, n CPLX: X=... where
  roots were found (ruling Q2), n by put_left_out's rule: every non-real root counted with its multiplicity, so the
  rootless rest adds its whole degree. (X-1)×(X^4+X+1)^2=0 is SOLVED, 8 CPLX: X=1, as (X-1)×(X^2+1)^2=0 is 4 CPLX.
- eq_tower and eq_kern: NO SOLUTION, as LN(X^2+1)-LN(X)=0 and EXP(2×X)+EXP(X)+1=0 print. The two texts differ by
  path, and making them one would change CAS 028's or CAS 057's lines: a known difference, Michael's if it is to change.

Unchanged: under the complex bit on every path (ruling Q4: the bit admits complex candidates, so NO SOLUTION there would
be false); for a relation (put_ineq); where the count can't finish (room, the depth guard, a wide integer past its
room); where the polynomial has a real root, even when every root is outside the line's domain; and on the eq_* paths
where a root was found beside a rootless rest. Steps (ruling Q3): the ANSWER page follows solve, so
`steps solve X^4+X+1=0` ends ANSWER: NO REAL ROOTS after its LEFT page; no page shows the count.

Every command that reaches put_solution's count (each call of do_solve in the source, each observed on a logging build;
this section was added at the reviewer's acceptance, #26007, which found the second and third):

- solve, and steps solve's ANSWER page.
- EIGENVALUES and EIGENVECTORS (CAS 055 and 056): a matrix's characteristic polynomial is solved by do_solve, so a 4×4
  with no real eigenvalue goes from PARTIAL, DEGREE 4 LEFT; <its polynomial>=0 to NO REAL ROOTS, the text a 2×2 with
  no real eigenvalue already prints. A 3×3 or 2×2 can't move (odd degree has a real root; degree 2 isn't counted).
- integrate and steps integrate, through CAS 013's rule 8 (ir_hole): where partfrac cancelled a factor A from the top
  and bottom, integrate refuses (NOT_INTEGRABLE) if a real root of A is a hole. It asks solve whether A=0 has real
  roots and refuses unless solve says NO REAL ROOTS. A rootless A of degree 4 or more now gets that answer, so the
  integrand ((X^4+X+1)×X)÷((X^4+X+1)×(X^2+1)), which equals X÷(X^2+1) at every real X, integrates to LN(X^2+1)÷2
  where 1.24.0 refused it. defint doesn't reach rule 8 and is unchanged.

No other command calls do_solve.

## 2. Each step to the polynomial keeps every real solution

The count says NO SOLUTION (or NO REAL ROOTS, or no further real root) soundly only if every real solution of the line
is a real root of what is counted. work/059-status.md §2 has canon, L−R, products, the tower and the kernel. For the
three places:

- put_solution: f is L−R cleared of its divisors (eq_clear: times the denominators, divided by a whole number), with
  zero's root and the rational and quadratic factors taken out, each of their roots printed. Every real solution is a
  printed root or a root of f. In eq_plain, f is also divided by its gcd with each divisor the line needs nonzero;
  that removes only roots where the line has no value.
- eq_tower, was = 0: LN(A) = LN(B) holds only where A = B (LN is one-to-one on the reals where both have a value), and
  the tower's steps (tw_read and the rest) multiply by polynomials and divide by whole numbers, so A = B's solutions are
  roots of the norm, here the polynomial itself.
- eq_kern, KN_EXPO: t = b^X with b > 0 is real and positive for every real X; X solves the line only if t(X) solves
  P(t) = 0. The shift by t^(−kmin) multiplies by a power of t where kmin ≤ 0, which keeps every root; where kmin > 0
  (an exponential's powers start at its first) it divides by t^kmin, which can remove only t = 0, and b^X never is 0.
  The count is over all real t, so a P(t) with real roots only at t ≤ 0 stays PARTIAL (Not-yet).

## 3. The count

CAS 059's ip_nreal, unchanged: Sturm's chain in CAS 052's wide integers, each member divided by its content; −1 where
it can't finish, with the status, the starved mark and the arena put back. Run only for an even degree of 4 or more (an
odd degree has a real root; degree 2 is solved exactly already).

## 4. What moves

Against 1.24.0's binary (8799abb), the solve line through both at 8,800 B, at 16,384 B with the 192 B cap, at 65,536 B,
and at 65,536 B with the complex bit (c60/cmp60.py):

| Set | 8,800 B | 16,384 B, cap 192 | 65,536 B | the bit |
|---|---|---|---|---|
| seeded ln and log (200) | 41 | 62 | 62 | 0 |
| seeded exp and b^X (200) | 122 | 141 | 141 | 0 |
| seeded rational (100) | 23 | 27 | 27 | 0 |
| seeded plain (100) | 19 | 19 | 19 | 0 |
| 059's census: the corpus's PARTIAL solve rows (213) | 21 | 21 | 21 | 0 |
| 059's census: the docs' solve rows (92) | 5 | 5 | 5 | 0 |
| 059's census: seeded polynomials (600) | 86 | 86 | 86 | 0 |
| 059's root and ABS lines (2,700) | 0 | 0 | 0 | 0 |
| all 4,205 | 317 | 361 | 361 | 0 |

The seeded lines for this unit: 100 a class, seed cas060 (ln, log, exp, b^X, rational, plain). Every moved row, with
the path that moved it: work/060-moved.txt (1,039 rows: 461 put_solution, 407 eq_kern KN_EXPO, 171 eq_tower was = 0).

Every moved line goes from PARTIAL to one of the three forms above; nothing else moves; under the complex bit nothing
moves. Each moved line was judged apart from casim: eq-check's judge (its own parser and evaluator at 110 digits, roots
found on a grid by sign change, domain edge and touching minimum, every printed root checked) passes all 361 distinct
moved lines (and it reports each planted wrong answer as missed, with the root it found); and each line's polynomial,
read from its text (L−R; A−B for LN(A)=LN(B); P(t) for the exponentials; the cleared numerator with its poles divided
out for a rational line) has 0 real roots by scripts/nreal-cases.py's Sturm over fractions and its Descartes with
bisection, and for SOLVED, n CPLX the distinct real roots are the printed ones and n is the degree less the printed
multiplicities.

By path at 65,536 B: 155 put_solution, 142 eq_kern KN_EXPO, 64 eq_tower was = 0. Every line class that reaches eq_tower
with was = 0, in the seeded sets, the golden corpus, the docs and eq-check's 400: LN and LOG lines only (the seeded ln
and log classes, docs' LN(X^4+1)-LN(X)=0 and LOG(X^4+1)=LOG(X), eq-check's logs class with 13 visits and none rootless);
no root, ABS, rational or plain line reaches it.

The other commands (cmd60.py, seeds cas060m and cas060i, at 65,536 B and 8,800 B, the same at both):

| Set | each command | moved |
|---|---|---|
| 4×4 random, entries -4..4 (300) | EIGENVALUES, EIGENVECTORS | 55 each |
| 4×4 companions of quartics with no real root (100) | EIGENVALUES, EIGENVECTORS | 97 each |
| 4×4 companions of quartics with real roots (100) | EIGENVALUES, EIGENVECTORS | 0 |
| 3×3 and 2×2 random (50 each) | EIGENVALUES, EIGENVECTORS | 0 |
| ((A)×(N))÷((A)×(D)), A of degree 4 or 6 with no real root (200) | integrate, steps integrate | 192 each |
| the same, A with real roots (100) | integrate, steps integrate | 0 |

Each moved matrix line goes from PARTIAL to NO REAL ROOTS, and its characteristic polynomial (Faddeev-LeVerrier over
fractions, apart from casim) has 0 real roots by Sturm and by Descartes. Each moved integrate line goes from
NOT_INTEGRABLE to an answer; A has 0 real roots both ways, and the answer's derivative equals N÷D at 7 points (central
differences in a float evaluator of the judge's own; eq-check's evaluator has no ATAN, and its verdicts on the 134 lines
with ATAN were the instrument's, not casim's). The judges' controls: a halved answer fails on its derivative, an A with
a real root is refused. The 3 rootless companions and 8 rootless integrands that don't move were already answered by
1.24.0 (the quartic splits into rational quadratics) or still refuse for a real hole (A×(X+2) over A×(X+2) at -2).
These rows are in work/060-moved.txt.

The golden corpus: 22 lines (21 inputs), each PARTIAL, DEGREE n LEFT to NO REAL ROOTS, and the same 22 under →DEC;
re-recorded, listed in tests/golden/moved/cas-060.txt with the sha256 of 1.24.0's files, which putting every before
back restores byte for byte.

The count costs no arena: `--min-arena` (to 65,536 B) gives every one of the 361 moved lines the least arena 1.24.0
gave it, and the 3,829 unmoved lines with a figure the same (15 have none in either build). ip_nreal runs after the
solver's own work is given back, inside the room that work needed; even degree 12 with coefficients near 10^7 (the
corpus's 8648640×X^12+X^11+X+8648640) is answered at 4,360 B, as 1.24.0 printed it PARTIAL there. The 44 lines that
move at 65,536 B but not at 8,800 B are NO_ROOM at 8,800 B in both builds.

## 5. Not yet

- A relation: X^4+X+1>0 stays PARTIAL, DEGREE 4 LEFT (put_ineq; its answer forms are another question).
- The complex bit: unchanged (rule 6). 1.24.0 already prints NO SOLUTION under the bit for LN(X^2+1)-LN(X)=0,
  EXP(2×X)+EXP(X)+1=0 and 059's SQRT(X)=X^2+1; what the bit means on those lines is the reviewer's to take up apart.
- A P(t) whose real roots are all t ≤ 0: EXP(4×X)-5×EXP(3×X)+4×EXP(2×X)+6×EXP(X)+1=0 (t^4-5t^3+4t^2+6t+1: two real
  roots, none positive) has no solution and stays PARTIAL.
- A root found beside a rootless rest on the eq_* paths: (EXP(X)-2)×(EXP(4×X)+EXP(X)+1)=0 stays PARTIAL, DEGREE 4
  LEFT: X=LN(2).
- A kernel t = LN(X) (real only for X > 0): LN(X)^4+LN(X)+1=0 stays PARTIAL.
- A polynomial with a real root that solves nothing (a root outside the domain): stays as printed.
- A steps page that shows the count (a teaching page): a card for Michael.
- NO REAL ROOTS (put_solution) and NO SOLUTION (the eq_* paths) for the same state: a known difference.

## 6. The checks

- make test at this tree: green, 21 programs and 122,663 checks (6 more than 1.24.0's: CAS 060's rows in
  tests/solve_test.c); make check's standalone programs 7 and 9,955 checks; the golden corpus 10,822, none failed, after
  the re-record; the doc examples 2,197 commands (35 more: work/060-examples.txt); eq-check 400 in 10 classes, 395
  judged right and 5 refused, 220 of 220 planted lines caught, as before.
- Rows changed in earlier units' files, each because this unit answers the line: work/059-examples.txt's five lines that
  aren't root lines (Part 2), now NO SOLUTION or NO REAL ROOTS; work/028-examples.txt's widest-status row, whose
  X^10+X+1 has no real root, now (X^2+1)×(X^10+X-1) for the same 31 cells (X^10+X-1 has two real roots); and
  tests/solve_test.c's same two widest-status rows, and the edge 9999991×X^12-9999973×X^11+9999991×X-9999973 (now
  SOLVED, 10 CPLX: its rest, (X^11+1)÷(X+1), has no real root). Six rows added there: NO REAL ROOTS twice, SOLVED, 8
  and 10 CPLX, the complex bit's PARTIAL, and a degree 8 with two real roots at 5,120 B, where the solve fits and the
  count doesn't, so the line stays PARTIAL (added at the acceptance, #26007; it catches nr060-put-zero, §8).
- The golden corpus moved 22 lines and →DEC's 22, re-recorded with tests/golden/moved/cas-060.txt (registered in the
  seven scripts that put every unit's moves back and check the older files byte for byte).
- Two of CAS 059's mutants quoted lines this unit changed and were re-anchored, each making the same kind of change:
  nr059-tower-any counts every tower (the complex bit's too), nr059-kern-any every kernel class.

## 7. Cost

- S3 (scripts/size-s3.sh, the firmware's -O2): text 367,471 B, 45 more than 99a94c9's 367,426 (29 more than 1.24.0's
  367,442), 25,745 B under decision 107's 393,216 B. Every one of the 653 S3 frames is as at 1.24.0's tree; put_solution
  96 B, eq_tower 384, eq_kern 352, ip_nreal 112.
- The host's frame table: 654 frames as recorded (no frame moved).
- The P4 compile (scripts/p4-compile.sh, riscv gcc 14.2 at -Os -Werror): clean, the planted control refused.

## 8. Mutants

Eleven in scripts/mutants.py: nine new, and CAS 059's two re-anchored (§6). The screen at f5c55bc (two shards, 31 min)
caught 10 of 11; nr060-put-zero survived. The reviewer's acceptance (#26007) caught all 11 on its sets and found the
row that reaches it: at 5,120 B the solve of 4×X^8-X^7-4×X^6-X^5+8×X^3+9×X^2+7×X-7=0 fits and the count runs out of
room, so the mutant prints NO REAL ROOTS for a polynomial with two real roots. tests/solve_test.c now has that row, and
nr060-put-zero run again on this tree is caught by it (build/solve_test). With the mutant applied by hand the row fails
("NO REAL ROOTS") and passes without it.

- nr060-put-gone: put_solution's count never runs.
- nr060-put-cx: put_solution counts under the complex bit too.
- nr060-put-rel: put_solution counts for a relation too.
- nr060-put-cplx: the rest's degree doesn't join the CPLX count.
- nr060-put-zero: a count that couldn't finish (−1) read as 0.
- nr060-put-deg: only degree 6 and up counted.
- nr060-tower-was: the tower counts only with a square root again (CAS 059's condition).
- nr060-kern-cx: an exponential kernel counts under the complex bit too.
- nr060-kern-expo: an exponential kernel doesn't count.
- nr059-tower-any (re-anchored): every tower counts, the complex bit's too.
- nr059-kern-any (re-anchored): every kernel class counts (a kernel t = LN(X) too).

~~nr060-put-zero may survive: no line in the sets makes the count fail where the line itself runs (§4, the least arena),
so a row that reaches it may not exist; if it survives, that is the reason to examine.~~ Wrong, and struck: the least
arena can't see a count that fails on a line that stays PARTIAL either way, which is exactly the row the reviewer found.
