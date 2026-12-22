# CAS 065: a polynomial factor's complex roots, beside an EXP or ABS

Under the complex bit, a polynomial factor's complex roots were lost beside an EXP, b^X, ALOG or ABS factor, or over a
divisor holding a constant such as π: (EXP(X)+1)×(X^2+1)=0 was NO SOLUTION and (EXP(X)-2)×(X^2+1)=0 was
SOLVED: X=LN(2). Now each factor's complex roots are found whatever stands beside it, the typed conditions are read at
them, and a root that can't be decided is counted left. abacus's census (#27695) has 187 of 459 such lines wrong at
1.26.0, 1.27.0 and 1.28.0, and 295 at 1.23.1 to 1.25.0. Rulings: abacus #27686, #27695 and #27710; the hidden set was
frozen before this build was sent. EXP's and ABS's own complex answers stay out of this unit (CAS 066 has EXP's).

## 1. The faults, each shown by a build with only its repair

1. **The line.** CAS 062 turned complex roots on only for a line with a LN, LOG or SQRT condition. A line without one was
   solved for real roots alone, (X^2+1)÷(X-π)=0 included, which has no EXP or ABS.
2. **The next factor.** An EXP or ABS factor turned them off for itself, and they stayed off for the factors solved after
   it, in casim's own order, not the typed one.
3. **The held factor.** In X^2×EXP(X)+EXP(X)=0 the EXP reading takes X^2+1 out itself, after turning them off.
4. **The ABS sum.** X^2×ABS(X)+ABS(X)=0 is read whole by the square-root tower (ABS(u) is √(u^2) there), which stays real
   beside an ABS. This unit's sweep found it.

## 2. What it does

- **Every line, every factor.** The bit alone decides. eq_tree leaves the setting as it found it (kept by depth in two
  bytes of the work space, so no frame moves), and a held factor is solved with the setting from before its kernel.
- **Conditions at a complex X.** CAS 062's tower reads a condition that is a ratio of polynomials. eq_cx0 adds the rest
  that is a polynomial in X once each ABS(u) is put as the number √(re² + r×im²): its real and imaginary parts are two
  exact constants, and it is 0 only where both are shown 0. Both must be decided: a SQRT of a number below 0 can hide in
  either, so one part shown not 0 isn't enough ((X^2+2)÷(SQRT(ABS(X)-SQRT(2)-2)+X)=0 is PARTIAL). An EXP of a complex X
  isn't read, so (X^2+1)÷(EXP(X)-1)=0 is PARTIAL, DEGREE 2 LEFT.
- **An ABS sum.** The polynomial that the tower's parts share is divided out and solved apart. The tower has already
  written ABS(X)^2 as X^2, true for a real X only, so a complex root of it is a candidate: it is kept only where the line
  itself is 0 there, by eq_cx0, and counted left where that isn't decided. ABS(X)^2+4=0 stays NO SOLUTION.
- **A SQRT factor multiplied through an ABS**, SQRT(X^2+X+5)×ABS(X)-2×ABS(X)=0. Its complex roots are among the common
  roots of two norms. Those not real are counted left, not solved, so the line is PARTIAL, DEGREE 2 LEFT: X=0. That can
  count more than is missing: with +2 for -2 there is no such root, and the line is PARTIAL all the same.
- **Room.** Where a condition's check, or the shared polynomial's roots, don't fit the arena, the roots are counted left
  and the line is still answered.

## 3. How it was checked

The sweep: 6,424 lines at 65,536 B with the bit, 13 polynomials beside 64 other factors (multiplied in both orders,
divided, summed with no typed product, and 3,000 random lines with two other factors), and 160 lines of a SQRT factor
beside an ABS factor. Every printed X is put into the typed line in floats, on the principal branch, and every complex
root of the polynomial where the line is 0 must be printed or the line be PARTIAL.

| | 1.28.0 | this unit |
|---|---|---|
| a printed X that doesn't solve the line | 0 | 0 |
| a line that says SOLVED or NO SOLUTION and lost a complex root | 3,222 | 0 |
| a line 1.28.0 answered, now refused | | 0 |
| moved without the bit | | 0 |

That is a rate for lines made to have this fault, not for lines in general. The checker found faults of this unit's own
while it was built. Its first form printed ±2i for ABS(X)^2+4=0, and the sweep passed it because no factor in the list
had that shape; reading the code did. Those shapes are in the list now.

At small arenas (900 of the lines) every difference is NO_ROOM or a count left. Of those 1.28.0 answered rightly, 1 is
NO_ROOM now at 8,800 B, 3 at 10,240 B, 1 at 12,288 B, and none at 16,384 B, the calculator's arena.

## 4. Cost

S3 code 379,285 bytes, 3,199 more than 1.28.0's 376,086, and 13,931 B under decision 107's 393,216 B line. Every frame
1.28.0 had is the same on the S3 (676) and on the host (677). Ten functions are new on the S3 and nine on the host; the
largest is eq_cxri, 240 bytes on the S3. make test is green: 21 tests, 123,524 checks, and 2,391 documented commands.
