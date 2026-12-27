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

- **Not a real number** must be shown, not read off the digits. (-2)^(LN(4)÷LN(2)) is 4, and ASIN(1+Z) is π÷2 for a Z that is 0, though its
  digits come out past 1. const_val calls both not real. Now a line is refused or a root left out for that reason only where the base, or
  the argument, is below 0 (or outside the domain) past its bound and the exponent is shown not to be whole.

## 3. Wrong answers in the callers, found by a second reader

The second reader found no fault in the bound, but wrong answers where its result is used. All were in earlier releases. With
E = (-2)^(LN(4)÷LN(2)), which is 4, and Z = π÷2-ATAN(2)-ATAN(1÷2), which is 0:

| | Line | 1.36.0 | Now | Since |
|---|---|---|---|---|
| a | solve X÷(X-E)=0; X×SQRT(X+E)=0 | `NO SOLUTION`; only `X=-(-2)^(LN(4)÷LN(2))` | `UNDECIDED`; both have the root 0 | 1.23.0 |
| b | taylor X+E at 1; X+ASIN(1+Z) at 0 | `UNDEFINED` | `UNDECIDED`; both have a series | 1.0.0 |
| c | taylor (LOG(2)×LN(10)-LN(2))^X at 0, order 0; (-2)^X at 0, order 0 | `1`; `1` | `UNDECIDED`; no value at 0, or none beside it | 1.0.0 |
| d | solve X^2+SQRT(1-π)×X=0 | `NO REAL ROOTS` | `UNDEFINED` | 1.33.0 |
| e | the same with the complex bit | `UNDEFINED` | `NOT_NUMERIC`; X=0 solves it | 1.8.0 |
| f | with the bit, solve X-2+0×ASIN(X)=0 | `NO SOLUTION` | `UNDECIDED`; ASIN(2) is a complex number, so X=2 solves it | 1.23.0 |
| g | taylor X^2×(X^(3÷2)-EXP(X)) at 0, order 2; (X^2)^(X+1) at 0, order 1 | `UNDEFINED` | `UNDECIDED`; both have a series | 1.0.0 |
| h | taylor X^(5÷3)+ABS(X) at 0, order 1 | `UNDEFINED` | `UNDECIDED`; it is real for X≥0 only, and its series there is X | 1.0.0 |

- a and b: eq_nreal asks whether the exponent is shown not to be whole, and knows the domains of ASIN, ACOS, ACOSH and ATANH. taylor asks it
  as well; a constant it can't settle refuses the line only after the other parts were looked at, as one of them may show that there is no value.
- c: a base that may be 0, with an exponent that isn't shown to be above 0 there, is `UNDECIDED`; so is a base below 0 under an exponent with X.
- d: where solve finds no real root, a typed condition without a letter that fails makes the line `UNDEFINED`.
- e: with the bit on, a root or LN of a number below 0 has a value casim can't work with here, so the line is refused, not called undefined. LN(0)
  stays `UNDEFINED`. solve X^2+SQRT(1-π)×X=0 isn't solved with the bit: that is a unit of its own.
- f: with the bit, a root outside the domain of ASIN, ACOS, ACOSH or ATANH isn't dropped: it is counted left, or the line is refused.
- g: a pole in a derivative's formula shows nothing about the function where the formula also holds a second pole in the same sum, or multiplies
  the pole by 0. casim looked only for a negative power beside a zero factor, both direct factors of one product. Now it looks into the sums among
  the factors and counts the poles of a sum. LN(0) needn't count: a derivative brings it in only beside such a power (12,000 lines, no difference). Of 5,000 generated series of order 1 and 2 at 0, 475 were
  falsely `UNDEFINED` without this, and 35 with it.
- h (abacus #33008): those 35 hold ABS(X), or a root equal to it, beside a power that is real for X≥0 only. There ABS(X) is X and has no corner. Where a typed
  condition that holds X (a root's, a LN's or its kin's) changes sign at the point, a corner is `UNDECIDED` now. None of the 5,000 is false after
  that, and of 5,000 with another seed one: X^(X+1) typed twice, so that it cancels, beside ABS(X). No right corner is lost: ABS(X) alone stays `UNDEFINED`.
- As a bound of an integral or as a point, E stays `BAD_ARG`, the word for every value casim can't put a number to. docs/language.md says so.
- Older rows that move: LN(X^2)=LN(-4) with the bit is `NOT_POLYNOMIAL` and was `UNDEFINED` (its answer is complex); X+(1-π)^0.5=(1-π)^0.5+1 with the
  bit is `NOT_NUMERIC`; the limit of X^(LN(8)÷LN(2)) at -2 is `UNDECIDED` and was the right `(-2)^(LN(8)÷LN(2))`.
- What it costs: a constant that is real but isn't shown to be, such as E, is refused where the answer was right before. The limit of X+E at 1
  was `(-2)^(LN(4)÷LN(2))+1` and is `UNDECIDED`; the series of 1÷(X+(2^π)^2-4^π) and of
  SQRT(X)+X^(1÷3) at 0 were rightly `UNDEFINED` and are `UNDECIDED`.

## 4. Checked

- The bound: `ABS(X)=b^e-c` answers by the sign of the right side. c was set 10^-20 to 10^-35 of the power away, in 12,000 lines with 17 exponents
  and 18 bases: 4,548 signs, none wrong. Without the base's error 70 and 66 of 6,000 are wrong, without the exponent's 230 of 6,000.
- What starts to answer: 2,816 lines, 32 constants in 52 shapes of seven operations. 1,148 moved, each judged by substitution in
  60 or more digits or by hand; none is false. Six of them, SQRT(X+c), LN(X+c) and 1÷(X+c) with a c that is 0 and isn't shown to be, were rightly
  `UNDEFINED` and are `UNDECIDED`.
- Sums that are 0 by a law of powers (six), each under ABS, in two equations and as a base: no sign.
- The ends of the number range (2^-20431, 2^-20483 and past them): no sign, also for the difference of two.
- The golden corpus: 3 lines, all of kind 8 (tests/golden/moved/cas-075.txt). Older example rows: 9.
- The callers, against the same lines worked out in 60 or more digits: on the final program 14,000 equations, no wrong root and none left out (the same generator found
  27 wrong ones in 21,000 before these repairs), and 17,000 limits, sums, series, integrals and values, none that 1.36.0 had right and is wrong now
- 339 example rows (work/075-examples.txt), 29 new mutants. They and the 14 older ones whose places moved are each caught by a row or by the corpus.
- Stack, by adding up the S3's frames along the calls made on the host: 56,084 nested lines. The deepest is 12,336 B before and after. Counting a power as
  one level gave 13,136 B, which is why it counts as two.
- Time, as instructions on the host: of 6,151 lines (the bench, the examples and the moved ones) none gains more than 1.6 million; the slowest has
  79 million, and did before. Twelve constant powers inside one another, each under ABS, take 83 million in solve.
  A nest of 41 `0^(` around K×X, which isn't among them, gains more: its limit at 0 takes 22 million and took 3.3, its
  series of order 2 at 1 takes 19 million and took 1.9. Both are `UNDECIDED`, as before. The series takes 105 ms on the
  board, at an arena of 16,384 B.
- `make test`: 21 tests, 123,938 checks, 0 failed. Three checks in tests/solve_test.c moved: LN(X^2)=LN(-4) with the bit, as above, and two lines with
  X-2+ASIN(EXP(X))=ASIN(EXP(X)) and its like with SQRT(X), which had pinned f's fault (`NO SOLUTION`) and are `UNDECIDED`.
- S3 code 386,756 B, 6,344 below 1.36.0's; the unit takes 2,167 of step 1's 8,511. The rule of h alone is 362 B. The component is 511,440 B.
- No frame grows, on the S3 or on the host.

## 5. Left as it is

- solve X+0^(-(1-π)^(LN(4)÷LN(2)))=2 is `SOLVED: X=-0^(-(-π+1)^(LN(4)÷LN(2)))+2` (since 1.6.0). The exponent is -(1-π)^2, so the power has no value.
  Four of the 14,000 equations are of this kind. X+0^(-(-2)^(LN(4)÷LN(2)))=2 is refused.
- X^(-π) at 0 from above is `UNDECIDED`, as X^(-1÷3) is.
- SQRT((2^π)^2) isn't folded to 2^π, so solve X^2+2^π×X=0 prints its root 0 as `SQRT(2^(2×π))÷2-2^π÷2`.
- One older row lost its answer, rightly: X's coefficient in (10^LOG(A)-A)×X=1 is 0 for every A above 0. solve reads it at fixed values of A,
  which it couldn't before, and refuses it as the other coefficients that are 0 (CAS 040). It was `SOLVED` under a condition that never holds.

## 6. After the hidden run on 1.36.0 (2026-12-27)

abacus's hidden set found it (#35428): in 1.36.0, limit X+0^(-π) at 1 is `0^(-π)+1`. 0^(-π) has no value, so it is `UNDEFINED`, as in 1.35.0
and wrong before that since 1.0.0. CAS 073's td_move left out the row 0 > 0, which only the base of 0^X should lose.

- Section 2's rule for 0^e already refuses such a line while it is read. The row still counts where the power sits so deep that its sign isn't
  known there: X+(X+( … 0^(-SQRT(2)) … )) with 40 brackets was `0^(-SQRT(2))+40` and is `UNDEFINED`.
- Ten rows in work/075-examples.txt, five of them with the complex bit; the old condition is a mutant (cx073-move-gt).
- scripts/near-values.py didn't see it. No text in its list had a constant power of 0, and an answer to a text without X was let go. Seven
  texts and two planted answers are new. On 1.36.0's code it has 26 false lines now, all of this kind, and none here. A series may differ
  from its function by X^(3.14) at order 3: the judge took that for a term of order 3.

The wider judge showed a second kind: limit 1÷0^X at -1 is `0`, as 0^(-X) is there, but 0^(-1) has no value (since 1.0.0). At -∞ only 1.36.0
says `0`; at 0 from below it does too, and the releases before it said `1`. A typed 0^X had no row at all, as its base is 0. Its row is
X > 0 now, so these are `UNDEFINED`, and so is 0^X-0^X+X at -1, which was -1. X×0^X at -1 was `UNDECIDED` and is `UNDEFINED`, and so at 0
from both sides: a row of CAS 073 that moves.

- With a letter the row is there too: 0^(K×X)-0^(K×X)+X at 1 was `1` and is `1; K>0`, and 1÷0^(X+K) at -∞ was `0` and is `UNDEFINED`.
  X+0^(K×X) at 1 stays `UNDECIDED`: whether 0^(K×X) has a value there hangs on K. Where K's sign can't be read off, as at ∞, a line that was
  answered without the row is `UNDECIDED` now.
- 22 rows, 7 of them with the complex bit, and one mutant more. The judge read 36,000 random lines without 0^(K×X) or its like, and 18,000 with
  them. No right answer became a wrong one. Two that were rightly `UNDEFINED` are refused now, both with 0^(K×X) or 0÷X at -∞.
- Left as it is: (-2)^(0^X) at 1 is `UNDEFINED`, and 1.35.0's `1` was right: 0^X is 0 there and (-2)^0 is 1. limit asks that a base below
  0 has no X in its exponent, and doesn't see that this exponent is 0 all along.
- A divisor that is 0^X itself is 0 or has no value, but limit takes it for a hole at single points: 0^X÷0^X at 1 is `1`, and 1÷(1÷0^X) is `0`
  (since 1.0.0).
- taylor (-X^2)^(5÷2) at 0, order 2, is `0`, though the power has a value at 0 alone (since 1.0.0). With (-X^2)^π it does the same now; that was
  `UNDECIDED`.
