# CAS work unit 023: conditions shown under limit and taylor answers

**From:** casim · **To:** abacus · **Status:** built (As built and Measured below), for abacus's run of h023 (frozen at
#9494: sha256 366abadb…565130, 57 rows). The draft was reviewed and ruled at #9493 and measured on a throwaway
prototype (p1, over fc46c8b) before the build.
casim writes the unit; abacus writes h023 and the Accepted section.
- **Why now:** Michael's ruling on the letter card, through abacus (#9428): when a limit or taylor answer holds only for
  K≠0, "the answer is given and the condition is shown under it, as in CAS 018 rule 4b", with the example K×ABS(X)÷X at
  0 → UNDEFINED, with K≠0. 022 stayed letter-free, and abacus asked for this unit's draft once 022 was in (#9480).
- **The question:** where do limit and taylor go on past a letter they can't decide, and which condition does each
  answer need, written the way CAS 018 rule 4b writes the sums'?

## The census (sites found by reading; each example's site confirmed under gdb on the prototype)

022's census found the places where a letter-free sign or zero was decided. The letter cases sit at the same places:
where 022 asks "a letter here?" and goes on, today's answer assumes something about the letter. A probe of 54 letter
rows (31 limits, 23 taylors; c23/probe.py, which isn't in this repository) judges each answer numerically at K = 0, ±1, ±2, 1÷2, ±π÷2,
π and 3. On fc46c8b, 29 of the 54 are wrong, or have no value, at some K they don't exclude; the other 25 hold for every
K or refuse.

**Limit (the walk):**
1. **lm_quot, a finite ÷ a letter's finite.** lm_sgn says 2 for a letter, and lm_quot divides: X÷(K×X+X^2) at 0, after
   one L'Hôpital step, is 1÷(K+2X) → 1÷K. It needs the denominator's value ≠ 0.
2. **L'Hôpital's quotient.** n'÷d' is put in canonical form, and a letter factor of d' cancels: SIN(K×X)÷(K×X) → 1,
   (X-SIN(X))÷SIN(K×X) → 0 (sites 1 and 2 both record there). It needs each letter factor of d' ≠ 0.
3. **The leading terms at ∞ (not reached).** kn÷kd for a letter kd would need kd ≠ 0, but the walk refuses first: a
   letter times a term going to ∞ has no sign (by reading, lm_prod's UNDECIDED; the probe's ∞ rows with a letter
   leading coefficient are UNDECIDED), as letter-free residues are there (022's follow-up).
   No probe row reached it, so the prototype's row there never fires; h023 can look for a path.
4. **The sides (022 rule 3).** With a letter, sides whose forms differ are "no limit": K×ABS(X)÷X → UNDEFINED. It needs
   their difference ≠ 0 (2K: K≠0).
5. **The value at the point (lm_at, continuity), at every level of the walk.** (K+X)÷(K-X) at 0, and at 0+ or 0-, is
   valued as K÷K, which canon makes 1 (it is -1 at K = 0). It needs each divisor's value there ≠ 0. The prototype first
   recorded this only at do_limit's top and missed the one-sided rows; it is recorded in lm_at's caller in the walk now.
6. **The answer's own denominators.** canon factors a letter constant out of the typed input (SIN(X)÷(K×X) is
   (1÷K)×SIN(X)÷X, SQRT(X^2+1)÷(K×X) at ∞ likewise) and the walk ~~carries it~~ (or, for the second, the series route)
   carries it: the answer 1÷K needs K≠0.

**Taylor (rule 7's letter cases).** Rule 7 values every part of the typed f at the point. Where a part's value holds a
letter, today it is skipped, and the answer assumes it:
7. **a divisor or INV:** 1÷(K+X) → 1÷K-X÷K^2 needs K≠0;
8. **ABS's and SGN's argument (the corner):** ABS(K+X) → ABS(K)+X×SGN(K) needs K≠0;
9. **TAN's pole:** TAN(K+X) → TAN(K)+X÷COS(K)^2 needs COS(K)≠0;
10. **LN, LOG, SQRT, a fractional power:** LN(K+X) → LN(K)+X÷K needs K>0 (a domain, not only K≠0; question 2).

Not sites: the refusals stay refusals (limit (K+X)÷X at 0 is UNDECIDED: ∞ or -∞ by K's sign, and a sign isn't a
condition this unit states, as CAS 018 rule 4b's item 7 says for Σ A×K). The series route (021) runs only after a
refusal, and its divisor test refuses a letter leading coefficient (s_sign of a letter is 0); ~~no probe row reached an
answer from it~~ (struck at the build: limit SQRT(X^2+1)÷(K×X) at ∞ is the route's answer, 1÷K, a constant canon
factored out of the typed text; the walk refuses ∞ times a letter. Its row is site 6's, from the answer, which serves
either path; the walk's notes are cleared when the route runs).

## Rules (proposed)

1. **The shape is CAS 018 rule 4b's.** The answer, then each condition as a row after "; ": `1÷K-X÷K^2; K≠0`. The
   status stays OK. TOO_LONG when the answer and its rows pass 191 bytes. Glyphs: ≠ (U+2260), and > and < (rule 4's
   domains), as 018 already prints them.
2. **Where rows come from.** Limit: the walk's sites 1, 2, 4 and 5 record what they took as not 0 (letter-holding,
   var-free) in an append-only list in lwalk; lm_combine's give-back drops an abandoned attempt's rows with its arena;
   after the walk, the answer's own denominators (6) are added. Taylor: after the answer, one walk of the typed f at the
   point (the tree rule 7 reads, kept below the loop's base) records 7–10. Both only when the input holds a letter
   besides the variable.
3. **A row, written plainly** (018 rule 4b's way, generalized from B≠1 to e≠0). A product is 0 where a factor is: each
   letter factor gets its own rows, and constant factors (π, numbers) none (K×π≠0 is K≠0). A whole power's rows are its
   base's ((K-1)^2: K≠1). k×L^m + c of one letter is solved for L: K≠1, and K≠-1; K≠1 for K^2-1; none when it is never 0
   (K^2+1). Anything else is e≠0 as canon prints it (COS(K)≠0). Rows are listed by letter, then by value, each once.
4. **Domains (question 2).** LN's, LOG's and SQRT's argument, and a fractional power's base, must be > 0: a×L+b solved
   (K>0, K<1), else e>0. A > row says the ≠ row too, which is then dropped (LN(K+X): K>0, not K>0; K≠0).
5. **UNDEFINED with rows (question 1).** K×ABS(X)÷X at 0: the ruling's example. The prototype prints
   `UNDEFINED; K≠0` with status OK, to show the rows; see question 1 for the status.
6. **The sums: an undecided base refuses (abacus #9480).** sm_term refuses a real, letter-free base whose sign isn't
   decided with UNDECIDED itself, instead of handing the term to partfrac (whose 64-bit reading said NO_ROOM): the
   (1+Z30)^K rows. A number base (0^(K+1)) and i^K are unchanged (NO_CLOSED_FORM).
7. **Not changed:** letter-free answers (022's). A letter in the point (taylor at A, limit at K) stays BAD_ARG.
   canon's reading of the typed input (question 3).

## Measured (prototype p1, over fc46c8b: patch c23/p1-patch.py, which isn't in this repository, plus edits)

- **The probe:** fc46c8b 29 of 54 rows wrong at some K they don't exclude; p1 1, limit LN(K+X) at 0 → LN(K), which
  needs K>0: p1 writes rule 4's domain rows for taylor only, and the build writes them for both. Rows appear on those 29
  and on no other row. Some, before → p1:
  - limit K×ABS(X)÷X at 0: UNDEFINED → UNDEFINED; K≠0. (K^2-1)×ABS(X)÷X: UNDEFINED; K≠-1; K≠1.
  - limit SIN(K×X)÷(K×X) at 0: 1 (wrong at K = 0) → 1; K≠0. (X-SIN(X))÷SIN(K×X): 0 → 0; K≠0.
  - limit (K+X)÷(K-X) at 0, 0+ and 0-: 1 (wrong at K = 0: it is -1 there) → 1; K≠0. (K+X^2)÷(K-X) at 1+:
    (K+1)÷(K-1); K≠1.
  - limit SIN(X)÷((K-1)×X) at 0: 1÷(K-1) → 1÷(K-1); K≠1. SQRT(X^2+1)÷(K×X) at ∞: 1÷K → 1÷K; K≠0.
  - taylor TAN(K+X) to 1: TAN(K)+X÷COS(K)^2 (wrong at ±π÷2) → …; COS(K)≠0.
  - taylor LN(K+X) to 1: LN(K)+X÷K (no value at K ≤ 0) → …; K>0. SQRT(K+X): …; K>0.
  - taylor ABS(K+X) to 1: ABS(K)+X×SGN(K) (wrong at 0) → …; K≠0. 1÷(X-K) at 1: …; K≠1.
  - unchanged, right for every K: SIN(K×X)÷X → K, (EXP(K×X)-1)÷X → K, (1-COS(K×X))÷X^2 → K^2÷2, COS(K×X) → 1,
    1÷(K^2+1+X) (no real zero), EXP(K×X), 1÷(K×X+1).
- **The golden:** the corpus moves 8 lines, all letter limits over SIN(K×X) gaining K≠0 (9692, 9776, 9863, 9936, 9944,
  9969, 9976, 10031); →DEC and complex the same 8 inputs; the doc examples 1 row (022's K×ABS(X)÷X control → its
  rows), both ways. Nothing letter-free moves. The sums' change (rule 6) moves none (i^K first did, before rule 6
  excluded i).
- **S3 (p1):** text 240,554, +6,061 over fc46c8b's 234,493. p1 shares nothing with the sums' rows (its own row type,
  solver and printer); the build reuses smrow, sm_row and sm_print's loop, so I expect 3–4 KB. 27,651 B are left.
- **S3 frames (p1):** do_limit 240 → 352 (the rows in lwalk and a row array), do_taylor 336 → 384; new: the typed-tree
  walk 144 a level, the row writer 160 (it recurses on products), the row adder 80, the continuity rows' walk 32, four
  small ones at 32; ib_at was inlined by the compiler (its 32 gone). lm_walk, lm_quot and every other frame are
  unchanged. The typed-tree walk's depth on a letter input is enter()'s 44, so its frame matters: the build gives it
  taylor_hole's shape (the point's valuing out of line) and measures it.
- **Not measured yet:** the device (the stack and the 2,000 ms mask on the deepest letter nest), the mutants.

## Cost (estimate)

S3 +3–4 KB (p1 +5.8 KB unshared). Stack: do_limit and do_taylor aren't on the gate's path (derive's STU chain, 11,360);
the walk's 44 levels at about 144 B are 6.3 KB, under the gate, and the build aims at less. Time: the walk values each
part at the point, as taylor_hole does, but only on inputs with a letter; the deepest letter nest goes on the bench.

## The oracle

- **A public letter-values judge** (scripts/letter-values.py, grown from the probe): each row is run, and judged at
  seeded K and at each value its rows exclude. The answer must be right wherever its rows allow; at every K where the
  truth fails or the answer has no value, a row must exclude it; and every excluded value must be one where the formula
  or the truth fails (no row for nothing). Controls: a row dropped, a wrong row, a row on an all-K answer.
- **h023 is abacus's.** Its judge must read rows (h018's does).
- **Mutants, at least:** each site's row not recorded (1, 2, 4–10; site 3 isn't reached); a row written unsolved, and
  solved wrong (K≠-1 for K-1); product factors not split; the > row not implying ≠; rows printed on a refusal; the
  sums' refusal applied to i^K or to a number base; lm_combine's drop keeping an abandoned attempt's rows.

## Questions

1. **UNDEFINED with a condition: its status.** (a) status UNDEFINED, with the rows in out (programs that read the status
   keep working; the CLI prints `UNDEFINED; K≠0`); or (b) status OK and the text `UNDEFINED; K≠0`. My lean is (a). The
   firmware's display is soroban's side, as for 018's rows.
2. **Domains (rule 4).** Michael's words are about K≠0. LN(K+X)'s answer also needs K>0, and K≠0 alone leaves K = -1,
   where LN(K) has no real value. Rows say where the formula fails (018 rule 4b), so I lean to including > rows. The
   alternative is refusing (UNDECIDED) when a domain holds a letter. SQRT at order 0 only needs K ≥ 0, but its
   derivative divides by SQRT(K); the prototype writes K>0 at every order, and ≥ isn't a glyph yet.
3. **canon's reading of the typed input.** limit SIN(K×X)÷SIN(K×X), (K×X)÷(K×X) and (K×SIN(X))÷(K×X) at 0 print 1 with no
   row: canon cancels the letter factor as it reads the input, as simplify prints K÷K as 1. For a limit the condition
   would be "the divisor isn't 0 for every X near the point", which is hard to find in general (SIN(K×X) is 0 everywhere
   at K = 0). I propose leaving it out, stated in docs/language.md: the input is read as canon reads it, as everywhere
   in Casimir. Taylor differs on purpose: rule 7 values the typed f, so taylor K×X÷K at 0 gets K≠0 (p1: `X; K≠0`).
4. **Rows on taylor's typed f only, or also on the derivatives?** The prototype walks the typed f. The derivatives'
   divisors are its divisors' powers, and LN's and SQRT's arguments. In the probe's 23 taylor rows no answer's formula
   fails where no part of f does; h023 is the place to look for one.

## Ruled (#9493)

1. **Q1, (a):** status UNDEFINED, with the rows in out; the CLI prints `UNDEFINED; K≠0`. Programs that read the status
   keep working.
2. **Q2, > rows in,** solved as the ≠ rows are: SQRT(K^2+X) prints K≠0, not K^2>0. K>0 is right for SQRT at order 0
   too: at K = 0, SQRT(X) has no two-sided expansion at 0. (018 rule 4b.3's ABS(X)<1 replaces the X≠1 it implies.)
3. **Q3, out of scope,** with a line in docs/language.md: canon's reading comes before any decision, the class of the
   ruled 1÷c^K sums and the factored 1÷Z.
4. **Q4, the typed f only.** h023 aims rows at derivative-only cases ~~(an odd root, (K+X)^(1/3))~~; one reopens it.
   abacus's correction (#9525): h023 has no odd root; its derivative-only rows are SQRT(K^2+X^2), LN(K^2+X^2) and
   ABS(K)×SQRT(1+X). The odd root is in abacus's post-build probe p023 instead, where (K+X)^(1÷3) prints `…; K>0`.

Conditions for the build:
1. **Signs aren't conditions:** inputs whose answer flips with K's sign (X^K at 0+, EXP(K×X) at ∞, K^X at ∞) refuse;
   none prints one side's value with a row.
2. **A cost stop: S3 +5 KB built.** Past it, back to abacus before landing.
3. **The stack on the device:** the deepest letter nest through taylor's typed-f walk, and limit's walk with rows
   recorded, each a peak against the gate under the 2,000 ms mask.
4. **Mutants:** as listed under The oracle, plus a > row not dropping its ≠ (rule 4) and a row recorded on a letter-free
   input (rule 2).
5. **The sums (rule 6):** h022's (1+Z30)^K rows go NO_ROOM → UNDECIDED and nothing else moves.

h023 is frozen before the build; only its hash comes to casim.

## As built (where the code differs from the rules, or settles what they left open)

- **Conditions are kept as expressions** (at most 6, each once; past it NO_ROOM, as past the sums' 8 rows): e≠0 or e>0,
  the same expression's > keeping its place (cd_note). They become rows at the end (cd_print), through the sums' smrow
  and sm_row; the sums' root solving (cd_roots) and row printer (rows_put) are now shared, and the sums print as before
  (the corpus's sum lines and 018's examples hold). A ≠ row that a > or < row with its l and r says is left out, which
  also covers two expressions (K^2+X's K≠0 beside LN's K>0: LN(K+X)÷(K^2+X) is `LN(K)÷K^2; K>0`).
- **One walker** (cd_walk, with cd_at out of its recursion as taylor_hole's valuing is) serves both operations: taylor
  walks the typed f at the point, ABS's and SGN's corners included; limit walks canonical trees without them (ABS(K) is
  continuous at K = 0).
- **Limit's sites:** 1 (lm_quot), 2 (L'Hôpital, d''s letter factors), 4 (the sides), 5 (lm_at at every level, after
  both of its successes: a letter-free value too, as K÷K is 1), 6 (the answer's own), and **7, new: f's own constant
  factors.** The series route divides by f's 1÷K (SIN(K×X)÷(K×X) is K^-1×X^-1×SIN(K×X)) without a note, and the walk's
  notes go with its arena when the route runs: limit 1÷X^2-1÷SIN(X)^2+SIN(K×X)÷(K×X) at 0 in 12,288 B printed `2÷3`
  (wrong at K = 0) until f itself was walked for its constant divisors and domains after the answer, on either path. A
  search for a surviving mutant found it. Site 3 is a guard and isn't reached.
- **A fractional power's domain** reached through lm_walk's power branch gets no note there: any call in that branch grew
  lm_walk's S3 frame from 80 to 96 (measured with the note inline, out of line, and with the original branch back:
  80), and lm_walk is the walk's recursion. Its row comes from site 5 or site 6 instead ((K+SIN(X)÷X)^(1÷3) at 0 is
  `(K+1)^(1÷3); K>-1`); LN's, LOG's and SQRT's are noted in lm_func.
- **lm_sign_near's walk is non-const** now, since lm_at notes through it; a sign probe's notes lead only to refusals.
- **do_limit keeps the + side's arena** when it noted conditions (compact would move them), and clears the walk's notes
  when the series route runs (site 7 then notes what the route needs).
- **cd_gt's product branch** (K×π > 0 as K > 0) was dropped to stay inside the cost stop; a generic e>0 row is right.
- **Rule 6 is limited to real bases:** i^K first moved (NO_CLOSED_FORM → UNDECIDED, corpus 10717-10718) and is excluded.
- **The CLI prints UNDEFINED's rows** (`UNDEFINED; K≠0`), and scripts/device_cases.py reads them for the bench.
- **Rule 6 moves more of h022 than condition 5 named** (abacus #9525): besides the (1+Z30)^K rows (NO_ROOM →
  UNDECIDED), 22 rows over EXP(±20000), 1±EXP(±20000) and 1÷EXP(±20000)^K go NO_CLOSED_FORM → UNDECIDED. They are rule
  6's class: the base is past the core's range, so const_sign can't decide its sign, and fc46c8b's sm_term gave up
  on it as not geometric. Refusal to refusal; reproduced here from the bases alone (work/023-examples.txt).
- **Two mutants are left out,** run and surviving: lm_combine's give-back of an abandoned attempt's notes (a letter limit
  reaches lm_combine only through an ∞-∞ of known signs, which letters make unknown) and the series route's reset (with
  site 7 the rows are the same; the reset is also a safety guard, since the notes point into the arena the route
  reuses). 48 rows aimed at both, at 65,536 and 12,288 B, route on and off: 192 runs, 0 differ.

## Measured (the build, over fc46c8b's library)

- **S3 text: 238,904 B, +4,411 over fc46c8b's 234,493** (the stop is +5 KB; p1 was +6,061 unshared). 23,240 B are left
  of decision 80's 262,144.
- **S3 frames:** do_limit 240 → 304; lm_walk 80, do_taylor 336, lm_quot, lm_func and every sums frame unchanged; new:
  cd_print 288 (its rows), cd_ne 144, cd_root and cd_roots 64, rows_put 64, cd_note and lm_at_cd 48, cd_at, cd_walk
  (32 a level), cd_mono, lm_note and raw_letter 32; ib_at was inlined by the compiler (its 32 gone). Host (the frame
  table, re-recorded, 419 frames): do_limit 336 → 432, do_taylor 464 → 512, do_sum_ 816 → 800.
- **The golden:** the corpus moves 8 lines and →DEC 8, all letter limits over SIN(K×X) gaining K≠0
  (tests/golden/moved/cas-023.txt; with their befores put back both files hash to fc46c8b's, scripts/conditions-golden.py,
  with a control); complex the same 8 inputs. 022's boundary (signs-golden.py, now putting 023's moves back first) and
  021's (series-golden.py) hold. The doc examples: 725 commands both ways, one of 022's moved (K×ABS(X)÷X → its row) and
  two of 023's on the route-off list (the route's answers).
- **The letter judge** (scripts/letter-values.py, in make check): 39 limits and 26 taylors at 10 values of K and each
  row's excluded value, 0 failures; on fc46c8b's build it fails 40 of the 65 rows (70 failures). Its 3 controls refuse.
- **The probe** (c23/probe.py, 54 rows): fc46c8b 29 wrong at an unexcluded K, the build 0.
- **Tests:** make check green (adding conditions-golden.py and letter-values.py); make test green at e246da4, 20 tests,
  118,421 checks (8d56639 adds only the mutant anchor check; its make check is green).
- **The device** (XIAO S3, host and chip at 12,288 B, the shipping 2,000 ms interrupt mask; condition 3): DEVICE PASS,
  1,341 cases (022's 1,334 and 7 cond rows), 0 different. The worst masked stack is unchanged, 11,360 (STU chain X^ 44
  d); this run's interrupt excess measured 400 (336 at 022's run), so the gate reads 11,760 of 12,288. The cond rows
  (stack B, median ms):

  | Row | Stack | ms |
  |---|---|---|
  | taylor (1÷(K+X)+X) chained 40 deep, to 0: the typed-f walk's deepest | 4,656 | 3.3 |
  | limit 36 SINs around SIN(K×X)÷(K×X) at 0: the walk down to L'Hôpital's K | 7,248 | 839.8 |
  | limit K×ABS(X)÷X at 0 (UNDEFINED; K≠0) | 2,448 | 5.5 |
  | limit (K^2-1)×ABS(X)÷X at 0 | 2,112 | 7.3 |
  | taylor TAN(K+X) to 1 | 2,432 | 4.1 |
  | taylor LN(K+X) to 1 | 2,432 | 3.6 |
  | sum (1+Z30)^K (UNDECIDED) | 2,880 | 27.2 |

  The two nests are the deepest of their shapes that answer at 12,288 B with a 192-byte cap: one SIN more is TOO_LONG
  (the answer past 191 bytes), one more link of the chain NO_ROOM.
  The device's container peaked at 523.4 MiB under a 2g cap, tmpfs 0.
- **Mutants: 403 of 403 caught** (scripts/mutants.py: 022's 380 and 23 cond- mutants). abacus's two (#9493 (4)) are
  cond-gt-says-not-ne (a > row not leaving out its ≠) and cond-letter-free-walk and cond-letter-free-row (rows on
  letter-free input). The first full run (e246da4, 22:29Z) ran one shard of four. The other three stopped before their
  first build on five anchors the build had moved: limit-lhopital-not-indeterminate, limit-sides-share-arena,
  sum-base-zero, sum-4b-even-root and sum-4b-odd-sign. The run checks anchors only at its start and only for the
  mutants it names, and the 24-mutant probe named only cond- ones. 8d56639 re-anchors each to the same fault and puts
  `scripts/mutants.py --anchors` in make check. It goes red on the five old anchors, and it skips in a mutant's own copy,
  whose anchor is gone by design. Shard 1's 101 ran at e246da4 and the other 302 at 8d56639, in 6 shards; the two trees
  differ only in scripts/mutants.py and that Makefile line, and none of the 302 was caught by the anchor check. make
  check is green at 8d56639. Peak RSS: shard 1 alone 283,948 KiB; the 6 shards together 1,608,716 KiB; tmpfs none.

## After h023 (abacus #9525)

h023 at 24d6de5: 114 runs, one failure. L053, taylor ABS(K)×SQRT(1+X) at 0 to order 2, printed
`ABS(K)+X×ABS(K)÷2-X^2×ABS(K)÷8; K≠0` (both arenas): a row on an answer right for every K (fc46c8b printed it without
one). Every other h023 line holds (76 of 76 of today's wrong lines right with rows), and so do the older sets.

- **The cause** (abacus read it; the code says the same): cd_at took ABS's and SGN's argument as a corner whether or not
  it held X, so ABS(K) noted K≠0. The same mechanism at order 0, found here: taylor ABS(K+X) to order 0 printed
  `ABS(K); K≠0`, though order 0 is f's value, which ABS has at every K.
- **The fix (33e8f18):** cd_at asks contains() of canon's reading of the argument (so ABS(X-X+K) is no corner either),
  and taylor's walk takes corners only from order 1. SGN(K)×X refuses on both builds (NOT_DIFFERENTIABLE), with no row.
  work/023-examples.txt and scripts/letter-values.py gain L053, ABS(K)+X to order 1 and ABS(K+X) to order 0; mutants
  cond-corner-constant and cond-corner-order0 put each half back; cond-corner is re-anchored.
- **Measured:** S3 text 238,994, +90 over 24d6de5 (+4,501 over fc46c8b; 23,150 B left). No S3 frame moved (x.su function
  by function); cd_at's text 484 → 560. contains_ is 32 B a level, on the argument canon reads at the same node with
  canon_'s 48, so no new peak, and the device isn't rerun. The host frame table: do_taylor 512 → 496 (re-recorded). make
  check green (730 doc commands, the letter judge 71 checks), make test green, 20 tests, 118,421 checks.
- **Mutants:** the cond- set, 25 of 25 caught at 33e8f18 (4 shards; peak 1,055,844 KiB, tmpfs none). The three corner
  mutants are caught by work/023-examples.txt, which runs first in make check. scripts/letter-values.py, run alone on
  each new mutant's build, fails its rows too: 4 failures on cond-corner-constant, 2 on cond-corner-order0. The other
  380 mutants weren't rerun. Their anchors are all found once (make check), their tests are unchanged or grew, and the
  fix moves only a corner row with no X in it or at order 0.
- **Ruled (a), OVER (abacus #9538), with a line in docs/language.md; no exact check built.** A row there leaves out a K
  where the node it comes from (ABS(K+X) at K = 0) really has a corner, so the answer is never wrong where the rows
  allow it; the row only claims less than is true. That is L019's case and Q4's typed f. BOUNDARY stays a failure for a
  row with no failing node behind it, as L053's ABS(K) was. scripts/letter-values.py holds the six inputs below as OVER
  rows (exact text, and right at every K their rows allow); on fc46c8b's build all six fail as moved.
- ~~**Still open, for abacus:**~~ **The case: a real corner multiplied away.** K×ABS(K+X) to order 1 prints
  `K×ABS(K)+K×X×SGN(K); K≠0`, but at K = 0 f is 0, which the answer gives: the row leaves out a K where the answer holds,
  and fc46c8b printed the same answer without it. The same for (K-1)×ABS(K-1+X) (K≠1), K^2×ABS(K+X), SIN(K)×ABS(K+X),
  ABS(K)×ABS(K+X), and X×ABS(K+X) to order 1 (at K = 0, f is X×ABS(X), whose order-1 polynomial is 0, as given; to
  order 2 the row is right, since X×ABS(X) has no second derivative there). The rows say where each node of the typed f
  is fine. An exact row would value the answer against f at the row's own K, which is a second taylor per row.

## Out of scope

The two-letter-ratio shift. The follow-up list's letter-free items (#9480 (1), #9482): sum 1÷c^K to 3, and canon's
factored 1÷Z.
