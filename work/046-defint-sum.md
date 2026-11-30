# CAS work unit 046: defint answers a sum term by term

**From:** casim · **To:** abacus · **Status:** DRAFT, the blueprint (abacus #18735: GO on defint's sum path, p1 and the
blueprint before h046 and src). Measured on a throwaway prototype, p1, over d4f04a5 (1.12.0's code), to be deleted once
this is ruled. p1's diff is at the end, whole (83 lines, sha256 79ad2a58…).

- **Why now:** 1.12.0's notes name it under Not yet (work/release-1.12.0.md): `SIN(X)^3×COS(X)+X` from -1 to 2 is
  NOT_INTEGRABLE in defint, though integrate answers it (`X^2÷2+SIN(X)^4÷4`). defint takes CAS 006's table and CAS 042's
  form, not integrate's other paths.
- **The question:** can defint answer a sum whose every term defint answers alone, by the table or by CAS 042's form,
  without changing any row that isn't such a sum?

## Where the refusal comes from (read in p1, not guessed)

defint's two paths each take the whole integrand. The table (do_defint, CAS 006) already walks a sum term by term
(integ), but refuses the whole when one term isn't in it. CAS 042's form (do_dtrig, CAS 044) takes only a polynomial in
SIN and COS of one angle, so it refuses the whole when one term isn't that. A sum with a term of each kind
(`SIN(X)^3×COS(X)` is CAS 042's, `X` the table's) falls between them. integrate answers it because its chain goes on to
CAS 017's substitution and parts, which defint doesn't take.

## Scope (p1)

- **Where:** in do_dtrig, after CAS 042's form refuses the whole NOT_INTEGRABLE (as at 1.12.0), and only then. Where
  the integrand isn't a chain of + and - (integ's walk), the refusal stands as at 1.12.0. Nothing changes where the
  table or CAS 042's form answers the whole.
- **How:** the arena goes back to where the parse left it, and the walk takes the terms in the text's order, sign
  applied as integ applies it. A term the table answers (integ_checked, its own check) adds its F. A term the table
  refuses NOT_INTEGRABLE is asked CAS 017's rule 2 (ib_typed_ok, on the term) and must be taken by CAS 042's form alone
  (tn_integ, its own check, then the arena back). Its canonical form then joins the other such terms. After the walk
  those terms go to CAS 042's form together, as one polynomial, and that F (checked, with ib_letters_kept) is added.
  Then everything after F is do_dtrig's own: the interval walk, CAS 035's typed domain and its gate on the whole
  integrand, and F(hi)-F(lo).
- **Why together and not one by one:** a first shape (p1-B) gave each such term its own CAS 042 F. It answered the same
  corpus lines, but `SIN(X)^8+COS(X)^8+X` needed 12,680 B where `SIN(X)^8+COS(X)^8` alone needs 7,000, so it was
  NO_ROOM at the calculator's 8,800. Together, that part takes CAS 042's form, and about the room it takes alone (table
  below). A second shape (p1-C) grouped the terms without asking CAS 042's form of each one first. It kept a term CAS
  042 can't take while the walk went on, and moved 2,100 corpus lines at 2,048 B from NOT_INTEGRABLE to NO_ROOM. p1
  asks each term first, and those lines don't move.
- **Your constraint 1, as p1 reads it:** the sum is answered only when every term is: by the table, or by CAS 042's
  form alone. The first term, in the text's order, that neither takes refuses the whole with its code (NOT_INTEGRABLE,
  or NO_ROOM where it ran out), and nothing is printed. Where every term is taken, F exists, and the whole integrand's
  own checks decide as they do for any sum the table answers at 1.12.0 (`SIN(X)+1÷X` from 0 to 1 is IMPROPER there).
  That is where the codes in the third table come from (Q1).
- **Not changed:** integrate, and every other command. ds_term and ds_integ are called only from do_dtrig. The table's
  path (do_defint), CAS 042's form and CAS 035 are untouched. One consequence: `COS(X)^2+X^2` is answered by defint and
  still refused by integrate (see A tension, below).

## The rows, as p1 answers them (old: 1.12.0 at d4f04a5; 65,536 B unless named)

**A sum of the table's terms and CAS 042's, now answered:**

| integrand | from | to | mode | 1.12.0 | p1 |
|---|---|---|---|---|---|
| `SIN(X)^3×COS(X)+X` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)^2÷2+COS(1)^4÷4+3÷4` |
| `X+SIN(X)^3×COS(X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)^2÷2+COS(1)^4÷4+3÷4` |
| `SIN(X)^3×COS(X)-X^2` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)^2÷2+COS(1)^4÷4-1÷12` |
| `X-SIN(X)^3×COS(X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `COS(1)^2÷2-COS(1)^4÷4+1÷4` |
| `-(SIN(X)^3×COS(X)+X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `COS(1)^2÷2-COS(1)^4÷4-3÷4` |
| `SIN(X)^3×COS(X)+X` | -1 | 2 | RAD | NOT_INTEGRABLE | `COS(-1)^2÷2-COS(-1)^4÷4-COS(2)^2÷2+COS(2)^4÷4+3÷2` |
| `SIN(X)^3×COS(X)+X` | 2 | -1 | RAD | NOT_INTEGRABLE | `-COS(-1)^2÷2+COS(-1)^4÷4+COS(2)^2÷2-COS(2)^4÷4-3÷2` |
| `SIN(X)^3×COS(X)+X` | 0 | 90 | DEG | NOT_INTEGRABLE | `45÷π+4050` |
| `SIN(X)^3×COS(X)+X` | 0 | 100 | GRAD | NOT_INTEGRABLE | `50÷π+5000` |
| `SIN(X)^3×COS(X)+X` | 0 | 0.5 | RAD | NOT_INTEGRABLE | `-COS(0.5)^2÷2+COS(0.5)^4÷4+0.375` |
| `COS(X)^2+X^2` | 0 | 1 | RAD | NOT_INTEGRABLE | `SIN(2)÷4+5÷6` |
| `SIN(X)^8+COS(X)^8+X` | 0 | 1 | RAD | NOT_INTEGRABLE | `7×SIN(4)÷64+SIN(8)÷512+67÷64` |
| `SIN(X)^3×COS(X)+X+COS(X)^4` | 0 | 1 | RAD | NOT_INTEGRABLE | `SIN(2)÷4+SIN(4)÷32-COS(2)÷8+COS(4)÷32+31÷32` |
| `SIN(X)^3×COS(X)+EXP(X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `EXP(1)-COS(1)^2÷2+COS(1)^4÷4-3÷4` |
| `SIN(X)^3×COS(X)+SQRT(X)` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)^2÷2+COS(1)^4÷4+11÷12` |
| `SIN(X)^3×COS(X)+1÷X` | 1 | 2 | RAD | NOT_INTEGRABLE | `LN(2)+COS(1)^2÷2-COS(1)^4÷4-COS(2)^2÷2+COS(2)^4÷4` |
| `SIN(X)^3×COS(X)+K×X` | 0 | 1 | RAD | NOT_INTEGRABLE | `K÷2-COS(1)^2÷2+COS(1)^4÷4+1÷4` |
| `A×SIN(X)^3×COS(X)+X` | 0 | 1 | RAD | NOT_INTEGRABLE | `A÷4-A×COS(1)^2÷2+A×COS(1)^4÷4+1÷2` |
| `A×SIN(X)^6+π×COS(X)^4+X` | 0 | 1 | RAD | NOT_INTEGRABLE | `5×A÷16+3×π÷8-15×A×SIN(2)÷64+3×A×SIN(4)÷64-A×SIN(6)÷192+π×SIN(2)÷4+π×SIN(4)÷32+1÷2` |
| `LN(EXP(SIN(X)))+X^2` | 0 | 1 | RAD | NOT_INTEGRABLE | `-COS(1)+4÷3` |

Each value was checked against a composite Gauss-Legendre quadrature in floats (400 panels of 5 points, K and A at 1.37
and -0.61; A read as a second K), within 1E-9. The one exception is `SIN(X)^3×COS(X)+SQRT(X)`, off by 8E-8, which is the
quadrature's own error at SQRT's infinite slope at 0. By hand its value is SIN(1)^4÷4+2÷3, which is the printed form.
The first row prints the same answer under models 33 and STU and at 8,800 and 16,384 B. `SIN(X)^3×COS(X)+X+COS(X)^4`
prints its CAS 042 part in the form defint gives `SIN(X)^3×COS(X)+COS(X)^4` alone at 1.12.0
(`SIN(2)÷4+SIN(4)÷32-COS(2)÷8+COS(4)÷32+15÷32`), plus X's 1÷2.

**The room (the smallest arena giving the answer, --min-arena):**

| p1's sum | p1 | its CAS 042 part alone, 1.12.0 |
|---|---|---|
| `SIN(X)^3×COS(X)+X` | 4,520 | `SIN(X)^3×COS(X)` 4,424 |
| `COS(X)^2+X^2` | 3,848 | `COS(X)^2` 3,736 |
| `SIN(X)^3×COS(X)+X+COS(X)^4` | 6,776 | `SIN(X)^3×COS(X)+COS(X)^4` 6,688 |
| `SIN(X)^8+COS(X)^8+X` | 8,032 | `SIN(X)^8+COS(X)^8` 7,000 (each term alone 7,872, the test p1 makes) |
| `A×SIN(X)^6+π×COS(X)^4+X` | 21,464 | `A×SIN(X)^6+π×COS(X)^4` 21,216 |

**Every term taken, the whole refused by defint's own checks (codes that move, Q1):**

| integrand | from | to | 1.12.0 | p1 | the refusing term alone at 1.12.0 |
|---|---|---|---|---|---|
| `SIN(X)^3×COS(X)+1÷X` | 0 | 1 | NOT_INTEGRABLE | IMPROPER | `1÷X` IMPROPER |
| `1÷X+SIN(X)^3×COS(X)` | -1 | 1 | NOT_INTEGRABLE | IMPROPER | `1÷X` IMPROPER |
| `SIN(X)^3×COS(X)+TAN(X)` | 0 | 2 | NOT_INTEGRABLE | IMPROPER | `TAN(X)` IMPROPER |
| `SIN(X)^3×COS(X)+SQRT(X)` | -1 | 1 | NOT_INTEGRABLE | IMPROPER | `SQRT(X)` IMPROPER |
| `SIN(X)^3×COS(X)+SQRT(-1)×X` | 0 | 1 | NOT_INTEGRABLE | UNDEFINED | `SQRT(-1)×X` UNDEFINED |
| `SIN(X)^3×COS(X)+X` | 0 | K | NOT_INTEGRABLE | BAD_ARG | either term BAD_ARG |
| `SIN(X)^3×COS(X)+X` | K | 1 | NOT_INTEGRABLE | BAD_ARG | either term BAD_ARG |

**Out of room (codes that move, Q2):** the sum needs at least the room its CAS 042 part needs, so where that part
alone is NO_ROOM, so is the sum.

| integrand | from | to | arena | 1.12.0 | p1 | the CAS 042 part alone at 1.12.0 |
|---|---|---|---|---|---|---|
| `SIN(X)^3×COS(X)+X` | 0 | 1 | 2,048 | NOT_INTEGRABLE | NO_ROOM | NO_ROOM |
| `COS(X)^2+X^2` | 0 | 1 | 2,048 | NOT_INTEGRABLE | NO_ROOM | NO_ROOM |
| `A×SIN(X)^6+π×COS(X)^4+X` | 0 | 1 | 8,800 and 16,384 | NOT_INTEGRABLE | NO_ROOM | NO_ROOM |

**True refusals that stay (a term neither path takes, or not a sum of that kind):**

| integrand | from | to | both | why |
|---|---|---|---|---|
| `SIN(X)^3×COS(X)+LN(X)` | 0 | 1 | NOT_INTEGRABLE | `LN(X)` alone is NOT_INTEGRABLE in defint (integrate's parts take it) |
| `LN(X)+SIN(X)^3×COS(X)` | 0 | 1 | NOT_INTEGRABLE | the same, the order changed |
| `SIN(X)^3×COS(X)+SIN(K×X)` | 0 | 1 | NOT_INTEGRABLE | `SIN(K×X)` alone is NOT_INTEGRABLE (a letter in the angle), in integrate too |
| `SIN(X)^3×COS(X)+X^K` | 0 | 1 | NOT_INTEGRABLE | `X^K` alone is NOT_INTEGRABLE |
| `X×SIN(X)^2+X` | 0 | 1 | NOT_INTEGRABLE | `X×SIN(X)^2` alone is NOT_INTEGRABLE in defint (parts) |
| `2×LN(EXP(SIN(X)^2×COS(X)))+X` | 0 | 1 | NOT_INTEGRABLE | rule 2's whole-subtree match, the next candidate |
| `SIN(X)^3×COS(X)+X=1` | 0 | 1 | BAD_ARG | an equation |
| `SIN(X)^3×COS(X)+LN(-1)` | 0 | 1 | UNDEFINED | a pole in a constant, as at 1.12.0 |

**Unchanged where a path already took the whole:** `SIN(X)+X` (`-COS(1)+3÷2`), `SIN(X)^2+COS(X)^3`,
`SIN(X)^3×COS(X)+COS(X)^4` and `SIN(X)^8+COS(X)^8` print what they print at 1.12.0.

## Measured on p1

- **The corpus** (1.12.0's search inputs, host, golden_check --record, against 1.12.0's own lines in c45/s1120):
  2,250,577 lines, 16 moved, all defint NOT_INTEGRABLE to an answer; the series-only build, 1,011,695 lines, the same 16.
  Every one is right against the quadrature above (32 values, 0 wrong). Examples: `((COS(X))^(1))-(X)` from π÷2 to 2 is
  `SIN(2)+π^2÷8-3`, `(X^2)+((SIN(X))^(2))` from 0.5 to 1 is `SIN(1)÷4-SIN(2)÷4+13÷24`. No other command, status or
  arena moved, including in2's 1,208,796 lines at 8,800 and 2,048 B.
- **S3 text:** 299,785 B, +753 on 1.12.0's 299,032, 31,991 under decision 105's 331,776. p1-B (one CAS 042 F per term)
  was 299,691. A first shape with its own defint twin (p1-A) was 300,449 and moved a host frame
  (taylor_ser.constprop 176 to 160), so it was dropped.
- **Frames:** no S3 frame moved against 1.12.0's build/s3/casim.su (e7b2c51); the two new ones are ds_integ 64 and
  ds_term 64. do_dtrig's frame is unchanged with its new mark. On the host, make test on p1 is all green: 20 tests,
  122,278 checks (1.12.0's count). Its frame table moved nothing; the frames it lists as not yet recorded are
  1.12.0's three at the same sizes (do_dtrig 336, dt_defint 128, td_droppos 48) and the two new ones (ds_integ 96,
  ds_term 96).

## A tension

defint now answers `COS(X)^2+X^2` from 0 to 1, and integrate still refuses `COS(X)^2+X^2`. integrate's chain is the
table, then rational functions, then CAS 017, then CAS 042 on the whole, so it has the same gap between the table and
CAS 042, and it answers `SIN(X)^3×COS(X)+X` only because CAS 017's substitution takes it. Bringing this mix to integrate
would move integrate rows, so I've left it out of this unit. It could be a later one.

## Questions for the ruling

- **Q1, the codes in the third table.** Every term is taken, so F exists, and the whole integrand's own checks refuse
  it, as they refuse any sum the table answers (`SIN(X)+1÷X` from 0 to 1 is IMPROPER at 1.12.0). Each new code is the
  refusing term's own code at 1.12.0. I read these as the "sums this unit is for" in your constraint 2. In, or keep
  1.12.0's NOT_INTEGRABLE for them?
- **Q2, NO_ROOM where the CAS 042 part runs out.** This is your constraint 1 applied (the term's code). In?
- **Q3, the CAS 042 terms together, not one by one.** That part's form and room are what defint gives it alone. The
  cost is that every such term is first asked of CAS 042's form alone, so the walk does that work twice. In?
- **Q4, mutants.** I'd plant: the walk off (`ds_integ` returning SPARE), the alone-test off (a term CAS 042 can't take
  joins the group anyway), the sign dropped on a CAS 042 term, and rule 2 off on a term (`ib_typed_ok` skipped). Yours
  too, as at CAS 045.

## The diff (p1, on d4f04a5)

```diff
diff --git a/src/casim.c b/src/casim.c
index 5e80a6a..f20f188 100644
--- a/src/casim.c
+++ b/src/casim.c
@@ -7709,6 +7709,64 @@ static __attribute__((noinline)) casim_status do_defint(const char *eqn, int var
     return finish(&c, b, out, ocap);
 }
 
+/* ---- CAS 046: a definite integral of a sum, term by term (work/046-defint-sum.md) ---- */
+static __attribute__((noinline)) void irs_reset(ctx *c, size_t mark);
+
+/* one term of a sum, sign applied: its F by CAS 006's table, added to *acc; where the table refuses it and CAS 042's
+   form takes it alone, its canonical form added to *g instead, for CAS 042's form after the walk (CAS 017's rule 2
+   asked of the term here) */
+static __attribute__((noinline)) void ds_term(ctx *c, ref t, int var, int sign, ref *acc, ref *g)
+{
+    size_t mark = c->used;
+    ref F = integ_checked(c, t, var, sign), u;
+    if (c->st == CASIM_OK) {
+        *acc = *acc == SPARE ? F : add2(c, *acc, F);
+        return;
+    }
+    if (c->st != CASIM_NOT_INTEGRABLE) return;
+    irs_reset(c, mark);                                 /* the arena back, the constants cached since dropped */
+    c->st = CASIM_OK;
+    u = ib_canon(c, t);
+    if (c->st == CASIM_OK && !ib_typed_ok(c, t, u, var) && c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
+    mark = c->used;
+    if (c->st == CASIM_OK) tn_integ(c, u, var);         /* CAS 042 takes the term alone, or the whole is refused now */
+    if (c->st != CASIM_OK) return;
+    irs_reset(c, mark);
+    if (sign < 0) u = neg(c, u);
+    *g = *g == SPARE ? u : add2(c, *g, u);
+}
+
+/* CAS 042's form refused the whole: a chain of + and - as integ walks it, from the arena as the parse left it (mark),
+   each term by the table, the terms it refuses together by CAS 042's form (so that part takes the room and the form it
+   takes alone); not a sum, the refusal stands. A term neither answers refuses the whole */
+static __attribute__((noinline)) ref ds_integ(ctx *c, ref r, int var, size_t mark)
+{
+    int m = 0, sign = 1;
+    ref y = r, acc = SPARE, g = SPARE, G;
+    while (nd(c, y)->kind == K_GROUP || nd(c, y)->kind == K_NEG) {
+        if (nd(c, y)->kind == K_NEG) sign = -sign;
+        y = nd(c, y)->a;
+    }
+    r = y;
+    if (c->st != CASIM_NOT_INTEGRABLE || (nd(c, r)->kind != K_BADD && nd(c, r)->kind != K_BSUB)) return SPARE;
+    irs_reset(c, mark);
+    c->st = CASIM_OK;
+    while (nd(c, y)->kind == K_BADD || nd(c, y)->kind == K_BSUB) m++, y = nd(c, y)->a;
+    ds_term(c, y, var, sign, &acc, &g);
+    for (int i = m - 1; i >= 0 && c->st == CASIM_OK; i--) {
+        ref z = r;
+        for (int j = 0; j < i; j++) z = nd(c, z)->a;
+        ds_term(c, nd(c, z)->b, var, nd(c, z)->kind == K_BSUB ? -sign : sign, &acc, &g);
+    }
+    if (c->st != CASIM_OK || g == SPARE || acc == SPARE) {     /* every term the table's, or none: the refusal stands */
+        if (c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
+        return SPARE;
+    }
+    G = tn_integ(c, g, var);
+    if (c->st == CASIM_OK && !ib_letters_kept(c, G, var, g)) c->st = CASIM_NOT_INTEGRABLE;
+    return c->st == CASIM_OK ? add2(c, acc, G) : SPARE;
+}
+
 /* ---- CAS 044: definite integrals of polynomials in SIN and COS (work/044-trig-definite-integrals.md) ----
    do_defint's twin with CAS 042's checked antiderivative: the bounds, the interval check, CAS 035's typed domain and
    F(hi) - F(lo) by check_rewrite's substitution, CAS 008's exact values applying, all as do_defint does them */
@@ -7731,11 +7789,13 @@ static __attribute__((noinline)) casim_status do_dtrig(const char *eqn, int var,
     if (c.st == CASIM_OK) n = parse(&c);
     if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;         /* an equation */
     if (c.st == CASIM_OK) {                                             /* CAS 042's F, as integrate makes it */
+        size_t mark = c.used;
         ref t = ib_canon(&c, n);
         if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;
         if (c.st == CASIM_OK) F = tn_integ(&c, t, var);
         if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t))     /* CAS 017's other letters */
             c.st = CASIM_NOT_INTEGRABLE;
+        if (c.st == CASIM_NOT_INTEGRABLE) F = ds_integ(&c, n, var, mark);       /* CAS 046: a sum, term by term */
     }
     if (c.st != CASIM_OK) return finish(&c, F, out, ocap);
     f = canon(&c, n);                                                   /* the integrand, for the interval check */
```
