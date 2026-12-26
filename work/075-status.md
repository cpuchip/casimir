# CAS 075: a value for a power with an irrational exponent

Built 2026-12-26 on CAS 074's step 1. Blueprint: abacus #32734, on casim #32733. limit X^π at 2 was `UNDECIDED` since 1.0.0:
s_eval, which bounds a constant's rounding error, took only a rational exponent.

## 1. What changed

| | Line | 1.36.0 | Now |
|---|---|---|---|
| 1 | limit X^π at 2; 2^X at π; X^X at π | `UNDECIDED` | `2^π`; `2^π`; `π^π` |
| 2 | taylor X^π at 2, order 1 | `UNDECIDED` | `2^π+π×(X-2)×2^(π-1)` |
| 3 | solve X^2=9-2^π; X^2=2^π-9 | `NOT_NUMERIC` | `SOLVED: X=SQRT(-2^π+9); X=-SQRT(-2^π+9)`; `NO REAL ROOTS` |
| 4 | solve SQRT(X)=2^π-9 | `UNDECIDED` | `NO SOLUTION` |
| 5 | simplify ABS(2^π-9) | `ABS(2^π-9)` | `-2^π+9` |
| 6 | sum ((1÷2)^π)^K from 1 to ∞ | `UNDECIDED` | `-(1÷2)^π÷((1÷2)^π-1)` |
| 7 | limit X^(2^π) at -2; solve A×X=(-2)^(2^π) | `(-2)^(2^π)`; `SOLVED: X=(-2)^(2^π)÷A; A≠0` | `UNDEFINED`; `UNDEFINED` |
| 8 | 0^π; 0^(-π) | `0^π`; `0^(-π)` | `0`; `UNDEFINED` |
| 9 | solve X^2=-Z^(1÷1000000), Z = π÷2-ATAN(2)-ATAN(1÷2) | `NO REAL ROOTS` (1.33.0) | `NOT_NUMERIC` |

7 and 9 were wrong answers: (-2)^(2^π) isn't a real number, and Z is 0, so X=0 solves 9.

## 2. The rules

- **The value.** b^e has one where b is shown to be above 0: its error times 8 is below it, as for a sign. It is exp(e × ln b),
  the operations const_val uses, bit for bit (the VCHECK build compares them).
- **The bound.** With rel = b's error ÷ b and δe = e's error, e × ln b is off by at most q = 2 rel (|e| + δe) + δe |ln b|. With q < 1/2 the
  value is off by at most |v| × (2q + U × (130 + |e × ln b|)), U = 10^-32.
- **A rational exponent** asks the same of its base now. It asked only that |e| × rel was below 1/2, so a small e let a base through that
  may be 0 (line 9).
- **0^e** goes by the sign of e, not only for a rational e.
- **Depth.** A constant power counts as two of the 44 levels of nesting, as it takes the stack of two. Where the levels run out,
  the sign isn't known and the text stays; the line isn't refused.

## 3. Checked

- The bound: `ABS(X)=b^e-c` answers by the sign of the right side. c was set 10^-20 to 10^-35 of the power away, in 12,000 lines with 17 exponents
  and 18 bases: 4,548 signs, none wrong. Without the base's error 70 and 66 of 6,000 are wrong, without the exponent's 230 of 6,000.
- What starts to answer: 2,816 lines, 32 constants in 52 shapes of seven operations. 1,142 moved, each judged by substitution in
  60 or more digits or by hand; none is false.
- Sums that are 0 by a law of powers (six), each under ABS, in two equations and as a base: no sign.
- The ends of the number range (2^-20431, 2^-20483 and past them): no sign, also for the difference of two.
- The golden corpus: 3 lines, all of kind 8 (tests/golden/moved/cas-075.txt). Older example rows: 6.
- 203 example rows (work/075-examples.txt), 10 new mutants.
- Stack, by adding up the S3's frames along the calls made on the host: 56,084 nested lines. The deepest is 12,336 B before and after. Counting a power as
  one level gave 13,136 B, which is why it counts as two.
- Time, as instructions on the host: of 6,009 lines (the bench, the examples and the moved ones) none gains more than 1.6 million; the slowest has
  79 million, and did before. Twelve constant powers inside one another, each under ABS, take 83 million in solve.
- No frame grows, on the S3 or on the host.

## 4. Left as it is

- X^(-π) at 0 from above is `UNDECIDED`, as X^(-1÷3) is.
- SQRT((2^π)^2) isn't folded to 2^π, so solve X^2+2^π×X=0 prints its root 0 as `SQRT(2^(2×π))÷2-2^π÷2`.
- One older row lost its answer, rightly: X's coefficient in (10^LOG(A)-A)×X=1 is 0 for every A above 0. solve reads it at fixed values of A,
  which it couldn't before, and refuses it as the other coefficients that are 0 (CAS 040). It was `SOLVED` under a condition that never holds.
