# CAS 062: complex answers on LN, LOG and SQRT lines under the bit

Under the complex bit (`--complex`, `CASIM_COMPLEX`), a LN, LOG or SQRT line now takes the complex roots of its
polynomial as candidates too, and keeps a candidate, real or complex, only where the typed line holds on the principal
branch. Every decision is made on exact signs. A candidate the checks can't decide leaves the line PARTIAL, and NO
SOLUTION under the bit means every candidate was shown to fail. Without the bit, and on the lines this unit leaves
out, the answer is as at 1.25.0, byte for byte. Rulings: abacus #26312; the hidden set h062 was frozen at #26326.

## 1. The unit

- **Candidates.** The eq_* paths reach an integer polynomial (eq_tower for SQRT lines and the LN/LOG tower with no
  surd, eq_kern for t = LN(u) or LOG(u) and for logs of unlike arguments). Under the bit on these lines, eq_roots now
  takes that polynomial's roots with complex on (fac_roots' quadratic factors with no real root, x = (A + B√r i)/D),
  as plain solve has since CAS 020. A factor of degree 3 or more stays PARTIAL, as before, and a biquadratic's roots
  (nested surds) are counted left (ruling 5).
- **No real-only count makes NO SOLUTION under the bit** on these paths (ruling 1): the surd tower's count (CAS 059,
  was > 0) and the root kernel's (KN_ROOT) are off there. ABS keeps its count with the bit (it stays real).
- **Real candidates get the principal-branch test too** (ruling 2), not the real domain: LN(X)=LN(X^2-2) is
  `SOLVED: X=-1; X=2` with the bit, since LN(-1) = iπ on both sides.
- **Output** in CAS 028's order and forms (reals first, then each pair, the minus first); no new text (ruling 7).

## 2. The checks, exactly

A value at x = (A + B√r i)/D is a polynomial with integer coefficients evaluated there: f(x) × D^N = P + Q√r i, with
P and Q wide integers (the count's, CAS 059). Re's sign is P's and Im's is Q's. Every check below reads only those
signs and exact equalities.

- **The typed text's conditions** (eq_dom's list): under the bit a LN or LOG argument must be nonzero (its > 0 becomes
  ≠ 0), a denominator nonzero, and a SQRT argument has no condition of its own (its value is read by the line's own
  check). A condition at a complex candidate is read on the tower (tw_read): nonzero where P or Q is.
- **Logs** (eq_cxlog). A log line Σ m_i LN(u_i) + K = 0 is reduced to Π u_i^(n_i) = EXP(-L K), n_i = L m_i. It holds
  on the principal branch exactly where each u_i ≠ 0 and Σ n_i Arg u_i = 0 (the product is a positive real there, so
  any other sum is a multiple of 2π). The sum is decided pair by pair (ruling 3): j with Arg a + Arg b = Arg(ab) + 2πj
  comes from the signs of Im a, Im b, Im(ab) and Re(ab) (cx_j), and n Arg a from squaring (cx_pow). A negative n uses
  conj(u), with -π read as π - 2π. The range is (-π, π]: two Args in the upper half that add to π pass, and two in
  the lower half that add to -π fail, which is the control 2×LN(X)=LN(2×X^2+1) (X = i only). A real candidate's Args
  are 0 or π, so the n_i of the arguments below 0 must add to 0.
- **SQRT, one surd** (eq_twcx). E = (p0 + p1 √U)/p4 is 0 on the principal branch where B = -p0/p1 has B² = U and is
  the principal root: B = 0, Re B > 0, or Re B = 0 and Im B > 0 (ruling 4). All of p0, p1, U are evaluated at one
  scale D^N, N their largest degree, so B² = U compares exactly.
- **SQRT, two surds**: only √A = √B decides (p0 = p3 = 0, p1 = -p2, and A = B there, so both sides are the same
  principal root); a real candidate with a radicand below 0 is split into its real and imaginary parts over |U|
  (eq_twneg), each decided by CAS 057's tw_sgn. Every other two-surd candidate that isn't real is counted left.

## 3. What moves

Only lines with the bit move, and only LN, LOG and SQRT lines (half powers included). Each move below was 1.25.0's
answer with the bit; without the bit every line prints as before.

- **Complex answers where 1.25.0 said NO SOLUTION**: LN(X^2+1)=LN(X), LOG(X^2+2)=LOG(X), LN(X^2+4)=0,
  LN(X)+LN(X-1)=LN(X-3), 2×LN(X+1)=LN(X-1), LN(X^2+8×X+8)-LN(3×X)=LN(3), SQRT(X^2+X+28)=5, SQRT(X-2)=X and
  X×SQRT(X)=-8 (work/062-examples.txt, Part 1).
- **One root of a pair**, the other dropped by the branch: 2×LN(X)=LN(2×X^2+1) is `SOLVED: X=0i1` (X = -i: the Args
  add to -π, outside); SQRT(2×X^2+4)=X is `SOLVED: X=2×0i1` (B = -2i isn't principal).
- **Real roots valid only on the branch**: LN(X)=LN(X^2-2) gains X = -1, LN(X-3)=LN(X^2-9) is `SOLVED: X=-2`, and two
  SQRTs of negatives multiply to a real: SQRT(X-5)×SQRT(X-2)=-1 is `SOLVED: X=(7-SQRT(13))÷2` (both radicands below 0,
  so i·i = -1 and the product is -√((X-5)(X-2)) = -1).
- **PARTIAL where 1.25.0 said NO SOLUTION** (ruling 1): a SQRT line whose polynomial has no real root and whose complex
  roots aren't decided, as SQRT(X)=X^2+1 (the quartic doesn't split), SQRT(X+1)=X^2+2 and two-surd lines.
- **PARTIAL where 1.25.0 said SOLVED**: LN(X^3+π)=0 was `SOLVED: X=-(π-1)^(1÷3)`, but its two complex roots are
  solutions too (the argument is 1 there), so it is `PARTIAL, DEGREE 2 LEFT: X=-(π-1)^(1÷3)`; a symbolic polynomial's
  complex roots aren't written, and are counted left.
- **Unchanged with the bit**: LN(X)+LN(X+1)=0 (its negative root fails, π + π), SQRT(X^2+X+4)=-1 (B = -1),
  X+SQRT(X)=-1 (t has Re < 0), SQRT(X+3)=X+1.
- One row of an earlier unit's file moved: work/059-examples.txt's `--complex` SQRT(X)=X^2+1 (NO SOLUTION, now PARTIAL,
  DEGREE 4 LEFT), and that part's header.

## 4. Two bugs the census found, and the arena

- **The scale.** The first build evaluated each polynomial at x scaled by D to its own degree, so eq_twcx compared
  B² against U at different scales wherever D wasn't 1. The census showed it as SQRT(X^2+X+28)=5 NO SOLUTION and
  SQRT(2×X^4+19×X^2+25)=1 SOLVED with 2 of its 4 roots (the factor 2X^2+3 has D = 2). Every value is now made at one
  scale D^N.
- **A denominator of 0.** tw_sgn's 3 means no value at the candidate: a radicand below 0, or a denominator of 0. The
  first build read only the first, so a candidate where the denominator vanished was counted left: X÷SQRT(X-6)=6 with
  the bit was `PARTIAL, DEGREE 1 LEFT` beside its two roots. eq-check's comparison with the bit found it. That candidate
  now fails, as it does without the bit.
- **The arena.** eqw gained four bytes of flags, which took it to the next 8 on the host (1,328 to 1,336 B; 1,320 to
  1,328 on the S3), and 4 lines without the bit went from an answer to NO_ROOM at 8,800 B. eq_run's grab added 8 bytes
  after eqw and eqdom to round the answers' start up to a whole cell; it now rounds instead (to 8), and on both layouts
  eqw + eqdom was a multiple of 8, so the grab is 1.25.0's: 2,336 B on the host (2,332 rounded before, 1,376 + 960 now),
  and on the S3 1,368 B plus the answers either way. The S3 figure takes the answers' size (12 iroots) as a multiple
  of 8, which holds because an iroot holds int64 fields; that one was reasoned, not measured. Packing the flags into
  split's padding byte as bit-fields kept eqw's size but moved eq_tower's S3 frame in every one of 30 shapes tried.
- **The checks' own room.** Under the bit, 17 lines in the census's first shape, and 23 in its second, are NO_ROOM at
  8,800 B where 1.25.0 answered. All 40 were wrong at 1.25.0 (a false NO SOLUTION, or roots missing), judged by the
  census's own two judges. One line that was right at 1.25.0, LN(X+2)+LN(2)=LN(-X^2-X+2), needed 8,664 B at least with
  the bit until each log argument's sign gave its work back (eq_sg); it is a row in the examples, at 8,800 B.

## 5. Frames

- Host (scripts/frame-table.py): 654 frames as recorded, none moved; the 17 new functions recorded with this commit.
- S3 (espressif/idf:v5.4.2, size-s3.sh's flags, one container compiling 1.25.0's source beside this code, each frame
  file checked newer than the run): every one of the 653 as at 1.25.0, eq_tower 384 and eq_kern 352 among them. Text
  373,159 B, 5,486 more than 1.25.0's 367,673, and 20,057 B under decision 107's 393,216 B. Two fixes came after that
  compile (eq_twneg's zero denominator and eq_sg's give-back); both are inside new functions marked noinline (EQF), so
  no existing frame can see them, but the S3 text above is the earlier source's.
- Getting there took seven S3 compiles. The first build moved eq_kern (352 to 336) and eq_tower (384 to 400) on the S3
  where the host showed only host moves; the shapes that held both were: eq_tower's surd check through one call
  (eq_twlf) that also counts an undecided candidate left, eq_kern's cx gate written cls != KN_EXPO && cls != KN_ABS,
  the SQRT kernel's complex t counted left in place (§7), and byte flags in eqw.

## 6. The checks

- make test at this tree: green, 21 programs and 122,725 checks (53 more than 1.25.0's: CAS 062's rows in
  tests/solve_test.c, most lines with and without the bit, two for the zero denominator and three that hold the
  mutants of §8); make check's standalone
  programs 8 and 173,231 checks (148,680 more: tests/cxcheck_check.c); the golden corpus 10,822, none moved; the complex
  golden's 10,299 lines and 523 solve lines, none moved; the doc examples 2,245 commands (29 more:
  work/062-examples.txt); eq-check 400 in 10 classes, 395 judged right and 5 refused, 220 of 220 planted lines caught.
- **tests/cxcheck_check.c** holds cx_j and cx_pow to a reference made another way: every nonzero pair a, b =
  p + q√r i with |p|, |q| ≤ 6 and r in {1, 2, 3, 5, 7} (141,120 pairs: j = -1 in 15,730, 0 in 105,840, 1 in 19,550)
  and every power to 9 (7,560), against long double atan2 sums with the product and power made in plain integers. Two
  planted errors were each caught: the mirror rule at -π (1,374 wrong) and π + π kept in range (828 wrong).
- **eq-check** compared every line with the bit against the line without it. LN, LOG, SQRT and half-power lines are now
  left out of that comparison (062 changes them on purpose); they're judged with the bit by the census below and h062.
  Before that change, its 48 differing lines were each read by hand: every new answer held (for instance
  SQRT(X+SQRT(-2×X))=1 at X = ±i, where √(∓2i) = 1 ∓ i), apart from the zero-denominator bug in §4.
- **The census** (a script outside the tree; seed cas062): lines built from a known g, so every candidate is exact: LN(A)
  = LN(B) with A = B + g, LN(A)+LN(B)=LN(C) with C = AB - g, LN(A)+LN(B)=0, k×LN(A)=LN(C), LN(A)-LN(B)=LN(C), LN(A)=0 and
  SQRT(A)=B, in LN and LOG, g a product of linear and quadratic factors (complex, real irrational, rational, repeated).
  A candidate is valid where every argument is nonzero and the typed line holds on the principal branch, decided twice:
  by the exact pairwise rule, and by cmath's phase sum (an exactly real value given 0 or π by its sign), which must
  agree; SQRT(A)=B by B's exact signs and cmath.sqrt. With the bit at 8,800 B, 16,384 B with the 192 B cap and 65,536 B
  each answer had to be SOLVED with exactly the valid roots, NO SOLUTION only where there are none, PARTIAL with only
  valid roots printed, or NO_ROOM. Without the bit, at those three and 16,384 B, every line had to print as 1.25.0's
  binary does; so did 300 more lines with the bit, 240 of them out of 062 (a LN kernel with complex t, EXP, ABS, the
  constant LN(-4)) and 60 two-surd sums SQRT(X+c)+SQRT(X+b)=c, which 062 may move and none did. First shape, 1,400 lines: 4,200 judged answers, 0 failures, the two judges
  never apart; 5,600 runs without the bit and 1,200 runs of those 300, all as 1.25.0. Second shape, 2,400 lines with
  1,000 more whose g has an irreducible cubic factor (so SOLVED or NO SOLUTION would claim roots no one solved): 7,200
  answers, 0 failures; 3,378 exact, 2,181 PARTIAL, 180 NO SOLUTION over a cubic, all SQRT(A) equal to a negative
  number (no principal root is a negative real), 1,461 NO_ROOM (all at 8,800 B); 9,600 runs without the bit and the same
  1,200 runs of the 300, all as 1.25.0.

## 7. Not yet

- **The root kernel's complex t** (ruling 4 asked which): PARTIAL. A kernel t = SQRT(X) whose P(t) has complex roots
  counts them left and doesn't put X = t² back. A draft that did (principal t, X = t² in the field) moved eq_kern's
  frame, so it waits.
- **A LN kernel with complex t** (ruling 6): out. LN(X)^2+1=0 with the bit prints 1.25.0's NO SOLUTION, as the freeze
  asks, though X = EXP(±i) solves it on the principal branch (LN(EXP(i)) = i). Answering it needs EXP of a complex
  number, which is new text.
- **The constant LN(-4)** (ruling 6): UNDEFINED with the bit, as at 1.25.0.
- **Mixed LN and LOG, two bases**: undecided, PARTIAL (ruling 3).
- **EXP, ALOG and base powers**: real, as before; the complex exponential family (A331) is the next unit. Under the
  bit, EXP(2×X)+EXP(X)+1=0 prints 1.25.0's NO SOLUTION, though complex X solve it.
- **Biquadratic candidates**: PARTIAL (ruling 5).
- **Odd roots**: a power with an odd denominator (X^(1÷3)) carries no ≥ 0 condition, so the bit doesn't reach its
  line, which prints as at 1.25.0. With the bit, X^(2÷3)-X^(1÷3)+1=0 is NO SOLUTION, though X = -1 solves it on the
  principal branch ((-1)^(1÷3) = EXP(iπ÷3)). X^(1÷3)=-1 is rightly NO SOLUTION.
- **A root of an exponential**: SQRT(EXP(X)) reads as an exponential, so EXP(X)-SQRT(EXP(X))+1=0 stays real with the
  bit (NO SOLUTION, though complex X solve it); the exponential unit takes it.

## 8. Mutants

Thirty-two in scripts/mutants.py touch this unit: 27 new, and 5 of CAS 057's, 059's and 060's re-anchored onto the
lines it changed, each making the same kind of change as before. A first screen (two shards, 1.5 h) caught 23; three
didn't build (each left a variable or a function unused under -Werror) and six survived. The three were rewritten so
they build, and the survivors were each built as a CLI and compared with this build over 2,267 lines (eq-check's
classes, six seeds each): three differed on some line, which is now a row (ABS(2×X+5)=SQRT(X+2), SQRT(X+2)-SQRT(-X-6)=2,
and ABS(ABS(3×X+2)-2)=-3 at 8,800 B). The rescreen of those nine caught six. At this tree, 29 of the 32 are caught;
the new ones by tests/cxcheck_check.c (the four Arg-rule faults), tests/solve_test.c and work/062-examples.txt.

Three survive, each a guard no line reaches:

- **cx062-log-zero** (eq_cxlog's own test that an argument isn't 0 at a complex candidate) and **cx062-cxat-any**
  (eq_cxat's reading of a condition there). At a candidate, the line's product equals its other side, so where one LN
  or LOG argument is 0, another is too: the two share that factor, and canon cancels it before the solve
  (LN(X^2+1)=LN(X^3+X) is solved as LN(1÷X)=0, and X = ±i never become candidates). A typed denominator's 0 at a
  complex candidate is the tower's own denominator, which eq_twcx fails first (no value there). Neither mutant, nor
  both together, moved a line of the census's 2,400 or the 2,267 above. Reasoned for the general case, observed on
  those lines.
- **cx062-kern-left** (a SQRT kernel's complex t counted left under the bit when its P(t) is below degree 3). A SQRT
  line with a quadratic P(t) is answered by the tower first (X-SQRT(X)+1=0, one surd), so it never reaches eq_kern's
  count. The kernel itself is reached when the tower can't read the line: over an exponential SQRT(EXP(X)) reads as
  an exponential (real, §7), over LN the line is refused (NOT_POLYNOMIAL), and an odd root doesn't set the bit. No
  line tried reaches it. It stays, so that a SQRT kernel under the bit can't say NO SOLUTION over roots it didn't read.
