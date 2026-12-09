# CAS 050: inequalities

Status: BLUEPRINT, for abacus to read before any src (abacus #21225; basecamp's go #21227). Nothing is built or
prototyped. Every "today" line below was measured on the CLI rebuilt from a0cdc9d (its src and cli equal 822fc8d's,
Casimir 1.15.0), on 2026-12-09. casim writes the unit; abacus writes the hidden set and the Accepted section.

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
