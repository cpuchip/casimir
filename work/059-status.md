# CAS 059: a root line whose squared polynomial has no real root is NO SOLUTION

The unit (abacus #25624): where CAS 057's root lines end `PARTIAL, DEGREE n LEFT` and the polynomial left after the
square roots are squared away has no real root, the line is `NO SOLUTION`. `SQRT(X)=X^2+1` squares to
`X^4+2×X^2-X+1` (in t = √X, `t^4-t+1`), which has none, so no X satisfies the line. The count is exact, in integers.
Rulings on the two questions (#25626): ABS lines are in, on the same terms; a line whose factors are solved apart
stays PARTIAL. Nothing else is new: no text, no form, no status.

## 1. Where it acts

CAS 057 reaches a root line's polynomial in two places, and the count runs in both, on the polynomial eq_roots is
given, before eq_roots takes its room:

- **the tower** (eq_tower): the norm of the tower element E, the product of E's conjugates (each surd's sign
  flipped), cleared to a primitive integer polynomial. The count runs when the tower holds a surd (a square root, or
  ABS(u) read as √(u²)); a tower with none is a rational line, not a root line, and is left as it was.
- **the kernel** (eq_kern): P(t), the line as a polynomial in t, for the kernels u^(p÷q) (KN_ROOT) and ABS(u)
  (KN_ABS). EXP, ALOG, a base power, LN and LOG kernels are left as they were.

In each, the count runs only for an even degree of 4 or more (an odd degree always has a real root; a quadratic is
already read exactly). Where it gives 0, the degree that polynomial leaves (W->left) is marked free (W->free). The
line prints NO SOLUTION where every degree left is free, no root was found (W->n is 0), and the line is one
polynomial: W->split counts the factors solved apart, a product's (each factor holding the variable) one each and
A(X)×P(t) two, and the line must have fewer than 2. Every other line prints as 1.23.1 prints it.

`SQRT(X)=X^2+1` itself is answered by the kernel (t = √X): the tower's first pass leaves degree 4, so eq_tree tries
the kernel, which leaves `t^4-t+1`.

## 2. Each step to the polynomial keeps every solution

The count can only say NO SOLUTION soundly if every real solution of the line is a real root of the polynomial counted.
The steps, in order:

- canon and L−R (eq_run): the same value wherever the typed text has one; canon's rewrites (√(u²) as ABS(u), a
  cancelled factor that was also a divisor) only widen where it has one.
- a product (eq_tree): each factor holding the variable is solved; a line counted for NO SOLUTION has at most one.
  A factor's whole power f^k (k > 0) is solved as f: f^k = 0 only where f = 0.
- the tower (tw_read, tw_inv, tw_mul, tw_norm, tw_normal): sums, products and the reading of a divisor multiply by
  conjugates and by polynomials; tw_norm divides by a whole number (the coefficients' gcd). The norm is E times its
  conjugates: E = 0 at x, where each surd is real, makes the norm 0 at x.
- the kernel (eq_kern): t = u^g (or ABS(u)) put for the kernel; X solves the line only if t(X) solves P(t) = 0.
  The powers are shifted by the lowest, kmin, before P is read. kmin starts at 0 and is lowered to any power below
  it (only an exponential's starts at its first power), so for a root or ABS kernel it is never above 0: the shift
  multiplies by t^(−kmin), which keeps every root and may add t = 0, never drops one. A(X)×P(t) divides by A, solving
  A = 0 apart: that is a split, so it is left out.
- eq_clear: divides by a whole number.

## 3. The count

ip_nreal: Sturm's chain, f, f′, then each pseudo-remainder negated, in CAS 052's wide integers (sign and magnitude in
32-bit limbs, in the arena, each sized from its operands' bits, refusing past its room). Each member is divided by the
gcd of its coefficients, a positive factor, which keeps every sign. The count is the signs' changes at −∞ less those
at +∞: the number of distinct real roots. A pseudo-remainder multiplies by lc(b) each step; the sign that leaves on
the remainder is put back before it is negated.

The first build counted in int64 (each product checked). A model of it in Python, run on norms of the shapes a root
line makes, showed it fails often: a sextic from √(linear) = cubic past int64 in 85 of 308 rootless cases with
coefficients to 5, and a quartic once coefficients reach 20. The chain's stored members stay small (a quartic's under
37 bits with coefficients to 100); a step's product is what grows. So the count went to the wide integers, which take
any size the arena holds.

Where it can't finish (the arena, or a wide integer past its room), it returns −1 and puts back the status, the
starved mark and the arena as they were, so the line prints as it would without the count. A refusal inside it is
never a status of the line.

Its room: the most it held, over the seeded lines below at 16,384 B (4,488 counts, every one finishing): 432 B for a
quartic, 624 for a sextic, 816 for degree 8. It is given back before eq_roots takes its own, which is more, so no
line's least arena moves (§4).

## 4. What moves

Seeded root lines (8 classes, seeds 59, 3 and 4, 100 a class, 2,400 lines; and 300 ABS-only lines in 7 shapes), 1.23.1
(5214e42) against the build, at 8,800 B, 16,384 B with cap 192, 65,536 B, and with the complex bit at 16,384 B:

By setting (rows; the 2,700 hold 2,598 distinct texts):

| setting | lines | moved, root | moved, root and ABS | moved, ABS only | all moved |
|---|---|---|---|---|---|
| 8,800 B | 2,700 | 419 | 18 | 48 | 485 |
| 16,384 B, cap 192 | 2,700 | 525 | 35 | 48 | 608 |
| 65,536 B | 2,700 | 525 | 35 | 48 | 608 |
| 16,384 B, complex bit | 2,700 | 525 | 35 | 48 | 608 |

By class (distinct texts, 16,384 B with cap 192):

| class | texts | NO SOLUTION |
|---|---|---|
| √(linear) = quadratic (root=quad) | 246 | 88 |
| √(quadratic) = quadratic | 291 | 80 |
| two square roots | 300 | 123 |
| nested square roots | 297 | 74 |
| ABS beside a root | 298 | 33 |
| ABS only | 293 | 46 |
| a divisor | 299 | 34 |
| fractional powers | 274 | 65 |
| products (a zero-product split stays PARTIAL) | 300 | 21 |
| all | 2,598 | 564 |

The products' 21 are lines such as `(X-5)×SQRT(-X-1)=X^2+5`, a product on one side of one equation, not a product
equal to 0.

Every move is PARTIAL to NO SOLUTION; nothing else moves. Each new NO SOLUTION was judged by scripts/eq-check.py's
judge, which scans the typed text for a root: none found in any. At 8,800 B, every line that moves at 16,384 B either
moves too or is NO_ROOM there in both builds. The least arena (`--min-arena` to 65,536 B) is the same on all 2,700
lines, moved or not. The S3 bench's case table (1,636 cases, scripts/device_cases.py at 16,384 B) is byte-identical
to 1.23.1's.

In the golden corpus, the docs and every earlier unit's examples, nothing moves (make test).

## 5. What it leaves

- **A real root, even where every one is extraneous**: PARTIAL as before (abacus's rule). `SQRT(X+6)=3×X-X^2` has
  none of its own, but its norm has two real roots.
- **Factors solved apart** (#25626): `(SQRT(X)-X^2-1)×(X-2)=0` is `PARTIAL, DEGREE 4 LEFT: X=2`, and
  `(SQRT(X)-X^2-1)×(X+5)=0` stays PARTIAL with no root. Joining one factor's NO SOLUTION to another's roots, each with
  its own domain, is its own soundness question.
- **P(t) = t^k×Q(t), Q rootless** (abacus's item): for a root or ABS kernel kmin is never above 0 (§2), so no power
  of t is divided out; P has the real root t = 0 itself, so the count isn't 0 and the line is as at 1.23.1 (X=0 where
  it is a solution: `X^(5÷2)-X+X^(1÷2)=0` is `PARTIAL, DEGREE 4 LEFT: X=0`). The first build carried a kmin ≤ 0
  condition for this; its mutant survived, a logging build over 3,300 lines and 12 aimed texts never reached kmin > 0,
  and the reason is in the code: kmin starts at 0. The condition is gone.
- **A kernel P(t) with real roots, none at t ≥ 0** (t = √u or ABS(u)): NO SOLUTION too, and sound, but not this
  count.
- **Plain solve's quartics**: PARTIAL as before (#25626 takes it up after this unit). Corpus: 21 of 213 distinct
  PARTIAL solve rows have no real root; a seeded 600 (degree 4, 6 and 8, coefficients ±9): 86 of 583. Under the
  complex bit such a quartic has four complex roots, so its complex line couldn't be NO SOLUTION.

## 6. The checks

- tests/nrcheck_check.c (new; the seventh of make check's tests): ip_nreal against tests/nreal-cases.txt, 3,259
  integer polynomials within solve's bound (|a_i| ≤ 10^7, degree 2 to 12: norms of root lines with coefficients to
  1,000, random ones to 10^7, squares, near-tangent pairs, products of complex quadratics), each counted by scripts/nreal-cases.py two ways that
  share nothing with casim or each other (Sturm over fractions, Descartes' rule with bisection; it stops on any
  difference). At 65,536 B every case gives its count; in 64 bytes none starts; in 1,024 bytes 132 are cut short and
  the rest give their count; in every run the status, the starved mark and the arena are as they were.
  Planted: the first wide build's fault (a constant's gcd keeping its sign, which flipped the chain's last member)
  fails 2,268 of its 9,778 checks.
- scripts/eq-check.py: a tenth class, root quartics (9 shapes: √(linear) = quadratic or cubic, √(quadratic) =
  quadratic, nested, two roots, ABS = quartic, X^(1÷2), a product side), judged as the others are.
- work/059-examples.txt: 25 rows (12 NO SOLUTION, 13 as at 1.23.1, among them two log lines that leave a quartic in
  a quotient and keep it, which the tower's surd condition is what keeps), registered in scripts/doc-examples.py.
- Mutants: 12, each caught by make test at the final tree (scripts/mutants.py, 870 in all; the run took 9 min in 4
  shards). nrcheck catches the count's own: a sign left on the remainder, a constant's gcd with its sign, the chain
  ended a step early, the status or the arena not put back. The rows catch the conditions: the count on a tower with
  no surd (the two log rows in Part 2), on any kernel (the EXP row), a product's factors or A(X)×P(t) not counted as
  a split (the Part 2 product and the fractional-power line), free not reset, and in either place a count that
  didn't run or couldn't finish (−1) read as no real root.
  The first screen, of 13, had 3 survivors and 2 that didn't build: the tower and held-split mutants survived until
  the log rows and the A(X)×P(t) row at 16,384 B were added (each found by searching for a line the mutant moves);
  the kmin mutant survived because nothing reaches kmin > 0, and the condition went with it (§5); the two that kept
  the status or the arena left a variable unused, so each now drops the assignment and keeps the variable.

## 7. The build

- make test: green, 21 tests and 122,657 checks, and the 7 of make check with 9,955 (nrcheck 9,778); the golden
  test's 10,822 calls unchanged; doc examples 2,162 commands; eq-check 400 equations in 10 classes (395 judged right,
  5 refused, 220 of 220 planted lines caught); 575 s, peak RSS 317 MiB.
- Frames: on the host 654, as recorded (ip_nreal's 160 added to tests/frames, nothing else); on the S3 652 to 653,
  ip_nreal's 112 the only change. An earlier build moved eq_tree's S3 frame from 80 to 96 by keeping free in the
  pass loop's saved state; the pass now starts free at 0, which is all it can be there, since free counts a
  polynomial the line is (§1), and eq_tree is 80 again.
- S3 text: 367,442 B of 393,216 (+1,190 on 1.23.1's 366,252), 25,774 left.
- On the S3 (ESP32-S3 at 240 MHz, arena 16,384): DEVICE PASS. The 1,636 cases are the same as 1.23.1's, each the
  host's answer byte for byte; every case's arena and stack are as on 1.23.1's run; the stack budget is unchanged,
  11,744 of 12,288 (544 left). Time, over the 770 cases above 2 ms: median 1.003 of 1.23.1's. The degree-12 two-root
  line takes 15% longer, where the count runs twice on its degree-12 norm (4 real roots each time). Single cases
  outside solve moved from 0.75 to 1.24 of 1.23.1's, as single cases did from 1.23.0 to 1.23.1 (0.88 to 1.34).
