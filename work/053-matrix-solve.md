# CAS 053: the inverse, rank, RREF and A×X=B, with numbers

Status: BUILT (§15), off b9c04c1; §14 ruled by abacus (#22532); A227 answered by Michael. Named by abacus #22521 (2026-12-12) on casim's proposal #22520: phase 4's
second unit in work/roadmap.md, numbers only, up to 4×4, in the library and on the command line, through the matrix
call CAS 052 made. Letters get a ruling of their own; the calculator's entry and display screens are a firmware unit
after. casim writes the unit; abacus writes the hidden set (h053, SymPy as the oracle and a second path, casim gets
only its hash) and the Accepted section. The prototype is off a95842c, whose src is 1.18.0's (40d4841).

**Michael's (ask A227 on T99, verified and promoted by abacus, T99 seq 170), answered "All four as recommended":**
the names (§2), three statuses (§4), the printed form of the inverse and of LINSOLVE's answer with its sub-choice
(§8), and everything at most 4×4 (§2), each as written below. Item 1 of that ask was a fact, not
a question: all four cost 2,754 B of S3 code and leave 2,203 B under decision 105's line (§13), so the line stays.

**abacus's (#22521, #22526), for this file:** (1) the inverse is read back as A×N = D×I and LINSOLVE's answer as
A×X = B, in integers, before either prints; RREF and RANK are unique, so h053 judges them by equality; each check gets
a mutant that is red when the check is off (§12); (2) 052's rule carries over, D counted as one of the answer's
numbers, the promise at every arena with the least stated (§5, §7); (3) the normal form stated so h053 can judge it
byte for byte (§8); (4) the room measured per operation and for the unit (§13); (5) the lines measured on random and
built cases, rank-deficient ones and fractions entry by entry included (§9); (6) a read-back miss gets a named status
and never prints (§5); h053 counts any refusal of an answer under the rule as WRONG, whatever its status.

## 1. What a student gets

| text | answer |
|---|---|
| `INVERSE([[1,2],[3,4]])` | `[[-4,2],[3,-1]]÷2` |
| `INVERSE([[1÷2,1÷3],[1÷4,1÷5]])` | `[[12,-20],[-15,30]]` |
| `INVERSE([[1,2],[2,4]])` | `SINGULAR` |
| `RANK([[1,2],[2,4]])` | `1` |
| `RREF([[1,2,3],[4,5,6]])` | `[[1,0,-1],[0,1,2]]` |
| `LINSOLVE([[1,2],[3,4]],[[5],[6]])` | `[[-8],[9]]÷2` |
| `LINSOLVE([[1,2],[2,4]],[[1],[3]])` | `INCONSISTENT` |
| `LINSOLVE([[1,2],[2,4]],[[1],[2]])` | `MANY_SOLUTIONS` |
| `INVERSE([[1,2],[3,4]])×[[1,2],[3,4]]` | `[[1,0],[0,1]]` |

The LINSOLVE row is §8's form for LINSOLVE; the prototype printed it entry by entry, since it gave the form to INVERSE
alone; the build prints this row's form. Each row is the prototype's, worked again in Python's fractions.

## 2. The text

- **The names** (A227): `INVERSE(A)`, `RANK(A)`, `RREF(A)` and `LINSOLVE(A,B)`, read only in the
  matrix call, as 052's `DET(` and `TRANSPOSE(` are. Every other operation reads them as now: `RANK(2)`, `INVERSE(X)`, `LINSOLVE(1,2)` and `RREF(X)+1` are SYNTAX 1 in
  simplify and derive on the prototype and on 1.18.0 alike.
  LINSOLVE is the matrix call's one name with two arguments, separated by a comma outside any row.
- **What each takes:** a matrix of 1 to 4 rows of 1 to 4 entries, as 052. LINSOLVE's B has A's rows and 1 to 4
  columns; the work is on [A|B], up to 4 rows by 8 columns, inside. Nothing typed or printed is past 4×4.
- **They compose** as 052's names do: `INVERSE(A)×B`, `RANK(A)+1`, `TRANSPOSE(INVERSE(A))`, `DET(INVERSE(A))`. RANK
  is a number, as DET is.
- **Still refused:** `A^-1` and `÷` by a matrix (NOT_DIFFERENTIABLE `^` and `÷`, as now), a matrix to a power, a
  matrix inside another function. `LINSOLVE(A)` and a third argument are SYNTAX at the offset (measured: SYNTAX 22
  and 32 for the two texts in §9's notes).
- **Nesting:** each name is a level, as `TRANSPOSE(` is: `INVERSE(` nested 42 deep around a matrix answers and 43 is
  NO_ROOM, the same as `TRANSPOSE(` (measured on the prototype). A LINSOLVE nested 42 deep through its B answers.
- **4×5 (A227):** everything stays at most 4×4. A system of 4 unknowns with many solutions says
  MANY_SOLUTIONS, and seeing its solutions through `RREF(` works up to 3 unknowns, since [A|B] for 4 unknowns is 4 rows
  by 5 columns. The other way is RREF taking up to 4 rows by 5 columns.

## 3. What each operation does

One routine reduces [A|B] (B none for RANK and RREF, the identity for INVERSE) by fraction-free Gauss-Jordan in 052's
wide integers:

1. Each row is scaled to integers by the lcm of its denominators (row scaling doesn't change the reduced form).
2. For each column in turn, the first row at or below the current rank with a nonzero entry there is swapped up; it is
   the pivot row, its entry p the pivot. Every other row i becomes (p×row_i − a_i×row_pivot) ÷ d, with d the previous
   pivot (1 at the start); every division is exact. Then d = p and the rank grows by one.
3. At the end each pivot row holds D (the last pivot) in its own pivot column and 0 in the others', and the reduced
   row is the row ÷ D; the rows past the rank are 0.

Exact division was checked apart from casim: 20,000 random [A|B] of 1 to 4 rows and 1 to 8 columns, 6,102 of them
rank-deficient, reduced this way in Python's integers and by Gauss-Jordan over Fraction: every division exact, 0
disagree, every pivot entry D (c53/ffgj.py, seed 53).

- **RANK(A):** the rank, a number.
- **RREF(A):** each pivot row ÷ D, the rest 0, as rationals.
- **INVERSE(A):** A square, else SIZE_MISMATCH. Reduce [A|I]. If a pivot lies in I's columns, A is singular: SINGULAR.
  Else the inverse is I's columns ÷ D.
- **LINSOLVE(A,B):** B's rows A's, else SIZE_MISMATCH. Reduce [A|B]. A pivot in B's columns: INCONSISTENT (no
  solution). Else a rank below A's columns: MANY_SOLUTIONS. Else X is B's columns of the first n rows ÷ D (n is A's
  columns; a consistent system with more rows than unknowns answers).
- **The read-back** (abacus (1)): before INVERSE or LINSOLVE prints, A×X is worked by 052's exact product and must
  equal B (I for the inverse), entry by entry. RREF and RANK have none: h053 judges them by equality.

## 4. Refusals and statuses

| case | status |
|---|---|
| any of the four on a number (`RANK(2)`) | SIZE_MISMATCH, as DET of a number |
| INVERSE of a matrix that isn't square | SIZE_MISMATCH |
| LINSOLVE with B's rows not A's, or B a number | SIZE_MISMATCH |
| INVERSE of a singular matrix | SINGULAR (16) |
| LINSOLVE with no solution | INCONSISTENT (17) |
| LINSOLVE with more than one solution | MANY_SOLUTIONS (18) |
| an answer with a number past 2^62, or past the line | TOO_LONG, as 052 |
| a read-back miss | UNDECIDED (§5) |

SINGULAR, INCONSISTENT and MANY_SOLUTIONS are A227's three statuses by name, 16 to 18 after
SIZE_MISMATCH's 15; the CLI prints each alone, as SIZE_MISMATCH. MANY_SOLUTIONS needs a consistent system, so a
free column with a pivot in B's columns says INCONSISTENT (abacus #22532 (5)). SYNTAX comes first, as in 052; the
order among the rest is unspecified, as 052's §4.

## 5. The rule printed on the answer

052's rule holds unchanged: an answer prints when every number in it, and in each value made on the way that holds a
matrix or a name, is below 2^62. For the integers-over-one-number form (§8) D is one of the answer's numbers, so
`[[n11,…]]÷D` prints when every n and D are below 2^62 and the line fits 191 bytes. A value that holds a matrix is
kept as 052 keeps it (each entry a fraction below 2^62), so `INVERSE(A)×B` is judged as 052 judges A×B on the
inverse's entries.

**A lawful TOO_LONG** (abacus #22532): D counts under 2^62, so the over-one-number form can pass 2^62 where every
entry alone is below it. With p = 3037000507 and q = 3037000537, primes near 2^31.5, `INVERSE([[p,0],[0,q]])` is
TOO_LONG (D = p×q is 64 bits), while `INVERSE([[p,0],[0,q]])×1` prints `[[1÷3037000507,0],[0,1÷3037000537]]` entry
by entry (both measured on the prototype). That is the rule working, h053 builds the case, and the notes list it
under Not yet.

**On the build, through casim_run** (the command line and the calculator), the same text prints
`[[1÷3037000507,0],[0,1÷3037000537]]` with OK, and casim_matrix still says TOO_LONG. casim_run runs a TOO_LONG or
NO_ROOM answer again under →DEC (CAS 019 rule 5), and under →DEC the inverse prints entry by entry (§8, abacus
#22532 (3)); its entries don't end as decimals, so it prints as fractions, OK rather than DECIMAL_FORM. The prototype
gave TOO_LONG both ways, since its →DEC kept the one-number form. Any answer whose one-number form fails while its
entries fit goes the same way. scripts/matrix-solve.py judges it so, on this case and 120 built ones (§15).

**A read-back miss** (abacus (6)) is a fault, never an answer: it says UNDECIDED, whose meaning everywhere is "Casimir
couldn't settle this", and prints nothing (ruled by abacus #22532 (1): it adds no new text and can't occur on a right
build). The prototype gave TOO_LONG, 052's fault status, which names the wrong cause. h053 counts it WRONG wherever
the rule would print, as any refusal.

## 6. The width

The wide integers are sized per operation from the operands' bit lengths, as in 052 (§7 there), so there is no fixed
width to derive; the bound only says how far the work can reach. A typed entry is p÷q with |p| and q below 2^62. A
row of [A|B] has w ≤ 8 entries, and its scale (the lcm of its denominators) times an entry is below 2^(62×w) ≤ 2^496.
Each step multiplies two entries before the exact division, so the reach grows with the rank. Measured on extreme
inputs (300 cases of 4 rows by 4, 5 or 8 columns, numerators near 2^62 over distinct primes near 2^62, in Python's
integers): the largest value any step made was 2,911 bits. My estimate of the reach is about 2,984 bits, two
products of order-3 minors of 496-bit entries; it leans on the textbook property that fraction-free elimination's
entries are minors, which isn't checked here, so it is an estimate, not a derivation. wz's 65,535-bit limit is never near. Such a matrix can't be typed in a calculator line (§7).

## 7. The work area and the arena

The work area is a list of the r×w entries, the last pivot and a row's scale, with the live values packed down after
each row (052's wz_pack), as mat_det does. The read-back's product is made above the answer and given back.

**The arena condition, measured:** at the calculator's 8,800 B every calculator line the rule prints got its answer
in every case measured:
- 4,800 random and built texts (§9) needed at most 3,240 B;
- 960 filled lines of at most 191 bytes, the widest entries that fit (integers, 1÷p, p÷q) for each operation and
  size, needed at most 3,600 B, a LINSOLVE of 4×4 by 4×4 with 1÷p entries.
The least arena is above 2,048 B for some lines, so h053's run at 2,048 B judges NO_ROOM there against this condition,
as 052's ruling (6).

## 8. How the answer prints

- **RANK:** the number.
- **RREF:** entry by entry, each as numbers print (CAS 019), as 052's matrices. Both forms fit the line in every
  sampled case (§9), and the 1s of the pivots read plainly.
- **INVERSE and LINSOLVE (A227):** integers over one positive number, `[[n11,…],…]÷D`, in this normal form:
  D > 0; gcd(every n, D) = 1; no `÷1` (an integer answer prints as 052's); each n and D as an integer prints. D is the
  lcm of the entries' denominators, which is the same D. h053 can judge it byte for byte.
- **The sub-choice (A227):** the form applies when INVERSE or LINSOLVE is the text's last
  operation. `INVERSE(A)×2` prints entry by entry, and `INVERSE(A)×B` can pass the line where `LINSOLVE(A,B)` fits.
  The other way, every matrix answer with a fraction prints over one number, changes 1.18.0's answers:
  `[[1,2],[3,4]]÷2` prints `[[1÷2,1],[3÷2,2]]` there and would print `[[1,2],[3,4]]÷2`.
- **A typed decimal (CAS 019's mark; ruled by abacus #22532 (2)):** any marked entry in A (or B, for LINSOLVE) marks
  every entry of the answer that isn't 0 or 1, and that answer prints entry by entry, each marked entry by CAS 002's
  rule. RANK is a count, never marked. The 0 and 1 exemption is simplify's for a product.
  **This rule differs from 052's**, which marks an entry by the expansion written out. For the inverse, RREF and
  LINSOLVE no one expansion defines the answer (cofactors and Gauss-Jordan give the same values with different
  marks), so the rule reads the operands. Where they differ, abacus's case: for `INVERSE([[0.5,0],[0,2]])`, 052's rule
  would leave the (1,1) entry 2÷1 unmarked (the determinant's terms 0.5×2 = 1 and 0×0 = 0 are both unmarked), and this
  rule marks it. A marked 2 prints `2`, as an unmarked one does, so the answer is `[[2,0],[0,0.5]]` either way
  (measured on the prototype).
  **A marked answer can pass the line where the over-one-number form fits:** its entries print one by one, as
  fractions where they don't end. `INVERSE([[63.5,29,60,93],[16,19,78,22],[56,84,17,74],[37,14,21,65]])` is TOO_LONG,
  while the same matrix with `127÷2` for 63.5 prints over 5434115 in 126 B (measured on the prototype).
- **→DEC (CAS 019 rule 6; ruled by abacus #22532 (3)):** every number by CAS 002's rule, so the inverse and LINSOLVE
  print entry by entry under it, as decimals where they end. The prototype printed the integers-over-D form under
  →DEC; the build doesn't (§15 for what that does to §5's lawful TOO_LONG through casim_run).

## 9. The prototype (p1, throwaway, off a95842c; work/053-proto.diff)

168 lines added and 11 taken out in src/casim.c, src/casim.h and cli/casim_cli.c, including a compile-time mask
(CAS053_OPS) that builds any subset of the four for §13's per-operation figures; the build has no mask.

- **Values:** the CLI against Python's fractions (c53/sample.py, seed 53), 4,800 cases: 4×4 at 10..99, -99..99 and
  -9..9 (INVERSE, RREF, LINSOLVE with a column), 1×1 to 4×4 matrices built as combinations of 0 to 3 rows, so mostly rank-deficient (RANK, RREF, LINSOLVE),
  fractions p÷q with |p| ≤ 9 and q ≤ 9 (INVERSE 4×4, RREF 3×4, LINSOLVE 4×4 with a column), and LINSOLVE with a 4×4 B:
  0 wrong. 15 of the 300 with a 4×4 B said TOO_LONG, each past the line; no INVERSE did.
- **Filled lines:** 960 (c53/fill.py and fill-judge.py, seed 5353), 0 wrong; 240 INVERSE and 464 LINSOLVE answers
  are past the line or 2^62 and say TOO_LONG, each one judged so by the reference.
- **The read-back, falsified:** with a planted +1 on the first entry of the answer, INVERSE and LINSOLVE both refused
  and RREF printed the wrong `[[2,0],[0,1]]`, as it has no read-back; restored, all three right again.
- **052 unmoved:** doc-examples.py 3,691 of 3,691, and matrix-values.py's 2,663 cases at 16,384 and 8,800 B, 0
  wrong, every control caught.
- **Line lengths** (c53/forms.py, seed 530, 2,000 answers a set, worked in Python):

| set | entry by entry past 191 B | over one number past 191 B | longest over one number |
|---|---|---|---|
| INVERSE 4×4, 10..99 | 1,980 | 0 | 139 |
| INVERSE 4×4, -99..99 | 1,999 | 0 | 152 |
| INVERSE 4×4, fractions | 1,795 | 0 | 191 |
| LINSOLVE 4×4 and 4×1, -99..99 | 0 | 0 | 62 |
| LINSOLVE 4×4 and 4×4, -9..9 | 97 | 0 | 113 |
| LINSOLVE 4×4 and 4×4, -99..99 | 2,000 | 0 | 185 |
| LINSOLVE 4×4 and 4×1, fractions | 0 | 0 | 75 |
| RREF, four sets (rank 2 and 3, fractions) | 0 | 0 | 90 |

abacus's own sample (SymPy, seed 53, #22521) had 1,979 and 2,000 entry by entry past the line for the first two rows,
0 over one number, longest 139 and 154 B.

One fault in my own instrument, owned: the first runs of sample.py, forms.py and ffgj.py drew a fresh coefficient
for every entry of a "rank-deficient" matrix, so few were rank-deficient. Caught by a rank-3 RREF printing the
identity; fixed, and every figure above is from the fixed runs.

## 10. Stack and time on the S3

The frames (S3, -fstack-usage): mat_gj 112 B and mat_red 112 B, below mat_det's 176 B; each is called after its
operands are worked, so neither is on the stack during the recursion. The build's device bench adds the four
operations' worst calculator lines and measures stack and time; not yet measured on the chip.

## 11. The older sets

abacus's grep (#22526): `INVERSE(`, `RANK(`, `RREF(` and `LINSOLVE(` appear in no hidden set's inputs (0 hits over
every .tsv, .jsonl and .gz in 56 hidden-set folders; `DET(` counts 141 and `SQRT(` 6,794 in the same .tsv files).
Predicted: 0 moves, measured at acceptance. The names are read only in the matrix call.

## 12. The checks the build adds

- **matrix-values.py** gains the four operations: the built, random and filled cases of §9, judged against Python's
  fractions at h052's arenas, with the normal form of §8 byte for byte and controls that must fail.
- **Example rows** (work/053-examples.txt) for every row of §1 and §4, run by doc-examples.py.
- **Mutants** (scripts/mutants.py), each required red: the read-back off for INVERSE and for LINSOLVE (abacus (1)),
  the pivot search starting at 0, the swap left out, the exact division by the previous pivot replaced by 1, the
  rank not counted, INCONSISTENT and MANY_SOLUTIONS swapped in order, the identity's 1s left out, D's sign or gcd not
  normalized, and the mark rule off.
- **ASan:** scripts/matrix-asan.sh over the new cases.
- **Size:** scripts/size-s3.sh against decision 105's line (§13).

## 13. Size

S3 text by scripts/size-s3.sh (the IDF container), a95842c measured at 326,819 B; each subset built through the
prototype's mask:

| built | S3 text | cost |
|---|---|---|
| INVERSE alone | 329,283 | +2,464 |
| RANK alone | 328,503 | +1,684 |
| RREF alone | 328,367 | +1,548 |
| LINSOLVE alone | 328,752 | +1,933 |
| RANK and RREF | 328,569 | +1,750 |
| all four | 329,573 | +2,754 |

All four leave 2,203 B under decision 105's 331,776 B. 052 grew 35% from its prototype (+7,616 B) to its release
(+10,295 B); the same here is about 3,720 B, which fits with little to spare. If the build passes the line, the raise
goes to Michael as its own question before the src GO.

## 14. abacus's rulings (#22532)

abacus worked §1's nine rows again by hand, checked §3's scaling for [A|I] ((SA)^-1×S = A^-1) and §6's step from
2^(62w), and got about 2,982 bits from Hadamard on two order-3 minors against §6's 2,984.

1. A read-back miss is UNDECIDED (§5): abacus's to rule, not Michael's.
2. The mark rule on the operands, accepted, with its difference from 052's stated (§8).
3. →DEC entry by entry, accepted (§8). abacus names 2 and 3 to Michael beside A227, as following from CAS 019's rules.
4. h053 runs at 2,048, 8,800 and 16,384 B under 052's wording: at 8,800 every line the rule prints gets its answer,
   NO_ROOM at 2,048 is lawful, and NO_ROOM at 8,800 or 16,384 counts WRONG.
5. INCONSISTENT when B's columns hold a pivot, with or without a free column (§4); the mutant stays.

A227 is answered; the build is §15.

## 15. The build

Off b9c04c1 (1.18.0's src), Michael's A227 as recommended and abacus's five rulings (§14) applied to p1's code:

- **What changed from p1:** the mask is gone; a read-back miss says UNDECIDED; LINSOLVE gets the one-number form;
  a marked answer and every answer under →DEC print entry by entry. The one-number form is its own function
  (mat_over, after the matrix work): it finds D one denominator at a time, checking 2^62 at each and giving the arena
  back, then prints the integers through 052's mat_print, then ÷D. The first build kept D's wide integers live and at
  2,048 B ran out where →DEC's entry-by-entry retry didn't, so 19 answers there came back in the other form (caught by
  scripts/matrix-solve.py; abacus's ruling (4) allows only the same answer or NO_ROOM there).
- **Frames:** no recorded frame moved, on the host (573 as recorded, 4 new: mat_gj 192, mat_over 176, mat_red 176,
  mt_new 64) or on the S3 (572 as 1.18.0's, rebuilt from its src for the comparison; 4 new: mat_gj 112, mat_red 112,
  mat_over 112, mt_new 32). Getting there: mat_name returns the name's id beside its length (no out-parameter in
  parse's frame), and LINSOLVE's second argument rides closer's one-argument mk call; a separate branch there moved
  mat_print's host frame 144 to 160 through gcc's inlining elsewhere, found by applying p1's hunks one at a time.
- **§5's lawful TOO_LONG through casim_run** prints entry by entry, OK (§5); casim_matrix still says TOO_LONG. This
  follows from abacus's →DEC ruling and CAS 019 rule 5, and is new against §5 as abacus read it. For abacus to rule.
- **scripts/matrix-solve.py** (make check), in place of §12's "matrix-values.py gains the four": 5,082 seeded cases
  through golden_check (casim_run) at 16,384, 8,800 and 2,048 B, worked in Python's fractions, judged byte for byte:
  random 4×4 at -99..99 and -9..9, rank-deficient built ones, fractions, typed decimals, entries near 2^62, sizes
  refused (3,270 in all), the four composed with 052's operations (1,350), 288 lines filled to 191 bytes, 120 built
  where D passes 2^62 while the entries fit (§5), and 54 fixed rows (§1, §4, the marks, nesting 42 and 43, SYNTAX
  offsets). 0 wrong; 6,019 controls caught. Forms judged: over one number 1,261, entry by entry 717, marked 321,
  again by →DEC 120,
  past the line 84, RANK's count 392. 2,048 B gave NO_ROOM for 1,290, each lawful (ruling (4)); 8,800 B equal to
  16,384 B for all.
- **scripts/readback-check.sh** (make check): +1 planted on the first entry before the read-back; INVERSE and
  LINSOLVE say UNDECIDED, RREF prints the planted value.
- **Mutants:** 19, mat053-*: both read-backs off, the pivot search from 0, no swap, ÷1 for the previous pivot, the
  rank not counted, the rows unscaled, the status order, SINGULAR off, the identity's 1s, LINSOLVE's size check, its
  rows, D as the denominators' product, the form on RREF, the form not on the last operation only, the form under
  →DEC, the mark off, B's mark, the pack off. All 19 caught (in 4 runs); the two read-back ones by
  readback-check.sh, after its plant first sat on the line those two edit (it stopped them with no FAIL, so they
  weren't counted until the plant moved to the line before the read-back's comment).
- **Examples:** work/053-examples.txt, 35 rows, each value worked in Python's fractions or by hand (the composed and
  decimal rows); docs/language.md gains 7 rows and the statuses 16 to 18.
- **ASan** (scripts/matrix-asan.sh, now running matrix-solve.py too): clean, 0 wrong, its control stopped.
- **Size:** S3 text 329,822 B, +3,003 over 1.18.0 (the prototype's four were +2,754), 1,954 B under decision 105's
  331,776 B. No raise.
- **Arena:** the most any of the 4,869 calculator lines needed, by the CLI's --min-arena, was 3,616 B (§7 said 3,600
  for p1's 960); 974 need more than 2,048.
- **Device bench (an ESP32-S3, DEVICE PASS):** 11 rows, each the host's answer. Stack at most 4,624 B (INVERSE( and
  LINSOLVE( nested 42 deep), below 052's 5,360; the budget is unchanged, 11,744 of 12,288. Slowest 23.8 ms (a 4×4
  LINSOLVE( of fractions by a 4×4 of integers); the 3,616 B line 10.6 ms.
- **Older sets:** make test green; the golden corpus and every older check unmoved.

## 16. Pinned for h053 (abacus #22654), each measured at 838f933 through the command line (casim_run)

1. **Plain parentheses aren't an operation**, as in 052's nesting: `(INVERSE([[1,2],[3,4]]))` prints
   `[[-4,2],[3,-1]]÷2`, and `((LINSOLVE([[1,2],[3,4]],[[5],[6]])))` prints `[[-8],[9]]÷2`.
2. **An inner status is the text's status:** `INVERSE([[1,2],[2,4]])×[[1],[1]]` and `RANK(INVERSE([[1,2],[2,4]]))`
   are SINGULAR, `LINSOLVE([[1,2],[2,4]],[[1],[3]])+[[1]]` is INCONSISTENT, `LINSOLVE([[1,2],[2,4]],[[1],[2]])×2` is
   MANY_SOLUTIONS. The first refusal stops the work, as in 052.
3. **SIZE_MISMATCH comes before the other three:** the sizes are checked before the reduction, so INVERSE of a
   matrix that isn't square is SIZE_MISMATCH whatever its rank (`INVERSE([[1,2,3],[2,4,6]])`), and so is LINSOLVE
   with B's rows not A's, whatever A is (`LINSOLVE([[1,2],[2,4]],[[1],[3],[4]])`). This narrows §4's "unspecified"
   for these four statuses.
4. **1×1:** `INVERSE([[0]])` SINGULAR, `LINSOLVE([[0]],[[0]])` MANY_SOLUTIONS, `LINSOLVE([[0]],[[1]])` INCONSISTENT,
   `INVERSE([[2]])` `[[1]]÷2`.
5. **Rule 5's rerun with an entry that ends:** when the one-number form fails and an entry ends as a decimal, the
   rerun's answer holds a decimal, so it is DECIMAL_FORM (the command line prints the status alone on a line, then
   the answer): `INVERSE([[2,0,0],[0,3037000507,0],[0,0,3037000537]])` (D = 2×p×q, past 2^62) prints DECIMAL_FORM, then
   `[[0.5,0,0],[0,1÷3037000507,0],[0,0,1÷3037000537]]`; the same for `LINSOLVE` of that matrix with B all 1s. When
   the entry-by-entry line passes 191 bytes too, it is TOO_LONG (84 of scripts/matrix-solve.py's answers).
6. **RANK is a count, never marked** (§8), in a composition too: `RANK([[0.5,1],[1,3]])÷4` prints `1÷2`, not 0.5.
7. **Not square:** RREF of 4×2 and 2×4 answers (`RREF([[1,2,3,4],[2,4,6,9]])` is `[[1,2,3,0],[0,0,0,1]]`), and
   LINSOLVE with A 4×2 and a consistent B answers X, 2×k, over one number
   (`LINSOLVE([[1,1],[1,-1],[2,0],[0,2]],[[1,0],[0,1],[1,1],[1,-1]])` is `[[1,1],[1,-1]]÷2`); inconsistent, it is
   INCONSISTENT (§3).
