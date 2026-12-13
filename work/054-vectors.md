# CAS 054: vectors of numbers (DOT, CROSS, NORM, PROJ)

Status: BUILT (§14), off 3a10c06 on abacus's src GO (#22825). Blueprint read by abacus at 12cba22 (#22779): §13's items 2, 4 and 6 ruled by abacus; items 1, 3 and 5 and §3's
bare row decided by Michael, "All four as recommended" (A233 on T99: abacus's note seq 197 and promotion seq 198, decided seq 200).
Named by abacus #22704 (2026-12-12), "CAS 054 =
(a), vectors of numbers in the matrix call", following A63's order on T99 ("vectors with phase 4", roadmap :96). casim
writes the unit; abacus writes the hidden set (h054, SymPy as the oracle, casim gets only its hash) and the Accepted
section. The prototype is off 2f14d23, whose src is 1.19.0's (e2ba73f); its diff is work/054-proto.diff.

**Michael's (A231 on T99: abacus's note seq 189 and promotion seq 190, decided seq 192):** "Raise the line 30 KiB (vectors, then
eigenvalues)". Decision 106 (abacus 313ab94), committed to scripts/size-s3.sh at 63baf13: the line is 362,496 B. The
ask came first because the prototype measured 1,537 B past decision 105's line (§12).

**abacus's (#22704), for this file:** (1) bytes first, measured against the room left, stopping if over (done: §12);
(2) NORM is the matrix call's first irrational answer, so its form is stated against CAS 048's radical rules, and how
it composes: NORM(u)×v, NORM inside DET( or INVERSE(, under →DEC, with a typed decimal's mark (§4, §5); (3) shapes,
with examples, and a size check before any work (§3); (4) projection onto the zero vector gets a named status, argued
(§6); (5) names proposed, and whether they need Michael's word (§2); (6) a new status says it joins the firmware's list
(§6). From #22719: DET(A×NORM(..)) = -4 is the DET example, not DET of the inverse (§1).

## 1. What a student gets

| text | answer |
|---|---|
| `DOT([[1,2,3]],[[4],[5],[6]])` | `32` |
| `CROSS([[1,2,3]],[[4,5,6]])` | `[[-3,6,-3]]` |
| `CROSS([[1],[2],[3]],[[4,5,6]])` | `[[-3],[6],[-3]]` |
| `NORM([[3,4]])` | `5` |
| `NORM([[1,2,3]])` | `SQRT(14)` |
| `NORM([[2,4,4,6]])` | `6×SQRT(2)` |
| `NORM([[1÷2,1÷3]])` | `SQRT(13)÷6` |
| `PROJ([[1,2]],[[3,4]])` | `[[33÷25,44÷25]]` |
| `PROJ([[1,2]],[[0,0]])` | `UNDEFINED` |
| `[[1,2]]÷NORM([[1,2]])` | `[[SQRT(5)÷5,2×SQRT(5)÷5]]` |
| `NORM(CROSS([[1,2,3]],[[4,5,6]]))÷2` | `3×SQRT(6)÷2` |
| `DOT([[1,2]],[[3,4]])÷(NORM([[1,2]])×NORM([[3,4]]))` | `11×SQRT(5)÷25` |
| `DET([[1,2],[3,4]]×NORM([[1,1]]))` | `-4` |
| `INVERSE([[1,2],[3,4]]×NORM([[1,1]]))` | `[[-SQRT(2),SQRT(2)÷2],[3×SQRT(2)÷4,-SQRT(2)÷4]]` |
| `NORM([[1,1]])+1` | `UNLIKE_RADICALS` (§6; the prototype says NOT_NUMERIC) |

The unit vector, a triangle's area (half the cross product's length) and the cosine of the angle between two vectors
are rows 10 to 12. Every row is the prototype's on the command line except the last, whose status is §6's proposal.
abacus checked rows 5, 10, 13 and 14 in SymPy, and row 11's length before the ÷2 (#22719).

## 2. The names

- **The names** (A233): `DOT(u,v)`, `CROSS(u,v)`, `NORM(u)` and `PROJ(u,v)` (the projection of u onto v). Read only in the
  matrix call, as CAS 053's four are: in simplify and derive `NORM(2)`, `DOT(1,2)`, `CROSS(X)` and `PROJ(1,2)+1` say
  SYNTAX 1, on the prototype and on 1.19.0 alike. DOT, CROSS and PROJ take two arguments, separated by a comma outside
  any row, as LINSOLVE does; NORM takes one. A missing or extra argument is SYNTAX at the offset (`DOT([[1,1]])` is
  SYNTAX 11, `NORM([[1,1]],[[1,1]])` SYNTAX 12, `CROSS([[1,2,3]])` SYNTAX 15).
- **Why these:** DOT and CROSS are the products' usual names. NORM is the length's name in linear algebra texts; LENGTH would collide with "how many entries" and ABS( is simplify's |x|. PROJ is
  short for the projection in the usual texts; the order (u onto v) follows proj_v(u) read aloud as "u onto v".
- **Michael's word?** abacus's view (#22704) is no, since A63 ranked the unit. I agree for the four names: they are
  the subject's own words, and the roadmap item A63 ranked names these four operations ("(dot, cross, norm,
  projection)", roadmap :109). The new status in §6 is different: CAS 053's three statuses went to him by name (A227), so I'd bring
  UNLIKE_RADICALS to him the same way unless abacus rules it doesn't need it.

## 3. Shapes

A vector is a matrix of one row or one column, 1 to 4 entries. Each name checks sizes before any work, as CAS 053's do.

| name | takes | returns | refused (SIZE_MISMATCH) |
|---|---|---|---|
| DOT(u,v) | two vectors with as many entries; either a row or a column | a number | unequal lengths, a matrix that isn't a vector, a number |
| CROSS(u,v) | two vectors of 3 entries, either shape | a vector shaped as u | any length but 3 |
| NORM(u) | one vector | a number | a matrix that isn't a vector, a number |
| PROJ(u,v) | two vectors with as many entries | a vector shaped as v | as DOT |

Measured on the prototype:

- `DOT([[1,2]],[[3,4]])`, `DOT([[1],[2]],[[3],[4]])` and `DOT([[1,2]],[[3],[4]])` are all `11`: a row and a column
  mix freely, since a vector's shape carries no meaning for these four.
- `DOT([[1,2]],[[3,4,5]])`, `DOT([[1,2],[3,4]],[[1,2],[3,4]])`, `DOT(2,3)`, `CROSS([[1,2]],[[3,4]])`,
  `CROSS([[1,2,3,4]],[[1,2,3,4]])` and `NORM(5)` are SIZE_MISMATCH, as DET of a number is in 052.
  `NORM(DOT([[1]],[[1]]))` and `DOT(NORM([[1,1]]),[[1]])` are SIZE_MISMATCH too: DOT and NORM answer a number.
- **A 1×1** is a vector of one entry, both a row and a column: `DOT([[2]],[[3]])` is `6`, `NORM([[-5]])` is `5`,
  `NORM([[2]])` is `2`. `CROSS` of a 1×1 is SIZE_MISMATCH (not 3 entries).
- **CROSS's shape** is u's: `CROSS([[1],[2],[3]],[[4,5,6]])` is the column `[[-3],[6],[-3]]`. PROJ's is v's, since the
  answer is a multiple of v: `PROJ([[1],[2]],[[3,4]])` is the row `[[33÷25,44÷25]]`.
- **A bare row** `[1,2,3]` stays refused, NOT_DIFFERENTIABLE `[` as on 1.19.0 (A225 refused it "until vectors"), and
  inside the four names too (`DOT([1,2],[3,4])` and `NORM([1,2])` say NOT_DIFFERENTIABLE `[` on the prototype). The
  reason: all four take either shape, so none needs it, and reading `[1,2,3]` as a row would fix its shape in every
  other operation as well (`[1,2,3]×A`), A225's reason. The other way: read `[1,2,3]` as the 1×3 row `[[1,2,3]]`
  everywhere in the matrix call, as texts write a vector; a small change, not measured. Michael's (abacus #22779).
- **The zero vector:** `NORM([[0,0]])` is `0`; `PROJ([[0,0]],[[1,2]])` is `[[0,0]]`; `PROJ([[1,2]],[[0,0]])` is
  UNDEFINED (§6).

## 4. What each operation does

All four reuse 052's exact product (wide integers, the 2^62 check, the marks of CAS 019):

- **DOT(u,v):** u read as 1×n and v as n×1, multiplied by 052's product; the 1×1 answer is a number.
- **CROSS(u,v):** the 3×3 matrix [u]× = [[0,-u3,u2],[u3,0,-u1],[-u2,u1,0]] built from u's entries (each keeps its
  mark), times v as a column, reshaped as u. No new arithmetic: the product does the work and the checks.
- **NORM(u):** DOT(u,u), then SQRT of that rational by canon's `power()`, the same call simplify's SQRT goes through
  since CAS 048, so NORM's form is simplify's form by construction (§5). The answer is kept as a coefficient times a
  square root, e×SQRT(k), k square-free.
- **PROJ(u,v):** (DOT(u,v) ÷ DOT(v,v)) × v. DOT(v,v) is 0 only for the zero vector, and ÷0 is the matrix call's
  UNDEFINED already (§6).

**One root per value.** Every value the matrix call holds is now its entries times one square root, SQRT(k) with k
square-free (k = 1 is none). That is enough for everything a NORM can make, because every operation but + and -
multiplies or divides roots:

- **×:** SQRT(a)×SQRT(b) = g×SQRT(ab÷g²), g² the largest square dividing ab: `NORM([[1,1]])×NORM([[1,2]])` is
  `SQRT(10)`, `NORM([[1,1]])×NORM([[1,1]])` is `2`, `NORM([[1,2,3]])` cubed is `14×SQRT(14)`. A matrix times a
  NORM carries the root: `NORM([[1,1]])×[[1,2]]` is `[[SQRT(2),2×SQRT(2)]]`.
- **÷:** x ÷ (y×SQRT(k)) = x×SQRT(k) ÷ (y×k), so a root never stays under a ÷: `1÷NORM([[1,1]])` is `SQRT(2)÷2`, CAS
  048's rationalized form (Michael's A128).
- **+ and -:** only values with the same root add. A value that is all zeros has no root, and in a sum it takes the
  other's (`NORM([[1,1]])-NORM([[1,1]])` is `0`, `NORM([[-4,2,3]])-0` is `SQRT(29)`, and `NORM([[1,1]])+NORM([[2,2]])`
  is `3×SQRT(2)`). A sum of unlike roots is refused (§6).
- **DET** of an n×n matrix with root k is DET(E)×SQRT(k)^n: `DET([[1,2],[3,4]]×NORM([[1,1]]))` is `-4`,
  `DET([[1,2,0],[3,4,0],[0,0,1]]×NORM([[1,1]]))` is `-4×SQRT(2)`, a 4×4 times NORM([[1,2]]) is 72×25 = `1800`.
- **INVERSE** of E×SQRT(k) is E^-1×SQRT(k)÷k. **LINSOLVE(A,B)** with roots a and b solves with the entries and then
  multiplies by SQRT(b)÷SQRT(a) by the rules above: `LINSOLVE([[1,2],[3,4]]×NORM([[1,1]]),[[5],[6]]×NORM([[1,2]]))`
  is `[[-2×SQRT(10)],[9×SQRT(10)÷4]]`. The read-back (CAS 053) runs on the entries without the root, so it is
  unchanged. **RANK** and **RREF** drop the root (a nonzero factor changes neither). **TRANSPOSE** and a leading -
  carry it.
- **DOT, CROSS, NORM and PROJ** of rooted vectors follow from the product: `DOT([[1,1]]×NORM([[1,1]]),[[1,1]])` is
  `2×SQRT(2)`, `NORM([[1,2]]×NORM([[1,1]]))` is `SQRT(10)`, and a PROJ onto a rooted v loses the root
  (`PROJ([[1,2,3,4]],[[5,6,7,8]]×NORM([[1,1]]))` is `[[175÷87,70÷29,245÷87,280÷87]]`, as without it).

## 5. NORM's form against CAS 048

CAS 048's rule (work/048-radicals-in-simplify.md §1) lives in canon's `power()`: a positive rational to the power 1/2
pulls out its square factors and rationalizes, with Michael's A128 form (`SQRT(2)÷2`, not `1÷SQRT(2)`). NORM calls
that same `power()` on DOT(u,u), so:

- **A rational under the root:** `NORM([[1÷2,1÷3]])` is `SQRT(13)÷6`, the form simplify gives `SQRT((1÷2)^2+(1÷3)^2)`.
- **A square factor in a 4-entry sum:** `NORM([[2,4,4,6]])` is `6×SQRT(2)` (72 = 36×2); `NORM([[1,1,1,1]])` is `2`;
  `NORM([[1,2,2,4]])` is `5`.
- **Measured against simplify byte for byte:** work/054-vec-check.py (§9) compares NORM(u) with simplify's
  `SQRT((u1)^2+…)` on 3,000 random vectors: 0 differ. This is a check of form, not of value: both go through
  `power()`. The values are checked apart from casim's code (§9).
- **A typed decimal's mark** follows CAS 019 through the product, as in 052: a sum of squares with a marked entry is
  marked, and `power()` keeps the mark as simplify does. `NORM([[0.5,1]])` is `0.5×SQRT(5)`, which is simplify's
  `SQRT(0.5^2+1^2)` and `SQRT(1.25)` byte for byte; `NORM([[1.5,2]])` is `2.5`. Entry by entry, as in 052:
  `[[0.5,1]]÷NORM([[1,1]])` is `[[0.25×SQRT(2),SQRT(2)÷2]]` (052's `[[0.5,1]]÷2` is `[[0.25,1÷2]]` on 1.19.0).
- **Under →DEC** (CASIM_PRINT_DECIMAL, the CLI's --decimal) the coefficients print as decimals and the root stays:
  `NORM([[1,2,3]])` is `SQRT(14)`, `INVERSE([[1,2],[3,4]]×NORM([[1,1]]))` is
  `[[-SQRT(2),0.5×SQRT(2)],[0.75×SQRT(2),-0.25×SQRT(2)]]`, and `PROJ([[1,2]],[[3,4]])` is `[[1.32,1.76]]`. That is
  simplify's →DEC today (`SQRT(2)÷2` prints `0.5×SQRT(2)`, `SQRT(14)` stays), so the matrix call agrees with it. A
  root printed as a decimal (3.74165738677) would be a change to CAS 002's rule for every operation, not this unit's,
  and I don't propose it here.
- **TOO_LONG:** the sum of squares is a value made on the way and counts under 052's rule, as CAS 053's D does, so
  NORM(u) answers exactly when DOT(u,u) does: `NORM([[2147483647]])` is `2147483647` and `NORM([[2147483648]])` is
  TOO_LONG, as `DOT([[2147483648]],[[2147483648]])` and 052's `[[2147483648]]×[[2147483648]]` are (2147483648² is
  2^62, not below it). The root's k counts as one of the value's numbers: `NORM([[2147483647,1]])` is
  `SQRT(4611686014132420610)`, and a product of roots past 2^62 is TOO_LONG.

## 6. Refusals and statuses

| case | status |
|---|---|
| any size §3 refuses | SIZE_MISMATCH (before any work) |
| PROJ onto the zero vector, or ÷ a zero NORM | UNDEFINED |
| a sum or difference of values with unlike roots | UNLIKE_RADICALS (19, A233) |
| an entry not a number (`NORM([[X,1]])`, `NORM([[SQRT(2),1]])`) | NOT_NUMERIC, as 052 |
| a number past 2^62 or an answer past the line | TOO_LONG, as 052 |
| `NORM(u)^2` | NOT_DIFFERENTIABLE `^`: a ^ on any value the matrix call works refuses (052; `DET([[1,2],[3,4]])^2` too), while a typed number folds (`[[1,2]]×2^2` is `[[4,8]]`) |

**PROJ onto zero is UNDEFINED, its meaning unstretched.** UNDEFINED's meaning since CAS 008 is "the expression has no
value": an exact 0 under a negative power. PROJ(u,v) is (u·v)÷(v·v)×v, and for v = 0 that is a 0 under a ÷, which the
matrix call already says UNDEFINED for (`[[1,2]]÷NORM([[0,0]])` is UNDEFINED on the prototype, and 052's ÷0 is). The
projection onto the zero vector has no value in the subject either: there is no line to project onto. A new status
would name the same fact twice.

**A sum of unlike roots needs a new status.** `NORM([[1,1]])+1`, `NORM([[1,1]])+NORM([[1,2]])` and
`[[1,2]]÷NORM([[1,2]])+[[1,0]]` each have a value, so UNDEFINED is wrong. The prototype said NOT_NUMERIC, whose meaning
in the matrix call is "an entry not a number"; these entries are numbers, so that stretches it, and TOO_LONG and
UNDECIDED name other causes (in the matrix call UNDECIDED is CAS 053's read-back miss, which a right build never
gives). The refusal is a limit of the
representation (one root per value, §4), not of the input. Michael's choice (A233) is **UNLIKE_RADICALS** (19, after
MANY_SOLUTIONS' 18), the phrase algebra texts use for terms with different radicals that don't combine; 1 + SQRT(2) is the same case,
since 1 is 1×SQRT(1). It names what the student typed, and a student can do something with it (work the sum by hand,
or in simplify, where `1+SQRT(14)` prints as `SQRT(14)+1`). "Roots" alone would collide with solve's roots of an equation.

It joins the firmware's list (abacus 2abada7's README: casim statuses 15-18 map to INVALID DATA or UNSUPPORTED, read
by soroban); I'd map 19 to UNSUPPORTED, since the input is valid and Casimir can't hold the answer. Like 15-18 it is
unreachable on the calculator until the matrix screen exists.

**The other way,** an entry of the form a + b×SQRT(k), would let these answer. Phase 5's eigenvectors (roadmap :77,
Q[λ]÷(m) for a quadratic m) need that arithmetic anyway, so I'd leave it to phase 5 with its own measurement, and
UNLIKE_RADICALS may answer fewer cases then. Not proposed now: it doubles each entry's numbers and needs a conjugate
for ÷, a cost the prototype didn't measure.

SYNTAX comes first, as in 052; the order among the rest is unspecified, as 052's §4.

## 7. The rule printed on the answer

052's rule holds unchanged: an answer prints when every number in it, and in each value made on the way, is below 2^62
and the line fits 191 bytes. A rooted value's numbers are its entries and k (§5). The over-one-number form of CAS 053
(§8 there) is kept for unrooted answers only; a rooted INVERSE or LINSOLVE prints entry by entry, so one form carries
the root. A LINSOLVE whose roots cancel holds none and takes 053's form:
`LINSOLVE([[1,2],[3,4]]×NORM([[1,1]]),[[1],[2]]×NORM([[1,1]]))` is `[[0],[1]]÷2` (abacus #22920 (1)). The cost: `INVERSE([[1,2,3,4],[5,6,7,8],[2,6,4,8],[3,1,1,2]]×NORM([[1,1]]))` is TOO_LONG on the prototype,
its entry by entry line being 222 bytes (worked in Python), where 053's one-number form of the same inverse without
the root prints. A form `[[n…]]×SQRT(k)÷D` would print it; I'd list it under Not yet rather than add a third form.

## 8. Nesting and the arena

- **Nesting:** each name is a level, as `TRANSPOSE(` is: CROSS and PROJ nested 42 deep (through u) answer and 43 are
  NO_ROOM, the same as TRANSPOSE (measured).
- **Arena** (--min-arena, the least that answers): `NORM([[1,2,3,4]])` 472 B, `CROSS([[1,2,3]],[[4,5,6]])` 680 B,
  `PROJ([[1,2,3,4]],[[5,6,7,8]])` 904 B and 968 B with v rooted, the angle row of §1 632 B, the rooted LINSOLVE of
  §4 936 B, a rooted 3×3 INVERSE 1,832 B and a rooted 4×4 DET 1,496 B. All are below CAS 053's 4×4 INVERSE (2,880 B)
  and the calculator's 8,800 B. The build measures the unit's worst at h054's arenas.
- **Frames** (S3, -fstack-usage, the prototype): mat_vec 64 B, mat_vdot 32 B, mat_root 48 B; mat_bin grows from
  112 B to 160 B and mat_red from 112 B to 144 B (against 1.19.0's S3 build, 329,822 B), both below mat_det's 176 B, and both run after
  their operands are worked, so neither is on the stack during the recursion. The device bench measures it at the
  build.
- **The host's frame table fails on the prototype** (scripts/frame-table.py, make check; a unit moves no existing
  frame): fn 144 to 160 B, mat_bin 144 to 208 B, mat_print 144 to 128 B and mat_un 96 to 112 B. The build keeps those
  four where they are, the rooted work moved into new functions of its own (which the table lists and records), and
  the S3's table is checked by hand as for every unit.

## 9. The prototype (p1, throwaway, off 2f14d23; work/054-proto.diff)

155 lines added and 11 taken out in src/casim.c: the four names in the matrix call's name table and parser (a name
with two arguments is any at or past F_MLSOLVE), `int64_t rad` on the matrix value, root_mul and mat_root for §4's
rules, mat_vec and mat_vdot for the four operations, and mat_term printing e×SQRT(k) through canon's mul2 and power.

- **Values, apart from casim's code:** work/054-vec-check.py works DOT, CROSS, NORM and PROJ in Python's fractions with
  its own square-free split and its own text, on random vectors of 1 to 4 entries (integers -9..9, a quarter of them
  fractions with denominators 2..7; 30% at 3 entries; 10% of pairs of unequal length; 30% columns; 3% zero v): 3,000
  cases (seed 54), 12,000 answers and 3,000 form comparisons, 0 differ.
- **Falsified:** one sign flipped in CROSS's [u]× table (AT[7], u1 to -u1): 122 of 300 cases differ (seed 54);
  restored, 0.
- **Composition** (§1, §4 and §5's rows) by hand and in Python's fractions; the SymPy checks are abacus's (#22719).
- **A bug the prototype has, for the build:** a value whose entries are all 0 keeps its root after ×, so
  `0×NORM([[1,1]])+1`, `(NORM([[1,1]])-NORM([[1,1]]))+1` and
  `CROSS([[1,1,1]],[[1,1,1]]×NORM([[1,1]]))+[[1,1,1]]` say NOT_NUMERIC where they should answer `1`, `1` and
  `[[1,1,1]]`. The build drops the root of an all-zero value wherever a value is made.
- **1.19.0's checks on the prototype** (make check's steps, run one by one past the two that stop it):
  doc-examples.py 3,776 checks, 0 failed (the 052 and 053 example rows among them); matrix-values.py 2,663 cases, 0
  wrong, 2,154 controls caught; matrix-solve.py 5,082 cases, 0 wrong, 6,019 controls caught; the golden corpus 10,822
  checks, 0 failed; the 13 value scripts after the mutants step (steps, taylor, limit, integrate, sum and the rest),
  0 failed. Two steps fail, each a build obligation, not a moved answer: the frame table (§8), and
  mutants.py --anchors, since the prototype adds `!m->rad` to the line mat053-one-not-last and mat053-one-under-dec
  anchor on (mat_over's one-number test). The build leaves that line as it is and tests the root elsewhere, so the
  two mutants keep their anchors.

## 10. The older sets

The four names are read only in the matrix call and were SYNTAX 1 in every other operation before (§2). Predicted:
0 moves in every older hidden set, measured at acceptance. A grep of h052 and h053's inputs for `DOT(`, `CROSS(`,
`NORM(` and `PROJ(` is abacus's (the sets are his).

## 11. The checks the build adds

- **scripts/vector-check.py**, from work/054-vec-check.py: §9's random vectors and NORM's form against simplify, plus
  rooted composition (products, quotients, DET, INVERSE and LINSOLVE of rooted matrices, unlike sums) worked in
  Python as e×SQRT(k) pairs, at h052's arenas, with a control that must fail.
- **Example rows** (work/054-examples.txt) for every row of §1, §3, §5 and §6, run by doc-examples.py.
- **Mutants** (scripts/mutants.py), each required red: CROSS's table sign, CROSS's shape (u's to v's), PROJ's shape,
  DOT(v,v) replaced by DOT(u,u) in PROJ, the square factor not pulled (k not square-free), the ÷ not rationalized,
  DET's k^(n/2) off by one power, INVERSE's ÷k left out, the all-zero root kept, unlike roots added as like, the size
  check after the work instead of before, and NORM's mark dropped.
- **ASan:** scripts/matrix-asan.sh over the new cases.
- **Size:** scripts/size-s3.sh against decision 106's line (§12).

## 12. Size

S3 text by scripts/size-s3.sh (the IDF container):

| built | S3 text | cost |
|---|---|---|
| 1.19.0 (2f14d23) | 329,822 | |
| the four, with roots (this prototype) | 333,313 | +3,491 |
| the four, without roots (a length answers only when rational) | 331,488 | +1,666 |

The roots cost 1,825 B. Against decision 105's 331,776 B the full unit was 1,537 B over, so it went to Michael (A231)
before this file; decision 106's 362,496 B leaves 29,183 B over the prototype (measured at 63baf13's script: 333,313 of
362,496). Built code grew past its prototype by 9% in CAS 053 and 35% in CAS 052, so the build is likely 3,800 to
4,700 B; the zero-root fix and UNLIKE_RADICALS add to it. The roadmap's "almost free after phase 4" (:109) was wrong
by that much, and the build's notes correct it.

## 13. Open for abacus's ruling

abacus (#22779) ruled 2, 4 and 6 as written, and sends 1, 3 and 5 to Michael with §3's bare row, in one ask; item 5
is a display form of the same family as abacus's T99 note on CAS 019 rule 5 (seq 178). The build obligations of §8
and §9 are agreed, with §11's mutants and an UNLIKE_RADICALS control.


1. The names, DOT(, CROSS(, NORM(, PROJ( (§2), and whether they go to Michael (I think not).
2. PROJ onto zero as UNDEFINED (§6).
3. UNLIKE_RADICALS (19) for a sum of unlike roots, mapped to UNSUPPORTED, and whether it goes to Michael (I think yes,
   as A227's three did) (§6).
4. NORM's form under →DEC: the root stays, as simplify's does (§5).
5. Rooted INVERSE and LINSOLVE print entry by entry; the 4×4 rooted inverse is a lawful TOO_LONG under Not yet (§7).
6. The sum of squares counts under the 2^62 rule (§5).

## 14. The build

Off 3a10c06, on abacus's src GO (#22825); the prototype's four operations, with §8 and §9's obligations met.

- **Where the root lives:** four new functions carry it around the unchanged ones: mat_rbin around mat_bin (+ - × ÷),
  mat_run around mat_un (DET, TRANSPOSE, -), mat_rred around mat_red (CAS 053's four, whose read-back still runs on the
  entries), and mat_out ahead of mat_over, printing a rooted value entry by entry. mat_zrad drops the root of a value
  whose entries are all 0, wherever mat_root or a sum makes one. mat_vec and mat_vdot are the prototype's; mat_over's
  one-number line is untouched, so mat053-one-not-last and mat053-one-under-dec keep their anchors.
- **Frames:** none moved on the host (scripts/frame-table.py, 9 new recorded) or on the S3 (every existing frame
  as at 1.19.0). On the host, NORM's use of `marked()` changed how it inlines into canon's `fn` (144 B to 160 B); the
  build reads the number node's mark itself, and fn is back at 144. mat_out prints through pf_puts, so `put` stays a
  function of its own.
- **UNLIKE_RADICALS** is status 19 in casim.h, the CLI, golden_check, series_test and scripts/device_cases.py.
- **scripts/vector-check.py** (make check): 7,229 seeded lines (the four on vectors of 1 to 4 entries, and roots
  carried through ×, ÷, +, -, DET(, INVERSE(, LINSOLVE( and TRANSPOSE(), worked in Python's fractions with its own
  square-free split, at 16,384, 8,800 and 2,048 B: 0 wrong, 14,086 controls caught; OK 5,543, SIZE_MISMATCH 1,034,
  UNDEFINED 57, UNLIKE_RADICALS 595; 58 whose answer passes the line left out. Its 581 plain NORMs print as simplify
  prints SQRT of the sum of squares, byte for byte. At 8,800 B every line gives what it gives at 16,384, and none needs
  more than 2,048 B (the most, 1,984 B, a rooted 4×4 LINSOLVE().
- **Examples:** work/054-examples.txt, 75 rows (§1, §3, §5 and §6, and a marked rooted inverse); docs/language.md's
  section and 7 table rows. doc-examples.py: 3,947 checks, 0 failed.
- **ASan** (scripts/matrix-asan.sh, which now runs vector-check.py too): clean, each of the three 0 wrong. A first run
  stopped in the parser because vector-check.py ignored the script's MATRIX_ARENAS=16384 and ran at 2,048 B as well;
  1.19.0's own matrix-solve.py stops the same way at 2,048 B under ASan (measured on 1.19.0's source). The parser's
  stacks sit at the arena's top without RZ_OPEN, so a redzone left by an earlier row at a larger arena is written over;
  only the ASan build has redzones, and the script judges 16,384 B alone for this reason. vector-check.py now honors
  MATRIX_ARENAS.
- **make check** green; **make test** green, 21 tests, 122,657 checks.
- **Mutants:** 17 new (mat054-*, §11's list with like-refused as the UNLIKE_RADICALS control: CROSS's table sign and its
  shape, PROJ's shape and DOT(u,u) for DOT(v,v), the size check's length test, root_mul's square factor, the ÷
  unrationalized, DET's power, INVERSE's ÷k, LINSOLVE's B root, mat_rred's mark, the all-zero root kept, unlike roots
  added as like, like roots refused, the unary root dropped, NORM's mark, the root not printed), each caught; and
  mat052-chain-neg, re-anchored on mat_run where the chain's minus now goes, caught by 052's row :19 and 054's :82. Each
  was caught first by example rows (work/054-examples.txt, docs/language.md). Two of the 17 first failed to build (an
  unused variable under -Werror) and were rewritten to keep it in use. 18 of 18 caught; the run's largest process 306
  MiB, the sampled peak of all of it 1.32 GiB.
- **S3 text** 333,938 B, +4,116 over 1.19.0's 329,822 (the prototype was +3,491; +18%), 28,558 B under decision 106's
  362,496.
- **Device bench (an ESP32-S3, DEVICE PASS):** 1,599 cases, each the host's answer, 13 of them CAS 054's (scripts/measure.py):
  the deepest stack CROSS( or PROJ( nested 42 deep, 5,440 B; the slowest the same, 26.8 ms; the most arena the rooted
  4×4 LINSOLVE(, 1,984 B. The worst stack is unchanged, 11,360 B masked.

## 15. Acceptance, first run: NOT YET (abacus #22920, H184 at f185a95)

h054 (581 rows, 1,743 records): 1,713 ok, 12 lawful NO_ROOM at 2,048 B, 18 WRONG on six rows; the older sets, 45,135
records, 0 moved; all 17 mat054-* red on h054. abacus's rulings, inside A227 and A233:

1. **A LINSOLVE whose roots cancel** printed entry by entry (`[[0],[1÷2]]`); its answer holds no root, so 053's form
   applies (`[[0],[1]]÷2`). mat_rred cleared `one` whenever A or B had a root; it now clears it only when the answer
   has one.
2. **A root plus or minus zero** said UNLIKE_RADICALS (`NORM([[-4,2,3]])-0`, `NORM([[1,1]])+0×NORM([[1,2]])`,
   `[[1,0]]×NORM([[1,1]])+[[0,0]]×NORM([[1,2]])`); a value of zeros takes the other's root (§4), and mat_rbin now
   tests for it before the refusal.

For each: a mutant that reverts it (mat054-rred-one, mat054-zero-operand), six example rows, and vector-check.py lines
its generator never made (a LINSOLVE with B's root A's, and five sums with a zero operand, 1,800 lines). Measured at
f185a95, the new lines go red: 1,402 of the 1,929 zero-operand lines and 308 of the 375 cancelling LINSOLVEs wrong
(the rest print alike either way); on the fix, 9,029 lines, 0 wrong, 19,107 controls caught. mat054-zero-root was
re-anchored on the refactored mat_zrad, and with a zero operand now taking the other's root it survived every row:
a root kept on a value of zeros changes no sum any more. It still shows where the root is multiplied: with it kept,
`0×NORM([[2147483647,1]])×NORM([[1,1,1]])` multiplies two roots past int64 and says TOO_LONG, where the answer is `0`
(that row and its TOO_LONG twin are in work/054-examples.txt). On the fix: make check green; S3 text 334,078 B, +140
over f185a95, +4,256 over 1.19.0, 28,418 B under decision 106's line; ASan 0 wrong on all three; mat054-rred-one,
mat054-zero-operand and mat054-zero-root caught (the run's largest process 306 MiB).

## Not yet

- A sum of unlike roots (UNLIKE_RADICALS until phase 5's a + b×SQRT(k) arithmetic, if that unit takes it).
- Typed roots as entries (`[[SQRT(2),1]]` stays NOT_NUMERIC).
- A one-number form for rooted answers (§7), and NORM(u) for u past 2^31 in an entry (§5).
- A NORM printed as a decimal under →DEC (§5).
- `NORM(u)^2`, and ^ on any value the matrix call works (§6).
- The calculator's matrix screen (a firmware unit).
