# Casimir's input language

What Casimir reads and writes, for someone who has never seen the calculator it was written for. It describes the
library as it is. The rules come from the work units (work/) and docs/canonical-form.md, and nothing new is decided
here. Every example in the tables is a command line and the exact text it prints, and `make check` runs them all
again (scripts/doc-examples.py).

## The text

An expression is UTF-8 text in the calculator's notation:

| Write | For | Not |
|---|---|---|
| `×` (U+00D7), `÷` (U+00F7) | times, divide | `*`, `/` (SYNTAX) |
| `+`, `-`, `^` | plus, minus (and negation), power | `−` (U+2212) |
| `A` to `Z` | variables, one letter each | lower case, longer names |
| `π` (U+03C0) | pi | `pi` |
| `2`, `0.25`, `1.5E-3`, `1.2.3` | numbers: decimals, `E` for ×10^, and a.b.c for the fraction a + b÷c | `2E`, `#1F` (based numbers) |
| `SIN(X)` | a function, its argument in parentheses | `SIN X`, `sin(X)` |
| `L=R` | an equation (one `=`) | |
| `2×X` | a product, written out | `2X`: implied products are not read |

Numbers are exact rationals: `0.1` is 1/10, and `0.1+0.2` is `0.3`. A number that cannot be held exactly (more than
18 digits, or a sum or product past 2^62) is kept as typed and is not folded.

**Functions Casimir knows mathematically:** `LN`, `LOG` (base 10), `EXP`, `ALOG` (10^x), `SQ` (x^2), `SQRT`, `INV`
(1/x), `ABS`, `SIN`, `COS`, `TAN`, `ASIN`, `ACOS`, `ATAN`, `SINH`, `COSH`, `TANH`, `ASINH`, `ACOSH`, `ATANH`.

**The calculator's other names** are opaque. simplify, expand, collect and subst keep them, simplify their
arguments and collect like terms (`X!+X!` is `2×X!`). derive refuses them by name with NOT_DIFFERENTIABLE. They include
`IP`, `FP`, `RND`, `INTG`, `SGN`, `IDIV`, `RMDR`, `XROOT`, `nCr`, `nPr`, `%`, `%CHG`, the unit conversions (`→KM`
and the like), the statistics names, `!` (factorial, postfix), and the draws `RAND` and `SEED`, which are never
merged, cancelled or reordered (`RAND+RAND` stays). Complex literals, based numbers and vectors are refused.

A SYNTAX status puts the offset of the first error in out, counted in characters from 0.

## The models: how powers chain

The calculator types an equation in one of three models, and Casimir reads each text in the model it was typed in
(casim_req's `model`; the CLI's `--model`):

- **35** (the default) and **33** group `^` left to right, and a minus that starts an exponent binds to the next
  number: `2^3^2` is (2^3)^2 = 64, and `2^-3^2` is (2^-3)^2.
- **STU** groups `^` right to left, and a minus that starts an exponent covers the chain after it: `2^3^2` is
  2^(3^2) = 512, and `2^-3^2` is 2^-(3^2).

The output reads the same in every model. Each chain of powers carries its parentheses, `(a^b)^c` or `a^(b^c)`, and
each product its `×`.

| Command | Prints |
|---|---|
| `casim --model 35 simplify "2^3^2" RAD` | `64` |
| `casim --model STU simplify "2^3^2" RAD` | `512` |

## The angle modes

`RAD`, `DEG` or `GRAD` (CASIM_RAD, CASIM_DEG, CASIM_GRAD). The mode matters where angles do:
- derivatives and integrals of SIN, COS and TAN carry the mode's factor (π÷180 in DEG, π÷200 in GRAD);
- exact values: `SIN(30)` is `0.5` in DEG, and `SIN(π÷6)` is `0.5` in RAD;
- the inverses return their principal angle in the mode.

## The operations

Each operation is one call: `casim_run` with the operation in the request (casim.h), or one function per operation.
Its answer goes in `out` with a status. Every operation also returns:
- SYNTAX for text it cannot read;
- NO_ROOM when the arena runs out, or when nesting passes the depth guard (44 levels);
- BAD_ARG for a variable, angle or model out of range.

The statuses particular to each operation are listed under it.

The command line, `build/casim`, prints the answer, or the status and what it reports, and exits 0 for OK, 1 for a
status and 2 for a usage error. The examples below are its commands.

### derive: the derivative in a variable

An expression gives its derivative, `L=R` gives `L'=R'`, simplified. Statuses: NOT_DIFFERENTIABLE (out: the name it
refused).

| Command | Prints |
|---|---|
| `casim derive "X^2×SIN(X)" X RAD` | `2×X×SIN(X)+X^2×COS(X)` |
| `casim derive "SIN(X)" X DEG` | `π×COS(X)÷180` |
| `casim derive "X=Y^2" Y RAD` | `0=2×Y` |
| `casim derive "IP(X)×X" X RAD` | `NOT_DIFFERENTIABLE IP` |
| `casim derive "2×" X RAD` | `SYNTAX 2` |

### simplify: the canonical form

One text for each expression, with the same value wherever the input is defined (docs/canonical-form.md). It does
these things:
- collects like terms;
- folds numbers exactly;
- makes a sum that is a factor primitive (`(2×X+2)×Y` is `2×Y×(X+1)`);
- evaluates exact constants: SIN, COS and TAN at multiples of π/6 and π/4, their inverses, LN(1), EXP(0), LOG of a
  power of 10 and perfect powers;
- prints a number it makes as a fraction (CAS 019, below: `X^4÷4`, not `0.25×X^4`), and a number from a typed decimal
  as a decimal where it ends (`0.5×X`);
- prints a product with π in its numerator with its coefficient as a fraction (`π÷4`, also from a typed `0.25×π`); a
  typed decimal under a ÷ or a root stays one (`0.5÷π`);
- combines the logs of positive numbers in a sum: LN with LN and LOG with LOG, when their coefficients have one
  denominator, the coefficients' gcd outside (`2×LN(2)+2×LN(3)` is `2×LN(6)`), and LN(1÷m) is -LN(m). Coefficients
  with different denominators stay apart, and so do logs of letters: `LN(X)+LN(Y)` is not `LN(X×Y)`, which is
  defined where X and Y are both negative.

It never expands, factors or applies trigonometric identities. Statuses: UNDEFINED (an exact 0 under a negative
power, or a pole: the expression has no value).

**Poles (CAS 016).** A function at a pole has no value, in every op, as 1÷0 has none: TAN where COS is 0 (π÷2 and its
odd multiples in RAD, 90 and 270 in DEG, 100 and 300 in GRAD), LN and LOG of 0, ATANH of 1 and -1. simplify, expand,
subst, derive, integrate, collect, solve, factor and the rest answer UNDEFINED there. TAN(90) in RAD is no pole and is
kept. A function outside its real domain where it has a complex value is kept as typed, for the calculator to value:
LN(-1), ASIN(2), SQRT(-4), (-8)^(1÷3), ACOSH(0). So that a pole behind them is seen, SINH, TANH, ASINH and ATANH of 0 are
0, COSH(0) and ALOG(0) are 1, and ACOSH(1) is 0: LN(SINH(0)) is UNDEFINED. In solve and factor a pole decides wherever
it is: SIN(X)+TAN(π÷2)=0 is UNDEFINED. A known difference: there a division by 0 (X÷0, 1÷0+X) is still NOT_NUMERIC, the
one place a ÷0 isn't UNDEFINED. CAS 038 kept it for a text with no letter and no π, which reads as before; with one,
the text is read as typed and a ÷0 is UNDEFINED (X÷0=π).

| Command | Prints |
|---|---|
| `casim simplify "2×X+3×X-X×X^2" RAD` | `5×X-X^3` |
| `casim simplify "(2×X+2)×Y" RAD` | `2×Y×(X+1)` |
| `casim simplify "0.1+0.2+1÷3" RAD` | `19÷30` |
| `casim simplify "LN(EXP(X))+X^(1÷2)" RAD` | `X+SQRT(X)` |
| `casim simplify "SIN(30)+COS(45)" DEG` | `SQRT(2)÷2+1÷2` |
| `casim simplify "ATAN(1)+ACOS(-0.5)" RAD` | `11×π÷12` |
| `casim simplify "LN(6)-LN(2)" RAD` | `LN(3)` |
| `casim simplify "3×LN(2)-LN(4)" RAD` | `LN(2)` |
| `casim simplify "4×LN(2)+6×LN(3)" RAD` | `2×LN(108)` |
| `casim simplify "2×LN(2)+2×LN(3)+LOG(20)-LOG(2)" RAD` | `2×LN(6)+1` |
| `casim simplify "LN(0.5)+LN(X)+LN(Y)" RAD` | `LN(X)+LN(Y)-LN(2)` |
| `casim simplify "LN(8)+LN(4)÷3" RAD` | `LN(4)÷3+LN(8)` |
| `casim simplify "1÷COS(π÷2)" RAD` | `UNDEFINED` |
| `casim simplify "TAN(π÷2)" RAD` | `UNDEFINED` |
| `casim simplify "TAN(90)" DEG` | `UNDEFINED` |
| `casim simplify "LN(0)" RAD` | `UNDEFINED` |
| `casim simplify "LN(-1)" RAD` | `LN(-1)` |

### expand, collect, subst

- **expand** distributes `×` over `+` and raises sums to whole powers, at every depth. A sum in a denominator stays,
  with its inside expanded.
- **collect** writes the expression as Σ c×var^k in descending k, with the terms where var is not a whole power after
  them.
- **subst** replaces every var with a second text, as if it were in parentheses, then simplifies.

Statuses: TOO_LONG (the answer is past 191 bytes; expand stops before building more than 64 terms).

| Command | Prints |
|---|---|
| `casim expand "(X+1)^3" RAD` | `3×X+3×X^2+X^3+1` |
| `casim expand "(X+1)÷(X×Y)" RAD` | `1÷Y+1÷X÷Y` |
| `casim expand "(X+Y+Z+1)^9" RAD` | `TOO_LONG` |
| `casim collect "A×X+B×X^2+C×X+SIN(X)" X RAD` | `B×X^2+(A+C)×X+SIN(X)` |
| `casim subst "X^2+X" X "Y+1" RAD` | `Y+(Y+1)^2+1` |

### solve: real roots of an equation

`L=R` is read as L−R=0, and an expression as expr=0. The polynomial is read as typed; a text that isn't one, with var in
a denominator, under a root, in ABS or in EXP, ALOG, LN, LOG or a base power, is read again (CAS 057, below). The
coefficients must be exact rationals, except where letters are coefficients (below). out is one line, its result first:
- SOLVED: every root, each found by exact division, with any multiplicity above 1 as (MULT k);
- PARTIAL, DEGREE n LEFT: a factor of degree 3 or more is left, with the roots found so far;
- NO REAL ROOTS, NO SOLUTION (for a nonzero constant), or EVERY X (for 0).

**Complex roots** (CAS 020): `CASIM_COMPLEX` OR'd into the angle (the CLI's `--complex`, the JS wrapper's `complex`)
gives each quadratic factor with no real root its conjugate pair, as `(A±B×SQRT(r)×0i1)÷D` with the real roots' own
omissions. i is spelled `0i1`, the core's complex literal, because a bare `i` in an equation is a variable. The pairs
come after the real roots, each pair's negative imaginary part first, ordered by real part and then by |imaginary
part|. Only solve and its steps read the bit, and not in model 33, whose equations have no complex numbers; →DEC
leaves a root's text as it is.

**Roots left out** (CAS 028): without the bit, and always in model 33, the roots it would print are counted after
SOLVED's or PARTIAL's status as `, n CPLX`, n with their multiplicities: `(X-2)×(X^2+1)` is `SOLVED, 2 CPLX: X=2`.
n counts only the roots factoring finds, the quadratic factors with no real root. A factor of degree 3 or more left
whole adds none, so `X^3-2×X-5` is `PARTIAL, DEGREE 3 LEFT`, with no note. NO REAL ROOTS says it already and has none.
A pure power x^n = c (CAS 041), n ≥ 3 and c a number, has at most two real roots and solve gives them all, so it is
SOLVED with n less its real roots as the note: X^3=2 is `SOLVED, 2 CPLX: X=2^(1÷3)`, c's numerator and denominator
each taken out as a power where they are one (X^9=8 is `SOLVED, 8 CPLX: X=2^(1÷3)`), the roots factoring finds printed
as it prints them (X^6=8 is `SOLVED, 4 CPLX: X=-SQRT(2); X=SQRT(2)`), and an even n with c < 0 NO REAL ROOTS (X^4+1).
Where
the note would take the line past 191 bytes, the line is printed without it.
With the bit (CAS 043, work/043-complex-pure-powers.md), x^n = c gives every root where the line holds them: the real
ones as above, then each conjugate pair, minus first, going round by angle θ = (2k+[c<0])÷n of a half turn, each
ρ×(A±B×0i1)÷D with ρ = |c|^(1÷n) and COS(θ) = A÷D, SIN(θ) = B÷D the exact-value table's values over their common
denominator (a number ρ folded in, ρ and D left out where they are 1). An angle the table doesn't hold keeps the cosine
form, ρ×(COS(θ)±SIN(θ)×0i1). Each root is read back before it prints, its n-th power against c within a relative
1E-24. Where every root doesn't fit the line, it prints the line without the bit, every real root and the complex
count. A line the bit already printed whole keeps it, and steps' PURE POWER page has the answer's roots.

**Biquadratics** (CAS 051, work/051-biquadratics.md): where factoring leaves a×X^4+b×X^2+c whole (a, b, c and
b²−4×a×c not 0), and the polynomial as typed isn't a pure power (above), its roots come from X^2 = Y, Y by the formula,
written as solve writes a quadratic's roots. A real Y > 0 gives ±SQRT(Y): X^4-4×X^2+2 is `X=-SQRT(2+SQRT(2));
X=-SQRT(2-SQRT(2)); X=SQRT(2-SQRT(2)); X=SQRT(2+SQRT(2))`. Where a×c is a square, the root sign comes out (√Y = √s ± √t,
s and t rational): X^4-10×X^2+1 is `X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)`. A
Y < 0 gives two imaginary roots and a complex pair of Y four complex ones, printed with the bit and counted without it
(X^4-2×X^2-1 is `SOLVED, 2 CPLX: X=-SQRT(1+SQRT(2)); X=SQRT(1+SQRT(2))`); a complex Y's roots print only where a×c is
a square (with the bit, X^4-X^2+1 is `X=(-SQRT(3)-0i1)÷2; X=(-SQRT(3)+0i1)÷2; X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2`),
and otherwise the line with the bit stays `PARTIAL, DEGREE 4 LEFT`. Each root is read back before it prints, a×z^4+b×z^2+c
against 0 within 1E-24 of its terms, and the roots take their places among the other factors' in the order above, one
beside another factor's past 8 times their error bounds, else UNDECIDED. A relation reads them too, and steps gives a
BIQUADRATIC page, X^2's two values, before ANSWER.

**Letters as coefficients** (CAS 038): an equation linear in var whose coefficients hold another letter or π, as
typed, is solved for var. L−R is read as a×var+b, a and b free of var, and var=−b÷a prints as canon prints it once
putting it back into L−R gives 0: V=I×R for R is `R=V÷I; I≠0`. Its rows are where the answer holds, as a sum's are:
- a≠0, read as a divisor is: each letter factor, LN(u)'s u≠1, and none for a factor never 0 (EXP, a number);
- each condition of the typed text (CAS 035) at the answer: u≠0, u>0, u≥0 (SQRT), u≥1 (ACOSH), LN's u≠1 and TAN's
  COS(u)≠0, each solved for its letter where it is linear in one (`A≥0`, `ABS(A)≥1`). u≠0 and u≥0 on one u are u>0.
A condition with no letter that fails is UNDEFINED, as a ÷0 is. The text is canon's, not always the one a student
writes: (X+A)÷B=C is `X=B×(C-A÷B); B≠0`. A text with neither a letter nor π is read as before, so SIN(1)×X=1 is still
NOT_NUMERIC. Show steps pages these as it pages a linear equation (below).

A coefficient a that canon doesn't see is 0 (CAS 040) is read at six fixed points, each letter its own value, by the
bound every printed sign rests on (CAS 022 rule 8). Shown not 0 at a point, a answers as above. Read 0 at each point
where it has a value, and not 0 at none, it is refused NOT_NUMERIC, as a 0 canon sees is (A×X−A×X=1), and never taken
as 0 from its digits: (SIN(A)^2+COS(A)^2−1)×X=1 is NOT_NUMERIC. A coefficient no point reads (IP, FP, a function in an
exponent, or a domain holding no point) answers as above. work/cas040.md names the rows refused though not 0.

An equation of degree 2 in var, letters as coefficients (CAS 041), is solved by the formula with D = b²−4×a×k. Where
D is the square of a polynomial in the letters, its roots print with no root sign and no D row: X^2−(A+B)×X+A×B=0 is
`X=A; X=B`, and a D of 0 is one root, MULT 2. Else D's square content comes out of the root (X^2=8×A is
`X=-2×SQRT(2×A); X=2×SQRT(2×A); A≥0`), and the row is on the radicand printed. A pure power a×var^n+k, n from 3 to 12,
is r^(1÷n) with r = −k÷a, ± for an even n, with r≥0; for an odd n an exact root of a monomial (X^5=32×A^5 is `X=2×A`)
needs no row, and otherwise r < 0 has a real root this answer doesn't give (V<0 in V=4÷3×π×R^3). Where the letters
cancel, so r is a number, the roots and the complex count are a numeric pure power's (below) with a's rows:
(-B)×X^9+(-B)=0 is `SOLVED, 8 CPLX: X=-1; B≠0`. Each root is put back
before it prints, the two in canon's order. A D that is a number below 0 is NO REAL ROOTS with a's rows.
A D or r that is no number but holds no letter (-π, or -LN(2)) has no row, so its sign is read (CAS 070,
work/070-status.md). Below 0 the line is NO REAL ROOTS too: X^2=-π, X^2+X+π=0, X^4=-π. For an odd n the real root is
printed with the minus outside: X^3=-π is `SOLVED: X=-π^(1÷3)`. Where the sign isn't shown, the line is NOT_NUMERIC.
With the complex bit on, such a line prints its roots with the minus inside (X^2=-π is
`SOLVED: X=SQRT(-π); X=-SQRT(-π)`), only two of them where an even n is above 2; an odd n prints the real root alone.
An answer is
printed only where its rows all hold at once at one witness point (CAS 040's six and sixteen more of every sign
pattern), each surely by the bound; otherwise it is NOT_NUMERIC, as X^2+1+A^2=0 is. A row drops a constant factor
above 0 and π's powers (V≥0, not 3×V÷4÷π≥0). Show steps has no page for these (BAD_ARG).

**Inequalities** (CAS 050, work/050-inequalities.md): one relation, `<`, `>`, `≤` or `≥` (<= and >= read the same),
in place of = gives the set of var where it holds, read as L−R op 0 with L−R a polynomial as above, its coefficients
numbers only: a letter or π is NOT_NUMERIC, since its sign would split the answer into cases. The set is the sign of
L−R between its real roots, the roots exactly as an equation's: positive right of the largest when the lead is, and
turning at each root of odd multiplicity. It prints as relations, ascending, `; ` between pieces (Michael's choice,
A206; the calculator gives each piece a row): X^2-3×X+2≥0 is `SOLVED: X≤1; X≥2`, a root alone is `X=0`, and a root
of even multiplicity is a gap for < and > ((X-1)^2>0 is `SOLVED: X<1; X>1`). The empty set is NO SOLUTION, every real
EVERY X, and a factor of degree 3 or more left unsolved is `PARTIAL, DEGREE 3 LEFT` with no set, since no piece of it
is known; a whole pure power gives its roots as above (X^3<2 is `SOLVED: X<2^(1÷3)`). The complex bit doesn't
apply. The roots are ordered exactly, or by value past 8 times their error bounds (CAS 022's test), and each
interval's sign is checked at a point inside it the same way; where either isn't decided the answer is UNDECIDED.
A chain (1<X<2) is SYNTAX, as two = are, and so is a relation in any other operation; show steps has no page for
one (BAD_ARG).

**The equations solve used to refuse** (CAS 057, work/057-equations.md). Where the text isn't a polynomial in var, L−R
is read canonically, so SQRT(X)^2 is X and u^0 is 1 for every u, 0 too ((X^2+1)^0=1 is `EVERY X`). The typed text
gives the conditions, each side of the = (CAS 035: each divisor ≠ 0, LN's and LOG's argument > 0, SQRT's ≥ 0, a
fractional power's base ≥ 0). An answer prints only where the typed text has a value. The shapes it reads:
- var only through + − × ÷ and whole powers: cleared to one polynomial, each factor it shares with a typed divisor taken
  out exactly, then solved as above, MULT, the CPLX note and the complex bit included. 1÷X+1÷(X-1)=2 is
  `SOLVED: X=(2-SQRT(2))÷2; X=(2+SQRT(2))÷2`, and X÷(X-2)=2÷(X-2) is NO SOLUTION (2 has no value there).
- at most two square roots, ABS(u) counting as SQRT(u^2) and u^(k÷2) as a power of one, nested or not: L−R times its
  conjugates is a polynomial whose real roots are the candidates, and each is kept only where L−R is shown to be 0
  there exactly, dropped only where it is shown not 0. SQRT(X+3)=X-3 is `SOLVED: X=6` (1 is dropped: SQRT(4) isn't
  −2), and ABS(2×X-1)=5 is `SOLVED: X=-2; X=3`. A dropped candidate isn't printed (Michael's A317). A conjugate can be
  0 at a candidate where the typed text has a value (X=1 in 1÷(SQRT(X)+1)=1÷2, whose conjugate is SQRT(X)-1). There the
  text itself is read at the candidate, each typed divisor by itself (CAS 069, work/069-status.md): that line is
  `SOLVED: X=1`, and (X-1)÷((SQRT(X)+1)×(SQRT(X+3)-2))=0 is `NO SOLUTION`, its divisor being 0 at 1. Where the text can't be
  decided so, the line is UNDECIDED, and with the complex bit a complex candidate is counted left.
- one function t of var, EXP, ALOG, a base power b^u (b a positive number), LN, LOG, ABS or u^(p÷q), L−R a polynomial
  in t: each root of it is put back through the function's inverse, where the inverse has a value (EXP's needs t > 0),
  and u = that value is solved again by these rules, at most six deep. EXP(2×X)-3×EXP(X)+2=0 is
  `SOLVED: X=0; X=LN(2)`, and u may be a function itself (SQRT(LN(X))=1 is `SOLVED: X=EXP(1)`). A sum of logs is
  one log of a product (LN(X)+LN(X-1)=LN(2) is `SOLVED: X=2`), and two unlike bases with no other term are solved by
  logs (2^(X+1)=3^X is `SOLVED: X=-LN(2)÷LN(2÷3)`). Where the polynomial in t has degree 3 or more and is left whole,
  its roots are counted exactly where t can be (CAS 059 to 063): an exponential's t above 0, a root's or ABS's t at 0
  or above (under the complex bit, only an ABS line's, over every real t, at an even degree). With none there, the
  line is NO SOLUTION (EXP(3×X)+EXP(X)+1=0 and X×SQRT(X)+SQRT(X)+1=0, each t^3+t+1, whose one real root is below 0),
  and with one it stays PARTIAL. A root's or ABS's t = 0 is solved apart (u = 0), so X^2+X×SQRT(X)+SQRT(X)=0 is
  `PARTIAL, DEGREE 3 LEFT: X=0`. Whole powers of u beside its root or ABS are read in t too, where u is a polynomial
  over the rationals and the rest is one in u (CAS 064): SQRT(X-1)^3+SQRT(X-1)^2+1=0 is `NO SOLUTION`, read as
  t^3+t^2+1 in t = SQRT(X-1). Beside ABS(u) only u's even powers are read (u itself is ±t), and only without the
  complex bit.
- a product is 0 where a factor is: X×LN(X)=0 is `SOLVED: X=1`.
An exponential's answer is LN over LN in its base as typed, exact where it is a rational and LOG for base 10: 4^X=5
is `X=LN(5)÷LN(4)`, 2^X=8 is `X=3` and 10^X=5 is `X=LOG(5)`. Where nothing solves, it is NO SOLUTION (SQRT(X)=-2,
EXP(X)=-1); where every X with a value solves it, EVERY X with the typed conditions as rows (1÷X=1÷X is
`EVERY X; X≠0`, (X^2-1)÷(X-1)=X+1 is `EVERY X; X≠1` and EXP(X)×EXP(-X)=1 is `EVERY X`). A number in the
equation that is 0 but not shown 0 makes the line UNDECIDED, as it would hide an identity: EXP(X)×EXP(1)-EXP(X+1)=0.
A typed power u^v with X in it, where v holds a letter, has its answer only where u is shown above 0 (CAS 072): 2^X=2^X is
`EVERY X`, but X^X=X^X and X+0^X=0^X-1 are refused, as no row can say where X^X has a value. So is a v that is whole but
not shown to be: X+X^(LN(8)÷LN(2))=X^(LN(8)÷LN(2))-1. Under the bit a number
u below 0 is allowed too. Where v is a constant, π or SQRT(2), u^v is read as X^0.5 is: X+X^π=X^π-1 is `NO SOLUTION`, and
X=X+X^π-X^π is `EVERY X; X≥0`. X+A^B=A^B+1 is `SOLVED: X=1`, without a word on A^B.
MULT is printed for a rational equation's roots only. The complex bit reaches the rational shape and, since CAS 062
(work/062-status.md), the LN, LOG and SQRT lines: there the same polynomial's complex roots are candidates too, and
every candidate, real or complex, is kept only where the typed line holds on the principal branch, each LN or LOG
argument nonzero with their Args (in (−π, π]) adding up as the line says, and a SQRT equal to the root whose real part
is above 0, or 0 with the imaginary part 0 or above. With the bit, LN(X^2+1)=LN(X) is
`SOLVED: X=(1-SQRT(3)×0i1)÷2; X=(1+SQRT(3)×0i1)÷2`, LN(X)=LN(X^2-2) is `SOLVED: X=-1; X=2` (LN(-1) on both sides),
and 2×LN(X)=LN(2×X^2+1) is `SOLVED: X=0i1` (at -i the Args add to -π). A candidate it can't decide (most lines with
two square roots, a biquadratic's roots, a SQRT kernel's complex t) leaves the line PARTIAL, and no count of real
roots makes NO SOLUTION there; a LN or LOG kernel's complex t is counted left too (LN(X)^2+1=0 is
`PARTIAL, DEGREE 2 LEFT`: X = EXP(±i) has no text yet), and so is a root kernel's (CAS 064): t = s^n with s a
principal root of u, and each s of s^n = t that isn't real but lies in a principal root's range is left
(X^(3÷2)+9=0 is `PARTIAL, DEGREE 2 LEFT`: X = 9^(2÷3)×EXP(±2×π×i÷3)). The count is of the values s, not of X:
(X^2-3)^(5÷2)=1 is `PARTIAL, DEGREE 2 LEFT: X=-2; X=2`, and the 2 left hold 4 more X. An s on the range's end, where u
is a negative real, is solved (3×X^(2÷3)+4×X^(-1÷3)=0 is `SOLVED: X=-4÷3`). SQRT(X)=-2 is NO SOLUTION either way. ABS stays
real: its own complex answers aren't searched; an exponential gives them as families (below). A polynomial factor
beside either keeps its complex roots (CAS 065, work/065-status.md), typed as a product or not:
(EXP(X)-2)×(ABS(X)-1)×(X^2+1)=0 is `SOLVED: X=-1; X=LN(2); X=1; X=-0i1; X=0i1` and X^2×EXP(X)+EXP(X)=0 is
`SOLVED: X=-0i1; X=0i1`. The typed conditions are read at each complex root, with ABS(u) the
exact modulus of its u: (X^2+4)÷(ABS(X)-1)=0 is `SOLVED: X=-2×0i1; X=2×0i1`, and (X^2+1)÷(ABS(X)-1)=0 is
NO SOLUTION, as ABS(0i1) is 1. An EXP is read there too (CAS 066): (X^2+1)÷(EXP(X)-1)=0 is `SOLVED: X=-0i1; X=0i1`.
A root where a condition can't be decided is counted left, and so are a SQRT factor's multiplied
through an ABS (SQRT(X^2+X+5)×ABS(X)-2×ABS(X)=0 is `PARTIAL, DEGREE 2 LEFT: X=0`). Since CAS 067
(work/067-status.md), with the bit:
- a typed divisor is read at a real root too as the complex number it is there, LN(-3) being LN(3)+πi: (X+3)÷(LN(X)-2)=0
  is `SOLVED: X=-3`, and SQRT(X)×ABS(X)-3×SQRT(X)=0 has X=-3 beside X=0 and X=3;
- ABS(u)=0 is u=0 with u's complex roots, inside a power, a root or an EXP and in a sum of them too: ABS(X^2+1)=0 is
  `SOLVED: X=-0i1; X=0i1`. ABS's other complex answers aren't searched (the line above leaves out X=±3×0i1).
  An ABS(u) that isn't 0, with a root, LN or LOG of X in u, is refused, NOT_POLYNOMIAL (work/066b-status.md): u isn't real at
  every real X, and real answers would be lost. ABS(SQRT(X))=2 holds at X=4 and at X=-4; with the bit off it is
  `SOLVED: X=4`. A line whose u is real after all, such as ABS(SQRT(X^2+1))=2, is refused too;
- EVERY X is printed where it holds at every complex X its rows allow. A row a×X+b>0 or a×X+b≥0, with a shown not to
  be 0, makes X real (LN(X)+LN(X)=2×LN(X) is `EVERY X; X>0`). With the bit such rows say where the line is shown to
  hold, not everywhere it does: that line also holds at X=-2. Without one, the line may hold no ABS, an EXP, ALOG or
  b^v only of a rational v and with b > 0, and LN, LOG and square roots of one rational u only, u with no repeated factor
  under a root. Any other line is refused, a true one too (ABS(X-1)=ABS(1-X));
- such a line names the complex X where a divisor, or the argument of a LN or LOG, is 0: (X^2+1)÷(X^2+1)=1 is
  `EVERY X; X^2+1≠0`, and X÷(X^4-1)=X÷(X^4-1) is `EVERY X; X^4-1≠0`, as X≠-1; X≠1 would leave out X=±0i1.

Since CAS 066 (work/066-status.md), with the bit, an exponential's answers are printed as families, one X for each whole
number K, real or negative t alike: EXP(X)=2 is `SOLVED: X=LN(2)+2×K×π×0i1; K INTEGER`, EXP(X)=-1 is
`SOLVED: X=(π+2×K×π)×0i1; K INTEGER` and 2^X=8 is `SOLVED: X=3+2×K×π÷LN(2)×0i1; K INTEGER`.
- **The last row, K INTEGER, isn't an answer.** It is there whenever a row holds K, on a PARTIAL line too, and only
  then. A program that reads the X= rows must stop before it. Solving for K itself, the letter is N.
- The real answer is the family's X at K = 0, where there is one, and isn't printed apart. The families stand among the
  real answers by their real parts, then by the imaginary part at K = 0; the other complex roots come after:
  (EXP(X)-2)×(X-1)×(X^2+1)=0 is `SOLVED: X=LN(2)+2×K×π×0i1; X=1; X=-0i1; X=0i1; K INTEGER`.
- Two rows can share an X: (2^X-1)×(EXP(X)-1)=0 is `SOLVED: X=2×K×π×0i1; X=2×K×π÷LN(2)×0i1; K INTEGER`, with X=0 in both.
  A row shown to lie inside another isn't printed: (EXP(X)-1)×X=0 is `SOLVED: X=2×K×π×0i1; K INTEGER`.
- A complex value t = z has X = LN(z)+2×K×π×0i1, with LN(z) left as it is unless z's angle is a multiple of π÷6 or π÷4:
  EXP(2×X)-2×EXP(X)+5=0 is `SOLVED: X=LN(1-2×0i1)+2×K×π×0i1; X=LN(1+2×0i1)+2×K×π×0i1; K INTEGER`.
- EXP(q×LN(v)) and ALOG(q×LOG(v)), q a plain number, are read as v^q, which they equal wherever v isn't 0: EXP(2×LN(X))=4 is
  `SOLVED: X=-2; X=2`, and EXP(2×LN(X))=0 is NO SOLUTION, as LN(0) has no value. In a root, or a power that isn't whole,
  the inside is read first (work/066c-status.md): SQRT(EXP(2×LN(X)))=3 is SQRT(X^2)=3, `SOLVED: X=-3; X=3`, and
  EXP(LN(X)×3)^(1÷3)=-2 is NO SOLUTION, as a root there is principal.
- **Any other EXP, ALOG or b^u with a root, LN or LOG of X in u is refused**, NOT_POLYNOMIAL, where u has to be solved for: u isn't
  real at every real X, and real answers would be lost. EXP(SQRT(X))=1 holds at X=0 and at X=-4×π^2. With the bit off
  such a line gives the real X where the typed line has a real value: EXP(SQRT(X))=2 is `SOLVED: X=LN(2)^2`. A line
  that holds a LN or LOG of EXP(u) or ALOG(u) with such a u is refused too, wherever it stands: LN(EXP(2×LN(X)))=2 holds at X=EXP(1)
  and at X=-EXP(1), and LN(EXP(u)) is u only where u's imaginary part is in (-π, π].
- **LN, LOG, a root or a power that isn't whole, of EXP(u), ALOG(u) or b^u with any other u** (work/066d-status.md): solve reads
  LN(EXP(u)) and LOG(ALOG(u)) as u, and EXP(u)^k as EXP(k×u). That holds at every real X. At a complex one it holds where u's
  imaginary part (times LN(10) for ALOG, LN(b) for b^u) is in (-π, π], so a complex X is printed only where that part is
  shown to be between -π and π, and is counted left otherwise: LN(EXP(X))^2=-9 is `SOLVED: X=-3×0i1; X=3×0i1`, and
  LN(EXP(X))^2=-25 is `PARTIAL, DEGREE 2 LEFT`. X^2×EXP(X÷2)+40×SQRT(EXP(X))=0 is PARTIAL too.
- The exponent must be of degree 1 in X, and the line free of letters and of the kinds of text that EVERY X refuses (above).
  A typed condition must hold for every K, or the line is refused, NOT_POLYNOMIAL: (EXP(X)-1)÷X=0, whose divisor is 0 at K = 0,
  and (2^X-π)÷(EXP(X)-1)=0, where it can't be decided.
- **A LN or LOG of an EXP, ALOG or b^u lists its real X and those complex X that the merged line gives; it can have more**:
  LN(EXP(X^2))=-30 is `SOLVED: X=-SQRT(30)×0i1; X=SQRT(30)×0i1`, and other complex X solve it. (X^2+20)×LN((1÷2)^X)=0 is
  `SOLVED: X=0; X=-2×SQRT(5)×0i1; X=2×SQRT(5)×0i1`, and X=2×π÷LN(2)×0i1 solves it too, as (1÷2)^X is 1 there (both at
  16,384 B).
- **These lines list real answers only, with no K row**: one with an ABS beside the EXP ((EXP(X)-2)×(ABS(X)-1)=0 is
  `SOLVED: X=-1; X=LN(2); X=1`), an exponent not of degree 1 (EXP(X^2)=2 is `SOLVED: X=-SQRT(LN(2)); X=SQRT(LN(2))`),
  an EXP inside another function (SQRT(EXP(X))-1=0 is `SOLVED: X=0`), an exponent whose root, LN or LOG of X cancels
  (EXP(SQRT(X)^2)=2 and EXP(X+LN(X)-LN(X))=2 are `SOLVED: X=LN(2)`), two unlike bases in a sum
  (2^(X+1)=3^X), an EXP beside a LN or root that EVERY X doesn't take without a row (an index above 2, roots or LNs of
  two different u, a root of a u that isn't rational or has a repeated factor: (EXP(X)-2)×X^(1÷3)=0 is
  `SOLVED: X=0; X=LN(2)`), an EXP beside one of a LN ((EXP(LN(X)÷2)-3)×(EXP(X)-2)=0 is `SOLVED: X=LN(2); X=9` at the
  calculator's 16,384 B), and a line where one EXP has families and another is of these shapes: (EXP(X^2)-2)×(EXP(X)-3)=0
  is `SOLVED: X=-SQRT(LN(2)); X=SQRT(LN(2)); X=LN(3)`. Where such a line has no real answer it is refused, as NO SOLUTION
  would be false: EXP(X^2)=-1. EXP(X)=0 is NO SOLUTION, as no X solves it.
- A line whose families don't fit is refused, TOO_LONG or NO_ROOM. A line refused here still gives, with the bit off,
  each real X where the typed line has a real value: (2^X-π)÷(EXP(X)-1)=0 is `SOLVED: X=LN(π)÷LN(2)` then, but
  (EXP(X+1)-1)÷(LN(X)-1)=0 is NO SOLUTION, without X=-1, as LN(-1) isn't real.

With letters as coefficients, the rational
shape cleared of every denominator and one function with one value of t are solved as above for letters, with rows at
the answer: each typed divisor, each function's condition and t's own (EXP's t > 0) where it holds a letter
(T=2×π×SQRT(L÷G) for L is `L=G×T^2÷4÷π^2; G≠0; T≥0`). A row that always holds is left out (EXP(X)=EXP(Y) is
`SOLVED: X=Y`, LN(X)=A is `SOLVED: X=EXP(A)`); a line solve answered before keeps its rows as they were. NO SOLUTION has
its rows too: A×SQRT(X)=-A is `NO SOLUTION; A≠0`. A row that can't hold stands as it is: X=LN(-A^2) is
`SOLVED: X=LN(-A^2); -A^2>0`. With the complex bit, a line with letters whose EXP or b^X would have to be negative is
refused, as it has complex answers: EXP(X+A)=-1. So is one where a power above 1 would: (X+A)^(3÷2)=-1. SQRT(X+A)=-1
has none and stays `NO SOLUTION`.
Each answer is ordered as CAS 050 orders roots; where a candidate's sign, a condition or the order can't be decided,
the line is UNDECIDED (LOG(LOG(X))=4, whose answer 10^10000 is past a decimal128's range, and (2^X-3)×(4^X-9)=0,
whose two candidates LN(3)÷LN(2) and LN(9)÷LN(4) are one root that the bound can't show equal). Still refused: trig, var
both inside and outside a function (X×EXP(X)=3), two functions of different kinds, a function beside its own root
(SQRT(LN(X))+LN(X)=6), three or more square roots, a base holding a letter, and the shape where L−R is 0 on a whole
interval or nowhere (ABS(X)=X). A relation with these is refused as before (ABS(2×X-1)<5), and show steps has no page
for them (BAD_ARG).

Statuses: NOT_POLYNOMIAL, NOT_NUMERIC (a coefficient that is not an exact rational, where letters as coefficients
don't answer: degree 3 or more with a letter but a pure power, a mix of degree 2 and above, var inside a function or a
denominator outside CAS 057's shapes, var dropping out, a condition no row writes (ASIN's ABS(u)≤1, ATANH's
ABS(u)<1), model 33's i, a coefficient that reads 0 (CAS 040), rows with no witness point (CAS 041), or a constant
with neither a letter nor π, SQRT(2) or SIN(1)), UNDECIDED (CAS 050, CAS 051, CAS 057), NO_ROOM (degree past 12, or a
coefficient past 10^7 once the polynomial is cleared to integers), TOO_LONG.

| Command | Prints |
|---|---|
| `casim solve "X^2-5×X+6=0" X RAD` | `SOLVED: X=2; X=3` |
| `casim solve "X^3-3×X+2" X RAD` | `SOLVED: X=-2; X=1 (MULT 2)` |
| `casim solve "2×X^2-4" X RAD` | `SOLVED: X=-SQRT(2); X=SQRT(2)` |
| `casim solve "X^2+1" X RAD` | `NO REAL ROOTS` |
| `casim --complex solve "X^2+1" X RAD` | `SOLVED: X=-0i1; X=0i1` |
| `casim --complex solve "X^2+X+1" X RAD` | `SOLVED: X=(-1-SQRT(3)×0i1)÷2; X=(-1+SQRT(3)×0i1)÷2` |
| `casim solve "(X+3)×(X^3-2×X-5)" X RAD` | `PARTIAL, DEGREE 3 LEFT: X=-3` |
| `casim solve "(X-2)×(X^2+1)" X RAD` | `SOLVED, 2 CPLX: X=2` |
| `casim solve "(X^2+1)×(X^3-2×X-5)" X RAD` | `PARTIAL, DEGREE 3 LEFT, 2 CPLX` |
| `casim solve "X^4+1" X RAD` | `NO REAL ROOTS` |
| `casim solve "X^3=2" X RAD` | `SOLVED, 2 CPLX: X=2^(1÷3)` |
| `casim solve "X^9=8" X RAD` | `SOLVED, 8 CPLX: X=2^(1÷3)` |
| `casim solve "X^6=8" X RAD` | `SOLVED, 4 CPLX: X=-SQRT(2); X=SQRT(2)` |
| `casim --complex solve "X^3=2" X RAD` | `SOLVED: X=2^(1÷3); X=2^(1÷3)×(-1-SQRT(3)×0i1)÷2; X=2^(1÷3)×(-1+SQRT(3)×0i1)÷2` |
| `casim --complex solve "X^4=-16" X RAD` | `SOLVED: X=SQRT(2)-SQRT(2)×0i1; X=SQRT(2)+SQRT(2)×0i1; X=-SQRT(2)-SQRT(2)×0i1; X=-SQRT(2)+SQRT(2)×0i1` |
| `casim --complex solve "X^5=32" X RAD` | `SOLVED: X=2; X=2×(COS(2×π÷5)-SIN(2×π÷5)×0i1); X=2×(COS(2×π÷5)+SIN(2×π÷5)×0i1); X=2×(COS(4×π÷5)-SIN(4×π÷5)×0i1); X=2×(COS(4×π÷5)+SIN(4×π÷5)×0i1)` |
| `casim --complex solve "X^9=64" X RAD` | `SOLVED, 8 CPLX: X=4^(1÷3)` |
| `casim solve "X^4-10×X^2+1" X RAD` | `SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)` |
| `casim solve "X^4-4×X^2+2" X RAD` | `SOLVED: X=-SQRT(2+SQRT(2)); X=-SQRT(2-SQRT(2)); X=SQRT(2-SQRT(2)); X=SQRT(2+SQRT(2))` |
| `casim solve "X^4-4×X^2+1" X RAD` | `SOLVED: X=(-SQRT(2)-SQRT(6))÷2; X=(SQRT(2)-SQRT(6))÷2; X=(-SQRT(2)+SQRT(6))÷2; X=(SQRT(2)+SQRT(6))÷2` |
| `casim solve "X^4-2×X^2-1" X RAD` | `SOLVED, 2 CPLX: X=-SQRT(1+SQRT(2)); X=SQRT(1+SQRT(2))` |
| `casim --complex solve "X^4-X^2+1" X RAD` | `SOLVED: X=(-SQRT(3)-0i1)÷2; X=(-SQRT(3)+0i1)÷2; X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2` |
| `casim --complex solve "X^4+X^2+2" X RAD` | `PARTIAL, DEGREE 4 LEFT` |
| `casim solve "SIN(X)=0.5" X RAD` | `NOT_POLYNOMIAL` |
| `casim solve "V=I×R" R RAD` | `SOLVED: R=V÷I; I≠0` |
| `casim solve "(A^2-1)×X=A+1" X RAD` | `SOLVED: X=(A+1)÷(A^2-1); A≠-1; A≠1` |
| `casim solve "LN(A)×X=1" X RAD` | `SOLVED: X=1÷LN(A); A>0; A≠1` |
| `casim solve "X=SQRT(A)÷B" X RAD` | `SOLVED: X=SQRT(A)÷B; A≥0; B≠0` |
| `casim solve "A×X^2+B×X+C=0" X RAD` | `SOLVED: X=-(B+SQRT(B^2-4×A×C))÷2÷A; X=-(B-SQRT(B^2-4×A×C))÷2÷A; A≠0; B^2-4×A×C≥0` |
| `casim solve "X^2-(A+B)×X+A×B=0" X RAD` | `SOLVED: X=A; X=B` |
| `casim solve "X^2+2×A×X+A^2=0" X RAD` | `SOLVED: X=-A (MULT 2)` |
| `casim solve "X^2=8×A" X RAD` | `SOLVED: X=-2×SQRT(2×A); X=2×SQRT(2×A); A≥0` |
| `casim solve "X^2+A×X+1=0" X RAD` | `SOLVED: X=-A÷2-SQRT(A^2-4)÷2; X=-A÷2+SQRT(A^2-4)÷2; ABS(A)≥2` |
| `casim solve "V=4÷3×π×R^3" R RAD` | `SOLVED: R=(3×V÷4÷π)^(1÷3); V≥0` |
| `casim solve "X^5=32×A^5" X RAD` | `SOLVED: X=2×A` |
| `casim solve "A×X^2+1÷A=0" X RAD` | `NO REAL ROOTS; A≠0` |
| `casim solve "X^2+1+A^2=0" X RAD` | `NOT_NUMERIC` |
| `casim solve "π×X=1" X RAD` | `SOLVED: X=1÷π` |
| `casim solve "A×(X-1)=A×X" X RAD` | `NOT_NUMERIC` |
| `casim solve "(SIN(A)^2+COS(A)^2-1)×X=1" X RAD` | `NOT_NUMERIC` |
| `casim solve "A×X^3+X=1" X RAD` | `NOT_NUMERIC` |
| `casim solve "X^14-1" X RAD` | `NO_ROOM` |
| `casim solve "X^2-3×X+2≥0" X RAD` | `SOLVED: X≤1; X≥2` |
| `casim solve "-X^2+4>0" X RAD` | `SOLVED: -2<X<2` |
| `casim solve "X^2×(X-2)×(X-3)≤0" X RAD` | `SOLVED: X=0; 2≤X≤3` |
| `casim solve "X^4-10×X^2+1<0" X RAD` | `SOLVED: -SQRT(2)-SQRT(3)<X<SQRT(2)-SQRT(3); -SQRT(2)+SQRT(3)<X<SQRT(2)+SQRT(3)` |
| `casim solve "(X-1)^2>0" X RAD` | `SOLVED: X<1; X>1` |
| `casim solve "(X^2-2)×(X^2-3)<0" X RAD` | `SOLVED: -SQRT(3)<X<-SQRT(2); SQRT(2)<X<SQRT(3)` |
| `casim solve "X^3<2" X RAD` | `SOLVED: X<2^(1÷3)` |
| `casim solve "X^2+1>0" X RAD` | `EVERY X` |
| `casim solve "X^3+X+1>0" X RAD` | `PARTIAL, DEGREE 3 LEFT` |
| `casim solve "A×X>2" X RAD` | `NOT_NUMERIC` |
| `casim solve "1÷X+1÷(X-1)=2" X RAD` | `SOLVED: X=(2-SQRT(2))÷2; X=(2+SQRT(2))÷2` |
| `casim solve "X÷(X-2)=2÷(X-2)" X RAD` | `NO SOLUTION` |
| `casim solve "SQRT(X+3)=X-3" X RAD` | `SOLVED: X=6` |
| `casim solve "ABS(2×X-1)=5" X RAD` | `SOLVED: X=-2; X=3` |
| `casim solve "EXP(2×X)-3×EXP(X)+2=0" X RAD` | `SOLVED: X=0; X=LN(2)` |
| `casim solve "4^X=5" X RAD` | `SOLVED: X=LN(5)÷LN(4)` |
| `casim solve "10^X=5" X RAD` | `SOLVED: X=LOG(5)` |
| `casim solve "LN(X)+LN(X-1)=LN(2)" X RAD` | `SOLVED: X=2` |
| `casim solve "2^(X+1)=3^X" X RAD` | `SOLVED: X=-LN(2)÷LN(2÷3)` |
| `casim solve "X×LN(X)=0" X RAD` | `SOLVED: X=1` |
| `casim solve "SQRT(X)=-2" X RAD` | `NO SOLUTION` |
| `casim solve "1÷X=1÷X" X RAD` | `EVERY X; X≠0` |
| `casim solve "T=2×π×SQRT(L÷G)" L RAD` | `SOLVED: L=G×T^2÷4÷π^2; G≠0; T≥0` |
| `casim solve "LOG(LOG(X))=4" X RAD` | `UNDECIDED` |
| `casim solve "ABS(X)=X" X RAD` | `NOT_POLYNOMIAL` |

### integrate: an antiderivative

The table's forms, recognised as typed:
- sums, and constant factors;
- x^n and (aX+b)^n for rational n, with 1÷(aX+b) as LN(ABS(…));
- EXP, SIN, COS, TAN, ALOG, SINH and COSH of a linear argument;
- a polynomial times a polynomial.

The answer has no "+C". Every answer is differentiated back and must equal the integrand exactly before it is
written. Statuses: NOT_INTEGRABLE (not a form in the table, or an answer the check could not close), BAD_ARG (an
equation), TOO_LONG.

| Command | Prints |
|---|---|
| `casim integrate "3×X^2+COS(2×X)" X RAD` | `SIN(2×X)÷2+X^3` |
| `casim integrate "1÷(2×X+1)" X RAD` | `LN(ABS(2×X+1))÷2` |
| `casim integrate "SIN(X)" X DEG` | `-180×COS(X)÷π` |
| `casim integrate "EXP(X^2)" X RAD` | `NOT_INTEGRABLE` |
| `casim integrate "X=1" X RAD` | `BAD_ARG` |

When the table refuses, a rational integrand n÷d (as partfrac reads it) is integrated through its partial fractions
(work/013-rational-integrals.md): the polynomial part by powers, c÷(aX+b)^j as LN(ABS(aX+b))÷a or by the power rule,
and (pX+q)÷(aX^2+bX+c) with b^2−4ac < 0 as an LN (no ABS: the quadratic is positive) and an ATAN, which carries
π÷180 in DEG and π÷200 in GRAD. Each term's antiderivative is differentiated back to its own term before anything
prints, and the answer is the canonical form of their sum. It refuses (NOT_INTEGRABLE):
- a quadratic factor with b^2−4ac > 0 that is not a square (X^2−2), or one to a power of 2 or more;
- a factor of degree 3 or more;
- a fraction where something cancels at a hole, a removed value where what is left has a value (X^2÷X at 0): the
  reduced function's antiderivative would be defined where the integrand isn't. Where nothing removed is a hole, the
  reduced function is integrated instead: (X^3+X^2+X+1)÷(X^2+1) is X+X^2÷2, as X^2+1 is never 0;
- an integrand that mixes the two (SIN(X)+1÷(X^2−1)), or holds another letter.

It answers NO_ROOM only when partfrac itself runs out of room (or past int64), never for a refusal of the form.

| Command | Prints |
|---|---|
| `casim integrate "(5×X+1)÷(X^2+X-2)" X RAD` | `2×LN(ABS(X-1))+3×LN(ABS(X+2))` |
| `casim integrate "1÷(1-X^4)" X RAD` | `-LN(ABS(X-1))÷4+LN(ABS(X+1))÷4+ATAN(X)÷2` |
| `casim integrate "1÷(X^2+X+1)" X RAD` | `2×ATAN(2×(X+1÷2)×SQRT(3)÷3)×SQRT(3)÷3` |
| `casim integrate "1÷(X^2+1)" X DEG` | `π×ATAN(X)÷180` |
| `casim integrate "X^2÷X" X RAD` | `NOT_INTEGRABLE` |
| `casim integrate "(X^3+X^2+X+1)÷(X^2+1)" X RAD` | `X+X^2÷2` |
| `casim integrate "1÷(X^2-2)" X RAD` | `NOT_INTEGRABLE` |

When both refuse, integrate tries substitution and parts on the integrand's canonical form, term by term
(work/017-substitution-and-parts.md). Each piece they need is integrated by the whole procedure (the table, the
rational path, then these), at most four levels deep:
- **Substitution:** u is a function in the integrand, its argument, or a power's base. When the integrand over u′ is a
  function G of u alone, ∫G(U)dU is found and U is put back: X×EXP(X^2) is EXP(X^2)÷2, LN(X)÷X is LN(X)^2÷2. When
  u is a×X^k+b, X is written in U first, as X^3×SQRT(X^2+1) needs.
- **Parts:** ∫u dv = u×v − ∫v du, with u the first factor in the order log, inverse function, algebraic,
  trigonometric, exponential. A polynomial against EXP, SIN, COS, SINH or COSH goes round until it is used up
  (X^5×EXP(X)). Two steps that come back to k times the integrand, as EXP(X)×SIN(X) does, give the integral as
  (u×v − u2×v2)÷(1 − k).

Each answer is proven from checked pieces: a substitution's G checked in U and G(u)×u′ equal to the integrand, a part's
(u×v)′ equal to the integrand plus v×u′ with ∫v×u′ checked where it was made, and the loop and the cycle differentiated
whole. Summands free of X are left out, as one antiderivative is enough.

So that no answer has a value where the integrand has none, every divisor typed with X in it must stay a denominator
in the canonical form. Canon would otherwise cancel the hole: X^2÷X×EXP(X) is refused. A constant typed in the divisor
doesn't matter: EXP(ATAN(X))÷(3×X^2+3) answers as EXP(ATAN(X))÷(3×(X^2+1)) does. A typed LN, LOG, ASIN, ACOS,
ATANH, ACOSH, TAN, SQRT or a power that isn't whole must survive canon too: LN(X)−LN(X)+X and EXP(LN(X)) are refused.
So are SGN, ABS (but LN(ABS(…)), which answers) and IP or FP of X, whose derivative derive takes as 0, and 0^X.
Another letter is a constant, but no answer divides by an expression of one that the integrand doesn't already divide
by, unless it is never 0: EXP(A×X×Y) in Y and SIN(A×X)×COS(X) (A^2−1) are refused, EXP(X)×SIN(A×X) (A^2+1) answers.

The answer can depend on the arena. At 8,192 bytes the rational path, which needs 7,328 bytes whatever its input, has
no room inside a substitution or a part. So ATAN(X)'s ∫v×u′ answers by substitution there and through the rational path
at 65,536, both −LN(X^2+1)÷2+X×ATAN(X). X×ATAN(X) needs the rational path for its ∫v×u′: it is NO_ROOM at 8,192 (a
search that ran out says so, never NOT_INTEGRABLE) and answers at 8,800, the command line's default.

A substitution's LN is written as CAS 013 writes its own: the argument in whole coefficients with none in common and
its highest power's positive (LN(ABS(5×X^3+2)), not LN(ABS(X^3+0.4))), and with no ABS where it has no real root: a
quadratic with b^2−4ac < 0, or a sum of terms that are each ≥ 0 (even powers, EXP, COSH) with one > 0, so
EXP(X)÷(1+EXP(X)) is LN(EXP(X)+1). Any other argument keeps its ABS. Beside a factor in X, or in a power, the number
taken out would change the answer, so the argument stays as typed there (CAS 072): ∫LN(ABS(2×X+2)) is
`-X+LN(ABS(X+1))+X×LN(ABS(2×X+2))`. One that is always below 0 keeps its ABS there: ∫LN(ABS(-4×X^2-4)) is
`-2×X+2×ATAN(X)+X×LN(ABS(-4×X^2-4))`.

The rational path takes rational coefficients only. Inside this path a constant factor that isn't a number (π, LN(2),
another letter, or the 180÷π that DEG puts in ATAN's derivative) comes out first and goes back on each term of the
answer. So X^2÷(X^2+1)÷π answers, and X×ATAN(X) and ATAN(X+1) answer in DEG and GRAD as in RAD, at 65,536 bytes.

Last, a polynomial in SIN and COS (CAS 042, work/042-trig-integrals.md). Every SIN and COS holding X must have a
numeric linear argument, and the arguments a common angle θ = g×X+b0 of which each is a whole multiple m×θ, |m| up to
24; X may appear nowhere else. Each SIN(m×θ) and COS(m×θ) is written by Chebyshev's polynomials in C = COS(θ) and
S = SIN(θ), and products are multiplied out with S^2 = 1−C^2, so the integrand is p(C)+S×q(C) one way, of degree at most
24 in C. The answer is printed by one rule over the whole integrand. With one angle throughout, p = 0 integrates to a
polynomial in COS(θ) (SIN(X)^3 is −COS(X)+COS(X)^3÷3) and q = 0 with p odd to a polynomial in SIN(θ) (COS(X)^3 is
SIN(X)−SIN(X)^3÷3); everything else is written in multiple angles, COS(k×θ) and SIN(k×θ) by product to sum, and
integrated term by term (SIN(X)^2 is X÷2−SIN(2×X)÷4, SIN(X)×SIN(3×X) is SIN(2×X)÷4−SIN(4×X)÷8). The answer is checked
in the same form: F′−f has every coefficient 0, which the derivative check alone could not see. The typed-divisor and
domain rules above hold here too (SIN(X)^2×X÷X is refused), letters are constants as above (SIN(X)^2÷A answers with no
row, as X÷A does), and a letter in an argument is refused (SIN(A×X)^2). An integrand the paths above answer keeps
their answer (SIN(X)×COS(X) stays SIN(X)^2÷2); it runs after CAS 017's search runs out too, and that NO_ROOM
stands where it doesn't answer. Its steps are
BAD_ARG; definite integrals of these are not yet here (defint still refuses them).

It refuses (NOT_INTEGRABLE):
- powers of TAN, SEC and CSC (TAN(X)^2), a quotient of SIN and COS polynomials (SIN(X)^2÷COS(X)), and a power or
  product of SIN and COS times X (X×SIN(X)^2), which need more than CAS 042's form;
- forms whose antiderivative is an inverse function the table doesn't hold (1÷SQRT(1−X^2));
- integrands with no elementary antiderivative (EXP(X^2), SIN(X)÷X).

NO_ROOM is for a term of the integrand's own sum that the rational path ran out of room on. A pole in the integrand is
UNDEFINED.

steps shows the working (work/017 §Steps): SUBSTITUTION, ∫(f)dX = ∫(G)dU, U=u, with ∫(G)dU's own walk; BY PARTS,
∫(f)dX = u×v−∫(w)dX with its two labels (the letters are the first of U, V, W, T, S, R, Q free in the integrand), the
walk of ∫(dv)dX that gives v, then ∫(w)dX's; for the cycle a second BY PARTS a level down and CYCLE, ∫(f)dX =
(u×v−u2×v2)÷(1−k); a constant factor that isn't a number by CONSTANT MULTIPLE; a sum by SUM. Each piece's walk is
integrate's own on its printed text, so a piece may go through the table, CAS 013's walk or this one. Walks nest at most
three deep, and below that a piece is one line, its answer (ANSWER). A walk that doesn't fit is that one line for the
whole integrand: the steps never refuse what integrate answers, and refuse what it refuses with its status. That holds
at a page cap too: a walk with a line past cap is its one page, so the count depends on the cap, and the count's call
takes the cap the pages will use (abacus #8227). Where the one page itself is past cap it is TOO_LONG, one page, never
half a walk.

| Command | Prints |
|---|---|
| `casim integrate "X×EXP(X^2)" X RAD` | `EXP(X^2)÷2` |
| `casim integrate "LN(X)÷X" X RAD` | `LN(X)^2÷2` |
| `casim integrate "X^3×SQRT(X^2+1)" X RAD` | `-(X^2+1)^(3÷2)÷3+(X^2+1)^(5÷2)÷5` |
| `casim integrate "X×SIN(X)" X RAD` | `SIN(X)-X×COS(X)` |
| `casim integrate "LN(X)^2" X RAD` | `2×X-2×X×LN(X)+X×LN(X)^2` |
| `casim integrate "EXP(X)×SIN(X)" X RAD` | `EXP(X)×SIN(X)÷2-EXP(X)×COS(X)÷2` |
| `casim integrate "ATAN(X)" X RAD` | `-LN(X^2+1)÷2+X×ATAN(X)` |
| `casim --arena 65536 integrate "ATAN(X)" X RAD` | `-LN(X^2+1)÷2+X×ATAN(X)` |
| `casim integrate "EXP(ATAN(X))÷(3×X^2+3)" X RAD` | `EXP(ATAN(X))÷3` |
| `casim --arena 65536 integrate "X×ATAN(X)" X DEG` | `ATAN(X)÷2-90×X÷π+X^2×ATAN(X)÷2` |
| `casim --arena 65536 integrate "X^2÷(X^2+1)÷π" X RAD` | `X÷π-ATAN(X)÷π` |
| `casim integrate "X^2÷X×EXP(X)" X RAD` | `NOT_INTEGRABLE` |
| `casim integrate "SIN(X)^2" X RAD` | `X÷2-SIN(2×X)÷4` |
| `casim integrate "SIN(X)^3" X RAD` | `-COS(X)+COS(X)^3÷3` |
| `casim integrate "COS(X)^3" X RAD` | `SIN(X)-SIN(X)^3÷3` |
| `casim integrate "SIN(X)×SIN(3×X)" X RAD` | `SIN(2×X)÷4-SIN(4×X)÷8` |
| `casim integrate "SIN(X)^2" X DEG` | `X÷2-45×SIN(2×X)÷π` |
| `casim integrate "SIN(X)^2÷A" X RAD` | `X÷2÷A-SIN(2×X)÷4÷A` |
| `casim integrate "SIN(X)^2×X÷X" X RAD` | `NOT_INTEGRABLE` |
| `casim steps integrate "SIN(X)^2" X RAD` | `BAD_ARG` |
| `casim steps integrate "X×EXP(X)" X RAD` | `BY PARTS: ∫(X×EXP(X))dX = X×EXP(X)-∫(EXP(X))dX, U=X, V=∫(EXP(X))dX /   CHECK: d/dX(EXP(X)) = EXP(X) /   EXP: ∫(EXP(X))dX = EXP(X) /   CHECK: d/dX(EXP(X)) = EXP(X) /   EXP: ∫(EXP(X))dX = EXP(X) /   CHECK: d/dX(-EXP(X)+X×EXP(X)) = X×EXP(X) / BY PARTS: ∫(X×EXP(X))dX = -EXP(X)+X×EXP(X)` |

### defint: a definite integral, exactly

`defint "<integrand>" X LO HI` gives F(HI) − F(LO), with integrate's checked F and the exact values above. The bounds
are constants: a letter is BAD_ARG, a bound with no value is UNDEFINED, and a bound that is not real, or that Casimir can't put a value to (EXP(EXP(12)), or
(-2)^(LN(4)÷LN(2)), which is 4), is BAD_ARG. LO >
HI reverses the sign. Statuses: IMPROPER (a pole or domain edge of the integrand on the closed interval, or within
1E-20 of it), integrate's statuses, BAD_ARG, UNDEFINED, TOO_LONG.

The integrand is read as typed (CAS 035, work/035-typed-domain.md), beside the canonical form integrate takes: a part
with no real value somewhere on the interval is IMPROPER, as a pole is, so SQRT(X)^2 from -2 to -1 is IMPROPER though
X from -2 to -1 is -3÷2. A part whose condition holds another letter is BAD_ARG, as a letter in a bound is, unless
the answer shows the hole itself: X×Y÷Y from 0 to 1 is BAD_ARG, and SQRT(Y) from 0 to 1 is `SQRT(Y)`.

F is the table's (CAS 006). Where the table refuses, a polynomial in SIN and COS of one angle takes CAS 042's checked F
instead (CAS 044, work/044-trig-definite-integrals.md), with the same bounds, interval check and exact values: SIN(X)^2
from 0 to π is π÷2, and in DEG from 0 to 45 it is 45÷2−45÷π. Letters in the integrand come out with their factor (A×π÷2
for A×SIN(X)^2 from 0 to π). The value is canon's form of F(HI) − F(LO), so an odd function at a negative bound keeps
its sign inside (SIN(-2)), a radical's power isn't combined with its root, and a 0 by symmetry over bounds off the table
prints as its terms: SIN(X)^3 from -1 to 1 is COS(-1)−COS(1)−COS(-1)^3÷3+COS(1)^3÷3, each exactly 0. Substitution and
parts don't reach defint.

| Command | Prints |
|---|---|
| `casim defint "SIN(X)" X 0 π RAD` | `2` |
| `casim defint "X^2" X 1 3 RAD` | `26÷3` |
| `casim defint "1÷X" X 2 6 RAD` | `LN(3)` |
| `casim defint "1÷X" X -1 1 RAD` | `IMPROPER` |
| `casim defint "X^2" X B 1 RAD` | `BAD_ARG` |
| `casim defint "SQRT(X)^2" X -2 -1 RAD` | `IMPROPER` |
| `casim defint "X×Y÷Y" X 0 1 RAD` | `BAD_ARG` |
| `casim defint "SIN(X)^2" X 0 π RAD` | `π÷2` |
| `casim defint "SIN(X)^3" X 0 π RAD` | `4÷3` |
| `casim defint "SIN(X)^2" X 0 45 DEG` | `-45÷π+45÷2` |
| `casim defint "A×SIN(X)^2" X 0 π RAD` | `A×π÷2` |
| `casim defint "SIN(X)^3" X -1 1 RAD` | `COS(-1)-COS(1)-COS(-1)^3÷3+COS(1)^3÷3` |

### factor: over the rationals

The rational content first (when it is not 1), then each irreducible factor once. Each factor is primitive with
integer coefficients and a positive leading coefficient, with `^k` for a multiplicity. Each factor of degree 2 or
more is proven irreducible, and the product is read back and must equal the input exactly. Statuses: PARTIAL (out
is a correct factorization, but one factor of degree 4 or more could not be proven irreducible), NOT_POLYNOMIAL,
NOT_NUMERIC, NO_ROOM, BAD_ARG (an equation), TOO_LONG.

| Command | Prints |
|---|---|
| `casim factor "X^4-1" X RAD` | `(X-1)×(X+1)×(X^2+1)` |
| `casim factor "6×X^2+5×X+1" X RAD` | `(2×X+1)×(3×X+1)` |
| `casim factor "X^3-6×X^2+12×X-8" X RAD` | `(X-2)^3` |
| `casim factor "SIN(X)+1" X RAD` | `NOT_POLYNOMIAL` |

### steps: derive's working, a step a page

`steps "<text>" X` prints the working of derive as a student would walk it (work/steps-derive.md): each rule first
with its parts still to do (`d/dX(u)` for each), then each part's own steps, indented, then the rule's result. The
last line is derive's answer. `--one-line` prints the results only, the answer still last. A part without X is one
CONSTANT step; X itself is VARIABLE. In C, `casim_step(rq, k, flags, &info, out, ...)` returns page k of the same
walk, with its depth, line and rule (`casim_rule_name` names it), so a caller can page forwards and backwards; each
call is complete in itself. Statuses: derive's, and NO_ROOM when the steps don't fit the arena.

| Command | Prints (lines joined by " / ") |
|---|---|
| `casim steps "X^2×SIN(X)" X RAD` | `PRODUCT: d/dX(X^2×SIN(X)) = d/dX(X^2)×SIN(X)+X^2×d/dX(SIN(X)) /   POWER: d/dX(X^2) = 2×X /   SIN: d/dX(SIN(X)) = COS(X) / PRODUCT: d/dX(X^2×SIN(X)) = 2×X×SIN(X)+X^2×COS(X)` |
| `casim steps "X×SIN(X)" X RAD` | `PRODUCT: d/dX(X×SIN(X)) = d/dX(X)×SIN(X)+X×d/dX(SIN(X)) /   VARIABLE: d/dX(X) = 1 /   SIN: d/dX(SIN(X)) = COS(X) / PRODUCT: d/dX(X×SIN(X)) = SIN(X)+X×COS(X)` |
| `casim steps "3×X^2" X RAD` | `CONSTANT MULTIPLE: d/dX(3×X^2) = 3×d/dX(X^2) /   POWER: d/dX(X^2) = 2×X / CONSTANT MULTIPLE: d/dX(3×X^2) = 6×X` |
| `casim steps "SIN(X^2)" X RAD` | `CHAIN: d/dX(SIN(X^2)) = COS(X^2)×d/dX(X^2) /   POWER: d/dX(X^2) = 2×X / CHAIN: d/dX(SIN(X^2)) = 2×X×COS(X^2)` |
| `casim steps "2^X+π^2" X RAD` | `SUM: d/dX(π^2+2^X) = d/dX(π^2)+d/dX(2^X) /   CONSTANT: d/dX(π^2) = 0 /   EXPONENTIAL: d/dX(2^X) = LN(2)×2^X / SUM: d/dX(π^2+2^X) = LN(2)×2^X` |
| `casim steps "X^X" X RAD` | `GENERAL POWER: d/dX(X^X) = X^X×(LN(X)+1)` |
| `casim steps "X^2=Y+3×X" X RAD` | `BOTH SIDES: d/dX(X^2)=d/dX(3×X+Y) /   POWER: d/dX(X^2) = 2×X /   SUM: d/dX(3×X+Y) = d/dX(3×X)+d/dX(Y) /     CONSTANT MULTIPLE: d/dX(3×X) = 3 /     CONSTANT: d/dX(Y) = 0 /   SUM: d/dX(3×X+Y) = 3 / BOTH SIDES: 2×X=3` |
| `casim --one-line steps "X^2×SIN(X)" X RAD` | `POWER: d/dX(X^2) = 2×X /   SIN: d/dX(SIN(X)) = COS(X) / PRODUCT: d/dX(X^2×SIN(X)) = 2×X×SIN(X)+X^2×COS(X)` |

`steps integrate "<text>" X` walks integrate the same way (work/steps-integrate.md). Each integrand is shown as it
was typed and each answer in canonical form, without "+C". The steps are:
- SUM splits a sum into its terms;
- CONSTANT MULTIPLE takes the constant out;
- a table form (POWER, RECIPROCAL, EXP, SIN, …) first states its substitution `∫(SIN(U))dU÷2, U=2×X` when the
  argument is aX+b, not X itself;
- POLYNOMIAL multiplies a product out;
- every term's CHECK differentiates its answer back before its result.

| Command | Prints (lines joined by " / ") |
|---|---|
| `casim steps integrate "X^2+SIN(2×X)" X RAD` | `SUM: ∫(X^2+SIN(2×X))dX = ∫(X^2)dX+∫(SIN(2×X))dX /   CHECK: d/dX(X^3÷3) = X^2 /   POWER: ∫(X^2)dX = X^3÷3 /   SIN: ∫(SIN(2×X))dX = ∫(SIN(U))dU÷2, U=2×X /   CHECK: d/dX(-COS(2×X)÷2) = SIN(2×X) /   SIN: ∫(SIN(2×X))dX = -COS(2×X)÷2 / SUM: ∫(X^2+SIN(2×X))dX = -COS(2×X)÷2+X^3÷3` |
| `casim steps integrate "3×COS(X)" X RAD` | `CONSTANT MULTIPLE: ∫(3×COS(X))dX = 3×∫(COS(X))dX /   COS: ∫(COS(X))dX = SIN(X) / CHECK: d/dX(3×SIN(X)) = 3×COS(X) / CONSTANT MULTIPLE: ∫(3×COS(X))dX = 3×SIN(X)` |
| `casim steps integrate "1÷(2×X+1)" X RAD` | `RECIPROCAL: ∫(1÷(2×X+1))dX = ∫(1÷U)dU÷2, U=2×X+1 / CHECK: d/dX(LN(ABS(2×X+1))÷2) = 1÷(2×X+1) / RECIPROCAL: ∫(1÷(2×X+1))dX = LN(ABS(2×X+1))÷2` |
| `casim steps integrate "(X+1)×(X-2)" X RAD` | `POLYNOMIAL: ∫((X+1)×(X-2))dX = ∫(-X+X^2-2)dX / CHECK: d/dX(-2×X-X^2÷2+X^3÷3) = (X+1)×(X-2) / POLYNOMIAL: ∫((X+1)×(X-2))dX = -2×X-X^2÷2+X^3÷3` |
| `casim steps integrate "5-EXP(3×X)" X RAD` | `SUM: ∫(5-EXP(3×X))dX = ∫(5)dX-∫(EXP(3×X))dX /   CHECK: d/dX(5×X) = 5 /   CONSTANT: ∫(5)dX = 5×X /   EXP: ∫(EXP(3×X))dX = ∫(EXP(U))dU÷3, U=3×X /   CHECK: d/dX(EXP(3×X)÷3) = EXP(3×X) /   EXP: ∫(EXP(3×X))dX = EXP(3×X)÷3 / SUM: ∫(5-EXP(3×X))dX = 5×X-EXP(3×X)÷3` |
| `casim steps integrate "(-3)×SQRT(X)^3" X RAD` | `CONSTANT MULTIPLE: ∫((-3)×SQRT(X)^3)dX = -3×∫(SQRT(X)^3)dX /   POWER: ∫(SQRT(X)^3)dX = 2×X^(5÷2)÷5 / CHECK: d/dX(-6×X^(5÷2)÷5) = (-3)×SQRT(X)^3 / CONSTANT MULTIPLE: ∫((-3)×SQRT(X)^3)dX = -6×X^(5÷2)÷5` |

An integrand the table refuses but integrate answers as a rational function (CAS 013) walks through its partial
fractions (work/013-rational-integrals.md §Steps; more in work/013-steps-examples.txt):
- PARTIAL FRACTIONS rewrites the integrand as partfrac writes it, with partfrac's own pages a level down; it is left
  out when partfrac's answer is the integrand itself in canonical form, and the one term's walk is then the whole;
- SUM, then each term: the polynomial part and each c÷(m×(aX+b)^j) by the table's own steps, the constant c÷m taken
  out first by CONSTANT MULTIPLE;
- a quadratic f with no real root: SPLIT writes (B×X+C)÷f as a multiple of f'÷f and a multiple of 1÷f (CONSTANT
  MULTIPLE when only one is there); LOG DERIVATIVE takes ∫(f'÷f)dX = LN(f), with no ABS since f is never 0;
  COMPLETE THE SQUARE writes f = a×((X+h)^2+k), left out for X^2+k; ARCTANGENT substitutes U=X+h, and gives the ATAN
  with the angle mode's factor;
- each part's CHECK is proved before it prints, and the last line is integrate's answer.

| Command | Prints (lines joined by " / ") |
|---|---|
| `casim steps integrate '(X^2+1)÷(X-1)^3' X RAD` | `PARTIAL FRACTIONS: ∫((X^2+1)÷(X-1)^3)dX = ∫(1÷(X-1)+2÷(X-1)^2+2÷(X-1)^3)dX /   FACTOR: X^3-3×X^2+3×X-1=(X-1)^3 /   FORM: (X^2+1)÷(X^3-3×X^2+3×X-1)=A÷(X-1)+B÷(X-1)^2+C÷(X-1)^3 /   CLEARED: X^2+1=A×(X-1)^2+B×(X-1)+C /     COVER-UP: X=1: 2=C /     COVER-UP: C=2 /     COEFFICIENTS: X^2: 1=A /     COEFFICIENTS: X: 0=-2×A+B /     COEFFICIENTS: X^0: -1=A-B /     COEFFICIENTS: A=1; B=2 /   ANSWER: 1÷(X-1)+2÷(X-1)^2+2÷(X-1)^3 /   SUM: ∫(1÷(X-1)+2÷(X-1)^2+2÷(X-1)^3)dX = ∫(1÷(X-1))dX+∫(2÷(X-1)^2)dX+∫(2÷(X-1)^3)dX /     RECIPROCAL: ∫(1÷(X-1))dX = ∫(1÷U)dU, U=X-1 /     CHECK: d/dX(LN(ABS(X-1))) = 1÷(X-1) /     RECIPROCAL: ∫(1÷(X-1))dX = LN(ABS(X-1)) /     CONSTANT MULTIPLE: ∫(2÷(X-1)^2)dX = 2×∫(1÷(X-1)^2)dX /       POWER: ∫(1÷((X-1)^2))dX = ∫(1÷U^2)dU, U=X-1 /       CHECK: d/dX(-1÷(X-1)) = 1÷(X-1)^2 /       POWER: ∫(1÷(X-1)^2)dX = -1÷(X-1) /     CONSTANT MULTIPLE: ∫(2÷(X-1)^2)dX = -2÷(X-1) /     CONSTANT MULTIPLE: ∫(2÷(X-1)^3)dX = 2×∫(1÷(X-1)^3)dX /       POWER: ∫(1÷((X-1)^3))dX = ∫(1÷U^3)dU, U=X-1 /       CHECK: d/dX(-1÷2÷(X-1)^2) = 1÷(X-1)^3 /       POWER: ∫(1÷(X-1)^3)dX = -1÷2÷(X-1)^2 /     CONSTANT MULTIPLE: ∫(2÷(X-1)^3)dX = -1÷(X-1)^2 /   SUM: ∫(1÷(X-1)+2÷(X-1)^2+2÷(X-1)^3)dX = LN(ABS(X-1))-1÷(X-1)^2-2÷(X-1) / PARTIAL FRACTIONS: ∫((X^2+1)÷(X-1)^3)dX = LN(ABS(X-1))-1÷(X-1)^2-2÷(X-1)` |
| `casim steps integrate '(X+3)÷(X^2+2×X+5)' X RAD` | `SPLIT: ∫((X+3)÷(X^2+2×X+5))dX = 1÷2×∫((2×X+2)÷(X^2+2×X+5))dX+2×∫(1÷(X^2+2×X+5))dX /   LOG DERIVATIVE: ∫((2×X+2)÷(X^2+2×X+5))dX = ∫(1÷U)dU, U=X^2+2×X+5 /   CHECK: d/dX(LN(2×X+X^2+5)) = (2×X+2)÷(X^2+2×X+5) /   LOG DERIVATIVE: ∫((2×X+2)÷(X^2+2×X+5))dX = LN(2×X+X^2+5) /   COMPLETE THE SQUARE: X^2+2×X+5=(X+1)^2+4 /   ARCTANGENT: ∫(1÷(X^2+2×X+5))dX = ∫(1÷(U^2+4))dU, U=X+1 /   CHECK: d/dX(ATAN(X÷2+1÷2)÷2) = 1÷(X^2+2×X+5) /   ARCTANGENT: ∫(1÷(X^2+2×X+5))dX = ATAN(X÷2+1÷2)÷2 / SPLIT: ∫((X+3)÷(X^2+2×X+5))dX = LN(2×X+X^2+5)÷2+ATAN(X÷2+1÷2)` |
| `casim steps integrate '1÷(X^2+4)' X DEG` | `CHECK: d/dX(π×ATAN(X÷2)÷360) = 1÷(X^2+4) / ARCTANGENT: ∫(1÷(X^2+4))dX = π×ATAN(X÷2)÷360` |
| `casim --one-line steps integrate '4×X÷(X^4-1)' X RAD` | `FACTOR: X^4-1=(X+1)×(X-1)×(X^2+1) /   FORM: 4×X÷(X^4-1)=A÷(X+1)+B÷(X-1)+(C×X+D)÷(X^2+1) /   CLEARED: 4×X=A×(X-1)×(X^2+1)+B×(X+1)×(X^2+1)+(C×X+D)×(X+1)×(X-1) /     COVER-UP: A=1 /     COVER-UP: B=1 /     COEFFICIENTS: C=-2; D=0 /   ANSWER: 1÷(X+1)+1÷(X-1)-2×X÷(X^2+1) /     CHECK: d/dX(LN(ABS(X+1))) = 1÷(X+1) /     RECIPROCAL: ∫(1÷(X+1))dX = LN(ABS(X+1)) /     CHECK: d/dX(LN(ABS(X-1))) = 1÷(X-1) /     RECIPROCAL: ∫(1÷(X-1))dX = LN(ABS(X-1)) /       CHECK: d/dX(LN(X^2+1)) = 2×X÷(X^2+1) /       LOG DERIVATIVE: ∫(2×X÷(X^2+1))dX = LN(X^2+1) /     CONSTANT MULTIPLE: ∫(-2×X÷(X^2+1))dX = -LN(X^2+1) /   SUM: ∫(1÷(X+1)+1÷(X-1)-2×X÷(X^2+1))dX = LN(ABS(X-1))+LN(ABS(X+1))-LN(X^2+1) / PARTIAL FRACTIONS: ∫(4×X÷(X^4-1))dX = LN(ABS(X-1))+LN(ABS(X+1))-LN(X^2+1)` |

`steps solve "<text>" X` pages solve's working (work/steps-solve.md). Each line at the left is the equation as it
stands, `…=0`, and each indented line is one factor set to 0, `F=0: X=…`. The polynomials print as a student writes
them, in descending powers. The steps are:
- BOTH SIDES (or POLYNOMIAL for an expression) moves everything to one side and multiplies it out; this is left out
  when the equation was typed that way;
- INTEGER COEFFICIENTS multiplies or divides by what makes the coefficients whole with no common factor, the first
  one positive;
- COMMON FACTOR takes out the root 0's factor X^k;
- LINEAR FACTOR and QUADRATIC FACTOR divide out one factor, to its multiplicity: the division, then the product so
  far (left out when what is left is that factor itself). A factor is found numerically and proven by this division,
  which is exact;
- then each factor = 0, in the order root 0, linear factors ascending by root, quadratics: LINEAR (X^k=0 for the
  root 0 when k > 1; X alone has no line, the product above shows it); QUADRATIC FORMULA, the formula's values (or
  b^2-4ac when it is negative) then the roots, one line when the values are the roots already; LEFT for a factor of
  degree 3 or more, as (F)^k when it is a power;
- PURE POWER (CAS 041), for x^n = c where a factor of degree 3 or more is left: x^n = c, then its real roots as the
  answer prints them, NO OTHER REAL ROOT where the pages above found them all, or NO REAL ROOTS for an even n and
  c < 0;
- BIQUADRATIC (CAS 051), for a×X^4+b×X^2+c left whole: it, then X^2's two values as solve prints a quadratic's roots,
  the smaller first, or NO REAL ROOTS where they are complex and the bit is off; no page where the answer stays PARTIAL;
- ANSWER is solve's own answer.

An equation solve answers with letters as coefficients (CAS 038) pages the same way (CAS 039): BOTH SIDES (or
POLYNOMIAL) with L−R gathered as collect prints it, left out when that is the text as typed; LINEAR at depth 1, with the
answer and the rows of var's coefficient, where it divides; and ANSWER, solve's own line with every row. The typed
text's own rows (LN's A>0, SQRT's A≥0) are in ANSWER only.

| Command | Prints (lines joined by " / ") |
|---|---|
| `casim steps solve "X^2÷2-X÷3=1" X RAD` | `BOTH SIDES: X^2÷2-X÷3-1=0 / INTEGER COEFFICIENTS: (X^2÷2-X÷3-1)×6=0 / INTEGER COEFFICIENTS: 3×X^2-2×X-6=0 /   QUADRATIC FORMULA: 3×X^2-2×X-6=0: X=(2-SQRT(76))÷6; X=(2+SQRT(76))÷6 /   QUADRATIC FORMULA: 3×X^2-2×X-6=0: X=(1-SQRT(19))÷3; X=(1+SQRT(19))÷3 / ANSWER: SOLVED: X=(1-SQRT(19))÷3; X=(1+SQRT(19))÷3` |
| `casim steps solve "X^3-3×X+2" X RAD` | `LINEAR FACTOR: (X^3-3×X+2)÷(X+2)=X^2-2×X+1 / LINEAR FACTOR: (X+2)×(X^2-2×X+1)=0 / LINEAR FACTOR: (X^2-2×X+1)÷(X-1)^2=1 / LINEAR FACTOR: (X+2)×(X-1)^2=0 /   LINEAR: X+2=0: X=-2 /   LINEAR: X-1=0: X=1 (MULT 2) / ANSWER: SOLVED: X=-2; X=1 (MULT 2)` |
| `casim steps solve "X^3-X" X RAD` | `COMMON FACTOR: X×(X^2-1)=0 / LINEAR FACTOR: (X^2-1)÷(X+1)=X-1 / LINEAR FACTOR: X×(X+1)×(X-1)=0 /   LINEAR: X+1=0: X=-1 /   LINEAR: X-1=0: X=1 / ANSWER: SOLVED: X=-1; X=0; X=1` |
| `casim steps solve "(X+3)×(X^3-2×X-5)" X RAD` | `POLYNOMIAL: X^4+3×X^3-2×X^2-11×X-15=0 / LINEAR FACTOR: (X^4+3×X^3-2×X^2-11×X-15)÷(X+3)=X^3-2×X-5 / LINEAR FACTOR: (X+3)×(X^3-2×X-5)=0 /   LINEAR: X+3=0: X=-3 /   LEFT: X^3-2×X-5=0: DEGREE 3 LEFT / ANSWER: PARTIAL, DEGREE 3 LEFT: X=-3` |
| `casim steps solve "X^4+X^2=0" X RAD` | `COMMON FACTOR: X^2×(X^2+1)=0 /   LINEAR: X^2=0: X=0 (MULT 2) /   QUADRATIC FORMULA: X^2+1=0: 0^2-4×1×1=-4<0 /   QUADRATIC FORMULA: X^2+1=0: NO REAL ROOTS / ANSWER: SOLVED, 2 CPLX: X=0 (MULT 2)` |
| `casim steps solve "X+1=X+2" X RAD` | `BOTH SIDES: -1=0 / ANSWER: NO SOLUTION` |
| `casim steps solve "(X^2-2)^2" X RAD` | `POLYNOMIAL: X^4-4×X^2+4=0 / QUADRATIC FACTOR: (X^4-4×X^2+4)÷(X^2-2)^2=1 / QUADRATIC FACTOR: (X^2-2)^2=0 /   QUADRATIC FORMULA: X^2-2=0: X=-SQRT(8)÷2; X=SQRT(8)÷2 /   QUADRATIC FORMULA: X^2-2=0: X=-SQRT(2) (MULT 2); X=SQRT(2) (MULT 2) / ANSWER: SOLVED: X=-SQRT(2) (MULT 2); X=SQRT(2) (MULT 2)` |
| `casim steps solve "(X-1)×(X^3+X+1)^2" X RAD` | `POLYNOMIAL: X^7-X^6+2×X^5-X^3+X^2-X-1=0 / LINEAR FACTOR: (X^7-X^6+2×X^5-X^3+X^2-X-1)÷(X-1)=(X^3+X+1)^2 / LINEAR FACTOR: (X-1)×(X^3+X+1)^2=0 /   LINEAR: X-1=0: X=1 /   LEFT: (X^3+X+1)^2=0: DEGREE 6 LEFT / ANSWER: PARTIAL, DEGREE 6 LEFT: X=1` |
| `casim --one-line steps solve "X^3-3×X+2" X RAD` | `LINEAR FACTOR: (X+2)×(X^2-2×X+1)=0 / LINEAR FACTOR: (X+2)×(X-1)^2=0 /   LINEAR: X+2=0: X=-2 /   LINEAR: X-1=0: X=1 (MULT 2) / ANSWER: SOLVED: X=-2; X=1 (MULT 2)` |
| `casim steps solve "V=I×R" R RAD` | `BOTH SIDES: -I×R+V=0 /   LINEAR: -I×R+V=0: R=V÷I; I≠0 / ANSWER: SOLVED: R=V÷I; I≠0` |

`steps partfrac "<n÷d>" X` pages partfrac's working (work/steps-partfrac.md), as a student writes it, with the
polynomials multiplied out in descending powers. The steps are:
- COMMON FACTOR: the gcd of n and d out, with cancel's rows (left out when it is 1);
- POLYNOMIAL PART: the division n÷d = q + r÷d (left out when n÷d is proper);
- FACTOR: d as its factors over Q, in partfrac's order (left out when d is one factor);
- FORM: r÷d as an unknown numerator over each factor's powers, the letters A, B, … skipping the variable;
- CLEARED: the form multiplied by d;
- COVER-UP, indented: each linear factor's root put in the cleared form, which leaves only its highest power's
  unknown, then its value;
- COEFFICIENTS, indented: what cover-up left, by equating the coefficients of each power of X (every power, so the
  last ones check the values), then their values;
- ANSWER is partfrac's own answer. A fraction that is already one factor to the first power goes straight to it.

Every page returns PARTIAL when partfrac does.

| Command | Prints (lines joined by " / ") |
|---|---|
| `casim steps partfrac "(X^4+1)÷(X^3+1)" X RAD` | `POLYNOMIAL PART: (X^4+1)÷(X^3+1)=X+(-X+1)÷(X^3+1) / FACTOR: X^3+1=(X+1)×(X^2-X+1) / FORM: (-X+1)÷(X^3+1)=A÷(X+1)+(B×X+C)÷(X^2-X+1) / CLEARED: -X+1=A×(X^2-X+1)+(B×X+C)×(X+1) /   COVER-UP: X=-1: 2=3×A /   COVER-UP: A=2÷3 /   COEFFICIENTS: X^2: -2÷3=B /   COEFFICIENTS: X: -1÷3=B+C /   COEFFICIENTS: X^0: 1÷3=C /   COEFFICIENTS: B=-2÷3; C=1÷3 / ANSWER: X+2÷(3×(X+1))-(2×X-1)÷(3×(X^2-X+1))` |
| `casim steps partfrac "(3×X+5)÷((X-3)×(X+4))" X RAD` | `FACTOR: X^2+X-12=(X+4)×(X-3) / FORM: (3×X+5)÷(X^2+X-12)=A÷(X+4)+B÷(X-3) / CLEARED: 3×X+5=A×(X-3)+B×(X+4) /   COVER-UP: X=-4: -7=-7×A /   COVER-UP: A=1 /   COVER-UP: X=3: 14=7×B /   COVER-UP: B=2 / ANSWER: 1÷(X+4)+2÷(X-3)` |
| `casim steps partfrac "(X^2-1)÷((X-1)×(X+2))" X RAD` | `COMMON FACTOR: (X^2-1)÷(X^2+X-2)=(X+1)÷(X+2); X=1 / POLYNOMIAL PART: (X+1)÷(X+2)=1-1÷(X+2) / ANSWER: 1-1÷(X+2); X=1` |
| `casim steps partfrac "(X+1)÷(X^2+1)" X RAD` | `ANSWER: (X+1)÷(X^2+1)` |
| `casim --one-line steps partfrac "(3×X+5)÷((X-3)×(X+4))" X RAD` | `FACTOR: X^2+X-12=(X+4)×(X-3) / FORM: (3×X+5)÷(X^2+X-12)=A÷(X+4)+B÷(X-3) / CLEARED: 3×X+5=A×(X-3)+B×(X+4) /   COVER-UP: A=1 /   COVER-UP: B=2 / ANSWER: 1÷(X+4)+2÷(X-3)` |

### pdiv, pgcd, cancel: polynomial division

The polynomials are read as solve reads them, with degree ≤ 12 and coefficients ≤ 10^7.
- **pdiv** prints `q; r` with f = q×g + r and deg r < deg g, checked exactly. Dividing by 0 is UNDEFINED.
- **pgcd** prints the greatest common divisor, primitive with a positive leading coefficient. It is accepted only
  when it divides both exactly.
- **cancel** takes `n÷d` and prints it reduced by the gcd, then each value the cancelling removed: `X=a` for a
  rational root of the gcd, and `p=0` for the rest of the gcd.

Statuses: UNDEFINED, NOT_POLYNOMIAL, NOT_NUMERIC, NO_ROOM, BAD_ARG, TOO_LONG.

| Command | Prints |
|---|---|
| `casim pdiv "X^3+2" X "X-1" RAD` | `X+X^2+1; 3` |
| `casim pdiv "X^2+1" X "0" RAD` | `UNDEFINED` |
| `casim pgcd "X^3-X" X "X^2+2×X+1" RAD` | `X+1` |
| `casim cancel "(X^2-1)÷(X^2+2×X+1)" X RAD` | `(X-1)÷(X+1); X=-1` |
| `casim cancel "(X^4-4)÷(X^2-2)" X RAD` | `X^2+2; X^2-2=0` |
| `casim cancel "0÷(X+1)" X RAD` | `0; X=-1` |

### partfrac: partial fractions over the rationals

partfrac reads `n÷d` as cancel does (or a polynomial) and writes it as a polynomial part and a sum of proper fractions
over d's factors over Q (work/012-partial-fractions.md):
- a common factor of n and d comes out first, and the values it removed follow as cancel's rows (`; X=1`);
- the polynomial part comes first, descending, each coefficient a whole number or p÷q after its power (`3×X÷2+9÷2`);
- then each factor F of d to the power k, as a term over F^j for j = 1 to k, ascending: `c×(N)÷(m×(F)^j)`, with N a
  primitive integer polynomial of degree below F's, its lead positive, in parentheses only when it is a sum, the sign
  out front, and c and m left out when 1;
- the factors in order of their roots: the linear ones by root ascending (X is the root 0, in its place among them),
  then the quadratics by their coefficients (a, b, c), then the rest;
- the answer is checked exactly against n÷d before it prints (n = q×d + r, and each factor's numerators against r);
  a factor of degree 4 or more that factor cannot prove
  irreducible gives PARTIAL, with the answer still exact over the factors found.

It takes the same bounds as cancel. Statuses: PARTIAL, UNDEFINED, NOT_POLYNOMIAL, NOT_NUMERIC, NO_ROOM (also when the
exact arithmetic passes 2^62), BAD_ARG, TOO_LONG.

| Command | Prints |
|---|---|
| `casim partfrac "(3×X+5)÷((X-3)×(X+4))" X RAD` | `1÷(X+4)+2÷(X-3)` |
| `casim partfrac "(X^4+1)÷(X^3+1)" X RAD` | `X+2÷(3×(X+1))-(2×X-1)÷(3×(X^2-X+1))` |
| `casim partfrac "(7×X^2+9×X-1)÷(3×X-2)^4" X RAD` | `7÷(9×(3×X-2)^2)+55÷(9×(3×X-2)^3)+73÷(9×(3×X-2)^4)` |
| `casim partfrac "(X^2-1)÷((X-1)×(X+2))" X RAD` | `1-1÷(X+2); X=1` |
| `casim partfrac "1÷(1-X^4)" X RAD` | `1÷(4×(X+1))-1÷(4×(X-1))+1÷(2×(X^2+1))` |

### taylor: a Taylor polynomial

`taylor "<text>" X A N` is the Taylor polynomial of the text in X about the point A, to order N (0 to 12;
work/014-taylor.md): c_0 + c_1×(X-A) + … + c_N×(X-A)^N, each c_k = f^(k)(A)÷k! exact (derive's derivatives, valued at A
as a definite integral's bound is). It prints in ascending powers of (X-A), or of X when A is 0, each term in canonical
form, a zero term left out and a coefficient of 1 not written; 0 when every term is 0. A is a real constant read as
defint's bounds (π÷3, -2, SQRT(2)); other letters in the text are constants. DEG and GRAD carry their factor, as derive
does.
Statuses: UNDEFINED (the text or one of its derivatives up to N has no value at A: a removable singularity such as
SIN(X)÷X at 0, a function outside its domain such as LN(X) at 0 or X×LN(X) at 0, a fractional power of a negative
number, TAN at its poles, or ABS's corner, so ABS(X) at 0 has no first derivative), UNDECIDED (an SGN(0) it can't
decide, below), NOT_DIFFERENTIABLE for a name derive refuses (X!, IP), NO_ROOM (a derivative outgrows the arena, or its
text the buffer between steps: a nested composition at a high order), TOO_LONG, and
BAD_ARG (an equation, a letter in A, or N outside 0 to 12). The typed text decides UNDEFINED: X÷X at 0 is UNDEFINED,
though its canonical form is 1.

ABS's derivative is SGN, which has no value where its argument is 0 (CAS 016). SGN is bounded, so beside a factor that
is 0 there it is 0: X×ABS(X)'s derivative ABS(X)+X×SGN(X) is 0 at 0, and order 1 answers 0. Its second derivative,
2×SGN(X), jumps at 0, so order 2 is UNDEFINED, as ABS(X) is at order 1: a lone SGN(u), u changing sign at A, is a jump.
Any other SGN(0) is UNDECIDED, never a wrong answer: ABS(X)^2 is X^2, but its second derivative holds SGN(X)^2;
K×ABS(X) depends on whether K is 0; and ABS(X)-SQRT(X^2), which is 0, has a second hole beside the corner that cancels
it. In the same way a 0÷0 that appears only in a derivative's formula says that formula can't tell, and is UNDECIDED:
X×SQRT(X^2)'s derivative holds X^2×(X^2)^(-1÷2) at 0, where the true f'(0) is 0. A c÷0 with c not 0 is proof:
X^(3÷2) to order 2 (0.75×X^(-1÷2) at 0) is UNDEFINED, and so is any hole in the typed text (X÷X). UNDECIDED is sound but
can be less than the truth, and where the derivatives can't tell, the series route below often can.

Each derivative is larger than the last, and nested functions grow fastest. In an 8,800-byte arena (and
at 8,192), TAN, ASIN, LN(COS(X)), 1÷(1+X^2) and EXP(X^2) reach order 12 by derivatives; EXP(SIN(X)) stops after order 7
and SIN(COS(X)) after 6. A long answer is TOO_LONG first: COS(X) about π÷3 carries SQRT(3) in every other term.

**The series route (CAS 021, work/021-series.md).** Where the derivatives refuse (NO_ROOM or UNDECIDED, never another
status), taylor composes power series instead: the text at X = A + t as t^v × (c_0 + c_1×t + …), each c_i a canonical
constant, built part by part (sums and products term by term, a power by J. C. P. Miller's recurrence, SIN, COS, EXP and
the hyperbolic functions by their pairs' recurrences, LN and the inverse functions by integrating their derivatives).
ABS and SGN take the sign of their argument's leading coefficient, so ABS(X)^2 to order 2 is X^2, and where they read a
sign the text is made again from below (X = A - t): sides that differ by a decided amount at an order to N are
UNDEFINED (SQRT(X^2) to order 1). A leading coefficient whose sign it must know (a divisor, a radical, ABS) is decided
only when its value is past 8 times a bound on its error, carried beside it; otherwise the derivatives' status stands
(K×ABS(X) stays UNDECIDED). The typed text's holes are decided first, as before (SIN(X)÷X at 0 is UNDEFINED, not 1). An
answer reached both ways is the same polynomial, though not always printed the same way. EXP(SIN(X)) answers to order 12
in the calculator's arena; what the series route can't reach (a fractional power of t, a logarithm's t^-1, a constant it
can't decide) keeps the derivatives' NO_ROOM or UNDECIDED.

**Signs decided by value (CAS 022, work/022-signs.md).** taylor, limit and sum decide a constant's sign, or whether it
is 0, as the series route does: a number decides itself, a constant whose form is 0 is 0, and any other constant is
nonzero only when its value is past 8 times the bound on its error; otherwise the operation is UNDECIDED. An exact zero
the canon doesn't know, such as 10^25×SIN(1)^2+10^25×COS(1)^2-10^25, rounds to a small residue, and before CAS 022 it
was taken for a number: a pole where there is none, a corner missed, a limit's two sides judged different. A value
past decimal128's range (EXP(-20000)) is no value computed, so it decides nothing either. taylor's look at each typed
part sizes a constant 8 levels deep, so a deeper one (LN(2+LN(2+…)) nested 21 times, at 0) is UNDECIDED. A fold that
only rewrites (ABS and SGN of a constant) keeps the function when the sign isn't decided.

**A power with an irrational exponent (CAS 075, work/075-status.md)** has a value and a bound of its own where the base is shown
to be above 0: limit X^π at 2 is `2^π`, simplify ABS(2^π-9) is `-2^π+9`, and solve X^2=2^π-9 is `NO REAL ROOTS`. The base's
error and the exponent's are both in the bound, so a sum that is 0 by a law of powers, such as 4^π-2^(2×π), gets no sign, and
neither does a power whose base may be 0. A number below 0 to a power counts as not real only where the exponent is shown not to be whole:
(-2)^(LN(4)÷LN(2)) is 4, and solve X÷(X-(-2)^(LN(4)÷LN(2)))=0 is `UNDECIDED`. 0^e goes by the sign of e in the same way: 0^π is `0`, 0^(-π) is `UNDEFINED`, and 0^K
stays as it is.

**A typed root or LN of a number below 0 (CAS 075)** makes solve's line `UNDEFINED`: X^2+SQRT(1-π)×X=0, also where solve finds no real
root. With the complex bit it has a value, which solve doesn't work with yet: the line is refused, `NOT_NUMERIC` or
`NOT_POLYNOMIAL`.

**Conditions (CAS 023, work/023-conditions.md).** Other letters are constants, and an answer that holds only where a
letter expression isn't 0 is given with that condition as a row after "; ", as sum prints its rows: taylor 1÷(K+X) at
0 is `1÷K-X÷K^2; K≠0`. LN's, LOG's and SQRT's argument and a fractional power's base must be above 0 (`K>0`, which
says K≠0 too). A row is solved for its letter where that is plain (`K≠1`; `K≠-1; K≠1` for K^2-1; `K<1` for LN(1-K+X);
none for K^2+1, never 0), and otherwise written as canon prints it (`COS(K)≠0` for TAN's pole). taylor's rows come from
the typed text at A, as its rule 7 reads it: a divisor, ABS's and SGN's corner (from order 1, and only where the
argument holds the variable: ABS(K)×SQRT(1+X) has no row), TAN's pole, LN's, LOG's and SQRT's argument, ASIN's, ACOS's and
ATANH's (`ABS(K)<1`) and ACOSH's (`K>1`), and the base of a power whose exponent isn't whole or holds X: A^π×X and A^X
have `A>0` (CAS 073). X^K at 0 is UNDECIDED, as K's sign decides whether it has a value there; (X+K)^K at 0 has no row, as
in limit. Where a part that folds away has values on one side only, the answer holds on that side: SQRT(X)^2 at 0 is X. At
order 0, 0^0 counts as 1, as everywhere in casim, so X^X and 0^X at 0 are 1 (0^X since CAS 076). From order 1 on the text must have values on
one side of A at least (CAS 076): (-X^2)^(5÷2) and (-ABS(X))^(5÷2) at 0 have none and are UNDEFINED, X^(5÷2) is `0`. A letter's condition
for them is a row where both sides need it, or the one side that has values: (K×X^2)^(5÷2) at 0 is `0; K>0`, and (K×X)^(5÷2) has no row, as
each K but 0 gives it one side. A row says
where each part of the typed f is well behaved, so an answer can hold at a K its rows leave out: taylor K×ABS(K+X) to
order 1 is `K×ABS(K)+K×X×SGN(K); K≠0`, and at K = 0, where ABS(K+X) has its corner, f is 0 and so is the answer. limit's come from its walk: each division by a letter's value, the two sides apart (UNDEFINED with its rows),
and the answer's own denominators. A sign isn't a condition: an answer that flips with a letter's sign (X^K at 0+,
EXP(K×X) at ∞) stays UNDECIDED. The typed text's divisors count too (CAS 035): SIN(K×X)÷SIN(K×X) at 0 is `1; K≠0`,
since at K = 0 its divisor is 0 for every X. More than 8 rows is NO_ROOM, and an answer with its rows past 191 bytes TOO_LONG.

Between steps each derivative is kept as text, in one of two buffers at the arena's top. They are 384 bytes each, and
1,024 in an arena of 16,384 bytes or more (CAS 016): the host and the web library, whose arena is 65,536, not the
calculator. EXP(SIN(X))'s eighth derivative is 416 bytes as text, so it reaches order 9 in a 16,384-byte arena and not
in 16,383. On the calculator both buffers come out of its arena, and a bigger buffer answers fewer: measured on 600 seeded
cases of each kind at 8,192 bytes, the arena before Michael's cas-arena-8800 (casim #7916, on 4b91739), cases answered:

| Cases (600 each) | 8,192 B, buffers 384 / 768 / 1,024 | 65,536 B, buffers 384 / 768 / 1,024 |
|---|---|---|
| taylor | 496 / 486 / 478 | 521 / 557 / 567 |
| limit | 499 / 499 / 499 | 514 / 514 / 514 |
| 0÷0 compositions (limit) | 342 / 342 / 342 | 359 / 359 / 359 |

Every NO_ROOM at 8,192 bytes is the arena's. Repeated derivatives grow faster than the buffers: of taylor's 104, 33
don't answer even in 1 MiB with 1,024-byte buffers (X^3 inside, order 9 or 10).

| Command | Prints |
|---|---|
| `casim taylor 'SIN(X)' X 0 7 RAD` | `X-X^3÷6+X^5÷120-X^7÷5040` |
| `casim taylor '1÷(K+X)' X 0 1 RAD` | `1÷K-X÷K^2; K≠0` |
| `casim taylor 'LN(K+X)' X 0 1 RAD` | `LN(K)+X÷K; K>0` |
| `casim taylor 'LN(X)' X 1 4 RAD` | `(X-1)-(X-1)^2÷2+(X-1)^3÷3-(X-1)^4÷4` |
| `casim taylor 'COS(X)' X 'π÷3' 3 RAD` | `1÷2-(X-π÷3)×SQRT(3)÷2-(X-π÷3)^2÷4+(X-π÷3)^3×SQRT(3)÷12` |
| `casim taylor '1÷(1-X)' X -2 3 RAD` | `1÷3+(X+2)÷9+(X+2)^2÷27+(X+2)^3÷81` |
| `casim taylor 'SIN(X)' X 0 3 DEG` | `X×π÷180-X^3×π^3÷34992000` |
| `casim taylor 'EXP(K×X)' X 0 3 RAD` | `1+K×X+K^2×X^2÷2+K^3×X^3÷6` |
| `casim taylor 'SIN(X)÷X' X 0 4 RAD` | `UNDEFINED` |
| `casim taylor 'X÷X' X 0 2 RAD` | `UNDEFINED` |
| `casim taylor 'EXP(SIN(X))' X 0 8 RAD` | `1+X+X^2÷2-X^4÷8-X^5÷15-X^6÷240+X^7÷90+31×X^8÷5760` |
| `casim taylor 'X×ABS(X)' X 0 1 RAD` | `0` |
| `casim taylor 'X×ABS(X)' X 0 2 RAD` | `UNDEFINED` |
| `casim taylor 'ABS(X)^2' X 0 2 RAD` | `X^2` |
| `casim taylor 'SQRT(X^2)' X 0 1 RAD` | `UNDEFINED` |
| `casim taylor 'K×ABS(X)' X 0 1 RAD` | `UNDECIDED` |
| `casim taylor '1÷((10^25×SIN(1)^2+10^25×COS(1)^2-10^25)+X)' X 0 1 RAD` | `UNDECIDED` |
| `casim taylor '1÷(SIN(1)+X)' X 0 1 RAD` | `1÷SIN(1)-X÷SIN(1)^2` |
| `casim taylor '1÷(EXP(-20000)+X)' X 0 1 RAD` | `UNDECIDED` |

### limit: a limit at a point or at ±∞

`limit "<text>" X A S` is the limit of the text as X goes to A (work/015-limits.md). A is a real constant read as
defint's bounds (0, 1÷2, π÷3, -2), or `∞` or `-∞`. S is the side: `+` from above, `-` from below, or `''` (empty) for
both, which must agree; at ∞ and -∞ the side is implied and S is `''`. The answer is exact, in canonical form (EXP(1),
π÷2, -1÷6, 0.5), or `∞` or `-∞`; other letters in the text are constants. DEG and GRAD carry their factor, as derive
does: ATAN(X) at ∞ is 90 in DEG.

Where every part of the text has a value at A, that's the limit, even where the typed text as a whole has none: X÷X
at 0 is 1 (taylor answers UNDEFINED there; it answers about f where f is defined, and limit answers the removable
question). A part with no value isn't continuity even when the whole folds it away: (X-π÷2)×TAN(X) at π÷2 is -1, not
0. Otherwise the walk
takes the text by its parts: sums, products and powers by their parts' limits; functions by continuity and by their
ends (LN(0+) is -∞, EXP(-∞) is 0); 0÷0 and ∞÷∞ by L'Hôpital, at most 12 steps; 0×∞ as a quotient; B^E with X in E as
EXP(E×LN(B)); at ∞ a polynomial by its leading term; an ∞-∞ with a square root by its conjugate; at a point, an
∞-∞ that neither term dominates over one denominator (CAS 016: 1÷X-1÷SIN(X) is (SIN(X)-X)÷(X×SIN(X)), then
L'Hôpital, which there keeps the numerator and denominator apart). The side near A comes
from the first derivative that isn't 0 there, so 1÷X at 0 is ∞ from above, -∞ from below, and has no two-sided limit.

Before the walk, the typed text's domain is read (CAS 035, work/035-typed-domain.md). Each part with one gives a
condition on its argument u: a divisor's u ≠ 0, LN's and LOG's u > 0, a root's u ≥ 0, ASIN's and ACOS's ABS(u) ≤ 1,
ACOSH's u ≥ 1, ATANH's ABS(u) < 1 and TAN's COS(u) ≠ 0. A side asked with no real value near A is UNDEFINED, and
two-sided limits ask both: SQRT(X) at -1 is UNDEFINED, and at 0 it is UNDEFINED two-sided and 0 from above. A point
hole needs nothing (X÷X at 0 is 1). A condition in other letters only is CAS 023's row, with ≥ written as > and
ABS(u) ≤ 1 as ABS(u)<1, which is stricter at the edge: SQRT(Y)^2×X at 1 is `Y; Y>0`. One that holds X and a letter
is read near A, so EXP(LN(X×Y)) at 0 is `0; Y>0` from above, `0; Y<0` from below and UNDEFINED two-sided. A divisor
that some letter's value makes 0 for every X near A leaves the text no value there, so that value gets a row:
SIN(K×X)÷SIN(K×X) at 0 is `1; K≠0`. A k that is a letter, its power, or linear in one letter is tried at k = 0
(CAS 036), so (SIN((Y-1)×X)+1)÷(SIN((Y-1)×X)+1) at 0 is 1, with no row, as it is 1 everywhere at Y = 1. A k in two
letters, or a letter's square, gets its row untried, which is never wrong and only stricter than it needs to be:
(SIN((Y-Z)×X)+1)÷(SIN((Y-Z)×X)+1) at 0 is `1; Y-Z≠0`. Where it can't be decided the answer is UNDECIDED, as for
(Y×SIN(X)-SIN(Y×X))÷(Y×SIN(X)-SIN(Y×X)) at 0, whose divisor is 0 for every X at Y = 1 and at Y = -1.

**Powers with X in the exponent (CAS 073, work/073-status.md).** X runs through all real numbers, not only the whole ones,
so u^X has values near A only where u > 0: K^X at 0 is `1; K>0`, X^X at 0 is 1 from above and UNDEFINED from below, and
(-2)^X and (-1÷2)^X are UNDEFINED everywhere, also at ∞, where the sequence (-1÷2)^1, (-1÷2)^2, … goes to 0 (sum takes
whole numbers). 0^u is 0 where u > 0 and has no value where u < 0, so 0^X at 0 is 0 from above and has no limit from both
sides, and 0^X at ∞ is 0. Inside a longer text it is that 0 too (CAS 076), where u is shown not to be 0 beside A: 0^X÷0^X at 1 is UNDEFINED, as its divisor is 0 there. Where
u may be 0 all along, 0^u may be 0^0, and the limit is UNDECIDED: 0^((SIN(X)^2+COS(X)^2-1)^2). A number below 0 to a power is UNDEFINED only where the exponent is shown to
change near A, or far out for ∞ and -∞: (-2)^(SIN(X)^2+COS(X)^2) is UNDECIDED, and so is (-2)^(SQRT((X-3)^2)-X) at ∞, whose exponent is -3 from 3
on. 0^0 counts as 1 in limit, as
everywhere in casim, so 0^(0^X) at 1 is `1`, and (0^X)^0 as well. X^K at 0 depends on K's sign and is UNDECIDED, and so are SIN(X)×X^K and X×LN(X^K). An
exponent with a letter and without X, on a base that may be negative, gets no row, as none can say "K>1, or K whole":
(X+K)^K at -1 is (K-1)^K, and X^K×X^(-K) at 0 is 1.

**ABS near the point (CAS 076, work/076-status.md).** Where the sign of u is told on a side of A, or on the way to ∞ or -∞, ABS(u) is read as u or as -u there:
1÷(X-ABS(X)) at 1 is UNDEFINED, as its divisor is 0 for every X near 1, and at 0 it is `-∞` from below. (K×ABS(X))^(5÷2) at 0 is
`0; K>0`. A limit from both sides reads it for each side by itself: (1-COS(ABS(X)))÷X^2 at 0 is `1÷2`, and SIN(ABS(X))÷X is UNDEFINED. An ABS that holds another letter, as ABS(K×X), isn't read that way.

Where the walk refuses (NO_ROOM or UNDECIDED), limit takes taylor's series route (CAS 021) on each side asked: the text
at X = A ± t as t^v × (c_0 + c_1×t + …), whose limit is 0 for v above 0, c_0 for v = 0, and ∞ or -∞ by c_0's decided
sign for v below 0; at ∞ and -∞ the text at X = ±1÷t. Two sides must agree, as the walk's must. So 1÷X^2-1÷SIN(X)^2 at
0 is -1÷3 in the calculator's arena, where L'Hôpital runs out of room. It has no asymptotic scales: X^13÷EXP(X) and
LN(X)÷X at ∞ are the walk's, and SIN(X)÷X at ∞ stays UNDECIDED. A constant's sign is decided as in taylor (CAS 022):
the walk's orders, leading terms and quotients, and the two sides' agreement, refuse (UNDECIDED) on a constant the
bound can't decide.

Statuses: UNDEFINED means there is no limit, and only where that's proven: the one-sided limits differ (1÷X at 0), a
side asked has no real value (SQRT(X) at -1), or SIN, COS or TAN of an argument going to ±∞ (SIN(X) at ∞, SIN(X)+1, 2×SIN(X), COS(1÷X) at 0). With a letter it can be
proven only for some values: then out holds the condition rows (K×ABS(X)÷X at 0 is `UNDEFINED; K≠0`, CAS 023). UNDECIDED means the walk
couldn't decide: more than 12 L'Hôpital steps, an ∞-∞ the rewrites don't resolve, a damped oscillation (SIN(X)÷X at ∞
is 0, but by the squeeze theorem, which the walk doesn't have), a divisor a letter's value might make 0 for every X,
or a form it doesn't cover. NOT_DIFFERENTIABLE: a name
derive refuses (X!, IP), since L'Hôpital derives. BAD_ARG: an equation, a letter in A, a side other than `+`, `-` and
`''`, or a side at ∞.

| Command | Prints |
|---|---|
| `casim limit 'SIN(X)÷X' X 0 '' RAD` | `1` |
| `casim limit '(SIN(X)-X)÷X^3' X 0 '' RAD` | `-1÷6` |
| `casim limit '1÷X' X 0 + RAD` | `∞` |
| `casim limit '1÷X' X 0 '' RAD` | `UNDEFINED` |
| `casim limit 'X×LN(X)' X 0 + RAD` | `0` |
| `casim limit '(2×X^2+1)÷(3×X^2-X)' X ∞ '' RAD` | `2÷3` |
| `casim limit 'SQRT(X^2+X)-X' X ∞ '' RAD` | `1÷2` |
| `casim limit '(1+3÷X)^X' X ∞ '' RAD` | `EXP(3)` |
| `casim limit 'ATAN(X)' X -∞ '' DEG` | `-90` |
| `casim limit 'TAN(X)' X 'π÷2' - RAD` | `∞` |
| `casim limit 'SIN(X)' X ∞ '' RAD` | `UNDEFINED` |
| `casim limit 'SIN(X)÷X' X ∞ '' RAD` | `UNDECIDED` |
| `casim limit '((10^25×SIN(1)^2+10^25×COS(1)^2-10^25)+X)÷X' X 0 '' RAD` | `UNDECIDED` |
| `casim limit 'SQRT(X)' X -1 '' RAD` | `UNDEFINED` |
| `casim limit 'EXP(LN(X×Y))' X 0 + RAD` | `0; Y>0` |
| `casim limit 'SIN(K×X)÷SIN(K×X)' X 0 '' RAD` | `1; K≠0` |
| `casim limit '(10^25×SIN(1)^2+10^25×COS(1)^2-10^25)×ABS(X)÷X' X 0 '' RAD` | `UNDECIDED` |
| `casim limit '1÷X-1÷SIN(X)' X 0 '' RAD` | `0` |
| `casim limit 'SIN(K×X)÷(K×X)' X 0 '' RAD` | `1; K≠0` |
| `casim limit 'K×ABS(X)÷X' X 0 '' RAD` | `UNDEFINED; K≠0` |
| `casim limit '1÷LN(1+X)-1÷X' X 0 '' RAD` | `1÷2` |

### sum: a sum in closed form, or exactly

`casim sum "<text>" K LO HI RAD` (CAS 018, `casim_sum`) is the sum of the text for K = LO, LO+1, ..., HI. LO is a
whole number or an expression free of K; HI the same, or `∞`. With both bounds whole and at most 64 terms apart, the
terms are added exactly, each the typed text at its value, in the angle mode (so Σ SIN(30×K) in DEG uses CAS 008's
exact values); HI below LO is the empty sum, 0. A longer sum has the same rows: Σ Y^K×Y^(-K) from 1 to 100 is `100; Y≠0`.
Otherwise the sum needs a closed form: a polynomial times a geometric
term, q(K)×B^K (q to degree 12, B a constant), by an antidifference checked exactly; a rational
function through partfrac, when its fractions telescope (each class of shifts whose coefficients sum to 0). The answer
is expanded, with the telescoped fractions kept as they are. A closed form to N holds from N = LO-1, the empty sum, up.
Below that it is the formula carried on: where it and the subtracting convention (the sum from LO to N as minus the sum
from N+1 to LO-1) both have a value they agreed in every case measured (work/sum-below-lo.tsv), and each can have a
value where the other has none.

To ∞, |B| < 1 converges and a telescoping class always does; Σ 1÷(K×(K+1)) from 1 is 1. A sum that grows is `∞` or
`-∞`, as limit prints them; UNDEFINED where the partial sums swing ((-1)^K, (-2)^K), as limit's "no limit"; UNDECIDED
on a tie (2^K+(-2)^K) or a sign it can't tell (A×K), and for a constant ratio whose sign isn't decided (CAS 023: 1 plus
an identity scaled to 10^30, 1+10^30×SIN(1)^2+10^30×COS(1)^2-10^30, is 1.0002 against a bound of 2).
UNDEFINED also for a pole in the range: Σ 1÷(K×(K+1)) from 0, and
Σ 1÷(K-5) from 1 to N, which has a value for N < 5 but not for any N past it.

A letter in the ratio (Σ X^K) is answered with its condition, as rows after the answer, as CANCEL prints the values
it removed: `X≠1` where the ratio is 1 (X≠-1 too for X^(2×K)), and to ∞ `ABS(X)<1` where it converges (`ABS(X)>1` for
X^(-K)). Between whole bounds the sum term by term comes first (Σ X^K from 1 to 3 is X+X^2+X^3, true for every X);
the closed form and its row only when that doesn't fit. A letter of the ratio gets `X≠0` only where a term from LO
divides by it: Σ K×X^(K-1) and, in two letters, Σ Y^K×X^(K-1) from 1 have a value at X = 0 and show none (CAS 018's
shift, and CAS 024's for a ratio in two letters or more), while from 0 the first term is 1÷X and the row stands.
Whatever else the ratio holds, the row stands too (CAS 025): Σ K×(SQRT(2)×X×Y)^K÷Y from 0 prints `Y≠0`, and so does
a letter at a negative power, whose terms divide by it from some K on: Σ (X÷Y)^K÷Y from 0 is `-1÷(X-Y); Y≠0;
ABS(X÷Y)<1`, since a row with no value at Y = 0 can't exclude it. A term is read as canon reads it, with its powers
merged and nothing cancelled after, so K×(X×Y)^K÷Y at K = 0 is 0×Y^(-1), with no value at Y = 0. The typed text's
domain is read as typed (CAS 035, work/035-typed-domain.md): a divisor, LN's and LOG's argument, a root, the arguments
of ASIN, ACOS, ACOSH and ATANH, and TAN's pole each give a row in the other letters, unless a row already says it or
the answer shows the hole itself. So Σ (Y÷Y)^K from 1 to N is `N; Y≠0`, Σ K×Y^K÷Y from 0 to 3 is `2×Y+3×Y^2+1; Y≠0`,
and Σ (Z×EXP(LN(Y))+1)^K from 0 to ∞ is `-1÷Y÷Z; Y>0; ABS(Y×Z+1)<1`. Summed term by term, the text is read with each
K put in, so an exponent in K counts too: Σ Y^K×Y^(-K) from -1 to 1 is `3; Y≠0`. The closed form reads it as typed
too (CAS 037, work/037-wrong-values.md): where the exponent is negative for a K from LO, the power's base gets a row,
so Σ Y^K×Y^(-K) from 1 to N is `N; Y≠0`, and Σ (Y×SQRT(Z))^K×SQRT(Z) from -1 gains `Z≠0` for its K = -1 term. The
line without the row would have a value where the sum has none, so the row never gives way, and it excludes its
point at every N. A divisor in K alone that canon cancels, 0 at a whole K in range, makes the sum UNDEFINED, as a
divisor it keeps does: Σ ((K+1)^2-1)÷((K+1)-1) from 0 to N, like Σ 1÷(K-2). The rows count toward the 191 bytes.
A term-by-term line they take past it gives way to the closed form (Σ (ACOS(Z)^2×Y)^K÷ACOS(Z) from 1 to 12, whose 12
terms and `ACOS(Z)≠0` take 198), and any other line they take past it is TOO_LONG. A factor of the ratio that holds a
letter gets its own row where a term from LO divides by it (CAS 026): Σ K×(SIN(Z)×Y)^K÷SIN(Z) from 0 starts with
0×SIN(Z)^(-1), with no value wherever SIN(Z) = 0, and prints `SIN(Z)≠0`; COS, TAN, LN, SQRT and the other roots, and ABS
the same, unless the answer itself has no value there. To N, SIN, COS, TAN, LN, LOG, ACOS and ACOSH of a letter keep the
row even there, as a letter's (CAS 030): Σ (Y÷SIN(Z))^K from 1 to N has no value at Z = π, where the empty sum (N = 0)
is 0, so it prints `SIN(Z)≠0; Y÷SIN(Z)≠1`. Where the line with that row would pass 191 bytes, the row gives way.
To N, a typed condition whose hole the answer shows gets its row too (CAS 036): the sum is 0 at the empty sum, where
the answer has no value. So Σ (1+Z×SQRT(Y))^K from 0 to N prints `Y≥0`, Σ Y^K÷X from 1 prints `X≠0`, Σ Y^(-K) from 1
prints `Y≠0`, and Σ X^K÷(Y-1)^K from 1 prints `Y≠1`, the base of a divisor whose exponent alone holds K. Each such row
excludes its point at every N, though the sum has a value there at the empty sum. These rows give way at the cap
together, and the line is then as it was without them.
A factor that is never 0 (EXP, COSH, 2^Z) gets none. From 1
canon reads its first term as Y, and the shift reads the factor as it reads a letter (CAS 027), so the answer is Y at
Z = π. The summand as typed divides by SIN(Z), though, so the sum has no value there, and the typed domain's row
stands (CAS 035): it prints
`-Y÷(Y×SIN(Z)-1)-Y^2×SIN(Z)÷2÷(Y×SIN(Z)-Y^2×SIN(Z)^2÷2-1÷2); SIN(Z)≠0; ABS(Y×SIN(Z))<1`.
Each term of the closed form loses the monomial it shares with its denominator, before the rows (CAS 031): Σ
(K+1)×X^(K+1)×Y^K from -1 to ∞ prints `-X÷2÷(X×Y-X^2×Y^2÷2-1÷2); Y≠0; ABS(X×Y)<1`, which is 0 at X = 0, as the sum
is, where the shared X made it 0÷0, and Σ (K+1)×SIN(Z)^(K+1)×Y^K from -1 to ∞ has the sum's 0 at Z = π the same way.
The rows come from that answer: a letter's row the 0÷0 called for goes, and a factor's row where a term divides
stands, as Σ (1+K)×(SIN(Z)×X×Y)^K from -1 prints `SIN(Z)≠0`. Where the cancelled line would pass 191 bytes, the line
before the cancel is printed instead, so no answer is lost to TOO_LONG. A letter's row is left out where a kept row is
false at every point with that letter at 0 (CAS 032): Σ COS(Z)^K from 1 to N prints `COS(Z)≠1` alone, as COS(0) is 1,
and Σ (Y÷SIN(Z))^K's `SIN(Z)≠0` says `Z≠0` (above). So Σ EXP(X)^K prints `EXP(X)≠1` alone, though `X≠0` names the
same point more plainly. A row says it only where its other letters are in a sum, a product or a whole power, or
inside ABS, SIN, COS, EXP, ALOG, SINH, COSH, TANH, ATAN or ASINH of those, each with a value at every real number (CAS
034), so that it is false there whatever they are: Σ (1+Z×Y)^K from 0 to ∞ prints `-1÷Y÷Z; ABS(Y×Z+1)<1`, while
`Z÷Y+1≠1` has no value at Y = 0 and says nothing, nor does `Z×TAN(Y)+1≠1`, with none at Y = π÷2. A row that gives way
at the cap says it only on a line that keeps that row. To ∞, a divisor inside the ratio gets its row (CAS 033): Σ
(Z÷Y+1)^K from 0 is `-Y÷Z; Y≠0; Z≠0; ABS(Z÷Y+1)<1`, since every term from K = 1 has no value at Y = 0 while the closed
form, having cancelled the Y, has one; `(Z÷(Y-1)+1)^K` prints `Y-1≠0` and `(Z÷SIN(Y)+1)^K` `SIN(Y)≠0`, the divisor as
the summand reads it. Where the answer itself has no value there, it shows the hole, and the row is left out. A divisor
that is never 0 (EXP, COSH, 2^Y) gets none; a polynomial with no real zero gets its row all the same (`Y^2+1≠0`).

A quotient of powers in K is read as its ratio (CAS 029): canon reads Σ X^K÷Y^K as Σ X^K×Y^(-K), and prints that
spelling's answer, the answer to Σ (X÷Y)^K. A typed divisor keeps its zeros wherever canon's power of its base falls in
K, since the ratio then holds the base at a negative power. So X^(2×K)÷X^K, which canon makes X^K, is NO_CLOSED_FORM:
its terms are 0÷0 at X = 0, where X^K's have a value. So is X^K÷Y^(-K), whose divisor has no value at Y = 0 while
(X×Y)^K has one.

NO_CLOSED_FORM (13): no closed form here, as for Σ 1÷K (harmonic numbers) and Σ 1÷K^2, any other function of K
(SIN(K), LN(K)), a hole canon would lose (K÷K, X^(2×K)÷X^K), or a rational term with a symbolic LO. BAD_ARG: a constant bound that isn't a whole number (1.5, π), -∞, or K in a bound.

| Command | Prints |
|---|---|
| `casim sum "K" K 1 N RAD` | `N÷2+N^2÷2` |
| `casim sum "K^2" K 1 N RAD` | `N÷6+N^2÷2+N^3÷3` |
| `casim sum "K×2^K" K 1 N RAD` | `-2^(N+1)+N×2^(N+1)+2` |
| `casim sum "(1÷2)^K" K 0 ∞ RAD` | `2` |
| `casim sum "1÷(K×(K+1))" K 1 N RAD` | `-1÷(N+1)+1` |
| `casim sum "1÷(K×(K+1))" K 1 ∞ RAD` | `1` |
| `casim sum "K" K 1 100 RAD` | `5050` |
| `casim sum "1÷K" K 1 10 RAD` | `7381÷2520` |
| `casim sum "SIN(30×K)" K 1 3 DEG` | `SQRT(3)÷2+3÷2` |
| `casim sum "1÷K" K 1 N RAD` | `NO_CLOSED_FORM` |
| `casim sum "K" K 1 ∞ RAD` | `∞` |
| `casim sum "(-1)^K" K 0 ∞ RAD` | `UNDEFINED` |
| `casim sum "X^K" K 0 N RAD` | `-1÷(X-1)+X^(N+1)÷(X-1); X≠1` |
| `casim sum "X^K" K 0 ∞ RAD` | `-1÷(X-1); ABS(X)<1` |
| `casim sum "X^K÷Y^K" K 1 N RAD` | `-X÷(X-Y)+(X÷Y)^(N+1)÷(X÷Y-1); Y≠0; X÷Y≠1` |

### matrix: matrices and vectors of numbers (CAS 052, CAS 053, CAS 054, CAS 055, CAS 056)

`casim_matrix(text, angle, out, cap, arena, arena_cap)`, or `CASIM_MATRIX` in a request; the command line's
`casim matrix "<text>" RAD|DEG|GRAD`. A matrix is written as rows, `[[1,2],[3,4]]`, each entry any text simplify
folds to a number (`SIN(π÷6)` is `1÷2`), up to 4 rows of up to 4. The text combines matrices and numbers with `+`,
`-`, `×` and `÷` by a number, a leading `-`, `TRANSPOSE(A)`, `DET(A)`, and CAS 053's `INVERSE(A)`, `RANK(A)`,
`RREF(A)` and `LINSOLVE(A,B)`, CAS 054's `DOT(u,v)`, `CROSS(u,v)`, `NORM(u)` and `PROJ(u,v)`, and groups as any other
text does; CAS 055's `EIGENVALUES(A)` and CAS 056's `EIGENVECTORS(A)` are texts of their own (below). A text with no matrix in it prints what simplify
prints.
- **Eigenvalues (CAS 055).** `EIGENVALUES(A)`, A square (1×1 to 4×4) and any matrix text, is the whole text, or the
  whole text in parentheses. Its answer is the line solve prints for A's characteristic polynomial det(X·I-A) in X:
  `EIGENVALUES([[2,1],[1,2]])` is `SOLVED: X=1; X=3`, with solve's roots (rational ones, square roots, a biquadratic's
  nested ones by CAS 051, `(MULT k)` for a repeated one). Where solve leaves a factor of degree 3 or more the line is
  PARTIAL, and the polynomial follows as an equation the calculator's numeric solver takes:
  `EIGENVALUES([[1,2,3],[4,5,6],[7,8,10]])` is `PARTIAL, DEGREE 3 LEFT; X^3-16×X^2-12×X+3=0`. The polynomial is left off
  a line it would take past 191 bytes, or past the caller's cap, as solve's note is. Complex eigenvalues print under
  CASIM_COMPLEX only, as solve's do, and not in model 33: `EIGENVALUES([[0,-1],[1,0]])` is `NO REAL ROOTS`, and with
  the complex setting `SOLVED: X=-0i1; X=0i1`; without it, a line with real roots counts them (`SOLVED, 2 CPLX: X=1`).
  Typed decimals give solve's line, unmarked (`EIGENVALUES([[1.5,0],[0,2]])` is `SOLVED: X=3÷2; X=2`), and under →DEC
  it is solve's under →DEC. The polynomial is worked in rationals (Faddeev-LeVerrier), and a value on the way past 2^62
  is TOO_LONG, even where the polynomial's own coefficients would fit (`EIGENVALUES([[2147483647,1],[1,2147483647]])`);
  solve's own limit, coefficients past 10^7 once cleared to integers, is NO_ROOM, as solve's is. It needs the arena
  solve needs for the same polynomial: 4,360 B at least, so at 2,048 B every EIGENVALUES text that reaches solve is
  NO_ROOM (a refusal found before it still prints), and up to 5,896 B for four complex roots
  (`EIGENVALUES([[0,0,0,-9],[1,0,0,0],[0,1,0,0],[0,0,1,0]])`, X^4+9).
- **Eigenvectors (CAS 056).** `EIGENVECTORS(A)`, A as EIGENVALUES( takes it, is the whole text too, and its answer is
  pages: casim_step with CASIM_MATRIX, the command line's `casim steps matrix "<text>" X RAD`. Page 0 is EIGENVALUES(A)'s
  line (rule ANSWER), and each root on it has a page after it, in its order (rule EIGENVECTOR): "X=<root>, g VECTORS:"
  and a basis of that eigenvalue's eigenvectors as columns. The matrix call reads a column back where its entries are
  rational: `casim matrix "[[2,1],[1,2]]×[[1],[1]]" RAD` prints `[[3],[3]]`, λ×v for λ=3. It refuses one with a square
  root or 0i1 in it, since an entry must fold to a number:
  `casim matrix "[[1,2],[3,4]]×[[1],[(3-SQRT(33))÷4]]" RAD` is NOT_NUMERIC, and an entry with 0i1 is
  NOT_DIFFERENTIABLE 0i1. g, the count, is stated on every page; fewer than the multiplicity is a matrix that can't be
  diagonalized:
  `EIGENVECTORS([[2,1],[0,2]])`'s page is `X=2 (MULT 2), 1 VECTOR: [[1],[0]]`. Each vector's first nonzero entry is 1,
  at a place where the others are 0, so the basis is the null space's reduced one and unique. A square-root or complex
  eigenvalue's vectors have entries of its own kind, printed as solve prints a root:
  `EIGENVECTORS([[1,2],[3,4]])`'s first page is `X=(5-SQRT(33))÷2, 1 VECTOR: [[1],[(3-SQRT(33))÷4]]`, and a repeated
  quadratic factor has its vectors too. Before a page prints, (A-λ·I)×v is worked again from A's own entries, exactly,
  and must be 0 (UNDECIDED otherwise, which a right build never gives). A root solve finds without a linear or quadratic
  factor, CAS 041's pure power or CAS 051's nested roots, has a page saying so: `X=2^(1÷3), NO VECTOR: DEGREE 3`. A
  cubic solve leaves has no page (its polynomial is on page 0), nor do complex roots without CASIM_COMPLEX. A page past
  191 bytes or cap is TOO_LONG on its own, the count and the other pages standing; a number past 2^62 in the work is
  TOO_LONG. The plain call (casim_matrix, casim_run, `casim matrix`) prints every page joined by " | " where the whole
  fits 191 bytes and cap, else TOO_LONG. The refusals are EIGENVALUES', page 0's: NOT_DIFFERENTIABLE EIGENVECTORS inside
  anything else, and casim_step is BAD_ARG for a matrix text whose top isn't EIGENVECTORS(. Typed decimals and →DEC
  give the same pages, page 0 being EIGENVALUES' line under →DEC. Each page works the answer again; the arena measured
  is 5,560 B for a 1×1 and at most 6,072 B at 4×4, so at 2,048 B every EIGENVECTORS text that reaches solve is NO_ROOM.
- **Vectors (CAS 054).** A vector is a matrix of one row or one column, 1 to 4 entries; the four take either shape, and
  mix them. DOT(u,v) is u·v, a number; CROSS(u,v), 3 entries each, is the cross product shaped as u; NORM(u) is the
  length, a number; PROJ(u,v) is the projection of u onto v, (u·v÷v·v)×v, shaped as v. u and v have as many entries;
  sizes are checked before any work. NORM's square root is simplify's (CAS 048): square factors pulled out and no root
  under a ÷, so `NORM([[1,2,3]])` is `SQRT(14)` and `NORM([[2,4,4,6]])` is `6×SQRT(2)`. A value carries one square root
  through every operation: products multiply roots, `NORM([[1,1]])×NORM([[1,2]])` is `SQRT(10)`; a ÷ rationalizes,
  `1÷NORM([[1,1]])` is `SQRT(2)÷2`; DET( of an n×n multiplies by the root to the n; INVERSE(, LINSOLVE(, TRANSPOSE( and
  a minus carry it, RANK( and RREF( drop it. Like roots add (`NORM([[1,1]])+NORM([[2,2]])` is `3×SQRT(2)`), and a value
  of zeros has none; a sum of unlike roots, `NORM([[1,1]])+1`, is UNLIKE_RADICALS. An answer with a root prints entry
  by entry; under →DEC its numbers print as decimals and the root stays, as simplify's do. The length's sum of squares
  counts under the rule below, so `NORM([[2147483648]])` is TOO_LONG, as that entry squared is. PROJ onto the zero vector
  is UNDEFINED, as ÷ 0 is; a bare `[1,2,3]` is refused here too.
- **The inverse, the rank, RREF and A×X=B (CAS 053).** INVERSE( takes a square matrix; RANK( is a number, as DET( is;
  RREF( is the reduced row echelon form; LINSOLVE(A,B) is the X with A×X=B, B with A's rows and 1 to 4 columns. Each
  is one fraction-free Gauss-Jordan reduction in wide integers, and before INVERSE or LINSOLVE prints, A×X is worked
  again exactly and must equal B (the identity for the inverse); a miss would be UNDECIDED, and can't happen on a right
  build. When INVERSE or LINSOLVE is the text's last operation its answer prints as integers over one positive
  number, the lcm of the denominators, with no ÷1: `[[-4,2],[3,-1]]÷2`. Composed with another operation, as in
  INVERSE(A)×2 or TRANSPOSE(INVERSE(A)), it is a matrix like any other, printed entry by entry. That
  number counts under the rule below, so an inverse whose lcm passes 2^62 while each entry fits is printed again by
  →DEC's rule, entry by entry, through casim_run (and is TOO_LONG through casim_matrix). A typed decimal anywhere in A
  (or B) marks every entry of the answer but 0 and 1, and the answer prints entry by entry; under →DEC it does too.
  The names are read only in matrix; elsewhere they are SYNTAX, as DET( is.
- **Exact, and printed under one rule.** The work is in wide integers, so nothing is lost on the way; the answer
  prints when every number in it, and in each value made on the way as the text groups ((A×B)×C) that holds a matrix
  or a name, is below 2^62. A part with no matrix or name in it is one number, folded whole by simplify as an entry
  is, so a product inside it may pass 2^62 on the way (the table's last two rows). Past that it is TOO_LONG, or
  NO_ROOM where the arena runs out first. A zero determinant prints 0.
- **Nesting:** a matrix nested in parentheses that each carry an operation (a + or × with another operand, or
  TRANSPOSE(, INVERSE( or another name around them) answers to 42 deep and is NO_ROOM from 43; a minus sign and plain
  parentheses aren't levels (95 answer). A part with no matrix nests as simplify's does, to 22, and inside an
  entry to 21.
- **Typed decimals** keep CAS 019's mark entry by entry: a product of numbers is marked when any factor is and its
  value isn't 0 or 1, a sum when any term is and it isn't 0, and -A, TRANSPOSE( and a 1×1's DET( keep each entry's.
- **The statuses:** SINGULAR for the inverse of a singular matrix, INCONSISTENT for a system with no solution (any
  pivot in B's columns, whether or not a column of A is free), MANY_SOLUTIONS for a consistent system with a free
  column; SIZE_MISMATCH for sizes that don't fit (`[[1,2]]+[[1],[2]]`, DET( or INVERSE( of a matrix that isn't square,
  any of the names on a number, B's rows not A's, rows of different lengths, more than 4, DOT( or PROJ( of unequal
  lengths, CROSS( not at 3, a vector name on a matrix that isn't one), UNDEFINED for ÷ 0 (PROJ( onto zero too),
  UNLIKE_RADICALS for a sum of unlike square roots,
  NOT_NUMERIC for an entry that isn't a number (and EIGENVALUES( or EIGENVECTORS( of a matrix carrying a square root), and
  NOT_DIFFERENTIABLE naming a construct matrices don't take (`^`, `÷` by a matrix, `=`, another function, a bare row
  `[1,2,3]`, EIGENVALUES( or EIGENVECTORS( inside anything else).

| Command | Prints |
|---|---|
| `casim matrix "[[1,2],[3,4]]×[[5,6],[7,8]]" RAD` | `[[19,22],[43,50]]` |
| `casim matrix "TRANSPOSE([[1,2,3],[4,5,6]])" RAD` | `[[1,4],[2,5],[3,6]]` |
| `casim matrix "DET([[1÷2,1÷3],[1÷4,1÷5]])" RAD` | `1÷60` |
| `casim matrix "[[0.5,1],[2,3]]×[[1],[0.25]]" RAD` | `[[0.75],[2.75]]` |
| `casim matrix "[[1,2]]+[[1],[2]]" RAD` | `SIZE_MISMATCH` |
| `casim matrix "[[1,2],[3,4]]^2" RAD` | `NOT_DIFFERENTIABLE ^` |
| `casim matrix "[[1]]×(2^40×2^40÷2^30)" RAD` | `[[1125899906842624]]` |
| `casim matrix "[[1]]×2^40×2^40÷2^30" RAD` | `TOO_LONG` |
| `casim matrix "INVERSE([[1,2],[3,4]])" RAD` | `[[-4,2],[3,-1]]÷2` |
| `casim matrix "INVERSE([[1,2],[3,4]])×2" RAD` | `[[-4,2],[3,-1]]` |
| `casim matrix "RANK([[1,2,3],[4,5,6],[7,8,9]])" RAD` | `2` |
| `casim matrix "RREF([[1,2,3],[4,5,6]])" RAD` | `[[1,0,-1],[0,1,2]]` |
| `casim matrix "LINSOLVE([[1,2],[3,4]],[[5],[6]])" RAD` | `[[-8],[9]]÷2` |
| `casim matrix "LINSOLVE([[1,2],[2,4]],[[1],[2]])" RAD` | `MANY_SOLUTIONS` |
| `casim matrix "INVERSE([[1,2],[3,4.0]])" RAD` | `[[-2,1],[1.5,-0.5]]` |
| `casim matrix "DOT([[1,2,3]],[[4],[5],[6]])" RAD` | `32` |
| `casim matrix "CROSS([[1,2,3]],[[4,5,6]])" RAD` | `[[-3,6,-3]]` |
| `casim matrix "NORM([[1,2,3]])" RAD` | `SQRT(14)` |
| `casim matrix "PROJ([[1,2]],[[3,4]])" RAD` | `[[33÷25,44÷25]]` |
| `casim matrix "[[1,2]]÷NORM([[1,2]])" RAD` | `[[SQRT(5)÷5,2×SQRT(5)÷5]]` |
| `casim matrix "INVERSE([[1,2],[3,4]]×NORM([[1,1]]))" RAD` | `[[-SQRT(2),SQRT(2)÷2],[3×SQRT(2)÷4,-SQRT(2)÷4]]` |
| `casim matrix "NORM([[1,1]])+1" RAD` | `UNLIKE_RADICALS` |

### Fractions and →DEC (CAS 019)

Michael's card stu-fractions: "Fractions, but a typed decimal stays a decimal" (work/019-fractions.md).
- **A number casim makes prints as a fraction**, folded into its term: `X^4÷4`, `-X^2÷4+X^2×LN(X)÷2`, `SQRT(2)÷2`,
  `X^(3÷2)`. A whole number prints as before. collect's groups fold the same way (`X^2÷3+(Y÷2+1÷4)×X`).
- **A typed decimal stays a decimal.** A literal with a point or an exponent (`0.5`, `.5`, `2.`, `1E-12`) is marked,
  and so is every number made from a marked one: CAS 002's rule prints it, a decimal where it ends and else a quotient
  (`0.5÷3` is `1÷6`, `2×0.5` is `1`). A fraction typed as `1÷2` or `1.1.2` is not marked. So `∫(0.5×X+X^3)dX` is
  `0.25×X^2+X^4÷4`: each number by its own rule.
- **Where the mark is shared.** solve, factor, cancel, pdiv, pgcd, partfrac, the rational path of integrate and 018's
  sums mix every coefficient of a polynomial, so a number they make is marked when any typed coefficient was (in
  integrate's table, one typed term at a time). A sum made primitive shares its first coefficient's mark with every
  term. Where two equal subtrees merge, a number deeper inside the kept one keeps its own form:
  `SIN(0.5×X)+SIN(X÷2)` is `2×SIN(0.5×X)`. A marked 1, 0 or exponent 1 vanishes as before: `∫(1.0×X)dX` is `X^2÷2`.
- **Unchanged:** solve's roots (`X=1÷2`) and partfrac's forms were already fractions.
- **factor's content** takes rule 1's k×u÷d (abacus #8758): `X^2-1÷4` is `(2×X-1)×(2×X+1)÷4`, and
  `-3×X^2÷4+3÷4` is `-3×(X-1)×(X+1)÷4`. →DEC keeps the old `1÷4×(2×X-1)×(2×X+1)`.
- **→DEC**, the decimal one key away: `CASIM_PRINT_DECIMAL` OR'd into any call's angle (the CLI's `--decimal`) prints
  every number by CAS 002's rule, the answer and its steps both, exactly as before this unit. It is exact: `X^6÷6`
  stays a quotient.
- **DECIMAL_FORM:** where the fractions don't fit (past cap, or the arena), casim_run answers in →DEC's form and says
  so with status 14, so the screen can label it. Three Taylor rows at 8,800 B, the command line's default, do this. An answer
  from that run with no decimal in it (no point, no E) is the text fractions would print, so it is OK: taylor's
  re-read texts can need more room as fractions, ASIN's derivatives carrying `(5÷2)` where →DEC's carry `2.5`. When
  that run fails too, its status is the answer's (abacus #8764): it is the path from before fractions, so a search
  that finished says NOT_INTEGRABLE, not NO_ROOM.

| Command | Prints |
|---|---|
| `casim integrate "X^3" X RAD` | `X^4÷4` |
| `casim integrate "0.5×X+X^3" X RAD` | `0.25×X^2+X^4÷4` |
| `casim simplify "0.5÷3" RAD` | `1÷6` |
| `casim --decimal integrate "X^3" X RAD` | `0.25×X^4` |

## The statuses

| Value | Status | Means | out holds |
|---|---|---|---|
| 0 | OK | the answer | the answer, with its condition rows after "; " (sum, taylor, limit) |
| 1 | SYNTAX | the text cannot be read | the character offset of the first error |
| 2 | NOT_DIFFERENTIABLE | derive met a name it cannot differentiate (or subst would copy a draw); matrix, a construct it doesn't take | the name |
| 3 | TOO_LONG | the answer does not fit: past cap, or past 191 bytes where the operation has that bound | "" |
| 4 | BAD_ARG | an argument out of range, or an equation where an expression is needed | "" |
| 5 | NO_ROOM | the arena ran out, the depth guard stopped a walk, or a bound (degree, coefficient) was passed | "" |
| 6 | NOT_POLYNOMIAL | solve, factor and the polynomial operations (partfrac too): not a polynomial in var as typed (solve: nor one of CAS 057's shapes) | "" |
| 7 | NOT_NUMERIC | the same: a coefficient that is not an exact rational (solve answers letters as coefficients where linear, CAS 038) | "" |
| 8 | NOT_INTEGRABLE | integrate and defint: not a form in the table, or the check did not close | "" |
| 9 | PARTIAL | factor: a correct factorization with one factor unproven | the factorization |
| 10 | UNDEFINED | an exact 0 under a negative power, a division by 0, a pole (TAN(π÷2), LN(0)), a bound with no value | "", or limit's condition rows (CAS 023) |
| 11 | IMPROPER | defint: a pole or domain edge on the interval | "" |
| 12 | UNDECIDED | limit: the walk couldn't decide (past 12 L'Hôpital steps, a damped oscillation, a form not covered), nor the series route; never "no limit". taylor: an SGN(0) it can't decide, nor the series route a sign. taylor, limit and sum: a constant whose sign or zero the error bound can't decide, or whose value is past the range (CAS 022). matrix: INVERSE's or LINSOLVE's answer failed its read-back (CAS 053; not seen on a right build). solve: a sign, condition or order the bound can't decide (CAS 050, CAS 051, CAS 057) | "" |
| 13 | NO_CLOSED_FORM | sum: no closed form found (Σ 1÷K, Σ SIN(K)), and the bounds aren't whole numbers at most 64 apart | "" |
| 14 | DECIMAL_FORM | casim_run: the answer, in →DEC's form, because its fractions passed cap or the arena, and it holds a decimal (CAS 019) | the answer |
| 15 | SIZE_MISMATCH | matrix: sizes that don't fit the operation, rows of different lengths, or more than 4 rows or columns (CAS 052) | "" |
| 16 | SINGULAR | matrix: INVERSE( of a singular matrix (CAS 053) | "" |
| 17 | INCONSISTENT | matrix: LINSOLVE( of a system with no solution (CAS 053) | "" |
| 18 | MANY_SOLUTIONS | matrix: LINSOLVE( of a consistent system with more than one solution (CAS 053) | "" |
| 19 | UNLIKE_RADICALS | matrix: a sum or difference of values with unlike square roots, `NORM([[1,1]])+1` (CAS 054) | "" |

## The bounds

- **191 bytes.** On the calculator an equation slot holds 191 bytes and its NUL. Every operation except derive and
  simplify returns TOO_LONG past 191 bytes, whatever cap the caller gives. derive and simplify fill the caller's cap,
  and so does a step line (a solve's answer, its last step, still stops at 191 bytes, as solve's does).
- **The arena.** The calculator gives Casimir 16,384 bytes, since decision 88 (abacus #24226; 8,800 before it, by
  Michael's roadmap card cas-arena-8800, and 8,192 before that). The visible examples are measured at the command
  line's default, 8,800 bytes (`--arena` changes it). A larger arena answers more. At most 524,280 bytes of it are used.
- **The depth guard.** Nesting past 44 levels is NO_ROOM, and that keeps the stack small, but doesn't bound all
  of it. integrate's walk through nested brackets isn't counted, nor is a step of limit's for quotients. So these go deeper
  than the 11,360 bytes that stood here up to 1.37.0. Read on an ESP32-S3 with an arena of 16,384 bytes and interrupts masked:
  limit of (1+1÷X^EXP(X))^X at 0 from above takes 14,480 bytes, X+(X+(...)) with 43 brackets under integrate 15,936, and the
  deepest line a search over all commands found 16,512. In 1.33.0 the deepest was 17,440. They all end in NO_ROOM.
  Interrupts add up to 400: a frame of 192 bytes, and the part of the interrupted function's frame that nothing had written yet,
  as the masked reading counts written bytes. **Give the task 20 KB:** 17,440, the 400, and 624, the most
  that the estimate the search went by has been too low, make 18,464 of 20,480. The search ran at arenas of 16,384 and 65,536
  bytes, the board at 16,384. That is what was measured and room to spare, not a proven bound.
- **Polynomials.** solve, factor, pdiv, pgcd, cancel and partfrac take degree ≤ 12 and coefficients ≤ 10^7 once the polynomial
  is cleared to integers.
- **Numbers.** Exact rationals with numerator and denominator below 2^62. Past that, a number is kept as typed and
  not folded. Its sign isn't read either, so a line that needs it is UNDECIDED: EXP(X)=5E18, where EXP(X)=3E18 is
  `SOLVED: X=LN(3000000000000000000)` (work/071-status.md).
