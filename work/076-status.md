# CAS 076: a power of 0 with X in the exponent, and a series at a point where the text has a value alone

Built 2026-12-28 on 1.37.0. It mends three of the lines that 1.37.0's notes list as known wrong, and
three more kinds that abacus found in taylor when reading the first version (da1c036): 8 to 10 in the table.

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

1, 2, 5, 7 to 11 and 13 were wrong answers. 1, 5 and 7 are as old as 1.0.0, 2 since 1.36.0. For 8 to 13 only 1.37.0 was looked at.

## 2. The rules

- **limit: 0^u is 0.** Where limit's variable is in u, 0^u has a value only for u > 0, and there it is 0. CAS 073 and 1.37.0 read the
  condition u > 0 from the typed text. The power itself now counts as that 0 in the typed tree (lm_zraw), before canon and, for the other
  conditions, after they are listed. So a divisor 0^X is 0, and not a hole at single points that a limit may leave out.
- The base counts as 0 where canon makes it 0. The exponent must still hold the variable then: 0^(X-X) is 0^0, which Casimir takes as 1
  everywhere, so `0^(0^X)` at 1 is `1` (abacus's ruling, 2026-12-28).
- One such power inside another: from the inside out, again until none is left.
- **taylor: a value on one side at least.** From order 1 on, the typed text's conditions are read just left and just right of the point, as
  limit reads them (taylor_alone). If both sides fail there is no series. One side is enough, as before: X^(5÷2) at 0 to order 2 is `0`.
  Order 0 is the value at the point, with 0^0 = 1 (10). A side that isn't decided shows nothing.
- **taylor: the letters' conditions for those values (taylor_rows).** Where both sides are decided, a condition is a row if both need it, or
  if only one side has values and needs it. (K×X)^(5÷2) at 0 has none: each K but 0 gives it one side, and at K = 0 it is 0.
- **limit and taylor: ABS(u) near the point (lm_absnear).** Where u's sign is told on a side, the typed ABS(u) is u or -u there, before the
  conditions are listed and before canon. A limit from both sides whose ABS changes its sign walks each side with its own text (lm_fside), and
  the value at the point doesn't count for it. u with another letter stays as it was. A 0^u whose u holds an ABS that isn't told
  yet waits for it: (0^X×0^(X+1))^(X-ABS(X)) at 1 is 0^0.
- A condition's slope that holds SGN(0) decides nothing (td_mixed): it wrote the row `K×SGN(0)>0`.

## 3. What was checked

- On this version's code: 36,000 random lines, half of them limits and half series, against 1.37.0 and judged by the text's own values on both sides of the
  point. 401 wrong answers are right now and 1,621 refusals became right answers. 846 `UNDEFINED` at order 0 became the value that 0^0 = 1 gives.
  No right answer became a wrong one; five right ones, all `UNDEFINED`, became refusals: three `UNDECIDED` at order 0, where 0^0 was the
  hole and (-2)^u is left, and two `NO_ROOM` at 16,384 B. One wrong answer became a refusal.
  Not judged: 2,429 series that both versions call `UNDEFINED` though the text has a value on a side (a corner, a root's edge), and 25 answers the
  judge couldn't read.
- 8,206 series with letters, each row tried with 24 pairs of values for K and A: 3,027 answers got the row they lacked, 46 still lack one (section
  4), and no row was too strong.
- The first version (da1c036) had its own 80,000 lines, none made wrong.
- Two faults of the draft were found by these lines: a power in the base of another was left out, and (0^X)^((0^X)×(X+1)) was 0 and not 1. Two more of the second version: (0^X×0^(X+1))^(X-ABS(X)) at 1 was 0 and not 1, and
  `0÷(X-ABS(X))` at 1 was BAD_ARG.
- Four older rows moved with da1c036, all from `UNDECIDED` to a right answer: work/073-examples.txt's 0^(X+K), work/075-examples.txt's X+0^(K×X) twice and 1÷0^(K×X).
- A fifth in this version: work/073-examples.txt's taylor 0^(X^2) at 0 to order 0, from `UNDEFINED` to `1` (10).
- The golden corpus: none moves. scripts/near-values.py has seven new texts with 0^X.
- 26 new mutants, each caught by a row.
- S3 code 376,242 B, 2,632 B more than 1.37.0, 16,974 B under the line. No function's frame grew there or on the host.
- `make test` was green once without a single one of this unit's rows: scripts/doc-examples.py has a list of files, and this one's wasn't in
  it. A file from work/016 on that the list doesn't name fails the check now.

## 4. Still open

- **simplify** gives `0^X÷0^X` as `1`, and 0^K without the limit's variable isn't read as 0 in limit: 0^K+X at 1 is `UNDECIDED`.
- **taylor, two letters that need the same sign:** (K×X)^(5÷2)+(A×X)^(5÷2) at 0 to order 1 is `0` without a row. It has values on a side only
  where K and A have the same sign, and a row can't say that yet. limit at 0+ gives `0; A>0; K>0`.
- An ABS with another letter: (A×ABS(K×X))^(5÷2) at 0 is `UNDECIDED` in limit, and in taylor to order 1 `0` without the row it
  needs (A > 0, for K other than 0).
- The rows a letter's condition writes can always hold: `2×EXP(K)>0`.
