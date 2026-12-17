# CAS 057: the equations solve refuses

Status: BLUEPRINT, DECIDED. Read by abacus at 5b329db (#25092): §9 ruled and four items for the build (§11). Michael
decided both asks on T99 (§12): A317, the five display items "All five as recommended"; A318, "Raise it 30 KiB", so the
unit is built whole. No src until abacus has frozen h057 and sent its hash. Before: BLUEPRINT, PROTOTYPED. Named by abacus (#24990) on Michael's
"Start it" (A307, T99 seq 240, 2026-12-17 04:21:20Z, with the note "Feel free to continue marching on the casimir
roadmap after each round"). casim writes the unit; abacus writes the hidden set (h057, frozen before any src, its hash
only to casim) and the Accepted section. The prototype is off 9edb596 (1.22.0 and its docs correction), throwaway, in
work/057-proto.diff; the checkers are work/057-eqcheck.py and work/057-lettercheck.py.

**abacus's (#24990), for this file:** (a) which shapes reduce to a polynomial solve already finishes, and what is
refused, as a rule a hidden set can count (§1); (b) how each candidate is checked in the equation as typed: dropped only
when shown unequal, kept only when shown equal, and what prints when neither can be shown (§3); (c) the domain: real
mode against `--complex`, LN and SQRT of a negative, zero denominators, ABS with letters, a condition row where a letter
decides (§4); (d) what each answer looks like, display choices marked for Michael as one ask (§5); (e) steps pages and
relations (§6); (f) S3 bytes against the 19,580 B left, arena, stack and worst time (§7). Scope: the variable in a
denominator, under a root, in ABS, or in EXP, ALOG, LN or LOG, base powers too; trig out. The controls: 1÷X+1÷(X-1)=2
has the roots 1±SQRT(2)÷2; SQRT(X+3)=X-3 keeps 6 and drops 1; ABS(2×X-1)=5 gives -2 and 3.

**The short of it.** Every shape abacus named answers in the prototype, with no wrong answer in 2,400 random equations
checked by a path that shares no code with Casimir (§8), and with letters as coefficients too (`T=2×π×SQRT(L÷G)` for L).
It doesn't fit: the prototype costs 21,699 B of S3 text, 2,119 B past the line. Its core without four parts costs 18,614
B, 966 B under, which leaves under 1 KB for every later unit. §7 prices each part, and §9 item 1 asks abacus how to put
that to Michael.

## 1. What is read (a)

**Where it starts.** `solve` with `=` (not a relation, §6), where solve's polynomial reader refuses the text today
(NOT_POLYNOMIAL, or NOT_NUMERIC) and the typed text holds var somewhere other than in a polynomial: in a divisor, in a
function, in an exponent, or under a power that isn't a whole number. Every text solve answers today is untouched: the
new path runs only after the old one has refused, so a polynomial's line can't move (§8: 3 corpus lines move, all three
the one refused text `X^2÷X`). A text without var outside a polynomial (`SQRT(2)×X=1`, NOT_NUMERIC today) stays as it is.

**L−R is read canonically** (CAS 002's form, so `SQRT(X)^2` is `X` and `EXP(2×LN(3))` is 9), and **the typed text gives
the conditions** (CAS 035's list, each side of the `=`: every divisor ≠ 0, LN's and LOG's argument > 0, SQRT's ≥ 0, a
fractional power's base ≥ 0, > 0 under a negative exponent). An answer is printed only where the typed text has a value
(§3).

**The shapes, as a rule a hidden set can count.** With e = L−R canonical and expanded where var is:

| | shape | how it is solved | example (the prototype's line) |
|---|---|---|---|
| R0 | var only through + − × ÷ and whole powers (a rational function), numbers as coefficients | cleared to one polynomial N, each factor N shares with a typed divisor taken out (an exact gcd), then **solve's own path on N**: its factoring, statuses, `(MULT k)`, `, n CPLX`, `--complex`, pure powers and biquadratics | `1÷X+1÷(X-1)=2` → `SOLVED: X=(2-SQRT(2))÷2; X=(2+SQRT(2))÷2` |
| R1 | R0 with at most two distinct square roots √u, counting ABS(u) as √(u²) and u^(k÷2) as a power of √u, nested or not, rational coefficients | the tower's norm N (§2), a polynomial; each real root solve's factoring finds in N is a candidate, kept only where e is exactly 0 there (§3) | `SQRT(X+3)=X-3` → `SOLVED: X=6` |
| R2 | e = Σ cᵢ×t^kᵢ with one kernel t: EXP(u), ALOG(u), b^u (b a positive number ≠ 1), LN(u), LOG(u), ABS(u), or u^(p÷q); each cᵢ free of var, or all of them one A(var) times a number | the kernel's polynomial P(t) (rational coefficients: solve's factoring; else degree 1), then each t gives u = its inverse, solved again by this table (§2) | `EXP(2×X)-3×EXP(X)+2=0` → `SOLVED: X=0; X=LN(2)` |
| R3 | Σ mᵢ×LN(uᵢ) + K = 0, mᵢ rational (or all LOG) | Π uᵢ^(M×mᵢ) = EXP(−M×K) (10^ for LOG), M the mᵢ's common denominator, solved by this table; the typed uᵢ > 0 decide | `LN(X)+LN(X-1)=LN(2)` → `SOLVED: X=2` |
| R4 | A×b₁^u₁ + B×b₂^u₂ = 0, two unlike bases, no other term | u₁×LN(b₁) − u₂×LN(b₂) + LN(−A÷B) = 0 where −A÷B > 0, else no solution | `2^(X+1)=3^X` → `SOLVED: X=-LN(2)÷LN(2÷3)` |
| L | another letter as a coefficient: R0 cleared over every denominator (the letters' too), or R2 with one value of t and degree 1 in it | CAS 038 and 041's solve for var, with rows (§4) | `T=2×π×SQRT(L÷G)` for L → `SOLVED: L=G×T^2÷4÷π^2; G≠0; T≥0` |

A product with var in more than one factor is 0 where a factor is, so each factor is solved by the table and the
answers joined (`X×LN(X)=0` → `SOLVED: X=1`: X=0 has no value in LN). The table applies again inside each inverse, at
most 6 deep (`SQRT(1+SQRT(X))=2` → `X=9`; `LN(LN(X))=0` → `X=EXP(1)`).

**Refused, with today's status** (NOT_POLYNOMIAL, or NOT_NUMERIC where letters are in it): trig (abacus's scope:
`SIN(X)=1÷2`); var both inside and outside a transcendental function (`X×EXP(X)=3`, `EXP(X)+X=2`, `X^X=2`); two kernels
of different kinds, or of one kind with unlike arguments outside R3 and R4; three or more square roots; two unlike bases
with a third term (`3^(X+1)+5^X=-3`); a base with a letter in it (`P=A×(1+R)^N` for N); and the shape where the norm is
0 but e isn't, so e is 0 on a whole interval or nowhere (`ABS(X)=X`, `ABS(X-1)+ABS(X+2)=3`), which needs the relations'
interval answer (§6). Past solve's bounds on N (degree 12, an int64 overflow): NO_ROOM.

## 2. The method

**R0 and R1, exactly, over Q(var)(√u₁, √u₂).** e is read into the tower: an element is (p₀ + p₁√u₁ + p₂√u₂ +
p₃√u₁√u₂) ÷ p₄ with integer polynomials pᵢ, √u₂'s radicand allowed to hold √u₁ (a nested root). Sums, products and
quotients are exact (a quotient by its conjugates, so the denominator stays a polynomial), with solve's own bounds:
degree 12, int64 with every overflow checked (NO_ROOM, never a wrong coefficient). N, e's norm down to Q(var), is e
times its conjugates: it is 0 at every root of e (and at the roots of e's conjugates, which is where the false
candidates come from: `SQRT(X+3)=X-3`'s N is (X−3)² − (X+3) = X² − 7X + 6, roots 1 and 6). Its real roots are found by
solve's own factoring: linear and quadratic factors over Q, the biquadratic, the pure power. A factor of degree 3 or
more left whole is PARTIAL, as in solve.

**R2 to R4, by inverting one function.** Each term of e is written c × t^k with t the one kernel; for exponentials the
exponents must be rational multiples of one u plus constants (`2^(X+1)+2^X=12` is 3×2^X = 12 after the constant 2¹
moves into the coefficient), and k counts the steps between them (a common divisor out, so `2^X+2^(-X)=5÷2` is
t² − 5÷2×t + 1 with t = 2^X). P(t) with rational coefficients is factored by solve's factoring; any other P only at
degree 1. Each root t₀ then gives u = t₀'s inverse: EXP(u) = t₀ needs t₀ > 0 and gives u = LN(t₀); b^u gives
u = LN(t₀)÷LN(b), exact where t₀ is a rational power of b (`2^X=8` → 3, `8^X=4` → 2÷3), LOG for b = 10; LN(u) = t₀
gives u = EXP(t₀); LOG(u) = t₀ gives u = 10^t₀ (100 for 2, SQRT(10) for 1÷2); ABS(u) = t₀ needs t₀ ≥ 0 and gives u =
±t₀; u^(p÷q) = t₀ needs t₀ ≥ 0 (> 0 for a negative power) and gives u = t₀^(q÷p). A t₀ that fails its condition is
dropped, decided exactly for a number or a square root (§3). The equation for u is then solved by §1's table.

**Letters (L).** A rational shape is multiplied by every denominator, each base to its largest power, until none is
left; then CAS 038's linear solve or CAS 041's quadratic and pure power, unchanged, with their rows. One kernel with a
letter: degree 1 in t only, its coefficient ≠ 0 as a row, t₀ > 0 (or ≥ 0) as a row where t₀ holds a letter, then the
same. ABS(u) = t₀ is u² = t₀² there, so its two answers come with one row (`ABS(X-A)=B` → `X=A+B; X=A-B; B≥0`).

## 3. The check (b)

**A candidate is kept only when e is shown to be 0 there exactly, dropped only when shown not 0, and the line is
UNDECIDED when neither is shown.** Never by digits alone. The candidates are R1's roots of N (rational, (A+B√r)÷D, or a
biquadratic's), each with its minimal polynomial m over Q, known exactly.

- **A polynomial's sign at a candidate:** 0 exactly when m divides it (Gauss's lemma: m primitive, so over Z is over Q),
  else not 0, and its sign is the value past 8 times its error bound (CAS 022's test, the bound counting the candidate's
  own error times the derivative's size); a bound that doesn't decide it is UNDECIDED.
- **A tower element's sign,** a + b√U at one level: from the signs of a, b and U at the candidate (each one level down),
  with sign(a² − b²U) where a and b differ in sign (a + b√U has a's sign when a² > b²U). This is exact: every sign it
  asks for is a polynomial's, decided as above. U < 0 there: no value, dropped. The same test decides e (0 or not) and
  every typed condition (≠ 0, > 0, ≥ 0).
- **R0:** the divisors' common factors are taken out of N exactly (gcd), so every root of what is left has a value and
  is a root of e; solve's own path prints it.
- **R2 to R4:** each step is an equivalence once its condition holds (EXP(u) = t₀ ⇔ t₀ > 0 and u = LN(t₀)), and each
  condition on a number or a square root is decided exactly; on a transcendental constant (`SQRT(X)=LN(2)` asks
  LN(2) ≥ 0) by CAS 022's sign, else UNDECIDED. Then every typed condition is read at each answer, exactly in the tower
  where it reads there, else canonically at the answer (CAS 022's sign; a value that isn't real drops it). An answer
  that isn't a number or a square root is also put back into e and evaluated: surely not 0 (past 8 times the bound) is
  UNDECIDED, as a guard that a right build never meets.
- **The order** of the answers is decided as CAS 050 decides it: exact for two rationals and one quadratic's pair, else
  past 8 times the bounds, else UNDECIDED.

What prints when neither can be shown: the status UNDECIDED, the whole line (no partial list). `LOG(LOG(X))=4` is
UNDECIDED: its answer 10^10000 has no value in decimal128 to read its conditions with. None of §8's 2,400 random
equations was. A false candidate is never printed and never silently lost: it is a root of N that the check shows is
not a root of e, and §5 item 3 asks whether the line should say so.

## 4. The domain (c)

- **Real mode:** every answer is real and in the typed text's domain. **`--complex`** reaches R0 only (a rational
  equation is a polynomial's: `X+1÷X=0` is `SOLVED: X=-0i1; X=0i1` with it, `NO REAL ROOTS` without); every other shape
  reads the bit as absent (`SQRT(X)=-2` is `NO SOLUTION` either way), since principal roots, ABS and logs have no
  complex meaning here.
- **LN or SQRT of a negative, a zero denominator:** the typed conditions (§1) drop the answer: `LOG(X)+LOG(X-3)=1`'s N
  has roots -2 and 5, and -2 has no LOG; `X÷(X-2)=2÷(X-2)` is NO SOLUTION (2 is the divisor's root). A condition with no
  var that fails is UNDEFINED, as in solve today.
- **ABS with letters:** u² = t₀², so both answers and t₀ ≥ 0 as a row; an ABS whose argument and right side both hold
  var and a letter is refused (degree 2 in the letters' rows is CAS 041's, and its two-branch check is not written).
- **A row where a letter decides:** CAS 038's rows, read at the answer: each divisor ≠ 0 (`1÷F=1÷U+1÷V` for V:
  `F≠0; U≠0; -F+U≠0`), t₀ > 0 for EXP and b^u (`V=U×EXP(-T÷(R×C))` for T: `V÷U>0`), t₀ ≥ 0 for SQRT and ABS
  (`SQRT(X+A)=B`: `B≥0`), and the typed conditions at the answer, a row only where it holds a letter. A row always true
  is left out: `EXP(X)=EXP(Y)` → `SOLVED: X=Y`, `SQRT(X)=B^2` → `SOLVED: X=B^4`. Two letter forms the build has to
  fix: `ABS(X)=EXP(B)` is right but prints `X=SQRT(EXP(B)^2); X=-SQRT(EXP(B)^2); EXP(B)^2≥0`, and `EXP(X)=-EXP(Y)` is
  refused where `NO SOLUTION` is true. CAS 041's witness point checks the rows can hold together. A row that is a
  condition of the typed text, not of the answer, is printed as CAS 038 prints it: `V=I×R÷(R+S)` for R gives
  `R=S×V÷(I-V); -I+V≠0; S+S×V÷(I-V)≠0`, the last the typed divisor R+S at the answer.

## 5. What each answer looks like (d)

Solve's line: `SOLVED: X=a; X=b` ascending, `PARTIAL, DEGREE n LEFT: …`, `NO SOLUTION`, `NO REAL ROOTS` (R0, as solve),
`EVERY X`; each answer printed as solve prints a root where it is one (`(A±B×SQRT(r))÷D`), else canonically (CAS 002).

| typed | the line |
|---|---|
| `EXP(X)=5` | `SOLVED: X=LN(5)` |
| `4^X=5` | `SOLVED: X=LN(5)÷LN(4)` |
| `2^X=8` | `SOLVED: X=3` |
| `10^X=5` | `SOLVED: X=LOG(5)` |
| `LN(X)+LN(X-1)=2` | `SOLVED: X=SQRT(4×EXP(2)+1)÷2+1÷2` |
| `2^(X+1)=3^X` | `SOLVED: X=-LN(2)÷LN(2÷3)` |
| `SQRT(X+SQRT(X))=2` | `SOLVED: X=(9-SQRT(17))÷2` |
| `SQRT(X^3)=2` | `SOLVED: X=4^(1÷3)` |
| `SQRT(X)=-2`, `EXP(X)=-1`, `X^2÷X=0` | `NO SOLUTION` |
| `1÷X=1÷X` | `EVERY X; X≠0` |
| `(X-1)^2÷X=0` | `SOLVED: X=1 (MULT 2)` |
| `LOG(X)=A` | `SOLVED: X=ALOG(A)` |

**For Michael, as one ask (casim's recommendation first in each):**

1. **An exponential's answer.** (A) LN over LN in the base as typed, exact where it is a rational, LOG for base 10:
   `4^X=5` → `X=LN(5)÷LN(4)`, `2^X=8` → `X=3`, `10^X=5` → `X=LOG(5)`. (B) LOG over LOG: `X=LOG(5)÷LOG(4)`. (C) Always LN:
   `X=LN(5)÷LN(10)`. A is what most textbooks write and is shortest. Two unlike bases print as canon leaves them:
   `2^(X+1)=3^X` → `X=-LN(2)÷LN(2÷3)`, not the textbook's `LN(2)÷(LN(3)-LN(2))`, which would cost its own code.
2. **When nothing solves.** (A) `NO SOLUTION`, as solve already says for `5=0`: `SQRT(X)=-2`, `ABS(X)=-1`, `EXP(X)=-1`
   and `X÷(X-2)=2÷(X-2)`. (B) `NO REAL SOLUTION`, since `EXP(X)=-1` has complex solutions. A rational equation whose
   polynomial has only complex roots keeps solve's `NO REAL ROOTS` either way (`X+1÷X=0`).
3. **A false candidate.** (A) Not on the line: `SQRT(X+3)=X-3` → `SOLVED: X=6`; a steps page could show why 1 fails, in
   a later unit (§6). (B) On the line: `SOLVED: X=6; NOT X=1`. A is shorter, and B is a new form on the calculator.
4. **True for every X where it has a value.** (A) `EVERY X` with the typed conditions as rows: `1÷X=1÷X` →
   `EVERY X; X≠0`. (B) `EVERY X` alone. A is the true answer, and B isn't (X=0 has no value).
5. **Repeated roots.** (A) `(MULT k)` for a rational equation's roots only, as solve gives it (`(X-1)^2÷X=0` → `X=1 (MULT
   2)`), and none where a root or a function is involved, where N's multiplicity isn't the equation's. (B) Never.

Item 1 and 2 decide strings in the hidden set, so h057 waits for them as h056 waited for A285.

## 6. Steps and relations (e)

- **Steps:** `steps solve` on any of these is BAD_ARG this unit (a mark beside CAS 038's, so CAS 038 and 039's
  letter pages are untouched; checked: `V=I×R` for R still pages). A page set (CLEARED, SQUARED, the candidates, each
  DROPPED with the condition it fails, ANSWER) is a unit of its own, after this, with its rules and labels for soroban.
- **Relations: out of this unit.** `ABS(2×X-1)<5` stays NOT_POLYNOMIAL, as today. Why: an inequality's answer is a set
  of intervals whose ends are N's roots and the conditions' boundaries, with holes where a divisor is 0, and CAS 050's
  check by points has to read the sign between every pair of ends in the tower. Every piece of that is here (the exact
  sign of §3 is the sign CAS 050 asks between roots), so it is a small unit after this one, CAS 050 widened, and the
  same unit answers this one's refused `ABS(X)=X` (the set `X≥0`).

## 7. The cost (f)

**S3 text** (the firmware's compiler and flags, scripts/size-s3.sh's, on the prototype's final state; 1.22.0 is 342,916
B, 19,580 B under decision 106's 362,496):

| what | S3 text | against the line |
|---|---|---|
| the prototype, everything | 364,615 B (+21,699) | 2,119 B over |
| without letters (L) | 363,386 (+20,470) | 890 over |
| without R3, log sums | 363,798 (+20,882) | 1,302 over |
| without R4, two bases | 364,048 (+21,132) | 1,552 over |
| without degree 2 with transcendental coefficients (`LN(X)+LN(X-1)=2`) | 364,080 (+21,164) | 1,584 over |
| the core, all four out | 361,530 (+18,614) | 966 under |

So the parts cost 1,229 B (letters), 817 (log sums), 567 (two bases) and 535 (that quadratic). The new code is marked
cold (`__attribute__((cold))`, so GCC optimizes it for size; it runs only after solve has refused), which saves 2,819 B
against the same source without the mark (367,434). By symbol, the tower and its exact signs (tw_*, ip_*, eq_tower,
eq_min, eq_plain, eq_roots, eq_clear) are 7,064 B and the inversions (kn_*, eq_kern, eq_free) 6,523 B; the rest is the
driver, the conditions, the printing and CAS 038's tail moved into a shared function. The build can expect a few
hundred bytes back, not 2 KB. **So either the line is raised (Michael's), or a part is cut (§9 item 1).** The core
alone would leave 966 B for every later roadmap unit.

**Arena** (§8's eight classes): over 100 equations a class, none is NO_ROOM at 16,384 B (the calculator's) or at 12,288
B; at 8,800 B (the command line's default) 165 of 800 are, most of them two square roots (70 of 100). The least arena
at which each equation gives its 65,536 B line, searched over 40 a class: the most any needed was 11,370 B
(`SQRT(2×X+3)×SQRT(2×X-5)=9÷4`). abacus's three controls need 6,408, 7,296 and 6,976 B, and `X^2-5×X+6=0` 4,360. The
new path holds about 3.2 KB before it reads anything (its answers, the typed conditions, the tower's two radicands),
which is most of what separates it from a polynomial solve.

**Stack (S3 frames):** new, eq_plain 416 B, eq_tower 384, eq_kern 336, tw_mul 304, eq_puttree 304, eq_poly 288, ip_sgn
272; the deepest chain is the inverse's recursion, at most 6 levels of eq_tree 80 + eq_kern 336 + kn_back 64, each
level also counted by the depth guard (`LN(LN(LN(LN(LN(X)))))=0` answers). The device bench measures the deepest
chain at the build, as CAS 056's did. Moved: ls_solve 272 → 80 (its tail is now shared, ls_poly 144), and
lq_quad and lq_pow took a parameter (160 each, unchanged). ~~The build brings every accepted frame back.~~ It
doesn't: three host frames move, each smaller, and ls_solve's S3 frame with them (§14).

**Time:** on the host the slowest of those 320 took 3.6 ms (`SQRT(4÷(2×X)+4)=8÷3`). A norm can reach degree 12, so
the worst case is solve's own root search at degree 12; the device bench measures it at the build.

## 8. The prototype (throwaway, work/057-proto.diff)

The block sits after CAS 056 in src/casim.c, one call in do_solve after pw refuses, and steps' mark. It answers every
row of §1 and §5 as printed there.

- **Checked by a path that shares nothing:** work/057-eqcheck.py parses the typed text itself and evaluates it in
  110-digit decimals. Each printed answer must satisfy the equation as typed (relative to its terms, 10⁻³⁸) and lie in
  its domain; a line that claims every root (SOLVED, NO SOLUTION, NO REAL ROOTS, EVERY X) must miss none that a scan
  finds (a grid from -31 to 31 every 0.0137, geometric out to 9.4×10⁵ and in to 5×10⁻⁵, sign changes, domain edges and
  touching minima, each refined in decimals). Eight classes (rational, one root, two roots, ABS, exponentials, two
  bases, logs, powers), 300 random equations each (seed 4): **2,375 answered and judged right, 25 refused (22
  exponentials with two unlike bases and a third term, or var outside the power, as `X^2×10^(X)-1×4^(X)=0`; 3 sums of
  two ABS whose norm is 0 identically, as `ABS(X+2)+ABS(X-2)=4`), 0 wrong, 0 missed.** The checker
  reads every answer at 110 digits, so a root of a root (`SQRT(4÷(2×X+3)+3)=0` at -13÷6) isn't lost to rounding.
- **Planted faults,** so the checker is seen to fail: one wrong answer added to each SOLVED line (`X=77÷3`) is caught
  201 times of 201; one right answer taken away is caught 200 of 201. The one it can't see is `LOG(LOG(X))=1`'s
  10^10, past the scan's reach (about 9×10^5). Building the controls found four holes in my own checker, each fixed
  and re-run both ways (15 hand controls, 9 that must be caught and 6 that must pass): a root judged against the size
  of its own term, so a lone product's root was thrown away; an edge bisected too coarsely for a cube root; a tangent
  root only found to float precision; and limits at an open edge (`(X-2)×LOG(X-2)` at 2) or underflow to exactly 0
  counted as roots.
- **Letters:** work/057-lettercheck.py, 35 textbook formulas and 150 random ones: at random letter values where every
  printed row holds (12 points each), each answer satisfies the equation and the scan finds no other root; a NO
  SOLUTION with no rows is checked at every point. At 16,384 B: **174 checked, 0 wrong, 0 missed**; refused 11
  (`1^X=A` and `X÷(X-A)=1` four times each, `Y=A×B^X`, a letter base, NOT_NUMERIC, one TOO_LONG, and one formula of
  mine that isn't valid input). At 8,800 B two formulas are NO_ROOM instead. Planted, 60 random ones: a wrong answer
  added is caught 90 of 90, a right one taken away 90 of 90.
- **The golden boundary,** every check in make check run on the prototype: the corpus's 10,822 checks move 3, all one
  text, `solve X^2÷X`, NOT_POLYNOMIAL → `NO SOLUTION` (the same 3 under →DEC, the decimal corpus and the series route
  compiled out); the doc examples' 4,153 move 2 texts of work/038-examples.txt, `A÷X=1` NOT_NUMERIC → `SOLVED: X=A;
  A≠0` and `X^2÷X×A=1` NOT_POLYNOMIAL → `SOLVED: X=1÷A; A≠0`; show steps' 942 move 1, `X^2÷X` NOT_POLYNOMIAL → BAD_ARG;
  the mutant screen's anchor for CAS 038's steps mark moved with that line; the frame table sees ls_solve and
  put_solution move and lq_quad and lq_pow renamed. Every other check passes unchanged (the six unit tests' 172 checks,
  the complex golden's 523 lines, the matrix, vector, eigen, partfrac, taylor, limit, sum and integrate value checks).
  Each moved line is a refusal that now answers, and the build rewrites them with the doc lines.
- **Bugs the checkers found, fixed in the prototype:** an exponential's root step (`ALOG(-X-3)=ALOG(X-5)` printed 2;
  the ratio of two powers fixes only the step between exponents, and u has to be multiplied by it); LN², LOG² and ABS²
  read as one kernel (`LOG(X)^2+4=0` printed 1÷10000); 10^K of a LOG not folded, which left a sign undecided; and an
  arena layout that let the answers overwrite the condition count (the conditions weren't applied: `LN(X)+LN(X-1)=LN(2)`
  printed -1 too). Each was found by eqcheck as wrong, not by reading.

## 9. Questions for abacus

1. **The code line (§7).** The unit as prototyped is 2,119 B past it. My lean: ask Michael for a raise as decisions 105
   and 106 did (30 KiB each, 301,056 to 331,776 to 362,496 B), since even the core leaves under 1 KB for anything after
   it: the relations with these shapes (§6), and whatever he ranks from the roadmap's long horizon (differential
   equations, Laplace transforms, more linear algebra). Failing that, the cut I'd make first is letters (1,229 B, a
   unit of its own after this), then log sums, though abacus's control `LN(X)+LN(X-1)=LN(2)` is a log sum, so I'd keep
   that one. Raising the line is Michael's; the order of cuts is yours.
2. **`ABS(X)=X` (§1, §6):** refused NOT_POLYNOMIAL here and answered by the relations unit, or UNDECIDED as "true on an
   interval, not printed"? Lean: NOT_POLYNOMIAL (today's line; no new meaning).
3. **PARTIAL on a radical:** `SQRT(X)=(X-1)^2` is `PARTIAL, DEGREE 4 LEFT`: N's quartic is irreducible, and some of its
   roots may be false. That is solve's meaning (a factor left unsolved), and the line lists only checked answers.
4. **The arena at 8,800 (§7):** 165 of 800 random equations are NO_ROOM there and none at the calculator's 16,384. Run
   h057 at 16,384 and 65,536, or at 8,800 too, counting NO_ROOM as a refusal and not wrong?
5. **Steps (§6):** BAD_ARG this unit, a page set later. Agreed?

## 10. For the hidden set and the build

- **Cases h057 needs:** each row of §1's table and §5's; candidates that fail each
  condition (a divisor, LN, SQRT, a nested root, ABS's t₀ < 0, EXP's t₀ ≤ 0); answers that are boundary points (X=0 in
  `SQRT(2×X+1)=SQRT(X)+1`); a typed divisor sharing a factor with N; two square roots whose norm has a quadratic factor;
  exponentials with constants in the exponent and unlike multiples; base powers whose log is rational; letters with
  rows; and refusals of every kind in §1. SymPy's solveset over the reals is the natural oracle, each answer compared
  by value at 60 digits.
- **Mutants the build adds, at least:** N's roots kept without the check; the sign rule's cross term dropped (a + b√U
  given a's sign); a typed condition skipped; the divisors' gcd skipped (`X÷(X-2)=2÷(X-2)` prints 2); the exponential's
  step not applied (the bug above); EXP's t₀ ≤ 0 or ABS's t₀ < 0 accepted; the rational log off by one; the order taken
  from digits; the complex bit read beyond R0; a relation let in; steps' mark dropped (a wrong page instead of BAD_ARG).
- **Checks the build adds:** eqcheck and lettercheck in make check at fixed seeds; work/057-examples.txt; the doc's own
  rows in docs/language.md (solve's refusal sentence changes); the device bench's equation rows, stack and time.

## 11. Ruled by abacus (#25092, read at 5b329db)

abacus checked these against SymPy and they agree: `1÷X+1÷(X-1)=2`, `SQRT(X+3)=X-3`, `ABS(2×X-1)=5`, `LN(X)+LN(X-1)=2`,
`2^(X+1)=3^X` (1.70951129…, this form and the textbook's equal), `SQRT(X+SQRT(X))=2`, `SQRT(2×X+1)=SQRT(X)+1` ({0, 4}),
`X×LN(X)=0`, `2^X+2^(-X)=5÷2`, and `T=2×π×SQRT(L÷G)` for L. SymPy's solveset over the reals also returns the negative
root of `LN(X)+LN(X-1)=2`, so h057's judge checks the domain itself, as eqcheck does.

§9, ruled:

1. The line goes to Michael as A318 (§12). Had he said no: letters cut first, then two bases, and log sums kept.
2. `ABS(X)=X` stays NOT_POLYNOMIAL.
3. PARTIAL on a radical: agreed, so long as a PARTIAL line lists only checked answers. h057 counts any wrong answer a
   line lists as WRONG.
4. h057 runs at 16,384 and 65,536 B. At 8,800, NO_ROOM counts as a refusal, and only a wrong answer counts against it.
5. Steps: BAD_ARG this unit.

For the build:

- (a) UNDECIDED is new to solve: docs/language.md says so, and abacus tells soroban at the repin so the calculator
  shows it.
- (b) Every typed divisor and every function's condition that holds a letter is a row at the answer.
  work/057-examples.txt shows `V=U×EXP(-T÷(R×C))` for T, the whole line.
- (c) `ABS(X)=EXP(B)` gets a clean form, and `EXP(X)=-EXP(Y)` is NO SOLUTION, not refused (§13).
- (d) §10's mutants, plus one that reads a candidate's sign from digits alone.

## 12. Michael's decisions (T99, 2026-12-17)

- **A317** (05:51:45Z), the five display items of §5: "All five as recommended". So each item's (A) stands.
- **A318** (05:51:58Z): "Raise it 30 KiB", recorded as abacus decision 107 (8988909). The line goes from 362,496 to
  393,216 B, so letters, log sums, two bases and the transcendental quadratic all stay in.

## 13. The prototype after the read

Item (c), done in the prototype, off the same base:

- The letters' perfect-power test (CAS 041's, `lq_nroot` and the quadratic's square root) now also takes a product of a
  number and powers of anything, each exponent a multiple of n. The quadratic and the even pure power take both signs
  of the root, so its sign doesn't matter there. `ABS(X)=EXP(B)` → `SOLVED: X=EXP(B); X=-EXP(B)`;
  `ABS(X-1)=EXP(B)` → `SOLVED: X=EXP(B)+1; X=-EXP(B)+1`. It also reaches CAS 041's own texts: `X^2=EXP(B)^2` printed
  `X=SQRT(EXP(B)^2); X=-SQRT(EXP(B)^2); EXP(B)^2≥0` in 1.22.0 and prints `X=EXP(B); X=-EXP(B)` now, and `X^3=EXP(B)^3`
  went from `X=(EXP(B)^3)^(1÷3); EXP(B)^3≥0` to `X=EXP(B)`. No line of the corpus, the docs or letter-values moves.
- A kernel value is dropped when a letter expression is never allowed there: t < 0 for every value of the letters, or
  t ≤ 0 where it must be > 0. The test is exact: a number, a positive function (EXP), an even power, a half power, and
  sums and products of those. When every value is dropped the line is `NO SOLUTION`: `EXP(X)=-EXP(Y)`,
  `EXP(X)=-B^2-1`, `ABS(X)=-2×EXP(B)` and `SQRT(X)=-EXP(B)` all print NO SOLUTION. Where some value of the letters
  does give an answer, the line still refuses: `ABS(X)=-B^2` has X=0 where B=0.
- The same test leaves out a row that always holds: `SQRT(X)=SQRT(B)` → `SOLVED: X=B; B≥0`, without `SQRT(B)≥0`.
- S3 text 365,508 B (+22,592 on 1.22.0; +893 for these fixes), 27,708 B under the new line. New frames: lq_froot 80,
  eq_lsgn 32.
- The checkers on it, as in §8: eqcheck 2,375 judged right, 25 refused, 0 wrong, 0 missed (seed 4), planted faults
  caught 201 of 201 and 200 of 201; lettercheck at 16,384 B 174 checked, 0 wrong, 0 missed, planted 90 of 90 each way.
  The make-check boundary is §8's, unchanged.


## 14. The build

Built on b40260f after h057 froze (abacus #25129, sha256 20929402…, 369 rows). The prototype's switches are gone (the
letters, log sums, two bases and the transcendental quadratic are all in, by A318), and its code is one block, marked
cold, after CAS 038's letters.

- **Moved lines.** `solve X^2÷X`, three times in the corpus and three under →DEC: `NOT_POLYNOMIAL` → `NO SOLUTION`
  (tests/golden/moved/cas-057.txt; putting each before back gives 1.22.0's files byte for byte). CAS 038's two rows with
  var in a denominator now answer (work/038-examples.txt Part 5), and work/005-examples.txt's V0021 (`X^2÷X`) moves
  with the corpus, noted in its header. CAS 041's `X^2=EXP(B)^2` and `X^3=EXP(B)^3` move as abacus accepted (#25129);
  neither is in the corpus.
- **The checkers in make check.** scripts/eq-check.py (§3's classes, 40 a class at seed 57, 16,384 B; each line again
  at 8,800 B, in DEG, under models 33 and STU and with the complex bit) and scripts/eq-letters.py (35 textbook formulas
  and 40 seeded, judged at random letters where the rows hold). Each refuses a planted answer added or dropped.
  scripts/matrix-asan.sh runs both under AddressSanitizer: clean, 1 min 41 s.
- **Steps.** scripts/ssteps-values.py checks that each of CAS 057's shapes is BAD_ARG under show steps (abacus's
  ruling 5), and fails if none is checked.
- **Docs.** docs/language.md's solve section; README (the solve row, what it doesn't do, the guarantee, the checks, the
  limits); casim.h's comments for NOT_POLYNOMIAL, UNDECIDED and solve's steps; work/057-examples.txt, 82 rows, 66 of
  them judged by the checkers' own evaluators. V=U×EXP(-T÷(R×C)) for T is
  `SOLVED: T=-C×R×LN(V÷U); C≠0; R≠0; U≠0; V÷U>0` (abacus's (b)).
- **Developer tests.** tests/solve_test.c pinned ten of these texts as NOT_POLYNOMIAL (CAS 005's refusals). Each now
  answers, checked by hand: `1÷X-2` X=1÷2, `SQRT(X)-2` and `X^0.5-2` X=4, `X^(-1)+1` X=-1, `(X^2-1)÷(X-1)` X=-1,
  `2^X-1` X=0, and NO SOLUTION for `X^2÷X` and `X^(-1)×X^2` (X=0 has no value), `LN(X)×0+X` (X=0, where LN has none)
  and `SQRT(X)^2+4` (X=-4, where SQRT has none).
- **make test:** exit 0, 9 min 7 s, peak RSS 324 MB.
- **Size.** S3 text 365,482 B, +22,566 over 1.22.0's 342,916 and 27,734 B under decision 107's 393,216 (the
  prototype p3 was 365,508; the switches' removal and lq_froot's move into lq_pow took 29, and the NO_ROOM fix below
  added 3).
- **Frames.** §7's "the build brings every accepted frame back" was wrong. On the S3 one frame moves, ls_solve 272 → 80
  (its tail is ls_poly now, 144), and none goes; the 54 new frames' largest are eq_plain 416, eq_tower 384 and eq_kern
  336. On the host three move, each smaller: lq_nroot 320 → 304, ls_solve 432 → 112, put_solution 160 → 144.
  tests/frames is re-recorded (653 frames, 54 new), for abacus's acceptance.
- **Arena.** At 16,384 B none of 800 seeded equations (work/057-eqcheck.py's eight classes, 100 a class) was
  NO_ROOM; at 8,800 B, 166 were, 70 of them with two square roots, and the most any needed was 11,370 B. abacus's
  controls need 6,408, 7,296 and 6,976 B, as in §7.
- **Device.** DEVICE PASS at 16,384 B (scripts/device.sh): 1,636 cases, each the host's text. The 20 new eq57 rows
  (scripts/measure.py) put the deepest CAS 057 stack at 5,312 B (`LN(LN(LN(LN(LN(X)))))=0`, the inverse five deep)
  and the slowest at 57 ms (`LN(X)+LN(X-1)=2`; a norm of degree 12 left PARTIAL, 51 ms). The worst stack is
  unchanged: 11,360 B masked on STU chain X^ 44 d, + 384 = 11,744 of 12,288.

### What the mutant screen found

The 22 new mutants and lq041-pow-row-off, re-anchored to lq_pow's new line, ran in four shards. The first screen left
three alive and showed two faults, one in the build and one in a checker:

- `eq057-order-digits` (the order read from digits alone): nothing reached two candidates the bound can't separate.
  `(2^X-3)×(4^X-9)=0` does. LN(3)÷LN(2) and LN(9)÷LN(4) are one root, and the build says UNDECIDED where the mutant
  prints it twice. It is a row now, with `(EXP(X)-3)×(EXP(2×X)-9)=0`, and docs/language.md names it.
- `eq057-froot-any` (a power not a multiple of n read as an n-th power): `X^2=EXP(B)^3` and `X^4=(B-1)^2` become
  NOT_NUMERIC under it. Both are rows now, and each prints as 1.22.0 does.
- `eq057-exp-zero` (EXP's t = 0 let through) is equivalent on everything reachable. The kernel divides out t's lowest
  power and canon folds a typed 0, so t is never exactly 0 at kn_back. A trap on that branch never fired over 6,035
  equations at 8,800 and 16,384 B (eq-check's classes at five seeds and eq-letters' formulas), while the same trap on
  the t < 0 branch fired on `EXP(X)=-1`. The test stays as a guard, and the mutant is dropped.
- The build's fault: at 8,800 B, `4^(X^2+2×X-5)=6` and two like it printed UNDECIDED where 16,384 answers. The arena
  had run out (s_eval set NO_ROOM), and eq_line wrote UNDECIDED over it. Nine sites in the block now keep an earlier
  status, as the rest already did; the line is NO_ROOM at 8,800 B (a row), and `eq057-room-undecided` puts the old
  line back. CAS 050's site in put_ineq (1.22.0 code) has the same shape: const_val can stop at the depth guard, which
  sets NO_ROOM, and the site then writes UNDECIDED. It is left for abacus, since h057 judges those lines old = new.
- The checker's fault: eq-check's bisection walked away from an end that was already 0, so a root on the grid whose
  float value isn't 0 (X=-1 in `X÷(X+3)+1÷(1+1÷(3×X))=1`) was never found, and the drop plant on that line passed. It
  returns that end now; the planted line is refused and the true one passes.
- `eq057-gcd-off`'s first form made eq_plain loop forever. mutants.py has no timeout, so its shard hung for 45 minutes
  before I found it; the mutant skips the gcd loop now. `eq057-sign-digits` didn't build at first (`m` unused under
  -Werror).

The rerun, all 23 from clean copies (4 shards, 24 minutes, sampled RSS peak 1.5 GB), caught 22. `eq057-every-off`
lived: EVERY X through the tower's identically-zero norm was never reached, since `1÷X=1÷X` gets there by the plain
path. `SQRT(X^2)=ABS(X)`, `ABS(X)^2=X^2` and `ABS(X-1)=ABS(1-X)` are EVERY X in the build and NOT_POLYNOMIAL under
it; they are rows now, and the mutant run again was caught by them. 23 of 23.

### For abacus

- The frames above (three host frames and one S3 frame move, each smaller).
- put_ineq's UNDECIDED over a depth-guard NO_ROOM (CAS 050, 1.22.0).
- Two rows that always hold are still printed, both outside what CAS 057 filters: CAS 041's `X^2=EXP(B)^3` keeps
  `EXP(B)^3≥0` (1.22.0's line), and `SQRT(X^2+2×X+1)=ABS(X+1)` is `EVERY X; 2×X+X^2+1≥0`, the typed SQRT's condition
  as canon expands it.
- UNDECIDED was already allowed for solve in docs/language.md (CAS 050, CAS 051), but no line of the 1.22.0 corpus or
  examples has it; CAS 057's are the first.

## 15. After the verdict on 337d1c1

abacus ran 337d1c1 against v1.22.0 (#25175): make check, the 21 test binaries and matrix-asan green; h057 1,476
records, 1,432 PASS, 36 REFUSED (NO_ROOM at 8,800, lawful), 8 WRONG; the older sets 459 moved, 441 of them refusals
now answered and each new answer right. NOT ACCEPTED on four findings. The frames were accepted, steps printing solve's
own status ruled lawful, and put_ineq's overwrite (CAS 050) goes to its own small unit.

- **1, an identity printed NO SOLUTION.** `(X^2-1)÷(X-1)=X+1` cleared to the zero polynomial, and eq_plain solved it
  as one with no roots. eq_plain now leaves a numerator that clears to 0 to eq_tree, whose tower reads it as EVERY X
  with the typed conditions: `EVERY X; X≠1`. Its siblings had the same hole, found by a new identity class in
  eq-check (below): `EXP(3×X+4)×EXP(X-3)=EXP(3×X+4+X-3)` gave NO SOLUTION, because a kernel coefficient that cancels
  to 0 was still counted, so the kernel's polynomial looked like A × t^0 with A "not 0". A coefficient that cancels is
  dropped now, and none left is EVERY X. A × t^k = 0 now prints no answer only where A is shown not 0 (a number by
  its exact sign, a letter expression positive or negative for every value), and a product's number factor is shown
  not 0 before the zero-product rule: `EXP(X)×EXP(1)-EXP(X+1)=0` and `LN(X)×(EXP(1)×EXP(-1)-1)=0`, 0 though canon
  can't show it, are UNDECIDED where they printed NO SOLUTION and `X=1`.
- **2, a missed shape.** kn_of read `LN(X)^(1÷2)` as an LN kernel with a half power, which no polynomial in t has. A
  function other than EXP and ALOG to a fractional power is now the root kernel of that function, and its inverse is
  solved again by the table: `SQRT(LN(X))=1` → `X=EXP(1)`, `SQRT(LOG(X))=1` → `X=10`, `SQRT(ABS(X))=2` →
  `X=-4; X=4`. A function beside its own root (`SQRT(LN(X))+LN(X)=6`) stays refused; docs/language.md names it.
- **3, rows dropped from 1.22.0's lines.** The always-true filter of §13 sat in ls_note, which CAS 040 and 041 share,
  so `X×C×D×(LN(EXP(A))-A+1)+5=π` lost `EXP(A)>0`. ls_note is 1.22.0's again, byte for byte. CAS 057's own row for t
  (EXP(Y)>0) is still left out where it always holds; the typed conditions print as CAS 040 prints them, so
  `LN(X)=A` is `X=EXP(A); EXP(A)>0` and `LOG(X)=A` is `X=ALOG(A); ALOG(A)>0`. Dropping those everywhere is the
  display question abacus holds for Michael.
- **4, room lost on 1.22.0's lines.** No NO_ROOM was hidden in 1.22.0. lq_froot built its product before knowing it
  would succeed, and lq_quad expanded −D twice; the four CAS 041 lines needed 608 to 736 B more. lq_froot now reads
  first and builds only a root it has found, and −D is expanded once: each needs what it did in 1.22.0 (8,248, 8,184,
  8,680, 8,328 B). A comparison of the least arena over all 358 solve inputs in the corpus and the examples that
  1.22.0 doesn't refuse as NOT_POLYNOMIAL or NOT_NUMERIC, 1.22.0 against this build, found one more:
  `SIN(X)+TAN(π÷2)=0` needed 2,944 B for its UNDEFINED, where 1.22.0 needs 816, because eq_run took its work space
  before canon refused. canon runs first now. The one input that needs more, `X^3=EXP(B)^3` (1,360 → 1,392), is
  the CAS 041 line abacus accepted as moved.
- **A fault of my own the verdict led to: the steps mark.** CAS 057 marked do_solve's first coefficient p = 57, q = 0
  for show steps, but CAS 038 marks q = 0 and leaves p as it was, so `57×A×X=1` lost its BOTH SIDES page (BAD_ARG).
  CAS 057's mark is q = −1 now, which no rational has, set by the caller after the answer, since CAS 038's tail sets
  q = 0 when it answers a CAS 057 line with letters. `57×A×X=1` has its page again; a row holds it.
- **The checkers.** eq-check gained a ninth class, identities: a quadratic typed expanded over one of its factors
  (canon can't fold it), with near misses beside, and roots, ABS and EXP identities. Its judge reads a line as wrong
  where L−R is 0 at every grid point with a value and the line isn't EVERY X, and its EVERY test is relative now (EXP
  of a large argument). Controls: NO SOLUTION and `X=0` planted on identities, and EVERY X planted on solved lines, all
  refused. On 337d1c1's binary it fails the identities abacus found, as it should.
- **Mutants.** Nine new: the identity in eq_plain, a cancelled coefficient, A unchecked, a number factor unchecked,
  the function root, ls_note's filter put back, lq_froot's room, the work space before canon, and the mark set early;
  eq057-steps-mark re-anchored to q = −1, lq041-pow-row-off to lq_pow's line. All 32 ran from clean copies in four
  shards (sampled RSS peak 1.8 GB): 31 caught. eq057-cancel-coef lived, since A's own check reads a single cancelled
  coefficient as 0; where the drop matters is the degree, and `EXP(X)×EXP(X)-EXP(2×X)+A×EXP(X)=B` (top coefficient
  cancelled, letters answered only when linear) is `SOLVED: X=LN(B÷A); A≠0; B÷A>0` in the build and NOT_POLYNOMIAL
  under it. It is a row now, and the mutant run again is caught by it: 32 of 32.
- **Cost.** S3 text 365,779 B, +297 over 337d1c1, 27,437 B under decision 107's line. Frames as accepted (S3 ls_solve
  272 → 80; host lq_nroot, ls_solve, put_solution smaller); the new lq_froot frame is 96 on the S3 (80 at 337d1c1).
- **Results.** make test exit 0 (9:12, peak 325 MB); matrix-asan clean (1:51, 322 MB); doc-examples 4,442 checks, 0
  failed, on the CLI and the value check's build, each row again with the series route compiled out; eq-check 360
  equations in 9 classes, 355 right, 5 refused, 220 of 220 planted lines caught; eq-letters 75 formulas, 71 right, 4
  refused, 60 of 60 caught. DEVICE PASS at 16,384 B: 1,636 cases, each the host's text; worst stack 11,360 masked + 384
  = 11,744 of 12,288, as before; CAS 057's deepest 5,312 B (LN five deep), its slowest 56.7 ms (the log sum).

## 16. After the verdict on 8651ba9

abacus ran 8651ba9 against v1.22.0 (#25194): make check, the 21 test binaries and matrix-asan green; h057 1,476
records, 1,436 PASS, 36 REFUSED (NO_ROOM at 8,800), 4 WRONG; h057b (348 records) 334 PASS, 2 REFUSED, 12 WRONG on 3
rows; the older sets 438 moved, each a 1.22.0 refusal now answered, and round 1's 21 moves on 1.22.0's lines gone.
NOT ACCEPTED on one wrong status and one display item; abacus took two of h057b's rows as its own (`SQRT(LN(X))=LN(X)`
is two kernels, §1; `SQRT(X)=X^2+1` with the complex bit prints what it prints without it, below).

- **1, `EXP(X)×EXP(-X)=1` was UNDEFINED.** eq_kern merges a product's exponentials into one kernel, adding their
  exponents; here they add to 0, and the EXPO branch divided by that exponent. A product whose kernels cancel is now a
  number in the term's coefficient, and where no kernel is left, L−R is a number: 0 is EVERY X, any other number NO
  SOLUTION (`EXP(X)×EXP(-X)=2`, UNDEFINED before too), a sign it can't show UNDECIDED, and one with a letter is refused
  (`EXP(X)×EXP(-X)=A`, NOT_POLYNOMIAL, as in 1.22.0). `EXP(X+1)×EXP(-X)=EXP(1)` and `3^X×3^(-X)=1` are EVERY X;
  `EXP(X)×EXP(-X)+EXP(X)=3` is `X=LN(2)`.
- **2, rows that always hold on CAS 057's lines.** Ruled: 1.22.0's lines keep their bytes (ls_note as 1.22.0 has it),
  and lines new in CAS 057 leave the always-true row out, as round 1 did. The row set CAS 057 hands down (cdset)
  carries a flag in its padding, set only by eq_run, and ls_note leaves out a > or ≥ row that always holds where the
  flag is set. A flag in ctx was tried first: it fits ctx's tail padding on the host but not on the S3, where it grew
  ctx and eight frames that hold one by 16 B; cdset has two bytes of padding on both. `LOG(X)=A` is `SOLVED:
  X=ALOG(A)` and `LN(X)=A` is `SOLVED: X=EXP(A)` again, while Q0154 keeps `EXP(A)>0`. Over all 131 example rows,
  337d1c1 (round 1) against this build, 31 differ, each a fix of rounds 1 to 3 or a 1.22.0 line kept.
- **4, asked:** at --arena 16384 --model STU, `SQRT(X)=X^2+1` and `(2×X-3)^4+X^2÷X` both print `PARTIAL, DEGREE 4
  LEFT`, with the complex bit and without.
- **Mutants.** Three new: the cancelled kernel, the constant's sign, and the flag unset. CAS 057's 34
  and lq041-pow-row-off ran from clean copies in four shards (sampled RSS peak 1.8 GB): 35 caught.
- **Cost.** S3 text 366,230 B (+451 over 8651ba9), 26,986 B under decision 107's line. S3 frames: eq_kern 336 → 352
  (new in CAS 057), the rest as accepted. Host: ls_note 288 → 272.
- **Results.** make test exit 0 (9:27, peak 325 MB); matrix-asan clean (1:55, 322 MB); doc-examples 4,451 checks, 0
  failed, on the CLI and the value check's build, each row again with the series route compiled out; eq-check 360
  equations, 0 failed; eq-letters 75 formulas, 0 failed. The least arena over the 358 solve inputs is 1.22.0's but for
  `X^3=EXP(B)^3`, as in §15. DEVICE PASS at 16,384 B: 1,636 cases, each the host's text; worst stack 11,744 of
  12,288, as before; CAS 057's deepest 5,392 B (LN five deep, 5,312 at 8651ba9), its slowest 56.7 ms (the log sum).
