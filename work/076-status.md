# CAS 076: a power of 0 with X in the exponent, and a series at a point where the text has a value alone

Built 2026-12-28 on 1.37.0. It mends three of the lines that 1.37.0's notes list as known wrong.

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

1, 2, 5 and 7 were wrong answers. 1, 5 and 7 are as old as 1.0.0, 2 since 1.36.0.

## 2. The rules

- **limit: 0^u is 0.** Where limit's variable is in u, 0^u has a value only for u > 0, and there it is 0. CAS 073 and 1.37.0 read the
  condition u > 0 from the typed text. The power itself now counts as that 0 in the typed tree (lm_zraw), before canon and, for the other
  conditions, after they are listed. So a divisor 0^X is 0, and not a hole at single points that a limit may leave out.
- The base counts as 0 where canon makes it 0. The exponent must still hold the variable then: 0^(X-X) is 0^0, which Casimir takes as 1
  everywhere, so `0^(0^X)` at 1 is `1`.
- One such power inside another: from the inside out, again until none is left.
- **taylor: a value on one side at least.** From order 1 on, the typed text's conditions are read just left and just right of the point, as
  limit reads them (taylor_alone). If both sides fail there is no series. One side is enough, as before: X^(5÷2) at 0 to order 2 is `0`.
  Order 0 is the value at the point and stays. A side that isn't decided shows nothing.

## 3. What was checked

- 80,000 random lines, half of them limits and half series, against 1.37.0 and judged by the text's own values on both sides of the point
  (56,000 of them before a last change that only gives back arena): 994 wrong answers are right now and 1,940 refusals became right answers. Two
  right answers, both `UNDEFINED`, became `NO_ROOM` at 16,384 B. No right answer became a wrong one.
  Not judged: 7,404 series that both versions call `UNDEFINED` though the text has a value on a side (a corner, a root's edge), and 71 answers
  the judge couldn't read.
- Two faults of the draft were found by these lines: a power in the base of another was left out, and (0^X)^((0^X)×(X+1)) was 0 and not 1.
- Four older rows move, all from `UNDECIDED` to a right answer: work/073-examples.txt's 0^(X+K), work/075-examples.txt's X+0^(K×X) twice and 1÷0^(K×X).
- The golden corpus: none moves. scripts/near-values.py has seven new texts with 0^X.
- 11 new mutants, each caught by a row.
- S3 code 374,419 B, 809 B more than 1.37.0, 18,797 B under the line. No function's frame grew there or on the host.
- `make test` was green once without a single one of this unit's rows: scripts/doc-examples.py has a list of files, and this one's wasn't in
  it. A file from work/016 on that the list doesn't name fails the check now.

## 4. Still open

- **simplify** gives `0^X÷0^X` as `1`, and 0^K without the limit's variable isn't read as 0 in limit: 0^K+X at 1 is `UNDECIDED`.
- The rows a letter's condition writes can always hold: `2×EXP(K)>0`.
