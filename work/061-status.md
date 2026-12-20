# CAS 061: an exponential's P(t) with no root above 0

The reviewer's frame: abacus #26185 (b); rulings #26253 (any degree from 3, t = 0 taken out first, a repeated root
counted once, the kernel's range left at (0, ∞), root and ABS kernels later) and #26260 (a typed product keeps CAS 059's
factor rule). Hidden set h061 frozen before this build ran (#26255: 374 rows, sha256 e0a3828a…); amended before any
build result was read, for the typed products (#26260: v2, sha256 1beadad0…445d804; 178 must move, 21 may, 175 stay).

## 1. The unit

An exponential line (t = e^X, b^X or ALOG(X)) whose polynomial P(t) has no root above 0 now answers NO SOLUTION. b^X is
positive for every real X, so only P's roots in (0, ∞) can give an X. 1.25.0 counted P's real roots (CAS 060) and
answered only when there were none at all, and only at an even degree of 4 or more. A P whose real roots are all below
0 stayed PARTIAL, and so did every odd degree, since an odd polynomial always has a real root.

One place changes: eq_kern, where the kernel's P(t) is already held. No new reduction, no new text. Off under the
complex bit (as 060), for a relation, and where the count can't finish; those lines print as at 1.25.0.

- A found negative root beside a rest with no root above 0 moves when the line is one polynomial in t:
  EXP(5×X)+EXP(4×X)+EXP(2×X)+2×EXP(X)+1=0 is (t+1)(t^4+t+1), and eq_roots finds t = -1, which kn_back drops (no X
  gives it). A typed product, (EXP(X)+1)×(EXP(4×X)+EXP(X)+1)=0, is solved factor by factor, and CAS 059's rule keeps a
  line of factors solved apart PARTIAL; it stays (#26260).
- A kernel whose t can't take all of (0, ∞), such as EXP(X^2) ≥ 1, is counted over (0, ∞) too. That only misses moves:
  a root in (0, 1) keeps the line PARTIAL.

## 2. Each step to P keeps every real solution

As work/060-status.md §2 for eq_kern: X solves the line only if t(X) = b^X solves P(t) = 0, and the shift by t^(−kmin)
removes at most t = 0, which b^X never is. Here the count is P's roots in (0, ∞), so NO SOLUTION is sound when that
count is 0: every root of P is 0 or below, and no real X gives one.

A cancelled lowest coefficient (EXP(X)×EXP(X)-EXP(2×X) is set to 0 by the coefficient step) leaves P(0) = 0 after the
shift. The count takes the factor t^m out first, since t = 0 isn't above 0 and Sturm's count over (a, b] needs P(a) ≠ 0.

## 3. The count

CAS 059's ip_nreal, the same chain in CAS 052's wide integers, with one more tally: each member's sign at 0 (its
constant term; a 0 skipped). By Sturm's theorem, P's distinct roots in (0, ∞) are the sign changes at 0 less those at
+∞. A repeated root counts once (the chain ends in the gcd, as for the real count), and once keeps the line PARTIAL.
The count fails (−1) exactly where the real count does, and the line is then as at 1.25.0. No new grab, so no arena
cost. ip_nreal takes a flag and returns the roots above 0 when it's set, so eq_kern takes no local's address.

Three changes to the count's own code keep every frame where it was (§7). The tallies are kept as two differences, the
changes at −∞ and at 0 each less those at +∞, which are the two counts. Each member's signs at ±∞ are compared with
those of a, the member before it, read again from a's leading coefficient instead of kept in two variables. And the
status put back at the end is CASIM_OK, which it was on the way in (the count now returns at once otherwise, before its
grab), instead of a saved copy. The real count is unchanged by all three: nrcheck's 3,259 cases still give it.

Before the build, a throwaway prototype of the tally in Python (the chain as ip_nreal builds it) agreed with two counts
made apart from it on 3,006 polynomials: scripts/nreal-cases.py's Sturm over fractions and its Descartes with
bisection, each on P(s^2), whose real roots are ±√t for each root t > 0 of P. Two planted breaks of the tally
disagreed on 1,390 and 2,188.

## 4. What moves

At 1.25.0 these printed PARTIAL, DEGREE n LEFT; now NO SOLUTION (work/061-examples.txt has these and the rows that
stay):

- the cubic EXP(3×X)+EXP(X)+1=0 (t^3+t+1, one real root near −0.68): PARTIAL, DEGREE 3 LEFT at 1.25.0;
- the quintic EXP(5×X)+EXP(3×X)+2×EXP(X)+3=0 (t^5+t^3+2t+3, one real root near −0.88): PARTIAL, DEGREE 5 LEFT;
- 060's Not-yet quartic EXP(4×X)-5×EXP(3×X)+4×EXP(2×X)+6×EXP(X)+1=0, two real roots, both below 0 (at 16,384 B):
  PARTIAL, DEGREE 4 LEFT;
- bases 2 and 3, ALOG, and negative exponents (kmin < 0): 2^(3×X)+2^X+1=0, ALOG(3×X)+ALOG(X)+1=0 and
  EXP(2×X)+EXP(-X)+1=0, each PARTIAL, DEGREE 3 LEFT;
- a found negative root in one polynomial (§1); and a P(0) = 0 from cancelled terms where what's left has degree 3 or
  more: EXP(X)×EXP(X)-EXP(2×X)+EXP(6×X)+EXP(4×X)+EXP(3×X)=0 is t(t^3+t+1), PARTIAL, DEGREE 3 LEFT at 16,384 B.

Two of work/061-examples.txt's Part 1 rows were NO SOLUTION at 1.25.0 already, so they show the answer, not a move
(abacus's acceptance, #26320): EXP(3×X)+3×EXP(2×X)+3×EXP(X)+1=0, which is (t+1)^3, and the cancelled-terms row, whose
rest t^2+t+1 is quadratic and was solved exactly. The same holds for tests/solve_test.c's cancelled-terms row
(t^2 (t^2+t+1)), which is there for the count's t^m step, not for a move.

The census (§6) moved 244 lines at 65,536 B, from PARTIAL, DEGREE 3 LEFT (75), 4 (58), 5 (61) and 6 (50). Every move
is to exactly NO SOLUTION.

## 5. Not yet

- The root and ABS kernels (t = SQRT(...) ≥ 0, t = ABS(...) ≥ 0): the same gap, over [0, ∞), or (0, ∞) where the
  root's power is negative. Their own unit, with its own hidden set, since a wrong NO SOLUTION would hide at t = 0
  (#26253). CAS 059's Not-yet X^2+X×SQRT(X)+2×SQRT(X)+1=0 is one.
- A typed product whose factors are solved apart: CAS 059's factor rule, its own question (#26260).
- A positive root found or not: (EXP(X)-2)×(EXP(4×X)+EXP(X)+1)=0 stays PARTIAL, DEGREE 4 LEFT: X=LN(2).
- A kernel's narrower range (EXP(X^2) ≥ 1): counted over (0, ∞) (§1).
- The complex bit: unchanged; A331's family of complex EXP answers is its own unit.
- A relation: EXP(3×X)+EXP(X)+1>0 prints NOT_POLYNOMIAL, as at 1.25.0.

## 6. The checks

- make test at this tree: green, 21 programs and 122,672 checks (9 more than 1.25.0's: CAS 061's rows in
  tests/solve_test.c, five that move and four that stay: a positive irrational root, a typed product, LN(X)^3+LN(X)+1=0
  and the complex bit); make check's standalone programs 7 and 24,551 checks (14,596 more: the pos cases below); the
  golden corpus 10,822, none moved; the doc examples 2,216 commands (19 more: work/061-examples.txt); eq-check 400 in 10
  classes, 395 judged right and 5 refused, 220 of 220 planted lines caught, as before.
- The count of roots above 0 is held to tests/npos-cases.txt, 4,865 polynomials made by scripts/npos-cases.py with two
  counts that share nothing with casim (Sturm over fractions and Descartes with bisection, from scripts/nreal-cases.py,
  each on p(s^2)); CAS 059's cases in the same shapes, a fifth times t or t^2, and others with real roots all below 0
  beside one positive, a double at 1, one near 0 (1/997), one at 0 and a double at 0. Counts: 0 above 0 in 2,515, 1
  in 1,508, 2 in 715, 3 in 75, 4 in 51, 5 in 1. 1,166 have a root at 0. tests/nrcheck_check.c runs each at 65,536 B
  (its count, none failing), at 1,024 B (its count or −1; 186 cut short) and in 64 bytes (−1), and checks that the
  status, the starved mark and the arena are put back each time.
- One row changed in an earlier unit's file because this unit answers it: work/060-examples.txt's Part 4 quartic with
  real roots all below 0, now NO SOLUTION, and that part's header.
- Six of CAS 059's and 060's mutants quoted lines this unit changed and were re-anchored, each making the same kind of
  change (§8); seven more quoted ip_nreal's calls and changed only in the new argument.

- The census (a script outside the tree; seed cas061): 950 lines built from a known P(t), at 8,800 B, 16,384 B with
  the 192 B cap, 16,384 B and 65,536 B, and with the complex bit at 65,536 B, through 1.25.0's code and this tree.
  Classes: P with real roots all below 0, some with a negative rational root found (200); P with real roots all below
  0 and no rational root (200); no real root (50); a root above 0, irrational, near 0 (1/997), repeated or found
  (150); each typed in e^X, 2^X, 3^X, ALOG(X) or with negative exponents; the same P in X, LN(X) and SQRT(X) (100
  each); typed products (50). A move had to be exactly NO SOLUTION, in a class whose P has no root above 0 by the two
  counts apart from casim, and never with the bit. 745 moves, all judged right: 244 at each of 16,384 B with and
  without the cap and 65,536 B, 13 at 8,800 B, where the other 387 lines of the two negative classes print as at
  1.25.0 (350 NO_ROOM, 37 already NO SOLUTION). None with the bit; none in the classes that must stay.

## 7. Cost

- S3 (the firmware's -O2, size-s3.sh's flags, in espressif/idf:v5.4.2): text 367,673 B, 202 more than 1.25.0's
  367,471, 25,543 B under decision 107's 393,216 B. Every one of the 653 S3 frames is as at 1.25.0 (ip_nreal 112,
  eq_kern 352). A build that kept the host's frames, with the differences and the status change but neither of the
  others, moved two on the S3 (a size-s3.sh run): ip_nreal to 128 and eq_kern to 368. Passing ip_nreal a flag instead
  of an address put eq_kern back, and reading the previous member's signs from a put ip_nreal back. The numbers are
  from one container compiling 1.25.0's source beside this code (comments aside), each frame file checked newer than
  the run.
- The host's frame table: 654 frames as recorded (no frame moved). A first build that made ip_nreal a wrapper moved its
  frame from 160 to 8, and one with an out-parameter from 160 to 176; the table refused both.

## 8. Mutants

Fourteen in scripts/mutants.py touch this unit: eight new, and six of CAS 059's and 060's re-anchored onto the lines
it changed, each making the same kind of change as before. The screen at this tree (two shards, 20 min) caught all 14:
the new count's own code by nrcheck's cases above 0, the gates by work/061-examples.txt, tests/solve_test.c and 060's
moved row.

- nr061-all: an exponential's P counted for every real root again (060's count).
- nr061-deg4: only degree 4 and up counted.
- nr061-even: only an even degree counted.
- nr061-v0-same: a sign at 0 counted as a change when it's the same.
- nr061-no-tally0: no sign at 0 tallied.
- nr061-pos-neg: the roots below 0 returned instead.
- nr061-pos-fail: a count that couldn't finish returns its partial tally instead of −1.
- nr061-strip: f's factor t^m not taken out.
- nr059-kern-any: every kernel class counts its real roots (now beside the exponential's own count).
- nr060-kern-cx: an exponential counts under the complex bit too.
- nr060-kern-expo: an exponential not counted.
- nr059-count-ends: the real count's sign flipped at a constant last member (now the difference dn).
- nr059-status-kept: the status not put back (now CASIM_OK).
- nr059-arena-kept: the arena not put back.

nr061-pos-fail is caught only by tests/nrcheck_check.c's direct test, where a count that can't start (64 bytes) must
give −1 and one cut short (1,024 bytes) its count or −1. At the CLI, a count that can't finish for room is followed by
the solve's own NO_ROOM, so the partial tally never reaches an answer: no line tried shows it. abacus's sets (h061,
h060, a060, and a061's arenas every 512 B from 2,048) moved 0 records under it (#26320), and so did these scans of
mine: 120 exponential lines of degree 3 to 12 stepped by 256 B from 4,096 B, 40 stepped by 16 B from 3,072 B, and
150 with coefficients to 10^8 at 65,536 B (81 of them reach the count, and none fails there). The mutant stays in the
set for the direct test; a line where it surfaces at the CLI would be the first.
