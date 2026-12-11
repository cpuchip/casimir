# CAS 052: matrices with numbers

Status: ACCEPTED by abacus at 74fb1ca (#22350; its record is abacus e1a1e33,
docs/evidence/2026-12-11-cas-052-acceptance/README.md: h052 0 WRONG of 1,278 records). RULED by abacus (#22226, below)
and by Michael (A225, all four as recommended); before that BLUEPRINT with its prototype (§9),
5abd5a3. Named by abacus #22214 (2026-12-11) on casim's
proposal #22213: phase 4's first unit in work/roadmap.md, matrices with numbers only, in the library and on the command
line (Michael's answer 3 of 2026-11-24), up to 4×4 (his answer 4). The inverse, rank, RREF and A×X=B are the second
unit; letters get a ruling of their own; the calculator's entry and display screens are a firmware unit after. casim
writes the unit; abacus writes the hidden set (h052, SymPy as the oracle and a second path, casim gets only its hash)
and the Accepted section. The prototype is off 8fe6dfa, whose src differs from v1.17.0's (deeeab7) by one comment line; "1.17.0" figures are
the release's, and the prototype's were measured on 2026-12-11.

**abacus's rulings so far (#22218):** (1) the width is 50 limbs of 32 bits at the most, on the condition that this
file derives the bound (§6), since a wrong refusal under the printed rule counts as WRONG in h052; (2) the promise
holds at every arena the calculator runs: the work area is sized to the matrix, and this file states the arena
condition (§7); h052 runs at 2,048, 8,800 and 16,384 B; (3) ÷0 is UNDEFINED, as 1÷0 is (CAS 008 rule 5, abacus
#22220), never a refusal by width, and a zero determinant prints 0; (4) before acceptance the device bench measures
the evaluator's stack after the split and the time of the worst case that fits a calculator line (§10), and the build
commit gives the parse host frame's move its own line.

**abacus's rulings on §14 and the build (#22226), after checking §6 line by line:**
1. Values between operations are held at 62 bits, and §5's second half is part of the rule. The rule depends on
   grouping, so h052 makes each intermediate value by the parser's grouping (A×B×C as (A×B)×C, 2×A×A as (2×A)×A): a
   value refused under that rule is right, and any other refusal is WRONG.
2. NOT_DIFFERENTIABLE naming the construct, as casim.h's status already says; how the firmware shows it on the
   matrix screens is Michael's when that unit comes.
3. A text with no matrix is read as a number. h052's second path: for every such text simplify folds to a rational,
   matrix prints simplify's answer byte for byte.
4. CAS 019's mark. h052's second path: each entry prints as simplify prints that entry's own expansion (Σ a_ik×b_kj
   written out for a product, the cofactor sum for a 4×4 determinant, k×a for a number times). A difference is a fault
   in one of them.
5. §7's per-call width gets two mutants in scripts/mutants.py, one limb short and one bit short of the bound, each
   required red on matrix-values.py's built cases.
6. If the least arena for a calculator line is above 2,048 B (§7 (1)), h052 judges NO_ROOM at 2,048 against the
   condition the README states, not a promise.

**Michael's (ask A225 on T99, promoted by abacus), answered "All four as recommended":** the names `DET(` and
`TRANSPOSE(`, SIZE_MISMATCH for sizes that don't fit, TOO_LONG past 2^62, and a bare `[1,2,3]` refused. §2 and §4
were then pinned on abacus's seven questions for h052 (#22254), each answer measured on the build.

## 1. What a student gets

```
casim matrix "[[1,2],[3,4]]×[[5,6],[7,8]]" RAD      0 [[19,22],[43,50]]
casim matrix "DET([[1÷2,1÷3],[1÷4,1÷5]])" RAD        0 1÷60
casim matrix "TRANSPOSE([[1,2,3],[4,5,6]])" RAD      0 [[1,4],[2,5],[3,6]]
casim matrix "2×[[1,2],[3,4]]-[[1,1],[1,1]]" RAD     0 [[1,3],[5,7]]
casim matrix "[[0.5,1],[2,3]]×[[1],[0.25]]" RAD      0 [[0.75],[2.75]]
```

The first four are the prototype's output (§9). The fifth is this file's rule for decimals (§8), which the prototype
doesn't do yet: it prints fractions.

## 2. The text

- **A matrix:** `[` rows `]`, the rows separated by `,`, each row `[` entries `]` with its entries separated by `,`;
  1 to 4 rows of 1 to 4 entries, every row the same length. Rows of different lengths (`[[1,2],[3]]`), a fifth row or
  a fifth entry in a row are SIZE_MISMATCH (§4.2). An empty matrix or row (`[]`, `[[]]`), an empty entry (`[[1,]]`)
  and a space anywhere (`[[1, 2]]`) are SYNTAX at the offset, as in every Casimir text: 1, 2, 4 and 4.
- **An entry:** any text the other operations read that simplify folds to an exact rational: `-3`, `1÷2`, `0.25`,
  `SQRT(4)`, `2^10`, `SIN(π÷6)` (the angle mode is the call's). One that doesn't fold to a number is NOT_NUMERIC (`X`,
  `π`, `SQRT(2)`), and one past 2^62 is TOO_LONG (`2^70`, which simplify keeps as written). The prototype gives `2^70` NOT_NUMERIC;
  the build tells the two apart by canon's flag for a number left apart past 2^62. An entry that folds through letters
  is its value: `[[X-X]]` and `[[0×X]]` are `[[0]]`.
- **An expression:** matrices and numbers with `+`, `-`, `×`, `÷`, a leading `-` and parentheses, and the two names
  (§4.1) applied to a matrix. The other operations' grammar holds otherwise: implied products aren't read (`2[[1]]` is
  SYNTAX 1 and `[[1]][[2]]` SYNTAX 5, where the second factor starts), and `^` groups as the call's model says.
- **A part with no matrix in it** (no `[` and neither name) is one number, folded whole by simplify as an entry is:
  the whole text, or an operand. So `2^40×2^40÷2^30` prints 1125899906842624, as simplify does, and so does
  `[[1]]×(2^40×2^40÷2^30)` inside its brackets. §5's 62 bits between operations apply to the values the matrix walk
  makes, each part that holds a matrix or a name: `[[1]]×2^40×2^40÷2^30` groups as ((`[[1]]`×2^40)×2^40)÷2^30, and
  its second product is past 2^62, so it is TOO_LONG.
- **Not read** (each refused, §4): a bare row `[1,2,3]` (A225), a nesting deeper than rows (`[[[1]]]`), a matrix to a
  power (`[[1,2],[3,4]]^2`), a matrix divided by a matrix (the inverse is the second unit), a matrix inside any other
  function (`ABS([[1]])`), and `=`. A relation (`<`, `>`, `≤`, `≥`, `≠`) is SYNTAX at its offset, as in every
  operation but solve (CAS 050): `[[1]]<[[1]]` is SYNTAX 5.
- **Read only in this call.** The parser reads `[` as a row and the names as names only when the matrix call sets
  its flag. Every other operation refuses `[` as now (NOT_DIFFERENTIABLE `[`), and reads `DET(` and `TRANSPOSE(` as
  now (SYNTAX). Measured on the prototype: the same answers as 1.17.0's for `[1,2]` in simplify and derive, `DET(X)`
  in simplify and `TRANSPOSE(X)=1` in solve.

## 3. What each operation does

| Text | Needs | Gives |
|---|---|---|
| A+B, A-B | the same size | entry by entry |
| A×B | A's columns = B's rows | the product |
| k×A, A×k | k a number | each entry times k |
| A÷k | k a number | each entry over k; k = 0 is UNDEFINED |
| -A | | each entry negated |
| DET(A) | A square | a number: 0 when A is singular |
| TRANSPOSE(A) | | rows as columns |
| numbers with + - × ÷ | | a number (DET(A)+1, DET(A)×DET(B)) |

A number with a matrix under + or -, and DET or TRANSPOSE of a number, are size mismatches (§4.2). A text with no
matrix in it is read as a number: `2+3` gives 5, `X+1` is NOT_NUMERIC. A number that comes from a matrix (a DET)
combines with + - × ÷ only; `DET(A)^2` is refused (§4.4), while `2^3` inside an entry is an entry.

**The determinant:** fraction-free elimination (Bareiss) on the rows scaled to integers. Row i is multiplied by L_i,
the lcm of its denominators; elimination gives det of the scaled matrix exactly, with a row swap where a pivot is 0
(its sign kept), and 0 when the pivot's column is 0 from the pivot down; the answer is that over L_1×…×L_n, reduced. No
division is inexact, so the work is integers throughout (§6).

**The API:** `CASIM_MATRIX` appended to casim_op after CASIM_SUM (so no number moves), through casim_run with the
text's model and the angle (whose CASIM_PRINT_DECIMAL bit is read, CASIM_COMPLEX ignored), and the direct call
`casim_matrix(eqn, angle, out, cap, arena, arena_cap)`, as casim_sum has both. casim_step is BAD_ARG for it (no steps
this unit). The CLI: `casim matrix "<text>" RAD|DEG|GRAD`.

## 4. Refusals

| Case | Status | Note |
|---|---|---|
| sizes that don't fit the operation, or a literal's rows | SIZE_MISMATCH, new (A225) | status 15, appended at casim_status's end; the CLI prints `SIZE_MISMATCH` alone |
| a number past 2^62 (§5) | TOO_LONG (A225) | also the line: an answer past 191 bytes or cap |
| ÷0 | UNDEFINED | abacus #22220 |
| an entry that isn't a number | NOT_NUMERIC | letters: their own ruling later |
| a construct this unit doesn't read | NOT_DIFFERENTIABLE, out naming it | the house's refusal by name |
| the work area doesn't fit the arena | NO_ROOM | the condition in §7 |
| a text that doesn't parse | SYNTAX, out its offset | as every operation; a relation too |

1. **The names (A225, as recommended):** `DET(` and `TRANSPOSE(`; they read as the math. TRANSPOSE costs 10 of the
   line's 191 bytes.
2. **Size mismatch (A225, as recommended):** a new status, so a student is told why. It covers A+B and A-B of
   different sizes, A×B with A's columns not B's rows, a number plus a matrix, DET of a matrix not square, DET or
   TRANSPOSE of a number, and a literal whose rows differ in length or pass 4 (§2).
3. **Past 2^62 (A225, as recommended):** TOO_LONG, since it already means the answer doesn't fit.
4. **Refused by name** (out holds the construct, as simplify's `[` does):
   - `^` when a matrix or a DET is on either side: `[[1]]^2`, `DET([[1]])^2`, `2^[[1]]`;
   - `÷` with a matrix as divisor: `[[1]]÷[[1]]`, `1÷[[1]]`;
   - `=`, with or without a matrix (`1=1` too, which simplify keeps as an equation, not a number);
   - another function around a matrix: its name as typed, without the `(`, so `ABS([[1]])` gives `ABS` and
     `SIN([[1]])` gives `SIN`;
   - `[` for a nesting deeper than rows (`[[[1]]]`) and for a bare row (`[1,2,3]`, A225).
5. **Where two faults meet:** SYNTAX comes first, since the whole text is parsed before anything is worked. Past that,
   which fault's status a text gets is unspecified: it is one of its faults', and h052 keeps such rows out. (The
   build's order, for the record and not promised: a construct refused by name other than `[` and `÷` is found before
   any work; a literal's rows are checked before its entries; operands are worked left to right, before their
   operation's own fault. So `[[X]]+[[1,2]]` is NOT_NUMERIC.)
6. **`--decimal`** (CASIM_PRINT_DECIMAL, CAS 019 rule 6) prints every entry by CAS 002's rule, a decimal when it
   terminates, the same as `simplify --decimal` gives on that entry's own expansion (§8): `[[1÷3]]×[[3÷4]]` prints
   `[[0.25]]`, and `[[1÷3]]` stays `[[1÷3]]`.

## 5. The rule printed on the answer

The rule, as the README and the notes say it: **an answer is printed when every number in it is below 2^62, in
numerator and denominator, and so is every number in each value made on the way that holds a matrix or a name
(`DET(`, `TRANSPOSE(`), made in the parser's grouping. A part of the text with no matrix and no name is one number,
folded whole by simplify as an entry is, so nothing inside it is held to 62 bits; it is TOO_LONG only when what
simplify folds it to is past 2^62 (`2^70`).** A refusal by width under it is a fault, counted WRONG in h052 (abacus
#22218). The second clause is #22266 (4), which h052 judges against (abacus #22292).

**Nesting** (measured on the build at 8,800 and 16,384 B, the same at both): parentheses nested around a matrix,
`[[1]]+([[1]]+(…))`, `2×(2×(…[[1]]…))` or `TRANSPOSE(TRANSPOSE(…))`, answer to 42 nestings and are NO_ROOM from 43,
a level of the depth guard's 44 each. A part with no matrix nests as simplify's does, two levels a nesting: `1+(` and
`2×(` answer to 22 and are NO_ROOM from 23, the whole text or an operand. Inside an entry the same nest answers to 21
and is NO_ROOM from 22, since the matrix walk has taken a level before the entry is folded. A minus sign (`-(-(…))`)
and plain parentheses aren't levels, as in simplify: 95 nestings answer.

The second half is this file's proposal, for abacus: each value the expression makes is held as Casimir's numbers
are, 62-bit rationals, between operations. One operation on typed matrices (the common case, and every row of §1) is
covered by the first half alone. For a chain, `A×B×C` is refused TOO_LONG when A×B has a number past 2^62 even if the
whole product would fit. The alternative is to carry the wide integers from one operation to the next: a 4×4 of wide
rationals at the bound is 16 × 2 × 204 B, about 6.5 KB per value, past what §7's arenas allow.

## 6. The width: why 1,494 bits, so 50 limbs

Every entry is p/q with |p| < 2^62 and 1 ≤ q < 2^62 (Casimir's rationals, "rationals, exactly" in src/casim.c). n ≤ 4.

**The determinant.**
- Row i is scaled by L_i = lcm(q_i1, …, q_in) ≤ q_i1×…×q_in < 2^(62n). The scaled entry is
  e_ij = p_ij × (L_i ÷ q_ij), and L_i ÷ q_ij ≤ the product of the row's other n-1 denominators < 2^(62(n-1)), so
  |e_ij| < 2^62 × 2^(62(n-1)) = 2^(62n). For n = 4, |e_ij| < 2^248; write s = 62n.
- Hadamard's inequality: a k×k minor of the scaled matrix is at most the product of its k rows' lengths, each row
  below sqrt(k) × 2^s, so |minor| < k^(k/2) × 2^(ks).
- Bareiss's property (Sylvester's identity): after the step with pivot k (0-based), the entry in row i and column j
  (both past k) is exactly the (k+2)×(k+2) minor on rows 0..k and i, columns 0..k and j, of the scaled matrix with its
  rows as swapped. A swap permutes rows, so the bound holds.
- The step computes E_kk×E_ij - E_ik×E_kj and divides it exactly by the previous pivot. Each of the four factors is a
  (k+1)×(k+1) minor. The largest is the last step, k = n-2, where they are (n-1)×(n-1) minors:
  each below (n-1)^((n-1)/2) × 2^((n-1)s). For n = 4: 3^1.5 × 2^744 < 2^746.4.
- Each product is below 2^1492.8 and the difference below 2^1493.8, so the work needs 1,494 bits and a sign: 47 limbs
  of 32 bits.
- The determinant of the scaled matrix is a 4×4 minor, below 4^2 × 2^992 = 2^996, and L_1×…×L_4 < 2^992. Their gcd
  and the two exact divisions that reduce the answer work inside those.
- The implementation's multiply refuses when the two factors' limbs add past the width (a check by limbs, not bits).
  Each (n-1)×(n-1) minor is below 2^746.4, so 24 limbs, and two of them make 48. So the width the code needs is 48 at
  n = 4; 50 is that with 2 limbs of margin.

**The product.** Entry (i, j) of A×B is Σ_k (p_ik × p'_kj) ÷ (q_ik × q'_kj), n terms. The work adds them over the
product of their denominators and reduces at the end: that denominator is below 2^(124n) = 2^496 at n = 4, and the
numerator below n × 2^(124n) = 2^498. 16 limbs, inside the 50.

**+, -, a number times, ÷ a number:** two terms, below 2^125: 4 limbs.

**Measured** on the prototype, at a fixed width set at compile time (§9): 400 cases built at the bound's shape (§12),
each with an answer below 2^62, so each must print. Wrongly refused: 8 limbs 265, 16 limbs 128, 32 limbs 62, 40 limbs
54, 48 limbs 0. The 1,500 random cases of seed 2 (sizes 1 to 4, entries small to 62-bit) print right at 8 and 16
limbs, so random draws don't reach the width, and only the built cases test it (§9 lists every run). (My #22217 called the 8-limb plant
512 bits; it is 256. Corrected in #22223.)

## 7. The work area and the arena

The prototype's work area was fixed: 24 wide numbers of 196 B (48 limbs) whatever the matrix, so DET of a 2×2 needed
5,194 B of arena. The build sizes each value from its operands (abacus #22228 accepted this in place of a per-call
width):

- **Each wide integer is made at the size its operation can reach,** exactly: a product bitlen(a) + bitlen(b) bits, a
  sum or difference max + 1, an exact quotient bitlen(a) - bitlen(b) + 1. Each records its limbs and its bits, and
  wz_room checks both before any limb is written, so a size one short refuses (TOO_LONG) and never writes past. §6 is
  the bound on what these sizes add up to, so on the arena; it no longer sets a width.
- **What is dead is given back as the work goes:** the product's running sum is packed down after each term, the
  determinant's values after each row's scale and each Bareiss step, each operation's result is moved down over its
  operands, and the entries' canon work and each printed entry are dropped (as td_drop does).
- **Measured** (the CLI's --min-arena, to the byte):

  | Texts | The most a text needed |
  |---|---|
  | matrix-values.py's generated lines (600 line cases, and the random and built ones within 191 bytes) | 2,200 B |
  | 3,000 line cases at each of the seeds 7, 8, 9 and 10 | 2,256 B, (A×B)×(C×D) of 4×4 integers |
  | 32 of `[[1]]` summed (191 bytes), the densest chain of matrices | 2,704 B |
  | a 1×1 whose entry is 31 of -1÷3 summed | 5,952 B |
  | the same sum with no matrix (simplify's path, ruling 3) | 6,080 B, as simplify needs |
  | longer texts that print (the library's) | at most 6,144 B (the --least tiers) |
  | longer texts refused past 2^62 | at most 12,288 B (the tiers), so NO_ROOM below it |

  Taking out the product's pack raises the generated lines' most from 2,200 to 2,472 B.

**The condition the README states:** at the calculator's 8,800 B, every line the rule prints gets its answer, in
every case measured; the most a line needed is simplify's own 6,080 B. Below 8,800, NO_ROOM may come first, so h052's
2,048 judges NO_ROOM against this (ruling 6). An earlier draft put 2,560 B on a line with a matrix; the chain of 32
`[[1]]` needs 2,704, so that figure was wrong and is not stated. matrix-values.py judges every case at 8,800 B, and the
generated lines at 2,304 B as a gate on the work's growth (a regression check, not a promise).

**Flat chains** (`A+B+C+…`, `1+1+…+1`, `------A`, `2×2×…×A`) are worked down their left side by a loop, a level for the
chain and one for each right operand, as simplify's canon walks a sum. Before this a chain of more than 44 links was
NO_ROOM by the depth guard where simplify answers (`1+1+…+1`, 96 of them, under the matrix call). Right nesting
stays bounded by the guard, as in simplify: §5 gives each family's depth in nestings.

## 8. How the answer prints

- `[[a,b],[c,d]]`: rows in order, no spaces; each entry printed as a number prints in every other answer (`-3`,
  `1÷2`, `0.75`). A number answer prints alone.
- **Decimals (CAS 019 rules 2, 3 and 6):** an entry made from a typed decimal prints as a decimal when it terminates,
  as simplify's numbers do: today `0.5+1÷4` prints 0.75 and `1÷3+0.5` prints 5÷6. Each entry carries the mark, by the
  rule simplify's own folding follows (the build read it off simplify, one probe per branch, before writing it):
  - a product of numbers is marked when any factor is, unless its value is 0 or 1 (`2×0.5` is `1`; -1 keeps it);
  - a sum is marked when any term is, unless its value is 0;
  - -A and TRANSPOSE( keep each entry's mark, DET( of a 1×1 keeps its entry's, and a lone number its own.
  A product entry and a determinant are computed as one sum of products, so they follow the two rules above as
  simplify does for the expansion written out (ruling 4's second path). A compound text is judged one operation at a
  time, as the text groups: simplify's own answers depend on how a sum is written (`-(2×0.5)+1÷4` is `-3÷4`, but
  `-2×0.5+1÷4` is `-0.75`), so its expansion is the second path for one operation only. CASIM_PRINT_DECIMAL prints
  every number by CAS 002's rule. The prototype printed fractions throughout.
- **The line:** an answer past 191 bytes, or past cap, is TOO_LONG with out "" (CAS 003's rule). A 4×4 of entries
  above about 9 bytes each doesn't fit.

## 9. The prototype (throwaway, 482 lines off 8fe6dfa; work/052-proto.diff)

It has the syntax of §2 (both names, rows up to 4), the operations of §3 but number-with-number, fixed-width wide
integers (48 limbs, a compile-time constant), the determinant of §3, the products and sums by wide rationals, and
UNDEFINED and TOO_LONG for every refusal.

- **S3 text** (scripts/size-s3.sh, espressif/idf:v5.4.2): 324,140 B, +7,616 over 1.17.0's 316,524, leaving 7,636 of
  the 15,252 B under decision 105's 331,776.
- **S3 frames** (its .su): mat_eval 208 B (mat_eval_ inlined into it; it recurses), casim_matrix 208, the wide
  integer and wide rational routines 48 or less, mat_vec 32. parse's S3 frame is 128 at both 1.17.0 and the
  prototype. The largest frames are unchanged: do_sum_ 672, ss_walk.constprop 576, do_factor 544.
- **Host frame table:** parse moved 224 to 240 B (the `]` path's two new locals); make check fails on it until the
  table is re-recorded, on its own line in the build commit (abacus #22218).
- **Arena** (least, by halving on the CLI, to 8 B): DET of a 2×2 5,194 B; of a 4×4 of small integers 5,794; of the
  4×4 with entries 1÷(i+j), i = 0..3, j = 2..5 (answer 1÷423360000) 6,913; a 4×4 product 4,219; TRANSPOSE of a 4×4
  3,284; `2×A×A-3×A+I` for a 2×2 4,867.
- **Checks** against Python's fractions, every answer compared as printed text. Each run, its build, cases and
  seed:

  | Set | Build (limbs) | Cases | Seed | Wrong |
  |---|---|---|---|---|
  | random | 48 | 3,000 | 1 | 0 |
  | random | 48 | 1,500 | 2 | 0 |
  | random | 8 (planted) | 1,500 | 2 | 0, run twice |
  | random | 16 (planted) | 1,500 | 2 | 0 |
  | random | 48, the determinant's sign flipped (planted) | 1,500 | 2 | caught on the first cases |
  | built | 48 | 400 | 3 | 0 |
  | built | 8 / 16 / 32 / 40 (planted) | 400 each | 3 | 265 / 128 / 62 / 54 |

  The random sets' first 3,000 draws (seed 1) and 1,500 (seed 2) are different cases; "the same 1,500" means seed 2
  at each build. The corpus, 10,822 checks, and the decimal corpus (scripts/decimal-golden.py), 10,788 checks, 0
  failed. make check is otherwise green.
- **Host time:** the worst 4×4 at the bound (a 650-byte text) took about 0.2 ms over the CLI's start, averaged over
  200 runs. That is the host; the S3 is §10.

## 10. Stack and time on the S3

- **The split, measured** (build/s3/casim.su): the evaluator's recursion is one frame, mat_ev at 80 B with its
  dispatcher and the chain inline, a level for each right operand or function; the determinant (176), the product
  (112), the entry work and the printer (64) are out of line and add their frames once, at the deepest point. 44 levels
  are 3,520 B. §10's target was canon_'s 48 B; the build is 80. Keeping the chain out of line made it 64 + 48 = 112 B
  a level, so it is inline.
- **No existing frame moves,** on the S3 or the host's table. Three changes keep it so: the matrix flag sits in
  steps' padding in ctx (a field elsewhere grew ctx and moved eight S3 frames), the name check and the row builder are
  out of parse (parse moved 224 to 240 on the host before), and pp_roots calls ir_rat through an out-of-line pp_rat
  (gcc's inlining budget for the file, grown by this unit, inlined ir_rat there and moved pp_roots 112 to 128 on the
  S3).
- **The device bench** (scripts/device.sh, abacus #22218 (4)), run 2026-12-11 on the S3 (ESP-IDF 5.4.2, the
  chip at 32,768 B of arena): 17 matrix rows in scripts/measure.py, each answer equal to the host's (DEVICE PASS over
  every row of the bench). Stack is the worker's use less an idle worker's 528 B; times are the median of the runs.

  | Row | Text | Stack | Time | Arena |
  |---|---|---|---|---|
  | [[1]]+( … ) 42 levels deep | 341 B | 4,624 B | 2.9 ms | 4,136 B |
  | [[1]]×( … ) 40 deep around DET of a 4×4 | 370 B | 5,360 B | 4.9 ms | 4,656 B |
  | [[1,0],[0,1]]×( … ) 41 deep around a product | 683 B | 5,360 B | 11.4 ms | 8,160 B |
  | each operation on a 4×4 of 1÷p (×, +, -, k×, ÷k, -A, TRANSPOSE, DET) | 86-131 B | 1,456-2,160 B | 3.5-12.1 ms | up to 1,712 B |
  | the slowest calculator line, (A×B)×(C×D) of 4×4 integers | 188 B | 2,240 B | 6.5 ms | 2,256 B |
  | a line DET that prints (-3330) | 170 B | 1,504 B | 6.3 ms | 2,080 B |
  | a line DET refused past 2^62 | 174 B | 1,344 B | 3.0 ms | |
  | the densest chain, 32 of [[1]] summed | 191 B | 1,344 B | 1.8 ms | 2,704 B |

  The most a matrix row used is 5,360 B of stack, under the bench's worst of 11,360 B (an STU power chain), which
  is unchanged; the budget stays 11,744 of 12,288 B. The slowest row is the 4×4 product of fractions at 12.1 ms (its
  answer TOO_LONG for the line), and the slowest calculator line 6.5 ms. The division bit by bit stays.

## 11. The older sets

- abacus's grep (#22218), over the input fields of every CAS hidden set (36 folders, h017 to h051, and the A, B and M
  jsonl files), for `\[|DET\(|TRANSPOSE\(`: 0 hits, with SQRT( at 44,479 and ^ at 66,055 as controls in the same run.
  abacus predicts 0 moves and measures it at acceptance.
- casim's, over the 70 input files casim holds (tests/golden/corpus.txt and decimal.txt, tests/golden/moved/, every
  work/*examples*.txt): 0 hits.
- By construction nothing else moves: `[` and the names are read only under the matrix call's flag (§2).

## 12. The checks the build adds

- **scripts/matrix-values.py in make check**, its oracle Python's fractions (Gaussian elimination and the
  definitions, written for it, no CAS): 2,663 cases, 1,600 random at every size and op, 400 built at §6's bound, 600
  calculator lines and the fixed cases (each refusal, the mark's branches by exact text, the chains), judged at 16,384,
  8,800, 2,304 and 2,048 B. Each answer is read back from its text; each entry's form is simplify's of its expansion;
  TOO_LONG for the line only when both the fractions and →DEC are past 191 bytes. The other operations still refuse
  `[` (simplify, derive, expand). Controls, 2,154 a run, each required to fail: an answer transposed, an entry's sign
  turned, a decimal mark turned, a TOO_LONG where the answer fits. Its failures print as FAIL lines, so the mutant
  harness counts them.
- **scripts/matrix-asan.sh** (`make matrix-asan`, abacus #22228): matrix-values.py through golden_check built with
  AddressSanitizer and 8 poisoned bytes after each wide integer (CASIM_WZ_REDZONE; the arena is one block, so plain ASan
  sees nothing inside it). Its control, the room check taken out and every value one limb short, must be stopped by
  ASan. The real build: clean and right, 2,663 cases. The two short-size mutants under it: caught by wrong answers
  (one limb short 627, one bit short 1,229, at 74fb1ca), with 0 ASan reports, since the room check refuses first.
  `scripts/matrix-asan.sh MUTANT ...` applies the named mutants to the real build's copy only, after the control is
  made from the clean src: run by hand, mat052-size-limb meets the control's own edit of the same line (abacus, at
  acceptance).
- **29 mutants** in scripts/mutants.py (mat052-*): the sizes (one limb and one bit short), the carries and the borrow,
  the quotient's sign, the gcd's twos, the swap's sign, the zero column, the pivot, the 62-bit rule, each size check,
  ÷ 0, TRANSPOSE, the bare row, the unfolded number, each mark branch, the arena given back (three places), the bracket
  flag, the chain's minus and order, and mat_has's right side. The room check alone is matrix-asan's control instead:
  with the sizes exact it never fires, so no answer shows it. h052 catches 23 of the 29 (abacus #22350). The other six
  and the gate that catches each, measured at 74fb1ca:
  - add-size (the column check of + and -): matrix-values.py's two fixed cases with the same rows and other columns,
    `[[1,2]]+[[3]]` and `[[1],[2]]-[[1,2],[3,4]]`, answer instead of SIZE_MISMATCH; h052's size rows still answer
    SIZE_MISMATCH without the check (abacus).
  - pack-off and drop-off (a dot product's running sum not packed down, and an entry's fold not given back):
    matrix-values.py's 2,304 B gate on generated lines, 6 and 367 wrong as NO_ROOM there; at 8,800 and 16,384 B every
    answer is right (0 wrong, rerun with MATRIX_ARENAS=16384,8800). The gate is a regression check on the work's
    growth, not a promise, so these two waste arena without changing an answer the README's condition covers.
  - mark-prod-one (a product of 1 marked): matrix-values.py's fixed decimal cases, 5 wrong (`[[0.5,1]]×[[2],[1÷4]]`
    prints [[1.25]] for [[5÷4]]), and work/052-examples.txt lines 45 and 48.
  - mark-prod-zero (a product of 0 marked): matrix-values.py's `[[0.5,1]]×[[0],[1÷4]]`, [[0.25]] for [[1÷4]].
  - mark-sum-zero (a sum of 0 marked): matrix-values.py's three fixed sums to 0 beside a fraction, as
    `[[0.5]]-[[0.5]]+[[1÷4]]` printing [[0.25]] for [[1÷4]].
- **work/052-examples.txt** (49 rows; each of the 32 answers worked again in Python's fractions) in doc-examples, and a
  matrix section in docs/language.md.
- **The corpus:** unchanged, and no matrix lines after all. The plan was to add them at acceptance, but the golden
  boundary checks (signs-golden.py and the rest) hash corpus.txt and decimal.txt whole against older commits, so 83
  appended lines would need each of them taught to strip them. Those lines are already checked: the 49 examples by
  doc-examples at every make check, and the bench's 17 matrix cases host against device by the bench.

## 13. Size

Measured: S3 text 326,819 B, +10,295 over 1.17.0's 316,524, leaving 4,957 B of decision 105's room. The estimate was
8.6 to 10.6 KB. abacus takes the number to Michael (#22214 (2)).

## 14. For abacus

1. §5's second half: values between operations held at 62 bits (recommended), or carried wide.
2. §4.4: refusal by name (NOT_DIFFERENTIABLE, out the construct) for `^`, a matrix divisor, `=`, other functions and
   deeper nesting, or another status.
3. §3: a text with no matrix read as a number (recommended, as the code costs nothing), or BAD_ARG.
4. §8: entries carry CAS 019's mark (recommended, so `[[0.5]]×2` prints as simplify would), or fractions throughout.
