# CAS 076: a power of 0 with X in the exponent, and a series at a point where the text has a value alone

Built 2026-12-28 on 1.37.0. It mends three of the lines that 1.37.0's notes list as known wrong, and
three more kinds that abacus found in taylor when reading the first version (da1c036): 8 to 10 in the table. The second version (1edb06b) had
a fault of its own that abacus found, a power of 0 whose exponent is a hidden 0. The third (4a9a0d0) took a slope at 1 or 2 for one at ∞. The fourth (7ba9211) needed very long for a nest of ABS (section 3), and the fifth (d4d53b4) mended that
with a recursion that the depth guard didn't count. The sixth, not committed, tried an ABS again and again where there was no room to read it. The seventh (08d5999) took an ABS with another sign on each side for one without room. This is the eighth.

## 1. What changed

| | Line | 1.37.0 | Now |
|---|---|---|---|
| 1 | limit 0^X÷0^X at 1; 1÷(1÷0^X) at 1 | `1`; `0` | `UNDEFINED` |
| 2 | limit (-2)^(0^X) at 1 | `UNDEFINED` | `1` |
| 3 | limit SQRT(0^X) at 1; LN(0^X) at 1 | `UNDECIDED` | `0`; `UNDEFINED` |
| 4 | limit X+0^(K×X) at 1 | `UNDECIDED` | `1; K>0` |
| 5 | taylor (-X^2)^(5÷2) at 0, order 1 and up | `0` | `UNDEFINED` |
| 6 | taylor SQRT(-X^4) at 0, order 1 and up | `UNDECIDED` | `UNDEFINED` |
| 7 | taylor 0^(X^2)÷0^(X^2) at 0, order 1 | `1` | `UNDEFINED` |
| 8 | taylor (-ABS(X))^(5÷2) at 0, order 1 and up; 2+SQRT(-ABS(X))^3 | `0`; `2` | `UNDEFINED` |
| 9 | taylor (K×X^2)^(5÷2) at 0, order 1 and up | `0` | `0; K>0` |
| 10 | taylor 0^X, 0^(X^2), 2+0^X at 0, order 0 | `UNDEFINED` | `1`, `1`, `3` |
| 11 | limit 0÷(X-ABS(X)) at 1; ((X-ABS(X))^2)^(X^2) at 0 | `0`; `1` | `UNDEFINED` |
| 12 | limit 1÷(X-ABS(X)) at 1; (1-COS(ABS(X)))÷X^2 at 0 | `UNDECIDED` | `UNDEFINED`; `1÷2` |
| 13 | limit (K×ABS(X))^(5÷2) at 0+, and from both sides | `0; K×SGN(0)>0`; `UNDEFINED` | `0; K>0` |
| 14 | limit 0÷(X-ABS(X)) at ∞; (X+1)^(X+ABS(X)-1) at -∞ | `0`; `UNDEFINED` | `UNDEFINED`; `0` |
| 15 | limit (-2)^(SIN(X)^2+COS(X)^2); (-2)^(SQRT((X-3)^2)-X) at ∞ | `UNDEFINED` | `UNDECIDED` |

1, 2, 5, 7 to 11 and 13 to 15 were wrong answers. Each line above was run through all 43 releases. Wrong since 1.0.0: 1, 5, 7, 8, 9, 11 and `0÷(X-ABS(X))` at ∞
in 14. Since 1.36.0: 2, 10, 15 and the other line of 14. 13 had no row until 1.3 and has been as in the table since 1.4.0. taylor (-X^2)^π, a sibling of 5, was
`UNDECIDED` until 1.36.0 and `0` only in 1.37.0.

## 2. The rules

- **limit: 0^u is 0 where u is shown not to be 0.** Where limit's variable is in u, 0^u is 0 for u > 0, has no value for u < 0, and is 0^0 = 1 where
  u is 0 (abacus's rulings, 2026-12-28). The condition u > 0 is read from the typed text as before. The power itself reads as 0 in the typed
  tree (lm_zpass) only where u is shown not to be 0 beside the point: by its value there, its first derivative that isn't 0, its limit, or factor by
  factor (lm_near, lm_nonzero). So a divisor 0^X is 0, and not a hole at single points that a limit may leave out.
- Where that isn't shown the whole limit is `UNDECIDED` (raw_zpow): 0^((SIN(X)^2+COS(X)^2-1)^2) is 0^0, and nobody has told casim so. "Not below 0" is no
  proof of "above 0"; the second version took it for one.
- **limit: u^e with u below 0** has no value on a whole side only where e is shown to change (lm_varies): (-2)^(SIN(X)^2+COS(X)^2) is -2.
  On the way to ∞ or -∞ a slope at 1 or 2 counts only where e is one formula on the whole line (lm_onepiece, abacus #37693): no root, no ABS, no power that
  isn't whole with X in its base, no inverse function, and LN and LOG only of a+b×X. SQRT((X-3)^2)-X falls until 3 and is -3 from there on.
- One such power inside another: from the inside out, in one pass.
- **taylor: a value on one side at least.** From order 1 on, the typed text's conditions are read just left and just right of the point, as
  limit reads them (taylor_alone). If both sides fail there is no series. One side is enough, as before: X^(5÷2) at 0 to order 2 is `0`.
  Order 0 is the value at the point, with 0^0 = 1 (10). A side that isn't decided shows nothing.
- **taylor: the letters' conditions for those values (taylor_rows).** Where both sides are decided, a condition is a row if both need it, or
  if only one side has values and needs it. (K×X)^(5÷2) at 0 has none: each K but 0 gives it one side, and at K = 0 it is 0.
- **limit and taylor: ABS(u) near the point (lm_absnear).** Where u's sign is told on a side, or on the way to ∞ or -∞, the typed ABS(u) is u or -u there, before the
  conditions are listed and before canon. A limit from both sides whose ABS changes its sign walks each side with its own text (lm_fside), and
  the value at the point doesn't count for it. u with another letter stays as it was. A 0^u whose u holds an ABS that isn't told
  yet waits for it: (0^X×0^(X+1))^(X-ABS(X)) at 1 is 0^0.
  In a nest the inner ABS is told first (lm_zpass), so each is read once and not again for every ABS around it. That is a loop from the lowest node of the chain up
  and no recursion, so the depth guard's 44 levels hold for it. The fifth version reached 77 (abacus #40103).
- A condition's slope that holds SGN(0) decides nothing (td_mixed): it wrote the row `K×SGN(0)>0`.

## 3. What was checked

- On the third version's code, against 1.37.0, judged by the text's own values beside the point:
  - 24,000 random lines, half of them limits and half series. 256 wrong answers are right now and 992 refusals became right answers. 565 `UNDEFINED` at order 0
    became the value that 0^0 = 1 gives. No answer became wrong; one right `UNDEFINED` at order 0 became `UNDECIDED`. Not judged: 1,612 series that both versions call
    `UNDEFINED` though the text has a value on a side (a corner, a root's edge), and 20 answers the judge couldn't read.
  - 15,000 limits, at 0, 1, 2, ∞ and -∞, whose powers of 0 hold a hidden 0 in about two of three: 25 kinds that canon doesn't fold, squared, in ABS, in a root, times
    something or plus something. 2,132 refusals became right answers; of 393 wrong ones 217 are right and 176 refused. No answer became wrong. 84 right
    ones became `UNDECIDED`, such as 0^X×0^u with a hidden 0 for u. The second version had 2,868 wrong ones in 9,000 lines like these.
  - 5,448 series with letters, each row tried with 24 pairs of values for K and A: 1,955 answers got the row they lacked, 33 still lack one
    (section 4), and no row was too strong.
- What these judges don't count as wrong: rows that can never hold together (section 4).
- The first two versions had 116,000 lines of their own, without hidden zeros, and none was made wrong. A judge only finds what its generator can say.
- Two faults of the draft were found by these lines: a power in the base of another was left out, and (0^X)^((0^X)×(X+1)) was 0 and not 1. Two more of the second version: (0^X×0^(X+1))^(X-ABS(X)) at 1 was 0 and not 1, and
  `0÷(X-ABS(X))` at 1 was BAD_ARG.
- Four older rows moved with da1c036, all from `UNDECIDED` to a right answer: work/073-examples.txt's 0^(X+K), work/075-examples.txt's X+0^(K×X) twice and 1÷0^(K×X).
- A fifth in this version: work/073-examples.txt's taylor 0^(X^2) at 0 to order 0, from `UNDEFINED` to `1` (10). A sixth: limit ABS(X)-X at ∞, from `UNDECIDED` to `0`.
- The golden corpus: none moves. scripts/near-values.py has seven new texts with 0^X.
- The first two judges again on this version, with 8,000 and 5,000 new lines: no answer became wrong.
- 10,000 limits at ∞ and -∞ of a number below 0 to an exponent in pieces, such as SQRT((X-3)^2)-X. In 1,544 the exponent is a whole number far out, so a value
  exists. 1.37.0 calls 1,543 of them `UNDEFINED`, the third version (4a9a0d0) still 613. This version none: 379 have their value, 1,162 are `UNDECIDED` and 3
  `NO_ROOM`. The price: of 7,345 whose exponent does change, 2,770 still say `UNDEFINED`, 4,574 `UNDECIDED` and one `NO_ROOM`, as SQRT and ABS no longer pass at
  1 and 2. (The counts here before were of a run whose lines were not kept.)
- **What a nest costs.** The fourth version told the outer ABS first, and each one had all those inside it read again. Millions of host instructions for
  1÷(ABS(…X…)) at 0 (about 5.5 ms each on the calculator, so 40 deep was some 20 s):

  | ABS deep | 1.37.0 | fourth version | now |
  |---|---|---|---|
  | 8 | 0.4 | 7.9 | 0.8 |
  | 40 | 5.6 | 3,765 | 43.1 |

  No answer shows that order, so scripts/nest-cost.py measures it in `make test`: four nests 40 deep against one that is told at once, at most 12 times its
  time. They take about 5 times now, and 24 times with the outer one first (mutant cx076-abs-order; a row catches it too).
- **A line without room.** Read on an ESP32-S3 (the sixth version): four ABS around (1+1÷X^EXP(X))^X at 0+, with powers between them, took 44 s to say
  `NO_ROOM`; that limit alone takes 9 s. Each ABS was tried again after the one inside it had run out. Now an ABS around one that ran out isn't
  tried (mutant cx076-abs-room). 30 ABS around that limit cost about 22 times the limit alone, and about 1.9 now; nest-cost.py measures that too, at most 8 times.
  In 1.37.0 one ABS around it costs nothing extra; it is 3 times now (1,038 and 3,099 million instructions), as the ABS's inside is read on its own first.
- **The price of that order.** Two causes, and one of them isn't the arena.
  - In nests of nine ABS or more the 16,384 B run out sooner. Of 85,782 nests of many kinds three lost their answer against the fourth version: 0^(ABS(X-…)) around 1÷X, with
    and without +X behind it, and around SIN(X)^2+COS(X)^2, each at 0. Of 11,340 nests of ABS alone, 4 to 24 deep, 70 did, from 9 deep on, all of the forms 0^(…) and 0^(…)+X.
    The version now lost 69. Against 1.37.0 ten of the 11,340 are lost, from 11 deep on, and 2,063 refusals became answers. No answer changed otherwise. In 65,536 B the lines that were tried come back.
  - Three ABS are enough where telling the inner ones leaves a text that casim refuses: ABS(ABS(ABS(1÷X)^4)^4)+1 at 0+ was `∞` and is `UNDECIDED`, in 65,536 B too, as it
    reads as ABS(1÷X^16) now (section 4). Lines like it are in neither list above.
  - abacus's count, 9,000 limits with two or three ABS against 1.37.0: of about 5,180 answers with a value 55 are refused now (44 in the fourth version), of about 1,810 `UNDEFINED`
    321 are `UNDECIDED`, and 886 refusals became answers.
- The sixth version gives the fifth's answers on all of the 5,218 rows and bench lines, the 85,782 nests and the 11,340. The eighth, which stops at an ABS
  without room, gives them on all rows and bench lines; of the 85,782 nests one right answer became `NO_ROOM`, of the 11,340 two were won and one lost.
- The judges again on the fifth version, with new lines: 6,000 with hidden zeros, 6,000 without and 2,755 series with letters. No answer became wrong. 146 wrong ones of the first
  kind are 82 right and 64 refused, 66 of the second are right, 968 series got the row they lacked and 12 still lack one (section 4). 28 right ones became `UNDECIDED` or `NO_ROOM`.
  On the eighth, 3,000 of each of the first two kinds: 137 wrong ones are 85 right and 52 refused, none became wrong, 14 right ones are refused.
- 50 new mutants, 47 caught by a row, two by the golden corpus and cx076-abs-room by scripts/nest-cost.py.
- The full mutant run left eight older faults alive that 1.37.0's rows had caught. No row was weakened: a power of 0 and an ABS are now
  read before the walk, so the old rows no longer pass through its own 0^e and SGN lines.
  - Test missing, five: cx073-powx-off, -fin, -inf and -near only show where a condition holds a 0^u whose u isn't shown on both sides, and
    cx073-pow-var only in taylor's order 0. Three rows at the end of 076-examples.txt catch them; 1.37.0 prints the same three answers.
  - The fault changes no answer, three: cx073-powx-ninf and -none change "no value" to "not known" in a helper's walk, where both read
    alike, and limit's own walk never meets a 0^u (none in 11,172 limits, by a build that stops there; without the checks before it, it does
    stop). limit-sgn-by-value: in 35,660 calls only `NO_ROOM` became `UNDECIDED`.
- S3 code 378,931 B, 5,321 B more than 1.37.0, 14,285 B under the line. No function of 1.37.0 has a larger frame there or on the host.
- Stack: this unit doesn't make it deeper. But the library's promise of a 12 KB task was wrong before it, and is still. Read on an
  ESP32-S3 with a 16,384 B arena, interrupts masked:

  | Line | 1.33.0 | here (sixth version; the frames are the same now) |
  |---|---|---|
  | `derive X^X^…^X`, 44 X (the bench's deepest until now) | 11,360 | 11,344 |
  | `limit (1+1÷X^EXP(X))^X` at 0+ | 15,104 | 14,480 |
  | `integrate X+(X+(…(X^3+X+1)…))`, 43 deep | 17,360 | 15,936 |
  | `defint` of the same from 0 to 1 | 17,440 | 16,016 |
  | the deepest one a search found: 22 of X+( around a nest of functions | 11,308 | 16,512 |

  All of them end in `NO_ROOM`. limit's quotient step and integrate's own recursion aren't counted by the depth guard; counting them is a
  unit of its own. The search ran on every operation, by the S3's frame sizes; that estimate has been up to 624 B too low against the board.
- `make test` was green once without a single one of this unit's rows: scripts/doc-examples.py has a list of files, and this one's wasn't in
  it. A file from work/016 on that the list doesn't name fails the check now.

## 4. Still open

- **limit, ABS of a high pole:** ABS(1÷X^13) at 0+ is `UNDECIDED`, as in 1.37.0, and so is every higher power; ABS(1÷X^12) and 1÷X^13 without ABS are `∞`. The sign beside the point is
  looked for in twelve derivatives. ABS(ABS(ABS(1÷X)^4)^4)+1 comes to it now, and had its answer in 1.37.0.
- **simplify** gives `0^X÷0^X` as `1`, and 0^K without the limit's variable isn't read as 0 in limit: 0^K+X at 1 is `UNDECIDED`.
- **taylor, two letters that need the same sign:** (K×X)^(5÷2)+(A×X)^(5÷2) at 0 to order 1 is `0` without a row. It has values on a side only
  where K and A have the same sign, and a row can't say that yet. limit at 0+ gives `0; A>0; K>0`.
- **limit, a divisor that is a hidden 0:** 0÷(SIN(X)^2+COS(X)^2-1) and 0÷(X-SQRT(X^2)) at 1 are `0`, as in 1.37.0. They have no value.
- limit 0÷(K×X-ABS(K×X)) at 1 is `0; K≠0`, as in 1.37.0. It has no value for K > 0.
- taylor 0^((1-X)-ABS(X-1)) at 0 to order 1 is `UNDEFINED`, as in 1.37.0. It is 1. And 0^(X^2)×X^2 at 0 to order 1 is `UNDEFINED` and is 0.
- **Rows that can never hold together:** limit SQRT(K×X-ABS(X)) at 0 was `UNDEFINED` and is `0; K<-1; K>1`, and (-ABS(K)×ABS(X))^(1÷3) at 0 is `0; -ABS(K)>0`. 1.37.0
  does the same with SQRT(K×X^2)+SQRT(-K×X^2): `0; K<0; K>0`.
- An ABS with another letter: (A×ABS(K×X))^(5÷2) at 0 is `UNDECIDED` in limit, and in taylor to order 1 `0` without the row it
  needs (A > 0, for K other than 0).
- The rows a letter's condition writes can always hold: `2×EXP(K)>0`.
