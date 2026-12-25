# CAS 073: limit and taylor without the values that aren't there

Limits and series gave a value where the text has none, or left out what it needs of a letter. Blueprint and rulings:
abacus #32562, on casim #32547.

## 1. The faults

All since 1.0.0 unless dated.

| | Line | Up to 1.35.0 | Now |
|---|---|---|---|
| 1 | limit 0^X at 0; from above | `1`; `1` | `UNDEFINED`; `0` |
| 2 | limit 0^(X^2) at 0; 0^X at ∞ | `1`; `UNDEFINED` | `0`; `0` |
| 3 | limit SIN(X)×X^K at 0 | `0` | `UNDECIDED` |
| 4 | taylor X^K at 0, order 1 | `0^K+K×X×0^(K-1)` | `UNDECIDED` |
| 5 | limit X^X at 0; at -2 | `1`; `1÷4` | `UNDEFINED`, from above `1`; `UNDEFINED` |
| 6 | limit (-2)^X at 2 | `4` | `UNDEFINED` |
| 7 | limit K^X at 0 | `1` | `1; K>0` |
| 8 | limit (ABS(X+K)-ABS(K))÷X at 0 | `SGN(K)` | `SGN(K); K≠0` |
| 9 | limit SQRT(ABS(K×X)) at 0 | `UNDEFINED` (1.4.0) | `0` |
| 10 | limit LN(SQRT(K×X)) at 0 from above; LN(ABS(K×X)) at 0 | `UNDEFINED` (1.4.0) | `UNDECIDED` |
| 11 | taylor ACOS(K-X^2) at 0, and ASIN, ATANH, ACOSH | no row | `ABS(K)<1`, ACOSH(K+X) `K>1` |
| 12 | taylor A^π×X at 0; K^X at 0 | no row | `A>0`; `K>0` |

## 2. The rules

- **A power of 0.** 0^u is 0 where u > 0 and has no value where u < 0. limit reads u's sign from the side asked, so 0^X
  at 0 is 0 from above, and 0^X at ∞ is 0. The ruling allowed `UNDECIDED` for both; the true answers cost no more.
  taylor has no series for 0^X at 0: `UNDEFINED`. Where a letter decides u's sign (X^K at 0) it is `UNDECIDED`.
- **X in the exponent.** X runs through all real numbers, not only the whole ones, so the base must be above 0 near the
  point: a row for a letter, `UNDEFINED` for (-2)^X, also at ∞.
- **What is never below 0 needs no row.** SQRT(ABS(u)) and SQRT(u^2) have a value for every u, and LN(ABS(u)) needs u ≠ 0
  only.
- **A power's exponent in taylor.** A^π asks A>0, as A^0.5 does; A^(-LN(8)÷LN(2)) asks A≠0, as its exponent isn't shown to
  be anything but whole.
- **One spelling.** limit wrote ACOS(K+X)'s condition as -ABS(K)+1>0, once beside `ABS(K)<1`. It is `ABS(K)<1` now, and
  -(K+1)^2+1>0 for ACOS(K+1), as in taylor.
- **ABS, ASINH and ACOSH at ±∞** have a limit now: ABS(X) at ∞ was `UNDECIDED` and is `∞`, LN(ABS(X)) and ABS(X)÷X with
  it. ACOS(-X) and ATANH(ABS(X)) at ∞ are `UNDEFINED`, as they have no value there.
- **integrate's steps** put the page's variable in before the text is simplified, as CAS 072 did for limit. No line was found that
  the old order gets wrong.

## 3. What is lost

- limit: a power with X in its exponent as the base of another, such as ((X^2)^(1-X))^(2+X) at 0, was `0` and is `UNDECIDED`.
- limit X×LN(X^K) at 0 from above was `0; 0^K>0`, a row without a meaning. The 0 was right; it is `UNDECIDED`.
- taylor: a row can push a long answer past 191 bytes, `TOO_LONG`: 1÷ACOS(K-X^2) at 1, order 2.

## 4. Left as it is

- A letter alone as the exponent of a base that may be negative has no row: (X+K)^K at -1 is (K-1)^K. No row can say
  "K>1, or K whole".
- X^(2^π) at -2 is (-2)^(2^π), which isn't real: casim can't show that 2^π isn't whole.
- taylor at order 0 takes 0^0 as 1, as casim does everywhere: X^X at 0 is 1. So a base that is 0 for every X and doesn't fold to
  0 gives 1 too: (SIN(X)^2+COS(X)^2-1)^X at 0, order 0, which has no value below 0. Order 1 is `UNDEFINED`, limit `UNDECIDED`.
- SQRT(X)^2 at 0 is X, right on the one side where the text has values.

Refused, though it has an answer: a base above 0 with an exponent that isn't rational, where the limit is the power's own value.
X^π at 2 and 2^X at π are `UNDECIDED`, not 2^π, and so is their series, all since 1.0.0. s_eval, which bounds a constant's rounding
error, takes only a rational exponent, and limit prints a constant only past 8 times its bound. X^π at 1 folds to 1 before that.

## 5. How it was checked

- scripts/near-values.py, in `make check`: 1,469 lines by hand and 800 seeded, 0 false; it refuses its 11 planted answers. 1.35.0
  has 135 false ones among the 1,469.
- 131 rows in work/073-examples.txt, 79 of them moved. The 2,784 example lines of earlier units and the 10,822 golden calls: none moved.
- `make test`: 21 programs, 123,938 checks, 0 failed.
- ESP32-S3 code 393,100 B, 786 more than CAS 072, 116 under the limit; the component's code 517,740 bytes (517,025). No existing
  function's frame grows, on the S3 or on the host; lm_walk's is 64 (80).
- Mutants: 37 new ones, 1,247 in all; 35 are caught by the example rows and the two on integrate's steps by
  scripts/istep-values.py. The full run on this code is not done.
