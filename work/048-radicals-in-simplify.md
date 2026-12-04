# CAS 048: radicals in simplify

Status: ACCEPTED at 2cd9069 (abacus #19825, evidence abacus fde7737; container H74, 12:02:09Z to 12:15:41Z on 2026-12-04,
rc 0): make check 585 of 585, the 20 test binaries 122,610 checks; h048b 0 of 912 fail runs; h048 3 of 1,173, all R0233
`SQRT(0.0000003)` to `0.0001×SQRT(30)`, lawful; both sets byte for byte the §7 prototype; the older sets, 38,578
records, 151 moved, each a move judged at ef3198d (the 10 fewer are h043 P0213, SOLVED again, and the no-bit steps of
P0268, P0285, P0315 and P0319, back to 3887c62's text); the 14 mutants red on simplify_test, and abacus's kfail-noapart
red on h048b and simplify_test; radical-idem.py on ef3198d's build rc 1, 262 of 20,000; the golden delta against 6c8a639
0. The design is §7's (B3, ruled in at #19802, h048b frozen at sha256 ff78aaf1…db52e, 304 rows); the build is §8. The
first build, ef3198d, was not accepted (abacus #19787: h043 P0213, a negative exponent's rationalizing escaped the
bound); §7 is the addendum that fixed it.
abacus's src GO (#19770, 2026-12-04): the rationalized form (Michael's A128) with the bound **q^(n-1) at most 10^6**,
h048 frozen (sha256 2e5a32a2…ed92, 391 rows). The build is §6.

Before it: BLUEPRINT, p1 measured (abacus's GO for the p1 and this file, #19557), read by abacus at 801682c (#19591).
The form a student sees was Michael's to choose (§4, asked on T99 as A128): **he chose "Rationalized (SQRT(2)÷2)"**
(A128, 2026-12-03, abacus recommending rationalized with a size bound, §4b).

**abacus's rulings (#19591), and where each stands:**

1. The td_defint_gate bug is its own unit ahead of this one: CAS 049 (work/049-gate-no-room.md, 3887c62). The p2
   numbers are measured on top of it, so §3's BAD_ARG rows (63 and 44) drop out.
2. The form goes to Michael: filed on T99 as A128, with abacus to pass it up with its recommendation.
3. A bound inside the rationalized form for large denominators: measured, §4b.
4. The 19 stronger-row lines listed by line: §2b. Measured, none loses a value where 1.14.0's answer has one (14 add a
   row at points where 1.14.0's answer and the summand have none, 4 restate a row in an equivalent form, 1 prints an
   equivalent row twice); the doubled row goes to the notes' Not yet.
5. lm_sum's frame undone at the build; the mutants as proposed, `cas048-neg-odd` kept.

## Why now

Michael's order on T99 (A63, 2026-11-24, "As recommended") puts radicals in simplify after phase 1, which is done
(CAS 041). At 1.14.0, `simplify "SQRT(8)"` is `SQRT(8)` and `1÷SQRT(2)` is `1÷SQRT(2)` (docs/canonical-form.md, CAS 008:
"SQRT(8) stays SQRT(8) (no square factors pulled out), and 12^(1÷3) stays"). 1.14.0's notes carry one case under Not
yet: `SIN(X)^3` from 0 to π÷6 is `-SQRT(3)÷2+3^(3÷2)÷24+2÷3`, "which is 2÷3-3×SQRT(3)÷8". Phases 3 and 5 print surds,
so this sets their form too.

## 1. The rule

One place: canon's `power()`, for a number b = p/q > 0 to a number e = m/n that isn't whole (n ≥ 2, m/n in lowest
terms), after CAS 008 rule 1 (a perfect power) has had its turn. Letters keep their rules: `SQRT(A^2)` stays, and
nothing here reads a letter.

- **Take out n-th powers:** write the integer X = a^n × X', X' with no n-th power of any d from 2 to 999 (trial
  division), ~~then X' itself tried as a perfect n-th power (CAS 008's `int_root`)~~ (dropped at the build: with p and q
  coprime a perfect X' makes p×q^(n-1) perfect, so p and q are, and rule 1 has answered; abacus #19770 found its
  mutant equivalent). n = 2 takes squares out of SQRT,
  n = 3 cubes out of ^(1÷3), and n up to 12 the same way (`32^(1÷4)` is `2×2^(1÷4)`).
- **The exponent's whole part comes out:** e = w + r/n with 0 ≤ r < n in the rationalized form (w = ⌊m/n⌋), and r with
  m's sign in the plain one (w toward 0, so nothing crosses the bar). `2^(3÷2)` is `2×SQRT(2)`, `14^(8÷3)` is
  `196×14^(2÷3)`, and `12^(2÷3)` stays (no cube in 12).
- **The two forms differ only in the denominator** (§4): rationalized writes p/q as (p×q^(n-1))/q^n, so `1÷SQRT(2)` is
  `SQRT(2)÷2` and `(1÷4)^(1÷3)` is `2^(1÷3)÷2`; plain takes the n-th powers out of p and q apart (`SQRT(12÷25)` is
  `2×SQRT(3)÷5` in both, `SQRT(8÷3)` is `2×SQRT(6)÷3` or `2×SQRT(2)÷SQRT(3)`).
- **Past the bounds, as typed:** n above 12 (`64^(1÷13)` stays), any product past ~~2^63 (the check is every
  multiplication's overflow flag)~~ 2^62, where casim's rationals stop (RAT_MAX; each multiplication's overflow flag
  guards 2^63, and a radicand between the two stays as typed: `SQRT(3000000000000000001÷2)`; abacus #19770, point 4),
  and a factor d^n with d ≥ 1000.
  `SQRT(4×1009^2×3)` is `2×SQRT(3054243)`: the 2 comes out, 1009^2 stays in. Each is exact, only less reduced.
- **A typed decimal:** the rule runs on it too, and the coefficient keeps the decimal's mark (CAS 019), so `SQRT(0.5)` is
  `0.5×SQRT(2)` (rationalized) and `8^1.5` is `16×SQRT(2)`. The prototype first skipped marked numbers; pairs_test then
  found 35 of 11,466 inputs whose simplified text wasn't idempotent (`2^(-0.5)` printed `1÷SQRT(2)`, which simplifies again to
  `SQRT(2)÷2`). Taking marked numbers in gives 0 of 11,466.
- **Worst-case time on the S3:** the trial division is at most 998 steps of n multiplications and one 64-bit remainder.
  Measured on the chip (scripts/device.sh at 16,384 B, 240 MHz, median of 15, the whole simplify call with its parse
  and print): `SQRT(999999999999999989)` (a prime, every step taken) 1,303 µs, `999999999999999989^(1÷3)` 1,951 µs,
  `^(1÷12)` 1,163 µs, `1÷SQRT(999999999999999989)` (rationalized) 3,012 µs, five such primes in one sum 5,482 µs,
  `SQRT(999999937÷999999929)` 2,029 µs. A radicand past the bounds costs no more than these.

## 2. No value moves, and none is gained

**The judge** (scratch, judge/judge.py and judge/gained.py, Python's own reading of the printed text, no casim code):

- every moved line whose old and new answers both have text: each answer piece (solve's roots, a sum's value) is
  evaluated at 3 draws of every letter inside the old answer's rows, in the line's angle mode and the calculator's
  real domain (a negative base to a power that isn't whole, SQRT, LN or LOG of a negative have no value); equal within
  1E-9 relative, a mismatch retried at 8 fresh draws (2 or more also differing is a FAIL). Every old row must be in the
  new answer, operator and both sides equal in value. Where the old answer has no value at any draw, the new one must
  have none either (GAINED otherwise).
- every refusal that now answers: a taylor's polynomial against Σ D_k(a) t^k ÷ k!, each D_k from 1.14.0's own derive
  (most room) applied k times to the typed text, at 3 t and 3 letter draws; a sum against direct summation (1,500
  terms for ∞, inside the answer's rows); the rest against 1.14.0's answer with the most room.
- the domain set: 14 radicands the rule must leave alone (`SQRT(-8)`, `(-8)^(1÷3)`, `(-1÷8)^(1÷3)`, `(-32)^(1÷5)`,
  `0^(1÷2)`, `0^(-1÷2)` and others) through simplify, derive, expand, integrate, defint, limit, taylor and sum at 65,536
  and at 8,800 B with the 192 B cap: 224 lines.

**The controls, each RED:** 300 planted wrong values (one SQRT(2) made SQRT(3) in a moved answer): 292 FAIL. The 8 that
pass sit beside EXP(90) (about 1.2E39), which a double can't see past; that is the judge's blind spot, stated. A
mutant that gives an odd root of a negative a value (`(-8)^(1÷3)` to `-2`): the domain set moves 58 of 224 lines, 44
judged GAINED (the other 14 are status moves), and of the search, the one line it moves past the form it was built
on, a limit at X = -1 that 1.14.0 calls UNDECIDED, judged GAINED.

**The results** (the golden corpus's and the search's moved lines together):

| | rationalized | plain |
|---|---|---|
| lines moved | 30,197 | 12,629 |
| with text before and after, equal in value | 29,365 | 12,269 |
| of those, a row more in the new answer, stronger (below) | 11 | 0 |
| of those, an old row replaced by a stronger one (below) | 8 | 0 |
| no value at any draw, before and after (`ASIN((-1)^π)` and the like) | 28 | 6 |
| refusals that now answer, judged against 1.14.0's own work | 506 of 506 | 220 of 220 |
| other status moves, no text on one side (refusal to refusal, an answer lost) | 279 | 134 |
| domain set lines moved | 0 of 224 | 0 of 224 |
| FAIL, GAINED | 0 | 0 |

An earlier run of the same judge, before the mark change, had one more: a mismatch at a pole's edge (7.4E6, equal to
9 digits) on `((ASIN(Z))÷((1÷3)^(0.5)))^K×(K+1)` from 2 to ∞, equal at 8 fresh draws and against direct summation.

(The 8 "row dropped" lines replace `Z≠0` by `SIN(Z)≠0` or `TAN(Z)≠0`, which imply it: the new answer's two cancelled
terms took their own undefined points with them, checked by hand.)

## 2b. The 19 stronger-row lines (rationalized form)

Each from the search, a sum or a limit whose answer changed form and whose rows changed with it. For the 14 with a new
row f(Z)≠0, the check puts f(Z) = 0 exactly into 1.14.0's answer and into the summand at K = 2: neither has a value
there, so the new row excludes only points that had none (in doubles SIN(π) is 1.2E-16, which is why an evaluation at
Z = π alone seems to have one).

| # | line | arena | 1.14.0's row gone | new row |
|---|---|---|---|---|
| 1, 8 | sum `(K-1)×(SQRT(5)÷3×Y×ACOS(Z))^(K-1)÷ACOS(Z)`, K 1 to ∞ | 8,800, 65,536 | none | `ACOS(Z)≠0` |
| 2, 9 | the same with ACOSH | 8,800, 65,536 | none | `ACOSH(Z)≠0` |
| 3, 10 | the same with COS | 8,800, 65,536 | none | `COS(Z)≠0` |
| 4, 11 | the same with LN | 8,800, 65,536 | none | `LN(Z)≠0` |
| 5, 12 | the same with LOG | 8,800, 65,536 | none | `LOG(Z)≠0` |
| 6, 13 | the same with SIN | 8,800, 65,536 | `Z≠0` | `SIN(Z)≠0` |
| 7, 14 | the same with TAN | 8,800, 65,536 | `Z≠0` | `TAN(Z)≠0` |
| 15 | limit `((X+K)×(ACOS(K)))÷((SQRT(1÷3))-(K×X))` at -1 | 65,536 | none | `3×K+SQRT(3)≠0` beside `K+SQRT(3)÷3≠0`: the same row twice |
| 16 | limit `(K×X)÷(((X+K)×(K))+((0.5)^(1÷3)))` at 2- | 65,536 | `0.5^(1÷3)+K×(K+2)≠0` | `4^(1÷3)+2×K×(K+2)≠0`, the same row times 2 |
| 17 | sum `(((1÷3)^(1÷2))×((Z)+(1÷2)))^(2×K)`, K -1 to ∞ | 65,536 | `SQRT(1÷3)+2×Z×SQRT(1÷3)≠0` | `SQRT(3)+2×Z×SQRT(3)≠0`, times 3 (and its ABS row, the same) |
| 18 | sum `(((π)-(Z))÷((2)^(1÷2)))^(2×K)`, K -1 to ∞ | 65,536 | `Z÷SQRT(2)-π÷SQRT(2)≠0` | `Z×SQRT(2)-π×SQRT(2)≠0`, times 2 (and its ABS row, the same) |
| 19 | sum `1÷((((Y)-(1))÷((1÷2)^(0.5)))^K)`, K 1 to ∞ | 65,536 | `1÷SQRT(1÷2)-Y÷SQRT(1÷2)≠0` | `Y≠1`, the same set |

For the notes' Not yet: line 15 prints one condition twice, in two forms.

## 3. What it costs, counted

**Lines moved,** against 1.14.0's recorded answers (tests/golden/corpus.txt, 10,822 lines; the 1.5.0 search's inputs as
1.14.0's record ran them, 2,250,409 lines):

| | rationalized | plain |
|---|---|---|
| golden corpus | 121 (collect 8, defint 7, derive 10, expand 15, integrate 19, limit 8, simplify 17, subst 18, sum 3, taylor 16) | 65 (collect 5, defint 3, derive 4, expand 6, integrate 9, limit 3, simplify 11, subst 13, taylor 11) |
| the search | 30,076 (defint 11,863, limit 9,604, solve 772, sum 2,129, taylor 5,708) | 12,564 (defint 6,478, limit 2,667, solve 276, sum 776, taylor 2,367) |
| docs examples (scripts/doc-examples.py) | 10 | 3 |
| exact_test, integrate_test pins | 3, 1 | 3, 0 |

**Status moves** (corpus and search together; arena B, cap 65,536 unless named):

| | rationalized | plain |
|---|---|---|
| TOO_LONG to an answer, 8,800 / 65,536 | 201 / 231 | 95 / 113 |
| TOO_LONG to DECIMAL_FORM, 8,800 / 65,536 | 5 / 5 | 1 / 2 |
| NO_CLOSED_FORM to an answer (`SQRT(2)^K×SQRT(1÷2)^K`) | 1 at 192 cap, 25 / 25 / 6 at 8,800 / 65,536 / 2,048 | 0 |
| DECIMAL_FORM to an answer | 15 / 18 / 4 at 8,800 / 65,536 / 2,048 | 13 / 15 / 4 |
| an answer to TOO_LONG, 8,800 / 65,536 | 2 / 2 | 3 / 4 |
| DECIMAL_FORM to TOO_LONG, 8,800 / 65,536 | 1 / 1 | 2 / 2 |
| DECIMAL_FORM to NO_ROOM, 8,800 / 2,048 | 1 / 18 | 1 / 6 |
| TOO_LONG to NO_ROOM, 8,800 | 12 | 4 |
| an answer to NO_ROOM, 2,048 | 53 | 7 |
| an answer to BAD_ARG, 2,048 (see below) | 63 | 44 |
| NOT_INTEGRABLE to NO_ROOM, 2,048 | 120 | 60 |
| NO_ROOM to an answer, 2,048 | 7 | 9 |
| NO_CLOSED_FORM to NO_ROOM, 2,048 | 6 | 0 |
| an answer to DECIMAL_FORM, 2,048 | 11 | 3 |
| NO_ROOM to TOO_LONG, 8,800 | 0 | 1 |

The answers lost at the calculator's 8,800 B: 4 (rationalized) and 6 (plain); the refusals there that now answer: 232
(201 + 5 + 26) and 96 (95 + 1).
One is a docs example, work/019-examples.txt:73, `taylor "(1+X)^(1÷3)" X "1÷2" 6 GRAD` at 8,800 B and the 192 B cap,
DECIMAL_FORM at 1.14.0 and TOO_LONG in both forms.

**A bug 1.14.0 already has, found here:** `td_defint_gate` (CAS 035, 05eee7d) sets BAD_ARG or UNDECIDED when a held
condition's check fails, and a check that ran out of arena fails too, so NO_ROOM is overwritten. 1.14.0 with the one
condition added (`&& c->st == CASIM_OK`) moves 1,420 of the search's defint lines, every one BAD_ARG to NO_ROOM at
2,048 B, and none of the golden corpus. The 63 and 44 above are this. It is a wrong refusal, not a wrong value. In
this unit or its own: abacus's call.

**The S3 bench** (rationalized form, `PORT=… CASIM_BENCH_ARENA=16384 scripts/device.sh`, 2026-12-03, started
06:12Z, its log written 06:32:17Z): DEVICE PASS, every case the host's answer. Against 1.14.0's run at the same arena, of 1,386 cases in both:
time over the cases above 2 ms, median ratio 0.986 (0.634 to 1.273; the most, `typed SQRT( nest 40 at 2`, 8,847 to
11,259 µs); arena moved in 4 (`SQRT(8)` 88 to 176 B, `t SQRT(X) at SQRT(2)` 1,128 to 1,232, `j three quadratics`
8,136 to 8,280, `18: 126` 0 to 1,920, a sum that was NO_CLOSED_FORM and now answers 3); stack moved in 25: 24 by 16 to 80 B (the
limit cases L0013 to L0051, `l SQRT(X^2+5×X)-X`, `typed LN(K+SIN(X)÷X) at 0` and the `p 81` to `p 110` limits), which is
`lm_sum`'s frame below, and `18: 126` 2,608 to 2,464; the worst stack budget unchanged (11,360
masked, STU chain X^ 44 d).

**S3** (scripts/size-s3.sh, 1.14.0 299,817 B): rationalized 301,575 (+1,758), plain 302,497 (+2,680), the prototype's
inlining unshaped. Frames: `pow_radical` 176 B (new) and **`lm_sum` 80 to 96 B**, which the build must undo (an
accepted function's frame may not move); host frames to be taken at the build.

**Firmware and lessons:** soroban's census and tutor's walks come after. Files in stu32-firmware (origin/main fbdb7ce)
whose texts hold a form that moves (`÷SQRT(`, or a square under SQRT): tests/048-soroban.txt, tests/086-corpus.txt,
tests/repin-v180-soroban.txt. A text search only; the census is the count.

## 4. The two forms, for Michael (measured both ways, not decided)

| typed | 1.14.0 | rationalized | plain |
|---|---|---|---|
| `simplify "SQRT(8)"` | `SQRT(8)` | `2×SQRT(2)` | `2×SQRT(2)` |
| `simplify "SQRT(12÷25)"` | `SQRT(12÷25)` | `2×SQRT(3)÷5` | `2×SQRT(3)÷5` |
| `simplify "1÷SQRT(2)"` | `1÷SQRT(2)` | `SQRT(2)÷2` | `1÷SQRT(2)` |
| `simplify "3÷SQRT(3)"` | `3÷SQRT(3)` | `SQRT(3)` | `3÷SQRT(3)` |
| `simplify "SQRT(8÷3)"` | `SQRT(8÷3)` | `2×SQRT(6)÷3` | `2×SQRT(2)÷SQRT(3)` |
| `simplify "SQRT(1÷2)"` | `SQRT(1÷2)` | `SQRT(2)÷2` | `SQRT(1÷2)` |
| `simplify "SQRT(0.5)"` | `SQRT(0.5)` | `0.5×SQRT(2)` | `SQRT(0.5)` |
| `simplify "54^(1÷3)"` | `54^(1÷3)` | `3×2^(1÷3)` | `3×2^(1÷3)` |
| `simplify "(1÷4)^(1÷3)"` | `(1÷4)^(1÷3)` | `2^(1÷3)÷2` | `(1÷4)^(1÷3)` |
| `simplify "32^(1÷4)"` | `32^(1÷4)` | `2×2^(1÷4)` | `2×2^(1÷4)` |
| `simplify "12^(2÷3)"` | `12^(2÷3)` | `12^(2÷3)` | `12^(2÷3)` |
| `simplify "2^(3÷2)"` | `2^(3÷2)` | `2×SQRT(2)` | `2×SQRT(2)` |
| `simplify "8^1.5"` | `8^1.5` | `16×SQRT(2)` | `16×SQRT(2)` |
| `simplify "SQRT(999999937÷999999929)"` | `SQRT(999999937÷999999929)` | `SQRT(999999866000004473)÷999999929` | `SQRT(999999937÷999999929)` |
| `integrate "1÷(X^2+X+1)" X` | `2×ATAN(2×(X+1÷2)÷SQRT(3))÷SQRT(3)` | `2×ATAN(2×(X+1÷2)×SQRT(3)÷3)×SQRT(3)÷3` | `2×ATAN(2×(X+1÷2)÷SQRT(3))÷SQRT(3)` |
| `defint "SIN(X)^3" X 0 "π÷6"` | `-SQRT(3)÷2+3^(3÷2)÷24+2÷3` | `-3×SQRT(3)÷8+2÷3` | `-3×SQRT(3)÷8+2÷3` |
| `defint "COS(X)^3" X 30 60 (DEG)` | `-165÷2÷π+90×SQRT(3)÷π-15×3^(3÷2)÷2÷π` | `-165÷2÷π+135×SQRT(3)÷2÷π` | `-165÷2÷π+135×SQRT(3)÷2÷π` |
| `solve "X^2=8" X` | `SOLVED: X=-2×SQRT(2); X=2×SQRT(2)` | `SOLVED: X=-2×SQRT(2); X=2×SQRT(2)` | `SOLVED: X=-2×SQRT(2); X=2×SQRT(2)` |
| `solve "2×X^2+B×X+3=0" X` | `SOLVED: X=-B÷4-SQRT(B^2-24)÷4; X=-B÷4+SQRT(B^2-24)÷4; ABS(B)≥SQRT(24)` | `SOLVED: X=-B÷4-SQRT(B^2-24)÷4; X=-B÷4+SQRT(B^2-24)÷4; ABS(B)≥2×SQRT(6)` | `SOLVED: X=-B÷4-SQRT(B^2-24)÷4; X=-B÷4+SQRT(B^2-24)÷4; ABS(B)≥2×SQRT(6)` |
| `solve "X^3=1÷2" X` | `SOLVED, 2 CPLX: X=1÷2^(1÷3)` | `SOLVED, 2 CPLX: X=2^(2÷3)÷2` | `SOLVED, 2 CPLX: X=1÷2^(1÷3)` |
| `solve "(-2)×X^6=(-5)" X` | `SOLVED, 4 CPLX: X=-5^(1÷6)÷2^(1÷6); X=5^(1÷6)÷2^(1÷6)` | `SOLVED, 4 CPLX: X=-2^(5÷6)×5^(1÷6)÷2; X=2^(5÷6)×5^(1÷6)÷2` | `SOLVED, 4 CPLX: X=-5^(1÷6)÷2^(1÷6); X=5^(1÷6)÷2^(1÷6)` |
| `limit "3÷SQRT(4-X)" X 1 ""` | `3÷SQRT(3)` | `SQRT(3)` | `3÷SQRT(3)` |
| `taylor "SQRT(1+X)" X 1 3` | `SQRT(2)+(X-1)÷2÷SQRT(2)-(X-1)^2÷8÷2^(3÷2)+(X-1)^3÷16÷2^(5÷2)` | `SQRT(2)+(X-1)×SQRT(2)÷4-(X-1)^2×SQRT(2)÷32+(X-1)^3×SQRT(2)÷128` | `SQRT(2)+(X-1)÷2÷SQRT(2)-(X-1)^2÷16÷SQRT(2)+(X-1)^3÷64÷SQRT(2)` |
| `sum "((1÷2)×X^(-2))^(K+1)" K 0 ∞` | `1÷2÷(X^2-1÷2); ABS(X)>SQRT(1÷2)` | `1÷2÷(X^2-1÷2); ABS(X)>SQRT(2)÷2` | `1÷2÷(X^2-1÷2); ABS(X)>SQRT(1÷2)` |

## 4b. A bound on rationalizing (abacus #19591, point 3)

In the rationalized form, keep the typed form when q^(n-1) passes a bound. Measured at three bounds against the
unbounded form, on the golden corpus and the search together (30,197 lines moved unbounded):

| q^(n-1) at most | lines moved against 1.14.0 (golden) | lines that differ from the unbounded form | of them 1.14.0's line byte for byte | status changes |
|---|---|---|---|---|
| none | 30,197 (121) | 0 | | |
| 10^9 | 30,195 (121) | 2 | 2 | 0 |
| 10^6 | 30,189 (121) | 8 | 8 | 0 |
| 10^3 | 29,610 (119) | 587 | 587 | 0 |

`SQRT(999999937÷999999929)` stays as typed at 10^3 and 10^6 and rationalizes at 10^9. At 10^3 a typed decimal under a
root keeps its form: `(((1E3)-(0.5))÷(1E3))^(0.5)` from defint gives `2×SQRT(0.9995)`, where unbounded it gives
`0.02×SQRT(9995)`. The bound reads q only: a negative exponent on a whole number still rationalizes, so `1÷SQRT(1001)` is
`SQRT(1001)÷1001` at every bound. A bound on the result's denominator would also cover that, and is not measured.

Open within the rationalized form, each measured above or shown: a large denominator (`SQRT(999999937÷999999929)` is
`SQRT(999999866000004473)÷999999929`; a bound such as rationalizing only when q^(n-1) stays below some size would keep
the typed form), cube roots in a denominator (`2^(1÷3)÷2`), and a typed decimal's coefficient (`0.5×SQRT(2)`).
Neither form combines roots of different numbers (`2^(5÷6)×5^(1÷6)÷2` or `5^(1÷6)÷2^(1÷6)`, where `80^(1÷6)÷2` is one
root): a further rule, not measured.

## 5. Mutants and the hidden set

Proposed: `cas048-off` (the rule returns 0), `cas048-trial-3` (trial division to 3), `cas048-no-whole` (no whole part
out), `cas048-skip-marked` (the prototype's first version, which pairs_test catches), `cas048-int-root-off`,
`cas048-n-max-2`, and in the rationalized form `cas048-no-rationalize`; the domain control above (`cas048-neg-odd`)
as abacus's to keep or drop. Tests: a cas048() in simplify_test and exact_test with the table's rows, the bound's
edges (`SQRT(1002955081)` is `997×SQRT(1009)`, `SQRT(12216972)`, `64^(1÷13)`), the overflow edge, and the domain set's
rows as refusals or as typed. abacus freezes the hidden set before src.

## 6. The build (abacus #19770)

- **src/casim.c:** `rad_take` and `pow_radical` above `power()`, called after CAS 008 rule 1 under power()'s own
  `v->p > 0`. The rationalized branch only. RAD_QMAX is the bound: q^(n-1) is built with every multiplication's overflow
  flag and stops past 10^6 (as typed). From the p1: no `int_root` on the remainder (§1), no `v->p <= 0` test of its own
  (power()'s guard is the one; abacus found the inner one unreachable), and `fits(P)` before P becomes a rational.
- **lm_sum's S3 frame stays 80 B.** The p1's 96 B was GCC inlining small() into lm_sum once the unit grew
  (`-fopt-info-inline`: "Inlined small/4300 into lm_sum"). pow_radical's own calls to rat_make and rat_mul tipped it;
  through the noinline wrappers pf_rmake and pf_rmul, already in the file, no S3 frame moves: CAS 017's lesson again.
- **The answers are the p1's with the bound, on CAS 049:** the golden corpus and all 168 files of the search (2,250,409
  lines) recorded on the build equal, byte for byte, those of 3887c62 with the p1 and the bound's lines, abacus's
  calibration tree. Against the p1 on 1.14.0 they differ in 1,483 defint lines at 2,048 B, each BAD_ARG to NO_ROOM:
  CAS 049's 1,420, and the 63 that answer on 3887c62 and run out of room with this unit (§3's 63 BAD_ARG rows, now
  NO_ROOM). The domain set: 0 of 224 moved.
- **Tests:** cas048() in tests/simplify_test.c (36 rows by is(): text, value on the core, idempotence; and 0^(-1÷2)
  UNDEFINED): §4's rows, both sides of the bound (`SQRT(3÷1000000)` is `SQRT(3)÷1000`, `SQRT(3÷1000001)` stays;
  `(3÷1000)^(1÷3)` is `3^(1÷3)÷10`, `(3÷1001)^(1÷3)` stays), the trial bound (`SQRT(1002955081)`, `SQRT(12216972)`), n
  (`8192^(1÷12)`, `64^(1÷13)`), the overflow flag (`SQRT(4000000000000000001÷3)`), the 2^62 limit
  (`SQRT(3000000000000000001÷2)`), and the domain set's simplify rows. work/048-examples.txt has the same with §4's
  other operations, run by scripts/doc-examples.py (falsified: one row broken by hand failed twice, restored).
- **What moves:** the golden corpus 121 lines and →DEC's 121 (tests/golden/moved/cas-048.txt, the boundary scripts'
  LATER lists carry it); 10 rows of the docs and examples, E0031 and J0007, and 3 test pins, each in work/048-moves.txt.
  docs/canonical-form.md's CAS 008 text says what power() does now.
- **Checks:** in the tree as committed, make check green (4:59, 286,132 KiB) and make test 20 tests, 122,534 checks (CAS
  049: 122,397; 3:15, 287,892 KiB). Host frames: the
  519 recorded are unchanged; pow_radical (176 B) recorded with five earlier units' new functions the table had listed
  as not yet recorded (do_dtrig, ds_integ, ds_term, dt_defint, td_droppos). S3: text 301,311 B (+1,490 on 3887c62's
  299,821), 30,465 left; no frame moved; pow_radical 160 B.
- **Mutants (§5 as built):** 10 in scripts/mutants.py, all caught on the build's tree (2026-12-04 09:41:34Z to
  09:53:36Z, three shards under a host claim). By the golden corpus: `cas048-off`, `-trial-3`, `-no-whole`,
  `-skip-marked`, `-n-max-2`, `-no-rationalize` and `-neg-odd`, which opens power()'s own `v->p > 0` (abacus's point 3).
  By work/048-examples.txt: `cas048-bound-off` and `cas048-bound-strict` (each side of the bound) and `cas048-fits-off`
  (the 2^62 limit). `cas048-int-root-off` is dropped with the int_root it mutated (abacus found it equivalent). 676
  mutants, each anchor found once. (A first run at 09:28Z copied the tree before the doc rows were repinned, so its
  catches weren't evidence; this run is the record.)
- **Not yet, for the notes (abacus #19770 point 6):** §2b's line 15 prints an equivalent row twice; roots of different
  numbers aren't combined (`2^(5÷6)×5^(1÷6)÷2`); the bound reads q only (`1÷SQRT(1001)` is `SQRT(1001)÷1001`); and two
  from the build (work/048-moves.txt): solve's steps print the pure-power roots before canon (work/041-examples.txt:93),
  and taylor `(1+X)^(1÷3)` at 1÷2 under a 192 B cap goes from DECIMAL_FORM to TOO_LONG.

## 7. Addendum: the bound in both directions (abacus #19787, #19793)

**The finding (abacus, h043 P0213):** at ef3198d `solve "X^11=-16÷81" X DEG` is `PARTIAL, DEGREE 11 LEFT` where 3887c62
SOLVES it. 81^(-1÷11) has q = 1, so the bound never read it; it became `81^(10÷11)÷81`, which carries 81^10 (about
1.2E19), and solve's check of the root to the 11th power can't fold it. The search never held this shape, so neither
it nor §2's judge (which read PARTIAL as text on both sides) saw it.

**Two designs measured and set aside:**

- *The fold* (abacus's first ruling, withdrawn at #19793; my first probe too): a negative exponent folded into the
  base, then the bound on the new q. Besides abacus's (a) §4's forms and (b) idempotence past the bound, a third: for
  q > 1 and r ≥ 2, ef3198d's P^(r/n) already hides a q^n (`(1÷2)^(2÷3)` is `4^(2÷3)÷4`, `(2÷3)^(3÷4)` is
  `54^(3÷4)÷27`), and the fold moves every negative exponent into that shape: 1,900 search lines, `2^(-2÷3)` from
  `2^(1÷3)÷2` to `4^(2÷3)÷4`. Writing those as one root of p^r × q^(n-r) reduces them, but changes §4's
  `X^3=1÷2` to `4^(1÷3)÷2`.
- *The fold for the bound's test only* (q' = p when m < 0, ef3198d's arithmetic): keeps the forms, but
  `(2÷1001)^(-1÷3)` passes (2^2) and then multiplies in 1001^2: `2004002^(2÷3)÷2002`, the same hidden blowup.

**The design (B3, the prototype diff below):** the bound reads what would be multiplied in, after the n-th powers are
out (abacus's hint):

1. Rationalize (ef3198d's arithmetic, unchanged) when q', the n-th-power-free part of q, has q'^(n-1) at most 10^6;
   for m < 0 also p'^(n-1) at most 10^6 (the denominator's part in that direction); and the root's radicand P'^r fits a
   rational (below 2^62), so the root raised back to n stays exact. The typed numbers are tried first, so trial
   division of p or q runs only when the typed number fails.
2. Past the bound, m > 0: as typed, as ef3198d.
3. Past the bound, m < 0: q and p apart with their n-th powers out, (aq/ap)^M × (q'/p')^W × q'^(r/n) × p'^(-r/n)
   (M = -m = W×n + r), each root through power() on its own, so a second simplify finds each piece already done. A
   typed negative power would print as 1÷b^(k÷n) and come back as a positive root (abacus's IDEM row), so this
   direction can't stay as typed.

**The three criteria, measured on the prototype (ef3198d + the diff below):**

1. *P0213's class:* `X^11=-16÷81`, `X^11=16÷81` and `X^11=-32÷243` give 3887c62's answers (`SOLVED, 10 CPLX:
   X=-16^(1÷11)÷81^(1÷11)` and so on), and `X^7=-16÷81` gives `-16^(1÷7)÷81^(1÷7)`. Over the corpus and the search, 0
   lines go from an answer to PARTIAL against 3887c62; answers to a refusal are the census's 141, the same lines as at
   ef3198d (work/048-census.txt).
2. *Idempotent:* pairs_test 0 of 11,466. A sweep of 20,000 drawn number powers ((p÷q)^(m÷n), p^(m÷n) and
   p^(1÷n)÷q^(1÷n), n from 2 to 13, m from -13 to 13, p and q up to 10^12 and drawn from n-th-power-rich, prime and
   near-2^62 numbers, abacus's N^(-k÷2) rows and `(1÷9)^(-1÷4)` among them), each simplified and its answer simplified
   again: **ef3198d 262 not idempotent, B3 0.** ef3198d's 262 are all negative exponents (201 whole, 61 fractions):
   past the bound or on an overflow it printed the power as typed, which comes back as a positive root
   (`(1001÷2)^(-11÷2)`, `1000003^(-10÷3)`). 29 of B3's 20,000 answers keep a product of numbers that overflows a
   rational as separate factors (`SQRT(65)×(1÷189296941620158125)×(1÷65)` for `10985^(-9÷2)`): stable, the value
   exact, canon's way with a product past 2^62; ef3198d has 34 such.
3. *§4's forms:* every §4 row as Michael saw it (work/048-examples.txt through scripts/doc-examples.py, 0 failures;
   simplify_test, exact_test, solve_test green), `X^3=1÷2` `2^(2÷3)÷2`, `(-2)×X^6=(-5)` `-2^(5÷6)×5^(1÷6)÷2`.

**What B3 moves against ef3198d:** the golden corpus 0 lines; the search 18: 10 back to 3887c62's text (X^9 solves
such as `6×X^9=(-1)`, `6^(-1÷9)` past the new p' bound: 6^8 > 10^6), 8 new (a quartic's row `ABS(A)≤(9÷256)^(1÷4)`
becomes `ABS(A)≤9^(1÷4)÷4`, and `(9÷1024)^(1÷4)` `36^(1÷4)÷8`: q' after the fourth powers are out; each value checked).
Inside the bound nothing else moves: `1÷SQRT(1001)` is `SQRT(1001)÷1001`, `2^(-3÷2)` `SQRT(2)÷4`, `2^(-7÷3)` `2^(2÷3)÷8`.
Newly as typed or apart: `1÷81^(1÷11)`, `1÷SQRT(1000003)`, `1÷SQRT(999999999999999989)` (ef3198d rationalized the last
two), `4000012^(-1÷2)` is `1÷2÷SQRT(1000003)`, `(2÷3)^(-1÷11)` is `2^(10÷11)×3^(1÷11)÷2`.

**Costs (prototype, before trimming):** S3 text 304,703 B (+3,392 on ef3198d, +4,882 on 3887c62), no frame moved;
pow_radical 272 B, and `marked` (32 B) now has an out-of-line copy. Host: pow_radical 176 to 272 B, its own unit's
function; no accepted frame moves. The worst inputs (2^62-sized primes, both directions) on the host: 2,100 runs in
13.3 ms at ef3198d, 21.6 ms with B3; the S3 bench comes with the build. The build would reuse p's and q's trial
division between the test and the apart form (the prototype repeats it), the main part of the size.

**For h048b,** beside abacus's rows: fractions and whole numbers with negative exponents past the bound and with
|m| > n (ef3198d's 262), and products that overflow.

The prototype diff on ef3198d (sha256 of the file 0dcf99db…):

```diff
diff --git a/src/casim.c b/src/casim.c
index 277a0a4..e5900df 100644
--- a/src/casim.c
+++ b/src/casim.c
@@ -1319,30 +1319,67 @@ static bool rad_take(int64_t *X, int64_t n, int64_t *a)
     return true;
 }
 
-/* CAS 048: a number's root, rationalized. (p/q)^(m/n), p, q > 0, 2 <= n <= RAD_NMAX: p/q = (p × q^(n-1)) ÷ q^n, so it is
-   k × P^(r/n), P = p × q^(n-1) with its n-th powers taken out, 0 <= r < n. 0 (as typed) when nothing moves, when
-   q^(n-1) > RAD_QMAX, or on overflow. A typed decimal's mark goes on k. */
+/* B3: X^(n-1) at most RAD_QMAX */
+static bool rad_small(int64_t X, int64_t n)
+{
+    int64_t t = 1;
+    for (int64_t i = 1; i < n; i++)
+        if (__builtin_mul_overflow(t, X, &t) || t > RAD_QMAX) return false;
+    return true;
+}
+
+static ref power(ctx *c, ref b, ref e);
+
+/* B3 prototype. (p/q)^(m/n), p, q > 0, 2 <= n <= RAD_NMAX. Rationalized (ef3198d's computation) when the part of the
+   base that ends in the denominator, with its n-th powers out, passes the bound: q'^(n-1), and for m < 0 p'^(n-1) too,
+   at most RAD_QMAX, and the root's radicand P'^r fits a rational. Past it: m > 0 as typed; m < 0 as
+   (aq/ap)^M × (q'/p')^W × q'^(r'/n) × p'^(-r'/n), the two roots each through power(). */
 static __attribute__((noinline)) ref pow_radical(ctx *c, ref b, ref e)
 {
     const rat *v = val(c, b), *x = val(c, e);
-    int64_t n = x->q, m = x->p, P = v->p, qn = 1, a, w, r;
+    int64_t n = x->q, m = x->p, P = v->p, qn = 1, a, w, r, pp = v->p, qq = v->q, ap = 1, aq = 1, rr = 1;
     rat k, t, pr;
     ref out;
+    bool in;
     if (n < 2 || n > RAD_NMAX) return 0;
-    for (int64_t i = 1; i < n; i++)
-        if (__builtin_mul_overflow(qn, v->q, &qn) || qn > RAD_QMAX) return 0;
-    if (__builtin_mul_overflow(P, qn, &P) || !rad_take(&P, n, &a) || !fits(P)) return 0;
-    w = m >= 0 ? m / n : -((-m + n - 1) / n);          /* floor, so 0 <= r < n */
-    r = m - w * n;
-    if (v->q == 1 && a == 1 && w == 0) return 0;
-    pr = (rat){P, 1};
-    /* k = (a ÷ q)^m × P^w */
-    if (!pf_rmake(&k, a, v->q) || !rat_pow(&k, &k, (long)m) || !rat_pow(&t, &pr, (long)w) || !pf_rmul(&k, &k, &t))
-        return 0;
-    out = numm(c, &k, marked(c, b) || marked(c, e));
-    if (r == 0 || P == 1) return out;
-    t = (rat){r, n};                                    /* m/n is in lowest terms, so r/n is */
-    return mul2(c, out, mk(c, K_POW, num(c, &pr), num(c, &t)));
+    in = rad_small(v->q, n) || (rad_take(&qq, n, &aq) && rad_small(qq, n));
+    if (in && m < 0) in = rad_small(v->p, n) || (rad_take(&pp, n, &ap) && rad_small(pp, n));
+    if (in) {
+        for (int64_t i = 1; i < n && in; i++) in = !__builtin_mul_overflow(qn, v->q, &qn);
+        in = in && !__builtin_mul_overflow(P, qn, &P) && rad_take(&P, n, &a) && fits(P);
+    }
+    if (in) {
+        w = m >= 0 ? m / n : -((-m + n - 1) / n);
+        r = m - w * n;
+        for (int64_t i = 0; i < r && in; i++) in = !__builtin_mul_overflow(rr, P, &rr) && fits(rr);
+    }
+    if (in) {
+        if (v->q == 1 && a == 1 && w == 0) return 0;
+        pr = (rat){P, 1};
+        if (pf_rmake(&k, a, v->q) && rat_pow(&k, &k, (long)m) && rat_pow(&t, &pr, (long)w) && pf_rmul(&k, &k, &t)) {
+            out = numm(c, &k, marked(c, b) || marked(c, e));
+            if (r == 0 || P == 1) return out;
+            t = (rat){r, n};
+            return mul2(c, out, mk(c, K_POW, num(c, &pr), num(c, &t)));
+        }
+    }
+    if (m > 0) return 0;
+    /* past the bound, m < 0: p and q apart, n-th powers out */
+    {
+        int64_t M = -m, W = M / n, r1 = M % n;
+        rat kq, kp, e1, e2;
+        pp = v->p, qq = v->q, ap = 1, aq = 1;
+        if (!rad_take(&pp, n, &ap) || !rad_take(&qq, n, &aq)) return 0;
+        if (v->q == 1 && ap == 1 && W == 0) return 0;        /* a whole base with nothing out: as typed */
+        if (!pf_rmake(&k, aq, ap) || !rat_pow(&k, &k, (long)M) || !pf_rmake(&t, qq, pp) || !rat_pow(&t, &t, (long)W) ||
+            !pf_rmul(&k, &k, &t)) return 0;
+        out = numm(c, &k, marked(c, b) || marked(c, e));
+        if (r1 == 0) return out;
+        kq = (rat){qq, 1}, kp = (rat){pp, 1}, e1 = (rat){r1, n}, e2 = (rat){-r1, n};
+        if (qq > 1) out = mul2(c, out, power(c, num(c, &kq), num(c, &e1)));
+        if (pp > 1) out = mul2(c, out, power(c, num(c, &kp), num(c, &e2)));
+        return out;
+    }
 }
 
 /* (k×s)^n = k^n × s^n, s primitive (b a sum, n whole); 0 when it doesn't apply. Out of power's recursive frame. */
```

## 8. The build of §7 (abacus #19802: B3 ruled in, src GO, h048b frozen ff78aaf1…db52e, 304 rows)

- **src/casim.c:** §7's design in pow_radical, with p's and q's trial division done once and shared by the bound's
  test and the apart form; rad_take and rad_small out of line (noinline: inlined at five call sites they cost 2,210 B
  on the S3). The answers are the §7 prototype's byte for byte (abacus's calibration tree, ef3198d + 0dcf99db): the
  golden corpus, all 168 files of the search, and the 20,000 powers of the sweep.
- **Against ef3198d:** the golden corpus 0 lines (the re-record of 6c8a639 stands); the search 18 (work/048-moves.txt,
  the last section). The domain set: 0 of 224 moved. h048's `SQRT(0.0000003)` is `0.0001×SQRT(30)` (q' = 10 after
  the squares; ef3198d printed `SQRT(3E-7)`), lawful by abacus's count (#19802).
- **Tests:** tests/simplify_test.c's cas048() gains the both-directions rows by is() (text, value, idempotence):
  `81^(-1÷11)`, `6^(-1÷9)` and `1÷SQRT(1000003)` as typed, `50086131^(-1÷2)` and `(50086131÷2)^(-1÷2)` (the row that
  separates the "p typed only" mutant: rationalized jointly `SQRT(102)÷50541`, apart `SQRT(2)×SQRT(51)÷50541`), the
  apart forms `4000012^(-1÷2)`, `(2÷3)^(-1÷11)`, `(2÷1001)^(-1÷3)`, ef3198d's idempotence class `1000003^(-10÷3)` and
  `(1001÷2)^(-11÷2)`, `SQRT(0.0000003)`, `(9÷256)^(1÷4)`, and `(1÷2)^(10÷11)` past the root-power check.
  work/048-examples.txt Part 4: P0213's class (`X^11=±16÷81`, `X^11=-32÷243`, `X^7=-16÷81`, `X^7=-3÷1000`, each
  SOLVED as at 3887c62) and the simplify rows, through doc-examples.py on the CLI, the series-off and the value-check
  builds. **scripts/radical-idem.py** in make check: the sweep of §7 (the same seeded 20,000), each answer simplified
  again; its control (one answer swapped for `SQRT(8)`) must fail first. 0.5 s; ef3198d's build fails it on 262.
- **Mutants:** 14, all caught on this tree (2026-12-04 11:43:24Z to 11:56:45Z, three shards under the host claim). By the
  golden corpus: §6's seven. By work/048-examples.txt: `cas048-bound-off`; `cas048-bound-strict` (by the edge on q' and
  p' themselves, `(3÷100)^(1÷4)` and `100^(-1÷4)`, 100^3 being 10^6: the old edge `SQRT(3÷1000000)` rationalizes under
  either test now, since q' = 1 there); and abacus's five for §7: `cas048-root-power-off` (P^r's check off),
  `cas048-pprime-off`, `cas048-apart-typed` (past the bound a negative exponent as typed), `cas048-q-typed-only`, and
  `cas048-p-typed-only`, caught by `(50086131÷2)^(-1÷2)` (abacus's run found none). `cas048-fits-off` is dropped as
  equivalent with the `fits(P)` it mutated: r is at least 1, so the root-power check tests P first. 680 mutants, each
  anchor found once.
- **Checks:** in the tree as committed, make check green (4:51, 289,036 KiB) with radical-idem's 0 of 20,000; make
  test 20 tests, 122,610 checks (6:37, 287,240 KiB). Host frames: the 524 accepted as recorded; pow_radical 176 to
  336 B (this unit's own), rad_take and rad_small 8 B each, new. S3: text 302,786 B (+2,965 on 3887c62's 299,821,
  +1,475 on ef3198d's 301,311), 28,990 left under decision 105's line; no frame moved; pow_radical 304 B, rad_take 64,
  rad_small 48. Host peak sampled over the mutants 717,044 KiB RSS.
  **The S3 bench** (`PORT=… CASIM_BENCH_ARENA=16384 scripts/device.sh`, 2026-12-04 10:52:33Z to 11:13:23Z, under the
  device claim, on this tree before the redundant `fits(P)` was dropped: the same answers, 83 B more text): DEVICE PASS, 1,521 cases, every one the host's answer. Against 1.14.0's run at the same
  arena, over the 1,493 cases both logs list: time over the cases above 2 ms, median ratio 0.999 (0.514 to 1.206; the
  most, `18: 128 sum`, 5,037 to 6,074 µs); arena moved in the p1's 4 (`E0031` 88 to 176 B, `t SQRT(X) at SQRT(2)` 1,128
  to 1,232, `j three quadratics` 8,136 to 8,280, `18: 126 sum` 0 to 1,920, the sum that now answers); stack moved in 1
  (`18: 126 sum` 2,608 to 2,464): the p1's 24 moves by 16 to 80 B were lm_sum's frame, which §6 kept at 80 B. The worst
  stack budget unchanged (11,360 masked, STU chain X^ 44 d, + 384 = 11,744 of 12,288).
- **Not yet, for the notes:** §6's list without "the bound reads q only" (§7 closed it), and from abacus #19802: a
  radicand whose power holds an n-th power isn't combined (`4^(4÷5)` stays, where `2×8^(1÷5)` is reduced; h043 P0152's
  `-4^(4÷5)×9^(1÷5)÷4`), and a product of numbers past 2^62 prints as separate factors
  (`SQRT(65)×(1÷189296941620158125)×(1÷65)` for `10985^(-9÷2)`). Two more at acceptance (abacus #19825), both exact
  and idempotent: a root's index isn't reduced (`9^(1÷4)` stays where `SQRT(3)` is equal; true at 3887c62 too, but CAS
  048 now prints such roots, as `(9÷256)^(1÷4)` to `9^(1÷4)÷4`); and a coefficient that overflows only in an
  intermediate step goes to the apart form (`(2÷3)^(-77÷2)` is `1350851717672992089×SQRT(2)×SQRT(3)÷549755813888`,
  which is 3^38×SQRT(6)÷2^39), a case of roots of different numbers not combined.

## The p1 diff

On 1.14.0's src/casim.c (1b4d146), the rationalized form; the plain form is the `#ifdef RADPLAIN` branch.

```diff
--- a/src/casim.c
+++ b/src/casim.c
@@ -1306,6 +1306,73 @@
     return 0;
 }
 
+/* p1 (radicals, throwaway): X = a^n × X' with X' free of n-th powers of 2..RAD_TRIAL-1 (then X' itself tried as a
+   perfect n-th power); false on overflow */
+#define RAD_TRIAL 1000
+static bool rad_take(int64_t *X, int64_t n, int64_t *a)
+{
+    int64_t t;
+    *a = 1;
+    for (int64_t d = 2; d < RAD_TRIAL; d++) {
+        int64_t dn = 1;
+        bool over = false;
+        for (int64_t i = 0; i < n && !over; i++) over = __builtin_mul_overflow(dn, d, &dn);
+        if (over || dn > *X) break;
+        while (*X % dn == 0) {
+            *X /= dn;
+            if (__builtin_mul_overflow(*a, d, a)) return false;
+        }
+    }
+    if (*X > 1 && int_root(*X, (long)n, &t)) {
+        *X = 1;
+        if (__builtin_mul_overflow(*a, t, a)) return false;
+    }
+    return true;
+}
+
+/* (p/q)^(m/n), n >= 2, p, q > 0: k × P^(r/n) [× Q^(-r/n) plain], 0 <= r < n; 0 when nothing moves or on overflow */
+static __attribute__((noinline)) ref pow_radical(ctx *c, ref b, ref e)
+{
+    const rat *v = val(c, b), *x = val(c, e);
+    int64_t n = x->q, m = x->p, w, r, P = v->p, Q = v->q, ap, aq = 1;
+    rat k, s, t, en;
+    ref out;
+    bool mk_ = marked(c, b) || marked(c, e);                 /* a typed decimal's mark goes on the coefficient */
+    if (n < 2 || n > 12 || v->p <= 0) return 0;
+#ifndef RADPLAIN
+    w = m >= 0 ? m / n : -((-m + n - 1) / n);          /* floor: 0 <= r < n, the root's power in the numerator */
+    r = m - w * n;
+    (void)aq;
+    /* rationalized: p/q = (p × q^(n-1)) / q^n, so (p/q)^(m/n) = (p × q^(n-1))^(m/n) ÷ q^m */
+    for (int64_t i = 1; i < n; i++) if (__builtin_mul_overflow(P, v->q, &P)) return 0;
+    if (!rad_take(&P, n, &ap)) return 0;
+    if (Q == 1 && ap == 1 && w == 0) return 0;
+    /* k = ap^m × P^w ÷ q^m */
+    if (!rat_make(&s, ap, v->q) || !rat_pow(&k, &s, (long)m) || !rat_make(&t, P, 1) || !rat_pow(&t, &t, (long)w) ||
+        !rat_mul(&k, &k, &t)) return 0;
+    Q = 1;
+#else
+    w = m / n;                                          /* toward 0: r has m's sign, so nothing crosses the bar */
+    r = m - w * n;
+    if (!rad_take(&P, n, &ap) || !rad_take(&Q, n, &aq)) return 0;
+    if (ap == 1 && aq == 1 && w == 0) return 0;
+    /* k = (ap/aq)^m × (P/Q)^w */
+    if (!rat_make(&s, ap, aq) || !rat_pow(&k, &s, (long)m) || !rat_make(&t, P, Q) || !rat_pow(&t, &t, (long)w) ||
+        !rat_mul(&k, &k, &t)) return 0;
+#endif
+    out = numm(c, &k, mk_);
+    if (r == 0) return out;
+    if (P > 1) {
+        if (!rat_make(&t, P, 1) || !rat_make(&en, r, n)) return 0;
+        out = mul2(c, out, mk(c, K_POW, num(c, &t), num(c, &en)));
+    }
+    if (Q > 1) {
+        if (!rat_make(&t, Q, 1) || !rat_make(&en, -r, n)) return 0;
+        out = mul2(c, out, mk(c, K_POW, num(c, &t), num(c, &en)));
+    }
+    return out;
+}
+
 static ref power(ctx *c, ref b, ref e)
 {
     long k_ = 0;
@@ -1331,6 +1398,10 @@
             rat root;
             if (int_root(v->p, x->q, &rp) && int_root(v->q, x->q, &rq) && rat_make(&root, rp, rq) && rat_pow(&p, &root, x->p))
                 return pow_num(c, &p, b, e);
+            {
+                ref rr = pow_radical(c, b, e);
+                if (rr) return rr;
+            }
         }
     }
     if (w && nd(c, b)->kind == K_POW) return power(c, nd(c, b)->a, mul2(c, nd(c, b)->b, e));
```
