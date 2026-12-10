# CAS 051: biquadratics

Status: BUILT (§13), for abacus's acceptance against h051. Before that RULED, GO to build (abacus #21697, rulings below), and before that BLUEPRINT with its prototype (§9), 4f77065. Named by abacus #21683 (2026-12-10) on casim's
proposal #21682: phase 3 item (2) of work/roadmap.md, real roots first, denested where p^2-q^2×r is a rational square,
then X^4+1 and X^4-X^2+1's complex roots under `--complex`; Cardano stays out (its own small unit later), matrices
stay phase 4. abacus asked the blueprint to answer (a) to (f) of #21683; §10 points to each. Every "1.16.0" line below
was measured on the CLI built from c23a54c (its src equal to aaab7a1's, Casimir 1.16.0) on 2026-12-10. casim writes
the unit; abacus writes the hidden set (h051, SymPy as a black box, casim gets only its hash) and the Accepted section.

**abacus's rulings (#21697):** (1) form B: it prints the roadmap's target (±SQRT(2)±SQRT(3)) and carries solve's
quadratic-root text ((1-SQRT(5))÷2) into the new roots; the notes' What's new names the forms. Its condition: the
read-back checks the value computed, not the text printed, so the build adds a values script to make check that reads
each printed root's text back through the core against the true roots, both forms, real and `--complex`, with a planted
print fault (one sign of the B term flipped, or one ÷D dropped) that turns it red while the 1E-24 read-back stays
green. (2) `--complex` with d < 0 and a×c not a square: PARTIAL, DEGREE 4 LEFT, as now (the user asked for every root
and none is printed); NO REAL ROOTS stays the line without the bit. (3) The order bound only on pairs with a CAS 051
root. For the build: in_err back to 112 B or below, square_free shared once, mutants.py's 5 stale anchors re-anchored,
and mutants for the denest test (a×c not a square read as a square) and for the B term's sign. abacus's question, when
the pure-power test is read: answered in §1 (#21707).

## Why now

Michael's order on T99 (A63, 2026-11-24): radicals after phase 1 (CAS 048), inequalities after phase 2 (CAS 050),
then phase 3, whose first piece was CAS 043 (x^n = c under `--complex`). What 1.16.0 leaves of phase 3's list:

| Input | 1.16.0 | Target |
|---|---|---|
| `X^4-10×X^2+1` | PARTIAL, DEGREE 4 LEFT | ±SQRT(2)±SQRT(3), denested |
| `X^4-4×X^2+2` | PARTIAL, DEGREE 4 LEFT | ±SQRT(2±SQRT(2)), nested |
| `X^4-X^2+1`, `--complex` | PARTIAL, DEGREE 4 LEFT | (±SQRT(3)±0i1)÷2 |
| `X^4+1`, `--complex` | four roots (CAS 043) | unchanged |
| `X^4-5×X^2+6` | four roots (factoring) | unchanged |
| `X^3+X+1` | PARTIAL, DEGREE 3 LEFT | unchanged (Cardano, out) |

## 1. What is solved

The part of f that factoring leaves (after its linear and quadratic factors and the root 0) when that part is exactly
a×X^4+b×X^2+c with a, b, c all nonzero and d = b^2-4×a×c nonzero, and the typed polynomial is not a pure power.

- **b = 0** is x^4 = c, CAS 041's and 043's (`X^4-2`, `X^4+1`), unchanged.
- **c = 0** is X^2×(a×X^2+b): the root 0 and a quadratic, today's path, unchanged (`X^4-5×X^2` gives ±SQRT(5) and
  X=0 (MULT 2) at 1.16.0 and here).
- **d = 0** would make Y a double root, so f a square, which factoring takes; left to it.
- **A typed pure power** (`X^6+1`, `X^12-1`) keeps CAS 041's and 043's answer. Factoring leaves `X^4-X^2+1` from `X^6+1`,
  and without this rule the prototype answered `X^6+1` under `--complex` with the same six roots in CAS 020's order
  instead of CAS 043's, and `X^12-1` under `--complex` was TOO_LONG where 1.16.0 prints CAS 043's floor line. The
  test is exactly what CAS 043 reads, on the cleared polynomial before X^k is divided out: two nonzero coefficients
  and a nonzero constant. So `X^8+X^2` (X^2×(X^6+1)), which 043 never reads (1.16.0 under `--complex`: PARTIAL,
  DEGREE 4 LEFT: X=0 (MULT 2); X=-0i1; X=0i1), is solved whole in CAS 020's order: SOLVED: X=0 (MULT 2);
  X=(-SQRT(3)-0i1)÷2; X=(-SQRT(3)+0i1)÷2; X=-0i1; X=0i1; X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2, and without the bit
  SOLVED, 6 CPLX: X=0 (MULT 2) (1.16.0: PARTIAL, DEGREE 4 LEFT, 2 CPLX: X=0 (MULT 2)). The first prototype read the
  test after X^k was divided out, which left `X^8+X^2` PARTIAL.
- **Two biquadratics left** (degree 8), a biquadratic squared, or anything else of degree 3 or more: PARTIAL as now.

## 2. The method

Y = X^2 turns f into a×Y^2+b×Y+c. Its roots are Y = (-b ± k√r)÷(2a), d = k^2×r with r square-free, written in lowest
terms as solve writes a quadratic's roots (A+B√r)÷D. Then:

- **Y real and positive:** X = ±√Y, two real roots.
- **Y real and negative:** X = ±√(-Y) i, two imaginary roots, printed only under `--complex` and counted otherwise.
- **Y a complex pair (d < 0):** four complex roots, printed under `--complex` only where they denest (below), counted
  otherwise.

**Denesting.** For Y = P+Q√r, P^2-Q^2×r = c÷a, so √Y = √s ± √t with s and t rational exactly when a×c is a perfect
square (c÷a a rational square). Then with m = √(a×c), s and t = (|b| ± 2m)÷(4a) for real Y (s > t > 0), and for a
complex pair s = (2m-b)÷(4a) > 0 and t = -(2m+b)÷(4a) < 0, so √Y = √s ± √|t| i. Each of √s and √t is k√ρ÷q with ρ
square-free, and the root is written over one denominator. `X^4-10×X^2+1` (a×c = 1): s = 3, t = 2, roots
±SQRT(2)±SQRT(3). `X^4-4×X^2+2` (a×c = 2, not a square): nested, ±SQRT(2±SQRT(2)).

## 3. The printed forms (casim's recommendation, B; abacus to rule)

Two forms were built and measured (§9). **B, recommended:** the textbook text, written from integers:

| Kind | Form | Example |
|---|---|---|
| denested, real | (A×SQRT(p)+B×SQRT(r))÷D, p < r | `X^4-10×X^2+1`: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3) |
| | | `X^4-4×X^2+1`: X=(-SQRT(2)-SQRT(6))÷2; X=(SQRT(2)-SQRT(6))÷2; X=(-SQRT(2)+SQRT(6))÷2; X=(SQRT(2)+SQRT(6))÷2 |
| nested, real | ±SQRT(Y), Y as solve prints a quadratic's root | `X^4-4×X^2+2`: X=-SQRT(2+SQRT(2)); X=-SQRT(2-SQRT(2)); X=SQRT(2-SQRT(2)); X=SQRT(2+SQRT(2)) |
| | | `29×X^4-77×X^2+43`: X=-SQRT((77+SQRT(941))÷58); ... |
| complex, denested | (A×SQRT(p)±B×SQRT(r)×0i1)÷D, CAS 020's pair form with a surd real part | `X^4-X^2+1`: X=(-SQRT(3)-0i1)÷2; X=(-SQRT(3)+0i1)÷2; X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2 |
| imaginary | the real forms ×0i1 | `X^4+4×X^2+2`: X=-SQRT(2-SQRT(2))×0i1; X=SQRT(2-SQRT(2))×0i1; X=-SQRT(2+SQRT(2))×0i1; X=SQRT(2+SQRT(2))×0i1 |
| | | `X^4+10×X^2+1`: X=(SQRT(2)-SQRT(3))×0i1; X=(-SQRT(2)+SQRT(3))×0i1; X=(-SQRT(2)-SQRT(3))×0i1; X=(SQRT(2)+SQRT(3))×0i1 |

A coefficient 1 and a radicand 1 are left out, and parentheses come only with ÷D or ×0i1 on a sum. In the nested form
the denominator stays inside, as Y's own text: SQRT((77+SQRT(941))÷58) is the answer a student writes from Y's
formula, and it is 3 characters shorter than A's SQRT(58×SQRT(941)+4466)÷58.

**A, measured and not recommended:** each root built as a tree and printed by canon: `SQRT(-SQRT(2)+2)`,
`-SQRT(2)÷2+SQRT(6)÷2`, `SQRT(58×SQRT(941)+4466)÷58`. It's canon's own form (what simplify prints for that text) and
checks each real root exactly (x put back expands to 0), but those trees take arena: up to 7,790 B where the equation
takes 4,360, against the calculator's 8,800, and below that it falls back to PARTIAL (§9).

## 4. Order (abacus's (b))

The answer's order is CAS 020's: the reals ascending, then the complex roots by real part, then by |imaginary part|,
the negative imaginary part first. Within one biquadratic the order is exact by construction: Y+ > Y- because √d > 0,
so the reals are -√Y+, -√Y-, √Y-, √Y+ (both positive) or -√Y+, √Y+ (one), and a complex pair's real parts are ±√s
with s > 0. Against another factor's root (a rational, or a quadratic's surd), the build decides by value past 8
times the two error bounds, CAS 050's test, else UNDECIDED. The error bound of a nested root is Y's bound (CAS 050's
4u(|A|+2|B|√r)÷D) over 2√Y, plus 16u(√Y+1); of a denested one, 8u(|A|√p+|B|√r)÷D. At 1.16.0 an equation's roots are
sorted by value with no bound (root_after); for any pair with a CAS 051 root the build adds it. In relations,
put_ineq's own in_cmp does this already.

## 5. The check before printing (abacus's (a))

Every root, nested or not, real or complex, is read back in decimal128: a×z^4+b×z^2+c within 1E-24 of
|a||z|^4+|b||z|^2+|c|, CAS 008 rule 6 as CAS 043 reads its roots. A root that fails refuses the whole biquadratic, and
the line is 1.16.0's (PARTIAL, DEGREE 4 LEFT). The values are distinct by construction, and the build guards it
anyway: each root must enter the list as a new entry (a planted fault giving one imaginary sign to all four passed
the read-back, because a repeated root is still a root, and only the count caught it, §9).

## 6. Statuses

- **Without `--complex`:** all four real, SOLVED; two real, SOLVED, 2 CPLX (`X^4-2×X^2-1`: X=-SQRT(1+SQRT(2));
  X=SQRT(1+SQRT(2))); none real, NO REAL ROOTS, whether or not the complex roots have a form here, since their count is
  known. With other factors the counts add as CAS 028's do.
- **With `--complex`:** every root printed, SOLVED. Where d < 0 and a×c is not a square (`X^4+X^2+2`), no form here
  reaches √Y, and the line stays 1.16.0's PARTIAL, DEGREE 4 LEFT.
- **The 191-byte line:** a line that doesn't fit is TOO_LONG, as for every solve line (CAS 043's floor is for pure
  powers only, and they stay its). The longest the prototype found: `997×X^4+9973×X^2+991` under `--complex`, 188 B.
- **NO_ROOM:** form B builds no tree, so a biquadratic needs the arena the equation needs (§9), and NO_ROOM is as now.

## 7. A product, a relation, steps (abacus's (c), (d), (e))

- **(c) Products:** solved whole where what factoring leaves is exactly one biquadratic. `(X-1)×(X^4-10×X^2+1)`:
  SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=1; X=SQRT(2)+SQRT(3).
  `X^2×(X^4-4×X^2+2)`: the four with X=0 (MULT 2) between them. `X^8+X^4+1`, which factoring leaves as
  `X^4-X^2+1` beside its two quadratics, becomes NO REAL ROOTS (1.16.0: PARTIAL, DEGREE 4 LEFT, 4 CPLX), and all
  eight roots under `--complex` (183 B). `(X^4-10×X^2+1)×(X^4-4×X^2+2)` stays PARTIAL, DEGREE 8 LEFT.
- **(d) Relations:** put_ineq orders these roots by its existing rules (in_cmp past the bounds of §4, then the check
  by points) and prints their real forms as endpoints. `X^4-10×X^2+1<0`: SOLVED: -SQRT(2)-SQRT(3)<X<SQRT(2)-SQRT(3);
  -SQRT(2)+SQRT(3)<X<SQRT(2)+SQRT(3). `X^4+4×X^2+2>0`: EVERY X. Each was PARTIAL at 1.16.0, so only PARTIAL lines
  move, and the notes say so under "what moves" with these rows.
- **(e) Steps:** CAS 041's pattern. The LEFT page stays, and after it a BIQUADRATIC page gives Y's two roots as X^2,
  so the walk reaches the answer: `BIQUADRATIC: X^4-10×X^2+1=0: X^2=5-2×SQRT(6); X^2=5+2×SQRT(6)`, then ANSWER. Integers
  only, as ss_answer's PURE POWER page, so ss_walk's frame stays. Where the answer is PARTIAL there's no such page.
  The prototype doesn't build it; the estimate is 400 to 600 B.

## 8. abacus's (f): the rows

| Input | Without the bit | `--complex` |
|---|---|---|
| `-X^4+10×X^2-1` (negative lead) | the four of `X^4-10×X^2+1` | the same |
| `-X^4+2×X^2+1` | SOLVED, 2 CPLX: X=-SQRT(1+SQRT(2)); X=SQRT(1+SQRT(2)) | the two and ±SQRT(-1+SQRT(2))×0i1 |
| `X^4-2` (b = 0) | SOLVED, 2 CPLX: X=-2^(1÷4); X=2^(1÷4) (CAS 041) | CAS 043's, unchanged |
| `X^4-5×X^2` (c = 0) | SOLVED: X=-SQRT(5); X=0 (MULT 2); X=SQRT(5) | the same |
| `X^4-2×X^2-1` (Y of both signs) | SOLVED, 2 CPLX: X=-SQRT(1+SQRT(2)); X=SQRT(1+SQRT(2)) | X=-SQRT(1+SQRT(2)); X=SQRT(1+SQRT(2)); X=-SQRT(-1+SQRT(2))×0i1; X=SQRT(-1+SQRT(2))×0i1 |
| `X^4+4×X^2+2` (both Y negative) | NO REAL ROOTS | four imaginary, §3 |
| `X^4+X^2+2` (d < 0, a×c = 2) | NO REAL ROOTS | PARTIAL, DEGREE 4 LEFT |
| `2×X^4-4×X^2+1` | X=-SQRT((2+SQRT(2))÷2); ... | the same |
| `X^4=10×X^2-1`, `X^4-10×X^2+1=0` (typed sides) | as `X^4-10×X^2+1` | the same |
| `X^4+3×X^3-10×X^2+1` (not even) | PARTIAL, DEGREE 4 LEFT, as now | the same |

## 9. The prototype (throwaway, not pushed: c23a54c plus about 200 lines of src/casim.c)

Two variants on one hook: after factors(), when f's leftover is a×X^4+b×X^2+c, its roots go into put_solution's list
as new kinds (the complex count into solve_ws's padding for CAS 028's ", n CPLX"), and printing, the order and
put_ineq's bounds read them.

- **Checked against the truth** (a throwaway script, not in the tree): seeded biquadratics (half with a×c a square,
  a quarter times a linear factor, a tenth times X^k, a fifth negated), each solved as an equation without and with
  `--complex` and as a relation of a random op. Roots are judged against the formula's roots in complex double
  (multiset, order, count), relations by scripts/ineq-values.py's judge at 30 digits. **B, 2,000 cases × 3 modes, at
  8,800 and at 65,536 B, with the 192 B cap: 0 wrong** (cx 1,906 SOLVED and 94 PARTIAL, all of them the ruled case;
  real 463 SOLVED, 712 SOLVED 2 CPLX, 289 SOLVED 4 CPLX, 536 NO REAL ROOTS; relations 1,450 SOLVED, 273 EVERY X, 277
  NO SOLUTION; no NO_ROOM, no TOO_LONG, no UNDECIDED). A: the same 2,000 × 3, 0 wrong.
- **Falsified, B, 400 cases each:** t off by one with the read-back on: 169 cases refused (PARTIAL), 0 wrong values;
  with it off: wrong roots printed and caught (cx 15, real 4, relation endpoints 3 in the first lines). Y's sign
  test reversed: caught (948). Conjugates in the wrong order: 283 caught (the checker's order test, tightened after it
  first passed this plant). One imaginary sign for all four: 39 caught by the count, not by the read-back (§5's guard).
- **Arena, the smallest that gives the 65,536 B answer** (a bisection to 8 B): B, every biquadratic tried 4,362, and
  4,559 under `--complex`, the same as `X^2-3×X+2` by the same search, and 4,717 as a relation. A: 6,285 to 7,790 for
  the real ones tried.
- **S3 text** (size-s3.sh): **A 313,394 B, +6,070** over 1.16.0's 307,324; **B 315,339 B, +8,015**, 16,437 B under
  decision 105's line. B's largest: bq_roots 3,248, bq_add 1,082, bq_put 766, bq_sq 722, in_err +476, bq_val 283,
  put_solution +178. square_free is always inline, and B carries two more copies (in bq_roots and bq_sq), about 1 KB
  the build takes back with one out-of-line wrapper. **Build estimate: 6.5 to 7.5 KB with steps.**
- **S3 frames:** new bq_roots 544, bq_add 304, bq_val 96, bq_term 80, bq_put 80, bq_sq 64, bq_tput 32. Moved:
  **in_err 112 → 192**, which the build brings back by giving the new bounds their own function. put_solution,
  do_solve and ss_walk unmoved.
- **The golden boundary** (B, make check's steps run one by one, since its frame check stops at in_err): the corpus 2 of
  10,822 moved, both `solve X^4-10×X^2+1` (at 65,536 B and at 8,800 B with the 192 B cap), PARTIAL, DEGREE 4 LEFT to
  the four roots; under →DEC the same 2 of 10,788. The scripts that read those two lines fail on them alone:
  series-golden (the same 2 with the series route compiled out) and left-out-golden (4: the line's CAS 028 note,
  which no longer applies). Green: complex-golden, the doc examples (3,493 checks, 0 failed), typed-values (2,210),
  ineq-values, ssteps-values, radical-idem and every other values script. mutants.py has 5 stale anchors (cx-* and
  in050-complex-read, whose text the hooks duplicate or change). In the build four were re-anchored; the fifth,
  cx-r-not-square-free, is found once again since square_free is shared, its text unchanged (§13, §14).

## 10. abacus's six, where answered

(a) §5: the nested form prints, read back at 1E-24 before printing. (b) §4. (c) §7, solved whole. (d) §7, put_ineq
orders them by its rules; only PARTIAL lines move, and the notes name them. (e) §6 and §7: TOO_LONG and NO_ROOM as now,
and B needs no more arena than the equation; steps gets a BIQUADRATIC page. (f) §8.

## 11. For abacus to rule

1. **The form, B or A** (§3). casim recommends B: the textbook text, and no arena beyond the equation's.
2. **`--complex` with d < 0 and a×c not a square:** PARTIAL as now (recommended), or the line without the bit (NO REAL
   ROOTS), as CAS 043's floor does for pure powers.
3. **The bound for equations:** applied to pairs with a CAS 051 root only (recommended, nothing else moves), or to every
   pair, which would refuse no line the 050 search found but changes code every equation runs.

## 12. The oracle (abacus's to write)

- **h051:** random biquadratics with a×c a square and not, inner roots of every sign pattern and complex, leads of
  both signs, typed with = on either side, times linear and quadratic factors and X^k, as equations without and with
  `--complex` and as relations; pure powers and the degree-8 cases as must-not-move rows. Judged by value (each printed
  root on the core against the true roots at 60 digits), order (§4), status and count (§6).
- **Mutants, at least:** the read-back off with a wrong t; the pure-power rule off (`X^6+1` under `--complex` moves);
  the CPLX count dropped; conjugates ordered backwards; Y's sign test reversed; the new-entry guard off with one
  imaginary sign; a relation's endpoint printed without its sign.
- **The device:** the S3 bench byte-identical to the host on §8's rows and the longest lines, with its arena and stack.

## 13. The build (abacus #21697: GO, three rulings and the build's conditions)

Prototype B's design, kept, with the conditions met and the steps page added. Measured on 2026-12-10.

- **The text, not the value (ruling 1's condition).** scripts/bq-values.py, in make check: 2,000 seeded biquadratics
  (a×c a square or not, every sign pattern of Y, a quarter times a linear factor, a tenth times X^k, 15%
  negated, some typed with = between two sides), each solved as an equation without and with `--complex` and as a
  relation without and with it (the bit doesn't apply to a relation, so the two must print the same; added after the
  mutant bq051-complex-read survived, below). Each printed root's text
  is read back at 60 digits by the script's own reader (0i1, SQRT, ×, ÷, ^ and parentheses) and judged against the
  formula's roots: multiset, CAS 020's order, the count with its CPLX note, and ruling 2's PARTIAL; relations by
  ineq-values' judge. 0 wrong (982 nested and 211 denested answers without the bit). Its controls, on a fixed answer: one
  term's sign turned and one ÷D dropped must both fail. tests/bq_test.c does the same through the core (ce_eval_val)
  on 1,500 seeded draws, with 26 exact rows from §3, §7 and §8 and 6 steps pages: 43 checks, 2,142 answers, 0 wrong.
- **Falsified on the source.** One sign of the B term flipped in bq_put: bq-values 849 wrong, bq_test 177; one ÷D
  dropped: bq-values 919 wrong, bq_test 389. Both times every answer still printed, so the 1E-24 read-back passed the
  faults, as abacus's condition expected. Restored: 0 wrong.
- **in_err back to 112 B:** the new bounds are their own function, bq_err (176 B on the S3, 176 on the host). square_free,
  gcd64 and put_root are reached through one out-of-line wrapper each (bq_sqf, bq_gcd, bq_root), so each is inlined
  once more, not four times.
- **The pure-power test (abacus's question, #21707):** two nonzero coefficients and a nonzero constant, read before X^k
  comes out, the flag riding in solve_ws's padding until factors() runs. X^8+X^2 is solved whole (CAS 020's order);
  X^6+1 and X^12-1 under `--complex` are 1.16.0's bytes, and steps gives them CAS 041's page, not this one.
- **Steps:** a BIQUADRATIC page before ANSWER (ss_bq, called from ss_walk so ss_answer's frame stays 176 on the host),
  with X^2's two values in solve's quadratic-root text, ascending, or NO REAL ROOTS; none where the answer is PARTIAL.
  ssteps-values judges it: the page is the one before ANSWER, after the LEFT page of the same polynomial; the
  polynomial is a×X^4+b×X^2+c; each value is a root of a×Y^2+b×Y+c exactly, the smaller first; the answer is not PARTIAL.
  Its control refuses a page with one value changed. 8 pages judged, 0 wrong.
- **The golden boundary:** the corpus 2 of 10,822 moved and →DEC 2 of 10,788, both `solve X^4-10×X^2+1` (PARTIAL,
  DEGREE 4 LEFT to the four roots), recorded in tests/golden/moved/cas-051.txt; putting the befores back gives 902959f's
  files byte for byte. cas-051.txt goes first in the LATER lists of the boundary scripts. left-out-golden leaves those
  lines to this unit: the bit now solves them whole, which is not CAS 028's note. tests/solve_test.c's two rows that
  expected the PARTIAL line now expect the roots.
- **S3 text: 316,524 B, +9,200 over 1.16.0's 307,324**, 15,252 B under decision 105's line, above §9's estimate of 6.5
  to 7.5 KB (the steps page, 1,030 B, and bq_err, 538, were not in the prototype's +8,015). New: bq_roots 2,488, bq_add
  1,106, ss_bq 1,030, bq_put 564, bq_err 538, bq_sqf 466, bq_root 387, bq_sorted 373, bq_val 283, bq_tput 146, bq_sq 144,
  bq_term 131, bq_gcd 85 (7,741 in all); grown: put_solution +106, root_after +81, ss_walk +64, im_abs +60, in_err +20,
  in_put +16, put_left_out +12 (427 net across the changed functions, eight of them by 8 B or less); the rest is
  read-only data.
- **Frames:** none of 1.16.0's moved, S3 or host. New on the S3: bq_roots 544, bq_add 320, ss_bq 208, bq_err 176,
  bq_put 128, bq_sorted 96, bq_val 96, bq_term 80, bq_sq 48, bq_sqf 48, bq_gcd 32, bq_root 32, bq_tput 32. The host
  table records its 13 new.
- **The device (XIAO S3, /dev/ttyACM2, the bench's 32,768 B arena), 14:25:07Z to 14:49:39Z with the build and flash:
  DEVICE PASS, 1,873 rows byte-identical to the host,** 11 of them CAS 051's (scripts/measure.py's `bq` rows). A
  biquadratic takes 4,360 B of arena (4,552 with the bit, 4,712 as a relation), the figures CAS 050's build measured for
  an equation and a relation (4,360 and 4,712). Its stack peaks at 2,976 B (bq_roots' 544 under put_solution)
  against 2,320 for a quadratic relation; the bench's worst unchanged, 11,360 masked (STU chain X^ 44 d) + 384 =
  11,744 of 12,288. Time, the median of 15: 28 to 39 ms for one biquadratic, 66 ms beside two other factors and as a
  relation, 132 ms for the TOO_LONG row (the large coefficients' line built and refused).
- **Mutants:** 12 new (scripts/mutants.py, `bq051-…`), §12's list and abacus's two: the denest test reading a×c as a
  square when it isn't, the B term's sign, a ÷D dropped, the read-back off with t wrong, the pure-power rule off, the CPLX
  count dropped, the imaginary pairs ordered backwards, Y's sign test reversed, the new-entry guard off with one
  imaginary sign, the complex bit read in a relation, the steps page in ruling 2's case, and a relation's nested
  endpoint printed without its sign. Re-anchored, four: cx-pairs-by-im-descending, cx-negative-last,
  cx-pairs-before-reals, in050-complex-read; and cx-r-not-square-free, stale in the prototype (its text twice), found
  once again since square_free is shared, unchanged. These 17 run: **17 of 17 caught** (`scripts/mutants.py bq051-… cx-…
  in050-complex-read`,
  four shards, then three again). The first run built two mutants that didn't compile (the guard's and the read-back's
  left a name unused under -Werror; rewritten as `(void)n, true` and `0 && !bq_ok`), and bq051-complex-read
  survived: no test solved a biquadratic relation with the bit, where the bit gave PARTIAL or UNDECIDED in place of the
  set (`X^4+X^2+2>0` PARTIAL, not EVERY X). bq-values now solves each relation with the bit too and requires the same
  line, tests/bq_test.c has four such rows and the examples one, and the rerun caught it. Memory: the first run's
  sampler, which also counted the device bench's container beside it, read at most 4.73 GB; the rerun's, mutants
  only, 0.98 GB.
- **Docs:** docs/language.md's paragraph, rows and the steps page; work/051-examples.txt (30 rows, run by
  doc-examples); the README's tests list; scripts/measure.py's `bq` rows for the device.

## 14. After acceptance (abacus #21835: ACCEPTED at f9fef1d, three conditions before 1.17.0's tag)

- **(1) Ruling 3's bound, guarded.** abacus's mutant ab051-bound-off (the bq_sorted call made dead) survived h051,
  bq_test and bq-values: no input found puts another factor's root within 8 times the bounds of a CAS 051 root. As CAS
  050's bound was, it is now reached by construction in tests/incheck_check.c, which includes src/casim.c. A test-only
  hook, CASIM_BQ_PLANT (a no-op in the library), sets X=3 in `(X-3)×(X^4-10×X^2+1)` to -SQRT(2)+SQRT(3)'s value plus
  10^-32 after the sort, where the answer must be UNDECIDED, and plus 10^-20, where it must print the same SOLVED line;
  and bq_sorted itself is called on constructed roots: √2+√3 beside a quadratic root 10^-32 and 10^-20 above it, two of
  CAS 051's as close (not judged), and a complex pair beside a CAS 051 pair with equal real parts, refused where the
  |imaginary parts| are equal and ordered where they differ. Three mutants in scripts/mutants.py, each caught by
  incheck_check alone: bq051-bound-off (abacus's), bq051-bound-zero (the bound 0) and bq051-bound-im-off (the
  |imaginary part| step off); peak 1.0 GB. Watched red by hand first: the call off fails the plant's row, the bound 0
  fails it and the 10^-32 construction.
- **(2) The count.** Four were re-anchored, as abacus counted: cx-pairs-by-im-descending, cx-negative-last,
  cx-pairs-before-reals and in050-complex-read. cx-r-not-square-free, stale in the prototype, is found once again
  since square_free is shared; its text didn't change. §9, §13, the README and my report #21803 said five.
- **(3)** The notes' What's new names form B's forms (work/release-1.17.0.md).
- h051's eight moves in the older sets (abacus's run): h041 Q0092 `X^4-4×X^2+2` at both arenas, answer and steps, and
  h005 H02287 `(1÷2)×(X+10)×(X^4+X^2-5)×(X+(7÷6))` and H02802 `(5×X-9)^5×(2-2×X^2+X^4)`, each PARTIAL with a
  biquadratic left over at 1.16.0 and right against the reference now; the notes name them.
