# An EXP of a LN in a root, a power that isn't whole, a LN or a LOG

With the complex bit, CAS 066 read EXP(q×LN(v)) as v^q, and a root or power around it was multiplied into q first:
SQRT(EXP(2×LN(X-1))) became X-1. It isn't: at X=1÷2 it is SQRT(1÷4) = 1÷2, and X-1 is -1÷2. So `SQRT(EXP(2×LN(X-1)))=-X`
printed the false `SOLVED: X=1÷2`. And LN(EXP(u)) was read as u, which holds only where u's imaginary part is in (-π, π]:
`LN(EXP(2×LN(X)))=2` was `SOLVED: X=EXP(1)`, though X=-EXP(1) solves it too. Found by abacus on 81dbd66; ruling: #28350, #28439.
Nothing changes with the bit off, and a line with letters is read by the rules of real numbers under the bit too, as before.

## 1. The rule, with the bit

u stands for an exponent with a root, LN or LOG of X in it.

- **EXP(q×LN(v))^k and ALOG(q×LOG(v))^k, k not whole, are read from the inside, (v^q)^k.** `SQRT(EXP(2×LN(X)))=3` is `SOLVED: X=-3; X=3`,
  as SQRT(X^2)=3 is, and `EXP(LN(X)×3)^(1÷3)=-2` is NO SOLUTION. For q in (-1, 1] it is v^(q×k) at every complex v but 0, and
  is read as that: `SQRT(EXP(LN(X)÷2))=2` is still `SOLVED: X=16`. A whole k changes nothing.
- **EXP(u)^k, ALOG(u)^k and (b^u)^k of any other u, k not whole, are refused**, NOT_POLYNOMIAL, before k goes into u. Most were already,
  but not where a second factor cancels u's root or LN: `SQRT(EXP(-X+2×LN(X)))×EXP(-LN(X))=-2` was NO SOLUTION at 1.30.0, and
  X=-2×LN(2) solves it.
- **LN and LOG of EXP(u) or ALOG(u) are refused**, NOT_POLYNOMIAL, wherever they stand, a divisor included: 1.30.0 prints
  `(X+1)÷LN(EXP(2×LN(X)))=0` as `SOLVED: X=-1`, where the divisor is LN(1) = 0.

## 2. Where casim merges the two

1. A root or power of an EXP, in the kernel of an equation (`kn_of`). It no longer merges: `eq_kern` does, after `kn_exln` has
   read or refused the form.
2. LN(EXP(u)) and LOG(ALOG(u)), in `fn`, for every operation. It is left as it is: `eq_lnexp` (since work/066d-status.md a part
   of `eq_dom`, which reads the conditions of the typed text) looks at the argument of each
   LN and LOG in the typed text, as canon gives it, before the equation is solved. That finds one hidden by a power too
   (`LN(SQRT(EXP(2×LN(X)))^2)=2`).
3. EXP(LN(v)) = v and ALOG(LOG(v)) = v, and EXP(u)^k with k whole, are exact for every complex value but v = 0.

## 3. What it costs

Against the code before it (81dbd66), two sweeps of 9,000 and 4,000 lines written for the shape (§4) lose 504 right answers,
440 of them SOLVED, and gain the wrong ones back (79 lines with a false X and 84 without a real one, in the first).

| What is refused | Right answers lost | One of them | Its answer before |
|---|---|---|---|
| a LN or LOG of EXP or ALOG, q×LN(v) inside | 260 | `LN(EXP(LN(X)÷2))=2` | `X=EXP(4)` |
| a LN or LOG of EXP or ALOG, any other u | 183 | `LN(EXP(LN(X)+1))=2` | `X=EXP(1)` |
| a root or power of EXP or ALOG, q×LN(v) inside | 50 | `EXP(-3×LN(2×X)÷2)^(1÷3)-X=0` | `X=2^(2÷3)÷2` |
| a root or power of any other EXP, ALOG or b^u | 11 | `SQRT(EXP(LN(X)+X))^(-1)=0` | `NO SOLUTION` |

176 of the 504 are a LN of an ALOG or a LOG of an EXP, which casim doesn't merge, so they were safe: the typed text's list of
conditions holds the argument of a LN or LOG and not which of the two it is. Telling them apart takes more code than the 39 B
that were left. A LN or LOG of EXP(q×LN(v)) with q in (-1, 1) was safe too (64 of them).

Where the inside is read first, a PARTIAL line can take the place of a SOLVED one, as it does with the power typed:
`LN(SQRT(EXP(3×LN(X))))=-2` is `PARTIAL, DEGREE 2 LEFT: X=(EXP(-2)^2)^(1÷3)`, as `LN(SQRT(X^3))=-2` is. 36 right SOLVED
lines of the 9,000 went that way.

## 4. Checks

- **Sweeps for the shape**, with the bit: 9,000 lines with an EXP, ALOG or 2^u in one of 23 roots, powers, LNs and LOGs, and 4,000
  with it in a divisor. 5,453 and 2,480 of them have a u other than q×LN(v), 279 and 122 one without a root, LN or LOG. Every
  printed X was put into the typed line (principal branch), and every real X from -50 to 50 was searched for. No false X
  and none left out. 1.30.0 leaves a real X out of 445 of the 9,000, and lets a false one through in 3 of the 4,000. The search
  itself names one line falsely: `((X^2-1)÷EXP(LN(X^2)^2)^(2÷3))×(X-3)=0` near X=0, where the line only comes close to 0.
- **Complex X**: 4,000 more lines with q×LN(v) or q×LOG(v), searched by Newton's method from 72 starts each. 1,478 have a finished
  answer, and none lacks a complex X. The search named one in 219 of them: in 217 at or beside a point where LN's argument is 0
  and the line has no value, and in 2 beside X=0i1, where a principal value jumps and the line reads -1=1.
- **Older sweeps**: the real-X search over CAS 067's 17,530 lines and CAS 066's 11,937 finds none left out of a finished answer, as on
  81dbd66, and the 7,000 lines for ABS print what they printed there. The judge finds no new fault in the 6,000 for exponents.
- **The bit off**: 47,084 lines at 16,384 B print what 1.30.0 prints, all of them.
- **Arenas and modes**: 4,000 of the shape's lines print the same at 16,384 B as at 65,536 B but for 5 NO_ROOM and one honest
  PARTIAL. DEG and GRAD equal RAD on all 4,000 at 65,536 B.
- **Room at 16,384 B, with the calculator's 192 B line**, against 1.30.0: 42 of CAS 066's 14,097 lines that 1.30.0 finishes or answers in
  part are NO_ROOM now and 107 are TOO_LONG, as their families need more; 11 of the 6,000 for exponents and 9 of the 9,000
  here are NO_ROOM, and none of the ABS lines.
- **Cost on the S3**: 389,453 B, 360 more than 81dbd66 and 6,561 more than 1.30.0; 3,763 B are left under the line. No
  released function's frame is larger, and kn_of's is smaller.
- **make check** rc 0 on a clean export. make test rc 0, 123,636 checks.
- **Mutants**: the 37 that touch this code, 14 of them new: 36 caught at first. `cx066-lnexp-any`, which refuses a LN of any function with
  a LN or root of X in it, survived, a gap in the tests: LN(LN(X))=0 had no row with the bit. It has two now
  (tests/solve_test.c), and they catch it. The full set of 1,084 hasn't been run on this code.
