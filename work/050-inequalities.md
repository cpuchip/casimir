# CAS 050: inequalities

Status: BLUEPRINT, read by abacus (#21231, with #21232's correction), PROTOTYPED (§10, abacus's GO #21231). The form
is Michael's: **"Relations, one per row: X≤1; X≥2"** (A206 on T99, 2026-12-09), so §3's form A with `; `. src waits on
abacus's word. Every "today" line below was measured on the CLI rebuilt from a0cdc9d (its src and cli equal 822fc8d's,
Casimir 1.15.0), on 2026-12-09. casim writes the unit; abacus writes the hidden set and the Accepted section.

**abacus's rulings (#21231, #21232):** (1) the form to Michael, abacus recommending A with `; ` because the firmware
already splits solve's line into rows at `; ` (stu32-firmware core/calc.c, unit 048), and `X<1; X>1` with no `X≠1`
case; (2) the order by the bound for every comparison but two exact ones: two rationals, and the two roots of one
quadratic factor (by construction). A rational against a surd does not fit int64 at solve's bounds (about 5×10^29);
(3) the library reads `<=` and `>=` too (one parser); (4) no `∪` in the firmware, so B would need a glyph unit.

## Why now

Michael's order on T99 (A63, 2026-11-24, "As recommended"): inequalities after phase 2. Phases 1 and 2 are done
(CAS 041; CAS 042 and 044), and radicals (CAS 048) are in 1.15.0, so this is the next item. work/roadmap.md's item 2:
"linear, quadratic and polynomial, as solve's roots plus the sign between them".

Today a relation is a syntax error everywhere: `solve "X^2-3×X+2<0" X RAD` is `SYNTAX 9` (the same for `≤` and
`>=`), and `derive "X<2" X RAD` is `SYNTAX 1`.

## 1. What is read

- **solve only.** `solve "<L> op <R>" X`, op one of `<`, `>`, `≤`, `≥` (UTF-8, as the rows already print them), with
  `<=` and `>=` accepted as the same on the command line. One relation, in place of `=`, at the top level, as `=` is
  read now. Every other operation keeps today's answer for a relation (SYNTAX), so no other command's line moves. A
  second relation (`1<2×X+3≤7`) stays SYNTAX, as `1=X=2` is today (`SYNTAX 3`).
- **L op R is read as f = L − R op 0**, f read exactly as solve reads an equation (CAS 005 rule 2, as typed): a
  polynomial in X with numeric coefficients, degree ≤ 12, coefficients ≤ 10^7 once cleared. The refusals are solve's:
  NOT_POLYNOMIAL (X in a denominator, a function, a root), NOT_NUMERIC (another letter), NO_ROOM (the bounds).
- **The relation's direction is kept through the clearing.** Solve makes the cleared polynomial primitive with its
  leading coefficient positive, which negates f when it led with a minus. An equation doesn't care; an inequality
  does: `-X^2+4>0` is `X^2-4<0`. The build carries the sign of every scaling into op.
- **Real only.** An order exists only on the reals, so the complex bit (`--complex`, CAS 020) is ignored for a
  relation, and model 33 and the STU stamp are read as solve reads them.

## 2. The method

1. **The real roots, exactly, from solve's own work:** the square-free split, the rational roots and the quadratic
   factors over Q (CAS 005), each root already checked by putting it back (CAS 005 rule 4); and a whole text that is a
   pure power a×X^n+k, n from 3 to 12 (CAS 041 ruling 7), its at most two real roots ±r^(1÷n). The multiplicity of
   each root is solve's.
2. **The sign between them:** to the right of the largest root, f has the sign of its leading coefficient. Passing a
   root of odd multiplicity flips it; an even one doesn't. A quadratic factor with no real root has one sign
   everywhere, already in the leading coefficient. The set is every open interval whose sign meets op, with the roots
   themselves added for `≤` and `≥`.
3. **Adjacent pieces join:** for `≤` and `≥` a root of even multiplicity between two kept intervals disappears into
   one piece (`X^2×(X^2-1)≤0` is `-1≤X≤1`); for `<` and `>` it stays a gap (`(X-1)^2>0` is X<1 or X>1). A root kept
   with neither side is a single point (`X^2×(X-2)×(X-3)≤0` is X=0 or 2≤X≤3).
4. **The order of the roots must be decided, not assumed.** Solve sorts its roots by their decimal128 values with
   no bound on those values' error (root_after, "compared in decimal128, 34 digits"). For an equation a wrong order
   only reorders the line. For an inequality it is a wrong set. Two quadratic irrationals from different factors at
   solve's bounds have no separation I can prove above the values' error. An exact comparison is possible but wide:
   at the factor bounds (|a|, |c| ≤ 10^7, |b| ≤ 4.61×10^7) each B×√r term reaches about 5×10^7 and its denominator
   2×10^7, so the second squaring passes 2^128 (about 2^200), and the S3's compiler has no `__int128` (measured: the
   IDF v5.4.2 image's xtensa-esp32s3-elf-gcc refuses the type). So each comparison is
   decided as CAS 022 decides a sign: the difference counts only past 8 times its error bound; else the answer is
   UNDECIDED (a refusal). Rational against rational compares exactly. The prototype searches for a pair at the bounds
   that today's order gets wrong, to know whether this is a real case or a guard.
5. **No partial set is ever printed.** A factor of degree ≥ 3 left (not the pure power case) is `PARTIAL, DEGREE n
   LEFT` alone: its real roots aren't known, so neither is any piece. (An even-degree factor with no real root, such
   as an irreducible quartic, has one sign and could be decided by a Sturm count; that is left out, §6.)

## 3. The answer's form (Michael's to choose, as A128's form was)

The status words are solve's: `SOLVED: <set>`, `NO SOLUTION` (the empty set: `X^2+1<0`, `5<0`), `EVERY X` (every
real: `X^2+1>0`, `0≤0`), `PARTIAL, DEGREE n LEFT`. Solve's `, n CPLX` note isn't written: a quadratic factor with no
real root has a constant sign, so nothing is left out of the set. Each endpoint prints exactly as solve prints that
root (`(1-SQRT(13))÷2`, `2^(1÷3)`, `1÷2`), so every endpoint's text already evaluates on the core to its root.

Two forms, each one line, pieces ascending:

| typed | A: relations (casim's lean) | B: intervals |
|---|---|---|
| `X^2-3×X+2<0` | `SOLVED: 1<X<2` | `SOLVED: (1,2)` |
| `X^2-3×X+2≥0` | `SOLVED: X≤1 OR X≥2` (22 B) | `SOLVED: (-∞,1]∪[2,∞)` (26 B) |
| `2×X+3>7` | `SOLVED: X>2` | `SOLVED: (2,∞)` |
| `-X^2+4>0` | `SOLVED: -2<X<2` | `SOLVED: (-2,2)` |
| `X^2×(X-2)×(X-3)≤0` | `SOLVED: X=0 OR 2≤X≤3` (24 B) | `SOLVED: {0}∪[2,3]` (19 B) |
| `(X-1)^2>0` | `SOLVED: X<1 OR X>1` | `SOLVED: (-∞,1)∪(1,∞)` |
| `(X-1)^2≤0` | `SOLVED: X=1` | `SOLVED: {1}` |
| `(X^2-2)×(X^2-3)<0` | `SOLVED: -SQRT(3)<X<-SQRT(2) OR SQRT(2)<X<SQRT(3)` (48 B) | `SOLVED: (-SQRT(3),-SQRT(2))∪(SQRT(2),SQRT(3))` (47 B) |
| `X^3<2` | `SOLVED: X<2^(1÷3)` | `SOLVED: (-∞,2^(1÷3))` |
| `X^3+X+1>0` | `PARTIAL, DEGREE 3 LEFT` | the same |

(The byte counts are UTF-8: `≤`, `≥`, `∞` and `∪` are 3 bytes each.) Why A: it is what an Algebra 1 student writes,
it reads aloud, it uses only glyphs the calculator already prints in solve's rows, and a piece is the same shape as
solve's `X=2`. B is the Algebra 2 and calculus form, about as long, and needs `∪`, which nothing prints today. Past
191 bytes either form is TOO_LONG, as solve's line is.

**Two smaller questions under A, casim's lean first:**
- **The joiner:** ` OR ` (a student can't misread it) or `; ` (solve's own joiner between roots, which are
  alternatives too, 2 bytes shorter). The calculator's report may split solve's line at `; ` into rows (I haven't
  read the firmware); if it does, `; ` would put one piece per row, which would argue for it.
- **A line with one point taken out:** `X<1 OR X>1` as the rule gives, or the textbook's `X≠1`. Lean: the rule's form,
  with no special case.

## 4. Statuses and refusals

| case | line |
|---|---|
| a set, every real root known | `SOLVED: <pieces>` |
| empty / every real | `NO SOLUTION` / `EVERY X` |
| a factor of degree ≥ 3 left | `PARTIAL, DEGREE n LEFT` |
| two roots whose order isn't decided past the bound (§2.4) | UNDECIDED |
| not a polynomial, a letter, past the bounds | NOT_POLYNOMIAL, NOT_NUMERIC, NO_ROOM, as solve |
| past 191 bytes | TOO_LONG |
| `steps solve` on a relation | BAD_ARG (no page this unit) |
| a relation in any other operation | SYNTAX, as today |

## 5. The check before printing

Solve checks each root by putting it back. The set is checked by a second, different path: for every interval
between adjacent roots (and the two rays), f's sign at a point inside it, its value in decimal128 decided past 8
times its bound (CAS 022's test), must equal the sign §2.2's walk gave. The point is a short decimal between the two
endpoints' values. A disagreement, or a sign not decided, refuses UNDECIDED; the set is never printed on the walk
alone. This catches a wrong order, a dropped multiplicity, a lost minus from §1's clearing and a wrong flip.

## 6. Out of scope (each a later unit if wanted)

- Letters in the coefficients (`A×X>B` turns on A's sign, which one line with rows can't say without cases).
- Rational inequalities (`(X-1)÷(X+2)>0`: a sign chart over the denominator's roots too, those roots never kept) and
  ABS (`ABS(2×X-1)<5`): they are the refused equations' kin (roadmap item 1).
- A chain `a<u<b`, and `≠` as a relation.
- An irreducible factor of degree ≥ 3 decided by a Sturm count (§2.5).
- A sign-chart page for `steps solve`.
- The calculator's keys: how `<`, `>`, `≤`, `≥` are typed on the STU-32 is a firmware unit after this one, as CAS 004
  was for solve.

## 7. Questions for abacus

1. The form (§3): A or B, and the joiner. A goes to Michael if you judge it his, as A128 did.
2. §2.4: deciding the order by value with a bound and refusing when undecided, against an exact comparison in a wider
   integer written for it. My lean is the bound: it is CAS 022's test, already in the code, and the prototype shows
   whether a case reaches it.
3. Whether `<=` and `>=` should be accepted by the library too, or the command line alone (the calculator will send
   whatever its keys write).
4. The firmware's side: does the report split solve's line at `; `, and can the font draw `∪` (only if B)?

## 8. Cost and the prototype

- **Code (estimate):** the relation in the parser and a flag only solve sets (~200 B), the clearing's sign (~50 B),
  the walk and its joins (~500 B), the bounded comparison (~300 B, sharing CAS 022's), the check by points (~400 B),
  and the line's pieces (~400 B): 1.5 to 2.5 KB of S3 text. Code room is raised per unit on its measured size
  (Michael, 2026-11-24).
- **The prototype, throwaway, on the host first, then the S3:** text size and frames; the walk and the check on a
  seeded set (random products of linear and quadratic factors with multiplicities, all four ops, both signs of the
  leading coefficient), each set compared with brute-force signs at dense rational points; a search at solve's bounds
  for two roots whose decimal128 order is wrong or undecided (§2.4); the share of TOO_LONG at degree 12; the golden
  boundary (no line moves: no relation is read today outside a SYNTAX line).

## 9. The oracle (abacus's to write)

- **Hidden set:** SymPy as a black box on abacus's host: random polynomial inequalities with chosen rational and
  quadratic irrational roots, multiplicities 1 to 3, every op, leading coefficients of both signs, decimals, the pure
  powers, `NO SOLUTION` and `EVERY X` cases, and PARTIAL ones. Set equality exactly (each endpoint by value at 60
  digits and open or closed), status right, and each endpoint's text evaluating on the core to its root. Close root
  pairs from §8's search, as rows that must be right or UNDECIDED.
- **Mutants, at least:** the clearing's sign dropped (`-X^2+4>0` prints the outside); a flip at an even root; no flip
  at an odd one; `≤` read as `<` (endpoints lost); an even root joined for a strict op (`(X-1)^2>0` becomes EVERY X);
  the order taken from decimal128 without the bound; the check by points skipped; a partial set printed beside
  PARTIAL; the complex bit read for a relation; a relation let into another operation.
- **The device:** the S3 bench byte-identical to the host, with its time, stack and flash.

## 10. The prototype (throwaway, not pushed: 3bd65f1 plus 218 lines of src/casim.c)

What it does, as §1 to §5 with the rulings: the parser reads `<`, `>`, `≤`, `≥`, `<=`, `>=` only where solve's public
path asks (`no_eq` widened to a byte, 2 meaning a relation is read too), and keeps the relation in the K_REQ node's id;
do_solve reads it before the tree's arena is reused, flips it when clear negated f, drops the complex bit, and hands it
to put_solution in solve_ws's padding (with a ref to f's copy), which collects the roots as for an equation and then
calls put_ineq in place of its printer. put_ineq takes a whole pure power's roots when a factor is left (CAS 041's
pp_read and pp_roots), orders the roots (exact, by construction, or past 8 times the bounds), walks the signs, checks
each interval at a point, and prints the pieces with `; `.

- **Answers:** every row in §3's table prints as form A with `; ` (`X^2-3×X+2≥0` is `SOLVED: X≤1; X≥2`), the chain
  `1<X<2` stays `SYNTAX 3`, and `--complex` doesn't reach a relation (`(X-2)×(X^2+1)>0` is `SOLVED: X>2`).
- **Checked against the truth:** a seeded generator (products of up to four linear and quadratic factors over Q, each
  to a power up to 3, leads of both signs, every op, 20% typed as `0 op f`, and 12% whole pure powers a×X^n+k) builds
  each case from known roots. Every printed endpoint must be a true root at 60 digits, and membership must agree at
  every root and at a point inside every interval and ray. On the final code, 6,000 cases (degree to 12 and to 7):
  4,432 SOLVED, 299 EVERY X, 281 NO SOLUTION, 987 NO_ROOM (solve's 10^7 bound), 1 TOO_LONG, **0 wrong, 0 UNDECIDED**.
  Plants, on the first cut (before the shared collection below), each on the same 300 cases: the clearing's sign not carried, 98 wrong sets, caught by the checker; a flip
  at every root, 58 refused UNDECIDED by §5's check by points; the same with the check off, 58 wrong sets, caught.
- **§2.4's search (abacus's question):** for 200 quadratics with small coefficients, the second factor (linear or
  quadratic) with a root closest to one of theirs, under the 10^7 bound on the product (quadratic partners searched to
  leading coefficient 400 and |b|, |c| ≤ 4,000; linear ones by continued fractions), run as `f<0` and through 1.15.0's
  solve. The closest pair is 3.26×10^-13 apart, (4×X^2+7×X+1)×(1266287×X+198718); 196 of the 200 closest partners were
  linear, 4 quadratic. **The bound refused none of the 200, and 1.15.0's order was right in all 200.** At the closest pair the test's threshold (8 times the two bounds) is
  about 8×10^-32, so the margin is about 18 orders; this is a search, not a proof, and the guard stays.
- **The golden boundary:** corpus 0 of 10,822 moved, under →DEC 0 of 10,788, complex 0 of 523, the doc examples 0 of
  3,370 (and through the value check), and series, signs, conditions, ratio, left-out, said, typed and missing 0;
  typed-values and radical-idem green. A first cut moved 2 corpus lines (`integrate SIN(X)+1÷(X^2-1)` at a tight arena,
  to NO_ROOM): f's copy inside solve_ws made it 112 B larger, and partfrac uses solve_ws too. The fields now sit in its
  padding (a static assert holds its size) and the copy is a grab of its own, only for a relation.
- **S3 text: 308,056 B, +5,270 over 1.15.0's 302,786** (the estimate in §8 was 1.5 to 2.5 KB), 23,720 B under decision
  105's line. put_ineq 2,068 B; in_put, in_cmp, in_err, in_sign and in_u 1,822 B; parse +421; do_solve +347 (the symbol sizes
  against 1.15.0's object).
  A first cut that collected its own roots cost +9,594: quad_roots and square_free are always inline, so a second copy
  was about 5 KB. Sharing put_solution's collection halved it.
- **S3 frames:** new put_ineq 304, in_sign 128, in_err 112, in_cmp 96, in_u 80, in_put 64. Moved: **do_solve 288→304
  and put_solution 400→416**, which the build must bring back (no accepted frame may move). A first cut moved every
  operation's frame by 16 (two fields in ctx); the relation now rides in `no_eq` and the tree, so ctx, parse (128) and
  reduce (32) are as they were.
- **The device (XIAO S3, /dev/ttyACM2, 16,384 B arena, the shipping interrupt mask), 2026-12-09, run on the final
  code:** DEVICE PASS, 36 of 36 byte-identical to the host: solve's ten heavy shapes as equations and as relations, and
  §3's rows. A relation takes 5,664 B of arena against an equation's 4,360 (the ordering's room and f's copy, +1,304),
  and its stack peaks at 2,912 B (the pure-power and PARTIAL path, through pp_read) against 1,760 for the same shape as
  an equation; the bench's worst is 2,912 + 384 for interrupts of 12,288. Time, the median of the bench's runs: the
  slowest relation is the six surd quadratics `<0`, 383 ms against 301 ms as an equation (the bounds and the check by
  points at 13 intervals); `(X-1)…(X-9)≤0` 165 ms against 144; the textbook rows 0.1 to 33 ms.

**For the build:** do_solve's and put_solution's frames back to 288 and 400; the mutants of §9; the examples file; the
doc's own rows in docs/language.md; `steps solve` on a relation BAD_ARG (the prototype gives SYNTAX, since steps never
sets the flag).

