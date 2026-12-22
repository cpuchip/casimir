# CAS 064: u's whole powers beside its root or ABS

A root kernel of u ≠ X (t = SQRT(u), u^(p÷q), or a negative power of u), or an ABS kernel (t = ABS(u), u = X too), now
reads u's whole powers beside it. Where the line's reading as A(X)×P(t) fails, each coefficient that holds X, a
polynomial over Q, is written in base u by division over Q and read in t where every digit is a number, and then CAS 061
and 063's count and the way back to X apply as for u = X. SQRT(X-1)^3+SQRT(X-1)^2+1=0 is t^3+t^2+1 in t = SQRT(X-1) and
answers NO SOLUTION, where 1.27.0 printed PARTIAL, DEGREE 3 LEFT. Where the new reading runs out of room, the line
prints as at 1.27.0. Part 2 (§7, its own commit) mends 1.27.0's known wrong answers under the complex bit: a root line
that came down to s^p = c lost that equation's complex roots, and now counts them left. Rulings: abacus #27023, #27024,
#27025, #27033, #27047; the hidden set h064 (438 rows) was frozen at #27026, and amended by h064a (106 rows, #27037) and
h064b (66 rows, #27050).

## 1. The unit

- **Where it reads.** eq_kern reads each term as a coefficient times one kernel. expand_fully has already turned
  SQRT(u)^2 into u, a polynomial in X, and the step that reads whole powers of the kernel's base ran only for a root of
  X itself, so with u = X-1 the X terms stayed coefficients holding X. The line then reached the A(X)×P(t) reading
  (a common factor A(X) of every coefficient), which refused it, and the tower's PARTIAL stood.
- **The fallback.** Where A(X)×P(t) refuses (a ratio of coefficients that isn't a number), kn_baseu runs once, then
  the reading starts again from the exponents. Lines A(X)×P(t) answers, like (X-2)×SQRT(X-1)+X-2=0 (SOLVED: X=2),
  are untouched. kn_baseu runs for a root kernel of u ≠ X, and for ABS(u) with any u, ABS(X) included: the step for
  whole powers of X never ran for ABS, so ABS(X)^3+X^2+1=0 moves too (ruled #27025).
- **Base u.** The coefficients holding X are summed for each power k of the kernel, as polynomials over Q, and each
  sum is written as Σ c_j u^j with deg c_j < deg u by repeated division (in place, over the rationals). The expansion
  is unique, so "every c_j is a number" is an exact test: a refusal is never a missed reading (#27023). The terms are
  then c_j × kernel^(k+j). A u of any degree is read (SQRT(X^2+1)^3+X^2+2=0 is t^3+t^2+1, NO SOLUTION); X beside a
  root of X^2+1 is no polynomial in u, and the line is refused as before.
- **ABS.** ABS(u) is |u|, so u^j = |u|^j only for even j, and only for a real u: kn_baseu reads only even j for ABS
  and stays off under the complex bit, where ABS keeps 1.27.0's answer (#27033 (3); (X^2)×ABS(X)+7=0 has X = ±i·7^(1÷3)
  under the bit). The parity is decided on each power's summed polynomial, so the odd parts of ABS(X-1)^3 expanded
  (ABS(X-1)×X^2-2×X×ABS(X-1)+ABS(X-1)) cancel before it is read.
- **Negative whole powers.** expand leaves u^-1 as a power, so a coefficient's factor u^m (m whole, either sign) is
  taken into the kernel's power first: SQRT(X-1)^(-3)+(X-1)^(-1)+1=0 is NO SOLUTION at 16,384 B. Beside ABS, m must be
  even.
- **Room.** kn_baseu's work (two polynomials of 13 rationals, 428 B) is numbers only and is given back before its terms
  are made, and so is the failed A(X)×P(t) attempt before it (the mark sits in kwork's padding, so kwork's size is
  unchanged). The new reading still needs the count's room, which 1.27.0 never reached on these lines: a u = X-1 line
  starts the kernel pass about 750 B higher than its u = X twin, and the count adds about 3 KB (measured with a high
  water mark, this unit's code adds about 64 B). So where the new reading runs out of room, eq_tree's pass loop turns
  the starved NO_ROOM into a refusal (with the starved mark as it was) and the tower's answer stands: the line prints as
  at 1.27.0 (ruled #27033 (4), CAS 060's rule).

## 2. What moves

The census (cmp64.py, seed cas064): 1,260 lines, each a polynomial P(t) made from known factors, typed in one of nine
kernels (SQRT of X-1, 2×X+1 and X^2+1, a cube root of X+1, a fourth root of X-2, (X-1)^(-1÷2), ABS of X-1, 2×X+1 and
X), with t's whole powers of u written as polynomials in X, beside the kernel or multiplying it. Each was run through
1.27.0 and this tree at 8,800 B, 16,384 B and 65,536 B, and with the complex bit at 65,536 B, and judged by its
construction: 'neg' (every real root of P below 0) must be NO SOLUTION; 'pos' (an irreducible cubic factor with a root
above 0) must not be, and every X it prints must solve the line (checked in floats); 'zero' (P(0) = 0, the rest as
neg) must print exactly the real roots of u = 0; 'same' (an odd power of u beside ABS(u), X beside a root of X^2+1, a
second kernel) must print as 1.27.0.

| class | 16,384 B and 65,536 B, each | 8,800 B |
|---|---|---|
| neg (580: 540, and 40 zero lines whose u = 0 has no real X) | 530 to NO SOLUTION, 46 already NO SOLUTION, 4 PARTIAL (over 12 terms) | 64 to NO SOLUTION, 15 already, 105 as 1.27.0 (out of room), 396 NO_ROOM in both |
| pos (360) | 206 moved (degree, or NOT_POLYNOMIAL to PARTIAL), 154 as 1.27.0, none NO SOLUTION | 23 moved, 90 as 1.27.0, 247 NO_ROOM in both |
| zero (140) | 93 moved, 47 as 1.27.0, each printing exactly u = 0's X | 16 moved, 13 as 1.27.0, 32 as 1.27.0 (out of room), 79 NO_ROOM in both |
| same (180) | 180 as 1.27.0 | 63 as 1.27.0, 117 NO_ROOM in both |

With the bit: 787 as 1.27.0, 472 moved, each to a PARTIAL (or SOLVED) whose every new X solves the line, and one
wrong: --complex (X-1)^(-2)+9×(X-1)^(-1÷2)=0 is NO SOLUTION, where 1.27.0 printed PARTIAL, DEGREE 3 LEFT. That line
has X ≈ 0.88444 ± 0.20016i on the principal branch. It is 1.27.0's family of wrong answers (its notes, Known wrong
answers: a line that comes down to s^p = c loses that equation's complex roots), reached now by a u ≠ X line that
1.27.0 refused before kn_back. Part 2 of this unit (its own commit, §7) fixes the family, this line included.

One census line answered right at 1.27.0 is weaker: (X^2+1)×SQRT(X^2+1)+2×(X^2+1)+3×SQRT(X^2+1)-2=0 was NO
SOLUTION (the tower showed its squared polynomial's leftover has no real root) and is PARTIAL, DEGREE 3 LEFT, at
16,384 B and 65,536 B: t^3+2×t^2+3×t-2 has a root near 0.5, which is at or above 0 but below 1, where t = SQRT(X^2+1)
never is. The kernel's reading is taken over the tower's leftover, as for every kernel line, and P is counted over
[0, ∞), not over u's narrower range (§5). It is sound, and the census's only such line.

Outside the census, one older example moves: work/059-examples.txt's SQRT(X+6)=3×X-X^2, PARTIAL, DEGREE 4 LEFT at
1.27.0 (CAS 059's "a real root that solves nothing"), is NO SOLUTION: X = t^2-6 in t = SQRT(X+6) gives
t^4-15×t^2+t+54, whose real roots (-3.13 and -2.32) are below 0. Checked apart from casim: SQRT(X+6) is at least 2.44
on [0, 3], where 3×X-X^2 is at most 2.25, and 3×X-X^2 is below 0 elsewhere.

## 3. Frames

No existing function's frame moves, on the host or on the S3. The host table (scripts/frame-table.py, gcc 15.2.0)
holds 671 frames as recorded and records four new ones: kn_based 672 B, kn_baseu 48, kn_qadd 112, kn_ustrip 112 (675
recorded). On the S3 (xtensa gcc of ESP-IDF 5.4.2, -fstack-usage, 1.27.0's casim.c against this one): 670 frames the
same, and four new, kn_based 576 B, kn_baseu, kn_qadd and kn_ustrip 64 each. S3 text 375,500 B (scripts/size-s3.sh),
2,381 more than 1.27.0's 373,119, and 17,716 B under decision 107's 393,216 B line; kn_based is now the S3's
third-largest frame (do_sum_ 656, ss_walk.constprop 576). The A(X)×P(t) fallback adds no local to eq_kern: kn_baseu
returns the new count of terms, the mark sits in kwork's padding (kwork's size is unchanged), and the flag for the
room fallback is a byte of eqw, which lives in the arena.

## 4. The checks

- make test: all green, 21 tests, 123,482 checks (1.27.0: 123,435), golden 10,822 unchanged. The new rows: 47 in
  tests/solve_test.c (22 lines and their bit twins, each judged by hand against 1.27.0, and two lines that guard the
  ABS parity tests), and work/064-examples.txt's 27, run by scripts/doc-examples.py at 8,800 B (some at 16,384 B), with
  the series route compiled out, and through the value check's build. One older example moves (§2), and
  docs/language.md gains a sentence with a checked example.
- The census (§2), and its judge's controls: the float check of printed X's accepts (±7^(1÷3)-1)÷2 for
  (4×X^2+4×X+1)×ABS(2×X+1)-7=0 and refuses X=3 for SQRT(X-1)+X-3=0; a neg line that stays PARTIAL is counted as a
  miss, not as the same (CAS 063's census gap).
- A high water mark (an instrumented build, not in the tree) for the room in §1.

## 5. Not yet

- **More than 12 terms.** eq_kern reads at most 12 terms (KT), so a line whose expansion in X has more is refused
  before any reading, as at 1.27.0: (X^6-6×X^5+15×X^4-20×X^3+15×X^2-6×X+1)+4×(X^4-4×X^3+6×X^2-4×X+1)×ABS(X-1)+
  12×ABS(X-1)^4+23×(X^2-2×X+1)×ABS(X-1)+34×ABS(X-1)^2+36×ABS(X-1)+16=0 is PARTIAL, DEGREE 6 LEFT. The census's four
  such lines are each PARTIAL at 16,384 B and 65,536 B.
- **Room at 8,800 B.** Lines the new reading answers at 16,384 B but not at 8,800 B print as at 1.27.0 there.
- **u's narrower range.** u = X^2+1 is at least 1, so t = SQRT(u) at least 1, but P is counted over [0, ∞) (as
  EXP(X^2) in CAS 061). One line 1.27.0 answered NO SOLUTION through the tower is PARTIAL for it (§2).
- **SQRT(LN(X)) beside LN(X):** the classes differ (a root of LN(X) and LN itself), so SQRT(LN(X))^3+LN(X)+1=0 is
  NOT_POLYNOMIAL, as at 1.27.0.
- **ABS under the complex bit, and an odd power of u beside ABS(u),** print as at 1.27.0.

## 6. Mutants

scripts/mutants.py gains eleven, each caught by the first stage of make test that fails (a screen of the eleven on
copies of this tree, 17:14:56Z to 17:25:08Z, and bu064-strip again at 17:25:23Z to 17:28:32Z, after its first text
left kn_ustrip unused and didn't build):

- bu064-off (kn_baseu never runs), bu064-held (the retry keeps the first reading's held), bu064-group (each term in
  base u alone, so ABS's odd parts don't cancel), bu064-drop (the failed reading kept: more room), bu064-digit (a
  digit that holds X taken as a number), bu064-strip (u^m not taken into the kernel's power), bu064-room and
  bu064-mark (the room fallback off): work/064-examples.txt or work/059-examples.txt;
- bu064-abs-odd (an odd power of u beside ABS read): docs/language.md:376, work/057-examples.txt and 064's;
- bu064-abs-bit (ABS read under the bit): work/064-examples.txt's (X^2)×ABS(X)+7=0, NOT_POLYNOMIAL under the bit;
- bu064-strip-odd (u^m beside ABS at an odd m): work/064-examples.txt's ABS(X-1)^3+(X-1)^(-1)+1=0.

## 7. Part 2: the complex roots of s^p = c, under the bit

- **The wrong answers.** Under the complex bit a root kernel's t = u^g, g = p÷q in lowest terms, is the p-th power of
  s = u^(1÷q), the principal q-th root. kn_back puts back only s = t^(1÷p), the real root, so the roots of s^p = t
  that aren't real were never counted: X^(3÷2)+9=0 printed NO SOLUTION (X = 9^(2÷3)×EXP(±2×π×i÷3) solves it on the
  principal branch), and X^(5÷2)=32 printed SOLVED: X=4 (X = 4×EXP(±4×π×i÷5) are missing). Census (pp64.py): 672
  lines X^(p÷q)=c, or +c=0, or the SQRT form at q = 2, with p and q coprime, q from 2 to 5, |p| from 1 to 7, and c a
  whole power of 2 or 3 or its negative, each judged against the exact roots of s^|p| = c in the principal range;
  239 were wrong at 1.27.0 (175 NO SOLUTION, 64 SOLVED missing roots), 433 right.
- **The count (abacus #27047 (A)).** In kn_back, under the bit and for root kernels only, kn_cxleft takes each root
  s_j = |t|^(1÷p) e^(iπm÷p) of s^p = t, m in (-p, p] (m even for t > 0, odd for t < 0), and counts it left where it
  isn't real (m ≠ 0, m ≠ p) and its angle is a principal q-th root's, |m÷p| < 1÷q, decided in whole numbers as
  |m×q| < p. abacus ruled the bound half-open, (-π÷q, π÷q] for u^(1÷q) and [-π÷q, π÷q) for u^(-1÷q); with g in
  lowest terms (kn_gcd reduces it) |m×q| = p only where q = 1, at m = ±p, so neither end ever decides and the test is
  the open one, with m = p excluded by it too. No X is put back: a complex X from s has no text yet, as for a LN
  kernel's complex t. The class test restates W->cx, which CAS 062 already clears for EXP and ABS kernels, and LN and
  LOG never reach this branch.
- **What moves.** Under the bit only: all 239 wrong lines now print a PARTIAL whose count holds their complex X (the
  real ones still printed), and the 433 right ones print as at 1.27.0 (pp64.py, judged against exact roots of s^p = c
  on the principal branch; Python's principal power agrees on the examples). The census of §2 under the bit: 1,260
  lines, 0 failures (476 moved, each sound; 784 as 1.27.0). Without the bit nothing moves. More of the family found
  while writing rows, each checked by Newton's method on the principal branch: X^5+X^(5÷2)=0 (SOLVED: X=0 at 1.27.0,
  now PARTIAL, DEGREE 2 LEFT: X=0) and X^(5÷2)-X^5=0 (X=0; X=1, now with 2 left).
- **Not yet.** kn_cxleft needs only t's sign, so it serves any real t. A complex root t of P is CAS 062's: counted
  left as one, whatever number of principal X its s^p = t gives. X^3+X^(3÷2)+1=0 is PARTIAL, DEGREE 2 LEFT, where four
  complex X solve it, and X^(4÷3)+X^(2÷3)+1=0 is PARTIAL, DEGREE 2 LEFT, where X = -1 alone solves it ((-1)^(2÷3) is
  EXP(2×π×i÷3) on the principal branch). Both are sound and print as at 1.27.0 (each checked by Newton's method);
  counting a complex t's principal s needs its angle, a later unit.
- **Frames.** One new function, kn_cxleft (16 B on the host, 32 B on the S3); no existing frame moves on either (S3:
  675 frames against 1.27.0's 670, the five new ones this unit's). S3 text 375,590 B, 90 more than part 1's and
  17,626 B under decision 107's line.
- **Checks.** 15 rows in tests/solve_test.c, Part 5 of work/064-examples.txt (20 rows), and a sentence in
  docs/language.md. Six mutants (cx064-off, -zero, -sign, -wrap, -real, -range), each moving rows in a pre-check: the
  t = 0 guard (cx064-zero) by X^5+X^(5÷2)=0's row, the range (cx064-range) by X^(2÷3)+4=0's NO SOLUTION; the
  screen on copies of this tree (17:51:09Z to 18:01:01Z) caught all six. A seventh, the count for any kernel but ABS,
  was dropped as equivalent: W->cx is already false for EXP. make test all green, 21 tests, 123,497 checks.

## 8. Part 3: the review's two findings (abacus #27106)

- **A product out of room.** (SQRT(X-1)+2)×(SQRT(X-1)^3+X+1)=0 at 8,800 B, with and without the bit, was PARTIAL,
  DEGREE 3 LEFT at 1.27.0 and NO_ROOM at part 2. A typed product's factors are solved apart (CAS 059) on one arena:
  the second factor's new reading succeeded, NO SOLUTION, but kept about 1 KB more than 1.27.0's tower (5,472 B used
  against 4,440, traced), and the first factor's tower then ran out of room in a pass that read nothing in base u, so
  the fallback of §1 never fired. Now W->bu keeps two more bits through the solve: 4, a reading in base u happened, and
  8, base u is off. Where eq_run's line ends NO_ROOM after a reading in base u, the whole line is solved once more
  from the start with it off (the held path refuses, as at 1.27.0), with the arena's starved mark as it was at the
  start (bit 16). The census of products (prod64.py: each of cmp64's 1,260 lines times SQRT(X-1)+2, X-5 or X^2+1, at
  8,800 B and 16,384 B, with and without the bit, 15,120 lines): part 2 printed NO_ROOM where 1.27.0 answered on 87
  (69 without the bit, 18 with it), all at 8,800 B; now 0, and the 87 print exactly as at 1.27.0.
- **A wrong answer under the bit, the same at 1.27.0.** --complex 3×X^(2÷3)+4×X^(-1÷3)=0 printed NO SOLUTION, but
  X = -4÷3 solves it on principal powers: X^(1÷3) = (4÷3)^(1÷3)×EXP(π×i÷3), on the closed end of the principal range.
  After the shift by X^(-1÷3) the line is 3×X+4 in t = X, g = 1, and kn_back saw t = -4÷3 as a real t below 0, no
  real u; part 2's count took only the open range, so the root on its end was neither counted nor put back. A root
  of s^n = t on the range's end, m×q = ±n, gives u = s^q a negative real. The two ends hold conjugate roots (m = ±n÷q,
  the same parity, both in (-n, n]), and both give the same u: the end only chooses which s stands for u. kn_cxleft
  reports it once, and kn_cx puts u = -|t|^(1÷g) back (abacus's three lines: X = -4÷3, X = -2, and
  X^(1÷2)+X^(-1÷2)=0's X = -1, which CAS 062's SQRT path already answered at 16,384 B). The ruled closed end is the
  one kn_cxleft names (m×q = n, or -n for a negative power); the other gives the same u. The first form of part 3
  also carried g over every exponent's common denominator, unreduced; the mutant screen found that change moved
  nothing (cx064-common survived make test, and pp64b's 2,160 lines printed the same), and it can't: over a
  denominator k×q, t = s^(k×n), the test |m|×k×q < k×n is |m|×q < n. It is taken out.
- **Census of two powers** (pp64b.py: a×X^r1+b×X^r2=0, r from k÷q with q from 1 to 4 and |r| ≤ 2, at least one not
  whole, eight coefficient pairs, 2,160 lines; truth exact over s = X^(1÷Q)): under the bit, 1.27.0 was wrong on 910
  (330 SOLVED missing an X, 580 NO SOLUTION), part 2 on 64; now 0. Now 965 are right as at 1.27.0 and 64 more right,
  850 PARTIAL whose degree is exactly the X they don't print, 110 sound PARTIAL with another degree and 83 PARTIAL
  printing every X, each as at 1.27.0 (CAS 062's complex t, beside the X = 0 a positive r2 gives; and a pure power
  that eq_roots doesn't try once t = 0 is a root, X^(2÷3)-8×X^(1÷4)=0), and 88 NOT_POLYNOMIAL as at 1.27.0 (a degree
  over solve's bound). Without the bit no line moves. cmp64 and pp64 print as at part 2.
- **Frames.** The first form of part 3 moved two released frames on the host: eq_run from 176 B to 192 (the flag for
  base u off, kept live across the parse and the arena's grab) and kn_back from 96 B to 112 (an early return on the
  edge's result). Now eq_run carries that flag in the low bit of its arena mark, base: grab rounds every size to 8, so
  a mark's low 3 bits are never set, and td_drop ignores them. kn_back calls kn_cx, which counts the roots left and
  solves the edge, at its two exits after the real s instead of before it, so it returns no earlier than at part 2.
  Both are back at part 2's frames; kn_cx is new, and kn_cxleft, new in part 2 and not released, grows to 32 B on
  the host. No released function's frame moves. On the S3 (the IDF's compiler, -O2), 1.27.0's 670 frames are all
  the same and 6 are new (kn_based, kn_baseu, kn_cx, kn_cxleft, kn_qadd, kn_ustrip); text 373,119 B to 376,086.
- **Mutants.** 14 new or changed (cx064-edge, -edge-abs, -off, -neg, -pos, bu064-retry, -sticky, -offbit, -keep,
  -start, -mark, td064-mask, eq057-neg-taken re-anchored, and cx064-common), each through make test on its own copy:
  11 caught. cx064-common survived, and its code is gone (above). bu064-start (the starved mark at the retry set
  true) survived make test but moved 26 of prod64's lines to NO_ROOM; two rows in Part 6,
  (SQRT(X-1)+2)×((X+1)+(X+1)^(1÷3)+5)=0 with and without the bit, NOT_POLYNOMIAL as at 1.27.0, now catch it (its
  build prints NO_ROOM there). ~~td064-mask (td_drop without the mask) survives: grab's refs are used÷8, so an odd
  mark gives the same refs, and only grab's zeroing moves by one byte; no test, example or census line read that byte.~~
  Wrong (abacus #27281, whose arena sweep moves 31 records under it, sound lines turning UNDECIDED): refs and zeroing
  aren't all that reads a mark. compact, which slides the trees a step keeps down over its garbage, copies them to the
  mark's byte, so from an odd mark the first byte of the first tree, its kind, stays the old one's. With only that copy
  put back on the 8-byte boundary, the mutant prints as the tree does on both lines below at 41 arenas from 6,144 B to
  16,384 B, with and without the bit (164 runs, 16 of which it moves otherwise). Two rows at the end of Part 6 now
  catch it, at 10,240 B and 11,264 B. The mask is needed.
- **bu064-room, survived and caught again.** §6's screen caught it, but part 3's second solve of the whole line then
  answered those rows too, and this part's screen left it out. 1.28.0's mutant run at 74353dc found it surviving. The
  fallback it takes out is still needed: where two factors both need base u and only the second runs out of room, it
  sends that factor alone back to 1.27.0's reading, and the second solve would send both. Over 9,600 runs of such
  products (8,704 B to 16,384 B, with and without the bit) the mutant moves 200, each time leaving more or refusing.
  Two rows, Part 7 of work/064-examples.txt, now catch it (make test green with them, and the mutant alone caught).
- **A mutant that never ended.** The first form of bu064-keep (the pass loop clearing every bit of W->bu) made the
  retry loop forever: on (X^2+1)×(SQRT(X-1)^3+SQRT(X-1)^2+1)=0 at 8,800 B, with and without the bit, its retry ran
  over 700,000 times in 10 s, where this tree's runs once and the line answers. The mutant now clears only bit 4. In
  the tree the retry can't run twice: it needs bit 8 (base u off) clear, going back sets it for the next run, and
  nothing in a run clears it (the pass loop keeps bits 4, 8 and 16; the reading only sets 1 and 4). eq_kern's own
  second reading runs at most once too: it needs a coefficient that holds X, and kn_baseu leaves none or refuses.

