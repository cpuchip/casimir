# CAS 047: rule 2 reads LN and LOG of a typed EXP or ALOG as holding everywhere

Status: ACCEPTED at 5178e41 (abacus #19250, 755331e): make check and the 20 test binaries green (122,394 checks),
golden_check 10,822 of 10,822, h047 0 of 1,788 runs failing (byte for byte p1's), the older sets 76 of 36,790 records
moved, all lawful (h045: 26 rows such as `K×LOG(ALOG(SIN(X)×COS(X)))` from 1 to 3, 44 records to a right answer, 3 from
NO_ROOM to an answer, 25 to NO_ROOM, 23 of them at 2,048 B and 2 at 8,800 B that answer at 16,384 B; h046: the pin),
the 5 mutants red on h047 and on a test binary. Built and sent at 5178e41 (#19244); the blueprint (p1) ruled in
(#19232), h047 frozen (sha256 0270b48f…6fbc2, 447 rows) and src GO given (#19240).

- **The run through scripts/mutants.py itself** at 5178e41 (make test on each copy; 2 jobs of 2, nice 19, under a host
  claim, 12:31:31Z to 12:47:31Z on 2026-12-01): 4 of 4 caught. cas047-expo-off by build/defint_test and
  build/integrate_test, cas047-ln-any by golden lines 10460-10463, 10487 and 10488 (before the test binaries),
  cas047-alog-off by build/defint_test and build/integrate_test, cas047-all-fns by build/integrate_test. Memory wasn't
  sampled.
- **For 1.14.0's notes, Not yet (abacus #19250):** `LN(ALOG(u))` and `LOG(EXP(u))` stay refused in both commands,
  alone too, where `u×LN(10)` and `u÷LN(10)` answer: `LN(ALOG(SIN(X)^2×COS(X)))` from 0 to 1. Not rule 2's refusal,
  and a conservative one.

## As built

src/casim.c is p1 byte for byte (the diff at the end, sha256 3e67dfdb…, on c61e615). The tests are the blueprint's:
ln047() in defint_test (ds046's pin moved in place to an is() row, and cas047-ln-any's row) and in integrate_test.
scripts/mutants.py gains cas047-expo-off, cas047-ln-any, cas047-alog-off and cas047-all-fns (665 mutants, each
anchor found once). make test at this commit: all green, 20 tests, 122,394 checks (1.13.0: 122,350), the host frame
table as recorded.

## The unit

- **Why now:** 1.13.0's notes carry it under Not yet: `2×LN(EXP(SIN(X)^2×COS(X)))` from 0 to 1 is NOT_INTEGRABLE in
  defint and integrate alike, though `LN(EXP(SIN(X)^2×COS(X)))` is `SIN(1)^3÷3`. CAS 046 pins its sum
  (`2×LN(EXP(SIN(X)^2×COS(X)))+X`) refused, to move on purpose here (abacus #18841).
- **The question:** can CAS 017's rule 2 pass LN(EXP(u)) under a factor, without letting through any answer that has a
  value where the typed integrand has none?

## Where the refusal comes from (read and probed, not guessed)

Rule 2 (ib_domain_kept) asks that a typed LN, LOG, ASIN, ACOS, ATANH, ACOSH or TAN be held in t, the canonical
integrand, as ib_canon of the typed node. ib_canon(LN(EXP(u))) is u. `LN(EXP(SIN(X)^2×COS(X)))` passes because t is u.
Under a factor, `2×LN(EXP(SIN(X)^2×COS(X)))` has t = `2×SIN(X)^2×COS(X)`, a product of three factors, and u (a product
of two) is no subtree of it, so ib_holds says no. A sum u fares worse: `2×LN(EXP(SIN(X)+COS(X)))` has t =
`2×SIN(X)+2×COS(X)`, where u's terms took the factor.

## 1. The soundness argument, and the shape taken

Rule 2 exists so an answer never has a value where the integrand has none. LN and LOG limit the domain to an argument
above 0. A typed EXP(v) or ALOG(v) is above 0 at every X where v has a value. So LN(EXP(v)) and LOG(ALOG(v)) (and
LN(ALOG(v)), LOG(EXP(v))) limit nothing beyond v's own domain, and v's own items are checked already: ib_typed_ok
walks into every typed argument (K_RFN's a), so LN(EXP(LN(X)-LN(X)+X)) still meets LN(X) and refuses when t lost it, and
LN(EXP(X÷X×X)) still meets the divisor X. The LN node itself has nothing left to ask, so the check returns true for it.

**Taken: shape (b),** in ib_domain_kept: for F_LN and F_LOG, an argument typed EXP or ALOG is no domain item. It reads
the typed tree only, so it takes no arena: a first version that read the argument's canonical form moved 240 corpus
lines at 2,048 B from NOT_INTEGRABLE to NO_ROOM, since it canonicalized every LN's argument. 12 lines added and 1
changed (p1's diff, at the end). It needs no K_GROUP case: the parser wraps a group only around a chain of numbers
(closer(), numeric_chain), never around EXP(…), and a version with a loop through groups left that loop's mutant
alive.

**Measured against shape (a)** (sub-product matching in ib_holds, its diff at the end):

| | (a) sub-product in ib_holds | (b) LN/LOG of a typed EXP/ALOG |
|---|---|---|
| 2×LN(EXP(SIN(X)^2×COS(X))), -LN(EXP(SIN(X+1)×COS(X+1)^2)) | answers | answers |
| COS(X)×LN(EXP(SIN(X)^2×COS(X))) (t merges COS(X)×COS(X)) | refused | answers |
| 2×LN(EXP(SIN(X)+COS(X))) (u a sum) | refused | answers |
| 2×LOG(ALOG(X×SIN(X))) in integrate | refused | answers |
| what else it lets in | the whole-node match widens for every rule 2 check that uses it (LN, LOG, ASIN, ACOS, ATANH, ACOSH, TAN, SQRT's second form), for any typed node canon collapses to a product | LN/LOG of an always-positive typed argument, nothing else |
| generated set (below) | 1,035 answers moved, 0 wrong, 0 leaks | 1,704, 0 wrong, 0 leaks |

(a) answers fewer and widens a matcher every rule 2 check uses; its reason ("u is somewhere in t") isn't why the
answer is sound. (b) says the reason.

**Measured and left out: (c),** (b) plus SQRT of a typed EXP/ALOG and a power that isn't whole of one (its diff at the end). It
moves Y07's integrate (`SQRT(EXP(X))^2` is `EXP(X)`) and `COS(LN(SQRT(EXP(X))^2))` from 0 to 1 (`SIN(1)`), 0 wrong.
But in the generated set it also gives 15 defint rows NO_ROOM at 2,048 B that are NOT_INTEGRABLE at 8,800 and
65,536 B (`-(2×SQRT(EXP(SIN(X+1)×COS(X+1)^2))^2+X)` from -1 to 1): 1.13.0's Not yet item "NO_ROOM on group-only
refusals", reached by new rows. (b) gives none of those. (c) is a unit of its own, after that item, if wanted.

## 2. Rows, predicted before src

Every value below is p1's (on 1.13.0's code, c61e615) and judged: defint by quadrature (graded from each
end, K at 1.37 and 2.9), integrate by a central difference of F against f at 41 points from -2.5 to 2.5. Nothing here
is from a hidden set; the rows are the notes' Not yet examples and my own. Y06, Y07 and Y08 are my reading of #19223's
labels: Y06 `LN(EXP(X))`, Y07 and Y08 the two `SQRT(EXP(X))^2` rows of the notes.

**Moved, defint:**

| integrand | lo | hi | 1.13.0 | CAS 047 |
|---|---|---|---|---|
| `2×LN(EXP(SIN(X)^2×COS(X)))` | 0 | 1 | NOT_INTEGRABLE | `2×SIN(1)^3÷3` |
| `2×LN(EXP(SIN(X)^2×COS(X)))+X` | 0 | 1 | NOT_INTEGRABLE | `2×SIN(1)^3÷3+1÷2` (ds046's pin) |
| `-LN(EXP(SIN(X+1)×COS(X+1)^2))` | 0 | 1 | NOT_INTEGRABLE | `-COS(1)^3÷3+COS(2)^3÷3` |
| `COS(X)×LN(EXP(SIN(X)^2×COS(X)))` | 0 | 1 | NOT_INTEGRABLE | `-SIN(4)÷32+1÷8` |
| `2×LN(EXP(SIN(X)+COS(X)))` | 0 | 1 | NOT_INTEGRABLE | `2×SIN(1)-2×COS(1)+2` |

**Moved, integrate (point 3: rule 2 is shared):**

| integrand | 1.13.0 | CAS 047 |
|---|---|---|
| `2×LN(EXP(SIN(X)^2×COS(X)))` | NOT_INTEGRABLE | `2×SIN(X)^3÷3` |
| `-LN(EXP(SIN(X+1)×COS(X+1)^2))` | NOT_INTEGRABLE | `COS(X+1)^3÷3` |
| `COS(X)×LN(EXP(SIN(X)^2×COS(X)))` | NOT_INTEGRABLE | `X÷8-SIN(4×X)÷32` |
| `2×LN(EXP(SIN(X)+COS(X)))` | NOT_INTEGRABLE | `2×SIN(X)-2×COS(X)` |
| `2×LOG(ALOG(X×SIN(X)))` | NOT_INTEGRABLE | `2×SIN(X)-2×X×COS(X)` |

**Kept, with the reason measured** (an instrumented build printed rule 2's verdict and tn_integ's first step for each
defint row; the probe was thrown away):

| row | 1.13.0 and CAS 047 | why |
|---|---|---|
| Y06: defint `LN(EXP(X))` from -1 to 1 | NOT_INTEGRABLE | Not rule 2: it passes (t is X, u whole). defint has two ways and neither takes it: CAS 006's table refuses it NOT_INTEGRABLE (do_dtrig runs only after that), and CAS 042's form takes SIN and COS polynomials only (tn_integ refuses at its first step, no SIN or COS found). integrate answers `X^2÷2` at 1.13.0 through CAS 017's search, which defint doesn't have. Out of scope: a defint path, not rule 2. |
| defint `2×LN(EXP(X))` and `2×LN(EXP(X^2))` from -1 to 1, `2×LN(EXP(1÷X))` from 0.5 to 1 | NOT_INTEGRABLE | the same: rule 2 passes at 1.13.0 already, tn_integ finds no SIN or COS. integrate answers each at 1.13.0. |
| defint `2×LN(EXP(LN(X)))` from 0.5 to 1 (#19224) | NOT_INTEGRABLE | the same. So this row stays where it is, not in the moved column as #19224 asks: rule 2 passes it at 1.13.0 (LN(X) is held in t, as you said), and integrate answers it then (`-2×X+2×X×LN(X)`), but defint has no way to integrate LN(X). |
| Y07: defint `SQRT(EXP(X))^2` from 0 to 1, integrate `SQRT(EXP(X))^2` | NOT_INTEGRABLE | rule 2 refuses on the SQRT (EXP(X) isn't a base to a power that isn't whole in t = `EXP(X)`). (c)'s case, out of scope. defint would refuse after it anyway (no SIN or COS). |
| Y08: `COS(LN(SQRT(EXP(X))^2))` from 0 to 1 | NOT_INTEGRABLE | the same SQRT; (c) answers `SIN(1)`. |
| `2×LN(EXP(LN(X)-LN(X)+X))`, both commands | NOT_INTEGRABLE | the LN node passes now, and ib_typed_ok walks into u and meets LN(X), which t (`2×X`) lost. |
| `2×LN(EXP(X÷X×X))`, both commands | NOT_INTEGRABLE | u's divisor X isn't a denominator of t (`2×X`): ib_keeps refuses. |
| defint `LN(X)-LN(X)+X`, `EXP(LN(X))` from 0.5 to 1 | NOT_INTEGRABLE | no EXP under the LN; rule 2 as at 1.13.0. |
| defint `LN(EXP(TAN(X)))×COS(X)` from 1 to 2 (td045's pin) | NOT_INTEGRABLE | u's TAN isn't held in t (`SIN(X)`): TAN's pole at π÷2 is inside. |
| `2×LN(2×EXP(X))`, `2×LN(EXP(X)^2)` | as at 1.13.0 | the argument isn't typed EXP or ALOG (a product, a power): rule 2 as at 1.13.0. integrate already answers both (`LN(2×EXP(X))^2`, `LN(EXP(X)^2)^2÷2`), since t holds the LN whole. |

## 3. Both commands

Rule 2's callers are integrate's CAS 017 path, its CAS 042 path (do_itrig), defint's CAS 042 path (do_dtrig) and CAS
046's per-term check (ds_term); CAS 044's twin is do_dtrig. All read ib_domain_kept, so all move together. Rule 3
(sum's sm_domain) is its own copy and isn't touched: sum doesn't move.

## 4. The pin

ds046's `2×LN(EXP(SIN(X)^2×COS(X)))+X` from 0 to 1 moves to `2×SIN(1)^3÷3+1÷2`, judged by quadrature, and becomes an
`is()` row. On p1 with 1.13.0's tests, make test fails that one check and no other (defint_test 1 of 2,275; every
other test green). cas046-rule2-off (ds_term without its rule 2 check) is then caught by `SIN(X)^3÷SIN(X)+X` from 0.5
to 1 (defint_test.c:485), which it makes IMPROPER (status 11) where NOT_INTEGRABLE is wanted: measured on p1 with the
pin moved and the mutant applied.

## 5. Size, frames, mutants

- **S3 text:** 299,817 B, +41 on 1.13.0's 299,776 (scripts/size-s3.sh at p1 and at the tag's tree 0b1a937, same
  run), 31,959 under decision 105's 331,776.
- **Frames:** none moved, host or S3: every frame in build/frames/casim.su and build/s3/casim.su equals 0b1a937's by
  function (ib_typed_ok 80 on the host, 48 on the S3). ib_expo is inlined and has no frame of its own.
- **Bench code** (scripts/device.sh --build at 16,384 B): 436,216 B, 20 more than 1.13.0's 436,196.
- **Mutants,** each run against p1 with the unit's rows (below) in defint_test and integrate_test; all caught:

| mutant | what it does | caught by |
|---|---|---|
| cas047-expo-off | the new check gone (1.13.0's rule 2) | defint_test 7, integrate_test 5: the moved rows |
| cas047-ln-any | LN and LOG never a domain item: the EXP condition dropped (abacus's) | integrate_test 2: `LN(X)-LN(X)+SIN(X)^2` (integrate_test.c:516) answers `X÷2-SIN(2×X)÷4`; and defint's new row below |
| cas047-alog-off | EXP only | `2×LOG(ALOG(SIN(X)^2×COS(X)))` (defint), `2×LOG(ALOG(X×SIN(X)))` (integrate) |
| cas047-all-fns | the check for ASIN, ACOS, ATANH, ACOSH and TAN too | integrate_test: `ASIN(EXP(X))-ASIN(EXP(X))+X` answers `X^2÷2`, though ASIN(EXP(X)) has no value for X above 0 |
| cas046-rule2-off | (CAS 046's, re-run) | defint_test: `SIN(X)^3÷SIN(X)+X` from 0.5 to 1 |

  cas047-ln-any in defint (abacus #19232 asked, measured on p1 with the mutant): `LN(X)-LN(X)+SIN(X)^2` from -1 to 1
  is NOT_INTEGRABLE at 1.13.0 and p1 and IMPROPER under the mutant. CAS 042's form now gets an F, and the interval
  check then refuses on the typed LN(X), whose domain stops at 0. The same from 0 to 1 is IMPROPER too. From 0.5 to
  1 and from 1 to 2 the mutant answers (`SIN(1)÷4-SIN(2)÷4+0.25`, the value of SIN(X)^2 there), where 1.13.0 and p1
  refuse: there rule 2's refusal is conservative, since LN(X) has a value on the whole interval. So the unit pins
  the -1 to 1 row, refused NOT_INTEGRABLE. `LN(X)-LN(X)+X` doesn't move under the mutant at any of these bounds
  (no SIN or COS for CAS 042).

- **The unit's rows** (p1's, for the src step):
  - defint_test, a new ln047(): `is()` for the five moved defint rows above (the pin among them, as ds046's row
    changed in place), `2×LN((EXP(SIN(X)^2×COS(X))))` (parentheses doubled) and `2×LOG(ALOG(SIN(X)^2×COS(X)))`, both
    `2×SIN(1)^3÷3`; `refused()` for `2×LN(EXP(LN(X)-LN(X)+X))` and `2×LN(EXP(X÷X×X))` from 0.5 to 1, Y06,
    `2×LN(EXP(LN(X)))` from 0.5 to 1, Y07, Y08 and `LN(X)-LN(X)+SIN(X)^2` from -1 to 1 (cas047-ln-any's).
  - integrate_test, a new ln047(): `is()` for the five moved integrate rows, `refused()` for
    `2×LN(EXP(LN(X)-LN(X)+X))`, `2×LN(EXP(X÷X×X))`, `ASIN(EXP(X))-ASIN(EXP(X))+X` and `SQRT(EXP(X))^2`.

## Generated set

gen47.py: 27 inner u (trig products and sums, X and its powers, LN(X), SQRT(X), 1÷X, TAN(X),
ASIN(X), letters, and the cancelling ones), 10 wrappers (LN(EXP(u)), LOG(ALOG(u)), LN(ALOG(u)), LOG(EXP(u)),
SQRT(EXP(u))^2, EXP(u)^(1÷2), SQRT(EXP(u)), LN(2×EXP(u)), LN(EXP(u)^2), LN((EXP(u)))), 13 outer shapes (a factor
before or after, a minus, a quotient, a sum, a group), through integrate at 65,536 and 8,800 B and defint over five
bound pairs at 65,536, 8,800 and 2,048 B: 59,670 rows. check47.py judges every answer that moved, and flags a leak
wherever the answer has a value on an interval where the typed integrand has none (a single point, as
`SQRT(X)÷X`'s 0, which 1.13.0 answers `2×SQRT(X)`, is the contract integrate already has). With every answer doubled it
reports 9,378 findings, so it can fail.

| shape | rows moved | answers judged | wrong | leaks | NO_ROOM moves at 2,048 B |
|---|---|---|---|---|---|
| (a) | 1,398 | 1,035 | 0 | 0 | 360 from NOT_INTEGRABLE, each answered at 8,800 and 65,536 B |
| (b), p1 | 2,270 | 1,704 | 0 | 0 | 558 from NOT_INTEGRABLE, each answered at 8,800 and 65,536 B; 6 from NO_ROOM to an answer |
| (c) | 2,417 | 1,780 | 0 | 0 | 573 from NOT_INTEGRABLE: 558 answered with room, 15 NOT_INTEGRABLE with room (above); 6 from NO_ROOM to an answer, 55 from NO_ROOM to NOT_INTEGRABLE |

A NO_ROOM at 2,048 B where 8,800 B answers is the room the answer needs, the arena rule as at 1.13.0. In integrate at
8,800 B, p1 moves 3 rows from NO_ROOM to an answer and 5 from NO_ROOM to NOT_INTEGRABLE (each NOT_INTEGRABLE at
65,536 B too, so the new refusal is the truer one), and 3 from NOT_INTEGRABLE to NO_ROOM that stay NOT_INTEGRABLE at
65,536 B: `(X+1)×LN(EXP(LN(X)×X))` and its LOG(ALOG) and doubled-parentheses twins. Those three are 1.13.0's Not yet
class "where substitution and parts run out of room first, NO_ROOM stands", reached now that rule 2 lets them into the
search; the notes' item gains them as an example (ruled, #19232).

The 2.25 M-line search corpus (1.13.0's survivor search inputs) moves no line under (a), (b) or (c); it has no integrate rows.

## A count corrected in the records (found while reusing the search)

The search corpus is 2,250,409 lines through the build, and 1,011,613 through the series-only build: `wc -l`
over the inputs and over golden_check's output agree. The mutant records from 1.7.0 to 1.13.0 (and work/045, work/046)
say 2,250,577 and 1,011,695. The comparison script split each file on newlines and counted the empty string after the
last one, one line too many per file: 168 files and 82. No line's verdict or move is affected; the counts of moved
lines were taken from the diffs themselves. Ruled and done in its own commit (abacus #19232): struck in place in
work/045 and work/046, a dated correction at the end of each record, and the script fixed with a control. 1.7.0's
2,220,571 was the same error (2,220,409 over 162 files); 1.5.0's and 1.6.0's counts were right.

## p1's diff (on c61e615, sha256 of the diff 3e67dfdb…)

```diff
diff --git a/src/casim.c b/src/casim.c
index 1166d1c..2bd7a1d 100644
--- a/src/casim.c
+++ b/src/casim.c
@@ -12703,6 +12703,14 @@ static bool ib_holds(ctx *c, ref t, ref s, bool pow)
     return h;
 }
 
+/* CAS 047: an argument typed EXP(v) or ALOG(v) is above 0 wherever it has a value, and v's own items are
+   ib_typed_ok's to check (it walks into the argument) */
+static bool ib_expo(ctx *c, ref a)
+{
+    const node *y = nd(c, a);
+    return y->kind == K_RFN && (y->id == F_EXP || y->id == F_ALOG);
+}
+
 /* rule 2: a typed function that limits var's domain (LN, LOG, ASIN, ACOS, ATANH, ACOSH; TAN's poles), or SQRT or a power
    that isn't a whole number, must still be in t: canon drops LN(X)-LN(X), 0×LN(X), EXP(LN(X)), TAN(X)^0 and
    X^(-A)×X^A, and the answer would have a value where the integrand has none */
@@ -12713,7 +12721,10 @@ static bool ib_domain_kept(ctx *c, ref r, ref t, int var)
     if (x->kind == K_RFN && raw_has_var(c, x->a, var) && contains(c, ib_canon(c, x->a), var)) {
         x = nd(c, r);
         switch (x->id) {
-        case F_LN: case F_LOG: case F_ASIN: case F_ACOS: case F_ATANH: case F_ACOSH: case F_TAN:
+        case F_LN: case F_LOG:
+            if (ib_expo(c, x->a)) return true;                  /* CAS 047 */
+            /* fall through */
+        case F_ASIN: case F_ACOS: case F_ATANH: case F_ACOSH: case F_TAN:
             return ib_holds(c, t, ib_canon(c, r), false);
         case F_SQRT: return ib_holds(c, t, ib_canon(c, x->a), true) || ib_holds(c, t, ib_canon(c, r), false);
         default: return true;
```

## The two shapes measured and not taken

(a), sub-product matching in ib_holds:

```diff
diff --git a/src/casim.c b/src/casim.c
index 1166d1c..e26859c 100644
--- a/src/casim.c
+++ b/src/casim.c
@@ -12692,6 +12692,14 @@ static bool ib_holds(ctx *c, ref t, ref s, bool pow)
     bool h = false;
     if (!enter(c)) return false;
     if (!pow && cmp(c, t, s) == 0) h = true;
+    else if (!pow && x->kind == K_MUL && nd(c, s)->kind == K_MUL && nd(c, s)->n < x->n) {     /* CAS 047 (a): s a sub-product */
+        int k = 0;
+        for (int i = 0; i < nd(c, s)->n; i++)
+            for (int j = 0; j < x->n; j++)
+                if (cmp(c, list(c, nd(c, s)->a)[i], list(c, nd(c, t)->a)[j]) == 0) { k++; break; }
+        h = k == nd(c, s)->n;
+        x = nd(c, t);
+    }
     else if (pow && x->kind == K_POW && cmp(c, x->a, s) == 0) {
         const node *e = nd(c, x->b);
         h = e->kind != K_NUM || val(c, x->b)->q != 1;
```

(c), (b) plus SQRT and a power of a typed EXP or ALOG (on (b)'s first version, with the loop through groups):

```diff
diff --git a/src/casim.c b/src/casim.c
index 1166d1c..433fe35 100644
--- a/src/casim.c
+++ b/src/casim.c
@@ -12703,6 +12703,15 @@ static bool ib_holds(ctx *c, ref t, ref s, bool pow)
     return h;
 }
 
+/* CAS 047: an argument typed EXP(v) or ALOG(v) is above 0 wherever it has a value, and v's own items are
+   ib_typed_ok's to check (it walks into the argument) */
+static bool ib_expo(ctx *c, ref a)
+{
+    const node *y = nd(c, a);
+    while (y->kind == K_GROUP) y = nd(c, y->a);
+    return y->kind == K_RFN && (y->id == F_EXP || y->id == F_ALOG);
+}
+
 /* rule 2: a typed function that limits var's domain (LN, LOG, ASIN, ACOS, ATANH, ACOSH; TAN's poles), or SQRT or a power
    that isn't a whole number, must still be in t: canon drops LN(X)-LN(X), 0×LN(X), EXP(LN(X)), TAN(X)^0 and
    X^(-A)×X^A, and the answer would have a value where the integrand has none */
@@ -12713,9 +12722,13 @@ static bool ib_domain_kept(ctx *c, ref r, ref t, int var)
     if (x->kind == K_RFN && raw_has_var(c, x->a, var) && contains(c, ib_canon(c, x->a), var)) {
         x = nd(c, r);
         switch (x->id) {
-        case F_LN: case F_LOG: case F_ASIN: case F_ACOS: case F_ATANH: case F_ACOSH: case F_TAN:
+        case F_LN: case F_LOG:
+            if (ib_expo(c, x->a)) return true;                  /* CAS 047 */
+            /* fall through */
+        case F_ASIN: case F_ACOS: case F_ATANH: case F_ACOSH: case F_TAN:
             return ib_holds(c, t, ib_canon(c, r), false);
-        case F_SQRT: return ib_holds(c, t, ib_canon(c, x->a), true) || ib_holds(c, t, ib_canon(c, r), false);
+        case F_SQRT: if (ib_expo(c, x->a)) return true;     /* CAS 047 */
+            return ib_holds(c, t, ib_canon(c, x->a), true) || ib_holds(c, t, ib_canon(c, r), false);
         default: return true;
         }
     }
@@ -12727,7 +12740,8 @@ static bool ib_domain_kept(ctx *c, ref r, ref t, int var)
     if (x->kind == K_BPOW && raw_has_var(c, x->a, var) && !raw_has_var(c, x->b, var) &&
         contains(c, ib_canon(c, nd(c, r)->a), var)) {
         ref e = ib_canon(c, nd(c, r)->b);
-        if (nd(c, e)->kind != K_NUM || val(c, e)->q != 1) return ib_holds(c, t, ib_canon(c, nd(c, r)->a), true);
+        if (nd(c, e)->kind != K_NUM || val(c, e)->q != 1)
+            return ib_expo(c, nd(c, r)->a) || (c->st == CASIM_OK && ib_holds(c, t, ib_canon(c, nd(c, r)->a), true));   /* CAS 047 */
     }
     return c->st == CASIM_OK;
 }
```
