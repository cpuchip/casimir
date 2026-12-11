# CAS 052: matrices with numbers

Status: RULED by abacus (#22226, below), A225 open with Michael; before that BLUEPRINT with its prototype (§9),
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

**Michael's (ask A225 on T99, promoted by abacus, open):** the names a user types, the size-mismatch status, the status
past 2^62, and whether a bare `[1,2,3]` is a matrix now. §4 marks each with the recommendation.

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
  1 to 4 rows of 1 to 4 entries, every row the same length. No spaces, as in every Casimir text.
- **An entry:** any text the other operations read that simplify folds to an exact rational: `-3`, `1÷2`, `0.25`,
  `SQRT(4)`, `2^10`, `SIN(π÷6)` (the angle mode is the call's). One that doesn't fold to a number is NOT_NUMERIC (`X`,
  `π`, `SQRT(2)`), and one past 2^62 is TOO_LONG (`2^70`, which simplify keeps as written). The prototype gives `2^70` NOT_NUMERIC;
  the build tells the two apart by canon's flag for a number left apart past 2^62.
- **An expression:** matrices and numbers with `+`, `-`, `×`, `÷`, a leading `-` and parentheses, and the two names
  (§4.1) applied to a matrix. The other operations' grammar holds otherwise: implied products aren't read, and `^`
  groups as the call's model says.
- **Not read** (each refused, §4): a bare row `[1,2,3]` (pending A225), a nesting deeper than rows (`[[[1]]]`), a
  matrix to a power (`[[1,2],[3,4]]^2`), a matrix divided by a matrix (the inverse is the second unit), a matrix inside
  any other function (`ABS([[1]])`), and `=` or a relation.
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
| sizes that don't fit the operation | SIZE MISMATCH, new (A225; alternative UNDEFINED) | appended at casim_status's end |
| a number past 2^62 (§5) | TOO_LONG (A225) | also the line: an answer past 191 bytes or cap |
| ÷0 | UNDEFINED | abacus #22220 |
| an entry that isn't a number | NOT_NUMERIC | letters: their own ruling later |
| a construct this unit doesn't read | NOT_DIFFERENTIABLE, out naming it | the house's refusal by name |
| the work area doesn't fit the arena | NO_ROOM | the condition in §7 |
| a text that doesn't parse | SYNTAX, out its offset | as every operation |

1. **The names (A225):** `DET(` and `TRANSPOSE(`, recommended; they read as the math. TRANSPOSE costs 10 of the
   line's 191 bytes.
2. **Size mismatch (A225):** a new status, so a student is told why; the alternative is UNDEFINED, which says only
   that there's no value. It covers A+B and A-B of different sizes, A×B with A's columns not B's rows, a number plus a
   matrix, DET of a matrix not square, and DET or TRANSPOSE of a number.
3. **Past 2^62 (A225):** TOO_LONG, recommended, since it already means the answer doesn't fit; the alternative is a
   status of its own.
4. **Refused by name** (out holds the construct, as simplify's `[` does): `^` with a matrix or a DET's number under
   it, `÷` with a matrix as divisor, `=` and the relations, another function's name with a matrix inside, and `[` for
   a nesting deeper than rows or (pending A225, recommended by abacus and casim) a bare row.

## 5. The rule printed on the answer

The rule, as the README and the notes will say it: **an answer whose every number is below 2^62, in numerator and
denominator, is printed; so is each matrix and number the expression makes on the way to it.** A refusal by width
under it is a fault, counted WRONG in h052 (abacus #22218).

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

The prototype's work area is fixed: 24 wide numbers of 196 B (48 limbs) whatever the matrix, so DET of a 2×2 needs
5,194 B of arena. The build sizes it to the call:

- **Each operation's width comes from its inputs,** by §6's bound with the actual numbers in place of 2^62: for a
  determinant, s is the largest scaled entry's bit length, and the width is two (n-1)×(n-1) minors' limbs plus one;
  for a product, the sum of the terms' denominator bits plus 2. A 4×4 of entries -9 to 9 needs 1 or 2 limbs where the
  worst case needs 48. So the width can't refuse an answer the rule promises, since it is the bound for those inputs.
- **Each operation grabs its area, computes and gives the area back,** so the arena's peak is the parse, the values
  the expression holds, and the largest single operation's area.
- The determinant's area is (n² + T) wide numbers of (4 + 4W) B, T the temporaries (8 in the prototype; the build
  will try for fewer). At the worst 4×4 (W = 48) that is 24 × 196 = 4,704 B with T = 8.

**The condition, stated on the answer:** NO_ROOM comes only when the arena can't hold the parse, the values and the
largest operation's area. The build measures, and the README states, the least arena at which:
1. every matrix text of at most 191 bytes (a calculator line) gets its answer under the rule: the number for h052's
   2,048, 8,800 and 16,384;
2. every 4×4 under the rule gets its answer, whatever its length: the library's number, where the worst case is about
   4.7 KB of work area plus a parse of a 650-byte text.

If (1) is above 2,048 B, the README says so and states the condition; it doesn't promise 2,048.

## 8. How the answer prints

- `[[a,b],[c,d]]`: rows in order, no spaces; each entry printed as a number prints in every other answer (`-3`,
  `1÷2`, `0.75`). A number answer prints alone.
- **Decimals (CAS 019 rules 2, 3 and 6):** an entry made from a typed decimal prints as a decimal when it terminates,
  as simplify's numbers do: today `0.5+1÷4` prints 0.75 and `1÷3+0.5` prints 5÷6. Each entry carries the mark; an entry
  made from a marked number is marked (a product's entry when any of its terms is; k×A's entries when k or the entry
  is; a DET when any entry is). CASIM_PRINT_DECIMAL prints every number by CAS 002's rule. The prototype prints
  fractions throughout; this is new in the build.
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

- **The split:** mat_eval's 208 B a level is about four times canon_'s 48, and the depth guard allows 44 levels:
  9,152 B. The build keeps only a dispatcher on the recursion (its target: canon_'s size or less), with the
  determinant, the product and the entry-by-entry work in out-of-line functions called from it, so they add their
  frames once at the deepest point and not at each level. The S3 .su gives the figure; the frame guard (1 KB) and the
  host table hold as now.
- **The device bench** (scripts/device.sh) gains matrix rows: the deepest nesting the guard allows, each operation at
  4×4, and the worst case that fits a calculator line for time (16 entries of about 10 bytes each, chosen to make the
  largest scaled entries). It reports the stack under docs/stack-gate.md's figure and the time, before acceptance
  (abacus #22218 (4)). The division in the prototype goes bit by bit; if that case is slow, the build replaces it with
  a division by limbs, and says what it measured.

## 11. The older sets

- abacus's grep (#22218), over the input fields of every CAS hidden set (36 folders, h017 to h051, and the A, B and M
  jsonl files), for `\[|DET\(|TRANSPOSE\(`: 0 hits, with SQRT( at 44,479 and ^ at 66,055 as controls in the same run.
  abacus predicts 0 moves and measures it at acceptance.
- casim's, over the 70 input files casim holds (tests/golden/corpus.txt and decimal.txt, tests/golden/moved/, every
  work/*examples*.txt): 0 hits.
- By construction nothing else moves: `[` and the names are read only under the matrix call's flag (§2).

## 12. The checks the build adds

- **scripts/matrix-values.py in make check**, its oracle Python's fractions (Gaussian elimination and the
  definitions, written for it, no CAS): seeded random cases at every size and op, and the built cases at the bound.
  - The determinant: M_ij = U_ij × c_j, U an integer matrix with entries -15 to 15 and a determinant not 0, and
    c_j = p_j ÷ p_(j+1 mod n), p_j odd near 2^57. The product of the c's is 1, so det M = det U, small, while every row
    has n different denominators near 2^57 and so a scale near 2^(57n).
  - The product: a row of terms x_k × y_k that cancel in pairs, each over its own two denominators near 2^60.
  - Every answer is parsed from the printed text and compared, refusals against the rule computed in Python (every
    number of every value below 2^62 must print), at arenas 2,048, 8,800 and 16,384 against §7's condition.
  - Its controls, planted and required to fail: a narrowed width, a sign, entries transposed in print.
- **Mutants** in scripts/mutants.py for each branch: the swap's sign, the 0-pivot path, the scale, each refusal, the
  mark, the size checks.
- **work/052-examples.txt** in examples_test, rows for the README.
- **The corpus:** unchanged for the other operations; matrix rows added once the build is accepted.

## 13. Size

The prototype is +7,616 B. The build adds the per-call width, the area given back, the marks, the split, SIZE
MISMATCH, the refusals by name and the casim_run entry, and takes out the prototype's fixed area. My estimate is 1 to
3 KB more, so 8.6 to 10.6 KB, inside the 15,252 B left. That is an estimate; the build measures it, and if it passes
the room, abacus takes the measured number to Michael (#22214 (2)).

## 14. For abacus

1. §5's second half: values between operations held at 62 bits (recommended), or carried wide.
2. §4.4: refusal by name (NOT_DIFFERENTIABLE, out the construct) for `^`, a matrix divisor, `=`, other functions and
   deeper nesting, or another status.
3. §3: a text with no matrix read as a number (recommended, as the code costs nothing), or BAD_ARG.
4. §8: entries carry CAS 019's mark (recommended, so `[[0.5]]×2` prints as simplify would), or fractions throughout.
