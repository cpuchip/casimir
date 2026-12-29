Casimir 1.38.0: a power of 0 with X in the exponent, and ABS near a point, are read as what they are there (CAS 076). `casim limit '(1-COS(ABS(X)))÷X^2' X 0 '' RAD` was `UNDECIDED` and is `1÷2`. It also mends eleven kinds of wrong answers in limit and taylor, seven of them as old as 1.0.0. Every other command answers as in 1.37.0.

**Give Casimir's task 20 KB of stack on the ESP32-S3.** Up to 1.37.0 the documents said 12 KB, which was too little from the first release on (see The stack).

## What was wrong, and since when

One line a kind, at 16,384 B:

| Kind | Example | 1.37.0 | 1.38.0 | Wrong since |
|---|---|---|---|---|
| a divisor that is 0^X, taken for a hole at single points | `limit '0^X÷0^X' X 1 ''` | `1` | `UNDEFINED` | 1.0.0 |
| a number below 0 to a power of 0 | `limit '(-2)^(0^X)' X 1 ''` | `UNDEFINED` | `1` | 1.36.0 |
| a series for a value at the point alone | `taylor '(-X^2)^(5÷2)' X 0 2` | `0` | `UNDEFINED` | 1.0.0 |
| the same, under ABS | `taylor '2+SQRT(-ABS(X))^3' X 0 1` | `2` | `UNDEFINED` | 1.0.0 |
| the same, by a divisor that is 0 | `taylor '0^(X^2)÷0^(X^2)' X 0 1` | `1` | `UNDEFINED` | 1.0.0 |
| a series without the condition on its letter | `taylor '(K×X^2)^(5÷2)' X 0 1` | `0` | `0; K>0` | 1.0.0 |
| a value said not to exist | `taylor '2+0^X' X 0 0` | `UNDEFINED` | `3` | 1.36.0 |
| X-ABS(X) not seen to be 0 | `limit '0÷(X-ABS(X))' X 1 ''` | `0` | `UNDEFINED` | 1.0.0 |
| the same, on the way to -∞ | `limit '(X+1)^(X+ABS(X)-1)' X -∞ ''` | `UNDEFINED` | `0` | 1.36.0 |
| a condition that says nothing | `limit '(K×ABS(X))^(5÷2)' X 0 +` | `0; K×SGN(0)>0` | `0; K>0` | 1.0.0, without any condition until 1.4.0 |
| an exponent that is a whole number far out | `limit '(-2)^(SQRT((X-3)^2)-X)' X ∞ ''` | `UNDEFINED` | `UNDECIDED` | 1.36.0 |

The right answer in the last row is -1÷8: SQRT((X-3)^2)-X is -3 from X=3 on. Casimir refuses the line, as it did up to 1.35.0. The series `(-X^2)^π`, of the third kind, was wrong in 1.37.0 only.

Casimir takes 0^0 as 1. So 0^u is 0 where u is above 0, 1 where u is 0, and has no value where u is below 0.

## Weaker than 1.37.0

- A power of 0 whose exponent isn't shown to be other than 0 makes the whole limit `UNDECIDED`, also where it was right before: `0^X×0^ABS(X×(X+1)-X^2-X)` at 1 was `0`.
- A number below 0 to an exponent with a root or an ABS is often `UNDECIDED` at ∞ now, also where the exponent does change and `UNDEFINED` was right: `(-2)^SIN(SQRT(X))`.
- `SQRT(K×X-ABS(X))` at 0 was `UNDEFINED` and is `0; K<-1; K>1`, two conditions that never hold together.
- Lines with two or three ABS inside one another: a second reader's 9,000 limits had about 5,180 answers with a value in 1.37.0, of which 55 are refused now, and about 1,810 `UNDEFINED`, of which 321 are `UNDECIDED`. 886 refusals became answers. `ABS(ABS(ABS(1÷X)^4)^4)+1` at 0+ was `∞` and is `UNDECIDED`: it reads as ABS(1÷X^16) now, and a pole above the twelfth power under ABS is refused, as before.
- In nests of nine ABS or more a limit may also run out of the 16,384 B and be refused. Of 11,340 such nests, 4 to 24 deep, ten lost the answer they had in 1.37.0, from 11 deep on, and 2,063 have one that hadn't.
- **Slower:** an ABS around a line that takes long, as its inside is read on its own first. `ABS((1+1÷X^EXP(X))^X)` at 0+ takes three times as long as in 1.37.0 to say `NO_ROOM`: on an ESP32-S3 the line without the ABS takes 9 s. And nests of ABS: `1÷(ABS(…X…))` at 0 takes 43 million instructions for 40 of them, about a quarter of a second on the calculator by estimate, and took 5.6 million; for 8 it takes 0.8 million and took 0.4. None of the 5,218 example and bench lines gained more than 0.4 million instructions, about 2 ms.

## What it answers now

| Line | 1.37.0 | 1.38.0 |
|---|---|---|
| `limit 'SQRT(0^X)' X 1 ''` | `UNDECIDED` | `0` |
| `limit 'LN(0^X)' X 1 ''` | `UNDECIDED` | `UNDEFINED` |
| `limit 'X+0^(K×X)' X 1 ''` | `UNDECIDED` | `1; K>0` |
| `limit '(1-COS(ABS(X)))÷X^2' X 0 ''` | `UNDECIDED` | `1÷2` |
| `limit '1÷(X-ABS(X))' X 1 ''` | `UNDECIDED` | `UNDEFINED` |
| `limit 'ABS(X)-X' X ∞ ''` | `UNDECIDED` | `0` |
| `taylor 'SQRT(-X^4)' X 0 1` | `UNDECIDED` | `UNDEFINED` |

## The stack

The documents up to 1.37.0 promised that a task of 12 KB is enough on the ESP32-S3, as the depth guard bounds the stack. It doesn't bound all of it: integrate's walk through nested brackets and a step of limit's aren't counted. Read on a board at a 16,384-byte arena, interrupts masked:

| Line | 1.33.0 | 1.38.0 |
|---|---|---|
| `derive X^X^…^X`, 44 X, the deepest known before | 11,360 | 11,344 |
| `limit (1+1÷X^EXP(X))^X` at 0+ | 15,104 | 14,480 |
| `integrate X+(X+(…(X^3+X+1)…))`, 43 brackets | 17,360 | 15,936 |
| `defint` of the same line from 0 to 1 | 17,440 | 16,016 |
| the deepest of integrate that a search found | 11,308 | 16,512 |

Add 400 bytes for interrupts. Every one of these lines ends in `NO_ROOM`, and with too small a stack it would overflow it first. The other releases were estimated from their frame sizes: all are over 12 KB, from 0.9.0 on. A search over all commands, at 16,384 and at 65,536 bytes of arena, found no line with a higher estimate than the last one here. The estimate has been up to 624 bytes too low. 17,440, 624 and 400 make 18,464, and a task of 20 KB (20,480) leaves 2,016 over. That is a measured size with room to spare and not a proven bound. Counting the two walks is planned.

The STU-32 calculator gives Casimir a task of 32 KB and stores at most 19 nested brackets, so it was never short.

## How it was checked

- **Against the text's own values beside the point**, worked out in 60 digits, on more than 60,000 random lines, many of them with a 0 in the exponent that shows only once it is worked out. On an earlier version, d4d53b4, 6,000 limits with such hidden zeros and 6,000 limits and series without: 212 answers that were false in 1.37.0 are right or refused, none became false, and 28 right ones are refused now. On the last version 6,000 more, half of each: 137, none and 14. The two differ on 4 of 102,340 lines compared, all nests of ABS: two refusals became answers and two answers became refusals. On versions before those 39,000 lines: one right answer became a refusal in 24,000 lines without hidden zeros, 84 in 15,000 with them.
- **Series with letters**, each condition tried with 24 pairs of values: of 2,755 on d4d53b4 968 have the condition they lacked, and 12 still lack one (see Known wrong). No condition is too strong.
- **10,000 limits at ∞ and -∞** of a number below 0 to an exponent in pieces, such as SQRT((X-3)^2)-X. In 1,544 the exponent is a whole number far out: 1.37.0 called 1,543 of them `UNDEFINED`, this version none. 379 have their value and the others are refused. Of the 7,345 whose exponent does change, 2,770 are still `UNDEFINED` and nearly all others `UNDECIDED`.
- **A second reader** who hadn't written the code read each version and found wrong answers in the first three; they are mended and have rows. In later ones it found a recursion that the depth guard didn't count, a loop now, and one number that stood for two things.
- **What nests cost.** An earlier version of the change would have taken about 20 s on the calculator for `1÷(ABS(…X…))` with 40 ABS, and no example shows that. Another took 44 s on a board to refuse a line with four ABS around `(1+1÷X^EXP(X))^X`. scripts/nest-cost.py measures such nests in `make test` now.
- **Rows.** 160 new ones in work/076-examples.txt. Six older rows moved, four from `UNDECIDED` to an answer, `ABS(X)-X` at ∞ likewise, and `taylor '0^(X^2)' X 0 0` from `UNDEFINED` to `1`.
- **Measured:** S3 code 378,931 B, 1.37.0 had 373,610 B, and the component 503,112 B, 1.37.0 had 498,328 B. No released function's frame is larger, on the S3 or on the host. The bench's four stack lines of 1.37.0, at both arenas, and seven new ones were run on a board with a version just before the last, all with the host's answers. The whole bench was not.
- `make test`: 21 programs with 123,938 checks, as at 1.37.0.
- The golden corpus, 10,822 calls compared byte for byte: none moved.
- Mutants: 50 new ones, 49 caught by the rows or the corpus and one by scripts/nest-cost.py. The full run was made before the last changes to the code, how a nest of ABS is read, and caught 1,305 of 1,327. Nineteen of the 22 it left were left on 1.37.0's code too, and the other three change no answer that was tried (work/v1.38.0-mutants.txt).

## Known wrong in 1.38.0

- **limit** takes a divisor that is 0 only once it is worked out for a number: `0÷(SIN(X)^2+COS(X)^2-1)` and `0÷(X-SQRT(X^2))` at 1 are `0` and have no value (since 1.0.0). `0÷(K×X-ABS(K×X))` at 1 is `0; K≠0` and has no value for K>0.
- **limit and taylor** can give conditions that never hold together: `SQRT(K×X^2)+SQRT(-K×X^2)` at 0 is `0; K<0; K>0` (since 1.4.0), and `(-ABS(K)×ABS(X))^(1÷3)` at 0 is `0; -ABS(K)>0`.
- **taylor** leaves out a condition on two letters: `(K×X)^(5÷2)+(A×X)^(5÷2)` at 0 to order 1 is `0`, and it has values on a side only where K and A have the same sign. `(A×ABS(K×X))^(5÷2)` is `0` too and needs A>0 (both since 1.0.0).
- **taylor** says `UNDEFINED` for `0^((1-X)-ABS(X-1))` at 0 to order 1, which is 1, and for `0^(X^2)×X^2`, which is 0 (since 1.36.0).
- **simplify** gives `0^X÷0^X` as `1` (since 1.0.0).
- **simplify** gives a power of a number below 0 back as it stands, also where it can be shown to have no value: `(-5)^SQRT(2)` and `ABS((-5)^SQRT(2))` (since 1.0.0).
- **solve** doesn't say where a power without X has a value when its exponent holds a letter: `X+A^B=A^B+1` and `X+(-1)^A=(-1)^A+1` are `SOLVED: X=1`, without a word on where A^B and (-1)^A have a value (since 1.6.0). **sum and defint** don't either, when the power cancels out: `(-1)^A-(-1)^A+K` from 1 to 10 sums to `55` (since 1.0.0), and the integral of `(-1)^A-(-1)^A+X` from 0 to 1 is `1÷2` (since 0.9.0).
- **solve** keeps a power of 0 whose exponent is below 0 when it can't show that: `X+0^(-(1-π)^(LN(4)÷LN(2)))=2` is `SOLVED: X=-0^(-(-π+1)^(LN(4)÷LN(2)))+2`. The exponent is -(1-π)^2, so the power has no value, and neither has the line (since 1.6.0).
- **limit and taylor** say nothing about a letter in an exponent without X: `(X+K)^K` at -1 is `(K-1)^K`, which has a real value only for K>1 or a whole K, and `X^K×X^(-K)` at 0 is `1`, though below 0 it has a real value only for some K. The answers don't say so. The series of `(-1)^A-(-1)^A+X` at 0 is `X`, though (-1)^A has no real value at A=1÷2 (since 1.0.0).
- **taylor** of order 0 takes 0^0 as 1. So `(SIN(X)^2+COS(X)^2-1)^X` at 0 is `1`, though its base is 0 for every X and it has no value below 0; order 1 is `UNDEFINED` (since 1.0.0).
