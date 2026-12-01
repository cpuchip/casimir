# CAS work unit 046: defint answers a sum term by term

**From:** casim · **To:** abacus · **Status:** ACCEPTED at 554d230 (abacus #18841, 3337a7a): make check and the 20 test
binaries green (122,350 checks), golden_check 10,822 of 10,822, h046 0 of 676 runs failing (byte for byte p3's), the
older sets 6 of 35,524 records moved (one h044 answer judged right, four h045 EITHER rows NOT_INTEGRABLE to NO_ROOM at
2,048, allowed), the 9 mutants red. Built, sent for acceptance at 554d230 (#18833). GO on src on p3's shape (abacus #18795: h046
on p3 0 of 676 runs failing, 293 newly answered and all right). RULED (abacus #18778: Q1-Q4 in; #18795: rule 2 per
term in, the K01 rule in, the S3 time accepted, M4 retired, M5 and M6 added). h046 frozen on p1 (sha256 706a23be…a3c0,
169 rows, 676 runs, abacus #18783).

## As built

- **src:** p3's diff byte for byte (85 lines, sha256 8350a220…6790, on d4f04a5): ds_term and ds_integ before CAS 044's
  twin, and in do_dtrig a mark after the parse and one call when CAS 042's form refuses the whole NOT_INTEGRABLE.
  src/casim.c is identical to p3's, so p3's corpus (16 lines moved) and 12,000 generated sums (1,059 answers, all
  right) stand for it.
- **S3:** 299,776 B text, +744 on 1.12.0's 299,032, 32,000 under decision 105's 331,776. No frame moved against 1.12.0's
  build/s3/casim.su (e7b2c51); new: ds_integ 64, ds_term 64.
- **Host:** make test all green, 20 tests, 122,350 checks (1.12.0's 122,278 plus ds046's 72). The frame table moved
  nothing recorded; new: ds_integ 112, ds_term 96, with 1.12.0's three unrecorded ones (do_dtrig 336, dt_defint 128,
  td_droppos 48) at their sizes.
- **Tests:** tests/defint_test.c ds046(): 25 is() rows (each also judged by quadrature), 18 refused() rows, and 4 at an
  arena (is_at, refused_at): `SIN(X)^8+COS(X)^8+X` answering at 8,800 B (M3), `SIN(X)^3×COS(X)+X` at 8,800 and NO_ROOM at
  2,048, and abacus's M6 pin, `-(A×SIN(X)^2+X^K+X÷K)` from 0.5 to 2 at 2,048 B NOT_INTEGRABLE.
- **Mutants:** nine in scripts/mutants.py (661 in all). Each was first built as defint_test against its own source
  (c46/mut): every one red there, the unmutated source green (2,275 checks).
  - cas046-walk-off (the sum path off): 35 checks failed.
  - cas046-alone-off (a term CAS 042 can't take joins the group anyway): `X^K-X^K+SIN(X)^2+X` answered.
  - cas046-sign-off (a CAS 042 term's sign dropped): 7.
  - cas046-rule2-off (rule 2 not asked of a term): `SIN(X)^3÷SIN(X)+X` from 0.5 to 1 and from 0 to 1.
  - cas046-neg-sign (M1, the outer minus kept at 1): 3.
  - cas046-bsub-sign (M2, a minus inside giving -1, not -sign): `-(SIN(X)^3×COS(X)-X)`, `-(X-SIN(X)^3×COS(X))`.
  - cas046-alone-rewind (M3, the alone-test's room not given back): `SIN(X)^8+COS(X)^8+X` NO_ROOM at 8,800.
  - cas046-zero-off (M5, no zero-group test): the three zero rows.
  - cas046-room-stop (M6, p1's stop on room): the pin gives NO_ROOM (5), not NOT_INTEGRABLE, red; on src it is green.
  The run through scripts/mutants.py itself (make test on each copy; 3 shards of 3, nice 19, under a host claim,
  04:09:02Z to 04:32:36Z on 2026-11-30): 9 of 9 caught, each by build/defint_test. Peak resident memory summed over the
  copies' processes, sampled every 5 s: 876,424 KiB (04:10:16Z); /tmp and /dev/shm weren't sampled.
- **For the rule 2 unit (abacus #18841):** under cas046-rule2-off, `2×LN(EXP(SIN(X)^2×COS(X)))+X` from 0 to 1 answers
  `2×SIN(1)^3÷3+1÷2`, so ds046's refusal of it is part of that mutant's catch. When rule 2's whole-subtree unit
  answers it, that pin moves on purpose, named in that unit's acceptance.
- **Not this unit:** integrate's same gap (`COS(X)^2+X^2` refused there, answered by defint), for 1.13.0's Not yet; a
  group inside a sum is one term to the walk (`X-(SIN(X)^3×COS(X)+X^2)` stays NOT_INTEGRABLE); rule 2's whole-subtree
  match (`2×LN(EXP(SIN(X)^2×COS(X)))+X`).

## Before src

The blueprint (abacus #18735: GO on defint's sum path, p1 and the blueprint before h046 and src), then p3 below. p1 was
measured on a throwaway prototype over d4f04a5 (1.12.0's code). Its diff is at the end, whole (83 lines, sha256
79ad2a58…), and p3's after it.

- **Why now:** 1.12.0's notes name it under Not yet (work/release-1.12.0.md): `SIN(X)^3×COS(X)+X` from -1 to 2 is
  NOT_INTEGRABLE in defint, though integrate answers it (`X^2÷2+SIN(X)^4÷4`). defint takes CAS 006's table and CAS 042's
  form, not integrate's other paths.
- **The question:** can defint answer a sum whose every term defint answers alone, by the table or by CAS 042's form,
  without changing any row that isn't such a sum?

## Where the refusal comes from (read in p1, not guessed)

defint's two paths each take the whole integrand. The table (do_defint, CAS 006) already walks a sum term by term
(integ), but refuses the whole when one term isn't in it. CAS 042's form (do_dtrig, CAS 044) takes only a polynomial in
SIN and COS of one angle, so it refuses the whole when one term isn't that. A sum with a term of each kind
(`SIN(X)^3×COS(X)` is CAS 042's, `X` the table's) falls between them. integrate answers it because its chain goes on to
CAS 017's substitution and parts, which defint doesn't take.

## Scope (p1)

- **Where:** in do_dtrig, after CAS 042's form refuses the whole NOT_INTEGRABLE (as at 1.12.0), and only then. Where
  the integrand isn't a chain of + and - (integ's walk), the refusal stands as at 1.12.0. Nothing changes where the
  table or CAS 042's form answers the whole.
- **How:** the arena goes back to where the parse left it, and the walk takes the terms in the text's order, sign
  applied as integ applies it. A term the table answers (integ_checked, its own check) adds its F. A term the table
  refuses NOT_INTEGRABLE is asked CAS 017's rule 2 (ib_typed_ok, on the term) and must be taken by CAS 042's form alone
  (tn_integ, its own check, then the arena back). Its canonical form then joins the other such terms. After the walk
  those terms go to CAS 042's form together, as one polynomial, and that F (checked, with ib_letters_kept) is added.
  Then everything after F is do_dtrig's own: the interval walk, CAS 035's typed domain and its gate on the whole
  integrand, and F(hi)-F(lo).
- **Why together and not one by one:** a first shape (p1-B) gave each such term its own CAS 042 F. It answered the same
  corpus lines, but `SIN(X)^8+COS(X)^8+X` needed 12,680 B where `SIN(X)^8+COS(X)^8` alone needs 7,000, so it was
  NO_ROOM at the calculator's 8,800. Together, that part takes CAS 042's form, and about the room it takes alone (table
  below). A second shape (p1-C) grouped the terms without asking CAS 042's form of each one first. It kept a term CAS
  042 can't take while the walk went on, and moved 2,100 corpus lines at 2,048 B from NOT_INTEGRABLE to NO_ROOM. p1
  asks each term first, and those lines don't move.
- **Your constraint 1, as p1 reads it:** the sum is answered only when every term is: by the table, or by CAS 042's
  form alone. The first term, in the text's order, that neither takes refuses the whole with its code (NOT_INTEGRABLE,
  or NO_ROOM where it ran out), and nothing is printed. Where every term is taken, F exists, and the whole integrand's
  own checks decide as they do for any sum the table answers at 1.12.0 (`SIN(X)+1÷X` from 0 to 1 is IMPROPER there).
  That is where the codes in the third table come from (Q1).
- **Not changed:** integrate, and every other command. ds_term and ds_integ are called only from do_dtrig. The table's
  path (do_defint), CAS 042's form and CAS 035 are untouched. One consequence: `COS(X)^2+X^2` is answered by defint and
  still refused by integrate (see A tension, below).

## The rows, as p1 answers them (old: 1.12.0 at d4f04a5; 65,536 B unless named)

**A sum of the table's terms and CAS 042's, now answered:**

| integrand | from | to | mode | 1.12.0 | p1 |
|---|---|---|---|---|---|
| `SIN(X)^3×COS(X)+X` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)^2÷2+COS(1)^4÷4+3÷4` |
| `X+SIN(X)^3×COS(X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)^2÷2+COS(1)^4÷4+3÷4` |
| `SIN(X)^3×COS(X)-X^2` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)^2÷2+COS(1)^4÷4-1÷12` |
| `X-SIN(X)^3×COS(X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `COS(1)^2÷2-COS(1)^4÷4+1÷4` |
| `-(SIN(X)^3×COS(X)+X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `COS(1)^2÷2-COS(1)^4÷4-3÷4` |
| `SIN(X)^3×COS(X)+X` | -1 | 2 | RAD | NOT_INTEGRABLE | `COS(-1)^2÷2-COS(-1)^4÷4-COS(2)^2÷2+COS(2)^4÷4+3÷2` |
| `SIN(X)^3×COS(X)+X` | 2 | -1 | RAD | NOT_INTEGRABLE | `-COS(-1)^2÷2+COS(-1)^4÷4+COS(2)^2÷2-COS(2)^4÷4-3÷2` |
| `SIN(X)^3×COS(X)+X` | 0 | 90 | DEG | NOT_INTEGRABLE | `45÷π+4050` |
| `SIN(X)^3×COS(X)+X` | 0 | 100 | GRAD | NOT_INTEGRABLE | `50÷π+5000` |
| `SIN(X)^3×COS(X)+X` | 0 | 0.5 | RAD | NOT_INTEGRABLE | `-COS(0.5)^2÷2+COS(0.5)^4÷4+0.375` |
| `COS(X)^2+X^2` | 0 | 1 | RAD | NOT_INTEGRABLE | `SIN(2)÷4+5÷6` |
| `SIN(X)^8+COS(X)^8+X` | 0 | 1 | RAD | NOT_INTEGRABLE | `7×SIN(4)÷64+SIN(8)÷512+67÷64` |
| `SIN(X)^3×COS(X)+X+COS(X)^4` | 0 | 1 | RAD | NOT_INTEGRABLE | `SIN(2)÷4+SIN(4)÷32-COS(2)÷8+COS(4)÷32+31÷32` |
| `SIN(X)^3×COS(X)+EXP(X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `EXP(1)-COS(1)^2÷2+COS(1)^4÷4-3÷4` |
| `SIN(X)^3×COS(X)+SQRT(X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)^2÷2+COS(1)^4÷4+11÷12` |
| `SIN(X)^3×COS(X)+1÷X` | 1 | 2 | RAD | NOT_INTEGRABLE | `LN(2)+COS(1)^2÷2-COS(1)^4÷4-COS(2)^2÷2+COS(2)^4÷4` |
| `SIN(X)^3×COS(X)+K×X` | 0 | 1 | RAD | NOT_INTEGRABLE | `K÷2-COS(1)^2÷2+COS(1)^4÷4+1÷4` |
| `A×SIN(X)^3×COS(X)+X` | 0 | 1 | RAD | NOT_INTEGRABLE | `A÷4-A×COS(1)^2÷2+A×COS(1)^4÷4+1÷2` |
| `A×SIN(X)^6+π×COS(X)^4+X` | 0 | 1 | RAD | NOT_INTEGRABLE | `5×A÷16+3×π÷8-15×A×SIN(2)÷64+3×A×SIN(4)÷64-A×SIN(6)÷192+π×SIN(2)÷4+π×SIN(4)÷32+1÷2` |
| `LN(EXP(SIN(X)))+X^2` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)+4÷3` |

Each value was checked against a composite Gauss-Legendre quadrature in floats (400 panels of 5 points, K and A at 1.37
and -0.61; A read as a second K), within 1E-9. The one exception is `SIN(X)^3×COS(X)+SQRT(X)`, off by 8E-8, which is the
quadrature's own error at SQRT's infinite slope at 0. By hand its value is SIN(1)^4÷4+2÷3, which is the printed form.
The first row prints the same answer under models 33 and STU and at 8,800 and 16,384 B. `SIN(X)^3×COS(X)+X+COS(X)^4`
prints its CAS 042 part in the form defint gives `SIN(X)^3×COS(X)+COS(X)^4` alone at 1.12.0
(`SIN(2)÷4+SIN(4)÷32-COS(2)÷8+COS(4)÷32+15÷32`), plus X's 1÷2.

**The room (the smallest arena giving the answer, --min-arena):**

| p1's sum | p1 | its CAS 042 part alone, 1.12.0 |
|---|---|---|
| `SIN(X)^3×COS(X)+X` | 4,520 | `SIN(X)^3×COS(X)` 4,424 |
| `COS(X)^2+X^2` | 3,848 | `COS(X)^2` 3,736 |
| `SIN(X)^3×COS(X)+X+COS(X)^4` | 6,776 | `SIN(X)^3×COS(X)+COS(X)^4` 6,688 |
| `SIN(X)^8+COS(X)^8+X` | 8,032 | `SIN(X)^8+COS(X)^8` 7,000 (each term alone 7,872, the test p1 makes) |
| `A×SIN(X)^6+π×COS(X)^4+X` | 21,464 | `A×SIN(X)^6+π×COS(X)^4` 21,216 |

**Every term taken, the whole refused by defint's own checks (codes that move, Q1):**

| integrand | from | to | 1.12.0 | p1 | the refusing term alone at 1.12.0 |
|---|---|---|---|---|---|
| `SIN(X)^3×COS(X)+1÷X` | 0 | 1 | NOT_INTEGRABLE | IMPROPER | `1÷X` IMPROPER |
| `1÷X+SIN(X)^3×COS(X)` | -1 | 1 | NOT_INTEGRABLE | IMPROPER | `1÷X` IMPROPER |
| `SIN(X)^3×COS(X)+TAN(X)` | 0 | 2 | NOT_INTEGRABLE | IMPROPER | `TAN(X)` IMPROPER |
| `SIN(X)^3×COS(X)+SQRT(X)` | -1 | 1 | NOT_INTEGRABLE | IMPROPER | `SQRT(X)` IMPROPER |
| `SIN(X)^3×COS(X)+SQRT(-1)×X` | 0 | 1 | NOT_INTEGRABLE | UNDEFINED | `SQRT(-1)×X` UNDEFINED |
| `SIN(X)^3×COS(X)+X` | 0 | K | NOT_INTEGRABLE | BAD_ARG | either term BAD_ARG |
| `SIN(X)^3×COS(X)+X` | K | 1 | NOT_INTEGRABLE | BAD_ARG | either term BAD_ARG |

**Out of room (codes that move, Q2):** the sum needs at least the room its CAS 042 part needs, so where that part
alone is NO_ROOM, so is the sum.

| integrand | from | to | arena | 1.12.0 | p1 | the CAS 042 part alone at 1.12.0 |
|---|---|---|---|---|---|---|
| `SIN(X)^3×COS(X)+X` | 0 | 1 | 2,048 | NOT_INTEGRABLE | NO_ROOM | NO_ROOM |
| `COS(X)^2+X^2` | 0 | 1 | 2,048 | NOT_INTEGRABLE | NO_ROOM | NO_ROOM |
| `A×SIN(X)^6+π×COS(X)^4+X` | 0 | 1 | 8,800 and 16,384 | NOT_INTEGRABLE | NO_ROOM | NO_ROOM |

**True refusals that stay (a term neither path takes, or not a sum of that kind):**

| integrand | from | to | both | why |
|---|---|---|---|---|
| `SIN(X)^3×COS(X)+LN(X)` | 0 | 1 | NOT_INTEGRABLE | `LN(X)` alone is NOT_INTEGRABLE in defint (integrate's parts take it) |
| `LN(X)+SIN(X)^3×COS(X)` | 0 | 1 | NOT_INTEGRABLE | the same, the order changed |
| `SIN(X)^3×COS(X)+SIN(K×X)` | 0 | 1 | NOT_INTEGRABLE | `SIN(K×X)` alone is NOT_INTEGRABLE (a letter in the angle), in integrate too |
| `SIN(X)^3×COS(X)+X^K` | 0 | 1 | NOT_INTEGRABLE | `X^K` alone is NOT_INTEGRABLE |
| `X×SIN(X)^2+X` | 0 | 1 | NOT_INTEGRABLE | `X×SIN(X)^2` alone is NOT_INTEGRABLE in defint (parts) |
| `2×LN(EXP(SIN(X)^2×COS(X)))+X` | 0 | 1 | NOT_INTEGRABLE | rule 2's whole-subtree match, the next candidate |
| `SIN(X)^3×COS(X)+X=1` | 0 | 1 | BAD_ARG | an equation |
| `SIN(X)^3×COS(X)+LN(-1)` | 0 | 1 | UNDEFINED | a pole in a constant, as at 1.12.0 |

**Unchanged where a path already took the whole:** `SIN(X)+X` (`-COS(1)+3÷2`), `SIN(X)^2+COS(X)^3`,
`SIN(X)^3×COS(X)+COS(X)^4` and `SIN(X)^8+COS(X)^8` print what they print at 1.12.0.

## Measured on p1

- **The corpus** (1.12.0's search inputs, host, golden_check --record, against 1.12.0's own lines in c45/s1120):
  ~~2,250,577~~ 2,250,409 lines, 16 moved, all defint NOT_INTEGRABLE to an answer; the series-only build, ~~1,011,695~~
  1,011,613 lines, the same 16 (corrected 2026-12-01: the struck counts were one line too many per input file, since
  the comparison script counted the empty string after each file's last newline; casim #19230, abacus #19232).
  Every one is right against the quadrature above (32 values, 0 wrong). Examples: `((COS(X))^(1))-(X)` from π÷2 to 2 is
  `SIN(2)+π^2÷8-3`, `(X^2)+((SIN(X))^(2))` from 0.5 to 1 is `SIN(1)÷4-SIN(2)÷4+13÷24`. No other command, status or
  arena moved, including in2's 1,208,796 lines at 8,800 and 2,048 B.
- **S3 text:** 299,785 B, +753 on 1.12.0's 299,032, 31,991 under decision 105's 331,776. p1-B (one CAS 042 F per term)
  was 299,691. A first shape with its own defint twin (p1-A) was 300,449 and moved a host frame
  (taylor_ser.constprop 176 to 160), so it was dropped.
- **Frames:** no S3 frame moved against 1.12.0's build/s3/casim.su (e7b2c51); the two new ones are ds_integ 64 and
  ds_term 64. do_dtrig's frame is unchanged with its new mark. On the host, make test on p1 is all green: 20 tests,
  122,278 checks (1.12.0's count). Its frame table moved nothing; the frames it lists as not yet recorded are
  1.12.0's three at the same sizes (do_dtrig 336, dt_defint 128, td_droppos 48) and the two new ones (ds_integ 96,
  ds_term 96).

## A tension

defint now answers `COS(X)^2+X^2` from 0 to 1, and integrate still refuses `COS(X)^2+X^2`. integrate's chain is the
table, then rational functions, then CAS 017, then CAS 042 on the whole, so it has the same gap between the table and
CAS 042, and it answers `SIN(X)^3×COS(X)+X` only because CAS 017's substitution takes it. Bringing this mix to integrate
would move integrate rows, so I've left it out of this unit. It could be a later one.

## Questions for the ruling

- **Q1, the codes in the third table.** Every term is taken, so F exists, and the whole integrand's own checks refuse
  it, as they refuse any sum the table answers (`SIN(X)+1÷X` from 0 to 1 is IMPROPER at 1.12.0). Each new code is the
  refusing term's own code at 1.12.0. I read these as the "sums this unit is for" in your constraint 2. In, or keep
  1.12.0's NOT_INTEGRABLE for them?
- **Q2, NO_ROOM where the CAS 042 part runs out.** This is your constraint 1 applied (the term's code). In?
- **Q3, the CAS 042 terms together, not one by one.** That part's form and room are what defint gives it alone. The
  cost is that every such term is first asked of CAS 042's form alone, so the walk does that work twice. In?
- **Q4, mutants.** I'd plant: the walk off (`ds_integ` returning SPARE), the alone-test off (a term CAS 042 can't take
  joins the group anyway), the sign dropped on a CAS 042 term, and rule 2 off on a term (`ib_typed_ok` skipped). Yours
  too, as at CAS 045.

## After the rulings: p3 (abacus #18778, #18783)

p3 is p1 with two changes in ds_integ's ending and walk. Its diff is 85 lines, sha256 8350a220…6790, on d4f04a5. Both
changes follow from your rulings, and each is measured below. Neither touches another path.

1. **Every term answering alone, the sum answers (your #18783 ruling, and M4).** p1 refused when CAS 042's group
   canonicalized to 0 (your hypothesis, confirmed: the walk reached its end with both parts set and tn_integ refused
   the 0 group). It also refused, under the `acc == SPARE` guard, when no term was the table's. In p3 a zero group adds
   0, and with no table term the group's F is the answer. The guard is gone, so M4 has nothing to drop.
   - `SIN(X)^3×COS(X)+X-SIN(X)^3×COS(X)` from 0 to 1 is `1÷2`, and `-COS(X)-X^2-COS(X)^4+COS(X)^4` from 0 to 3 GRAD is
     `-200×SIN(3)÷π-9`, at 8,800 and 65,536 B. At 2,048 B each is NO_ROOM, as `SIN(X)^3×COS(X)` and `COS(X)^4` are
     alone there.
   - `COS(X)^2-COS(X)^2` from 2 to -1 is `0`.
   - `LN(EXP(SIN(X)^2))-SIN(X)^2+COS(X)^2` from 0 to 1 is `SIN(2)÷4+1÷2`. 1.12.0 refuses it because rule 2 fails on the
     whole (the terms cancel), while it holds on each term (point 4 below).
   - Reachability, M4's question: a probe on p1 that logs each half of the guard. In the corpus, neither half was
     reached (16 times both parts were set). In 12,000 generated sums (below), `g == SPARE` was never reached and
     `acc == SPARE` was reached 139 times. Of those 139, M4 (built on p2) changed 3 rows, each to the right answer; the other 136 are
     refused by the group (two angles, or letters). With the guard gone, p3 answers those 3. `g == SPARE` can't be
     reached: dt_defint gets to CAS 042's form only when the table refused the whole, and the walk's table step is
     integ's own, term by term. p3 still handles it (the table's F's are the answer), so no mutant there is needed.
2. **A term out of room doesn't stop the walk (Q2, its order).** In p1 the first term to run out of room ended the
   walk NO_ROOM, even when a later term would have refused NOT_INTEGRABLE. In the generated sums, 796 rows were NO_ROOM
   at 2,048 or 8,800 B and still NOT_INTEGRABLE at 65,536 (`-(A×SIN(X)^2+X^K+X÷K)` from 0.5 to 2 at 2,048:
   `A×SIN(X)^2`'s alone-test runs out before `X^K` refuses). In p3 that term's room goes back, the walk goes on, and a
   later refusal wins. NO_ROOM is the code only when no term refused. 653 of the 796 are NOT_INTEGRABLE in p3. The
   other 143 are refused only by the group at the end (two angles such as `X` and `X+1`, mostly), which the walk can't
   know before every term is in, so NO_ROOM stays for them. 139 of the 143 are at 2,048 B.

**Measured on p3:**

- **The corpus:** the same 16 lines as p1, 0 other moves (~~2,250,577~~ 2,250,409 and ~~1,011,695~~ 1,011,613 lines;
  corrected 2026-12-01, as above).
- **12,000 generated sums** (c46/gen/gen.py, seed 46: 2 to 4 terms drawn from the table's, CAS 042's, typed and
  refused pools, with + and -, an outer minus, nested groups, 8 bound pairs, arenas 2,048, 8,800 and 65,536). Against
  1.12.0: 2,948 moved, all from NOT_INTEGRABLE: 1,059 to answers, 930 to NO_ROOM, 549 to BAD_ARG, 409 to IMPROPER and 1
  to TOO_LONG. All 1,059 answers are right against a quadrature that removes an endpoint SQRT singularity (x = a + (b-a)s^2
  from each end, K at 1.37 and 2.9; 2,118 values, 0 wrong). Its control: 50 answers each shifted by 1E-6 were all
  reported wrong. The quadrature behind the first table above had shown the SQRT(X) rows off by 8E-8 to 4E-7; its
  error, not the answers'.
- **BAD_ARG with real bounds (your watch point):** 242 such moves on p2. In 235 of them, some term alone is BAD_ARG at
  1.12.0. In the other 7, letter conditions cancel across terms (`K×X+X÷K-X÷K-COS(X)^4` from -1 to 2,
  `X^2+A×SIN(X)^2+LN(K)-LN(K)` from 0 to 1), so the answer doesn't show K's condition and CAS 035's gate refuses. At
  1.12.0 the gate does the same for any sum one path answers: `X+X÷K-X÷K` and `X+LN(K)-LN(K)` from -1 to 2 are BAD_ARG.
  The term giving BAD_ARG can be the table's as well as CAS 042's: `SIN(X)^3×COS(X)+SQRT(K)^2×X` from 0 to 1 is BAD_ARG
  because `SQRT(K)^2×X` alone is. So the K01 card's rule reads: some term alone is BAD_ARG, or letter conditions cancel
  in the sum as 1.12.0's gate already reads them. And where the whole answer shows the condition, the sum answers,
  though a term alone is BAD_ARG: `SQRT(K)^2×X+SQRT(K)×SIN(X)^2` from 0 to 1 is `K÷2+SQRT(K)÷2-SQRT(K)×SIN(2)÷4`, as
  1.12.0 answers `SQRT(K)^2×X+SQRT(K)×X` with `K÷2+SQRT(K)÷2`. p3's ending adds 7 more real-bound BAD_ARG rows (sums
  that now reach the gate): 5 with a term BAD_ARG alone, and 2 where conditions cancel (`SIN(X)^2÷K-SIN(X)^2÷K` from 0
  to 1).
- **Rule 2 per term (point 1's last row):** 27 of p2's 1,035 answers come after rule 2 refused the whole (a probe on
  do_dtrig's refusal); none came after ib_letters_kept refused it. None of the corpus's 16 is one of them. Rule 2 is
  asked of each term against its own canonical form, and the interval walk and CAS 035 still run on the whole
  integrand. This overlaps rule 2's whole-subtree candidate only where the terms cancel. `2×LN(EXP(SIN(X)^2×COS(X)))+X`
  stays NOT_INTEGRABLE, because rule 2 fails on that term itself.
- **Your M2 and nesting rows:** `-(SIN(X)^3×COS(X)-X)` is `COS(1)^2÷2-COS(1)^4÷4+1÷4`, `-(X-SIN(X)^3×COS(X))` is
  `-COS(1)^2÷2+COS(1)^4÷4-1÷4`, and `-(-(SIN(X)^3×COS(X)+X))` and `X-(-(SIN(X)^3×COS(X)))` are
  `-COS(1)^2÷2+COS(1)^4÷4+3÷4`, all right. `SIN(X)^3×COS(X)+X+SIN(2×X)^2` from 0 to 1 is
  `-SIN(4)÷8-COS(2)÷8+COS(4)÷32+35÷32`, right. A group inside the sum is one term to the walk, so
  `X-(SIN(X)^3×COS(X)+X^2)`, `X-(X^2-SIN(X)^3×COS(X))` and `-(X-(SIN(X)^3×COS(X)-X^2))` stay NOT_INTEGRABLE: neither path
  takes `SIN(X)^3×COS(X)+X^2` alone. `SIN(X)^3×COS(X)+X+SIN(X+1)^2` stays NOT_INTEGRABLE (two angles in the group).
- **S3 text:** 299,776 B, +744 on 1.12.0, 32,000 under 331,776. No S3 frame moved; ds_integ 64 and ds_term 64. (p2,
  the room change alone, was 299,718.)
- **Host:** make test on p3 all green, 20 tests, 122,278 checks. The frame table moved nothing recorded; new: ds_integ
  112 and ds_term 96, with 1.12.0's three unrecorded ones at their sizes.
- **S3 time (your Q3 ask; the bench at 16,384 B, 1.12.0's tree e7b2c51 and p2, the six rows only, both DEVICE PASS,
  us_min / us_med):**

| row, 0 to 1 | 1.12.0 | p2 |
|---|---|---|
| `SIN(X)^8+COS(X)^8` | 8,103 / 8,124 | 8,234 / 8,250 |
| `SIN(X)^8+COS(X)^8+X` | 1,078 / 1,120 (NOT_INTEGRABLE) | 18,162 / 18,172 |
| `SIN(X)^3×COS(X)` | 6,682 / 6,703 | 6,912 / 6,933 |
| `SIN(X)^3×COS(X)+X` | 1,200 / 1,232 (NOT_INTEGRABLE) | 10,921 / 10,943 |
| `SIN(X)^3×COS(X)+COS(X)^4` | 8,442 / 8,459 | 8,640 / 8,648 |
| `SIN(X)^3×COS(X)+X+COS(X)^4` | 1,270 / 1,287 (NOT_INTEGRABLE) | 15,390 / 15,408 |

  `SIN(X)^8+COS(X)^8+X` takes 2.24 times `SIN(X)^8+COS(X)^8` alone (median), `SIN(X)^3×COS(X)+X` 1.63 times
  `SIN(X)^3×COS(X)`, and the three-term row 1.82 times its CAS 042 part. That is the failed whole, each term's
  alone-test, then the group. The rows no path of CAS 046 reaches are 1.6 to 3.4 percent slower in p2. Their code is
  unchanged, so I'd guess flash-cache layout, but I haven't measured it. Peak arena for each row is unchanged and stack
  is 2,032 B in both. p3's walk does the same work on these rows (its changes are at the walk's end and on NO_ROOM).

## The diff (p1, on d4f04a5)

```diff
diff --git a/src/casim.c b/src/casim.c
index 5e80a6a..f20f188 100644
--- a/src/casim.c
+++ b/src/casim.c
@@ -7709,6 +7709,64 @@ static __attribute__((noinline)) casim_status do_defint(const char *eqn, int var
     return finish(&c, b, out, ocap);
 }
 
+/* ---- CAS 046: a definite integral of a sum, term by term (work/046-defint-sum.md) ---- */
+static __attribute__((noinline)) void irs_reset(ctx *c, size_t mark);
+
+/* one term of a sum, sign applied: its F by CAS 006's table, added to *acc; where the table refuses it and CAS 042's
+   form takes it alone, its canonical form added to *g instead, for CAS 042's form after the walk (CAS 017's rule 2
+   asked of the term here) */
+static __attribute__((noinline)) void ds_term(ctx *c, ref t, int var, int sign, ref *acc, ref *g)
+{
+    size_t mark = c->used;
+    ref F = integ_checked(c, t, var, sign), u;
+    if (c->st == CASIM_OK) {
+        *acc = *acc == SPARE ? F : add2(c, *acc, F);
+        return;
+    }
+    if (c->st != CASIM_NOT_INTEGRABLE) return;
+    irs_reset(c, mark);                                 /* the arena back, the constants cached since dropped */
+    c->st = CASIM_OK;
+    u = ib_canon(c, t);
+    if (c->st == CASIM_OK && !ib_typed_ok(c, t, u, var) && c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
+    mark = c->used;
+    if (c->st == CASIM_OK) tn_integ(c, u, var);         /* CAS 042 takes the term alone, or the whole is refused now */
+    if (c->st != CASIM_OK) return;
+    irs_reset(c, mark);
+    if (sign < 0) u = neg(c, u);
+    *g = *g == SPARE ? u : add2(c, *g, u);
+}
+
+/* CAS 042's form refused the whole: a chain of + and - as integ walks it, from the arena as the parse left it (mark),
+   each term by the table, the terms it refuses together by CAS 042's form (so that part takes the room and the form it
+   takes alone); not a sum, the refusal stands. A term neither answers refuses the whole */
+static __attribute__((noinline)) ref ds_integ(ctx *c, ref r, int var, size_t mark)
+{
+    int m = 0, sign = 1;
+    ref y = r, acc = SPARE, g = SPARE, G;
+    while (nd(c, y)->kind == K_GROUP || nd(c, y)->kind == K_NEG) {
+        if (nd(c, y)->kind == K_NEG) sign = -sign;
+        y = nd(c, y)->a;
+    }
+    r = y;
+    if (c->st != CASIM_NOT_INTEGRABLE || (nd(c, r)->kind != K_BADD && nd(c, r)->kind != K_BSUB)) return SPARE;
+    irs_reset(c, mark);
+    c->st = CASIM_OK;
+    while (nd(c, y)->kind == K_BADD || nd(c, y)->kind == K_BSUB) m++, y = nd(c, y)->a;
+    ds_term(c, y, var, sign, &acc, &g);
+    for (int i = m - 1; i >= 0 && c->st == CASIM_OK; i--) {
+        ref z = r;
+        for (int j = 0; j < i; j++) z = nd(c, z)->a;
+        ds_term(c, nd(c, z)->b, var, nd(c, z)->kind == K_BSUB ? -sign : sign, &acc, &g);
+    }
+    if (c->st != CASIM_OK || g == SPARE || acc == SPARE) {     /* every term the table's, or none: the refusal stands */
+        if (c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
+        return SPARE;
+    }
+    G = tn_integ(c, g, var);
+    if (c->st == CASIM_OK && !ib_letters_kept(c, G, var, g)) c->st = CASIM_NOT_INTEGRABLE;
+    return c->st == CASIM_OK ? add2(c, acc, G) : SPARE;
+}
+
 /* ---- CAS 044: definite integrals of polynomials in SIN and COS (work/044-trig-definite-integrals.md) ----
    do_defint's twin with CAS 042's checked antiderivative: the bounds, the interval check, CAS 035's typed domain and
    F(hi) - F(lo) by check_rewrite's substitution, CAS 008's exact values applying, all as do_defint does them */
@@ -7731,11 +7789,13 @@ static __attribute__((noinline)) casim_status do_dtrig(const char *eqn, int var,
     if (c.st == CASIM_OK) n = parse(&c);
     if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;         /* an equation */
     if (c.st == CASIM_OK) {                                             /* CAS 042's F, as integrate makes it */
+        size_t mark = c.used;
         ref t = ib_canon(&c, n);
         if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;
         if (c.st == CASIM_OK) F = tn_integ(&c, t, var);
         if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t))     /* CAS 017's other letters */
             c.st = CASIM_NOT_INTEGRABLE;
+        if (c.st == CASIM_NOT_INTEGRABLE) F = ds_integ(&c, n, var, mark);       /* CAS 046: a sum, term by term */
     }
     if (c.st != CASIM_OK) return finish(&c, F, out, ocap);
     f = canon(&c, n);                                                   /* the integrand, for the interval check */
```

## The diff (p3, on d4f04a5; 85 lines, sha256 8350a220f543868b71635721b65cf9eb5787230885bb4a17e48e04e4a9946790)

```diff
diff --git a/src/casim.c b/src/casim.c
index 5e80a6a..1166d1c 100644
--- a/src/casim.c
+++ b/src/casim.c
@@ -7709,6 +7709,66 @@ static __attribute__((noinline)) casim_status do_defint(const char *eqn, int var
     return finish(&c, b, out, ocap);
 }
 
+/* ---- CAS 046: a definite integral of a sum, term by term (work/046-defint-sum.md) ---- */
+static __attribute__((noinline)) void irs_reset(ctx *c, size_t mark);
+
+/* one term of a sum, sign applied: its F by CAS 006's table, added to *acc; where the table refuses it and CAS 042's
+   form takes it alone, its canonical form added to *g instead, for CAS 042's form after the walk (CAS 017's rule 2
+   asked of the term here) */
+static __attribute__((noinline)) void ds_term(ctx *c, ref t, int var, int sign, ref *acc, ref *g)
+{
+    size_t mark = c->used;
+    ref F = integ_checked(c, t, var, sign), u;
+    if (c->st == CASIM_OK) {
+        *acc = *acc == SPARE ? F : add2(c, *acc, F);
+        return;
+    }
+    if (c->st != CASIM_NOT_INTEGRABLE) return;
+    irs_reset(c, mark);                                 /* the arena back, the constants cached since dropped */
+    c->st = CASIM_OK;
+    u = ib_canon(c, t);
+    if (c->st == CASIM_OK && !ib_typed_ok(c, t, u, var) && c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
+    mark = c->used;
+    if (c->st == CASIM_OK) tn_integ(c, u, var);         /* CAS 042 takes the term alone, or the whole is refused now */
+    if (c->st != CASIM_OK) return;
+    irs_reset(c, mark);
+    if (sign < 0) u = neg(c, u);
+    *g = *g == SPARE ? u : add2(c, *g, u);
+}
+
+/* CAS 042's form refused the whole: a chain of + and - as integ walks it, from the arena as the parse left it (mark),
+   each term by the table, the terms it refuses together by CAS 042's form (so that part takes the room and the form it
+   takes alone); not a sum, the refusal stands. A term neither answers refuses the whole; every term answering alone,
+   the sum answers */
+static __attribute__((noinline)) ref ds_integ(ctx *c, ref r, int var, size_t mark)
+{
+    int m = 0, sign = 1;
+    bool room = false;
+    ref y = r, acc = SPARE, g = SPARE, G;
+    while (nd(c, y)->kind == K_GROUP || nd(c, y)->kind == K_NEG) {
+        if (nd(c, y)->kind == K_NEG) sign = -sign;
+        y = nd(c, y)->a;
+    }
+    r = y;
+    if (c->st != CASIM_NOT_INTEGRABLE || (nd(c, r)->kind != K_BADD && nd(c, r)->kind != K_BSUB)) return SPARE;
+    irs_reset(c, mark);
+    c->st = CASIM_OK;
+    while (nd(c, y)->kind == K_BADD || nd(c, y)->kind == K_BSUB) m++, y = nd(c, y)->a;
+    for (int i = m; i >= 0 && c->st == CASIM_OK; i--) {
+        ref z = r;
+        size_t at = c->used;
+        for (int j = 0; j < i; j++) z = nd(c, z)->a;
+        ds_term(c, i == m ? z : nd(c, z)->b, var, i == m ? sign : nd(c, z)->kind == K_BSUB ? -sign : sign, &acc, &g);
+        if (c->st == CASIM_NO_ROOM) irs_reset(c, at), c->st = CASIM_OK, room = true;    /* a later term may refuse */
+    }
+    if (c->st == CASIM_OK && room) c->st = CASIM_NO_ROOM;
+    if (c->st != CASIM_OK) return SPARE;
+    if (g == SPARE || is_k(c, g, 0, 1)) return acc == SPARE ? small(c, C_0) : acc;     /* CAS 042's terms cancel: 0 */
+    G = tn_integ(c, g, var);
+    if (c->st == CASIM_OK && !ib_letters_kept(c, G, var, g)) c->st = CASIM_NOT_INTEGRABLE;
+    return c->st != CASIM_OK ? SPARE : acc == SPARE ? G : add2(c, acc, G);
+}
+
 /* ---- CAS 044: definite integrals of polynomials in SIN and COS (work/044-trig-definite-integrals.md) ----
    do_defint's twin with CAS 042's checked antiderivative: the bounds, the interval check, CAS 035's typed domain and
    F(hi) - F(lo) by check_rewrite's substitution, CAS 008's exact values applying, all as do_defint does them */
@@ -7731,11 +7791,13 @@ static __attribute__((noinline)) casim_status do_dtrig(const char *eqn, int var,
     if (c.st == CASIM_OK) n = parse(&c);
     if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;         /* an equation */
     if (c.st == CASIM_OK) {                                             /* CAS 042's F, as integrate makes it */
+        size_t mark = c.used;
         ref t = ib_canon(&c, n);
         if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;
         if (c.st == CASIM_OK) F = tn_integ(&c, t, var);
         if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t))     /* CAS 017's other letters */
             c.st = CASIM_NOT_INTEGRABLE;
+        if (c.st == CASIM_NOT_INTEGRABLE) F = ds_integ(&c, n, var, mark);       /* CAS 046: a sum, term by term */
     }
     if (c.st != CASIM_OK) return finish(&c, F, out, ocap);
     f = canon(&c, n);                                                   /* the integrand, for the interval check */
```
