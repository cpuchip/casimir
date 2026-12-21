# CAS 063: a root or ABS kernel counts its roots at 0 or above

A root kernel (t = SQRT(u), u^(p÷q) for any q, or a negative power of u) and an ABS kernel (t = ABS(u)) are at least 0
for every real X, so without the complex bit only roots of P(t) in [0, ∞) can give an X. Where P has degree 3 or more,
is left whole and has no root there, the line now answers NO SOLUTION. 1.26.0 counted P's real roots over the whole
line, and only at an even degree of 4 or more. Under the complex bit an odd root's complex t is counted left, so
X^(2÷3)-X^(1÷3)+1=0 is PARTIAL, DEGREE 2 LEFT: the NO SOLUTION it printed was a wrong answer from before 1.26.0
(X = -1 solves it on the principal cube root). Everything else prints as at 1.26.0. Rulings: abacus #26657, #26665,
#26667, #26770, #26799; the hidden set h063 (322 rows) was frozen at #26667, and amended by h063a (34 rows, #26770)
and h063b (10 rows, #26799). Accepted at fcb1483 (#26848).

## 1. The unit

- **The count.** eq_kern reaches P(t) once the line is a polynomial in one kernel. CAS 061 counted an exponential's P
  on (0, ∞) with ip_nreal(c, &f, true), which strips t^m and counts the roots above 0. CAS 063 sends a root or ABS
  kernel's P down the same call, without the bit, at degree 3 or more:

  ```c
  if ((cls == KN_EXPO || cls == KN_ROOT || cls == KN_ABS) && !(c->nm & NM_CX) && f.n >= 3)
      real = ip_nreal(c, &f, true);
  ```

  The count leaves out t = 0, and t = 0 is a rational root, so eq_roots finds it and kn_back solves u = 0 apart. Where
  that gives an X the line is PARTIAL with it, as at 1.26.0 (the status reads NO SOLUTION only with no X found).
  Where u = 0 has no real X, as for u = X^2+1, nothing is found and the count decides:
  (X^2+1)^(4÷5)+(X^2+1)^(2÷5)+(X^2+1)^(1÷5)=0, t(t^3+t+1), is NO SOLUTION. The first build kept CAS 060's count
  wherever P(0) = 0 (ruling 1); its mutant screen's survivor nr063-p0 showed the guard decided only this shape, and
  the reviewer widened the ruling (#26799).
- **Negative powers.** X^(-3÷2)+X^(-1÷2)+1=0 reaches eq_kern through the kmin shift, as P(t) = t^3+t^2+1 in
  t = X^(-1÷2). A typed t factor (X^(-2)+2×X^(-3÷2)+6×X^(-1÷2)=0, t^4+2t^3+6t) is divided out by the same shift, so
  P(0) ≠ 0 there and the line moves: t = X^(-1÷2) is never 0, so the t factor gives no X (abacus #26770).
- **The odd root under the bit.** CAS 062's line `W->cx = W->cx && (cls != KN_ROOT || !(g.q & 1));` is gone, so an odd
  root's complex t is counted left like a LN or LOG kernel's. Without the bit, u^(1÷3) has no real value for u < 0
  (docs/language.md), and an odd root joins the [0, ∞) count with the even ones.
- **ABS under the bit** stays on CAS 060's count (over every real t, at an even degree of 4 or more): ABS(u) is real
  and at least 0 there too, but the unit leaves it as at 1.26.0 (ruling, #26657).

## 2. What moves

The census (seed cas063) builds 945 lines from P(t) made of known factors, each P with one
irreducible cubic so it is counted, not solved: 'neg' (every real root below 0), 'pos' (a root above 0 beside such
factors) and 'zero' (P(0) = 0), across nine kernels (SQRT(X), X^(1÷3), X^(1÷4), X^(-1÷2), ABS(X), ABS(X-1),
SQRT(LN(X)), (X^2+1)^(1÷3) and (X^2+1)^(1÷5)). A 'zero' line whose t = 0 gives no X (a negative power, u = X^2+1) is
judged as 'neg'. Each line runs through 1.26.0's binary and this tree at 8,800 B, 16,384 B with the 192 B cap,
16,384 B and 65,536 B, and with the bit at 65,536 B.

| | 8,800 B | 16,384 B, cap | 16,384 B | 65,536 B |
|---|---:|---:|---:|---:|
| 'neg', PARTIAL to NO SOLUTION | 113 | 413 | 413 | 413 |
| 'neg', as at 1.26.0 | 472 | 172 | 172 | 172 |
| 'pos' (270) and 'zero' (90), as at 1.26.0 | 360 | 360 | 360 | 360 |

With the bit, 62 odd-root lines move to PARTIAL, and 883 are unchanged. 51 are cube roots of X, each printing the
roots 1.26.0 printed. 11 are of X^2+1: 8 add X = ±i, where every term is 0^(k÷q) = 0, as the SQRT form did at
1.26.0, and 3 count a quadratic factor's complex t left too (DEGREE 3 LEFT to DEGREE 5 LEFT). No line moves any other
way. The census's control runs 1.26.0's binary as the new one and fails
exactly the 1,352 moves. Its first run classed 17 negative-power lines with a t factor as 'zero' and failed them; each
was checked apart from casim (f(X) > 0 on 10^-8 to 10^8, no sign change, and P/t with no root at or above 0), so the
move was right and the class wrong (§1).

The 'neg' lines that stay are NO_ROOM, NOT_POLYNOMIAL (SQRT(LN(X))^4 is LN(X)^2, a second kernel, and a whole power
of X^2+1 is expanded, both as at 1.26.0), already NO SOLUTION (an even P with no real root, CAS 060's count), or a
cubic t^3+c that types as a polynomial in X (X+5=0).

## 3. Frames

No frame moves. On the host, scripts/frame-table.py finds its 671 frames as recorded (gcc 15.2.0). On the S3
(espressif/idf v5.4.2's xtensa-esp32s3-elf-gcc, -O2, one container compiling 1.26.0's casim.c and this one, each .su
written in that run), all 670 frames are equal, and casim.c's text is 373,119 B against 1.26.0's 373,173 (-54 B).
Before the widening, three shapes of the first change were compiled side by side (-18, -10 and +2 B), with no frame
moving in any.

## 4. The checks

- **make test**: green, 21 programs and 123,435 checks (1.26.0's tree plus h062 and a062: 123,397). solve_test gains 38
  rows: 19 lines, each without and with the bit at 65,536 B (twelve that move, a root above 0, t = 0 found, P(0) = 0,
  a root found beside a rest with none at or above 0, a typed product, and the odd roots), and its three CAS 062
  odd-root rows under the bit move to PARTIAL, DEGREE 2 LEFT. The 8 other programs (make check): 173,231 checks, as
  before.
- **work/063-examples.txt**: 25 rows, each run by scripts/doc-examples.py at 8,800 B (three at 16,384 B, where 8,800 B
  is NO_ROOM), with the series route compiled out, and through the value check's build: 4,730 checks, 50 new. Two of
  them pin CAS 062's LN and LOG pure powers under the bit (LN(X)^3=2, LOG(X)^4=3), which no row held (§6). One
  row of work/061-examples.txt moves (SQRT(X)^3+SQRT(X)+1=0, NO SOLUTION), changed with a line in its header.
- **docs/language.md**: the kernel paragraph says where the roots of P are counted (an exponential's t above 0, a
  root's or ABS's at 0 or above, ABS alone under the bit) and that t = 0 is solved apart, with EXP(3×X)+EXP(X)+1=0,
  X×SQRT(X)+SQRT(X)+1=0 and X^2+X×SQRT(X)+SQRT(X)=0.
- **scripts/eq-check.py**: its comparison with the bit skips every fractional power now, `÷\d+\)` in place of
  `÷2\)`, since an odd root's complex t is counted left under the bit (judged by h063 instead). Its three odd-root
  lines failed on the new build before the skip was widened, and it is green after: 400 equations, 220 of 220
  planted lines caught.

## 5. Not yet

- **P(0) = 0 with an X at t = 0** is PARTIAL with that X even where the rest of P has no root at or above 0
  (X^2+X×SQRT(X)+SQRT(X)=0 is PARTIAL, DEGREE 3 LEFT: X=0, though X = 0 is the only answer), as at 1.26.0 (#26799).
- **An even power of SQRT(u) with u ≠ X**, or SQRT(LN(X))^2 beside SQRT(LN(X)): the line prints as at 1.26.0, since
  eq_kern reads each term as a coefficient times one kernel and SQRT(u)^2 = u comes back as a polynomial in X (or as
  a LN term), which it doesn't read in u. SQRT(X-1)^3+SQRT(X-1)^2+1=0 is PARTIAL, DEGREE 3 LEFT, though t^3+t^2+1 has
  no root at or above 0, and 3×SQRT(LN(X))^4-3×SQRT(LN(X))^3+2×SQRT(LN(X))^2+2×SQRT(LN(X))+4=0 is NOT_POLYNOMIAL.
  Fifteen of the acceptance rows are this shape (abacus #26846, #26848); reading u's whole powers in t is a unit of
  its own. With odd powers only (SQRT(X-1)^3+SQRT(X-1)+1=0) the line reaches the count and moves.
- **Weaker under the bit**: an odd root's complex t that is not a principal root now leaves the line PARTIAL, where
  1.26.0 printed a right NO SOLUTION: X^(2÷3)+X^(1÷3)+1=0 (t = e^(±2πi÷3)) and 2×X^(1÷3)-X^(2÷3)=5 (t = 1 ± 2i, Arg
  about ±63.4°, past the principal cube root's ±60°) are PARTIAL, DEGREE 2 LEFT. That is the cost of #26665's ruling;
  a branch test for odd roots would answer them.
- **ABS under the bit** at odd degree: PARTIAL, as at 1.26.0, by the rulings.
- **SQRT(LN(X))^4** and other even powers of a root of a function: the power simplifies to a second kernel
  (LN(X)^2), so the line is NOT_POLYNOMIAL, as at 1.26.0.

## 6. Mutants

922 mutants, each anchor found once: the 917 of 1.26.0 with five new (nr063-root, -abs, -p0, -bit, -all-real), and
cx062-kern-odd now puts CAS 062's odd-root line back. Four more of 1.26.0's anchors quoted the changed line and now
make the same change on its new text (nr060-kern-cx, nr060-kern-expo, nr061-deg4, nr061-even).

The first screen (12 mutants) caught 10. Its two survivors were each built and read, not called equivalent:

- **nr063-p0** took the count where P(0) = 0 too. It moved no line of the census, because t = 0 gives X there; it
  decided only a line whose u = 0 has no real X, and answered that one right. So the ruling was widened (#26799), and
  nr063-p0 now puts the guard back.
- **cx062-kern-left**, a survivor of 1.26.0's full run, is not equivalent: under the bit a LN or LOG kernel's pure power
  counts its complex t on that line, and without it --complex LN(X)^3=2 is SOLVED with one of its three X. Two rows
  now hold it.

Both were caught on a rerun. The second screen, on the final tree, runs the ten that read the changed line, and
catches all ten.
