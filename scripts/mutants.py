#!/usr/bin/env python3
"""Deliberate faults in casim, each of which the tests must catch.

Each mutant is one exact replacement in a source file, applied in a copy of the repo under
build/mutants/<name> (the build/ tree copied too, so the core is not rebuilt). A mutant counts only
when its text was found, it builds, and `make test` then fails; the tests that caught it are named.
Exit 0 only when every mutant is caught.

The frame table is re-recorded in each copy before its test (CAS 014): a fault often moves a frame, and the frame
gate runs first in make check, so it would stop the run before any test of values and "catch" a mutant only because
its code changed shape. The faults whose catch is the frame table itself are listed in FRAME_CAUGHT.

    scripts/mutants.py            every mutant
    scripts/mutants.py NAME ...   the named ones
    scripts/mutants.py --anchors  only that every anchor is found once (make check; CAS 023: a full run's
                                  shards stopped on five anchors the build had moved)
"""
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# name: [(file, old text, new text), ...]: every replacement must apply. The unit CAS 002's four first,
# then CAS 001's four (rewritten for the canonical-form code), then ours.
MUTANTS = {
    # 003: expand not entering function arguments
    "expand-skips-fn-args": [
        ("src/casim.c", "        return fn(c, x->id, expand(c, x->a));", "        return r;"),
    ],
    # 003: collect printing one power twice (no merge after expanding)
    "collect-power-twice": [
        ("src/casim.c", "            while (j < nc && ct[j].k != k) j++;", "            j = nc;"),
    ],
    # 003 review, delta passes: the order-free adder, sums made primitive that merge, collect's c_k
    "add-one-end": [
        ("src/casim.c", "term_coef(c, t[s.p > 0 ? lo++ : hi--])", "term_coef(c, t[lo++])"),
    ],
    "run-unsorted": [
        ("src/casim.c", "        sort(c, t + i, j - i, by_coef);", "        (void)by_coef;"),
    ],
    "one-denominator-group": [
        ("src/casim.c", "            int64_t d = term_coef(c, t[i]).q;", "            int64_t d = 1;"),
        ("src/casim.c", "            if (term_coef(c, t[lo]).q != q) lo++;\n            else if (term_coef(c, t[hi]).q != q) hi--;\n            else if",
         "            if"),
    ],
    "sum-div-unmerged": [
        ("src/casim.c", "    return c->apart ? add(c, list(c, l), n) : flat_node(c, K_ADD, l, n);", "    return flat_node(c, K_ADD, l, n);"),
    ],
    "collect-ck-raw": [
        ("src/casim.c", "if (nd(c, ct[i].c)->kind == K_ADD) ct[i].c = mul(c, &ct[i].c, 1);", "(void)ct;"),
    ],
    "apart-not-set-by-run": [
        ("src/casim.c", "        if (!ok) {\n            c->apart = true;", "        if (!ok) {"),
    ],
    "apart-not-set-by-fold": [
        ("src/casim.c", "    if (!ok) c->apart = true;\n", ""),
    ],
    "content-apart": [
        ("src/casim.c", "        for (int q = 0; f && q < nf; q++)\n            if (is_num(c, f[q])) {", "        for (int q = 0; f && q < nf; q++)\n            if (q < 0) {"),
    ],
    "no-walk-fallback": [
        ("src/casim.c", "    if (add_by_den(c, t, n, acc)) return true;\n    *acc = a0;", "    if (add_by_den(c, t, n, acc)) return true;\n    (void)a0;\n    return false;"),
    ],
    "no-resort": [
        ("src/casim.c", "        for (int q = 0; q < nf; q++) resort |= is_num(c, f[q]);\n", ""),
    ],
    "sign-from-first": [
        ("src/casim.c", "if (frac_cmp(a.p, a.q, big.p < 0 ? -big.p : big.p, big.q) > 0) big = v;", "if (big.p == 0) big = v;"),
    ],
    "no-sign-content": [
        ("src/casim.c", "                if (big.p < 0) rat_int(&k, -1);\n                return k;", "                (void)big;\n                return k;"),
    ],
    # CAS 004: the stamp ignored, STU's exponent minus as the 35s's, the replacement's stamp ignored,
    # TOO_LONG truncated instead of refused (the unit's list, casim's side)
    "stamp-ignored": [
        ("src/casim.c", "    rtl = rq->model == CASIM_MODEL_STU;", "    rtl = false;"),
    ],
    "stu-exponent-minus-tight": [
        ("src/casim.c", "    return c->rtl && op == O_PNEG ? LEVEL[O_NEG] : LEVEL[op];", "    return (void)c, LEVEL[op];"),
    ],
    "repl-stamp-ignored": [
        ("src/casim.c", "    c.rtl = repl_rtl;                   /* read as its own model (CAS 004) */", "    (void)repl_rtl;"),
    ],
    "too-long-truncated": [
        ("src/casim.c", "        if (w.full) c->st = CASIM_TOO_LONG;\n", ""),
        ("src/casim.c", "    if (w.full || c->st == CASIM_TOO_LONG || c->st == CASIM_NO_ROOM) out[0] = '\\0';",
         "    if (c->st == CASIM_TOO_LONG || c->st == CASIM_NO_ROOM) out[0] = '\\0';"),
    ],
    # CAS 005: the unit's list
    "solve-root-dropped": [
        ("src/casim.c", "        if (x->deg == 1) rational_root(rs, nr, x->b, x->a, x->mult);",     # in fac_roots since CAS 056
         "        if (x->deg == 1 && x->mult > 1) rational_root(rs, nr, x->b, x->a, x->mult);"),
    ],
    "solve-multiplicity-lost": [
        ("src/casim.c", "    if (x->mult > 1) puts_(w, \" (MULT \"), put_int(w, x->mult), puts_(w, \")\");",
         "    if (x->mult > 9) puts_(w, \" (MULT \"), put_int(w, x->mult), puts_(w, \")\");"),
    ],
    "solve-verification-skipped": [
        ("src/casim.c", "    return !__builtin_mul_overflow(p, r, &t) && !__builtin_add_overflow(h->a[0], t, &t) && t == 0;",
         "    return !__builtin_mul_overflow(p, r, &t) && !__builtin_add_overflow(h->a[0], t, &t);"),
    ],
    "solve-partial-as-solved": [
        ("src/casim.c", "    if (f->n >= 3) {\n        puts_(w, \"PARTIAL, DEGREE \")", "    if (f->n >= 30) {\n        puts_(w, \"PARTIAL, DEGREE \")"),
    ],
    "solve-plus-minus-collapsed": [
        ("src/casim.c", "    for (int s = -1; s <= 1; s += 2) {\n        iroot x", "    for (int s = 1; s <= 1; s += 2) {\n        iroot x"),
    ],
    "solve-stamp-ignored": [
        ("src/casim.c", "    return (model == CASIM_MODEL_STU ? SF_RTL : 0) | ((angle & ANGLE_CX)",
         "    return (0 ? SF_RTL : 0) | ((angle & ANGLE_CX)"),
    ],
    # CAS 006: the unit's list, and each of the check's two rewrites (abacus #5124)
    "integ-substitution-a-dropped": [
        ("src/casim.c", "        return mul2(c, r, a_inv);\n    }", "        (void)a_inv;\n        return r;\n    }"),
    ],
    "integ-sin-sign-lost": [
        ("src/casim.c", "        case F_SIN: r = neg(c, mul2(c, fn(c, F_COS, uc), angle_factor(c, true))); break;",
         "        case F_SIN: r = mul2(c, fn(c, F_COS, uc), angle_factor(c, true)); break;"),
    ],
    "integ-abs-dropped": [
        ("src/casim.c", "    if (rat_is(n, -1, 1)) return mul2(c, fn(c, F_LN, fn(c, F_ABS, uc)), power(c, pnum(c, &lin[1]), small(c, C_M1)));",
         "    if (rat_is(n, -1, 1)) return mul2(c, fn(c, F_LN, uc), power(c, pnum(c, &lin[1]), small(c, C_M1)));"),
    ],
    "integ-deg-factor-lost": [
        ("src/casim.c", "        case F_COS: r = mul2(c, fn(c, F_SIN, uc), angle_factor(c, true)); break;",
         "        case F_COS: r = fn(c, F_SIN, uc); break;"),
    ],
    "integ-verification-skipped": [
        ("src/casim.c", "    t = expand_fully(c, t);\n    return c->st == CASIM_OK && is_k(c, t, 0, 1);\n}",
         "    t = expand_fully(c, t);\n    return c->st == CASIM_OK || is_k(c, t, 0, 1);\n}"),
        ("src/casim.c", "        case F_EXP: r = fn(c, F_EXP, uc); break;", "        case F_EXP: r = fn(c, F_EXP, mul2(c, uc, small(c, C_2))); break;"),
    ],
    "integ-stamp-ignored": [
        ("src/casim.c", "    st = do_integrate(eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);",
         "    st = do_integrate(eqn, var, angle, out, cap, arena, arena_cap, ((void)model, false));"),
    ],
    "integ-plus-c": [
        ("src/casim.c", "    if (c.st == CASIM_OK) F = integ(&c, n, var);         /* each term checked as it goes (integ_checked) */",
         "    if (c.st == CASIM_OK) F = add2(&c, integ(&c, n, var), leaf(&c, K_VAR, 2));"),
    ],
    "integ-check-no-sgn-abs": [
        ("src/casim.c", "g->a) != 0) continue;\n                    list(c, l)[i] = power(c, g->a, small(c, C_M1));\n                    list(c, l)[j] = small(c, C_1);",
         "g->a) != 0) continue;\n                    (void)l;"),
    ],
    "integ-check-no-tan": [
        ("src/casim.c", "        if (x->id == F_TAN && !c->sub_val) v = mul2(c, fn(c, F_SIN, a), power(c, fn(c, F_COS, a), small(c, C_M1)));",
         "        if (0) v = a;"),
    ],
    # CAS 007: the unit's list, then the search's own parts (the disks' pairing, a wide interval, the finder)
    "factor-dropped": [
        ("src/casim.c", "                if (times && *ni <= SOLVE_DEG) {\n                    it[(*ni)++] = (fitem){g, times, false};",
         "                if (times && *ni <= SOLVE_DEG) {\n                    (void)it;"),
    ],
    "factor-multiplicity-lost": [
        ("src/casim.c", "            if (it[i].mult > 1) puts_(&o, \"^\"), put_int(&o, it[i].mult);", "            (void)0;"),
    ],
    "factor-content-lost": [
        ("src/casim.c", "!rat_is(&content, 1, 1)) put_content(&o, &content, kud ? 1 : 3);",
         "!rat_is(&content, 1, 1)) (void)put_content;"),
    ],
    "factor-content-sign-flipped": [
        ("src/casim.c", "        bool kud = content.q != 1 && !(c.nm & NM_DEC);",
         "        if (content.p < 0) content.p = -content.p;\n        bool kud = content.q != 1 && !(c.nm & NM_DEC);"),
    ],
    # CAS 019's k×u÷d content (abacus #8758): →DEC keeps p÷q×u, a lone sum is parenthesised before ÷q, and q is printed
    "factor-content-kud-under-dec": [
        ("src/casim.c", "        bool kud = content.q != 1 && !(c.nm & NM_DEC);", "        bool kud = content.q != 1;"),
    ],
    "factor-content-sum-bare": [
        ("src/casim.c", "(items > 1 || it[i].mult > 1 || o.n > 0 || kud);", "(items > 1 || it[i].mult > 1 || o.n > 0);"),
    ],
    "factor-content-divisor-dropped": [
        ("src/casim.c", "        if (kud) put_content(&o, &content, 2);", "        (void)kud;"),
    ],
    "factor-check-skipped-wrong-factor": [
        ("src/casim.c", "    return same;\n}", "    return same || 1;\n}"),
        ("src/casim.c", "    if (zero) it[ni++] = (fitem){{1, {0, 1}}, zero, true};", "    if (zero) it[ni++] = (fitem){{1, {1, 1}}, zero, true};"),
    ],
    "factor-unproven-reported-ok": [
        ("src/casim.c", "        partial = partial || r == 1;", "        partial = partial && r == 1;"),
    ],
    "factor-stamp-ignored": [
        ("src/casim.c", "    return do_factor(eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);",
         "    return do_factor(eqn, var, angle, out, cap, arena, arena_cap, ((void)model, false));"),
    ],
    # (every root taken as real only widens the search, an equivalent mutant; pairing real roots hides a factor)
    "factor-real-roots-paired": [
        ("src/casim.c", "        if (count == 0) pair[i] = i;", "        if (count == 0) pair[i] = (i ^ 1) < n ? i ^ 1 : i;"),
    ],
    # (an interval 0.5 or wider taken as a rejection survives: since the constant-term window, no search in about
    # 344,000 probes, Eisenstein products, dense and real-rooted inputs with divisor-rich leads, left one unproven by
    # a wide interval. The branch stays, as the proof needs it; the mutant is equivalent on everything reached.)
    "factor-window-too-narrow": [
        ("src/casim.c", "            dmin = (1 - 1e-9) / hi, dmax = lo > 0 ? a0 * (1 + 1e-9) / lo : 1e300;",
         "            dmin = (1 - 1e-9) / hi, dmax = lo > 0 ? a0 * (1 + 1e-9) / lo / 2 : 1e300;"),
    ],
    "factor-finder-not-reapplied": [
        ("src/casim.c", "        repeated_factors(&it[j].p, s, w, dq, it, &ni);\n", ""),
    ],
    "factor-finder-off": [
        ("src/casim.c", "    repeated_factors(&f, s, w, dq, it, &ni);", "    (void)repeated_factors;"),
    ],
    # CAS 008: the unit's list
    "exact-table-sign-flipped": [
        ("src/casim.c", "{0, 0, 0, 0}, {1, 1, 3, 3}, {1, 1, 1, 1}", "{0, 0, 0, 0}, {-1, 1, 3, 3}, {1, 1, 1, 1}"),
    ],
    "exact-deg-read-as-rad": [
        ("src/casim.c", "    if (c->angle != CASIM_RAD) {\n        rat d;\n        if (!is_num(c, a)) return false;",
         "    if (c->angle == CASIM_GRAD) {\n        rat d;\n        if (!is_num(c, a)) return false;"),
    ],
    "exact-odd-twelfth-simplified": [
        ("src/casim.c", "{{0, 1, 1}, {0, 0, 0}, {1, 2, 1}", "{{0, 1, 1}, {1, 4, 1}, {1, 2, 1}"),
    ],
    "exact-imperfect-power-simplified": [
        ("src/casim.c", "        if (!over && v == n) return *r = t, true;", "        if (!over) return *r = t, true;"),
    ],
    "exact-inverse-branch-wrong": [
        ("src/casim.c", "lo = f == F_ACOS ? 0 : -6,", "lo = f == F_ACOS ? -12 : -6,"),
    ],
    "exact-undefined-not-raised": [("src/casim.c", "    if (n < 0) c->st = CASIM_UNDEFINED;\n", "    if (n < 0) return b;\n")],
    # CAS 009: the unit's list
    "defint-endpoint-pole-allowed": [
        ("src/casim.c", "if (ex->p < 0 && abn_cmp(&umin, &tol) <= 0 && abn_cmp(&umax, &ntol) >= 0) return IV_IMPROPER;",
         "if (ex->p < 0 && abn_cmp(&umin, &ntol) < 0 && abn_cmp(&umax, &tol) > 0) return IV_IMPROPER;"),
    ],
    "defint-tan-poles-as-rad": [
        ("src/casim.c", "    if (c->angle == CASIM_RAD) {\n        abn two = abn_from_int(2);\n        per = abn_pi();",
         "    if (1) {\n        abn two = abn_from_int(2);\n        per = abn_pi();"),
    ],
    "defint-tan-poles-sparse": [         # abacus #5577: as-RAD is caught only by over-refusing; this places them too few
        ("src/casim.c", "per = abn_from_int(c->angle == CASIM_DEG ? 180 : 200);", "per = abn_from_int(c->angle == CASIM_DEG ? 360 : 400);"),
    ],
    "defint-lo-minus-hi": [
        ("src/casim.c", "    b = add2(&c, b, neg(&c, a));", "    b = add2(&c, a, neg(&c, b));"),     # CAS 035: the answer, then its gate
    ],
    "defint-fraction-edge-ignored": [
        ("src/casim.c", "    if (ex->q != 1 && abn_cmp(&umin, &z) < 0) return IV_IMPROPER;",
         "    if (ex->q != 1 && abn_cmp(&umin, &z) < 0 && 0) return IV_IMPROPER;"),
    ],
    "defint-abs-fold-sign": [
        ("src/casim.c", "            if (sg) return sg > 0 ? a : neg(c, a);", "            if (sg) return sg < 0 ? a : neg(c, a);"),
    ],
    "defint-check-walks-F": [
        ("src/casim.c", "interval_walk(&c, f, var, &ba, &bb) : interval_walk(&c, f, var, &bb, &ba);",
         "interval_walk(&c, ((void)f, F), var, &ba, &bb) : interval_walk(&c, F, var, &bb, &ba);"),
    ],
    # CAS 010: the unit's list
    "poly-degree-not-minimized": [
        ("src/casim.c", "        if (nh > best) continue;                        /* an unlucky prime: its gcd's degree is too large */",
         "        if (nh > best && 0) continue;                   /* an unlucky prime: its gcd's degree is too large */"),
        ("src/casim.c", "        if (nh < best) best = nh, have = false;         /* a smaller degree: start the reconstruction again */",
         "        if (nh != best) best = nh, have = false;        /* a smaller degree: start the reconstruction again */"),
    ],
    "poly-candidate-test-skipped": [
        ("src/casim.c", "        if (div_poly(f, cand, q) && div_poly(g, cand, q)) return *out = *cand, true;",
         "        if (1) return (void)q, *out = *cand, true;"),
    ],
    # (poly-garner-overflow-unchecked, the unit's list, is equivalent within rule 1's bounds: a coefficient can't
    # overflow while M×p fits, since |acc'| <= M/2 + M×p/2; and M×p only overflows on a third combined 31-bit prime,
    # while the candidate is at most gcd(lc f, lc g)/lc(G) × the factor bound, about 3.2E17, which two lucky primes
    # (M about 4.6E18) always reconstruct; an unlucky prime resets M instead. The checks stay as the defence; reported.)
    "poly-remainder-not-reduced": [
        ("src/casim.c", "    for (int i = nf; i >= ng; i--) {\n        if (!rat_mul(&q[i - ng], &r[i], &inv)) return false;",
         "    for (int i = nf; i >= ng + 1; i--) {\n        if (!rat_mul(&q[i - ng], &r[i], &inv)) return false;"),
        ("src/casim.c", "    if (rdeg(r) >= ng) return false;", "    (void)0;"),
    ],
    "poly-gcd-sign-not-normalized": [
        ("src/casim.c", "        for (int i = 0; i <= best; i++) cand->a[i] /= cand->a[best] < 0 ? -ct : ct;",
         "        for (int i = 0; i <= best; i++) cand->a[i] /= ct;"),
    ],
    "poly-cancel-rows-dropped": [
        ("src/casim.c", "                removed_rows(&c, &w, gd, var, (solve_ws *)(void *)nd(&c, wr), (int32_t *)(void *)nd(&c, dqr), P);",
         "                (void)removed_rows, (void)dqr;"),
    ],
    # CAS 005 rule 2 as amended: the equation as typed
    "solve-denominator-allowed": [
        ("src/casim.c", "        if (z->kind == K_BDIV && raw_has_var(c, z->b, var)) {", "        if (z->kind == K_BDIV && raw_has_var(c, z->b, var) && 0) {"),
    ],
    "solve-function-of-var-numeric": [
        ("src/casim.c", "        if (raw_has_var(c, r, var)) c->st = CASIM_NOT_POLYNOMIAL;",
         "        if ((raw_has_var(c, r, var), 0)) c->st = CASIM_NOT_POLYNOMIAL;"),
    ],
    "no-room-as-too-long": [
        ("src/casim.c", "    if (c->st == CASIM_OK && c->used + need > c->top) c->st = CASIM_NO_ROOM, c->starved = true;   /* the arena */",
         "    if (c->st == CASIM_OK && c->used + need > c->top) c->st = CASIM_TOO_LONG;"),
        ("src/casim.c", "        if (c->st == CASIM_OK) c->st = CASIM_NO_ROOM;          /* the stack's bound (CAS 004: not TOO_LONG) */",
         "        if (c->st == CASIM_OK) c->st = CASIM_TOO_LONG;"),
    ],
    # (zero-half-level, CAS 004's review: 0^(-1/2) printed with its ^. Since CAS 008 rule 5 (uniform), power() refuses a
    # numeric 0 under a negative power before a node exists, and below() refuses only that base, so the clause is
    # unreachable: the mutant is equivalent. The clause stays as a defence; stamp_test's Y^(2^-0.5) chains keep the
    # printer's negative-half-power case.)
    # decision 52: a chain of powers printed bare
    "chain-bare": [
        ("src/casim.c", "    for (int i = 1; i < k; i++) puts_(w, \"(\");", "    (void)0;"),
        ("src/casim.c", "        if (i > 0) puts_(w, \")\");\n", ""),
    ],
    "chain-base-bare": [
        ("src/casim.c", "    print_in(c, w, b, level(c, b) < 5);                     /* a base with a ^ of its own: (X^2)^Y */",
         "    print_in(c, w, b, level(c, b) < 4);"),
    ],
    # 003: subst replacing only the first occurrence
    "subst-first-only": [
        ("src/casim.c", "    if (c->sub_val && nd(c, r)->id == c->sub_var) {",
         "    if (c->sub_val && nd(c, r)->id == c->sub_var && c->sub_count == 0) {"),
    ],
    # 003: RAND+RAND folded to 2×RAND (impurity ignored)
    "rand-folded": [
        ("src/casim.c", "    if (!c->has_impure || r == 0 || r == SPARE) return false;", "    if (1) return false;"),
    ],
    # 002: sorting skipped inside function arguments
    "sort-in-fn-args": [
        ("src/casim.c", "    case K_RFN: return fn(c, x->id, canon(c, x->a));",
         "    case K_RFN: { ref a_; nosort++; a_ = canon(c, x->a); nosort--; return fn(c, x->id, a_); }"),
        ("src/casim.c", "static void sort(ctx *c, ref *k, int n, int (*by)(ctx *, ref, ref))\n{\n",
         "static int nosort;\nstatic void sort(ctx *c, ref *k, int n, int (*by)(ctx *, ref, ref))\n{\n"
         "    if (nosort) return;\n"),
    ],
    # 002: a like-term collection that drops a coefficient
    "coefficient-dropped": [
        ("src/casim.c", "    if (x->kind == K_MUL && has_coef(c, list(c, x->a), x->n)) k = *val(c, list(c, x->a)[0]);\n    return k;",
         "    (void)x;\n    return k;"),
    ],
    # 002: constant folding through a double
    "fold-through-double": [
        ("src/casim.c", "#include \"abn.h\"\n", "#include <stdio.h>\n#include \"abn.h\"\n"),
        ("src/casim.c",
         "static bool rat_add(rat *r, const rat *x, const rat *y)\n{\n",
         "static bool rat_from_abn(rat *r, const abn *x);\n"
         "static bool rat_add(rat *r, const rat *x, const rat *y)\n{\n"
         "    {\n"
         "    char to_[64];\n"
         "    abn v_;\n"
         "    snprintf(to_, 64, \"%.17g\", (double)x->p / (double)x->q + (double)y->p / (double)y->q);\n"
         "    if (abn_from_text(&v_, to_) == ABN_OK && rat_from_abn(r, &v_)) return true;\n"
         "    }\n"),
    ],
    # 002: an idempotence break: sorting before collecting, without a second pass
    "no-second-pass": [
        ("src/casim.c", "        m = k;\n        if (!again) break;", "        m = k;\n        (void)again;\n        break;"),
    ],
    # 001: the angle factor dropped
    "angle-factor": [
        ("src/casim.c", "    if (c->angle == CASIM_RAD) return small(c, C_1);\n    d = small",
         "    return small(c, C_1);\n    d = small"),
    ],
    # 001: the chain rule's u' dropped
    "chain-rule": [
        ("src/casim.c", "        return deriv_fn(c, r, du);", "        return deriv_fn(c, r, small(c, C_1));"),
    ],
    # 001: the quotient rule's sign flipped (a quotient is u×v^-1: the power rule's e carries its sign)
    "quotient-sign": [
        ("src/casim.c", "if (ce) return mul3(c, e, power(", "if (ce) return mul3(c, neg(c, e), power("),
    ],
    # 001: 0×u folded to u
    "zero-times": [
        ("src/casim.c", "            if (is_k(c, t[i], 0, 1))                                  /* 0×u is 0: but a draw stays */",
         "            if (is_k(c, t[i], 0, 1) && (t[i] = small(c, C_1), false))"),
    ],
    # 002b: the depth guard off (no limit: deep input then crashes the S3, and returns OK on the host)
    "depth-guard-off": [
        ("src/casim.c", "    if (c->depth >= CASIM_DEPTH_MAX) {", "    if (0) {"),
    ],
    # ours: u-u kept (a zero coefficient left in the sum)
    "u-minus-u-kept": [
        ("src/casim.c", "        if (rat_is(&s2, 0, 1)) continue;", "        if (0) continue;"),
    ],
    # ours: a power's base printed bare when it is a product ((2×X)^1.5 as 2×X^1.5)
    "printer-pow-base": [
        ("src/casim.c", "        print_in(c, w, b, level(c, b) < 5);                 /* (X^Y)^0.3 (decision 52) */\n        puts_(w, \"^\");",
         "        print_in(c, w, b, level(c, b) < 2);\n        puts_(w, \"^\");"),
    ],
    # cas-pi-form: π's scope. Bare π not a fraction (0.25×π again); π under a ÷ or a root a fraction (1÷2÷π)
    "pi-frac-bare-pi": [
        ("src/casim.c", "        if (x->kind == K_PI) return true;", "        if (x->kind == K_PI) return false;"),
    ],
    "pi-frac-under-divide": [
        ("src/casim.c", "&& is_num(c, x->b) && val(c, x->b)->q == 1 &&\n            val(c, x->b)->p > 0)", ")"),
    ],
    # cas-pi-form: the logs. Combining off; the gcd not put back outside (2×LN(2)+2×LN(3) as LN(6)); the gcd taken
    # from the first coefficient (3×LN(2)-LN(4) left apart); groups across denominators (LN(8)+LN(4)÷3 as
    # LN(2048)÷3); LN(1÷m) losing its sign; LOG(10^-j) as j
    "logs-not-combined": [
        ("src/casim.c", "    if (combine_logs(c, t, &k)) {", "    if (0 && combine_logs(c, t, &k)) {"),
    ],
    "log-gcd-not-outside": [
        ("src/casim.c", "            } else if (!rat_is(&g, 1, 1))\n                r = mul2(c, numm(c, &g, gm), r);", "            }"),
    ],
    "log-gcd-first": [
        ("src/casim.c", "                    if (!rat_gcd(&g, &g, &kj)) return false;",
         "                    if (g.p == 0 && !rat_gcd(&g, &g, &kj)) return false;"),
    ],
    "log-groups-mixed": [
        ("src/casim.c", "    return log_term(c, t, k, a) == f && k->q == den;", "    return log_term(c, t, k, a) == f && den;"),
    ],
    "log-sign-lost": [
        ("src/casim.c", "    return neg_ ? mul_node(c, small(c, C_M1), &r, 1) : r;", "    return neg_ ? r : r;"),
    ],
    # cas-pi-form: a log of a letter taken into a group (its argument read as a number): letters must never combine
    "log-letters-combined": [
        ("src/casim.c", "!is_num(c, x->a) || val(c, x->a)->p <= 0) return -1;",
         "(is_num(c, x->a) && val(c, x->a)->p <= 0)) return -1;"),
    ],
    # show steps (work/steps-derive.md): deriv given a frame of its own; the walk counting a node's level twice (deep
    # derivatives page NO_ROOM); a product template losing its d/dX, or its denominators' ÷; the general power's
    # divisor printed as its base; two rules swapped; one-line order not ending on the answer; a step's result looked up
    # wrongly; steps recorded with steps off (plain derive's arena grows)
    "steps-deriv-noinline": [
        ("src/casim.c", "static inline __attribute__((always_inline)) ref deriv(ctx *c, ref r)\n{",
         "static __attribute__((noinline)) ref deriv(ctx *c, ref r)\n{"),
        ("src/casim.c", "static inline __attribute__((always_inline)) ref deriv(ctx *c, ref r);",
         "static __attribute__((noinline)) ref deriv(ctx *c, ref r);"),
    ],
    "steps-depth-twice": [
        ("src/casim.c", "    if (!dep(c, r)) return CASIM_RULE_CONSTANT;",
         "    if (!dep(c, r) || !contains(c, r, c->var)) return CASIM_RULE_CONSTANT;"),
    ],
    "steps-product-no-dvar": [
        ("src/casim.c", "            if (i == j) put_dvar(c, w, list(c, x->a)[i]);", "            if (i == j) put_factor(c, w, list(c, x->a)[i], 2);"),
    ],
    "steps-product-denominators": [
        ("src/casim.c", "            if (i != j && below(c, list(c, x->a)[i])) continue;", "            if (0) continue;"),
    ],
    "steps-general-power-divisor": [
        ("src/casim.c", "        put_whole(c, w, x->a, 5);", "        put_factor(c, w, x->a, 3);"),
    ],
    "steps-rules-swapped": [
        ("src/casim.c", "        return n == 1 ? CASIM_RULE_CONSTANT_MULTIPLE : CASIM_RULE_PRODUCT;",
         "        return n == 1 ? CASIM_RULE_PRODUCT : CASIM_RULE_CONSTANT_MULTIPLE;"),
    ],
    "steps-one-line-first": [
        ("src/casim.c", "    if (tmpl && !one) emit(W, r, rule, depth, CASIM_STEP_TEMPLATE);",
         "    if (tmpl && !one) emit(W, r, rule, depth, CASIM_STEP_TEMPLATE);\n    if (one) emit(W, r, rule, depth, CASIM_STEP_RESULT);"),
        ("src/casim.c", "    emit(W, r, rule, depth, CASIM_STEP_RESULT);         /* both ways the walk ends on the answer (abacus #6252) */",
         "    if (!one) emit(W, r, rule, depth, CASIM_STEP_RESULT);"),
    ],
    "steps-after-lookup": [
        ("src/casim.c", "        if (step_at(c, s)->before == r) return step_at(c, s)->after;",
         "        if (step_at(c, s)->before != r) return step_at(c, s)->after;"),
    ],
    "steps-recorded-off": [
        ("src/casim.c", "    if (c->steps) note(c, r, v);", "    note(c, r, v);"),
    ],
    # show steps 2 (integrate, work/steps-integrate.md): a factor's result run again with the sign flipped (a recompute
    # that differs from integrate's own answer); the substitution's ÷a taking b; a SUM template's signs flipped; a
    # divisor's 1÷ lost in CONSTANT MULTIPLE's template; no CHECK lines; the typed printer losing parentheses; the
    # cached constants kept past the arena's reset; the root's result line missing
    "isteps-recompute-sign": [
        ("src/casim.c", "    return integ_factor(c, t->before, t->flags & 2 ? -1 : 1, c->var);",
         "    return integ_factor(c, t->before, t->flags & 2 ? 1 : -1, c->var);"),
    ],
    "isteps-subst-a": [
        ("src/casim.c", "        put_whole(c, w, num(c, &lin[1]), 5);", "        put_whole(c, w, num(c, &lin[0]), 5);"),
    ],
    "isteps-sum-signs": [
        ("src/casim.c", "        puts_(w, (nd(c, z)->kind == K_BSUB ? -sign : sign) < 0 ? \"-\" : \"+\");",
         "        puts_(w, (nd(c, z)->kind == K_BSUB ? sign : -sign) < 0 ? \"-\" : \"+\");"),
    ],
    "isteps-cm-divisor": [
        ("src/casim.c", "    put_raw_integral(c, w, g, s < 0);", "    put_raw_integral(c, w, g, s < 0 && 0);"),
    ],
    "isteps-no-check": [
        ("src/casim.c", "    if (rec && checked) irecord(c, depth, CASIM_RULE_CHECK, CASIM_STEP_RESULT, t, 1, VIA_TERM);",
         "    if (0 && rec && checked) irecord(c, depth, CASIM_RULE_CHECK, CASIM_STEP_RESULT, t, 1, VIA_TERM);"),
    ],
    "isteps-raw-parens": [
        ("src/casim.c", "    bool paren = raw_level(c, r) < min || (nd(c, r)->kind == K_NEG && !lead);",
         "    bool paren = raw_level(c, r) < min - 1 || (nd(c, r)->kind == K_NEG && !lead);"),
    ],
    "isteps-stale-constants": [
        ("src/casim.c", "        if (c->small[j] >= parsed / 8u) c->small[j] = 0;", "        if (0) c->small[j] = 0;"),
    ],
    "isteps-no-root-result": [
        ("src/casim.c", "    if (rec && own) irecord(c, depth, rule, CASIM_STEP_RESULT, r0, 1, VIA_SUM);",
         "    if (rec && own && depth) irecord(c, depth, rule, CASIM_STEP_RESULT, r0, 1, VIA_SUM);"),
    ],
    # abacus #6252: a monomial's result through integ_factor (which refuses rule 6a's SQRT(X)^3, INV(X^2)) instead of
    # the polynomial path integrate took: the walk refuses where integrate answers; the corpus check must see it
    "isteps-mono-via-factor": [
        ("src/casim.c", "                if (rec) irecord(c, depth + 1, r1, CASIM_STEP_RESULT, g, s, VIA_MONO);",
         "                if (rec) irecord(c, depth + 1, r1, CASIM_STEP_RESULT, g, s, VIA_FACTOR);"),
    ],
    # show steps, 3: solve (work/steps-solve.md; abacus #6288 asked for the sort, a skipped skip, a missed factor step
    # and a dropped multiplicity)
    "ssteps-linear-order": [
        ("src/casim.c", "    if (x->deg == 1) return x->b * y->a < y->b * x->a;", "    if (x->deg == 1) return x->b * y->a > y->b * x->a;"),
    ],
    "ssteps-quadratic-order": [
        ("src/casim.c", "    return x->a != y->a ? x->a < y->a : x->b != y->b ? x->b < y->b : x->c < y->c;",
         "    return x->a != y->a ? x->a < y->a : x->b != y->b ? x->b > y->b : x->c < y->c;"),
    ],
    "ssteps-whole-not-skipped": [
        ("src/casim.c", "            if (whole) continue;", "            if (whole && 0) continue;"),
    ],
    "ssteps-missed-factor": [
        ("src/casim.c", "            if (ss_hit(S, w, 0, CASIM_STEP_RESULT, rule)) ss_product(w, var, zero, W->fs, i + 1, &W->cur, i == nf - 1);",
         "            if (i != 1 && ss_hit(S, w, 0, CASIM_STEP_RESULT, rule)) ss_product(w, var, zero, W->fs, i + 1, &W->cur, i == nf - 1);"),
    ],
    "ssteps-product-mult": [
        ("src/casim.c", "        ss_ipoly(w, &p, var, true);\n        if (fs[i].mult > 1) puts_(w, \"^\"), put_int(w, fs[i].mult);",
         "        ss_ipoly(w, &p, var, true);\n        if (fs[i].mult > 2) puts_(w, \"^\"), put_int(w, fs[i].mult - 1);"),
    ],
    "ssteps-root-mult": [
        ("src/casim.c", "                rational_root(W->r, &nr, x->b, x->a, x->mult);",
         "                rational_root(W->r, &nr, x->b, x->a, x->mult > 1 ? x->mult - 1 : 1);"),
    ],
    "ssteps-discriminant": [
        ("src/casim.c", "            ss_val(w, x->b), puts_(w, \"^2-4\")", "            ss_val(w, x->b), puts_(w, \"^2+4\")"),
    ],
    "ssteps-formula-repeats": [
        ("src/casim.c", "    if (!(k == 1 && r > 1 && x->mult == 1) && ss_hit(S, w, 1, CASIM_STEP_TEMPLATE, CASIM_RULE_QUADRATIC_FORMULA)) {",
         "    if (ss_hit(S, w, 1, CASIM_STEP_TEMPLATE, CASIM_RULE_QUADRATIC_FORMULA)) {"),
    ],
    "ssteps-move-as-typed": [
        ("src/casim.c", "        if (!t.full && strcmp(W->t, typed) != 0 &&", "        if (!t.full &&"),
    ],
    "ssteps-multiplier": [
        ("src/casim.c", "            if (m.q == 1) puts_(w, TIMES), ss_val(w, m.p);", "            if (m.q == 1) puts_(w, TIMES), ss_val(w, m.p + 1);"),
    ],
    "ssteps-division-of-what-is-left": [
        ("src/casim.c", "                ss_ipoly(w, &W->before, var, true), puts_(w, DIVIDE), ss_ipoly(w, &p, var, true);",
         "                ss_ipoly(w, &W->g, var, true), puts_(w, DIVIDE), ss_ipoly(w, &p, var, true);"),
    ],
    "ssteps-zero-mult": [
        ("src/casim.c", "            puts_(w, \"=0 (MULT \"), put_int(w, zero), puts_(w, \")\");", "            puts_(w, \"=0\");"),
    ],
    # abacus #6311: X alone has no root line; a power left prints as one
    "ssteps-root0-alone": [
        ("src/casim.c", "        if (zero > 1 && ss_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_LINEAR)) {",
         "        if (zero && ss_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_LINEAR)) {"),
    ],
    "ssteps-power-k": [
        ("src/casim.c", "    if (rest->n >= 2 && ss_power(rest, &r, &k)) ss_ipoly(w, &r, var, true), puts_(w, \"^\"), put_int(w, k);",
         "    if (rest->n >= 2 && ss_power(rest, &r, &k)) ss_ipoly(w, &r, var, true), puts_(w, \"^\"), put_int(w, k + 1);"),
    ],
    "ssteps-left-expanded": [
        ("src/casim.c", "            ss_left(w, &W->cur, var, false), puts_(w, \"=0: DEGREE \"), put_int(w, W->cur.n), puts_(w, \" LEFT\");",
         "            ss_ipoly(w, &W->cur, var, false), puts_(w, \"=0: DEGREE \"), put_int(w, W->cur.n), puts_(w, \" LEFT\");"),
    ],
    "ssteps-line-in-slot": [
        ("src/casim.c", "static bool ss_hit(sstep_t *S, out_t *w, int depth, int line, int rule)\n{\n    if (line == CASIM_STEP_TEMPLATE && S->one) return false;\n    if (S->at++ != S->k) return false;\n    S->info->depth = depth, S->info->line = line, S->info->rule = rule;\n    if (rule != CASIM_RULE_ANSWER) {\n        w->cap = S->cap, w->n = 0, w->full = false;",
         "static bool ss_hit(sstep_t *S, out_t *w, int depth, int line, int rule)\n{\n    if (line == CASIM_STEP_TEMPLATE && S->one) return false;\n    if (S->at++ != S->k) return false;\n    S->info->depth = depth, S->info->line = line, S->info->rule = rule;\n    if (rule != CASIM_RULE_ANSWER) {\n        w->cap = S->cap < SLOT ? S->cap : SLOT, w->n = 0, w->full = false;"),
    ],
    "ssteps-answer-page": [
        ("src/casim.c", "            puts_(&w, ans);", "            puts_(&w, ans + 1);"),
    ],
    "ssteps-one-line-template": [
        ("src/casim.c", "static bool ss_hit(sstep_t *S, out_t *w, int depth, int line, int rule)\n{\n    if (line == CASIM_STEP_TEMPLATE && S->one) return false;\n    if (S->at++ != S->k) return false;",
         "static bool ss_hit(sstep_t *S, out_t *w, int depth, int line, int rule)\n{\n    if (line == CASIM_STEP_TEMPLATE && S->one && rule != CASIM_RULE_INTEGER_COEFFICIENTS) return false;\n    if (S->at++ != S->k) return false;"),
    ],
    "log10-exact-sign": [
        ("src/casim.c", "        rat_int(&m, (int)(q->q == 1 ? j : -j));", "        rat_int(&m, (int)j);"),
    ],
    # 012 (abacus's list, "a numerator not reduced below deg f"): the digits in base f always have degree below f's, so
    # the nearest fault the code can make is the product A = r s left unreduced mod P; rule 7's check must refuse it
    "pf-num-not-reduced": [
        ("src/casim.c", "        if (lead.p != 0) {\n            if (!pf_rmul(&lead, &lead, &inv)) return false;",
         "        if (0) {\n            if (!pf_rmul(&lead, &lead, &inv)) return false;"),
    ],
    # 012: the base-f digits stored in reverse, the numerator over f^k as the one over f
    "pf-digits-reversed": [
        ("src/casim.c", "W->pool[used + (j - 1) * df + x] = W->t[1][x];", "W->pool[used + (F->k - j) * df + x] = W->t[1][x];"),
    ],
    # 012: a term's sign lost
    "pf-sign-flipped": [         # anchored at pf_term's own header: the steps' twin, irs_pterm, has the same body
        ("src/casim.c", 'static bool pf_term(out_t *w, const rat *num, const rat *f, int j, int var, bool first, rat *ip)\n{\n    int64_t l = 1, g = 0;\n    int dn = rdeg(num), terms = 0;\n    rat k;\n    for (int i = 0; i <= dn; i++)\n        if (num[i].p != 0 && !mul64(&l, l, num[i].q / gcd64(l, num[i].q))) return false;\n    pzero(ip);\n    for (int i = 0; i <= dn; i++) {\n        if (num[i].p != 0 && !mul64(&ip[i].p, num[i].p, l / num[i].q)) return false;\n        g = gcd64(g, ip[i].p);\n    }\n    if (ip[dn].p < 0) g = -g;\n    for (int i = 0; i <= dn; i++) ip[i].p /= g, terms += ip[i].p != 0;\n    if (!pf_rmake(&k, g, l)) return false;                       /* num = k N */\n    if (k.p < 0) pf_puts(w, "-"), k.p = -k.p;\n    else if (!first) pf_puts(w, "+");',
         'static bool pf_term(out_t *w, const rat *num, const rat *f, int j, int var, bool first, rat *ip)\n{\n    int64_t l = 1, g = 0;\n    int dn = rdeg(num), terms = 0;\n    rat k;\n    for (int i = 0; i <= dn; i++)\n        if (num[i].p != 0 && !mul64(&l, l, num[i].q / gcd64(l, num[i].q))) return false;\n    pzero(ip);\n    for (int i = 0; i <= dn; i++) {\n        if (num[i].p != 0 && !mul64(&ip[i].p, num[i].p, l / num[i].q)) return false;\n        g = gcd64(g, ip[i].p);\n    }\n    if (ip[dn].p < 0) g = -g;\n    for (int i = 0; i <= dn; i++) ip[i].p /= g, terms += ip[i].p != 0;\n    if (!pf_rmake(&k, g, l)) return false;                       /* num = k N */\n    if (k.p < 0) k.p = -k.p;\n    if (!first) pf_puts(w, "+");'),
    ],
    # 012: the polynomial part of an improper fraction dropped
    "pf-poly-part-dropped": [
        ("src/casim.c", "    if (rdeg(W->poly) >= 0) pf_rpoly(&w, W->poly, var), first = false;",
         "    if (0) pf_rpoly(&w, W->poly, var), first = false;"),
    ],
    # 012: CANCEL's rows dropped
    "pf-rows-dropped": [
        ("src/casim.c", "            if (F->gone == 0) continue;\n            if (F->deg == 1) {",
         "            continue;\n            if (F->deg == 1) {"),
    ],
    # 012: rule 7's identity check skipped (only tests/pfcheck_check's spoiled numerators reach it)
    "pf-check-skipped": [
        ("src/casim.c", "            if (pf_rcmp(&W->t[4][x], &W->t[5][x]) != 0) return CASIM_NO_ROOM;     /* never printed unchecked */",
         "            if (0) return CASIM_NO_ROOM;     /* never printed unchecked */"),
    ],
    # 012: rule 5's sort skipped: the factors in factor's own order
    "pf-sort-skipped": [
        ("src/casim.c", "        for (int i = 1; i < W->nf; i++)\n            for (int j = i; j > 0 && pf_cmp(",
         "        for (int i = W->nf; i < W->nf; i++)\n            for (int j = i; j > 0 && pf_cmp("),
    ],
    # 012's sibling (abacus #6437): CANCEL's 0÷den back to NO_ROOM
    "cancel-zero-numerator": [
        ("src/casim.c", "            if (fi->n < 0) {\n                /* 0÷den", "            if (0) {\n                /* 0÷den"),
    ],
    # partfrac steps: CLEARED's cofactor with F to its full power
    "psteps-cofactor-power": [
        ("src/casim.c", "        int p = x == i ? W->fac[x].k - j : W->fac[x].k;", "        int p = x == i ? W->fac[x].k - 0 * j : W->fac[x].k;"),
    ],
    # partfrac steps: the cover-up values not moved across in an equation
    "psteps-known-not-moved": [
        ("src/casim.c", "                        if (P->known[u]) pf_fma(&left, &cm[u], &P->val[u], true);",
         "                        if (0) pf_fma(&left, &cm[u], &P->val[u], true);"),
    ],
    # partfrac steps: a cover-up result with the first unknown's value
    "psteps-cover-up-value": [
        ("src/casim.c", "CASIM_RULE_COVER_UP)) ps_letter(w, P->letter[u]), pf_puts(w, \"=\"), ps_rat(w, &P->val[u]);",
         "CASIM_RULE_COVER_UP)) ps_letter(w, P->letter[u]), pf_puts(w, \"=\"), ps_rat(w, &P->val[0]);"),
    ],
    # partfrac steps: the highest power's equation left out
    "psteps-top-equation": [
        ("src/casim.c", "            for (int m = rdeg(W->d) - 1; m >= 0; m--) {\n                if (ps_hit(",
         "            for (int m = rdeg(W->d) - 2; m >= 0; m--) {\n                if (ps_hit("),
    ],
    # partfrac steps: PARTIAL lost on the pages
    "psteps-partial-ok": [
        ("src/casim.c", "    return st;                                           /* PARTIAL on every page",
         "    return CASIM_OK;                                     /* PARTIAL on every page"),
    ],
    # partfrac steps: the answer page not partfrac's text
    "psteps-answer-page": [
        ("src/casim.c", "            pf_puts(&w, ans);", "            pf_puts(&w, ans + 1);"),
    ],
    # partfrac steps: one-line pages with the templates
    "psteps-one-line": [
        ("src/casim.c", "static __attribute__((noinline)) bool ps_hit(pstep_t *S, out_t *w, int depth, int line, int rule)\n{\n    if (line == CASIM_STEP_TEMPLATE && S->one) return false;",
         "static __attribute__((noinline)) bool ps_hit(pstep_t *S, out_t *w, int depth, int line, int rule)\n{\n    if (0) return false;"),
    ],
    # 013 (abacus's list): a term's check skipped at both call sites (tests/ircheck_check's spoiled terms reach it; the
    # macro's default is not the place: ircheck_check defines its own)
    "irat-check-skipped": [
        ("src/casim.c", "if (c.st != CASIM_OK || !CASIM_IR_CLOSES(&c, F, f)) return c.st == CASIM_OK",
         "if (c.st != CASIM_OK || ((void)f, 0)) return c.st == CASIM_OK"),
        ("src/casim.c", "                    if (c.st != CASIM_OK || !CASIM_IR_CLOSES(&c, F, f))\n",
         "                    if (c.st != CASIM_OK || ((void)f, 0))\n"),
    ],
    # 013: ABS dropped on a linear factor's LN (the check closes without it: the text moves)
    "irat-abs-dropped": [
        ("src/casim.c", "        if (j == 1) return mul2(c, ir_rat(c, nm[0].p, q), fn(c, F_LN, fn(c, F_ABS, ft)));",
         "        if (j == 1) return mul2(c, ir_rat(c, nm[0].p, q), fn(c, F_LN, ft));"),
    ],
    # 013: ATAN's angle factor dropped
    "irat-angle-dropped": [
        ("src/casim.c", "mul2(c, fn(c, F_ATAN, mul2(c, u, power(c, root, small(c, C_M1)))), angle_factor(c, false)));",
         "mul2(c, fn(c, F_ATAN, mul2(c, u, power(c, root, small(c, C_M1)))), small(c, C_1)));"),
    ],
    # 013: ATAN's argument off by its 2a
    "irat-atan-2a": [
        ("src/casim.c", "        u = add2(c, mul2(c, ir_rat(c, 2 * a, 1), x), ir_rat(c, b, 1));    /* 2aX + b */",
         "        u = add2(c, mul2(c, ir_rat(c, a, 1), x), ir_rat(c, b, 1));    /* 2aX + b */"),
    ],
    # 013: a refused form let through (D > 0 and quadratic powers into the D < 0 formula; ircheck_check without the
    # check sees it)
    "irat-refused-let-through": [
        ("src/casim.c", "    if (F->deg == 2 && j == 1 && D < 0) {", "    if (F->deg == 2) {"),
    ],
    # 013: the hook moved inside do_integrate (the frame table catches it)
    "irat-hook-in-do-integrate": [
        ("src/casim.c", "    if (st == CASIM_NOT_INTEGRABLE) st = do_irational(eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);\n",
         ""),
        ("src/casim.c", "    if (c.st == CASIM_OK) F = integ(&c, n, var);         /* each term checked as it goes (integ_checked) */\n    return finish(&c, F, out, cap < SLOT ? cap : SLOT);",
         "    if (c.st == CASIM_OK) F = integ(&c, n, var);         /* each term checked as it goes (integ_checked) */\n    if (c.st == CASIM_NOT_INTEGRABLE) return do_irational(eqn, var, angle, out, cap, arena, arena_cap, rtl);\n    return finish(&c, F, out, cap < SLOT ? cap : SLOT);"),
    ],    # 013 steps (§S4): a quadratic part's proof skipped, the ATAN part's (ircheck_check's spoiled parts reach it)
    "irs-check-skipped": [
        ("src/casim.c", '        if (!CASIM_IRS_CLOSES(c, Fp, fp)) return c->st == CASIM_OK || c->st == CASIM_NOT_INTEGRABLE ? CASIM_NO_ROOM : c->st;\n        if (irs_hit(S, dn, CASIM_STEP_TEMPLATE, CASIM_RULE_LOG_DERIVATIVE))',
         '        if (!((void)fp, 1)) return c->st == CASIM_OK || c->st == CASIM_NOT_INTEGRABLE ? CASIM_NO_ROOM : c->st;\n        if (irs_hit(S, dn, CASIM_STEP_TEMPLATE, CASIM_RULE_LOG_DERIVATIVE))'),
    ],
    # the LN part's proof skipped
    "irs-check-skipped-ln": [
        ("src/casim.c", '        if (!CASIM_IRS_CLOSES(c, Fp, fp)) return c->st == CASIM_OK || c->st == CASIM_NOT_INTEGRABLE ? CASIM_NO_ROOM : c->st;\n        if (square && irs_hit',
         '        if (!((void)fp, 1)) return c->st == CASIM_OK || c->st == CASIM_NOT_INTEGRABLE ? CASIM_NO_ROOM : c->st;\n        if (square && irs_hit'),
    ],
    # SPLIT's k2 off (k2 = 2C): the template's value moves
    "irs-k2-off": [("src/casim.c", '!pf_radd(&k2, &nm[0], &t)', '!pf_radd(&k2, &nm[0], &nm[0])')],
    # the angle factor dropped from the ARCTANGENT part in DEG and GRAD (built in RAD; its proof still closes)
    "irs-deg-dropped": [("src/casim.c", '        Fp = ir_term(c, F, 1, z, T + 2 * PF_N, var);\n', '        c->angle = CASIM_RAD, Fp = ir_term(c, F, 1, z, T + 2 * PF_N, var);\n')],
    # ABS added to LOG DERIVATIVE's LN (it still closes: the judge's rule-4 check sees it)
    "irs-abs-added": [("src/casim.c", '        Fp = fn(c, F_LN, poly_tree(c, f, var));\n', '        Fp = fn(c, F_LN, fn(c, F_ABS, poly_tree(c, f, var)));\n')],
    # S2.3's skip widened to every monic quadratic (b != 0 too)
    "irs-square-skip-widened": [("src/casim.c", 'square = !(b == 0 && a == 1);', "square = !(a == 1);")],
    # the chained-power check taken away while a chain prints: the values still see it
    "irs-chain-unchecked": [
        ("src/casim.c", '            pf_puts(S->w, "^2+"), ps_rat(S->w, &kk);', '            pf_puts(S->w, "^1^2+"), ps_rat(S->w, &kk);'),
        ("scripts/istep-values.py", 'CHAIN = re.compile(r"\\^(\\d+(\\.\\d+)?|\\([^()]*\\))\\^")', 'CHAIN = re.compile(r"(?!x)x")'),
    ],
    # 014 (work/014-taylor.md's mutants): k! as (k-1)!
    "taylor-factorial-short": [("src/casim.c", '        if (k > 0 && !rat_mul(&kf, &kf, &(rat){k, 1})) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);',
                                '        if (k > 0 && !rat_mul(&kf, &kf, &(rat){k > 1 ? k - 1 : 1, 1})) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);')],
    # the sign of a in (X-a) flipped: the values are a's, the powers (X+a)'s
    "taylor-point-sign": [("src/casim.c", '    xa = at0 ? leaf(&c, K_VAR, var) : canon(&c, add2(&c, leaf(&c, K_VAR, var), neg(&c, a)));', '    xa = at0 ? leaf(&c, K_VAR, var) : canon(&c, add2(&c, leaf(&c, K_VAR, var), a));')],
    # the angle factor dropped in DEG and GRAD: the derivatives taken in RAD
    "taylor-angle-dropped": [("src/casim.c", '    start(&c, eqn, angle, arena, arena_cap);\n    c.rtl = rtl;\n    c.var = var;                        /* the names derive refuses are refused here too', '    start(&c, eqn, CASIM_RAD, arena, arena_cap);\n    c.rtl = rtl;\n    c.var = var;                        /* the names derive refuses are refused here too')],
    # a zero term printed
    "taylor-zero-printed": [("src/casim.c", '    if (is_k(c, ck, 0, 1)) return;\n    if (k == 0) t = ck;', '    if (k == 0) t = ck;')],
    # one order short (the loop stops at n-1)
    "taylor-one-short": [("src/casim.c", '    for (int k = 0; k <= n && c.st == CASIM_OK; k++) {\n        ref v;\n        rat inv;', '    for (int k = 0; k < n && c.st == CASIM_OK; k++) {\n        ref v;\n        rat inv;')],
    # the point rounded to a 16-digit decimal before the values are taken
    "taylor-point-rounded": [("src/casim.c", '        a = c.st == CASIM_OK ? read_bound(&c, point, chars + 1, &av) : SPARE;    /* rule 3 */', "        a = c.st == CASIM_OK ? read_bound(&c, point, chars + 1, &av) : SPARE;    /* rule 3 */\n        if (c.st == CASIM_OK) {\n            char b[40];\n            rat q;\n            abn r;\n            abn_to_text(&av, b, sizeof b);\n            b[18] = '\\0';\n            if (abn_from_text(&r, b) == ABN_OK && rat_from_abn(&q, &r)) a = num(&c, &q);\n        }")],
    # rule 5 at TAN's poles: COS not taken of TAN's argument, so TAN(π÷2) is printed as a value
    "taylor-tan-pole-skipped": [("src/casim.c", "        if (tan) u = canon(c, fn(c, F_COS, u));                     /* a pole: COS is 0 there */\n", "")],
    # rule 7: no value check at a (LN(0), ABS's corner and a 0 divided printed as values)
    "taylor-hole-skipped": [("src/casim.c", "    if (c->st == CASIM_OK && taylor_hole(c, f, var, a)) c->st = CASIM_UNDEFINED;", "    if (c->st == CASIM_OK && taylor_hole(c, f, var, a) && c->var < 0) c->st = CASIM_UNDEFINED;")],
    # rule 7, the typed f: its parts not valued before canon cancels them (X÷X at 0 printed as 1)
    "taylor-typed-check-skipped": [("src/casim.c", "        taylor_check(&c, raw, var, a);\n", "")],
    # the round trip: an opaque SGN not read back as derive's, so ABS's derivatives keep an opaque SGN(X)
    "taylor-sgn-opaque": [("src/casim.c", "    if (c->own_text && !b && strcmp(NAMES[nd(c, r)->id].name, \"SGN\") == 0)\n        return fn(c, F_SGN, a);", "    if (c->own_text && !b && strcmp(NAMES[nd(c, r)->id].name, \"SGX\") == 0)\n        return fn(c, F_SGN, a);")],
    # the ^2 taken from the term's first bracket, not (X-a)'s: SIN(1)^3's coefficient loses its own power
    "taylor-strip-first-bracket": [("src/casim.c", "            if (p[0] == '(' && p[1] == 'A' + c->var && (p[2] == '-' || p[2] == '+')) {", "            if (p[0] == '(') {")],
    # the names derive refuses taken as opaque (X! printed as its own Taylor polynomial)
    "taylor-names-opaque": [("src/casim.c", "    c.var = var;                        /* the names derive refuses are refused here too (not opaque): it derives */", "    c.var = var, c.opaque = true;")],
    # CAS 015, the unit's six. L'Hôpital applied to a quotient that isn't indeterminate (finite ÷ finite nonzero)
    "limit-lhopital-not-indeterminate": [("src/casim.c", "                    return lm(L_FIN, canon(c, mul2(c, ln.v, power(c, ld.v, small(c, C_M1)))));\n", "")],
    # the one-sided sign rule flipped: an odd derivative's sign taken as it is from below
    "limit-side-sign-flipped": [("src/casim.c", "        return L->side > 0 || m % 2 == 0 ? s : -s;", "        return L->side > 0 || m % 2 == 0 ? -s : s;")],
    # ATAN's ends without the angle factor: π÷2 in DEG
    "limit-atan-angle-dropped": [("src/casim.c", "lu.k == L_PINF ? C_HALF : C_MHALF), leaf(c, K_PI, 0)),\n                                         angle_factor(c, true))));", "lu.k == L_PINF ? C_HALF : C_MHALF), leaf(c, K_PI, 0)),\n                                         small(c, C_1))));")],
    # b^e with var in e not rewritten as EXP(e×LN(b)): 1^∞ undecided
    "limit-exp-ln-dropped": [("src/casim.c", "    if (!is_k(c, b, 0, 1)) return lm_walk(c, canon(c, fn(c, F_EXP, mul2(c, e, fn(c, F_LN, b)))), L);", "    if (!is_k(c, b, 0, 1)) return lm(L_UND, 0);")],
    # the step cap one short
    "limit-step-cap-short": [("src/casim.c", "        if (++L->steps > LIM_STEPS || c->st != CASIM_OK) return lm(L_UND, 0);", "        if (++L->steps >= LIM_STEPS || c->st != CASIM_OK) return lm(L_UND, 0);")],
    # UNDECIDED reported as UNDEFINED ("no limit")
    "limit-undecided-as-undefined": [("src/casim.c", "    return r.k == L_UND ? CASIM_UNDECIDED : CASIM_UNDEFINED;", "    return CASIM_UNDEFINED;")],
    # a review's four: the conjugate's result without the sum's finite terms
    "limit-conjugate-drops-finite": [("src/casim.c", "            if (r.k == L_FIN) r.v = canon(c, add2(c, r.v, fin));      /* the sum's finite terms beside p + m */\n", "            (void)fin;\n")],
    # SGN valued at its argument's limit (SGN(0) is 0) instead of its argument's sign near the point
    "limit-sgn-by-value": [("src/casim.c", "        if (sg == 0) sg = lm_sign_near(c, u, L);\n", "")],
    # an exponent whose sign isn't known taken as positive (X^K at ∞ is ∞)
    "limit-unknown-exponent-positive": [("src/casim.c", "r = se == 1 ? lm(L_PINF, 0) : se == -1 ? lm(L_FIN, small(c, C_0)) : lm(L_UND, 0);", "r = se != -1 ? lm(L_PINF, 0) : lm(L_FIN, small(c, C_0));")],
    # two oscillations taken as proven to have no limit (SIN(X)+SIN(X+π) is 0)
    "limit-oscillations-summed": [("src/casim.c", "    if (none || osc) return osc + none == 1 && !pinf && !ninf ? lm(L_NONE, 0) : lm(L_UND, 0);", "    if (none || osc) return !pinf && !ninf ? lm(L_NONE, 0) : lm(L_UND, 0);")],
    # CAS 016: TAN at its poles kept (TAN(π÷2) as if it had a value)
    "pole-tan-dropped": [("src/casim.c", "        if (f == F_TAN && table_val(F_COS, n, &v) && v.p == 0)\n            return c->st = CASIM_UNDEFINED, SPARE;                  /* CAS 016 rule 1: COS is 0 there, a pole */\n", "")],
    # CAS 016: LN(0) kept
    "pole-ln-dropped": [("src/casim.c", "        if (is_k(c, a, 0, 1)) return c->st = CASIM_UNDEFINED, SPARE;     /* CAS 016 rule 1: a pole, as 1÷0 is */\n", "")],
    # CAS 016: LOG(0) kept
    "pole-log-dropped": [("src/casim.c", "        if (is_k(c, a, 0, 1)) return c->st = CASIM_UNDEFINED, SPARE;     /* CAS 016 rule 1 */\n", "")],
    # CAS 016: ATANH(±1) kept
    "pole-atanh-dropped": [("src/casim.c", "        if (is_k(c, a, 1, 1) || is_k(c, a, -1, 1)) return c->st = CASIM_UNDEFINED, SPARE;   /* CAS 016 rule 1 */\n", "")],
    # CAS 016: pw's own pole check dropped (cancel, partfrac and pdiv see TAN(π÷2) as NOT_NUMERIC)
    "pole-solve-not-numeric": [("src/casim.c", "            if (c->st != CASIM_UNDEFINED) c->st = CASIM_NOT_NUMERIC;\n", "            c->st = CASIM_NOT_NUMERIC;\n")],
    # CAS 016: SGN(0) cleared beside any factor, not only one that is 0 (2×SGN(X) at 0 answered)
    "sgn-product-any-factor": [("src/casim.c", "&& taylor_zero(c, y, var, a)) return nd(c, g)->a;\n", "&& (taylor_zero(c, y, var, a) || 1)) return nd(c, g)->a;\n")],
    # CAS 016: every SGN(0) the rule can't clear called UNDEFINED (ABS(X)^2's order 2, which exists)
    "corner-always-undefined": [("src/casim.c", "    return lone && g ? CASIM_UNDEFINED : CASIM_UNDECIDED;\n", "    return CASIM_UNDEFINED;\n")],
    # CAS 016: a sign change read from an even first derivative
    "corner-turn-parity": [("src/casim.c", "        if (!is_k(c, v, 0, 1)) return const_sign(c, v) ? m % 2 : -1;\n", "        if (!is_k(c, v, 0, 1)) return const_sign(c, v) ? (m + 1) % 2 : -1;\n")],
    # CAS 016: an ∞-∞ at a point that no term dominates left undecided (1÷X-1÷SIN(X))
    "combine-skipped": [("src/casim.c", "    if (!under || c->st != CASIM_OK) return lm(L_UND, 0);\n", "    if (under || !under) return lm(L_UND, 0);\n")],
    # CAS 016: the one-denominator rewrite applied to a sum whose terms all have limits
    "combine-finite-sum": [("src/casim.c", "    if (pinf) return lm(L_PINF, 0);\n    if (ninf) return lm(L_NINF, 0);\n    return lm(L_FIN, canon(c, s));\n", "    if (pinf) return lm(L_PINF, 0);\n    if (ninf) return lm(L_NINF, 0);\n    return L->a ? lm_combine(c, f, small(c, C_0), small(c, C_0), L, c->used, L->steps) : lm(L_FIN, canon(c, s));\n")],
    # CAS 016: the - side walked on top of the + side's work
    "limit-sides-share-arena": [("src/casim.c", "            else if (up.k == L_FIN) up.v = compact(&c, mark, up.v);     /* CAS 016: the - side gets the arena back */\n            else if (c.st == CASIM_OK) taylor_drop(&c, mark);\n", "            (void)mark;\n")],
    # CAS 016: the 1,024 B buffers from one byte past 16 KB
    "buffer-threshold-off-by-one": [("src/casim.c", "    tt = arena_cap >= TAYLOR_BIG_ARENA ? TAYLOR_TEXT_BIG : TAYLOR_TEXT;\n", "    tt = arena_cap > TAYLOR_BIG_ARENA ? TAYLOR_TEXT_BIG : TAYLOR_TEXT;\n")],
    # CAS 016: derive's walk of 0^u through LN(0), a pole (it ends UNDEFINED where derive answers 0)
    "steps-exp-zero-base": [("src/casim.c", "        t = is_k(c, x->a, 0, 1) ? small(c, C_0) : mul2(c, r, fn(c, F_LN, x->a));\n", "        t = mul2(c, r, fn(c, F_LN, x->a));\n")],
    # CAS 016: a lone corner claimed while another hole could cancel it (ABS(X)-SQRT(X^2) is 0)
    "corner-rest-ignored": [("src/casim.c", "    if (lone && g) lone = !taylor_rest_hole(c, f, t, g, var, a) && taylor_turns(c, nd(c, g)->a, var, a) == 1;\n", "    if (lone && g) lone = (taylor_rest_hole(c, f, t, g, var, a) || 1) && taylor_turns(c, nd(c, g)->a, var, a) == 1;\n")],
    # CAS 016: a 0÷0 in a derivative's formula called UNDEFINED (X×SQRT(X^2)'s order 1 exists)
    "taylor-00-undefined": [("src/casim.c", "        lone = k > 0 && taylor_00(c, f, var, a);\n", "        lone = k < 0 && taylor_00(c, f, var, a);\n")],
    # CAS 016: SINH(0), TANH(0), ASINH(0) kept, so LN(SINH(0)) hides its pole
    "hyperbolic-fold-dropped": [("src/casim.c", "        if (is_k(c, a, 0, 1)) return small(c, C_0);                 /* CAS 016 (abacus #7951): SINH(0), TANH(0), ASINH(0) */\n", "")],
    # CAS 016: solve's and factor's pole found only in the term pw reaches first (SIN(X)+TAN(π÷2)=0)
    "solve-pole-first-term": [("src/casim.c", "    s = pw_pole_(c, r, var) ? CASIM_UNDEFINED : s;\n", "    s = pw_pole_(c, r, var) && 0 ? CASIM_UNDEFINED : s;\n")],
    # CAS 016: CI's make test fetching the firmware's main, not CORE_PIN
    "ci-pin-from-main": [("scripts/ci-test.sh", "ref=$(cat CORE_PIN)\n", "ref=main\n")],
    # CAS 017: integrals by substitution and by parts
    "sub-check-skipped": [("src/casim.c", "if (c->st == CASIM_OK && ib_same(c, mul2(c, q, du), t)) {\n                        if (c->st == CASIM_OK) return c->var = v0, F;",
                           "if (c->st == CASIM_OK && (ib_same(c, mul2(c, q, du), t) || 1)) {\n                        if (c->st == CASIM_OK) return c->var = v0, F;")],
    "sgnabs-not-rewritten": [("src/casim.c", "nd(c, h->a)->id != F_ABS || cmp(c, nd(c, h->a)->a, g->a) != 0)\n                        continue;\n                    list(c, l)[i] = power(c, g->a, small(c, C_M1));\n                    list(c, l)[j] = small(c, C_1);",
                              "nd(c, h->a)->id != F_ABS || cmp(c, nd(c, h->a)->a, g->a) != 0)\n                        continue;\n                    (void)l;")],
    "parts-w-without-du": [("src/casim.c", "    w = ib_canon(c, mul2(c, v, du));", "    w = ib_canon(c, mul2(c, v, u)), (void)du;")],
    "cycle-one-plus-k": [("src/casim.c", "        omk = ib_canon(c, add2(c, small(c, C_1), ib_neg(c, k)));",
                          "        omk = ib_canon(c, add2(c, small(c, C_1), k));")],
    "loop-sign-dropped": [("src/casim.c", "            acc = add2(c, acc, j % 2 ? ib_neg(c, mul2(c, uj, V)) : mul2(c, uj, V));",
                           "            acc = add2(c, acc, (j % 2 || 1) ? mul2(c, uj, V) : ib_neg(c, mul2(c, uj, V)));")],
    "divisor-rule-off": [("src/casim.c",
                          "    if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;\n    if (c.st == CASIM_OK) {\n        c.own_text = true;                      /* from here",
                          "    if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && 0) c.st = CASIM_NOT_INTEGRABLE;\n    if (c.st == CASIM_OK) {\n        c.own_text = true;                      /* from here")],
    # after abacus's h017 (#8121): the divisor rule reading d (3×X^2+3) where t holds 3×(X^2+1); the constant left in the
    # rational path's text (π refuses it); the constant put back on the whole answer, not each term (the form moves)
    # CAS 017's steps build (work/017 §Steps S4)
    "steps-check-wrong-F": [("src/casim.c", "        pf_puts(w, d), pf_puts(w, P->s[1]), pf_puts(w, \") = \"), pf_puts(w, rq->eqn);",
                             "        pf_puts(w, d), pf_puts(w, P->s[0]), pf_puts(w, \") = \"), pf_puts(w, rq->eqn);")],
    "steps-parts-w-without-du": [("src/casim.c",
                                  "    B->how = IBH_PARTS, B->r[0] = u, B->r[1] = v, B->r[2] = ib_canon(c, mul2(c, v, ib_deriv(c, u)));",
                                  "    B->how = IBH_PARTS, B->r[0] = u, B->r[1] = v, B->r[2] = v;")],
    "steps-cycle-1mk-sign": [("src/casim.c", "            x[nx++] = ib_canon(&c, add2(&c, small(&c, C_1), ib_neg(&c, k)));",
                              "            x[nx++] = ib_canon(&c, add2(&c, small(&c, C_1), k));")],
    "steps-level-cap-off": [("src/casim.c", "    if (flags % IB_LIM / IB_LEVEL >= IB_WALKS || !room) return ib_one(rq, k, info, out, cap0, arena, cap);",
                             "    if (!room) return ib_one(rq, k, info, out, cap0, arena, cap);")],
    "steps-no-fallback": [("src/casim.c", "    if (ib_body(&K) != CASIM_OK) return ib_one(rq, k, info, out, cap0, arena, cap);",
                           "    if ((st = ib_body(&K)) != CASIM_OK) return st;"),
                          ("src/casim.c", "    if (flags % IB_LIM / IB_LEVEL >= IB_WALKS || !room) return ib_one(rq, k, info, out, cap0, arena, cap);",
                           "    if (flags % IB_LIM / IB_LEVEL >= IB_WALKS) return ib_one(rq, k, info, out, cap0, arena, cap);\n    if (!room) return CASIM_NO_ROOM;")],
    "steps-labels-not-free": [("src/casim.c", "        if (!used) return l;\n    }\n    for (int l = 25;", "        return l;\n    }\n    for (int l = 25;")],
    "steps-sub-note-unchecked": [("src/casim.c", "        if (c->st == CASIM_OK && is_k(c, z, 0, 1)) {",
                                  "        if (c->st == CASIM_OK && (is_k(c, z, 0, 1) || 1)) {")],
    "steps-u-not-whole": [("src/casim.c", "            if (wf != SPARE && !(sc.p == 1 && sc.q == 1)) {",
                           "            if (0) {")],
    "lnform-highest-negative": [("src/casim.c", "            r.p = (p[d].p < 0 ? -l : l) / h, r.q = g / h;",
                                 "            r.p = (p[d].p < 0 ? l : -l) / h, r.q = g / h;")],
    "lnform-abs-dropped": [("src/casim.c", "        none = none || ib_rootless(c, a);", "        none = 1 || ib_rootless(c, a);")],
    "lnform-rootless-exp-only": [("src/casim.c", "        else if (!ib_semi(c, y)) return false;", "        else if (!ib_semi(c, y) && 0) return false;")],
    # CAS 017's steps build, the cold review's seven findings
    "review-stale-note": [("src/casim.c", "    if (d == 0) B->how = IBH_NONE;\n    return ib_failr(c, B, mark);",
                           "    if (d == 0 && 0) B->how = IBH_NONE;\n    return ib_failr(c, B, mark);")],
    "review-whole-unbounded": [("src/casim.c", "           !__builtin_mul_overflow(ac, (int64_t)4, &ac4) && b2 < ac4;",
                                "           (ac4 = ac * 4, 1) && b2 < ac4;")],
    "review-cycle-div-bare": [("src/casim.c", "    bool b = s[0] == '-' || strpbrk(s, \"+-^(\") != NULL || strstr(s, TIMES) != NULL || strstr(s, \"\\xc3\\xb7\") != NULL;",
                               "    bool b = s[0] == '-' || strpbrk(s, \"+-\") != NULL;")],
    "review-sum-no-plus": [("src/casim.c", "                if (i) pf_puts(w, \"+\");", "                if (i && P->s[i][0] != '-') pf_puts(w, \"+\");")],
    "review-too-long-bad-arg": [("src/casim.c", "        if (st == CASIM_TOO_LONG) *tl = true;", "        if (st == CASIM_TOO_LONG && 0) *tl = true;")],
    "review-lnform-in-search": [("src/casim.c", "                    if (c->st == CASIM_OK && ib_same(c, mul2(c, q, du), t)) {",
                                 "                    if (c->st == CASIM_OK && ib_same(c, mul2(c, q, du), t)) {\n                        F = ib_canon(c, ib_lnform(c, F, var, false));")],
    "review-labels-exhausted": [("src/casim.c", "    for (int l = 25; l >= 0; l--) {                    /* the list taken: any letter free in text */",
                                 "    for (int l = 25; l >= 0 && 0; l--) {               /* the list taken: any letter free in text */")],
    "steps-walk-not-asked": [("src/casim.c", "    if ((st = ib_one(rq, -1, info, out, cap0, arena, cap)) != CASIM_OK) return st;",
                              "    if ((st = ib_one(rq, -1, info, out, cap0, arena, cap)) != CASIM_OK && 0) return st;")],
    # abacus's hold on the steps (#8227): never refused where integrate answers, at a page cap
    "hold-count-no-retry": [("src/casim.c",
                             "        if ((st != CASIM_NOT_INTEGRABLE && st != CASIM_NO_ROOM) || !cap) return st;",
                             "        return st;")],
    "hold-lines-unmeasured": [("src/casim.c",
                               "    if (lim) {                                          /* each own line, measured",
                               "    if (0) {                                          /* each own line, measured")],
    "hold-piece-no-cap": [("src/casim.c", "K.S.flags = flags % IB_LIM + IB_LEVEL + (int)lim * IB_LIM,",
                           "K.S.flags = flags % IB_LIM + IB_LEVEL,")],
    "hold-sum-answer-unmeasured": [("src/casim.c", "pf_puts(w, P->s[P->sum ? nt : 1]);", "pf_puts(w, P->s[1]);")],
    "hold-level-with-cap": [("src/casim.c", "    if (flags % IB_LIM / IB_LEVEL >= IB_WALKS || !room)",
                             "    if (flags / IB_LEVEL >= IB_WALKS || !room)")],
    # CAS 018: sums
    "sum-lo-sign": [("src/casim.c", "        sum = add2(c, sum, ib_neg(c, mul2(c, ib_at(c, F, var, lo)",
                     "        sum = add2(c, sum, (mul2(c, ib_at(c, F, var, lo)")],
    "sum-binom-start": [("src/casim.c", "            int64_t bin = i + 1;                                        /* C(i+1, i) */",
                         "            int64_t bin = 1;")],
    "sum-poly-check-skipped": [("src/casim.c", "            if (c->st == CASIM_OK && !ib_same(c, z, small(c, C_0)))\n",
                                "            if (c->st == CASIM_OK && !ib_same(c, z, small(c, C_0)) && 0)\n")],
    "sum-geom-check-skipped": [("src/casim.c", "            if (c->st == CASIM_OK && (F == SPARE || !ib_same(c, z, small(c, C_0))))",
                                "            if (c->st == CASIM_OK && F == SPARE)")],
    "sum-class-not-zero": [("src/casim.c", "        if (c->st == CASIM_OK && !is_k(c, ib_canon(c, tot), 0, 1)) return c->st = CASIM_NO_CLOSED_FORM, SPARE;",
                            "        if (0) return SPARE;")],
    "sum-pole-off": [("src/casim.c", "            if (s.q == 1 && sm_in(S, -s.p)) return c->st = CASIM_UNDEFINED, SPARE;     /* a pole in the range */",
                      "")],
    "sum-removed-rows-off": [("src/casim.c", "            if (q[0] != 'A' + var || q[1] != '=') continue;           /* \"p=0\": no rational root */",
                              "            continue;")],
    "sum-const-dropped": [("src/casim.c", "P, coef, B, f = 0, cf = k;", "P, coef, B, f = 0, cf = small(c, C_1);")],
    "sum-hole-rule-off": [("src/casim.c", "        if (r == 0 && !sm_typed_ok(&c, S.raw, S.f, var) && c.st == CASIM_OK) c.st",
                           "        if (r == 0 && !sm_typed_ok(&c, S.raw, S.f, var) && c.st == CASIM_OK && 0) c.st")],
    "sum-positive-base-hole": [("src/casim.c", "        if (!contains(c, b, var) && const_sign(c, b) > 0) continue;\n", "")],
    "sum-empty-dropped": [("src/casim.c", "        if (S.ilo && S.ihi && S.b < S.a) return finish(&c, small(&c, C_0), out, ocap);   /* rule 2: none */",
                           "")],
    "sum-direct-65": [("src/casim.c", "(uint64_t)S.b - (uint64_t)S.a < SM_DIRECT && !closed)", "(uint64_t)S.b - (uint64_t)S.a <= SM_DIRECT && !closed)")],
    "sum-conv-le-1": [("src/casim.c", "            if (s < 0) continue;", "            if (s < 0 || s == 2) continue;")],
    "sum-smaller-dominates": [("src/casim.c", "            } else if (s > 0) best = gi, tie = false;", "            } else if (s < 0) best = gi, tie = false;")],
    "sum-sign-flipped": [("src/casim.c", "        *dir = sg;", "        *dir = -sg;")],
    "sum-swing-as-inf": [("src/casim.c", "        if (g->B && const_sign(c, g->B) < 0) return c->st = CASIM_UNDEFINED, SPARE;      /* it swings: no limit */",
                          "")],
    "sum-tie-ignored": [("src/casim.c", "        if (tie) return c->st = CASIM_UNDECIDED, SPARE;",
                         "        if (tie && 0) return c->st = CASIM_UNDECIDED, SPARE;")],
    "sum-symbolic-lo-rational": [("src/casim.c", "        if (c.st == CASIM_OK && nr && !S.ilo) c.st = CASIM_NO_CLOSED_FORM;        /* rule 2: it would divide by lo */",
                                  "")],
    # CAS 018's cold review
    "sum-literal-bound": [("src/casim.c", "(!letter && !*whole) || sm_lit(c, r)) c->st = CASIM_BAD_ARG;",
                           "(!letter && !*whole)) c->st = CASIM_BAD_ARG;")],
    "sum-pf-text-kept": [("src/casim.c", "        if (c->st == CASIM_OK && sm_lit(c, P)) c->st = CASIM_NO_ROOM;     /* its text is partfrac's, not eqn */\n        c->s = S->eqn;\n",
                          "        if (c->st == CASIM_OK && sm_lit(c, P)) c->st = CASIM_NO_ROOM;     /* its text is partfrac's, not eqn */\n")],
    "sum-ratio-one": [("src/casim.c", "            if (w && !sm_letter(c, B) && const_sign(c, ib_canon(c, add2(c, B, small(c, C_M1)))) == 0)",
                       "            if (w && !sm_letter(c, B) && const_sign(c, ib_canon(c, add2(c, B, small(c, C_M1)))) == 0 && 0)")],
    "sum-base-zero": [("src/casim.c", "        if (base && const_sign(c, base) == 0 && !sm_letter(c, base)) {",
                       "        if (base && const_sign(c, base) == 0 && !sm_letter(c, base) && 0) {")],
    "sum-poly-not-faster": [("src/casim.c", "                int e = g->d + !B, eb = G[best].d + !G[best].B;", "                int e = g->d, eb = G[best].d;")],
    "sum-swing-before-sign": [("src/casim.c", "        if (tie) return c->st = CASIM_UNDECIDED, SPARE;\n",
                               "        if (tie) return c->st = CASIM_UNDECIDED, SPARE;\n        if (g->B && const_sign(c, g->B) < 0) return c->st = CASIM_UNDEFINED, SPARE;\n")],
    "sum-symbolic-empty": [("src/casim.c", "val(&c, span)->q == 1 && val(&c, span)->p < 0)", "val(&c, span)->q == 1 && val(&c, span)->p < 0 && 0)")],
    "sum-exp-divisor": [("src/casim.c", "(nd(c, y->a)->id == F_EXP || nd(c, y->a)->id == F_ALOG)) {", "(nd(c, y->a)->id == F_EXP || nd(c, y->a)->id == F_ALOG) && 0) {")],
    "sum-print-word": [("src/casim.c", "    if (!buf && c->st == CASIM_NOT_INTEGRABLE) c->st = CASIM_NO_ROOM;", "    if (0) c->st = CASIM_NO_ROOM;")],
    "sum-row-read-late": [("src/casim.c", "                v = ib_canon(c, v);                             /* a raw number reads its digits from c->s */\n                c->s = S->eqn;\n",
                           "                c->s = S->eqn;\n                v = ib_canon(c, v);\n")],
    # CAS 018 rule 4b: a letter in the ratio, with its rows
    "sum-4b-even-root": [("src/casim.c", "        sm_row(c, rows, n, leaf(c, K_VAR, L), '!', ib_canon(c, ib_neg(c, u)), L);\n", "")],
    "sum-4b-inf-op": [("src/casim.c", "m > 0 ? '<' : '>',", "'<',")],
    "sum-4b-inf-power": [("src/casim.c", "            rat ak = k, e = {-1, m};", "            rat ak = k, e = {1, m};")],
    "sum-4b-row-order": [("src/casim.c", "    for (at = *n; at > 0; at--) {", "    for (at = *n; at > 0 && 0; at--) {")],
    "sum-4b-row-twice": [("src/casim.c", "        if (rows[i].op == op && cmp(c, rows[i].l, l) == 0 && cmp(c, rows[i].r, r) == 0) return;      /* once */",
                          "        if (0) return;")],
    "sum-4b-swing-proven": [("src/casim.c", "        if (letter) c.st = CASIM_UNDECIDED;", "        if (letter && 0) c.st = CASIM_UNDECIDED;")],
    "sum-4b-letter-ranked": [("src/casim.c", "        if (!S->inf || (B && sm_letter(c, B))) continue;", "        if (!S->inf) continue;")],
    "sum-4b-closed-first": [("src/casim.c", "    casim_status st = do_sum_(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, rtl, false, &direct);",
                             "    casim_status st = do_sum_(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, rtl, true, &direct);")],
    "sum-4b-no-fallback": [("src/casim.c", "    if (st != CASIM_TOO_LONG || !direct) return st;", "    if (st != CASIM_TOO_LONG || !direct || 1) return st;")],
    "sum-4b-odd-sign": [("src/casim.c", "'!', t.p < 0 ? ib_canon(c, ib_neg(c, u)) : u, L);", "'!', u, L);")],
    # CAS 018 after h018 (abacus #8460): a typed n÷d's terms are one rational term; equal fractions one entry
    # abacus #8494: the divisors compared in sm_put keep their room
    "sum-closed-room-as-long": [("src/casim.c", "    return st == CASIM_OK || st == CASIM_NO_ROOM ? st : CASIM_TOO_LONG;",
                                 "    return st == CASIM_OK ? st : CASIM_TOO_LONG;")],
    "sum-put-room-kept": [("src/casim.c", "        taylor_drop(c, mark);\n        if (eq) break;", "        (void)mark;\n        if (eq) break;")],
    "sum-terms-unmerged": [("src/casim.c", "    if (k < *nr) R[k] = ib_canon(c, add2(c, R[k], t));", "    if (0) R[k] = ib_canon(c, add2(c, R[k], t));")],
    "sum-fractions-unmerged": [("src/casim.c", "                if (at < nt) tm[at].cf = ib_canon(c, add2(c, tm[at].cf, cm));",
                                "                if (0) tm[at].cf = ib_canon(c, add2(c, tm[at].cf, cm));")],
    # CAS 018 rule 4b's shift (abacus #8349): a negative power of the ratio's letter cleared
    "sum-shift-off": [("src/casim.c", "    if (s == 0 || s > SM_DEG || s < -SM_DEG) return 0;\n    Bs =",
                       "    if (1) return 0;\n    Bs =")],
    "sum-shift-bounds": [("src/casim.c", "        lo = sh ? add2(c, S->lo, sm_int(c, -sh)) : S->lo;", "        lo = S->lo;")],
    "sum-shift-binom": [("src/casim.c", "            for (int r = 1; r <= j - i; r++) w /= r;", "")],
    # CAS 018 rule 4b's cold review
    "sum-4b-no-hole-row": [("src/casim.c", "            ib_at(c, sum, l, small(c, C_0));\n            hole = c->st == CASIM_UNDEFINED;",
                            "            ib_at(c, sum, l, small(c, C_0));\n            hole = false;")],   # CAS 033 re-anchored it
    "sum-4b-pole-as-swing": [("src/casim.c", "    swung = c.st == CASIM_OK;", "    swung = true;")],
    # abacus #8359: a search that ran out is NO_ROOM
    "noroom-ranout-ignored": [("src/casim.c", "c.st = B.ranout ? CASIM_NO_ROOM : CASIM_NOT_INTEGRABLE;",
                               "c.st = CASIM_NOT_INTEGRABLE;")],
    "noroom-try-unnoted": [("src/casim.c", "    if (c->st == CASIM_NO_ROOM) B->ranout = true;\n    return ib_fail(c, mark);",
                            "    (void)B;\n    return ib_fail(c, mark);")],
    "noroom-rule8-searched": [("src/casim.c", "    if (ir_cancels(eqn, var, angle, arena, arena_cap, rtl)) return CASIM_NOT_INTEGRABLE;",
                               "    if (ir_cancels(eqn, var, angle, arena, arena_cap, rtl) && 0) return CASIM_NOT_INTEGRABLE;")],
    "noroom-rule8-steps": [("src/casim.c", "    if (st == CASIM_NOT_INTEGRABLE && ir_cancels(rq->eqn, var, rq->angle, arena, arena_cap, rtl)) return st;",
                            "    if (st == CASIM_NOT_INTEGRABLE && ir_cancels(rq->eqn, var, rq->angle, arena, arena_cap, rtl) && 0) return st;")],
    # CAS 013 rule 8 amended (abacus #8494, #8510): the reduced function, before the search, in integrate and the steps
    "rule8-reduced-off": [("src/casim.c", "    if ((r = ir_reduced(eqn, var, angle, out, cap, arena, arena_cap, rtl)) == CASIM_OK) return r;",
                           "    r = CASIM_NOT_INTEGRABLE;\n    (void)ir_reduced;")],
    "rule8-reduced-after-search": [("src/casim.c",
        "    if ((r = ir_reduced(eqn, var, angle, out, cap, arena, arena_cap, rtl)) == CASIM_OK) return r;\n    st = do_iparts(eqn, var, angle, out, cap, arena, arena_cap, rtl);\n",
        "    st = do_iparts(eqn, var, angle, out, cap, arena, arena_cap, rtl);\n    if (st == CASIM_OK || (r = ir_reduced(eqn, var, angle, out, cap, arena, arena_cap, rtl)) == CASIM_OK) return st == CASIM_OK ? st : r;\n")],
    "rule8-steps-unreduced": [("src/casim.c", "    const casim_req *g = irs_reduce(rq, tc);", "    const casim_req *g = NULL;\n    (void)irs_reduce;")],
    "rule8-steps-hole-reduced": [("src/casim.c", "        !(rows = strchr(txt, ';')) || ir_cancels(rq->eqn, rq->var, rq->angle, tc->mem, room, rtl))",
                                  "        !(rows = strchr(txt, ';')))")],
    "rule8-root-names-reduced": [("src/casim.c", "    if (want == 3) mid = rq->repl;\n", "")],
    # abacus #8413: a rational piece with no room for partfrac to start is a run-out
    "noroom-start-unnoted": [("src/casim.c", "&& ib_ratfn(c, u, var)) st = CASIM_NO_ROOM;", "&& ib_ratfn(c, u, var) && 0) st = CASIM_NO_ROOM;")],
    "noroom-ratfn-any": [("src/casim.c", "    if (x->kind == K_NUM) return true;\n    if (x->kind == K_VAR) return x->id == var;",
                          "    if (x->kind == K_NUM || 1) return true;\n    if (x->kind == K_VAR) return x->id == var;")],
    # abacus #8423: a removed factor is a hole only at a real root
    "holes-no-real-root-counted": [("src/casim.c", "           strncmp(slot - SLOT, \"NO REAL ROOTS\", 13) != 0;", "           1;")],
    "noroom-rational-unnoted": [("src/casim.c", "            if (st == CASIM_NO_ROOM) B->ranout = true;\n",
                                 "            (void)B;\n")],
    "review2-replay-to-parts": [("src/casim.c", "        ib_fail(c, mark);                       /* the search's substitution, not replayed here (the arena): one page, */\n        return;",
                                 "        ib_fail(c, mark);                       /* the search's substitution, not replayed here (the arena): one page, */")],
    "divisor-bases-from-d": [("src/casim.c", "    ref dc = ib_inv(c, ib_canon(c, d));\n    const node *x = nd(c, dc);",
                              "    ref dc = ib_canon(c, d);\n    const node *x = nd(c, dc);")],
    "const-left-in-rational": [("src/casim.c", "        if (!is_num(c, f) && !contains(c, f, var)) k = k ? mul2(c, k, f) : f;",
                                "        if (!is_num(c, f) && !contains(c, f, var) && 0) k = k ? mul2(c, k, f) : f;")],
    "const-on-whole-answer": [("src/casim.c", "            if (k && nd(c, F)->kind == K_ADD) {", "            if (0) {")],
    "letter-rule-off": [("src/casim.c", "                ib_letters_kept(c, g, U, t)) {", "                (ib_letters_kept(c, g, U, t) || 1)) {"),
                        ("src/casim.c",
                         "        if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t)) c.st = CASIM_NOT_INTEGRABLE;",
                         "        if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t) && 0) c.st = CASIM_NOT_INTEGRABLE;")],
    "back-sub-k-not-1-over-k": [("src/casim.c", "                                  power(c, nd(c, xk)->b, small(c, C_M1))));",
                                 "                                  nd(c, xk)->b));")],
    "liate-ln-last": [("src/casim.c", "    case F_LN: case F_LOG: return 5;", "    case F_LN: case F_LOG: return 1;")],
    "ib-depth-short": [("src/casim.c", "    if (d >= IB_DEPTH) return c->st = CASIM_NOT_INTEGRABLE, SPARE;",
                        "    if (d >= IB_DEPTH - 1) return c->st = CASIM_NOT_INTEGRABLE, SPARE;")],
    "ib-steps-refuse": [("src/casim.c",
                         "if (st != CASIM_OK) return st == CASIM_NOT_INTEGRABLE ? (info->line = flags, ib_walk(rq, k, info, out, cap, arena, arena_cap)) : st;",
                         "if (st != CASIM_OK) return st == CASIM_NOT_INTEGRABLE && 0 ? (info->line = flags, ib_walk(rq, k, info, out, cap, arena, arena_cap)) : st;")],
    "ib-constants-kept": [("src/casim.c", "        if (c.st == CASIM_OK) F = ib_lnfinal(&c, ib_drop(&c, F, var), var);\n        if (c.st == CASIM_OK && !ib_letters_kept", "        if (c.st == CASIM_OK) F = ib_lnfinal(&c, F, var);\n        if (c.st == CASIM_OK && !ib_letters_kept")],
    "ib-tries-few": [("src/casim.c", "#define IB_TRIES 160", "#define IB_TRIES 4")],
    "ib-bad-off": [("src/casim.c", "    if (++B->tries > IB_TRIES || ib_bad(c, t, var)) return",
                    "    if (++B->tries > IB_TRIES || (ib_bad(c, t, var) && 0)) return")],
    "ib-domain-rule-off": [("src/casim.c", "    if (ok) ok = ib_domain_kept(c, r, t, var);",
                            "    if (ok && 0) ok = ib_domain_kept(c, r, t, var);")],
    "ib-letters-guard-off": [("src/casim.c",
                              "        if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t)) c.st = CASIM_NOT_INTEGRABLE;",
                              "        if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t) && 0) c.st = CASIM_NOT_INTEGRABLE;")],
    "ib-deep-no-room-kept": [("src/casim.c", "    c->st = CASIM_OK;\n    c->starved = false;\n    taylor_drop(c, mark);",
                              "    if (c->st == CASIM_NO_ROOM) return false;\n    c->st = CASIM_OK;\n    c->starved = false;\n    taylor_drop(c, mark);")],
    # CAS 019 (fractions, abacus #8547/#8557): the mark-dropping family, each fault at one site, and the print rule's
    "mark-parse-none": [("src/casim.c", "    return points == 1 || (points == 0 && e);", "    return (points == 1 || (points == 0 && e)) && 0;")],
    "mark-parse-abc": [("src/casim.c", "    return points == 1 || (points == 0 && e);", "    return points >= 1 || (points == 0 && e);")],
    "mark-fold-dropped": [("src/casim.c", "        if (marked(c, t[i])) c->nm |= NM_FOLD;", "        if (marked(c, t[i]) && 0) c->nm |= NM_FOLD;")],
    "mark-run-dropped": [("src/casim.c", "        for (int q = i; q < j; q++) rm |= coef_mark(c, t[q]);",
                          "        for (int q = i; q < j && 0; q++) rm |= coef_mark(c, t[q]);")],
    "mark-sum-constant": [("src/casim.c", "    if (!rat_is(&sum, 0, 1)) t[k++] = numm(c, &sum, sm);",
                           "    if (!rat_is(&sum, 0, 1)) t[k++] = numm(c, &sum, sm && 0);")],
    "mark-content-dropped": [("src/casim.c", "    km = content_mark(c, *f, &k);", "    km = false;\n    (void)content_mark;")],
    "mark-sumdiv-term": [("src/casim.c", "            r = numm(c, &q, km || marked(c, t));", "            r = numm(c, &q, km);")],
    "mark-mul-coefficient": [("src/casim.c", "marked(c, reuse) != cm ? numm(c, &cv, cm) : reuse;", "marked(c, reuse) != cm ? num(c, &cv) : reuse;")],
    "mark-power-dropped": [("src/casim.c", "    return numm(c, p, marked(c, b) || marked(c, e));", "    return numm(c, p, ((void)b, marked(c, e)));")],
    "mark-power-sum": [("src/casim.c", "    bool km = content_mark(c, b, &k) || marked(c, e);", "    bool km = marked(c, e);")],
    "mark-dedupe-unmarked-base": [("src/casim.c", "&& marked(c, base_of(c, t[q]))) return numm(c, val(c, b), true);",
                                   "&& marked(c, base_of(c, t[q]))) return b;")],
    "mark-abs-dropped": [("src/casim.c", "            return numm(c, &v, marked(c, a));", "            return num(c, &v);")],
    "mark-logs-dropped": [("src/casim.c", "                    gm |= coef_mark(c, t[j]) || marked(c, nd(c, lf)->a);",
                           "                    gm |= false && (coef_mark(c, t[j]) || marked(c, nd(c, lf)->a));")],
    "mark-exact-trig": [("src/casim.c", "        if (table_val(f, n, &v)) return xval_tree(c, &v, any_marked(c, a));",
                         "        if (table_val(f, n, &v)) return xval_tree(c, &v, false);")],
    "mark-pw-literal": [("src/casim.c", "        if (lit_marked(lit_text(c, x), x->n)) c->nm |= NM_PW;",
                         "        if (lit_marked(lit_text(c, x), x->n) && 0) c->nm |= NM_PW;")],
    "mark-pw-term-kept": [("src/casim.c", "    c->nm &= (uint8_t)~NM_PW;           /* CAS 019 rule 3: the table's numbers, one mark a typed term */",
                           "")],
    "mark-pnum-dropped": [("src/casim.c", "    return numm(c, v, (c->nm & NM_PW) != 0);", "    return numm(c, v, false);")],
    "mark-rational-text": [("src/casim.c", "    if (text_marked(eqn)) c.nm |= NM_PW;", "    if (text_marked(eqn) && 0) c.nm |= NM_PW;")],
    "mark-point-quotient": [("src/casim.c", "    put_int(w, a.q);\n    if (pt) puts_(w, \".\");\n    return 2;", "    put_int(w, a.q);\n    return 2;")],
    "mark-point-coefficient": [("src/casim.c", "        if (f0 && pt_of(c, f0)) puts_(w, \".\");", "")],
    "mark-point-whole": [("src/casim.c", "!memchr(w->o + n0, 'E', w->n - n0))\n        puts_(w, \".\");", "!memchr(w->o + n0, 'E', w->n - n0) && 0)\n        puts_(w, \".\");")],
    "print-ignores-mark": [("src/casim.c", "    return (c->nm & NM_DEC) || marked(c, r);", "    return (void)r, (c->nm & NM_DEC) != 0;")],
    "print-all-decimal": [("src/casim.c", "    return (c->nm & NM_DEC) || marked(c, r);", "    return true || marked(c, r);")],
    "unpoint-skipped": [("src/casim.c", "    st = unpoint(st, out, cap);\n    return fell", "    return fell")],
    # (dec-not-nested, the nested rational path called without →DEC's bit, survives: its text is read back as a tree,
    # so the bit changes only the text's length against IB_TEXT, and no rational part the by-parts path integrates
    # comes near 384 B (1,600 random EXP/SIN/X×EXP plus p÷q cases, and degree-6 ones it refuses). The bit stays, so a
    # →DEC walk's inner text is the old printer's; the mutant is equivalent on everything reached.)
    "fallback-unflagged": [("src/casim.c", "    return fell && st == CASIM_OK && cap && has_decimal(out) ? CASIM_DECIMAL_FORM : st;",
                            "    return (void)has_decimal, (void)fell, st;")],
    "fallback-skipped": [("src/casim.c", "    if ((st == CASIM_TOO_LONG || st == CASIM_NO_ROOM) && !(rq->angle & ANGLE_DEC))",
                          "    if ((st == CASIM_TOO_LONG || st == CASIM_NO_ROOM) && !(rq->angle & ANGLE_DEC) && 0)")],
    "fallback-any-status": [("src/casim.c", "    if ((st == CASIM_TOO_LONG || st == CASIM_NO_ROOM) && !(rq->angle & ANGLE_DEC))",
                             "    if (st != CASIM_OK && !(rq->angle & ANGLE_DEC))")],
    # rule 5 as amended (abacus #8764): a fallback answer with no decimal is OK; both failing, the fallback's status
    "fallback-flags-no-decimal": [("src/casim.c", "cap && has_decimal(out) ? CASIM_DECIMAL_FORM", "cap && (has_decimal(out) || 1) ? CASIM_DECIMAL_FORM")],
    "fallback-e-not-decimal": [("src/casim.c", "        if (*t == '.' || (*t == 'E' && t > s && digit(t[-1]))) return true;",
                                "        if (*t == '.') return true;")],
    "fallback-first-status": [("src/casim.c", "        fell = true, st = run_(rq, rq->angle | ANGLE_DEC, out, cap, arena, arena_cap);",
                               "        fell = run_(rq, rq->angle | ANGLE_DEC, out, cap, arena, arena_cap) == CASIM_OK, st = fell ? CASIM_OK : st;")],
    # CAS 020 (complex roots): the pair, its text, its order, and where the bit may go
    "cx-pair-sign-dropped": [("src/casim.c", "iroot x = {d < 0 ? 2 : 1, 0, 1, -b / g, s * (k / g), r,",
                              "iroot x = {d < 0 ? 2 : 1, 0, 1, -b / g, (d < 0 ? 1 : s) * (k / g), r,")],
    "cx-i-left-out": [("src/casim.c", "        if (x->irr == 2) puts_(w, \"0i1\");", "        if (x->irr == 2 && 0) puts_(w, \"0i1\");")],
    "cx-bare-i": [("src/casim.c", "        if (x->irr == 2) puts_(w, \"0i1\");", "        if (x->irr == 2) puts_(w, \"i\");")],
    "cx-parts-unreduced": [("src/casim.c", "    g = gcd64(gcd64(b, k), 2 * a);\n    for (int s = -1; s <= 1; s += 2) {",
                            "    g = d < 0 ? 1 : gcd64(gcd64(b, k), 2 * a);\n    for (int s = -1; s <= 1; s += 2) {")],
    "cx-r-not-square-free": [("src/casim.c", "    square_free(d < 0 ? -d : d, &k, &r);",
                              "    if (d < 0) k = 1, r = -d;\n    else square_free(d, &k, &r);")],
    "cx-pairs-by-im-descending": [("src/casim.c", "    if ((k = abn_cmp(&x, &y)) != 0) return k > 0;\n    return a->irr > BQ_I",
                                   "    if ((k = abn_cmp(&x, &y)) != 0) return k < 0;\n    return a->irr > BQ_I")],
    "cx-negative-last": [("src/casim.c", "a->q > b->q : a->B > b->B;\n}", "a->q > b->q : a->B < b->B;\n}")],   # CAS 051 re-anchored
    "cx-pairs-before-reals": [("src/casim.c", "    if (ca != cb) return ca;", "    if (ca != cb) return cb;")],
    "cx-steps-ignore-bit": [("src/casim.c", "    if (solve_flags(rq->model, rq->angle) & SF_CX) c.nm |= NM_CX;     /* the walk's quadratics as solve's */",
                             "    (void)0;")],
    # the core's own literal AiB for r = 1 (abacus #9364): a leading minus negates the whole literal, so -1+2i reads -1-2i
    "cx-literal-negative-real": [("src/casim.c", "        int64_t b = x->B < 0 ? -x->B : x->B;\n        bool paren = x->A != 0 && x->D != 1;",
                                  "        int64_t b = x->B < 0 ? -x->B : x->B;\n        bool paren = x->A != 0 && x->D != 1;\n"
                                  "        if (x->irr == 2 && x->r == 1) {\n            put_int(w, x->A), puts_(w, \"i\"), put_int(w, x->B);\n"
                                  "            if (x->D != 1) puts_(w, DIVIDE), put_int(w, x->D);\n"
                                  "            if (x->mult > 1) puts_(w, \" (MULT \"), put_int(w, x->mult), puts_(w, \")\");\n            return;\n        }")],
    "cx-no-real-roots-with-bit": [("src/casim.c", "    } else puts_(w, nr ? \"SOLVED\" : \"NO REAL ROOTS\");",
                                   "    } else puts_(w, nr && rs[0].irr != 2 ? \"SOLVED\" : \"NO REAL ROOTS\");")],
    "cx-bit-in-33": [("src/casim.c", "((angle & ANGLE_CX) && model != CASIM_MODEL_33 ? SF_CX : 0)", "((angle & ANGLE_CX) ? SF_CX : 0)")],
    "cx-boundary-ir-hole": [("src/casim.c", "arena_cap - 3 * SLOT, rtl ? SF_RTL : 0) != CASIM_OK ||",
                             "arena_cap - 3 * SLOT, (rtl ? SF_RTL : 0) | SF_CX) != CASIM_OK ||")],
    "cx-start-keeps-bit": [("src/casim.c", "    c->angle = angle & ~ANGLE_BITS;", "    c->angle = angle & ~ANGLE_DEC;")],
    "collect-fold-off": [("src/casim.c", "    } else if (t->k > 0 && !(c->nm & NM_DEC)) {", "    } else if (t->k > 0 && !(c->nm & NM_DEC) && 0) {")],
    "collect-fold-under-dec": [("src/casim.c", "    } else if (t->k > 0 && !(c->nm & NM_DEC)) {", "    } else if (t->k > 0) {")],
    "mark-cache-poisoned": [("src/casim.c", "    ref r = num(c, v);\n    if (m && r != SPARE) nd(c, r)->id = NUM_MARK;",
                             "    ref r = rat_is(v, 1, 2) ? small(c, C_HALF) : num(c, v);\n    if (m && r != SPARE) nd(c, r)->id = NUM_MARK;")],
    # CAS 021 (series, work/021-series.md's list): a sign read wrong, a side skipped, precision not retried, an exact
    # series as inexact, a give-up that answers, the boundary, an UNDEFINED undecided, the zero test, LN's give-up,
    # taylor's poles, and rule 7's own run-out
    "ser-abs-sign-flipped": [("src/casim.c", "        return sg > 0 ? U : s_scale(s, U, small(c, C_M1));",
                              "        return sg < 0 ? U : s_scale(s, U, small(c, C_M1));")],
    "ser-taylor-one-side": [("src/casim.c", "        if (u > 0 && s.sided) {", "        if (u > 0 && s.sided && 0) {")],
    "ser-limit-one-side": [("src/casim.c", "    dn = side <= 0 ? limit_side(c, f, a, -1) : up;", "    dn = up;")],
    "ser-taylor-no-retry": [("src/casim.c", "        if (u == 0) {\n            taylor_drop(c, base);\n            continue;\n        }",
                             "        if (u == 0) {\n            (void)base;\n            break;\n        }")],
    "ser-limit-no-retry": [("src/casim.c", "        taylor_drop(c, base);           /* too few terms known: more */",
                            "        (void)base;\n        break;")],
    "ser-exact-as-inexact": [("src/casim.c", "static bool s_exact(const ctx *c, ref r) { return s_zero(c, r) || nd(c, r)->b == 1; }",
                              "static bool s_exact(const ctx *c, ref r) { return s_zero(c, r); }")],
    "ser-puiseux-answers": [("src/casim.c", "    if (((long long)s_v(c, x) * al->p) % al->q) return s->fail = true, 0;", "")],
    "ser-root-of-negative": [("src/casim.c", "        if (sg <= 0) return s->fail = true, 0;", "        if (sg == 0) return s->fail = true, 0;")],
    "ser-divisor-undecided": [("src/casim.c", "    } else if (al->p < 0 && sg == 0 && !is_num(c, s_cs(c, x)[0])) return s->fail = true, 0;",
                               "    }")],
    "ser-taylor-on-answered": [("src/casim.c", "    if (CASIM_SER && ocap && (c.st == CASIM_NO_ROOM || c.st == CASIM_UNDECIDED)) {",
                                "    if (CASIM_SER && ocap && (c.st == CASIM_NO_ROOM || c.st == CASIM_UNDECIDED || c.st == CASIM_OK)) {")],
    "ser-limit-on-answered": [("src/casim.c", "(c.st == CASIM_NO_ROOM || (c.st == CASIM_OK && r.k == L_UND))",
                               "(c.st == CASIM_NO_ROOM || c.st == CASIM_OK)")],
    "ser-undefined-undecided": [("src/casim.c", "            if (!is_k(c, d, 0, 1)) return s_sign(&s, d) ? CASIM_UNDEFINED : was;",
                                 "            if (!is_k(c, d, 0, 1)) return CASIM_UNDEFINED;")],
    "ser-limit-none-undecided": [("src/casim.c", "        return s_sign(&z, ib_canon(c, add2(c, up.v, neg(c, dn.v)))) ? lm(L_NONE, 0) : lm(L_UND, 0);",
                                  "        (void)z;\n        return lm(L_NONE, 0);")],
    # (CAS 022 made const_sign rule 8, so this mutant's 021 text, s_sign as const_sign, became a depth change alone;
    # it now puts CAS 009's 1E-20 test, what const_sign was at 021, in s_sign itself)
    "ser-zero-plain-value": [("src/casim.c", "    if (s_eval(c, k, &v, &b, 0) != CV_OK || !s_lt(&b, &v, 8)) return 0;\n    return abn_is_negative(&v) ? -1 : 1;",
                              "    abn tiny;\n    if (const_val(c, k, &v) != CV_OK || abn_pow10(&tiny, -20) != ABN_OK) return 0;\n"
                              "    b = abn_abs(&v);\n    if (abn_cmp(&b, &tiny) <= 0) return 0;\n    return abn_is_negative(&v) ? -1 : 1;")],
    "ser-bound-product-unscaled": [("src/casim.c", "                if (!s_m(&p1, &w, &tb) || !s_m(&p2, &tv, b) || !s_m(&p3, b, &tb) || abn_add(b, &p1, &p2) != ABN_OK ||",
                                    "                if (!s_m(&p1, &w, &tb) || !s_m(&p2, &w, &w) || !s_m(&p3, b, &tb) || abn_add(b, b, &tb) != ABN_OK ||")],
    "ser-ln-no-value": [("src/casim.c", "    if (domain && const_val(c, r, &t) != CV_OK) return s->fail = true, 0;", "    (void)t, (void)domain;")],
    "ser-after-rule7-ran-out": [("src/casim.c", "#define S_ZERO 255\n", "#define S_ZERO 255\nstatic int r7_ran_out;\n"),
                                ("src/casim.c", "        taylor_check(&c, raw, var, a);\n        if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);",
                                 "        taylor_check(&c, raw, var, a);\n        if ((r7_ran_out = c.st == CASIM_NO_ROOM)) c.st = CASIM_OK;\n"
                                 "        if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);"),
                                ("src/casim.c", "    if (CASIM_SER == 2 && c.st == CASIM_OK) c.st = CASIM_UNDECIDED;     /* the tests' build: the series route alone */",
                                 "    if (CASIM_SER == 2 && c.st == CASIM_OK) c.st = CASIM_UNDECIDED;\n    if (r7_ran_out && c.st == CASIM_OK) c.st = CASIM_NO_ROOM;")],
    "ser-limit-sign-of-inf": [("src/casim.c", "            if ((sg = s_sign(&s, s_cs(c, R)[0])) != 0) return lm(sg > 0 ? L_PINF : L_NINF, 0);",
                               "            if ((sg = s_sign(&s, s_cs(c, R)[0])) != 0) return lm(L_PINF, 0);")],
    "ser-inf-not-inverted": [("src/casim.c", "f = ib_at(c, f, c->var, power(c, leaf(c, K_VAR, c->var), small(c, C_M1)));",
                              "f = ib_at(c, f, c->var, leaf(c, K_VAR, c->var));")],
    # CAS 022: signs decided by value (work/022-signs.md)
    "sign-lmsgn-exact": [("src/casim.c", "    if (s_eval(c, v, &x, &b, S_DEEP) != CV_OK || !s_lt(&b, &x, 8)) return 2;\n    return abn_is_negative(&x) ? -1 : 1;",
                          "    (void)b;\n    return abn_is_zero(&x) ? 0 : abn_is_negative(&x) ? -1 : 1;")],
    "sign-strict-reverted": [("src/casim.c", "    if (is_num(c, v) || is_k(c, v, 0, 1)) return abn_is_zero(&x) ? 0 : abn_is_negative(&x) ? -1 : 1;",
                              "    if (is_num(c, v) || is_k(c, v, 0, 1) || abn_is_zero(&x)) return abn_is_zero(&x) ? 0 : abn_is_negative(&x) ? -1 : 1;")],
    "sign-const-1e20": [("src/casim.c", "    if (s_eval(c, a, &v, &b, S_DEEP) != CV_OK || !s_lt(&b, &v, 8)) return 0;\n    return abn_is_negative(&v) ? -1 : 1;\n}",
                         "    abn tiny;\n    (void)b;\n    if (const_val(c, a, &v) != CV_OK || abn_pow10(&tiny, -20) != ABN_OK) return 0;\n    b = abn_abs(&v);\n    if (abn_cmp(&b, &tiny) <= 0) return 0;\n    return abn_is_negative(&v) ? -1 : 1;\n}")],
    "sign-hole-value": [("src/casim.c", '    if (s_eval(c, u, &x, &b, 0) != CV_OK || (!abn_is_zero(&x) && !s_lt(&b, &x, 8)))\n        c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;\n    return 0;', '    if (0 && (s_eval(c, u, &x, &b, 0) != CV_OK || (!abn_is_zero(&x) && !s_lt(&b, &x, 8))))\n        c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;\n    return 0;')],
    "sign-hole-depth-deep": [("src/casim.c", '    if (s_eval(c, u, &x, &b, 0) != CV_OK || (!abn_is_zero(&x) && !s_lt(&b, &x, 8)))\n        c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;\n    return 0;', '    if (s_eval(c, u, &x, &b, S_DEEP) != CV_OK || (!abn_is_zero(&x) && !s_lt(&b, &x, 8)))\n        c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;\n    return 0;')],
    "sign-hole-form": [("src/casim.c", "            if (!h && !any_letter(c, u) && !const_sign(c, u)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;",
                        "            (void)0;")],
    # (taylor_zero's undecided test is left out, as unreachable: taylor_hole's SGN test refuses first, and the corner
    # path's const_sign refuses after it; work/022-signs.md "As built". Its guard stays.)
    "sign-range-notreal": [("src/casim.c", "           st == ABN_OVERFLOW || st == ABN_UNDERFLOW ? CV_NO : CV_NOTREAL;",
                            "           CV_NOTREAL;")],
    "sign-range-decides": [("src/casim.c", '    if (const_val(c, u, &x) != CV_OK) return eq_nreal(c, u) ? 1 : 2;', '    int cv = const_val(c, u, &x);\n    if (cv == CV_NO) return 0;\n    if (cv != CV_OK) return eq_nreal(c, u) ? 1 : 2;')],
    "sign-sides-form": [("src/casim.c", "                r = sd == 0 ? up : sd == 2 ? lm(L_UND, 0) : lm(L_NONE, 0);",
                         "                r = ((void)sd, lm(L_NONE, 0));")],
    "sign-sides-letters": [("src/casim.c", "                int sd = any_letter(&c, up.v) || any_letter(&c, dn.v) ? 1",
                            "                int sd = 0 ? 1")],
    "sign-value-drift": [("src/casim.c", "        *v = w;                                         /* const_val's sum or product, in its order */",
                          "        *v = w;                                         /* const_val's sum or product, in its order */\n"
                          "        if (x->kind == K_ADD) { abn k1, o1 = abn_from_int(1); abn_pow10(&k1, -33), abn_add(&k1, &k1, &o1), abn_mul(v, v, &k1); }")],
    "sign-fold-abs-undecided": [("src/casim.c", "            if (sg) return sg > 0 ? a : neg(c, a);",
                                 "            if (!sg && !any_letter(c, a)) sg = 1;\n            if (sg) return sg > 0 ? a : neg(c, a);")],
    # 022's follow-up (abacus #9481/#9482): lm_quot divides by a residue again (L'Hôpital's 1÷Z)
    "sign-quot-residue": [("src/casim.c", "            if (sd == 2 && !any_letter(c, ld.v)) return lm(L_UND, 0);  /* CAS 022: a residue isn't a divisor */\n", "")],
    # CAS 023 (work/023-conditions.md): each site's row not noted (site 3, the ∞ leading terms, isn't reached: the walk
    # refuses ∞ times a letter first, so its mutant is left out)
    "cond-site1-quot": [("src/casim.c", "                    if (sd == 2) lm_note(c, L, ld.v, '!');           /* CAS 023 site 1 */",
                         "                    (void)0;")],
    "cond-site2-lhopital": [("src/casim.c", "            if (c->st == CASIM_OK && L->lt) {                 /* CAS 023 site 2: d' over the line */",
                             "            if (0) {")],
    "cond-site4-sides": [("src/casim.c", "                    lm_note(&c, &L, add2(&c, up.v, ib_neg(&c, dn.v)), '!');   /* CAS 023 site 4: the sides apart */",
                          "                    (void)0;")],
    "cond-site5-continuity": [("src/casim.c", "    if (ok && L->lt) lm_at_cd(c, f, L);                 /* CAS 023 site 5 */",
                               "    if (0) lm_at_cd(c, f, L);")],
    "cond-site6-answer": [("src/casim.c", "        if (r.k == L_FIN) cd_walk(&c, canon(&c, r.v), &W);", "        (void)0;")],
    "cond-site7-f": [("src/casim.c", "        cd_walk(&c, f, &W);\n    }", "        (void)0;\n    }")],
    "cond-divisor": [("src/casim.c", "    if (kind == K_BDIV) u = nd(c, r)->b;", "    if (0) u = nd(c, r)->b;")],
    "cond-corner": [("src/casim.c", "    else if (f_ && (id == F_INV || id == F_TAN ||\n                    (W->corner > 0 && (id == F_SGN || (id == F_ABS && W->corner == 1)) && contains(c, canon(c, nd(c, r)->a), W->var))))\n",
                     "    else if (f_ && (id == F_INV || id == F_TAN))\n")],
    # abacus #9525 (h023's L053): a corner only where its argument holds var (ABS(K)×SQRT(1+X)), and never at order 0
    "cond-corner-constant": [("src/casim.c", " && contains(c, canon(c, nd(c, r)->a), W->var))))\n", ")))\n")],
    "cond-corner-order0": [("src/casim.c", "        cdwalk W = {&C, var, a, n > 0 ? 1 : -1};", "        cdwalk W = {&C, var, a, 1};")],
    "cond-tan-not-cos": [("src/casim.c", "    if (id == F_TAN) return fn(c, F_COS, u);", "    if (id == F_TAN) return u;")],
    "cond-domain-as-ne": [("src/casim.c", "    else if (f_ && (id == F_LN || id == F_LOG || id == F_SQRT ||\n                    (W->corner && (id == F_ASIN || id == F_ACOS || id == F_ATANH || id == F_ACOSH))))\n        u = nd(c, r)->a, op = '>';",
                           "    else if (f_ && (id == F_LN || id == F_LOG || id == F_SQRT ||\n                    (W->corner && (id == F_ASIN || id == F_ACOS || id == F_ATANH || id == F_ACOSH))))\n        u = nd(c, r)->a;")],
    "cond-root-as-ne": [("src/casim.c", "    return !eq_whole(c, e) ? '>' : s < 0 ? '!' : 0;", "    return !eq_whole(c, e) || s < 0 ? '!' : 0;")],
    # rule 3, the rows written
    "cond-product-unsplit": [("src/casim.c", "        for (int i = 0; i < nd(c, e)->n; i++) cd_ne(c, rows, n, list(c, nd(c, e)->a)[i]);",
                              "        sm_row(c, rows, n, e, '!', small(c, C_0), 26);")],
    "cond-unsolved": [("src/casim.c", "    if (!cd_mono(c, e, &k, &L, &m, &c0)) {\n        sm_row(c, rows, n, e, '!', small(c, C_0), 26);",
                       "    if (1) {\n        sm_row(c, rows, n, e, '!', small(c, C_0), 26);")],
    "cond-root-sign": [("src/casim.c", "    if (m % 2) sm_row(c, rows, n, leaf(c, K_VAR, L), '!', t.p < 0 ? ib_canon(c, ib_neg(c, u)) : u, L);",
                        "    if (m % 2) sm_row(c, rows, n, leaf(c, K_VAR, L), '!', t.p < 0 ? u : ib_canon(c, ib_neg(c, u)), L);")],
    "cond-square-gt": [("src/casim.c", "        if (k.p > 0 && t.p == 0) {", "        if (0) {")],
    # rule 4, the implication: the same expression's > not kept; a > row not leaving out its ≠ (abacus #9493 (4))
    "cond-gt-not-kept": [("src/casim.c", "            if (op != S->op[i]) S->op[i] = '>';", "            (void)0;")],
    "cond-gt-says-not-ne": [("src/casim.c", "        if (said) continue;", "        (void)said;")],
    # rule 2: rows only with a letter (abacus #9493 (4)), never on a refusal. Left out, run and surviving: lm_combine's give-back
    # of an abandoned attempt's notes (a letter limit reaches lm_combine only through an ∞-∞ of known signs, which letters
    # make unknown) and the series route's reset of the walk's notes (they point into the arena the route reuses, and
    # site 7 notes what the route divides by); 48 rows aimed at both, at two arenas, route on and off, 192 runs: 0 differ
    "cond-letter-free-walk": [("src/casim.c", "    if (c.st == CASIM_OK && !w.full && raw_letter(&c, raw, var)) {",
                               "    if (c.st == CASIM_OK && !w.full && raw) {")],
    "cond-letter-free-row": [("src/casim.c", "    if (c->st != CASIM_OK || contains(c, e, var) || !any_letter(c, e)) return;",
                              "    if (c->st != CASIM_OK || contains(c, e, var)) return;")],
    "cond-rows-on-refusal": [("src/casim.c", "    if (L.C.n && r.k != L_UND) {", "    if (L.C.n) {")],
    # rule 6, the sums: the refusal off, and applied to i^K and to a number base
    "cond-sums-off": [("src/casim.c", "            if (!is_num(c, base) && !any_letter(c, base) && !contains(c, base, 26)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;",
                       "            (void)0;")],
    "cond-sums-i": [("src/casim.c", "            if (!is_num(c, base) && !any_letter(c, base) && !contains(c, base, 26)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;",
                     "            if (!is_num(c, base) && !any_letter(c, base)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;")],
    "cond-sums-number": [("src/casim.c", "            if (!is_num(c, base) && !any_letter(c, base) && !contains(c, base, 26)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;",
                          "            if (!any_letter(c, base) && !contains(c, base, 26)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;")],
    # CAS 024 (work/024-ratio-shift.md; abacus #9560, #9572): a ratio in two letters or more not shifted; rule 2's cap
    # off (the largest s_L, past lo); the cap for one letter too; a letter at a negative power read as positive (X÷Y);
    # s below a row-free letter's s_L (the clamp, as #9572 restated it); lo < 0 not shifted; a shift to ∞ too. A mutant
    # that drops the last use of inf keeps (void)inf, or -Werror stops its build (the 414 on de84a69 lost two so)
    "ratio-two-letters-off": [("src/casim.c", "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : cap;",
                               "    (void)inf; if (nl > 1) s = 0;")],
    "ratio-cap-off": [("src/casim.c", "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : cap;",
                       "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : s;")],
    "ratio-cap-one-letter": [("src/casim.c", "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : cap;",
                              "    if (nl >= 1) s = !whole ? 0 : low < 0 && !inf ? low : cap;")],
    "ratio-negpow-as-positive": [("src/casim.c", "val(c, x->b)->q == 1 && val(c, x->b)->p > 0 &&"
                                  " val(c, x->b)->p <= SM_DEG)\n"
                                  "            L = nd(c, x->a)->id, m = (int)val(c, x->b)->p;",
                                  "val(c, x->b)->q == 1 && val(c, x->b)->p != 0 && val(c, x->b)->p <= SM_DEG)\n"
                                  "            L = nd(c, x->a)->id, m = val(c, x->b)->p < 0 ? -(int)val(c, x->b)->p :"
                                  " (int)val(c, x->b)->p;")],
    "ratio-clamp-below": [("src/casim.c", "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : cap;",
                           "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : cap - (cap > 0);")],
    "ratio-neglo-off": [("src/casim.c", "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : cap;",
                         "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? 0 : cap;")],
    "ratio-neglo-at-inf": [("src/casim.c", "    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : cap;",
                            "    (void)inf; if (nl > 1) s = !whole ? 0 : low < 0 ? low : cap;")],
    # abacus #9594 (h024's R083): a letter a term from lo divides by keeps its row to ∞; the row from the clamped s_L
    # (a letter q holds at a positive power read as s_L 0: rows for nothing at a negative lo)
    "ratio-rowl-off": [("src/casim.c", "            if (!neg && G[gi].rowl >> l & 1u) {", "            if (0) {")],
    "ratio-rowl-clamped": [("src/casim.c",
                            "        if (whole && (lp < 0 ? (-lp + m - 1) / m : -(lp / m)) > low) rl |= 1u << L;",
                            "        if (whole && sl > low) rl |= 1u << L;")],
    # CAS 025 (work/025-every-ratio-rows.md; abacus #9687): the rows not read past another factor (rc6's early return);
    # the rows set after the return; the flag ignored, so B is shifted past that factor; a letter inside a function read
    # as a letter at a whole power; a letter at a negative power without its row; and a monomial at a negative power
    # kept from the probe as well as from that row. (Retargeted after 1.3.0, abacus #10989: its first text gave the
    # monomial the row, whose X≠0 CAS 032 leaves out beside the monomial's own ABS(X)>v, so no line showed it. Its row
    # for a symbolic lo too isn't a mutant: the answer then holds (X÷Y)^A, so the probe prints Y≠0 anyway)
    "ratio025-early-return": [("src/casim.c", "            other = true;\n            continue;\n        }\n",
                               "            return 0;\n        }\n")],
    "ratio025-rowl-after-return": [("src/casim.c", "    g->rowl = rl;\n    if (other) return 0;\n",
                                    "    if (other) return 0;\n    g->rowl = rl;\n")],
    "ratio025-other-ignored": [("src/casim.c", "    if (other) return 0;\n", "    (void)other;\n")],
    "ratio025-fn-letter-whole": [("src/casim.c", "        if (x->kind == K_VAR && x->id < 26) L = x->id, m = 1;\n",
                                  "        if (x->kind == K_VAR && x->id < 26) L = x->id, m = 1;\n"
                                  "        else if (x->kind == K_FN && nd(c, x->a)->kind == K_VAR && nd(c, x->a)->id < 26)"
                                  " L = nd(c, x->a)->id, m = 1;\n")],
    "ratio025-negpow-row-off": [("src/casim.c", "                rl |= 1u << nd(c, x->a)->id;\n", "                (void)0;\n")],
    "ratio025-negpow-mono-row": [("src/casim.c", "            if (!neg && G[gi].rowl >> l & 1u) {\n"
                                  "                sm_row(c, rows, n, leaf(c, K_VAR, l), '!', small(c, C_0), l);",
                                  "            if (G[gi].rowl >> l & 1u) {\n"
                                  "                if (!neg) sm_row(c, rows, n, leaf(c, K_VAR, l), '!', small(c, C_0), l);")],
    # CAS 026 (work/026-factor-rows.md; decision 90, abacus #9720/#9726): the factor row not made; rule 2's skip off (a row
    # where the answer has no value already: the 8 to N go TOO_LONG); rule 3's off (EXP(Z)≠0); a fraction power read
    # whole only (SQRT(Z)^(3×K-1)'s Z^(3÷2)); a negative fraction power read as a positive one ((Y÷SQRT(Z))^K); a root
    # probed by replacement, its bare Z left free; the merged root's letter path off; the factor rows not asked at all
    "factor026-row-off": [("src/casim.c", "        sm_row(c, rows, n, h, op, small(c, C_0), x->kind == K_VAR ? x->id : 26);",
                           "        (void)rows, (void)n, (void)op;")],
    "factor026-hole-kept": [("src/casim.c", "                compact(c, mark, sum);\n                continue;\n",
                             "                compact(c, mark, sum);\n")],
    "factor026-never-zero-off": [("src/casim.c",
                                  "        if (x->kind == K_FN && (1u << x->id) & (1u << F_EXP | 1u << F_ALOG | 1u << F_COSH)) continue;",
                                  "")],
    "factor026-floor-whole": [("src/casim.c", "            return t >= 0 ? t / u : -((-t + u - 1) / u);",
                               "            return t % u ? 0 : t / u;")],
    "factor026-negfrac-positive": [("src/casim.c",
                                    "is_num(c, nd(c, f)->b) && val(c, nd(c, f)->b)->p < 0) {",
                                    "is_num(c, nd(c, f)->b) && val(c, nd(c, f)->b)->p < 0 && !mf) {")],
    "factor026-root-replaced": [("src/casim.c", "        else if (nd(c, x->a)->kind == K_VAR && ((x->kind == K_POW",
                                 "        else if (0 && nd(c, x->a)->kind == K_VAR && ((x->kind == K_POW")],
    "factor026-letter-off": [("src/casim.c", "        if (x->kind == K_VAR && (mf < 0 || S->a < 0)) continue;",
                              "        if (x->kind == K_VAR) continue;")],
    "factor026-not-asked": [("src/casim.c",   # CAS 033 re-anchored it: sm_rowf is called from sm_rowfd now
                             "    sm_rowf(c, S, g, sum, rows, n);\n    if (c->st == CASIM_OK) sm_rowd(c, S, g, sum, rows, n);",
                             "    (void)sm_rowf;              /* referenced, or -Werror refuses the build and nothing is tested */\n"
                             "    if (c->st == CASIM_OK) sm_rowd(c, S, g, sum, rows, n);")],
    # CAS 027 (work/027-function-factor-shift.md; abacus #10004, #10068): the factor not read (sm_atom refusing every
    # factor that holds a letter); rule 2 off (a shift past lo); rule 4 off (CAS 026's row test at the unshifted lo);
    # the shift read from the wrong bits; a never-0 factor read as one with zeros (EXP(Z) shifted past, its X≠0
    # dropped); sm_powf's floor read as a ceiling; the atom's s rounded down, so the shift doesn't clear the factor
    "factor027-atom-off": [("src/casim.c", "    if (m <= 0 || m > SM_DEG || !any_letter(c, h)) return -1;",
                            "    if (m <= 0 || m > SM_DEG || any_letter(c, h)) return -1;")],
    "factor027-rule2-off": [("src/casim.c", "    if (rl >> 31 && (!whole || s > low)) return 0;",
                             "    if (rl >> 31 && !whole) return 0;")],
    "factor027-rule4-off": [("src/casim.c", "e + mf * ((int)S->a - (((int)(g->rowl >> 26 & 31u) ^ 16) - 16)) >= 0",
                             "e + mf * (int)S->a >= 0")],
    "factor027-shift-bits": [("src/casim.c", "(((int)(g->rowl >> 26 & 31u) ^ 16) - 16)",
                              "(((int)(g->rowl >> 27 & 31u) ^ 16) - 16)")],
    "factor027-never-zero-read": [("src/casim.c",
                                   "    if (x->kind == K_FN && (1u << x->id) & (1u << F_EXP | 1u << F_ALOG | 1u << F_COSH)) "
                                   "return -1;\n", "")],
    "factor027-powf-ceiling": [("src/casim.c", "            return t >= 0 ? t / u : -((-t + u - 1) / u);",
                                "            return t >= 0 ? (t + u - 1) / u : -(-t / u);")],
    "factor027-atom-s-floor": [("src/casim.c",
                                "        int e = sm_powf(c, g->q[j], h);\n        if (e < 0 && (-e + m - 1) / m > sl) sl = (-e + m - 1) / m;",
                                "        int e = sm_powf(c, g->q[j], h);\n        if (e < 0 && -e / m > sl) sl = -e / m;")],
    # CAS 028 (solve's roots left out, ", n CPLX"): the note off; at the cap, TOO_LONG in place of today's line, the note
    # kept over the roots' last bytes (it ignores the cap, abacus #10167), and the note giving way one byte early; the
    # multiplicity ignored; NO REAL ROOTS noted; PARTIAL with no root unnoted; every quadratic counted, so the bit's
    # pairs and the real ones too; the note after the roots, not the status; the note with the bit on too
    "cplx028-note-off": [("src/casim.c", "    if (note) put_left_out(w, s);", "    if (note && 0) put_left_out(w, s);")],
    "cplx028-cap-too-long": [("src/casim.c", "    if (w->full || w->n + k + 1 > w->cap) return;",
                              "    if (w->full) return;\n    if (w->n + k + 1 > w->cap) {\n        w->full = true;\n        return;\n    }")],
    "cplx028-cap-ignored": [("src/casim.c", "    if (w->full || w->n + k + 1 > w->cap) return;",
                             "    if (w->full) return;\n    if (w->n + k + 1 > w->cap) w->n = w->cap - 1 - k, w->o[w->n] = '\\0';")],
    "cplx028-cap-early": [("src/casim.c", "    if (w->full || w->n + k + 1 > w->cap) return;",
                           "    if (w->full || w->n + k + 2 > w->cap) return;")],
    "cplx028-mult-ignored": [("src/casim.c", "x->b * x->b - 4 * x->a * x->c < 0) n += 2 * x->mult;",
                              "x->b * x->b - 4 * x->a * x->c < 0) n += 2;")],
    "cplx028-no-real-roots-noted": [("src/casim.c", "    bool note = (nr || f->n >= 3) && !(c->nm & NM_CX);",
                                     "    bool note = !(c->nm & NM_CX);")],
    "cplx028-partial-unnoted": [("src/casim.c", "    bool note = (nr || f->n >= 3) && !(c->nm & NM_CX);",
                                 "    bool note = nr && !(c->nm & NM_CX);")],
    "cplx028-every-quadratic": [("src/casim.c", "        if (x->deg == 2 && x->b * x->b - 4 * x->a * x->c < 0) n +=",
                                 "        if (x->deg == 2) n +=")],
    "cplx028-after-the-roots": [("src/casim.c", "    while (at < w->n && w->o[at] != ':') at++;", "    at = w->n;")],
    "cplx028-bit-ignored": [("src/casim.c", "    bool note = (nr || f->n >= 3) && !(c->nm & NM_CX);",
                             "    bool note = (nr || f->n >= 3);")],
    # CAS 029 (work/029-quotient-ratio.md): the quotient refused as at 1.1.0; a power rising in K taken as a fall (canon's
    # X^K for X^(2×K)÷X^K); a fall looked for in a product only, not beside another term (X^K÷Y^K+1); only a product's
    # first factor looked at; a fall of any base taken for the divisor's (X^(-K)÷Y^(-K))
    "quot029-held-off": [("src/casim.c", "    return ib_den(c, t, b) || (!contains(c, b, var) && sm_fall(c, t, b, var));",
                          "    return ib_den(c, t, b) || (0 && !contains(c, b, var) && sm_fall(c, t, b, var));")],
    "quot029-rising-kept": [("src/casim.c", "        h = sm_poly(c, nd(c, t)->b, var, &lin) && pdeg(lin) == 1 && lin[1].p < 0;",
                             "        h = sm_poly(c, nd(c, t)->b, var, &lin) && pdeg(lin) == 1 && lin[1].p != 0;")],
    "quot029-no-sums": [("src/casim.c", "    else if (x->kind == K_ADD || x->kind == K_MUL)\n        for (int i = 0; i < nd(c, t)->n && !h; i++) h = sm_fall(",
                         "    else if (x->kind == K_MUL)\n        for (int i = 0; i < nd(c, t)->n && !h; i++) h = sm_fall(")],
    "quot029-first-only": [("src/casim.c", "        for (int i = 0; i < nd(c, t)->n && !h; i++) h = sm_fall(",
                            "        for (int i = 0; i < 1 && !h; i++) h = sm_fall(")],
    "quot029-any-base": [("src/casim.c", "    if (x->kind == K_POW && cmp(c, x->a, b) == 0 && contains(c, x->b, var))\n        h = sm_poly(",
                          "    if (x->kind == K_POW && contains(c, x->b, var))\n        h = sm_poly(")],
    # CAS 030 (work/030-factor-row-to-n.md): the factor's row kept to ∞ too; at a whole hi too; for any function of a
    # letter (ASIN's, redundant with Z≠0); for the listed functions of anything (SIN(2×Z)); never giving way (the cap's
    # lines go TOO_LONG); always giving way (the 24's rows left out)
    "row030-inf-kept": [("src/casim.c", "            if (S->inf || S->ihi || x->kind != K_FN || nd(c, x->a)->kind != K_VAR ||",
                         "            if (S->ihi || x->kind != K_FN || nd(c, x->a)->kind != K_VAR ||")],
    "row030-whole-kept": [("src/casim.c", "            if (S->inf || S->ihi || x->kind != K_FN || nd(c, x->a)->kind != K_VAR ||",
                           "            if (S->inf || x->kind != K_FN || nd(c, x->a)->kind != K_VAR ||")],
    "row030-any-fn": [("src/casim.c", "                !((1u << x->id) & (1u << F_SIN | 1u << F_COS | 1u << F_TAN | 1u << F_LN | 1u << F_LOG |\n"
                       "                                   1u << F_ACOS | 1u << F_ACOSH))) {", "                0) {")],
    "row030-any-arg": [("src/casim.c", "            if (S->inf || S->ihi || x->kind != K_FN || nd(c, x->a)->kind != K_VAR ||",
                        "            if (S->inf || S->ihi || x->kind != K_FN ||")],
    "row030-giveway-off": [("src/casim.c", "        if (rows[i].op == '?') rows[i].op = '!', opt |= 1u << i;",
                            "        if (rows[i].op == '?') rows[i].op = '!';")],
    "row030-giveway-always": [("src/casim.c", "    if (full || !w->full || !opt || c->st != CASIM_OK) return;",
                               "    if (full || !opt || c->st != CASIM_OK) return;")],
    # CAS 031 (work/031-common-factor-cancel.md): the cancel off; k as the numerator's power, not the least (P÷b^k then
    # has b at a negative power, and the 0÷0 is back); only the numerator's first factor; only the answer's first term;
    # NO_ROOM kept, not given way; no compact (the three sums whose rows need the room go NO_ROOM at 16,384 B); the
    # give-way's rewind without dropping the constants cached since (no case known to reach it)
    "cancel-off": [("src/casim.c", "        moved = moved || v != u;", "        moved = false;")],
    "cancel-numerator-power": [("src/casim.c", "                rat r = {-(pn < pc ? pn : pc), 1};",
                                "                rat r = {-pn, 1};")],
    "cancel-first-base": [("src/casim.c", "        for (int i = 0; i < nn && c->st == CASIM_OK; i++) {",
                           "        for (int i = 0; i < nn && i < 1 && c->st == CASIM_OK; i++) {")],
    "cancel-first-term": [("src/casim.c",
                           "        ref u = nd(c, sum)->kind == K_ADD ? list(c, nd(c, sum)->a)[i] : sum, v = sm_cancel1(c, u);",
                           "        ref u = nd(c, sum)->kind == K_ADD ? list(c, nd(c, sum)->a)[i] : sum, v = i ? u : sm_cancel1(c, u);")],
    "cancel-keeps-no-room": [("src/casim.c", "    if (c->st == CASIM_NO_ROOM) {\n        c->st = CASIM_OK;\n        r = sum;\n    }\n"
                              "    if (r == sum) taylor_drop(c, mark);",
                              "    if (0) {\n        c->st = CASIM_OK;\n        r = sum;\n    }\n    if (r == sum) taylor_drop(c, mark);")],
    "cancel-no-compact": [("src/casim.c", "        r = compact(c, mark, n == 1 ? t[0] : add(c, t, n));",
                           "        r = n == 1 ? t[0] : add(c, t, n);")],
    "cancel-rewind-keeps-cache": [("src/casim.c", "    if (r == sum) taylor_drop(c, mark);", "    if (r == sum) c->used = mark;")],
    # abacus #10595: the cancelled line kept where it passes out (the five polynomial factors from -1 go TOO_LONG)
    "cancel-long-kept": [("src/casim.c",
                          "    if (c->st == CASIM_OK && r != sum && !sm_fits(c, S, G, ng, r, ocap)) r = sum;   /* abacus #10595 */",
                          "    if (c->st == CASIM_OK && r != sum && !sm_fits(c, S, G, ng, r, ocap)) (void)0;   /* abacus #10595 */")],
    # CAS 032 (work/032-redundant-row.md): no row says a letter's row; a row says it at canon's L = 0 though another
    # letter is under a division or a function (abacus #10635 (1): Z÷(Y-1)+1≠1, Z×ABS(Y)+1≠1, h032's "beyond the
    # rule"); a row with no value at L = 0 says it; > read as <; a '?' row says nothing, or says it on a line that
    # passes the cap (its give-way loses the row it said)
    "said-off": [("src/casim.c", "    n = sm_said(c, w, rows, n);                                 /* CAS 032 */",
                  "    (void)sm_said;                                              /* CAS 032 */")],
    "said-generic": [("src/casim.c", "    if (!contains(c, r->l, L) || !sm_whole(c, r->l, L)) return false;",
                      "    if (!contains(c, r->l, L) || (0 && !sm_whole(c, r->l, L))) return false;")],
    "said-whole-negpow": [("src/casim.c", "val(c, x->b)->q == 1 && val(c, x->b)->p >= 0 && sm_whole(c, x->a, L);",
                           "val(c, x->b)->q == 1 && val(c, x->b)->p >= -9 && sm_whole(c, x->a, L);")],
    # said-whole-fn on CAS 034's line (abacus #11347): its first text let a function in at the last else, which CAS
    # 034's K_FN branch now comes before (4c0523b's .text is byte-identical with it)
    "said-whole-fn": [("src/casim.c", "        ok = (SM_TOTAL >> x->id & 1u) && sm_whole(c, x->a, L);     /* CAS 034 */",
                       "        ok = true;     /* CAS 034 */")],
    "said-novalue": [("src/casim.c", "    said = said && c->st == CASIM_OK;", "    said = said || c->st != CASIM_OK;")],
    "said-gt-flip": [("src/casim.c", "r->op == '>' ? zero || s < 0 : r->op == 'g'", "r->op == '>' ? zero || s > 0 : r->op == 'g'")],
    "said-soft-never": [("src/casim.c", "                if (rows[j].op == '?' || rows[j].gw) soft |= 1u << i;",
                         "                if (rows[j].op == '?' || rows[j].gw) (void)0;")],
    "said-soft-always": [("src/casim.c", "            if (w->full) soft = 0;", "            (void)0;")],
    # CAS 033 (work/033-divisor-rows.md): to ∞, no letter's row from B's own probe; no divisor rows; a divisor row where
    # the answer has no value there already (p033b: lines go TOO_LONG); a row for a factor that is never 0 (EXP);
    # a sum inside B walked only as far as its first term
    "div-letter-off": [("src/casim.c", "            if (!hole && S->inf && c->st == CASIM_OK) hole = sm_holeb(c, B, l, mark, sum);   /* CAS 033 */",
                        "            if (0) hole = sm_holeb(c, B, l, mark, sum);   /* CAS 033 */")],
    "div-rows-off": [("src/casim.c", "    if (S->inf && g->B && nd(c, g->B)->kind != K_MUL",
                      "    if (0 && S->inf && g->B && nd(c, g->B)->kind != K_MUL")],
    "div-no-probe": [("src/casim.c", "            if (!none) sm_row(c, rows, n, x->a, '!', small(c, C_0), 26);",
                      "            if (none || !none) sm_row(c, rows, n, x->a, '!', small(c, C_0), 26);")],
    "div-never-kept": [("src/casim.c", "        if (!never) {\n            size_t mark = c->used;",
                        "        if (never || !never) {\n            size_t mark = c->used;")],
    "div-first-term": [("src/casim.c", "        for (int i = 0; i < x->n && c->st == CASIM_OK; i++) sm_rowd_(c, var, sum, list(c, x->a)[i], rows, n);",
                        "        for (int i = 0; i < x->n && i < 1 && c->st == CASIM_OK; i++) sm_rowd_(c, var, sum, list(c, x->a)[i], rows, n);")],
    # CAS 034 (work/034-total-functions.md; abacus #11253, #11279): no function counts; a listed function counts without
    # its argument's check (ABS(TAN(Y)), EXP(1÷Y)); TAN let in (no value at π÷2); a half power let in, SQRT as canon
    # writes it, Y^(1÷2) (no value below 0: SQRT on the list itself is never reached); ATAN dropped from the list
    "total034-off": [("src/casim.c", "        ok = (SM_TOTAL >> x->id & 1u) && sm_whole(c, x->a, L);     /* CAS 034 */",
                      "        ok = false;     /* CAS 034 */")],
    "total034-arg-unchecked": [("src/casim.c",
                                "        ok = (SM_TOTAL >> x->id & 1u) && sm_whole(c, x->a, L);     /* CAS 034 */",
                                "        ok = SM_TOTAL >> x->id & 1u;     /* CAS 034 */")],
    "total034-tan-in": [("src/casim.c", "1u << F_TANH | 1u << F_ATAN | 1u << F_ASINH)",
                         "1u << F_TANH | 1u << F_ATAN | 1u << F_ASINH | 1u << F_TAN)")],
    "total034-sqrt-in": [("src/casim.c", "        ok = x->kind == K_POW && is_num(c, x->b) && val(c, x->b)->q == 1 && "
                          "val(c, x->b)->p >= 0 && sm_whole(c, x->a, L);",
                          "        ok = x->kind == K_POW && is_num(c, x->b) && val(c, x->b)->q <= 2 && "
                          "val(c, x->b)->p >= 0 && sm_whole(c, x->a, L);")],
    "total034-atan-out": [("src/casim.c", "1u << F_TANH | 1u << F_ATAN | 1u << F_ASINH)", "1u << F_TANH | 1u << F_ASINH)")],
    # CAS 035 (work/035-typed-domain.md; abacus #11402, #11436): each op's typed walk off; the sum's term-by-term one off;
    # ≥ written > and > written ≥; the interval gate always dropping a row; the ≠ probe always finding the answer without
    # value; defint's letter conditions let through; limit's side sign flipped; a two-sided edge taking the side with
    # values (TD_EDGE_STRICT 0); a constant condition ignored; sm_said reading a ≥ row as a letter's ≠ (the prototype's
    # bug); rows_put letting ≥ say ≠; sm_fits not counting the new rows; ABS(u)≠0 kept; a typed SGN of a constant left
    # undecided; a condition with a removable hole at the point refused
    "td035-sum-off": [("src/casim.c", "    if (c.st == CASIM_OK) td_sum(&c, &S, sum, !dir, rows, &nrows, false);           /* CAS 035 */",
                       "    (void)0;                                                                         /* CAS 035 */")],
    "td035-direct-off": [("src/casim.c", "sum = sm_direct(&c, &S), td_sum(&c, &S, sum, true, rows, &nrows, true),",
                          "sum = sm_direct(&c, &S),")],
    "td035-defint-off": [("src/casim.c", "td_defint(&c, var, &ba, &bb) : td_defint(&c, var, &bb, &ba);", "((void)td_defint, IV_OK) : IV_OK;")],
    "td035-limit-off": [("src/casim.c", "if (c.st == CASIM_OK) td_sides(&c, &L, inf, side);", "if (c.st == CASIM_OK) (void)0;")],
    "td035-ge-as-gt": [("src/casim.c", "    if (k == '!' || k == '>' || k == 'g') td_row1(c, rows, n, u, k);",
                        "    if (k == '!' || k == '>' || k == 'g') td_row1(c, rows, n, u, k == 'g' ? '>' : k);")],
    "td035-gt-as-ge": [("src/casim.c", "    if (k == '!' || k == '>' || k == 'g') td_row1(c, rows, n, u, k);",
                        "    if (k == '!' || k == '>' || k == 'g') td_row1(c, rows, n, u, k == '>' ? 'g' : k);")],
    "td035-gate-drops": [("src/casim.c", "    if (k != '!' && k != 'n') return td_holds(c, r, u, k);", "    if (k != '!' && k != 'n') return true || td_holds(c, r, u, k);")],
    "td035-probe-none": [("src/casim.c", "    ib_at(c, ib_replace(c, r, u, var), var, small(c, k == 'n' ? C_1 : C_0));",
                          "    c->st = CASIM_UNDEFINED, (void)var;")],
    "td035-defint-letter": [("src/casim.c", "        if (!td_gated(c, r, P->su[i], P->sk[i], var) && c->st == CASIM_OK)\n            c->st",
                             "        if (0 && !td_gated(c, r, P->su[i], P->sk[i], var) && c->st == CASIM_OK)\n            c->st")],
    "td035-side-flip": [("src/casim.c", "            if (!td_ok(k, s)) bad |= 1 << j;", "            if (!td_ok(k, -s)) bad |= 1 << j;")],
    "td035-edge-domain": [("src/casim.c", "#define TD_EDGE_STRICT 1", "#define TD_EDGE_STRICT 0")],
    "td035-const-ignored": [("src/casim.c", "    s = lm_sgn(c, td_g(c, u, k));", "    return 0;")],
    "td035-said-ge": [("src/casim.c", "        if ((rows[i].op != '!' && rows[i].op != '?') || x->kind != K_VAR",
                       "        if (rows[i].op == '<' || rows[i].op == '>' || x->kind != K_VAR")],
    "td035-ge-says-ne": [("src/casim.c", "            said = said || ((rows[j].op == '<' || rows[j].op == '>') && cmp(c, rows[j].l, rows[i].l) == 0 &&",
                          "            said = said || ((rows[j].op != '!') && cmp(c, rows[j].l, rows[i].l) == 0 &&")],
    "td035-fits-blind": [("src/casim.c", "        if (c->st == CASIM_OK) td_sum(c, S, r, true, rows, &n, false);      /* CAS 035's rows count (abacus #11436) */",
                          "        (void)0;                                                             /* CAS 035's rows count (abacus #11436) */")],
    "td035-abs-kept": [("src/casim.c", "           (nd(c, u)->kind == K_FN && nd(c, u)->id == F_ABS))",
                        "           (0 && nd(c, u)->kind == K_FN && nd(c, u)->id == F_ABS))")],
    "td035-sgn-undecided": [("src/casim.c", "        u = small(c, s > 0 ? C_1 : s < 0 ? C_M1 : C_0);         /* a typed SGN is opaque (CAS 003): its sign here */",
                             "        (void)0;                                                /* a typed SGN is opaque (CAS 003): its sign here */")],
    "td035-hole-refused": [("src/casim.c", "    if (c->st == CASIM_UNDEFINED) {\n        /* no value at the point itself (K+SIN(X)÷X at 0)",
                            "    if (0) {\n        /* no value at the point itself (K+SIN(X)÷X at 0)")],
    # CAS 035, limit's divisor 0 for every X at a letter's value (abacus #11460, #11461): the check off; its refusal
    # never given; k from a letter factor, an exponent or a linear form's coefficient not found; the row never noted, or
    # always; the form's walk off; its forms compared exactly (-∞'s -K×X against K×X); a nonzero number not seen; the
    # SIN and COS pair not seen; one derivative where three are read; completeness taken as shown
    "td035-degen-off": [("src/casim.c", "            if (td_degen(c, g, L) == 2 && c->st == CASIM_OK) unk = true;",
                         "            (void)td_degen;")],
    "td035-degen-trusted": [("src/casim.c", "            if (td_degen(c, g, L) == 2 && c->st == CASIM_OK) unk = true;",
                             "            if (td_degen(c, g, L) == 2 && 0) unk = true;")],
    "td035-kill-factor-none": [("src/casim.c", "            if (!contains(c, list(c, x->a)[i], var) && any_letter(c, list(c, x->a)[i])) *k = list(c, x->a)[i], s = 1;",
                                "            if (0) *k = list(c, x->a)[i], s = 1;")],
    "td035-kill-exponent-none": [("src/casim.c", "        if (s != 1 && any_letter(c, x->b)) *k = x->b, s = 1;           /* a^0 is 1 */",
                                  "        if (0) *k = x->b, s = 1;           /* a^0 is 1 */")],
    "td035-linear-k-none": [("src/casim.c", "        if (c->st == CASIM_OK && s != 1 && any_letter(c, a)) k = a, s = 1;     /* X×Y+X×Z: Y+Z = 0 leaves b */",
                             "        (void)0;     /* X×Y+X×Z: Y+Z = 0 leaves b */")],
    "td035-row-never": [("src/casim.c", "        if (row) td_note(c, L, k, '!');", "        (void)row;")],
    "td035-row-always": [("src/casim.c", "        if (row) td_note(c, L, k, '!');", "        (void)row, td_note(c, L, k, '!');")],
    "td035-form-off": [("src/casim.c", "    if (td_linear(c, r, var)) return *f = r, 1;", "    return 2;")],
    "td035-form-exact": [("src/casim.c", "    return cmp(c, a, b) == 0 || td_core(c, ib_canon(c, mul2(c, a, power(c, b, small(c, C_M1)))), 0, &t) == 0;",
                          "    return (void)t, cmp(c, a, b) == 0;")],
    "td035-nz-number-blind": [("src/casim.c", "        if (!any_letter(c, f) ? (s = lm_sgn(c, f)) == 1 || s == -1 : k && (cmp(c, b, k) == 0 || td_never0(c, b)))",
                               "        if (!any_letter(c, f) ? (s = 0) : k && (cmp(c, b, k) == 0 || td_never0(c, b)))")],
    "td035-pair-blind": [("src/casim.c", "    if (!p || td_core(c, p, k, &a) != 1 || td_core(c, e, k, &b) != 1 || nd(c, a)->kind != K_FN ||",
                          "    if (1 || td_core(c, p, k, &a) != 1 || td_core(c, e, k, &b) != 1 || nd(c, a)->kind != K_FN ||")],
    "td035-orders-one": [("src/casim.c", "#define TD_ORDERS 3", "#define TD_ORDERS 1")],
    "td035-complete-trusted": [("src/casim.c", "    return ok ? 0 : 2;\n}", "    return 0;\n}")],
    # the series route's answer printed without the typed text's rows (the walk's arena, with them, dropped)
    "td035-series-drops": [("src/casim.c", "        else td_sides(&c, &L, inf, side);               /* CAS 035: the typed text's rows went with the walk's arena */",
                            "        else (void)0;         /* CAS 035: the typed text's rows went with the walk's arena */")],
    # abacus #11517: a direct sum's entry in K read without each K put in; each K's canon kept to the end; a typed
    # number's divisor walked; a CAS 030 row not read as saying the condition; the primitive part not probed
    "td035-sum-k-unput": [("src/casim.c", "    if (hk) c->sub_var = S->var, c->sub_val = sm_int(c, kk);", "    (void)kk;")],
    "td035-sum-k-kept": [("src/casim.c", "    if (c->st == CASIM_OK && *n == was) td_drop(c, mark);         /* no row: nothing points into it (each K's too) */",
                          "    (void)was, (void)mark;")],
    "td035-lit-walked": [("src/casim.c", "if (x->kind == K_BDIV && nd(c, b)->kind != K_LIT) td_add(c, T, b, 0, '!');",
                          "if (x->kind == K_BDIV) td_add(c, T, b, 0, '!');")],
    "td035-said-hard-only": [("src/casim.c", "        if ((rows[i].op != '!' && rows[i].op != '?') || !is_k(c, rows[i].r, 0, 1)) continue;",
                              "        if (rows[i].op != '!' || !is_k(c, rows[i].r, 0, 1)) continue;")],
    "td035-primitive-unprobed": [("src/casim.c", "    for (int t = 0; t < 2 && !none && c->st == CASIM_OK; t++) {",
                                  "    for (int t = 0; t < 1 && !none && c->st == CASIM_OK; t++) {")],
    # CAS 036 (work/036-missing-values.md): td_gw makes no row; the give-way rows never give way; the fallback drops
    # CAS 030's '?' rows in their place; a '?' row td_gw repeats is kept; the monomial pole's row off; part 3's
    # divisor rule, and its u^K rule, off; u^K read from any lo; the linear k untried, and solved with b's sign
    "td036-gw-off": [("src/casim.c", "    td_rows(c, rows, n, u, k);\n    out = c->st == CASIM_NO_ROOM;",
                      "    (void)u, (void)k;\n    out = c->st == CASIM_NO_ROOM;")],
    "td036-gw-hard": [("src/casim.c", "        if (!(g >> i & 1u)) rows[k++] = rows[i];", "        rows[k++] = rows[i];")],
    "td036-gw-before-q": [("src/casim.c", "        if (!(g >> i & 1u)) rows[k++] = rows[i];",
                           "        if (rows[i].op != '?') rows[k++] = rows[i];")],
    "td036-gw-repeat": [("src/casim.c", "        if (rows[i].op == '?') rows[i].op = '!', rows[i].gw |= 4;", "        (void)0;")],
    "td036-pole-off": [("src/casim.c",
                        "                if (!S->inf && !S->ihi) td_gw(c, rows, n, leaf(c, K_VAR, l), '!');    /* CAS 036: the empty sum */",
                        "                (void)0;")],
    "td036-z-div-off": [("src/casim.c",
                         "            if (T->skip >= 0 && x->kind == K_BDIV && nd(c, b)->kind == K_BPOW && raw_has_var(c, nd(c, b)->b, T->skip))\n"
                         "                td_add(c, T, nd(c, b)->a, 0, 'z');", "            (void)0;")],
    "td036-z-pow-off": [("src/casim.c",
                         "            if (T->skip >= 0 && x->kind == K_BPOW && raw_has_var(c, b, T->skip)) td_add(c, T, a, b, 'z');",
                         "            (void)0;")],                                             # CAS 037's line
    "td036-z-any-lo": [("src/casim.c", "    if (!e) return true;\n    if (!S->ilo) return false;\n",
                        "    if (1) return true;\n    if (!S->ilo) return false;\n")],      # CAS 037: td_eneg's
    "td036-lin-off": [("src/casim.c", "    if (!td_lin(c, k, &L, &a, &b, &m) || m != 1 ||", "    if (1 || !td_lin(c, k, &L, &a, &b, &m) || m != 1 ||")],
    "td036-lin-sign": [("src/casim.c", "    if (!td_lin(c, k, &L, &a, &b, &m) || m != 1 || !rat_mul(&t, &(rat){-b.p, b.q},",
                        "    if (!td_lin(c, k, &L, &a, &b, &m) || m != 1 || !rat_mul(&t, &(rat){b.p, b.q},")],
    # 037 (work/037-wrong-values.md): a power with K in its exponent read as typed; a cancelled divisor in K
    "td037-z-k-alone": [("src/casim.c", "x->kind == K_BPOW && raw_has_var(c, b, T->skip)) td_add(c, T, a, b, 'z');",
                         "x->kind == K_BPOW && nd(c, b)->kind == K_VAR && nd(c, b)->id == T->skip) td_add(c, T, a, b, 'z');")],
    "td037-eneg-no-fall": [("src/casim.c", "    if (!neg && c->st == CASIM_OK) {\n        ref d = ib_canon(",
                            "    if (0 && !neg && c->st == CASIM_OK) {\n        ref d = ib_canon(")],
    "td037-eneg-lo-only": [("src/casim.c", "        neg = neg || (c->st == CASIM_OK && const_sign(c, v[i]) < 0);",
                            "        neg = neg || (i == 0 && c->st == CASIM_OK && const_sign(c, v[i]) < 0);")],
    "td037-eneg-div-off": [("src/casim.c", "    if (!e) return true;\n", "    if (!e) return false;\n")],
    "td037-zsaid-off": [("src/casim.c", "    for (int i = 0; i < n && !said && c->st == CASIM_OK; i++)\n        said = (rows[i].op",
                         "    for (int i = 0; i < n && !said && 0; i++)\n        said = (rows[i].op")],
    "td037-zsaid-noprim": [("src/casim.c", "    ref U = td_prim(c, expand_fully(c, ib_canon(c, u)));",
                            "    ref U = expand_fully(c, ib_canon(c, u));")],
    "td037-zsaid-rowraw": [("src/casim.c", "cmp(c, td_prim(c, expand_fully(c, rows[i].l)), U) == 0;",
                            "cmp(c, rows[i].l, U) == 0;")],
    "td037-z-ungated-none": [("src/casim.c", "            if (!gate || !td_gated(c, sum, u, k, S->var)) td_rows(c, rows, n, u, k);",
                              "            if (!gate || !td_gated(c, sum, u, k, S->var)) { if (!z) td_rows(c, rows, n, u, k); }")],
    "td037-z-wide-gw": [("src/casim.c", "(!z || !T.e[r] || (nd(c, T.e[r])->kind == K_VAR && S->a < 0))", "(1)")],
    "td037-z-inf-off": [("src/casim.c", "(z && (!td_eneg(c, S, T.e[r])", "(z && (S->inf || !td_eneg(c, S, T.e[r])")],
    "td037-kq-off": [("src/casim.c", "c.st == CASIM_OK && td_kq(&c, &S)) c.st = CASIM_UNDEFINED;",
                      "c.st == CASIM_OK && 0 && td_kq(&c, &S)) c.st = CASIM_UNDEFINED;")],
    "td037-kzero-range-off": [("src/casim.c", "             r.q == 1 && sm_in(S, r.p);", "             r.q == 1;")],
    "td037-kzero-whole-off": [("src/casim.c", "             r.q == 1 && sm_in(S, r.p);", "             sm_in(S, r.p);")],
    "td037-kq-den-off": [("src/casim.c", "hit = !ib_den(c, S->e, D.u[i]) && td_kzero(c, S, D.u[i]);",
                          "hit = td_kzero(c, S, D.u[i]);")],
    # CAS 038 (work/038-letters-in-solve.md): letters as coefficients in solve. The hook, the gate (a letter or π as
    # typed; X÷0=1 stays NOT_NUMERIC), model 33's i, var dropping out, the answer's sign and its two checks (L-R as
    # a×var+b with the degree guard off, a×x+b = 0 with the sign off: alone, each fault is caught by its check), a≠0's rows, the typed text's on both sides at the
    # answer, the factors again once x is in, LN's u≠1, SQRT's ≥ and ACOSH's u≥1, the merges into > and <, a failing
    # condition's two outcomes, and steps' mark (ls038-steps-fallback went at CAS 039, equivalent: there a letter
    # solve's page and the fallback's both give NO_ROOM. 1.5.0's fallback line back would move do_ssteps' host frame)
    "ls038-off": [("src/casim.c", "    if (c.st == CASIM_NOT_NUMERIC && REL(&c) < 4 && ls_solve(&c, &w, var)) return ls_end(&c, &w);",
                   "    if (c.st == CASIM_NOT_NUMERIC && REL(&c) < 4 && 0 && ls_solve(&c, &w, var)) return ls_end(&c, &w);")],
    "ls038-gate-off": [("src/casim.c", "    if (c->st != CASIM_OK || !(strstr(c->s, PI_UTF8) || (nd(c, e)->kind == K_REQ",
                        "    if (c->st != CASIM_OK || !(1 || (nd(c, e)->kind == K_REQ")],
    "ls038-no-pi": [("src/casim.c", "!(strstr(c->s, PI_UTF8) || (nd(c, e)->kind == K_REQ", "!(0 || (nd(c, e)->kind == K_REQ")],
    "ls038-gate-left-only": [("src/casim.c", "? raw_letter(c, nd(c, e)->a, var) || raw_letter(c, nd(c, e)->b, var)\n",
                              "? raw_letter(c, nd(c, e)->a, var)\n")],
    "ls038-i-off": [("src/casim.c", "!contains(c, e, var) || contains(c, e, 26)) goto no;", "!contains(c, e, var)) goto no;")],
    "ls038-drops-out": [("src/casim.c", "    if (c->st != CASIM_OK || is_k(c, a, 0, 1)) return false;\n    /* CAS 040: a that reads 0",
                         "    if (c->st != CASIM_OK) return false;\n    /* CAS 040: a that reads 0"),
                        ("src/casim.c", "    x = ls_zero(c, a) ? a : ib_canon(", "    x = ((void)ls_zero, 0) ? a : ib_canon(")],
    "ls038-sign": [("src/casim.c", " : ib_canon(c, mul2(c, ib_neg(c, b), power(c, a, small(c, C_M1))));",
                    " : ib_canon(c, mul2(c, b, power(c, a, small(c, C_M1))));")],
    "ls038-check-off-deg2": [("src/casim.c", "            } else if (k == 2) a2 = add2(c, a2, co);",
                              "            } else if (k == 2) a = add2(c, a, co);"),
                             ("src/casim.c", "    if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;\n    z = expand_fully(c, ib_canon(",
                              "    z = expand_fully(c, ib_canon(")],
    "ls038-sign-unchecked": [("src/casim.c", " : ib_canon(c, mul2(c, ib_neg(c, b), power(c, a, small(c, C_M1))));",
                              " : ib_canon(c, mul2(c, b, power(c, a, small(c, C_M1))));"),
                             ("src/casim.c", "    if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;\n    /* a≠0",
                              "    if (c->st != CASIM_OK) return false;\n    /* a≠0")],
    "ls038-a-rows-off": [("src/casim.c", "    D.u = &a, D.k = &ne, D.n = 1;\n    if (!ls_note(c, S, &D, var, x)) return false;",
                          "    D.u = &a, D.k = &ne, D.n = 0;\n    if (!ls_note(c, S, &D, var, x)) return false;")],
    "ls038-typed-off": [("src/casim.c", "        if (td_raw(c, side[h], &T, -1))\n            for (int q = 0;",
                         "        if (0 && td_raw(c, side[h], &T, -1))\n            for (int q = 0;")],
    "ls038-one-side": [("src/casim.c", "    side[0] = parse(c);\n    if (c->st == CASIM_OK && nd(c, side[0])->kind == K_REQ)\n        side[1] = nd(c, side[0])->b, side[0] = nd(c, side[0])->a, ns = 2;",
                        "    side[0] = parse(c);\n    if (c->st == CASIM_OK && nd(c, side[0])->kind == K_REQ)\n        side[1] = nd(c, side[0])->b, side[0] = nd(c, side[0])->a, ns = 1;")],
    "ls038-at-x-off": [("src/casim.c", "        ref u = x ? ib_at(c, D->u[j], var, x) : D->u[j];", "        ref u = D->u[j];")],
    "ls038-resplit-off": [("src/casim.c", "        if (x && kd == '!') {\n            tdset T", "        if (0 && kd == '!') {\n            tdset T")],
    "ls038-ln-as-ne": [("src/casim.c", "        if (kd == 'n' || kd == '1') u = add2(c, u, small(c, C_M1));\n        cd_note(",
                        "        if (kd == '1') u = add2(c, u, small(c, C_M1));\n        cd_note(")],
    "ls038-ge-as-gt": [("src/casim.c", "kd == '>' || kd == 'g' ? kd : kd == '1' ? 'g' : '!', var);",
                        "kd == '>' || kd == 'g' ? '>' : kd == '1' ? 'g' : '!', var);")],
    "ls038-acosh-ne": [("src/casim.c", "kd == '>' || kd == 'g' ? kd : kd == '1' ? 'g' : '!', var);",
                        "kd == '>' || kd == 'g' ? kd : '!', var);")],
    "ls038-merge-old": [("src/casim.c", "            if (op != S->op[i]) S->op[i] = '>';", "            if (op == '>') S->op[i] = '>';")],
    "ls038-row-merge-off": [("src/casim.c", "                rows[i].op = rows[i].op == 'g' ? '>' : '<';", "                (void)0;")],
    "ls038-var-fail-undefined": [("src/casim.c", '            if (s == 1 && x && !contains(c, D->u[j], var)) c->st = td_fail(c, kd);', '            if (s == 1) c->st = td_fail(c, kd);')],
    "ls038-const-fail-declines": [("src/casim.c", '            if (s == 1 && x && !contains(c, D->u[j], var)) c->st = td_fail(c, kd);', '            if (0) c->st = td_fail(c, kd);')],
    "ls038-steps-off": [("src/casim.c", "    if (c.st == CASIM_OK && ((rat *)(void *)nd(&c, cr))->q == 0)        /* CAS 038's letters",
                         "    if (0)        /* CAS 038's letters")],
    "ls038-steps-mark-off": [("src/casim.c", "    ((rat *)(void *)nd(c, 2))->q = 0;                  /* do_solve's cr: its first grab",
                              "    (void)0;                  /* do_solve's cr: its first grab")],
    # CAS 039 (work/039-letter-steps.md): a letter solve's page. Its call, BOTH SIDES left out only where it is the text
    # as typed (and POLYNOMIAL's rule for an expression), LINEAR's depth, value and rows (the coefficient's, split by
    # factor, not b's), and ANSWER as solve's own line
    "ls039-off": [("src/casim.c", "        return st == CASIM_NO_ROOM ? st : ls_steps(rq, P, o, ans, arena, room);",
                   "        return st == CASIM_NO_ROOM ? st : (ls_steps(rq, P, o, ans, arena, room), CASIM_BAD_ARG);")],
    "ls039-both-always": [("src/casim.c", "    if (strcmp(T, rq->eqn) != 0 && (eq || strncmp(T, rq->eqn, n) != 0 || strcmp(T + n, \"=0\") != 0) &&",
                           "    if ((void)n, 1 &&")],
    "ls039-both-never": [("src/casim.c", "    if (strcmp(T, rq->eqn) != 0 && (eq ||", "    if (0 && strcmp(T, rq->eqn) != 0 && (eq ||")],
    "ls039-polynomial-off": [("src/casim.c", "eq ? CASIM_RULE_BOTH_SIDES : CASIM_RULE_POLYNOMIAL))\n        puts_(&w, T);",
                              "CASIM_RULE_BOTH_SIDES))\n        puts_(&w, T);")],
    "ls039-depth": [("src/casim.c", "ss_hit(&S, &w, 1, CASIM_STEP_RESULT, CASIM_RULE_LINEAR)", "ss_hit(&S, &w, 0, CASIM_STEP_RESULT, CASIM_RULE_LINEAR)")],
    "ls039-value-off": [("src/casim.c", "        for (const char *p = x; *p && p != end; p++) {",
                         "        for (const char *p = x + 1; *p && p != end; p++) {")],
    "ls039-rows-off": [("src/casim.c", "        ls_print(&c, &w, &R);\n    }", "        (void)R;\n    }")],
    "ls039-coef-b": [("src/casim.c", "            if (k == 1) a = add2(&c, a, co);", "            if (k == 0) a = add2(&c, a, co);")],
    "ls039-coef-whole": [("src/casim.c", "    if (c.st == CASIM_OK) ls_note(&c, &R, &D, rq->var, a);",
                          "    if (c.st == CASIM_OK) ls_note(&c, &R, &D, rq->var, 0);")],
    "ls039-answer-own": [("src/casim.c", "w.cap = o->cap, w.n = 0, w.full = false, puts_(&w, ans);",
                          "w.cap = o->cap, w.n = 0, w.full = false, puts_(&w, T);")],
    # CAS 040 (work/cas040.md): the point test's call, its six points (the large two among them), the sign rule, each
    # reading (not 0, reads 0, an exact 0, no value), the bound, the count's floor and the arena's drop
    "ls040-off": [("src/casim.c", "    x = ls_zero(c, a) ? a : ib_canon(", "    x = ((void)ls_zero, 0) ? a : ib_canon(")],
    "ls040-status-off": [("src/casim.c", "    if (z) c->st = CASIM_NOT_NUMERIC;\n", "")],
    "ls040-one-point": [("src/casim.c", "    for (int j = 0; j < 6; j++) {\n        ref u = a;", "    for (int j = 0; j < 1; j++) {\n        ref u = a;")],
    "ls040-small-only": [("src/casim.c", "    for (int j = 0; j < 6; j++) {\n        ref u = a;", "    for (int j = 0; j < 4; j++) {\n        ref u = a;")],
    "ls040-sign-positive": [("src/casim.c", "ir_rat(c, (((l ^ j ^ (j >> 1)) & 1) ? -1 : 1) *", "ir_rat(c, 1 *")],
    "ls040-never-not0": [("src/casim.c", "            if (is_num(c, u) ? !abn_is_zero(&x) : s_lt(&b, &x, 8)) {",
                          "            if (is_num(c, u) ? !abn_is_zero(&x) : 0) {")],
    "ls040-always-not0": [("src/casim.c", "            if (is_num(c, u) ? !abn_is_zero(&x) : s_lt(&b, &x, 8)) {",
                           "            if (is_num(c, u) ? !abn_is_zero(&x) : 1) {")],
    "ls040-exact-0-not0": [("src/casim.c", "            if (is_num(c, u) ? !abn_is_zero(&x) : s_lt(&b, &x, 8)) {",
                            "            if (is_num(c, u) ? 1 : s_lt(&b, &x, 8)) {")],
    "ls040-bound-0": [("src/casim.c", "            if (is_num(c, u) ? !abn_is_zero(&x) : s_lt(&b, &x, 8)) {",
                       "            if (is_num(c, u) ? !abn_is_zero(&x) : s_lt(&b, &x, 0)) {")],
    "ls040-undefined-kept": [("src/casim.c", "        if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK;                 /* no value here */\n        else if",
                              "        if (0) c->st = CASIM_OK;\n        else if")],
    "ls040-floor-two": [("src/casim.c", "    if (z) c->st = CASIM_NOT_NUMERIC;\n    return z > 0;\n}",
                         "    if (z > 1) c->st = CASIM_NOT_NUMERIC;\n    return z > 1;\n}")],
    "ls040-no-drop": [("src/casim.c", "            z++;\n        }\n        td_drop(c, mark);", "            z++;\n        }\n        (void)mark;")],
    # CAS 041 (work/041-quadratics-with-letters.md): quadratics and pure powers with letters, and x^n = c with numbers:
    # the routing, the formula's sign, both identity checks, the exact square root, D = -m^2, the witness (off, six
    # points, ≥ read as =), the radicand's row (off, on D), the square content, the order, the odd exact root and its
    # row, NO REAL ROOTS, the typed conditions, steps, rows ÷ a constant, and the numeric pass (off, its count, its
    # reduction, a negative c)
    "lq041-off": [("src/casim.c", "            } else if (k == 2) a2 = add2(c, a2, co);", "            } else if (k == 2) return false;")],
    "lq041-pow-off": [("src/casim.c", "    if (ls_zero(c, a)) return false;\n    r = ib_canon(c, mul2(c, ib_neg(c, k), power(c, a, small(c, C_M1))));", "    if (1 || ls_zero(c, a)) return false;\n    r = ib_canon(c, mul2(c, ib_neg(c, k), power(c, a, small(c, C_M1))));")],
    "lq041-sign": [("src/casim.c", "        x[i] = ib_canon(c, mul2(c, add2(c, ib_neg(c, b), i ? r : ib_neg(c, r)),", "        x[i] = ib_canon(c, mul2(c, add2(c, b, i ? r : ib_neg(c, r)),")],
    "lq041-check-d-off": [("src/casim.c", "        ref z = expand_fully(c, ib_canon(c, add2(c, power(c, r, small(c, C_2)), ib_neg(c, D))));\n        if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;", "        ref z = expand_fully(c, ib_canon(c, add2(c, power(c, r, small(c, C_2)), ib_neg(c, D))));\n        if (c->st != CASIM_OK) return false;\n        (void)z;")],
    "lq041-check-root-off": [("src/casim.c", "        z = expand_fully(c, ib_canon(c, mul2(c, add2(c, u, r), add2(c, u, ib_neg(c, r)))));\n        if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;", "        z = expand_fully(c, ib_canon(c, mul2(c, add2(c, u, r), add2(c, u, ib_neg(c, r)))));\n        if (c->st != CASIM_OK) return false;\n        (void)z;")],
    "lq041-sqrt-off": [("src/casim.c", "    if (is_num(c, D)) {\n        const rat *v = val(c, D);\n        int64_t p = lq_isqrt(v->p), q = lq_isqrt(v->q);\n        return p >= 0", "    if (D) return 0;\n    if (is_num(c, D)) {\n        const rat *v = val(c, D);\n        int64_t p = lq_isqrt(v->p), q = lq_isqrt(v->q);\n        return p >= 0")],
    "lq041-negsq-off": [("src/casim.c", "        if (c->st != CASIM_OK || m) return false;                      /* D = -m^2: real only where m is 0 */", "        if (c->st != CASIM_OK) return false;                      /* D = -m^2: real only where m is 0 */\n        (void)m;")],
    "lq041-witness-off": [("src/casim.c", "    size_t mark = c->used;\n    for (int j = 0; j < LQ_POINTS; j++) {", "    size_t mark = c->used;\n    if (mark) return true;\n    for (int j = 0; j < LQ_POINTS; j++) {")],
    "lq041-witness-six": [("src/casim.c", "#define LQ_POINTS 22", "#define LQ_POINTS 6")],
    "lq041-witness-ge-zero": [("src/casim.c", "            if (is_num(c, u)) ok = S->op[i] == 'g' ? !abn_is_negative(&x) :", "            if (is_num(c, u)) ok = S->op[i] == 'g' ? abn_is_zero(&x) :")],
    "lq041-radicand-row-off": [("src/casim.c", "    if (D1 && !(is_num(c, D1))) cd_note(c, &S, D1, 'g', var);", "    (void)D1;")],
    "lq041-row-on-d": [("src/casim.c", "    if (D1 && !(is_num(c, D1))) cd_note(c, &S, D1, 'g', var);", "    if (D1 && !(is_num(c, D1))) cd_note(c, &S, D, 'g', var);")],
    "lq041-out-off": [("src/casim.c", "    return c->st == CASIM_OK && !is_k(c, *h, 1, 1);\n}", "    return false;\n}")],
    "lq041-order-off": [("src/casim.c", "    if (nx == 2 && cmp(c, x[0], x[1]) > 0) h = x[0], x[0] = x[1], x[1] = h;", "    (void)h;")],
    "lq041-nroot-off": [("src/casim.c", "    if (!(n & 1)) return 0;\n    if (!lq_mono(c, r, ex, &co))", "    if (n) return 0;\n    if (!lq_mono(c, r, ex, &co))")],
    "lq041-pow-row-off": [("src/casim.c", "    if (!lq_froot(c, r, n) && !lq_nroot(c, r, n)) cd_note(c, &S, r, 'g', var);", "    (void)0;")],
    "lq041-norealroots-off": [("src/casim.c", "    if ((nx = lq_none(c, w, var, a, D, 2, &S)) != 0) return nx == 1;", "    if ((nx = 0) != 0) return nx == 1;")],
    "lq041-typed-off": [("src/casim.c", "    side[0] = parse(c);\n    if (c->st == CASIM_OK && nd(c, side[0])->kind == K_REQ)", "    return true;\n    side[0] = parse(c);\n    if (c->st == CASIM_OK && nd(c, side[0])->kind == K_REQ)")],
    "lq041-steps-off": [("src/casim.c", "            if (k > 1) return CASIM_BAD_ARG;                /* CAS 041: a quadratic or a power has no page */", "            (void)0;                /* CAS 041: a quadratic or a power has no page */")],
    "ls041-unit-off": [("src/casim.c", "    if (nd(c, e)->kind != K_MUL) return e;\n    n = nd(c, e)->n;", "    if (nd(c, e)->kind != K_MUL || op) return e;\n    n = nd(c, e)->n;")],
    "pp041-off": [("src/casim.c", "    else pp_fix(c, w, var);", "    else (void)pp_fix;")],
    "pp041-count": [("src/casim.c", "    left = (int)n - want;", "    left = (int)n;")],
    "pp041-reduce-off": [("src/casim.c", "            if (n % m == 0 && (b = lq_iroot(part[j], (int)m)) >= 0) break;", "            if (0) break;")],
    "pp041-neg-off": [("src/casim.c", "    if (p < 0) x[1] = ib_canon(c, ib_neg(c, x[1]));", "    (void)0;")],
    "pp041-page-off": [("src/casim.c", "    bool pure = W->pure && W->cur.n >= 3 && n >= 3 && g->a[0] != 0;", "    bool pure = false && W->pure && W->cur.n >= 3 && n >= 3 && g->a[0] != 0;")],
    "pp041-page-other": [("src/casim.c", "        else if (kp <= 2 && kq <= 2) puts_(w, \"NO OTHER REAL ROOT\");", "        else if (kp <= 2 || kq <= 2) puts_(w, \"NO OTHER REAL ROOT\");")],
    "lq041-cancel-off": [("src/casim.c", "    if (is_num(c, r)) {                     /* the letters cancel (B×X^3=8×B): ruling 7's roots, with a's rows */", "    if (is_num(c, r)) {                     /* the letters cancel (B×X^3=8×B): ruling 7's roots, with a's rows */\n        if (r) return false;")],
    # CAS 042 (work/042-trig-integrals.md): the path off, the product to sum's half, the parity split (off, every p
    # read odd), Chebyshev's U, S^2 = 1-C^2's sign, the common angle's offset, rule 2's hole, steps BAD_ARG, the angle
    # factor, the gcd, the multiple angles off, a SIN(kθ) term's second half, and a constant's number
    "tn042-off": [("src/casim.c", "    casim_status r = do_itrig(eqn, var, angle, out, cap, arena, arena_cap, rtl);\n    if (r == CASIM_OK || st", "    casim_status r = CASIM_NOT_INTEGRABLE;\n    (void)eqn, (void)var, (void)angle, (void)arena, (void)arena_cap, (void)rtl;\n    if (r == CASIM_OK || st")],
    "tn042-half": [("src/casim.c", "    rat_make(&half, 1, 2);", "    rat_make(&half, 1, 3);")],
    "tn042-parity-off": [("src/casim.c", "    if (pz == qz || (!pz && !podd)) return SPARE;", "    if (pz == qz || (!pz && !podd) || o) return SPARE;")],
    "tn042-parity-even": [("src/casim.c", "    if (pz == qz || (!pz && !podd)) return SPARE;", "    if (pz == qz) return SPARE;\n    (void)podd;")],
    "tn042-cheb-u": [("src/casim.c", "    a[0] = 1, b[1] = sin ? 2 : 1;", "    a[0] = 1, b[1] = 1;\n    (void)sin;")],
    "tn042-s2-sign": [("src/casim.c", "m.r = k.r, m.r.p = -m.r.p", "m.r = k.r, m.r.p = m.r.p")],
    "tn042-offset-off": [("src/casim.c", "    return rat_mul(&mb, &q, &B->b0) && rat_cmp(&mb, b) == 0;", "    return rat_mul(&mb, &q, &B->b0) && (b || 1);")],
    "tn042-hole-off": [("src/casim.c", "    if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;\n    if (c.st == CASIM_OK) F = tn_integ", "    if (c.st == CASIM_OK) F = tn_integ")],
    "tn042-steps-off": [("src/casim.c", "        st = CASIM_BAD_ARG;", "        st = st;")],
    "tn042-angle-off": [("src/casim.c", "    return mul2(c, angle_factor(c, true), power(c, num(c, &kg), small(c, C_M1)));", "    return mul2(c, small(c, C_1), power(c, num(c, &kg), small(c, C_M1)));")],
    "tn042-gcd-first": [("src/casim.c", "        p = tn_gcd(p, B->k[i].p), q = q / d * B->k[i].q;", "        if (!i) p = B->k[i].p < 0 ? -B->k[i].p : B->k[i].p, q = B->k[i].q;\n        (void)d;")],
    "tn042-multiple-off": [("src/casim.c", "    if ((F = tn_parity(c, o, B)) == SPARE && c->st == CASIM_OK) F = tn_multiple(c, o, B, var);", "    F = tn_parity(c, o, B);\n    (void)tn_multiple;")],
    "tn042-sin-half": [("src/casim.c", "                if (k > 1) {", "                if (k > 1 && 0) {")],
    "tn042-fallback-off": [("src/casim.c", "        if (!z && c->st == CASIM_OK && B->trees) z = tn_zero(", "        if (!z && c->st == CASIM_OK && B->trees && 0) z = tn_zero(")],
    "tn042-room-off": [("src/casim.c", "    if (r == CASIM_OK || st == CASIM_NOT_INTEGRABLE) return r;", "    if (st == CASIM_NOT_INTEGRABLE) return r;")],
    "tn042-print-unchecked": [("src/casim.c", "        else F = E;", "        F = E;")],
    "tn042-const-num": [("src/casim.c", "        if (is_num(c, r)) o->p[0].r = *val(c, r);", "        if (is_num(c, r)) rat_int(&o->p[0].r, 1);")],
    # CAS 043 (work/043-complex-pure-powers.md): the pass off, the read-back (a slip alone, refused to the floor; the
    # slip with the read-back off, printed), the page under the bit (off, and its roots not the answer's), ρ's fold,
    # the common denominator, a pair's order, the fit, the floor off, and ρ's sign
    "cx043-off": [("src/casim.c", "    if (c->nm & NM_CX) cx_fix(c, w, var);", "    if (c->nm & NM_CX) (void)cx_fix;")],
    "cx043-slip": [("src/casim.c", "        if (!rat_make(&r, 2 * k + (p < 0), n)) goto no;", "        if (!rat_make(&r, 2 * k + (p < 0), n + (k == 1))) goto no;")],
    "cx043-slip-unchecked": [("src/casim.c", "        if (!rat_make(&r, 2 * k + (p < 0), n)) goto no;", "        if (!rat_make(&r, 2 * k + (p < 0), n + (k == 1))) goto no;"),
                             ("src/casim.c", "    return abn_cmp(&d1, &tol) <= 0 && abn_cmp(&d2, &tol) <= 0;", "    return abn_cmp(&d1, &tol) <= 0 || 1 || abn_cmp(&d2, &tol) <= 0;")],
    "cx043-count-off": [("src/casim.c", "    if (got != n) goto floor;", "    (void)got;"),
                        ("src/casim.c", "        if (r.p >= r.q) break;", "        if (r.p >= r.q || k == 2) break;")],
    "cx043-page-off": [("src/casim.c", "        W->pure = !zero;", "        W->pure = !zero && !(c->nm & NM_CX);")],
    "cx043-page-roots": [("src/casim.c", "    if (strncmp(ans, \"SOLVED: \", 8) != 0 || !(col = strstr(w->o, \": \"))) return;", "    if (1 || strncmp(ans, \"SOLVED: \", 8) != 0 || !(col = strstr(w->o, \": \"))) return;")],
    "cx043-fold-off": [("src/casim.c", "        if (is_num(c, rho[1]) && nd(c, ct)->kind != K_FN && nd(c, st)->kind != K_FN) ct = re, st = im;", "        if (0 && is_num(c, rho[1]) && nd(c, ct)->kind != K_FN && nd(c, st)->kind != K_FN) ct = re, st = im;")],
    "cx043-den": [("src/casim.c", "        d = a / g * b;", "        d = a * b;\n        (void)g;")],
    "cx043-order": [("src/casim.c", "    if (!a0) print(c, w, A), puts_(w, sign < 0 ? \"-\" : \"+\");", "    if (!a0) print(c, w, A), puts_(w, sign < 0 ? \"+\" : \"-\");")],
    "cx043-fit": [("src/casim.c", "    if (!b.full && b.n < SLOT) {", "    if (!b.full && b.n < 120) {")],
    "cx043-floor-off": [("src/casim.c", "never less (ruling 2) */\nfloor:\n", "never less (ruling 2) */\nfloor:\n    goto no;\n")],
    "cx043-rho": [("src/casim.c", "pp_roots(c, n, p < 0 ? -p : p, q, rho) < 1) goto no;", "pp_roots(c, n, p, q, rho) < 1) goto no;")],
    # CAS 044 (work/044-trig-definite-integrals.md): the path off, CAS 017 rule 2's typed checks off, the bounds
    # swapped, one bound read for both, and the value's sign
    "dt044-off": [("src/casim.c", "    return st == CASIM_NOT_INTEGRABLE ? do_dtrig(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, rtl) : st;", "    return st == CASIM_NOT_INTEGRABLE && !cap ? do_dtrig(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, rtl) : st;")],
    "dt044-hole-off": [("src/casim.c", "        if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;\n        if (c.st == CASIM_OK) F = tn_integ(&c, t, var);\n        if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t))     /* CAS 017's other letters */\n", "        if (c.st == CASIM_OK) F = tn_integ(&c, t, var);\n        if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t))     /* CAS 017's other letters */\n")],
    "dt044-one-bound": [("src/casim.c", "    a = check_rewrite(&c, F);                                           /* F(lo), CAS 044 */", "    c.sub_val = b, a = check_rewrite(&c, F);                            /* F(lo), CAS 044 */")],
    "dt044-sign": [("src/casim.c", "    b = add2(&c, b, (neg(&c, a)));                                      /* CAS 044 */", "    b = add2(&c, a, (neg(&c, b)));                                      /* CAS 044 */")],
    # CAS 045 (work/045-typed-domain-positive.md): the skip off, u >= 0 not skipped, and any power read positive
    "cas045-pos-off": [("src/casim.c", "    td_droppos(c, &D);                                  /* CAS 045 */\n", "    (void)td_droppos;\n")],
    "cas045-g-off": [("src/casim.c", "        if (!((D->k[i] == '>' || D->k[i] == 'g') && td_pos(c, D->u[i])))", "        if (!((D->k[i] == '>') && td_pos(c, D->u[i])))")],
    "cas045-pos-letter": [("src/casim.c", "    return x->kind != K_NUM && !(x->kind == K_POW && is_num(c, x->b)) && td_never0(c, u);", "    return x->kind != K_NUM && !(x->kind == K_POW && is_num(c, x->b)) && (td_never0(c, u) || x->kind == K_POW);")],
    # abacus's F2 (#18194): td_never0 for td_pos, so a nonzero number or 1÷u reads positive. In 1.11.0's corpus it
    # moves 11,832 lines past CAS 045's eight, every one a negative number's root or log, UNDEFINED at 1.11.0 and
    # answered under it (SQRT(-1)×X from 0 to 1 is SQRT(-1)÷2); defint_test's two number rows pin it. (Its 1÷u half
    # alone, td_pos without its K_POW clause, is left out as unreachable at this tag: it moves no corpus line past the
    # eight, and abacus's six aimed inputs, SQRT((X-3)^(-1))^2 among them, are NOT_INTEGRABLE before the typed check.)
    "cas045-never0": [("src/casim.c", "&& td_pos(c, D->u[i])))", "&& ((void)td_pos, td_never0(c, D->u[i]))))")],
    # CAS 046 (work/046-defint-sum.md): defint of a sum term by term; casim's four, then abacus's (#18778, #18795)
    "cas046-walk-off": [("src/casim.c", "        if (c.st == CASIM_NOT_INTEGRABLE) F = ds_integ(&c, n, var, mark);       /* CAS 046: a sum, term by term */\n", "        (void)ds_integ, (void)mark;\n")],
    "cas046-alone-off": [("src/casim.c", "    if (c->st == CASIM_OK) tn_integ(c, u, var);         /* CAS 042 takes the term alone, or the whole is refused now */\n", "")],
    "cas046-sign-off": [("src/casim.c", "    if (sign < 0) u = neg(c, u);\n", "")],
    "cas046-rule2-off": [("src/casim.c", "    if (c->st == CASIM_OK && !ib_typed_ok(c, t, u, var) && c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;\n    mark = c->used;\n", "    mark = c->used;\n")],
    "cas046-neg-sign": [("src/casim.c", "        if (nd(c, y)->kind == K_NEG) sign = -sign;\n        y = nd(c, y)->a;\n    }\n    r = y;\n    if (c->st != CASIM_NOT_INTEGRABLE", "        y = nd(c, y)->a;\n    }\n    r = y;\n    if (c->st != CASIM_NOT_INTEGRABLE")],
    "cas046-bsub-sign": [("src/casim.c", "nd(c, z)->kind == K_BSUB ? -sign : sign, &acc, &g);", "nd(c, z)->kind == K_BSUB ? -1 : sign, &acc, &g);")],
    "cas046-alone-rewind": [("src/casim.c", "    if (c->st != CASIM_OK) return;\n    irs_reset(c, mark);\n    if (sign < 0)", "    if (c->st != CASIM_OK) return;\n    if (sign < 0)")],
    "cas046-zero-off": [("src/casim.c", "    if (g == SPARE || is_k(c, g, 0, 1)) return", "    if (g == SPARE) return")],
    "cas046-room-stop": [("src/casim.c", "        if (c->st == CASIM_NO_ROOM) irs_reset(c, at), c->st = CASIM_OK, room = true;    /* a later term may refuse */\n", "        (void)at, (void)room;\n")],
    # CAS 047 (work/047-ln-exp-rule2.md): LN and LOG of a typed EXP or ALOG hold everywhere. ln-any is abacus's (the EXP
    # condition dropped); all-fns gives ASIN, ACOS, ATANH, ACOSH and TAN the exemption too.
    "cas047-expo-off": [("src/casim.c", "            if (ib_expo(c, x->a)) return true;                  /* CAS 047 */\n", "            (void)ib_expo;\n")],
    "cas047-ln-any": [("src/casim.c", "            if (ib_expo(c, x->a)) return true;                  /* CAS 047 */\n", "            if (ib_expo(c, x->a) || 1) return true;\n")],
    "cas047-alog-off": [("src/casim.c", "(y->id == F_EXP || y->id == F_ALOG);", "(y->id == F_EXP);")],
    "cas047-all-fns": [("src/casim.c", "        case F_LN: case F_LOG:\n            if (ib_expo(c, x->a)) return true;                  /* CAS 047 */\n            /* fall through */\n        case F_ASIN: case F_ACOS: case F_ATANH: case F_ACOSH: case F_TAN:\n", "        case F_LN: case F_LOG:\n        case F_ASIN: case F_ACOS: case F_ATANH: case F_ACOSH: case F_TAN:\n            if (ib_expo(c, x->a)) return true;\n")],
    "cas049-gate-room-off": [("src/casim.c", "        if (!td_gated(c, r, P->su[i], P->sk[i], var) && c->st == CASIM_OK)\n", "        if (!td_gated(c, r, P->su[i], P->sk[i], var))\n")],
    "cas048-off": [("src/casim.c", '            if ((rr = pow_radical(c, b, e)) != 0) return rr;     /* CAS 048 */\n', '            if (0 && (rr = pow_radical(c, b, e)) != 0) return rr;\n')],
    "cas048-trial-3": [("src/casim.c", '#define RAD_TRIAL 1000\n', '#define RAD_TRIAL 3\n')],
    "cas048-no-whole": [("src/casim.c", '    w = m >= 0 ? m / n : -((-m + n - 1) / n);          /* floor, so 0 <= r < n */\n', '    w = 0;\n')],
    "cas048-skip-marked": [("src/casim.c", '    if (n < 2 || n > RAD_NMAX) return 0;\n', '    if (n < 2 || n > RAD_NMAX || marked(c, b) || marked(c, e)) return 0;\n')],
    "cas048-n-max-2": [("src/casim.c", '#define RAD_NMAX 12\n', '#define RAD_NMAX 2\n')],
    # CAS 050 (work/050-inequalities.md §9, abacus #21255): solve with one relation
    "in050-clear-sign": [("src/casim.c", "        if (REL(c) >= 4) c->nm ^= REL_GT << 4;  /* CAS 050: f negated, so the relation turns round */\n", "")],
    "in050-flip-even": [("src/casim.c", "W->sg[i] = (int8_t)(W->r[i].mult & 1 ? -W->sg[i + 1] : W->sg[i + 1]);", "W->sg[i] = (int8_t)-W->sg[i + 1];")],
    "in050-no-flip-odd3": [("src/casim.c", "W->sg[i] = (int8_t)(W->r[i].mult & 1 ? -W->sg[i + 1] : W->sg[i + 1]);", "W->sg[i] = (int8_t)(W->r[i].mult == 1 ? -W->sg[i + 1] : W->sg[i + 1]);")],
    "in050-le-as-lt": [("src/casim.c", "    bool up = REL(c) & REL_GT, eq = REL(c) & REL_EQ, pure = false;", "    bool up = REL(c) & REL_GT, eq = false, pure = false;")],
    "in050-even-joined": [("src/casim.c", "kept[e] = e & 1 ? eq : (W->sg[e / 2] > 0) == up;", "kept[e] = e & 1 ? eq || (!(W->r[e / 2].mult & 1) && (W->sg[e / 2] > 0) == up) : (W->sg[e / 2] > 0) == up;")],
    "in050-order-no-bound": [("src/casim.c", "    k = abn_abs(&d);\n    if (abn_cmp(&k, &e) <= 0) return 0;\n    return abn_is_negative(&d) ? -1 : 1;", "    return abn_is_negative(&d) ? -1 : 1;")],
    "in050-check-off": [("src/casim.c", "        if (in_sign(g, &t) != W->sg[i]) {", "        if (0 && in_sign(g, &t) != W->sg[i]) {")],
    "in050-partial-set": [("src/casim.c", "            puts_(w, \"PARTIAL, DEGREE \"), put_int(w, left), puts_(w, \" LEFT\");\n            return;\n", "            puts_(w, \"PARTIAL, DEGREE \"), put_int(w, left), puts_(w, \" LEFT: \");\n")],
    "in050-complex-read": [("src/casim.c", "fac_roots(s, rs, &nr, (c->nm & NM_CX) && REL(c) < 4)", "fac_roots(s, rs, &nr, (c->nm & NM_CX))")],   # CAS 056: put_solution's call
    "in050-other-ops": [("src/casim.c", "        else if (REL(c) && !eq && !any_opener(&p)", "        else if (!c->no_eq && !eq && !any_opener(&p)")],
    "in050-letters": [("src/casim.c", "c.st == CASIM_NOT_NUMERIC && REL(&c) < 4 && ls_solve(&c, &w, var)", "c.st == CASIM_NOT_NUMERIC && ls_solve(&c, &w, var)")],
    "in050-typed-le-strict": [("src/casim.c", "(oplen == 1 ? 0 : REL_EQ)", "(oplen == 3 ? REL_EQ : 0)")],   # abacus #21377
    "in050-steps": [("src/casim.c", "            if (REL(c) == 2) c->st = CASIM_BAD_ARG;", "            if (0) c->st = CASIM_BAD_ARG;")],
    "cas048-no-rationalize": [("src/casim.c", '    for (int64_t i = 1; i < n && in; i++) in = !__builtin_mul_overflow(qn, v->q, &qn);\n', '    for (int64_t i = 1; i < 1 && in; i++) in = !__builtin_mul_overflow(qn, v->q, &qn);\n')],
    "cas048-neg-odd": [("src/casim.c", '        if (!w && is_num(c, e) && v->p > 0) {\n', '        if (!w && is_num(c, e)) {\n')],
    "cas048-bound-off": [("src/casim.c", '#define RAD_QMAX 1000000\n', '#define RAD_QMAX 1000000000000000000\n')],
    "cas048-bound-strict": [("src/casim.c", '        if (__builtin_mul_overflow(t, X, &t) || t > RAD_QMAX) return false;\n', '        if (__builtin_mul_overflow(t, X, &t) || t >= RAD_QMAX) return false;\n')],
    "cas048-root-power-off": [("src/casim.c", '    for (int64_t i = 0; i < r && in; i++) in = !__builtin_mul_overflow(pr_, P, &pr_) && fits(pr_);   /* r >= 1: P fits */\n', '    (void)pr_;\n')],
    "cas048-pprime-off": [("src/casim.c", '    if (in && m < 0 && !rad_small(v->p, n)) {\n', '    if (0 && in && m < 0 && !rad_small(v->p, n)) {\n')],
    "cas048-apart-typed": [("src/casim.c", '    if (m > 0) return 0;\n', '    if (m > 0 || 1) return 0;\n')],
    "cas048-q-typed-only": [("src/casim.c", '    in = rad_small(qq, n);\n', '    in = rad_small(v->q, n);\n')],
    "cas048-p-typed-only": [("src/casim.c", '        in = rad_small(pp, n);\n', '        in = false;\n')],
    # CAS 051 (work/051-biquadratics.md §12, abacus #21697): the denest test, the printed text, the read-back, the rules
    "bq051-denest-nonsquare": [("src/casim.c", "    if (a * cc > 0) m = lq_iroot(a * cc, 2);",
                                "    if (a * cc > 0) m = (int64_t)__builtin_sqrt((double)(a * cc));")],
    "bq051-print-b-sign": [("src/casim.c", "    } else bq_tput(w, x->B, x->r, false);", "    } else bq_tput(w, -x->B, x->r, false);")],
    "bq051-print-div-dropped": [("src/casim.c", "    if (im) puts_(w, TIMES), puts_(w, \"0i1\");\n    if (x->D != 1) puts_(w, DIVIDE), put_int(w, x->D);",
                                 "    if (im) puts_(w, TIMES), puts_(w, \"0i1\");")],
    "bq051-readback-off-t-wrong": [("src/casim.c", "    if (!bq_ok(&x, f)) return false;\n", "    if (0 && !bq_ok(&x, f)) return false;\n"),
                                   ("src/casim.c", "bq_sq(e * -b - 2 * m, 4 * a, &k2, &r2, &d2)", "bq_sq(e * -b - 2 * m + 4 * a, 4 * a, &k2, &r2, &d2)")],
    "bq051-pure-power-off": [("src/casim.c", "        s->bqcx = terms > 2 || f->a[0] == 0;", "        s->bqcx = 1;")],
    "bq051-count-dropped": [("src/casim.c", "    n += s->bqcx;\n", "")],
    "bq051-imaginary-order": [("src/casim.c", "    return a->irr > BQ_I ? a->q > b->q :", "    return a->irr > BQ_I ? a->q < b->q :")],
    "bq051-y-sign": [("src/casim.c", "        else e = (A * A > B * B * r) == (A > 0) ? 1 : -1;", "        else e = (A * A > B * B * r) == (A > 0) ? -1 : 1;")],
    "bq051-guard-off-one-sign": [("src/casim.c", "    return *nr == n + 1;\n", "    return (void)n, true;\n"),
                                 ("src/casim.c", "(i & 1 ? k2 : -k2)", "k2")],
    "bq051-complex-read": [("src/casim.c", "bq_roots(rs, &nr, f, (c->nm & NM_CX) && REL(c) < 4, &ncx)", "bq_roots(rs, &nr, f, (c->nm & NM_CX), &ncx)")],
    "bq051-relation-sign": [("src/casim.c", "    else if (W->r[i].irr >= BQ_C) bq_put(w, &W->r[i]);",
                             "    else if (W->r[i].irr >= BQ_C) { iroot y_ = W->r[i]; y_.p = y_.p < 0 ? -y_.p : y_.p; bq_put(w, &y_); }")],
    # ruling 3's bound, which no input found reaches (abacus #21835's ab051-bound-off): caught by tests/incheck_check.c
    "bq051-bound-off": [("src/casim.c", "    if (!bq_sorted(rs, nr)) {", "    if (0 && !bq_sorted(rs, nr)) {")],
    "bq051-bound-zero": [("src/casim.c", "abn_add(&e, &e, &f), abn_mul(&e, &e, &k);\n        abn_sub(&d, &a->v, &b->v)",
                          "abn_add(&e, &e, &f), abn_mul(&e, &e, &k), e = abn_zero();\n        abn_sub(&d, &a->v, &b->v)")],
    "bq051-bound-im-off": [("src/casim.c", "        d = im_abs(a), f = im_abs(b), abn_sub(&d, &d, &f), d = abn_abs(&d);\n        if (abn_cmp(&d, &e) <= 0) return false;",
                            "        d = im_abs(a), f = im_abs(b), abn_sub(&d, &d, &f), d = abn_abs(&d);\n        if (0) return false;")],
    "bq051-steps-partial-page": [("src/casim.c", "    if (d < 0 && W->cx && lq_iroot(a * cc, 2) < 0) return;\n", "")],
    # CAS 052 (work/052-matrices.md §12, abacus #22226 and #22228): the sizes from operands, the work, the rule, the marks,
    # the arena given back, the refusals. The room check made a no-op is scripts/matrix-asan.sh's control: with the
    # sizes exact it never fires, so no answer shows it
    "mat052-size-limb": [("src/casim.c", "    unsigned lim = (bits + 31u) / 32u;\n    ref r;\n    if (bits > 65535u) {",
                          "    unsigned lim = (bits + 31u) / 32u - (bits > 32u);\n    ref r;\n    if (bits > 65535u) {")],
    "mat052-size-bit": [("src/casim.c", "        wzp(c, r)->cap = (uint16_t)bits;", "        wzp(c, r)->cap = (uint16_t)(bits ? bits - 1 : 0);")],
    "mat052-mul-carry": [("src/casim.c", "        if (k) w->d[i + b->n] = (uint32_t)k;\n", "")],
    "mat052-add-carry": [("src/casim.c", "        if (k) w->d[w->n++] = (uint32_t)k;\n        w->neg = a->neg;", "        w->neg = a->neg;")],
    "mat052-sub-borrow": [("src/casim.c", "        k = k < 0 ? -1 : 0;\n    }\n    wz_norm(a);", "        k = 0;\n    }\n    wz_norm(a);")],
    "mat052-div-sign": [("src/casim.c", "    w->neg = a->neg ^ b->neg;\n    wz_norm(w);\n    c->used = mark;", "    w->neg = a->neg;\n    wz_norm(w);\n    c->used = mark;")],
    "mat052-gcd-twos": [("src/casim.c", "        while (k--) wz_shl1(w, 0);", "        (void)k;")],
    "mat052-det-sign": [("src/casim.c", "    if (neg) wzp(c, e[nn - 1])->neg ^= wzp(c, e[nn - 1])->n != 0;", "    (void)neg;")],
    "mat052-det-zero-col": [("src/casim.c", "            while (i < n && !wzp(c, e[i * n + k])->n) i++;", "            i = n;")],
    "mat052-det-pivot": [("src/casim.c", "        v[nn + n + 1] = e[k * n + k];\n", "")],
    "mat052-rule-62": [("src/casim.c", "    if (wz_bits(A) > 62 || wz_bits(B) > 62) return mat_fail(c, CASIM_TOO_LONG, NULL);",
                        "    if (wz_bits(A) > 63 || wz_bits(B) > 63) return mat_fail(c, CASIM_TOO_LONG, NULL);")],
    "mat052-prod-size": [("src/casim.c", "    if (a->cc != b->r) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);\n", "")],
    "mat052-add-size": [("src/casim.c", "    if ((kind == K_BADD || kind == K_BSUB) && (a->r != b->r || a->cc != b->cc))",
                         "    if ((kind == K_BADD || kind == K_BSUB) && a->r != b->r)")],
    "mat052-div-zero": [("src/casim.c", "            if (x[1].p == 0) return mat_fail(c, CASIM_UNDEFINED, NULL);\n", "")],
    "mat052-transpose": [("src/casim.c", "            int f = i * a->cc + j, t = fn == F_MTP ? j * a->r + i : f;",
                          "            int f = i * a->cc + j, t = f;")],
    "mat052-bare-row": [("src/casim.c", "        if (row->kind != K_RVEC) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, \"[\");    /* a bare row (A225) */\n", "")],
    "mat052-big-off": [("src/casim.c", "        mat_fail(c, c->apart || mat_big(c, n) ? CASIM_TOO_LONG : CASIM_NOT_NUMERIC, NULL);\n        return false;",
                        "        mat_fail(c, c->apart ? CASIM_TOO_LONG : CASIM_NOT_NUMERIC, NULL);\n        return false;")],
    "mat052-mark-prod-one": [("src/casim.c", "    return m && v->p != 0 && !(v->p == 1 && v->q == 1);", "    return m && v->p != 0;")],
    "mat052-mark-prod-zero": [("src/casim.c", "    return m && v->p != 0 && !(v->p == 1 && v->q == 1);", "    return m && !(v->p == 1 && v->q == 1);")],
    "mat052-mark-sum-zero": [("src/casim.c", "static bool mk_sum(const rat *v, bool m)\n{\n    return m && v->p != 0;",
                              "static bool mk_sum(const rat *v, bool m)\n{\n    return m || (v->p && 0);")],
    "mat052-mark-unary": [("src/casim.c", "            w->mk |= (uint16_t)(((a->mk >> f) & 1u) << t);\n", "")],
    "mat052-mark-det1": [("src/casim.c", "        *out = m->e[0], *mk = m->mk & 1u;", "        *out = m->e[0], *mk = false;")],
    "mat052-keep-off": [("src/casim.c", "    if (v && (size_t)v * 8u > mark) {\n        const mt *m = mtp(c, v);", "    if (v && (size_t)v * 8u > mark && 0) {\n        const mt *m = mtp(c, v);")],
    "mat052-chain-neg": [("src/casim.c", "        if (x->kind == K_NEG) v = mat_run(c, F_MNEG, v);\n", "        if (x->kind == K_NEG) (void)0;\n")],   # CAS 054: through mat_run
    "mat052-chain-order": [("src/casim.c", "        for (int k = 0; k < m; k++) s = nd(c, s)->a;\n", "        for (int k = 0; k < m && k < 1; k++) s = nd(c, s)->a;\n")],
    "mat052-has-right": [("src/casim.c", "            if (x->b && mat_has(c, x->b)) return true;\n", "")],
    "mat052-pack-off": [("src/casim.c", "        if ((ok = v[0] && v[1])) wz_pack(c, mark, v, 2);", "        ok = v[0] && v[1];")],
    "mat052-drop-off": [("src/casim.c", "    *v = *val(c, n), *mk = marked(c, n);\n    mat_drop(c, mark);", "    *v = *val(c, n), *mk = marked(c, n);\n    (void)mark;")],
    "mat052-bracket-everywhere": [("src/casim.c", "        if (*t == '[' && !c->mat) refuse(c, t, 1);", "        if (0) refuse(c, t, 1);")],
    # CAS 053 (work/053-matrix-solve.md §12): the read-back off for each, then the reduction, the statuses, the form
    "mat053-readback-inverse": [("src/casim.c", "    if (fn != F_MRREF) {                    /* read back", "    if (fn == F_MLSOLVE) {                    /* read back")],
    "mat053-readback-linsolve": [("src/casim.c", "    if (fn != F_MRREF) {                    /* read back", "    if (fn == F_MINV) {                    /* read back")],
    "mat053-pivot-from-0": [("src/casim.c", "        int i = rank;\n        while (i < r && !wzp(c, e[i * w + col])->n) i++;", "        int i = 0;\n        while (i < r && !wzp(c, e[i * w + col])->n) i++;")],
    "mat053-no-swap": [("src/casim.c", "            e[rank * w + j] = e[i * w + j], e[i * w + j] = t;", "            (void)t;")],
    "mat053-div-one": [("src/casim.c", "                                                 wz_mul(c, pv[1], e[rank * w + j]), true), pv[0]);",
                        "                                                 wz_mul(c, pv[1], e[rank * w + j]), true), wz_int(c, 1));")],
    "mat053-rank-uncounted": [("src/casim.c", "        pc[rank++] = col;", "        pc[rank] = col;")],
    "mat053-unscaled": [("src/casim.c", "            e[i * w + j] = wz_mul(c, wz_int(c, x->p), wz_div(c, pv[1], wz_int(c, x->q)));",
                         "            e[i * w + j] = wz_int(c, x->p);")],
    "mat053-status-order": [("src/casim.c", "        if (rank && pc[rank - 1] >= n) return mat_fail(c, CASIM_INCONSISTENT, NULL);\n        if (rank < n) return mat_fail(c, CASIM_MANY_SOLUTIONS, NULL);",
                             "        if (rank < n) return mat_fail(c, CASIM_MANY_SOLUTIONS, NULL);\n        if (rank && pc[rank - 1] >= n) return mat_fail(c, CASIM_INCONSISTENT, NULL);")],
    "mat053-singular-off": [("src/casim.c", "    if (fn == F_MINV && pc[n - 1] != n - 1) return mat_fail(c, CASIM_SINGULAR, NULL);\n", "")],
    "mat053-identity-ones": [("src/casim.c", "mtp(c, xb)->e[i * n + i] = (rat){1, 1};", "mtp(c, xb)->e[i * n + i] = (rat){0, 1};")],
    "mat053-lsolve-size": [("src/casim.c", "(!mtp(c, xb)->r || mtp(c, xb)->r != r)", "(!mtp(c, xb)->r)")],
    "mat053-lsolve-rows": [("src/casim.c", "    or_ = fn == F_MRREF ? r : n,", "    or_ = r,")],
    "mat053-d-product": [("src/casim.c", "            wz_rat(c, wz_mul(c, d, wz_div(c, q, wz_gcd(c, d, q))), wz_int(c, 1), &dv);",
                          "            wz_rat(c, wz_mul(c, d, q), wz_int(c, 1), &dv);")],
    "mat053-one-rref": [("src/casim.c", "    m->one = fn != F_MRREF;", "    m->one = 1;")],
    "mat053-one-not-last": [("src/casim.c", "    if (m->r && m->one && !m->mk && !(c->nm & NM_DEC)) {", "    if (m->r && !m->mk && !(c->nm & NM_DEC)) {")],
    "mat053-one-under-dec": [("src/casim.c", "    if (m->r && m->one && !m->mk && !(c->nm & NM_DEC)) {", "    if (m->r && m->one && !m->mk) {")],
    "mat053-mark-off": [("src/casim.c", "    if (a->mk || (b && fn == F_MLSOLVE && b->mk))", "    if (0)")],
    "mat053-mark-b": [("src/casim.c", "    if (a->mk || (b && fn == F_MLSOLVE && b->mk))", "    if (a->mk)")],
    "mat053-pack-off": [("src/casim.c", "            pv[1] = 0;\n            wz_pack(c, base, v, nv);\n        }\n        pv[0] = e[rank * w + col];",
                         "            pv[1] = 0;\n        }\n        pv[0] = e[rank * w + col];")],
    # CAS 054 (work/054-vectors.md §11): DOT, CROSS, NORM, PROJ and the root a value carries
    "mat054-cross-sign": [("src/casim.c", "AT[9] = {0, -3, 2, 3, 0, -1, -2, 1, 0};", "AT[9] = {0, -3, 2, 3, 0, -1, -2, -1, 0};")],
    "mat054-cross-shape": [("src/casim.c", "        bool row = a->r == 1;\n        mt *s;", "        bool row = mtp(c, xb)->r == 1;\n        mt *s;")],
    "mat054-proj-shape": [("src/casim.c", "d2 = d1 ? mat_vdot(c, mat_dup(c, xb), mat_dup(c, xb), n) : 0;", "d2 = d1 ? mat_vdot(c, mat_dup(c, xb), xb, n) : 0;")],
    "mat054-proj-uu": [("src/casim.c", "d2 = d1 ? mat_vdot(c, mat_dup(c, xb), mat_dup(c, xb), n) : 0;", "d2 = d1 ? mat_vdot(c, mat_dup(c, xa), mat_dup(c, xa), n) : 0;")],
    "mat054-vec-size": [("src/casim.c", "    if (!b->r || (b->r > 1 && b->cc > 1) || b->r * b->cc != n || (fn == F_MCROSS && n != 3))",
                         "    if (!b->r || (b->r > 1 && b->cc > 1) || (fn == F_MCROSS && n != 3))")],
    "mat054-rootmul-gcd": [("src/casim.c", "    *g = gcd64(a, b);\n    if (mul64(k, a / *g, b / *g)) return true;", "    *g = 1;\n    if (mul64(k, a / *g, b / *g)) return true;")],
    "mat054-div-unrationalized": [("src/casim.c", "        rat r = {kb, 1};\n        mt *m;", "        rat r = {1, 1};\n        mt *m;")],
    "mat054-det-power": [("src/casim.c", "    for (int i = 1; i < n; i += 2)\n        if (!mul64(&g, g, k))", "    for (int i = 0; i < n; i += 2)\n        if (!mul64(&g, g, k))")],
    "mat054-inverse-k": [("src/casim.c", "!mat_root(c, v, (rat){g, ka + !ka}, k)) return 0;", "!mat_root(c, v, (rat){g, 1}, k)) return 0;")],
    "mat054-lsolve-b-root": [("src/casim.c", "kb = fn == F_MLSOLVE ? mtp(c, xb)->rad : 0, g, k;", "kb = 0, g, k;")],
    "mat054-rred-mark": [("src/casim.c", "    if (mk)\n        for (int i = 0; i < m->r * m->cc; i++)", "    if (mk && 0)\n        for (int i = 0; i < m->r * m->cc; i++)")],
    "mat054-zero-root": [("src/casim.c", "    if (mat_zero(c, v)) mtp(c, v)->rad = 0;", "    (void)mat_zero(c, v);")],
    "mat054-unlike-as-like": [("src/casim.c", "        if (ka != kb) return mat_fail(c, CASIM_UNLIKE_RADICALS, NULL);\n", "")],
    "mat054-like-refused": [("src/casim.c", "        if (ka != kb) return mat_fail(c, CASIM_UNLIKE_RADICALS, NULL);\n", "        return mat_fail(c, CASIM_UNLIKE_RADICALS, NULL);\n")],
    "mat054-unary-root": [("src/casim.c", "    if (fn != F_MDET) return mtp(c, v)->rad = k, v;", "    if (fn != F_MDET) return v;")],
    "mat054-norm-mark": [("src/casim.c", "        m->e[0] = co, m->mk = mk;", "        m->e[0] = co, m->mk = mk && 0;")],
    "mat054-rred-one": [("src/casim.c", "    if (m->rad) m->one = 0;", "    m->one = 0;")],    # abacus #22920 (1)
    "mat054-zero-operand": [("src/casim.c", "        if (ka != kb && mat_zero(c, xb)) kb = ka;\n        if (ka != kb && mat_zero(c, xa)) ka = kb;\n", "")],   # (2)
    "mat054-term-root": [("src/casim.c", "    return mul2(c, numm(c, &m->e[f], (m->mk >> f) & 1u), power(c, num(c, &k), small(c, C_HALF)));",
                          "    (void)k;\n    return numm(c, &m->e[f], (m->mk >> f) & 1u);")],
    # CAS 055's EIGENVALUES (work/055-eigenvalues.md §11): the polynomial, its text, the refusals, the angle, (c)
    "eig055-co-sign": [("src/casim.c", "!rat_make(&co[k], -s.p, q)) return false;", "!rat_make(&co[k], s.p, q)) return false;")],
    "eig055-co-div": [("src/casim.c", "if (!mul64(&q, s.q, k) ||", "if (!mul64(&q, s.q, 1) ||")],
    "eig055-trace": [("src/casim.c", "        for (int i = 0; i < d * d; i += d + 1)\n            if (!rat_add(&s, &s, &AM[i])) return false;",
                      "        for (int i = 0; i < d * d; i += d)\n            if (!rat_add(&s, &s, &AM[i])) return false;")],
    "eig055-shift": [("src/casim.c", "i % (d + 1) == 0 && !rat_add(&M[i], &M[i], &co[k - 1])", "i % (d + 1) == 1 && !rat_add(&M[i], &M[i], &co[k - 1])")],
    # A's entries read transposed is no fault: the recurrence runs on A^T throughout, and det(X·I-A^T) is A's polynomial
    "eig055-product": [("src/casim.c", "&a->e[i / d * d + t], &M[t * d + i % d]", "&a->e[i / d * d + t], &M[i % d * d + t]")],
    "eig055-text-drop": [("src/casim.c", "        if (!co[k].p) continue;\n        t[len++] = co[k].p < 0 ? '-' : '+';",
                          "        if (!co[k].p || k == 2) continue;\n        t[len++] = co[k].p < 0 ? '-' : '+';")],
    "eig055-text-sign": [("src/casim.c", "        t[len++] = co[k].p < 0 ? '-' : '+';", "        t[len++] = co[k].p < 0 && k < d ? '-' : '+';")],
    "eig055-text-den": [("src/casim.c", "            if (co[k].q != 1) memcpy(t + len, DIVIDE, 2),", "            if (0) memcpy(t + len, DIVIDE, 2),")],
    "eig055-text-one": [("src/casim.c", "(co[k].p != 1 && co[k].p != -1) || k == d)", "(co[k].p != 1 && co[k].p != -1))")],
    "eig055-not-square": [("src/casim.c", "    if (!d || d != a->cc) mat_fail(c, CASIM_SIZE_MISMATCH, NULL);", "    if (!d) mat_fail(c, CASIM_SIZE_MISMATCH, NULL);")],
    "eig055-rooted": [("src/casim.c", "    else if (a->rad) mat_fail(c, CASIM_NOT_NUMERIC, NULL);", "    else if (0) mat_fail(c, CASIM_NOT_NUMERIC, NULL);")],
    "eig055-around": [("src/casim.c", "if (x->id == F_MEIG) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, MAT_EIG);", "if (x->id == F_MEIG) return mat_fail(c, CASIM_SYNTAX, NULL);")],
    "eig055-overflow": [("src/casim.c", "else if (!mat_charpoly(c, a, co) && c->st == CASIM_OK) mat_fail(c, CASIM_TOO_LONG, NULL);",
                         "else if (!mat_charpoly(c, a, co) && c->st == CASIM_OK) mat_fail(c, CASIM_NO_ROOM, NULL);")],
    "eig055-cx": [("src/casim.c", "(c->rtl ? SF_RTL : 0) | (angle & ANGLE_CX ? SF_CX : 0));\n    o = st", "(c->rtl ? SF_RTL : 0));\n    o = st")],
    "eig055-angle": [("src/casim.c", "    c.mat_angle = angle;\n", "    c.mat_angle = angle & ~ANGLE_BITS;\n")],
    "eig055-model33": [("src/casim.c", "rq->model == CASIM_MODEL_33 ? angle & ~ANGLE_CX : angle,", "angle,")],
    "eig055-c-off": [("src/casim.c", "    if (o && o + (size_t)len + 4 <= 191 &&", "    if (0 && o + (size_t)len + 4 <= 191 &&")],
    "eig055-c-cap": [("src/casim.c", " <= 191 && o + (size_t)len + 4 < cap)", " <= 191)")],
    "eig055-c-solved": [("src/casim.c", "    o = st == CASIM_OK && strncmp(out, \"PARTIAL\", 7) == 0 ? strlen(out) : 0;", "    o = st == CASIM_OK ? strlen(out) : 0;")],
    # CAS 056's EIGENVECTORS (work/056-eigenvectors.md §11): Q(√s)'s arithmetic, the reduction, the reduced basis, the
    # pages, the page forms, the plain line, the refusals and the settings. Left out as equivalent: the check before a
    # page prints turned off (it changes nothing a right build prints), DEGREE as n (a root of degree 3 or 4 comes only
    # from a polynomial solve leaves whole, CAS 041's x^n = c or CAS 051's quartic, so its degree is n), a free vector
    # given e0 when column 0 is free (e0 is then in the null space, and the reduced basis is the same), and an unmatched
    # root taken as the last (no page 0 has both kinds of root)
    "eig056-mul-s": [("src/casim.c", "!rat_mul(&b, &x->w, &y->w) || !rat_make(&k, s, 1) ||", "!rat_mul(&b, &x->w, &y->w) || !rat_make(&k, ((void)s, 1), 1) ||")],
    "eig056-mul-cross": [("src/casim.c", "!rat_mul(&a, &x->u, &y->w) || !rat_mul(&b, &x->w, &y->u) || !rat_add(&o.w, &a, &b))",
                          "!rat_mul(&a, &x->u, &y->w) || !rat_mul(&b, &x->w, &y->w) || !rat_add(&o.w, &a, &b))")],
    "eig056-inv-conj": [("src/casim.c", "    r->w.p = -r->w.p;\n    return true;", "    return true;")],
    "eig056-sub-w": [("src/casim.c", "    a.p = -a.p, b.p = -b.p;\n    return rat_add(&r->u, &x->u, &a)", "    a.p = -a.p;\n    return rat_add(&r->u, &x->u, &a)")],
    "eig056-rref-scale": [("src/casim.c", "            if (!qs_mul(&M[np * cols + j], &M[np * cols + j], &k, sq)) return -1;",
                           "            if (j > col && !qs_mul(&M[np * cols + j], &M[np * cols + j], &k, sq)) return -1;")],
    "eig056-rref-rows": [("src/casim.c", "            if (i == np || qs_zero(&M[i * cols + col])) continue;", "            if (i <= np || qs_zero(&M[i * cols + col])) continue;")],
    "eig056-null-sign": [("src/casim.c", "            *y = M[t * d + j], y->u.p = -y->u.p, y->w.p = -y->w.p;", "            *y = M[t * d + j], y->u.p = -y->u.p;")],
    "eig056-free-unit": [("src/casim.c", "rat_int(&V[g * d + i].u, i == j)", "rat_int(&V[g * d + i].u, i == j && g == 0)")],
    "eig056-unreduced": [("src/casim.c", "    if ((np = qs_rref(V, g, d, sq, piv)) < 0) goto big;\n    if (np != g)", "    if ((np = g) < 0) goto big;\n    if (np != g)")],
    "eig056-lam-w": [("src/casim.c", "!rat_make(&lam.w, rs[e].B, rs[e].D)) goto big;", "!rat_make(&lam.w, rs[e].B, 2 * rs[e].D)) goto big;")],
    "eig056-diag": [("src/casim.c", "        if (i % (d + 1) == 0 && !qs_sub(&M[i], &M[i], &lam)) goto big;", "        if (i % d == 0 && !qs_sub(&M[i], &M[i], &lam)) goto big;")],
    "eig056-entry-den": [("src/casim.c", "    y.A = P / g, y.B = Q / g, y.D = S / g;", "    y.A = P / g, y.B = Q / g, y.D = 1;")],
    "eig056-entry-rational": [("src/casim.c", "        y.irr = 0, y.p = x->u.p, y.q = x->u.q;", "        y.irr = 0, y.p = x->u.p, y.q = 1;")],
    "eig056-count": [("src/casim.c", "    puts_(&w, \", \"), put_int(&w, g), puts_(&w, g > 1 ?", "    puts_(&w, \", \"), put_int(&w, d - np + (g > 1)), puts_(&w, g > 1 ?")],
    "eig056-plural": [("src/casim.c", "puts_(&w, g > 1 ? \" VECTORS: \" : \" VECTOR: \");", "puts_(&w, \" VECTORS: \");")],
    "eig056-row": [("src/casim.c", "            puts_(&w, i ? \",[\" : \"[\");\n            if (!qs_put(&w, &y[i], &rs[e])) goto big;\n            puts_(&w, \"]\");",
                    "            puts_(&w, i ? \",\" : \"[\");\n            if (!qs_put(&w, &y[i], &rs[e])) goto big;\n            if (i == d - 1) puts_(&w, \"]\");")],
    "eig056-match": [("src/casim.c", "        if (strcmp(out + 2, R) == 0) break;", "        if (strncmp(out + 2, R, 1) == 0) break;")],
    "eig056-cx": [("src/casim.c", "    (void)fac_roots(s, rs, &nr, (c->mat_angle & ANGLE_CX) != 0);", "    (void)fac_roots(s, rs, &nr, false);")],
    "eig056-degree": [("src/casim.c", "    puts_(&w, \", NO VECTOR: DEGREE \"), put_int(&w, f.n);", "    puts_(&w, \", NO VECTOR: DEGREE \"), put_int(&w, 3);")],
    "eig056-pages": [("src/casim.c", "    *count = 1 + m;", "    *count = 1 + (m > 0);")],
    "eig056-root-cut": [("src/casim.c", "        r[strcspn(r, \";\")] = '\\0';", "        r[strcspn(r, \" ;\")] = '\\0';")],
    "eig056-join": [("src/casim.c", "            if (k) memcpy(out + o, \" | \", 3), o += 3;", "            if (k) memcpy(out + o, \" / \", 3), o += 3;")],
    "eig056-plain-191": [("src/casim.c", "    size_t o = 0, lim = cap < SLOT ? cap : SLOT;\n    casim_status st = cap ? CASIM_OK : CASIM_TOO_LONG;",
                          "    size_t o = 0, lim = cap;\n    casim_status st = cap ? CASIM_OK : CASIM_TOO_LONG;")],
    "eig056-rule": [("src/casim.c", "    info->rule = k > 0 ? CASIM_RULE_EIGENVECTOR : CASIM_RULE_ANSWER;", "    info->rule = CASIM_RULE_ANSWER;")],
    "eig056-model33": [("src/casim.c", "    st = eigv_page(rq->eqn, rq->model == CASIM_MODEL_33 ? rq->angle & ~ANGLE_CX : rq->angle,", "    st = eigv_page(rq->eqn, rq->angle,")],
    "eig056-around": [("src/casim.c", "        if (x->id == F_MEVEC) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, MAT_EVEC);", "        if (x->id == F_MEVEC) return mat_fail(c, CASIM_SYNTAX, NULL);")],
    "eig056-other-text": [("src/casim.c", "        if (c.st == CASIM_OK && (nd(&c, n)->kind != K_RFN || nd(&c, n)->id != F_MEVEC)) return CASIM_BAD_ARG;",
                           "        if (c.st == CASIM_OK && nd(&c, n)->kind != K_RFN) return CASIM_BAD_ARG;")],
    # CAS 057 (work/057-equations.md §10, abacus #25092 (d)): the equations pw refuses. A candidate kept unchecked; the
    # sign rule's cross term; a sign read from digits alone (no exact zero, no bound); a typed condition skipped, or
    # never collected; the divisors' gcd skipped; an exponential's step; a t0 < 0 accepted (EXP's t0 of 0 has no
    # mutant: the kernel divides out t's lowest power and canon folds a typed 0, so no t0 of exactly 0 reaches kn_back;
    # a trap there never fired in 6,035 equations at two arenas, and its test stays as a guard); the rational log off
    # by one; the order from digits; the complex bit read beyond the rational shape; a relation let in; steps' mark; a
    # letter row skipped; the letters' sign test; a power not a multiple of n read as one; the depth guard; the log
    # sum's constant; two bases' log; the rational shape's own path; EVERY X; the arena's NO_ROOM read as UNDECIDED
    "eq057-kept-unchecked": [("src/casim.c", "        if (s == 0) {\n            if (o == eq_rs(c, W))",
                              "        if (s == 0 || s == 1 || s == -1) {\n            if (o == eq_rs(c, W))")],
    "eq057-cross-term": [("src/casim.c", "            sa = s > 1 ? s : sa * s;\n", "            sa = s > 1 ? s : sa;\n")],
    "eq057-sign-digits": [("src/casim.c", "    if (div_poly(f, m, &q)) return 0;\n    s = abn_of(", "    (void)q, (void)m;\n    s = abn_of("),
                          ("src/casim.c", "    if (abn_cmp(&k, &M) <= 0) return 2;\n    return abn_is_negative(&s)",
                           "    if (abn_is_zero(&k)) return 0;\n    return abn_is_negative(&s)")],
    "eq057-conds-off": [("src/casim.c", "            if (s) W->x[m] = W->x[i], eq_rs(c, W)[m++] = eq_rs(c, W)[i];",
                         "            if (s || 1) W->x[m] = W->x[i], eq_rs(c, W)[m++] = eq_rs(c, W)[i];")],
    "eq057-dom-off": [("src/casim.c", "                    Q->u[Q->n] = D.u[j], Q->k[Q->n++] = D.k[j];", "                    (void)0;")],
    "eq057-gcd-off": [("src/casim.c", "        while (f.n >= 1 && t->p[0].n >= 1) {\n            if (!int_gcd(&f, &t->p[0]",
                       "        while (0 && f.n >= 1 && t->p[0].n >= 1) {\n            if (!int_gcd(&f, &t->p[0]")],
    "eq057-expo-step": [("src/casim.c", "cls == KN_EXPO ? mul2(c, num(c, g), u) : u, ib_neg(c, v)", "cls == KN_EXPO ? u : u, ib_neg(c, v)")],
    "eq057-neg-taken": [("src/casim.c", "            if (s < 0 || (s == 0 && strict)) return W->letters", "            if (s == 0 && strict) return W->letters")],
    "eq057-log-off-by-one": [("src/casim.c", "rat_make(&q, jt, jb) && rat_mul(&q, &q, &e))", "rat_make(&q, jt + 1, jb) && rat_mul(&q, &q, &e))")],
    "eq057-order-digits": [("src/casim.c", ": in_cmp(V, j - 1, j);\n}",
                            ": abn_cmp(&V->r[j - 1].v, &V->r[j].v);\n}")],
    "eq057-bit-beyond": [("src/casim.c", "    f->n += fac_roots(s, out, nr, W->cx);", "    f->n += fac_roots(s, out, nr, (c->nm & NM_CX) != 0);")],
    "eq057-relation-in": [("src/casim.c", "CASIM_NOT_NUMERIC) && REL(&c) < 4 && eq_run(&c, &w, var, mark))", "CASIM_NOT_NUMERIC) && eq_run(&c, &w, var, mark))")],
    "eq057-steps-mark": [("src/casim.c", "((rat *)(void *)nd(&c, cr))->q == -1) return CASIM_BAD_ARG;", "((rat *)(void *)nd(&c, cr))->q == -2) return CASIM_BAD_ARG;")],
    "eq057-mark-early": [("src/casim.c", "        ((rat *)(void *)nd(&c, 2))->q = -1;     /* show steps: no page (BAD_ARG), after CAS 038's tail marked q 0 */",
                          "        ((rat *)(void *)nd(&c, 2))->q = ((rat *)(void *)nd(&c, 2))->q ? -1 : 0;")],
    "eq057-letter-row": [("src/casim.c", "            if (eq_lsgn(c, t) < (strict ? 2 : 1)) cd_note(", "            if (0) cd_note(")],
    "eq057-lsgn-all": [("src/casim.c", "    if (td_pos(c, m)) return 2;\n", "    if (td_pos(c, m) || m) return 2;\n")],
    "eq057-froot-any": [("src/casim.c", "val(c, y->b)->q == 1 && val(c, y->b)->p % n == 0) {", "val(c, y->b)->q == 1) {")],
    "eq057-depth-2": [("src/casim.c", "W->depth >= 6 || !enter(c)", "W->depth >= 2 || !enter(c)")],
    "eq057-logsum-k": [("src/casim.c", "        K = ib_canon(c, mul2(c, K, ir_rat(c, -L, 1)));", "        K = ib_canon(c, mul2(c, K, ir_rat(c, L, 1)));")],
    "eq057-twobase-log": [("src/casim.c", "ib_neg(c, mul2(c, Z->K[two].u, l2))), fn(c, F_LN, q)));", "ib_neg(c, mul2(c, Z->K[two].u, l2))), ib_neg(c, fn(c, F_LN, q))));")],
    "eq057-plain-off": [("src/casim.c", "        if (!is_k(c, e, 0, 1) && eq_rational(c, e, var) && eq_plain(c, W, Q, e, base)) return true;",
                         "        if (0 && eq_plain(c, W, Q, e, base)) return true;")],
    "eq057-room-undecided": [("src/casim.c", "            c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st;    /* no place in the order, or surely not 0 */",
                              "            c->st = CASIM_UNDECIDED;    /* no place in the order, or surely not 0 */")],
    # after abacus's verdict on 337d1c1 (#25175): an identity cleared to 0, a coefficient that cancels, A × t^k = 0 with A
    # 0 in disguise, a number factor of a product, a function to a fractional power, CAS 040's rows filtered again,
    # lq_froot's room, the work space before canon
    "eq057-identity-plain": [("src/casim.c", "    if (!eq_clear(c, &f) || ipz(&f)) return false;", "    if (!eq_clear(c, &f)) return false;")],
    "eq057-cancel-coef": [("src/casim.c", "            if (is_k(c, Z->d[i], 0, 1)) {", "            if (0) {")],
    "eq057-a-unchecked": [("src/casim.c", "            int s = !any_letter(c, A) ? eq_sgn(c, A)", "            int s = !any_letter(c, A) ? 1")],
    "eq057-factor-unchecked": [("src/casim.c", "? 1 : eq_sgn(c, list(c, nd(c, e)->a)[i]);", "? 1 : 1;")],
    "eq057-fn-root": [("src/casim.c", "        if (K->k.q != 1 && x->id != F_EXP && x->id != F_ALOG) return K->cls = KN_ROOT, K->u = f, true;",
                       "        if (0) return K->cls = KN_ROOT, K->u = f, true;")],
    "eq057-rows-filtered": [("src/casim.c", "        if (c->st != CASIM_OK || kd == 'a' || kd == 'h') return c->st != CASIM_OK;\n",
                             "        if (c->st != CASIM_OK || kd == 'a' || kd == 'h') return c->st != CASIM_OK;\n        if ((kd == '>' || kd == 'g') && td_pos(c, u)) continue;\n")],
    "eq057-froot-room": [("src/casim.c", "        if (!m && c->st == CASIM_OK) m = lq_froot(c, nD, 2);",
                          "        if (!m && c->st == CASIM_OK) m = lq_froot(c, expand_fully(c, ib_neg(c, D)), 2);")],
    "eq057-grab-first": [("src/casim.c", "    e = canon(c, n);                                    /* its refusal (TAN(π÷2)) before the work space is taken */",
                          "    if (!grab(c, 2048)) goto no;\n    e = canon(c, n);")],
    # round 2 (abacus #25194): kernels that cancel to a number, and CAS 057's own rows left out where they always hold
    "eq057-cancel-kernel": [("src/casim.c", "        if (Z->K[i].cls == KN_EXPO && !contains(c, Z->K[i].u, W->var)) {", "        if (0) {")],
    "eq057-const-sign": [("src/casim.c", "        return s || (!W->letters && (W->ident = true));", "        return !W->letters && (W->ident = true);")],
    "eq057-rows-kept": [("src/casim.c", "W->typed = n, W->S.eq57 = true, Q", "W->typed = n, W->S.eq57 = false, Q")],
    "eq057-every-off": [("src/casim.c", "    if (ipz(&f)) return tw_is0(E) ? (W->ident = true) : false;", "    if (ipz(&f)) return false;")],
    # CAS 058 (work/058-status.md): the depth guard's NO_ROOM written over with UNDECIDED again, in put_ineq (reached by
    # tests/incheck_check.c's mode 4 alone) and in taylor_hole's two writes (work/058-examples.txt's rows)
    "st058-ineq-overwrite": [("src/casim.c", "                c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;    /* the depth guard's NO_ROOM stays */", "                c->st = CASIM_UNDECIDED;    /* the depth guard's NO_ROOM stays */")],
    "st058-hole-overwrite": [("src/casim.c", "    if (unk && !h && c->st == CASIM_OK) c->st = CASIM_UNDECIDED;\n", "    if (unk && !h) c->st = CASIM_UNDECIDED;\n")],
    "st058-tan-overwrite": [("src/casim.c", "            if (!h && !any_letter(c, u) && !const_sign(c, u)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;", "            if (!h && !any_letter(c, u) && !const_sign(c, u)) c->st = CASIM_UNDECIDED;")],
    "nr059-sign-steps": [("src/casim.c", '            if (!(wzp(c, b[nb])->neg && steps & 1))', '            if (!(wzp(c, b[nb])->neg))')],
    "nr059-gcd-const": [("src/casim.c", "            g = wz_gcd(c, p[0], p[np]);                                 /* |gcd|, a constant's too */\n            for (int i = 1; i < np; i++) g = wz_gcd(c, g, p[i]);", "            g = p[0];                                 /* |gcd|, a constant's too */\n            for (int i = 1; i <= np; i++) g = wz_gcd(c, g, p[i]);")],
    "nr059-count-ends": [("src/casim.c", '        if (nb == 0) {\n            n = dn;', '        if (nb == 0) {\n            n = -dn;')],
    "nr059-status-kept": [("src/casim.c", '    c->st = CASIM_OK, c->starved = starved, c->used = mark;', '    (void)starved, c->used = mark;')],
    "nr059-arena-kept": [("src/casim.c", '    c->st = CASIM_OK, c->starved = starved, c->used = mark;', '    c->st = CASIM_OK, c->starved = starved, (void)mark;')],
    "nr059-tower-any": [("src/casim.c", '    real = (!(c->nm & NM_CX) || (was && !W->cx)) && f.n >= 4 && !(f.n & 1) ? ip_nreal(c, &f, false) : -1;', '    real = f.n >= 4 && !(f.n & 1) ? ip_nreal(c, &f, false) : -1;')],
    "nr059-kern-any": [("src/casim.c", '            real = ((cls == KN_ROOT && !W->cx) || cls == KN_ABS) && f.n >= 4', '            real = f.n >= 4')],
    "nr060-put-gone": [("src/casim.c", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;", "    if (0 && f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;")],
    "nr060-put-cx": [("src/casim.c", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;", "    if (f->n >= 4 && !(f->n & 1) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;")],
    "nr060-put-rel": [("src/casim.c", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;")],
    "nr060-put-cplx": [("src/casim.c", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        f->n = 0;")],
    "nr060-put-zero": [("src/casim.c", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) <= 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;")],
    "nr060-put-deg": [("src/casim.c", "    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;", "    if (f->n >= 6 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)\n        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;")],
    "nr060-tower-was": [("src/casim.c", '    real = (!(c->nm & NM_CX) || (was && !W->cx)) && f.n >= 4', '    real = (was && !W->cx) && f.n >= 4')],
    "nr060-kern-cx": [("src/casim.c", ' || cls == KN_ABS) && !(c->nm & NM_CX) && f.n >= 3)', ' || cls == KN_ABS) && f.n >= 3)')],
    "nr060-kern-expo": [("src/casim.c", '            if ((cls == KN_EXPO || cls == KN_ROOT || cls == KN_ABS)', '            if ((0 || cls == KN_ROOT || cls == KN_ABS)')],
    # CAS 061 (work/061-status.md): an exponential's P(t) counted for its roots in (0, ∞), at any degree from 3
    "nr061-all": [("src/casim.c", '                real = ip_nreal(c, &f, true);', '                real = ip_nreal(c, &f, false);')],
    "nr061-deg4": [("src/casim.c", ') && !(c->nm & NM_CX) && f.n >= 3)\n                real = ip_nreal(c, &f, true);   /* CAS 061', ') && !(c->nm & NM_CX) && f.n >= 4)\n                real = ip_nreal(c, &f, true);   /* CAS 061')],
    "nr061-even": [("src/casim.c", ') && !(c->nm & NM_CX) && f.n >= 3)\n                real = ip_nreal(c, &f, true);   /* CAS 061', ') && !(c->nm & NM_CX) && f.n >= 3 && !(f.n & 1))\n                real = ip_nreal(c, &f, true);   /* CAS 061')],
    "nr061-v0-same": [("src/casim.c", '            dz += s0 && z != s0, s0 = z;', '            dz += s0 && z == s0, s0 = z;')],
    "nr061-no-tally0": [("src/casim.c", '        if (wzp(c, p[0])->n) {                                          /* its sign at 0 */', '        if (0) {')],
    "nr061-pos-neg": [("src/casim.c", '    if (pos && n >= 0) n = dz;', '    if (pos && n >= 0) n -= dz;')],
    "nr061-pos-fail": [("src/casim.c", '    if (pos && n >= 0) n = dz;', '    if (pos) n = dz;')],
    "nr061-strip": [("src/casim.c", '    if (pos) while (m < f->n && !f->a[m]) m++;\n', '')],
    # CAS 062 (work/062-status.md): complex answers on LN, LOG and SQRT lines under the bit, on the principal branch
    "cx062-j-mirror": [("src/casim.c", '    if (sa < 0 && sb < 0) return -(ip > 0 || (ip == 0 && rp < 0));', '    if (sa < 0 && sb < 0) return -(ip > 0);')],
    "cx062-j-pipi": [("src/casim.c", '    if (pa && pb) return 1;', '    if (pa && pb) return 0;')],
    "cx062-j-pi-half": [("src/casim.c", '    if (pa) return sb > 0;', '    if (pa) return 0;')],
    "cx062-pow-carry": [("src/casim.c", '            kb = 2 * kb + j, a = t;', '            kb = 2 * kb, a = t;')],
    "cx062-neg-pi": [("src/casim.c", '                    if (!wz_sg(c, v.im) && wz_sg(c, v.re) < 0) k += w;\n', '')],
    "cx062-log-real-neg": [("src/casim.c", '                if (s < 0) neg += w;\n', '')],
    "cx062-log-zero": [("src/casim.c", '            if (!wz_sg(c, v.re) && !wz_sg(c, v.im)) ok = 0;', '            if (0) ok = 0;')],
    "cx062-log-k": [("src/casim.c", '        if (ok == 1 && (x.irr == 2 ? k : neg) != 0) ok = 0;', '        if (ok == 1 && x.irr != 2 && neg != 0) ok = 0;')],
    "cx062-cxat-any": [("src/casim.c", '    s = wz_sg(c, v.re) || wz_sg(c, v.im);\n    c->used = mark;\n    return s;', '    s = 1;\n    c->used = mark;\n    return s;')],
    "cx062-cxk-gt": [("src/casim.c", "Q->k[m++] = Q->k[j] == '>' ? '!' : Q->k[j];", 'Q->k[m++] = Q->k[j];')],
    "cx062-cxk-keep-g": [("src/casim.c", "        if (Q->k[j] != 'g') Q->u[m] = Q->u[j]", '        if (1) Q->u[m] = Q->u[j]')],
    "cx062-twcx-any": [("src/casim.c", '            s = (re == 0 && im == 0) || re > 0 || (re == 0 && im > 0) ? 0 : 1;', '            s = (re == 0 && im == 0) || re > 0 || (re == 0 && im > 0) ? 0 : 0;')],
    "cx062-twcx-im": [("src/casim.c", '            s = (re == 0 && im == 0) || re > 0 || (re == 0 && im > 0) ? 0 : 1;', '            s = (re == 0 && im == 0) || re > 0 || (re == 0 && im < 0) ? 0 : 1;')],
    "cx062-twcx-lev2": [("src/casim.c", '        else s = cx_eq(c, a, (cxv){wz_add(c, wz_int(c, 0), b.re, true), wz_add(c, wz_int(c, 0), b.im, true)}) ? 0 : 4;', '        else s = 4;')],
    "cx062-sg-keep": [("src/casim.c", '    int s = eq_sg1(c, W, g, i);\n    if (c->st == CASIM_OK) c->used = mark;', '    int s = eq_sg1(c, W, g, i);\n    (void)mark;')],
    # CAS 069: a root where a conjugate brought in is 0, read in the typed text
    "cx069-pole-drop": [("src/casim.c", '        return s == 5 || s % 2 == 0 ? 5 : 3;', '        return 3;')],
    "cx069-pole-text": [("src/casim.c", '        return s == 5 || s % 2 == 0 ? 5 : 3;', '        return 5;')],
    "cx069-pole-room": [("src/casim.c", '        if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK, c->starved = was, s = 2;       /* N too large: the text */\n', '        (void)was;\n')],
    "cx069-tower-drop": [("src/casim.c", '        if (s == 5 && (s = eq_typed(c, W, e, &o[i])) == 4) W->left += o[i].mult;\n', '        (void)e;\n')],
    "cx069-shared-check": [("src/casim.c", "x->irr == 3 ? 5 : eq_twmn(c, W, E, 0, x);", "0;")],
    "cx069-shared-p4": [("src/casim.c", '    memset(E, 0, 4 * sizeof(ipoly)), E->p[0] = G->k; ', '    memset(E, 0, sizeof *E), E->p[4].a[0] = 1, E->p[0] = G->k; ')],
    "cx069-shared-text": [("src/casim.c", '        if (s == 5) s = eq_typed(c, W, e, x); ', '        if (s == 5) s = 0; ')],
    "cx069-neg-n": [("src/casim.c", '    if (!neg) sr = 1; ', '    ')],
    "cx069-cx-p4": [("src/casim.c", 's = r > 1 || i > 1 ? 4 : r || i ? s : 5;', 's = r > 1 || i > 1 ? 4 : s;')],
    "cx069-cx-drop": [("src/casim.c", 's = r > 1 || i > 1 ? 4 : r || i ? s : 5;', 's = r > 1 || i > 1 ? 4 : r || i ? s : 1;')],
    "cx069-cond-5": [("src/casim.c", '        if (s != 5 && (s != 3 || !cx)) return', '        if (s != 3 || !cx) return')],
    "cx069-log-5": [("src/casim.c", '        if (s != 5) return s > 1 ? 2 : s;', '        return s > 1 ? 2 : s;')],
    "cx069-no-value": [("src/casim.c", 'return c->st = CASIM_OK, 4;', 'return c->st = CASIM_OK, 3;')],
    "cx069-not-real-word": [("src/casim.c", '    return s == 2 && eq_nreal(c, v) ? 3 : s;', '    abn w;\n    return s == 2 && (const_val(c, v, &w) == CV_NOTREAL || (s == 9 && eq_nreal(c, v))) ? 3 : s;')],
    "cx069-not-real-never": [("src/casim.c", '    return s == 2 && eq_nreal(c, v) ? 3 : s;', '    return s == 9 && eq_nreal(c, v) ? 3 : s;')],
    "cx069-not-real-ln": [("src/casim.c", 'x->id == F_LN || x->id == F_LOG : !eq_whole(c, x->b)) && eq_neg(c, x->a);', 'false : !eq_whole(c, x->b)) && eq_neg(c, x->a);')],
    "cx069-not-real-whole": [("src/casim.c", 'x->id == F_LN || x->id == F_LOG : !eq_whole(c, x->b)) && eq_neg(c, x->a);', 'x->id == F_LN || x->id == F_LOG : true) && eq_neg(c, x->a);')],
    "cx069-not-real-exp": [("src/casim.c", ' || (nd(c, v)->kind == K_POW && eq_nreal(c, nd(c, v)->b))', '')],
    "cx069-not-real-parts": [("src/casim.c", 'i < x->n && !r; i++) r = eq_nreal', 'i < 0 && !r; i++) r = eq_nreal')],
    "cx069-typed-undecided": [("src/casim.c", '    if (s < 3) return s < 0 ? 1 : s;\n', '    if (s < 3) return s != 0;\n')],
    "cx069-typed-bit": [("src/casim.c", '    if (s == 4 || !(W->cxb & 1)) return 1; ', '    return 1; ')],
    "cx069-typed-left": [("src/casim.c", '        if (s == 5 && (s = eq_typed(c, W, e, &o[i])) == 4) W->left += o[i].mult;\n', '        if (s == 5) s = eq_typed(c, W, e, &o[i]);\n')],
    "cx069-shared-cube": [("src/casim.c", ' : E->p[4].n < 1 ? 0 : x->irr == 3 ? 5 : ', ' : ')],
    "cx069-shared-cube-text": [("src/casim.c", ' : x->irr == 3 ? 5 : eq_twmn(c, W, E, 0, x);', ' : eq_twmn(c, W, E, 0, x);')],
    "cx069-neg-times": [("src/casim.c", 'return (k && is_num(c, k[0]) && val(c, k[0])->p < 0 && td_pos(c, k[1])) || lm_sgn', '(void)k;\n    return lm_sgn')],
    "cx069-neg-sign": [("src/casim.c", "val(c, k[0])->p < 0 && td_pos(c, k[1])", "td_pos(c, k[1])")],
    "cx069-neg-bound": [("src/casim.c", "&& td_pos(c, k[1])) || lm_sgn(c, v) == -1;", "&& td_pos(c, k[1]));")],
    "cx069-pair-zero": [("src/casim.c", ' s = k == 0 ? 1 : k > 1 ? 2 : s;', ' s = k > 1 ? 2 : s;')],
    "cx069-pair-open": [("src/casim.c", ' s = k == 0 ? 1 : k > 1 ? 2 : s;', ' s = k == 0 ? 1 : s;')],
    "cx069-pair-keep": [("src/casim.c", 's = k == 0 && s ? 5 : k; ', 's = k; ')],
    "cx069-pair-power": [("src/casim.c", '(pw && m * m > 1)) && s != 1', '(pw && m * m > 9)) && s != 1')],
    "cx069-pair-turn": [("src/casim.c", '    if (m < 0) t = n, n = d, d = t;\n    if (in', '    if (in')],
    "cx069-pair-root-in": [("src/casim.c", '    if (in || o->kind == K_POW || o->kind == K_FN) s = tw_pair', '    if (in || pw) s = tw_pair')],
    "cx069-pair-root-open": [("src/casim.c", '        s = s ? 2 : 0;\n', '        s = 0;\n')],
    "cx069-pair-root-whole": [("src/casim.c", '        if (m < 0) {                                     /* u^(-1÷2)', '        if (m < 0 && false) {                                     /* u^(-1÷2)')],
    "cx069-pair-root-power": [("src/casim.c", '            e.p = -m, r = power', '            e.p = 1, r = power')],
    "cx069-pair-divisor": [("src/casim.c", '    if (m < 0 && ok && s != 1 && s != 5) k = eq_twmn', '    if (m < 0 && pw && ok && s != 1 && s != 5) k = eq_twmn')],
    "cx069-sign-level": [("src/casim.c", '    while (lev && ipz(&a->p[lev]) && (lev == 1 || ipz(&a->p[3]))) lev--; ', '    ')],
    "cx069-sign-level-3": [("src/casim.c", '    while (lev && ipz(&a->p[lev]) && (lev == 1 || ipz(&a->p[3]))) lev--; ', '    while (lev && ipz(&a->p[lev])) lev--; ')],
    "cx069-sign-room": [("src/casim.c", '    if (sa > 1) goto end;\n', '    if (sa > 1) return sa;\n')],
    "cx069-pair-rest": [("src/casim.c", "            k = tw_pair(c, W, list(c, o->a)[i], t, q, x), s = k ? k : s, ok = s != 5;", "            k = tw_pair(c, W, list(c, o->a)[i], t, q, x), s = k == 5 ? k : s, ok = s != 5;")],
    "cx069-pair-off": [("src/casim.c", '    if (n && d && (s = tw_pair(c, W, e, n, d, x)) != 1 && s != 5) {', '    if (false && n && d && (s = tw_pair(c, W, e, n, d, x)) != 1 && s != 5) {')],
    "cx069-pair-count": [("src/casim.c", '        if (W->left != l) s = 5;\n    }\n    W->left = l;\n', '        (void)l;\n    }\n')],
    "cx069-pair-room": [("src/casim.c", '    if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK, c->starved = was, s = 5;\n    c->used = mark;\n    if (s != 2', '    (void)was;\n    c->used = mark;\n    if (s != 2')],
    "cx069-cond-typed": [("src/casim.c", "        if (s == 5 && (k == '!' || k == 'n')) s = eq_typed(c, W, g, x);         /* CAS 069 */\n", '')],
    "cx069-cx-surd": [("src/casim.c", 'i = ipz(&E->p[1]) && ipz(&E->p[3]) ? lev : 1; ', 'i = 1; ')],
    # CAS 070: the sign of a radicand that holds no letter
    "cx070-none-off": [("src/casim.c", 'int s = any_letter(c, r) || (c->nm & NM_CX && !is_num(c, r)) ? 1', 'int s = !is_num(c, r) ? 1')],
    "cx070-none-bit": [("src/casim.c", 'any_letter(c, r) || (c->nm & NM_CX && !is_num(c, r)) ? 1', 'any_letter(c, r) ? 1')],
    "cx070-none-hidden": [("src/casim.c", '    if (s == 2) return 2;\n    if (s >= 0 ||', '    if (s == 2) return 0;\n    if (s >= 0 ||')],
    "cx070-none-odd": [("src/casim.c", '    if (s >= 0 || n & 1) return 0;', '    (void)n;\n    if (s >= 0) return 0;')],
    "cx070-none-row": [("src/casim.c", '    if (!ls_note(c, S, &Dc, var, 0) || !lq_consts(c, var) || !lq_witness(c, S)) return 2;', '    if (!ls_note(c, &(cdset){0}, &Dc, var, 0) || !lq_consts(c, var) || !lq_witness(c, S)) return 2;')],
    "cx070-pow-refuse": [("src/casim.c", '        if (no) return no == 1;', '        if (no == 1) return true;')],
    "cx070-quad-refuse": [("src/casim.c", '&S)) != 0) return nx == 1;   /* ruling 4', '&S)) == 1) return true;   /* ruling 4')],
    "cx070-odd-inside": [("src/casim.c", 'return lm_sgn(c, r) >= 0 ? 0 :', 'return lm_sgn(c, r) >= -1 ? 0 :')],
    "cx070-odd-letter": [("src/casim.c", 'return lm_sgn(c, r) >= 0 ? 0 :', 'return lm_sgn(c, r) == 1 ? 0 :')],
    # CAS 071: an int64 as a decimal, in three parts
    "abn071-two-parts": [("src/casim.c", "abn r = abn_from_int((int32_t)(v / 1000000000 / 1000000000)), g", "abn r = abn_from_int(0), g"),
                         ("src/casim.c", "(int32_t)(v / 1000000000 % 1000000000)", "(int32_t)(v / 1000000000)")],
    "abn071-high-off": [("src/casim.c", "abn r = abn_from_int((int32_t)(v / 1000000000 / 1000000000)), g", "abn r = abn_from_int(0), g")],
    "abn071-mid-off": [("src/casim.c", "(int32_t)(v / 1000000000 % 1000000000)", "0")],
    "abn071-low-off": [("src/casim.c", "    abn_mul(&r, &r, &g), t = abn_from_int((int32_t)(v % 1000000000)), abn_add(&r, &r, &t);\n", "    abn_mul(&r, &r, &g);\n")],
    "abn071-short-wide": [("src/casim.c", "    if (v == (int32_t)v) return", "    if (v == (int64_t)(uint32_t)v || v == (int32_t)v) return")],
    # CAS 072: LN(ABS) beside a factor in X, conditions of NO SOLUTION, powers with X or a constant above, long sums
    "cx072-ln-scale": [("src/casim.c", '(in && (sc.q != 1 || sc.p * sc.p != 1))', '(in && false)')],
    "cx072-ln-minus": [("src/casim.c", '(in && (sc.q != 1 || sc.p * sc.p != 1))', '(in && (sc.q != 1 || sc.p != 1))')],
    "cx072-ln-den": [("src/casim.c", '(in && (sc.q != 1 || sc.p * sc.p != 1))', '(in && sc.p * sc.p != 1)')],
    "cx072-ln-alone": [("src/casim.c", 'ib_canon(c, ib_lnform(c, F, var, false))', 'ib_canon(c, ib_lnform(c, F, var, true))')],
    "cx072-ln-factor": [("src/casim.c", 'in = in || (kind == K_MUL && (n > 2 || !is_num(', 'in = in || (kind == K_MUL && (n > 2 && !is_num(')],
    "cx072-ln-power": [("src/casim.c", 'ref b = ib_lnform(c, x->a, var, true), e', 'ref b = ib_lnform(c, x->a, var, false), e')],
    "cx072-none-rows": [("src/casim.c", 'puts_(w, "NO SOLUTION"), ls_print(c, w, &W->S);', 'puts_(w, "NO SOLUTION");')],
    "cx072-row-even": [("src/casim.c", "(o == 'g' || o == 'l' || o == '<'))) {", "(o == 'g' || o == 'l'))) {")],
    "cx072-open-off": [("src/casim.c", 'eq_whole(c, ib_canon(c, T->e[q])) == 2) {\n        u =', 'eq_whole(c, ib_canon(c, T->e[q])) == 3) {\n        u =')],
    "cx072-open-whole": [("src/casim.c", 'eq_whole(c, ib_canon(c, T->e[q])) == 2) {\n        u =', 'lm_sgn(c, ib_canon(c, T->e[q])) == 2) {\n        u =')],
    "cx072-open-letters": [("src/casim.c", 'if (td_open(c, &T, q, var) || !td_entry(c, &T, q, &Dc, -1)', 'if (!td_entry(c, &T, q, &Dc, -1)')],
    "cx072-open-dom": [("src/casim.c", 'if (td_open(c, &T, q, var) || !td_entry(c, &T, q, &D, -1)) return false;', 'if (!td_entry(c, &T, q, &D, -1)) return false;')],
    "cx072-open-exp-var": [("src/casim.c", '(raw_has_var(c, T->u[q], var) || raw_has_var(c, T->e[q], var)) && eq_whole', 'raw_has_var(c, T->u[q], var) && eq_whole')],
    "cx072-open-base-var": [("src/casim.c", '(raw_has_var(c, T->u[q], var) || raw_has_var(c, T->e[q], var)) && eq_whole', 'raw_has_var(c, T->e[q], var) && eq_whole')],
    "cx072-open-above": [("src/casim.c", 'r = eq_lsgn(c, u) != 2 && s != 1 &&', 'r = s != 1 &&')],
    "cx072-open-below": [("src/casim.c", '&& !(s == -1 && c->nm & NM_CX);\n    }', ';\n    }')],
    "cx072-open-below-real": [("src/casim.c", '!(s == -1 && c->nm & NM_CX);\n    }', '!(s == -1);\n    }')],
    "cx072-irr-off": [("src/casim.c", '    if (s == 2 || !s) return 0;', '    if (s == 2 || !s || !is_num(c, e)) return 0;')],
    "cx072-sum-long": [("src/casim.c", '(z && (!td_eneg(', '(z && (S->ihi || !td_eneg(')],
    "cx072-abs-zero": [("src/casim.c", '            if (W->letters && is_k(c, t, 0, 1)) return eq_tree(c, W, u);\n', '')],
    "cx072-ln-negative": [("src/casim.c", ', none = none && sc.p > 0;', ';')],
    "cx072-neg-letter": [("src/casim.c", 'return !kn_neg(c, cls, g);', 'return true;')],
    "cx072-neg-number": [("src/casim.c", 'return W->letters ? !kn_neg(c, cls, g) :', 'return W->letters ? true :')],
    "cx072-neg-expo": [("src/casim.c", 'c->nm & NM_CX && (cls == KN_EXPO || (cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > g->q))', 'c->nm & NM_CX && ((cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > g->q))')],
    "cx072-neg-root": [("src/casim.c", 'c->nm & NM_CX && (cls == KN_EXPO || (cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > g->q))', 'c->nm & NM_CX && (cls == KN_EXPO || (g->q < 0))')],
    "cx072-neg-size": [("src/casim.c", 'c->nm & NM_CX && (cls == KN_EXPO || (cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > g->q))', 'c->nm & NM_CX && (cls == KN_EXPO || (cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > 0))')],
    "cx072-neg-below": [("src/casim.c", 'c->nm & NM_CX && (cls == KN_EXPO || (cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > g->q))', 'c->nm & NM_CX && (cls == KN_EXPO || (cls == KN_ROOT && g->p > g->q))')],
    "cx072-neg-bit": [("src/casim.c", 'c->nm & NM_CX && (cls == KN_EXPO || (cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > g->q))', '(c->nm | 1) && (cls == KN_EXPO || (cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > g->q))')],
    "cx072-real-off": [("src/casim.c", 'if (c->nm & NM_CX && (cls == KN_LN || cls == KN_LOG) && !kn_real(c, t))', 'if (0 && !kn_real(c, t))')],
    "cx072-real-log": [("src/casim.c", '(cls == KN_LN || cls == KN_LOG) && !kn_real', '(cls == KN_LN) && !kn_real')],
    "cx072-real-sign": [("src/casim.c", '(is_num(c, x->b) || any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a) && kn_real(c, x->b)', '(is_num(c, x->b) || any_letter(c, x->a)) && kn_real(c, x->a) && kn_real(c, x->b)')],
    "cx072-real-number": [("src/casim.c", '(is_num(c, x->b) || any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a) && kn_real(c, x->b)', '(any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a) && kn_real(c, x->b)')],
    "cx072-real-letter": [("src/casim.c", '(is_num(c, x->b) || any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a) && kn_real(c, x->b)', '(is_num(c, x->b) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a) && kn_real(c, x->b)')],
    "cx072-real-exponent": [("src/casim.c", '(is_num(c, x->b) || any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a) && kn_real(c, x->b)', '(is_num(c, x->b) || any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a)')],
    "cx072-real-base": [("src/casim.c", '(is_num(c, x->b) || any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a) && kn_real(c, x->b)', '(is_num(c, x->b) || any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->b)')],
    "cx072-real-function": [("src/casim.c", 'if (x->kind == K_FN) return kn_real(c, x->a);', 'if (x->kind == K_FN) return true;')],
    "cx072-real-sum": [("src/casim.c", 'ok = kn_real(c, list(c, x->a)[i]);', 'ok = ok && i >= 0;')],
    "cx072-irr-whole": [("src/casim.c", "    if (eq_whole(c, e)) return s > 0 ? 0 : '!';", "    if (eq_whole(c, e) == 1) return s > 0 ? 0 : '!';")],
    "cx072-irr-below": [("src/casim.c", "    return s > 0 ? 'g' : '>';", "    return 'g';")],
    "cx072-irr-zero": [("src/casim.c", "    if (eq_whole(c, e)) return s > 0 ? 0 : '!';", '    if (eq_whole(c, e)) return 0;')],
    "cx072-irr-bit": [("src/casim.c", 'cx = c->nm & NM_CX && !is_num(c, e);', 'cx = false;')],
    "cx072-irr-bit-number": [("src/casim.c", 'cx = c->nm & NM_CX && !is_num(c, e);', 'cx = (c->nm & NM_CX) != 0;')],
    "cx072-irr-bit-letter": [("src/casim.c", 'if (cx && !any_letter(c, u)) {', 'if (cx) {')],
    "cx072-irr-bit-zero": [("src/casim.c", "            if (k == '>') k = '!';\n", "            if (k == '>') continue;\n")],
    "cx072-mult-inside": [("src/casim.c", 'if (W->depth > 1) W->S.eq57 = 2;', 'if (W->depth > 9) W->S.eq57 = 2;')],
    "cx072-mult-outside": [("src/casim.c", 'if (W->depth > 1) W->S.eq57 = 2;', 'W->S.eq57 = 2;')],
    "cx072-minus-inf": [("src/casim.c", '        f = ib_at(&c, f, var, neg(&c, leaf(&c, K_VAR, var)));\n', '        c.sub_var = var, c.sub_val = neg(&c, leaf(&c, K_VAR, var));\n        f = canon(&c, check_rewrite(&c, f));\n        c.sub_val = 0, c.sub_var = -1;\n')],
    "cx072-inf-series": [("src/casim.c", '        f = ib_at(c, f, c->var, power(c, leaf(c, K_VAR, c->var), small(c, C_M1)));\n', '        c->sub_var = c->var, c->sub_val = power(c, leaf(c, K_VAR, c->var), small(c, C_M1));\n        f = ib_canon(c, check_rewrite(c, f));\n        c->sub_val = 0, c->sub_var = -1;\n')],
    "cx072-at-order": [("src/casim.c", '    r = check_rewrite(c, r);\n    c->sub_val = 0, c->sub_var = -1;\n    return ib_canon(c, r);\n', '    r = ib_canon(c, check_rewrite(c, r));\n    c->sub_val = 0, c->sub_var = -1;\n    return r;\n')],
    "cx072-holds-irr": [("src/casim.c", 'else if (x->kind == K_POW && cmp(c, x->a, u) == 0 && !eq_whole(c, x->b))   /* A^π as A^(1÷2) (CAS 072) */', 'else if (x->kind == K_POW && cmp(c, x->a, u) == 0 && is_num(c, x->b) && val(c, x->b)->q != 1)   /* A^π as A^(1÷2) (CAS 072) */')],
    "cx072-holds-unknown": [("src/casim.c", 'else if (x->kind == K_POW && cmp(c, x->a, u) == 0 && !eq_whole(c, x->b))   /* A^π as A^(1÷2) (CAS 072) */', 'else if (x->kind == K_POW && cmp(c, x->a, u) == 0 && eq_whole(c, x->b) != 1)   /* A^π as A^(1÷2) (CAS 072) */')],
    "cx072-holds-sign": [("src/casim.c", "        h = k == 'g' || (k == '>' && lm_sgn(c, x->b) < 0);", "        h = k == 'g' || k == '>';")],
    "cx073-pow0-off": [("src/casim.c", "if (kind == K_POW && c->st == CASIM_OK) taylor_pow0(", "if (kind == K_POW && c->st == CASIM_BAD_ARG) taylor_pow0(")],
    "cx073-pow0-letter": [("src/casim.c", '    if (s == 2 || (z == 2 && (s != 1 || contains(c, nd(c, r)->b, var)))) c->st = CASIM_UNDECIDED;', '    if (z == 2 && (s != 1 || contains(c, nd(c, r)->b, var))) c->st = CASIM_UNDECIDED;')],
    "cx073-pow0-hole": [("src/casim.c", '    else if (s == 0 && !contains(c, nd(c, r)->a, var)) c->st = CASIM_UNDEFINED;\n', '')],
    "cx073-pow0-both": [("src/casim.c", '    else if (s == 0 && !contains(c, nd(c, r)->a, var)) c->st = CASIM_UNDEFINED;\n', '    else if (s == 0) c->st = CASIM_UNDEFINED;\n')],
    "cx073-powx-off": [("src/casim.c", '    if (!is_k(c, b, 0, 1)) return lm_walk(c, canon(c, fn(c, F_EXP, mul2(c, e, fn(c, F_LN, b)))), L);', '    return lm_walk(c, canon(c, fn(c, F_EXP, mul2(c, e, fn(c, F_LN, b)))), L);')],
    "cx073-powx-inf": [("src/casim.c", '    s = r.k == L_PINF ? 1 : r.k == L_NINF ? -1 : r.k == L_FIN ? lm_sgn(c, r.v) : 2;\n', '    s = r.k == L_NINF ? -1 : r.k == L_FIN ? lm_sgn(c, r.v) : 2;\n')],
    "cx073-powx-ninf": [("src/casim.c", '    s = r.k == L_PINF ? 1 : r.k == L_NINF ? -1 : r.k == L_FIN ? lm_sgn(c, r.v) : 2;\n', '    s = r.k == L_PINF ? 1 : r.k == L_FIN ? lm_sgn(c, r.v) : 2;\n')],
    "cx073-powx-fin": [("src/casim.c", '    s = r.k == L_PINF ? 1 : r.k == L_NINF ? -1 : r.k == L_FIN ? lm_sgn(c, r.v) : 2;\n', '    s = r.k == L_PINF ? 1 : r.k == L_NINF ? -1 : r.k == L_FIN && lm_sgn(c, r.v) == 0 ? 0 : 2;\n')],
    "cx073-powx-near": [("src/casim.c", '    if (s == 0) s = lm_sign_near(c, e, L);\n    return s == 1 ? lm(L_FIN', '    return s == 1 ? lm(L_FIN')],
    "cx073-powx-none": [("src/casim.c", 'lm(s == -1 ? L_NONE : L_UND, 0);', 'lm(L_UND, 0);')],
    "cx073-move-off": [("src/casim.c", '        if (pv >= 0 && !(k = td_move(c, u, k))) continue;', '        if (pv >= 0 && !td_move(c, u, k)) continue;')],
    "cx073-move-root": [("src/casim.c", "    if (k == 'g' && s) return 0;\n", "    if (k != 'g' && is_k(c, u, 0, 1)) return 0;\n")],
    "cx073-move-gt": [("src/casim.c", "    if (k == 'g' && s) return 0;", "    if (k == 'g' ? s : is_k(c, u, 0, 1)) return 0;")],
    "cx073-move-zero": [("src/casim.c", "        if (k == 'w' && is_k(c, u, 0, 1)) {  ", "        if (k == 'W' && is_k(c, u, 0, 1)) {  ")],
    "cx073-zero-row": [("src/casim.c", "            u = ib_canon(c, T->e[i]), k = '>';\n", "            continue;\n")],
    "cx073-move-ge": [("src/casim.c", "    return k == 'g' ? 'g' : s ? '!' : '>';", "    return k == 'g' ? 'g' : '>';")],
    "cx073-move-ln": [("src/casim.c", "    if (k != 'g' && k != 'w' && k != '>') return k;", "    if (k != 'g' && k != 'w') return k;")],
    "cx073-var-exponent": [("src/casim.c", "    if (pv >= 0 && contains(c, e, pv)) return 'w';\n", '    (void)pv;\n')],
    "cx073-arg-asin": [("src/casim.c", 'id == F_ASIN || id == F_ACOS || id == F_ATANH ? td_g023', 'id == F_ACOS || id == F_ATANH ? td_g023')],
    "cx073-arg-acos": [("src/casim.c", 'id == F_ASIN || id == F_ACOS || id == F_ATANH ? td_g023', 'id == F_ASIN || id == F_ATANH ? td_g023')],
    "cx073-arg-atanh": [("src/casim.c", 'id == F_ASIN || id == F_ACOS || id == F_ATANH ? td_g023', 'id == F_ASIN || id == F_ACOS ? td_g023')],
    "cx073-arg-acosh": [("src/casim.c", '    if (id == F_ACOSH) return ib_canon(c, add2(c, u, small(c, C_M1)));\n', '')],
    "cx073-inverse-off": [("src/casim.c", '(W->corner && (id == F_ASIN', '(false && (id == F_ASIN')],
    "cx073-inverse-order0": [("src/casim.c", '(W->corner && (id == F_ASIN', '(W->corner == 1 && (id == F_ASIN')],
    "cx073-corner-limit": [("src/casim.c", '    cdwalk W = {&L->C, L->var, L->a, 2};', '    cdwalk W = {&L->C, L->var, L->a, 0};')],
    "cx073-corner-abs": [("src/casim.c", '(id == F_ABS && W->corner == 1)', 'id == F_ABS')],
    "cx073-pow-var": [("src/casim.c", "    if (contains(c, e, var)) return '>';", "    if (contains(c, e, var)) return 0;")],
    "cx073-inf-abs": [("src/casim.c", "case F_COSH: case F_ABS: return", "case F_COSH: return")],
    "cx073-inf-asinh": [("src/casim.c", "case F_SINH: case F_ASINH: return lu;", "case F_SINH: return lu;")],
    "cx073-inf-acosh": [("src/casim.c", "case F_SQRT: case F_ACOSH: return lu.k", "case F_SQRT: return lu.k")],
    "cx073-steps-scale": [("src/casim.c", "    return ib_canon(c, mul2(c, g, k));", "    return ib_canon(c, g);")],
    "cx073-steps-inner": [("src/casim.c", "    g = ib_at(c, g, U, ib_canon(c, mul2(c, leaf(c, K_VAR, U), k)));", "    (void)U;")],
    "cx073-pow-whole": [("src/casim.c", "    return !eq_whole(c, e) ? '>' : s < 0 ? '!' : 0;", "    return s < 0 ? '!' : 0;")],
    "cx073-pow-negative": [("src/casim.c", "    return !eq_whole(c, e) ? '>' : s < 0 ? '!' : 0;", "    return !eq_whole(c, e) ? '>' : s == 9 ? '!' : 0;")],
    "cx073-pow-unknown": [("src/casim.c", "    return !eq_whole(c, e) ? '>' : s < 0 ? '!' : 0;", "    return eq_whole(c, e) != 1 ? '>' : s < 0 ? '!' : 0;")],
    "cx073-mixed-near": [("src/casim.c", '        if (s == 0) s = lm_sign_near(c, g, &M);\n        c->st = c->st == CASIM_NO_ROOM ? c->st : CASIM_OK;\n        return s == 1 ? 0 : 2;', '        return s == 1 ? 0 : 2;')],
    "cx073-mixed-undefined": [("src/casim.c", '        if (c->st == CASIM_UNDEFINED) c->st = CASIM_UNDECIDED;\n        if (c->st != CASIM_OK) return 2;', '        if (c->st != CASIM_OK) return 2;')],
    "cx073-mixed-square": [("src/casim.c", 'g = o ? td_g023(c, u, k) : td_g(c, u, k);', 'g = td_g(c, u, k);')],
    "cx073-unknown-first": [("src/casim.c", '                unk = true;\n                break;\n', '                c->st = CASIM_UNDECIDED;\n                { *sidep = side; return; }\n')],
    "cx062-twneg-den": [("src/casim.c", "    return ip_sgn(&E->p[4], x, m) ? sr : sr == 1 ? 3 : 5; ", "    return sr; ")],
    "cx062-twneg-off": [("src/casim.c", '    if (s == 3 && (W->cxb & 1)) s = eq_twim(c, W, E, was, x, m);', '    if (s == 3 && (W->cxb & 1) && 0) s = eq_twim(c, W, E, was, x, m);')],
    "cx062-tower-abs": [("src/casim.c", '    if (was) W->cx = (W->cxb & 1) && !W->ab;', '    if (was) W->cx = W->cxb & 1;')],
    "cx062-tower-real": [("src/casim.c", '    real = (!(c->nm & NM_CX) || (was && !W->cx)) && f.n >= 4', '    real = (was || !(c->nm & NM_CX)) && f.n >= 4')],
    "cx062-twlf-drop": [("src/casim.c", '    return s == 4 ? (W->left += x->mult, 1) : s;', '    return s == 4 ? 1 : s;')],
    "cx062-kern-left": [("src/casim.c", '            W->left += left >= 3 || W->cx ? left : 0;\n            if (!real)', '            W->left += left >= 3 ? left : 0;\n            if (!real)')],
    "cx062-kern-odd": [("src/casim.c", '            real = ((cls == KN_ROOT && !W->cx) || cls == KN_ABS) && f.n >= 4', '            W->cx = W->cx && (cls != KN_ROOT || !(g.q & 1));\n            real = ((cls == KN_ROOT && !W->cx) || cls == KN_ABS) && f.n >= 4')],
    "nr063-root": [("src/casim.c", '            if ((cls == KN_EXPO || cls == KN_ROOT || cls == KN_ABS)', '            if ((cls == KN_EXPO || cls == KN_ABS)')],
    "nr063-abs": [("src/casim.c", '            if ((cls == KN_EXPO || cls == KN_ROOT || cls == KN_ABS)', '            if ((cls == KN_EXPO || cls == KN_ROOT)')],
    "nr063-p0": [("src/casim.c", '            if ((cls == KN_EXPO || cls == KN_ROOT || cls == KN_ABS)', '            if ((cls == KN_EXPO || ((cls == KN_ROOT || cls == KN_ABS) && f.a[0]))')],
    "nr063-bit": [("src/casim.c", '            if ((cls == KN_EXPO || cls == KN_ROOT || cls == KN_ABS) && !(c->nm & NM_CX)', '            if ((cls == KN_EXPO || cls == KN_ROOT || cls == KN_ABS) && (cls == KN_EXPO ? !(c->nm & NM_CX) : 1)')],
    "nr063-all-real": [("src/casim.c", '                real = ip_nreal(c, &f, true);   /* CAS 061: b^X > 0; CAS 063', '                real = ip_nreal(c, &f, cls == KN_EXPO);   /* CAS 061: b^X > 0; CAS 063')],
    "bu064-off": [("src/casim.c", 'held = held || contains(c, Z->co[i], var)', 'held = 0 && contains(c, Z->co[i], var)')],
    "bu064-abs-odd": [("src/casim.c", 'if (cls == KN_ABS && (j & 1)) return -1;', 'if (0 && cls == KN_ABS && (j & 1)) return -1;')],
    "bu064-abs-bit": [("src/casim.c", '(cls == KN_ABS && !(c->nm & NM_CX))', '(cls == KN_ABS)')],
    "bu064-digit": [("src/casim.c", 'for (x = 1; x < du; x++) if (B->A[x].p) return -1;', 'for (x = 1; x < du; x++) if (0 && B->A[x].p) return -1;')],
    "bu064-group": [("src/casim.c", 'rat_cmp(&Z->k[j], &Z->k[i]) != 0', 'j != i')],
    "bu064-strip": [("src/casim.c", 'Z->co[i] = kn_ustrip(c, Z->co[i], u, &mm);', 'mm = 0, (void)kn_ustrip;')],
    "bu064-strip-odd": [("src/casim.c", '(cls == KN_ABS && (mm & 1))', '(0 && (mm & 1))')],
    "bu064-room": [("src/casim.c", 'if (c->st == CASIM_NO_ROOM && (W->bu & 1))', 'if (0 && c->st == CASIM_NO_ROOM && (W->bu & 1))')],
    "bu064-drop": [("src/casim.c", 'td_drop(c, (size_t)Z->m0 * 8u);', '(void)Z->m0;')],
    "bu064-held": [("src/casim.c", 'kmin = g = (rat){0, 1}, top = 0, held = false;', 'kmin = g = (rat){0, 1}, top = 0;')],
    "bu064-mark": [("src/casim.c", 'W->bu |= 5;', '(void)0;')],
    "cx064-off": [("src/casim.c", 'if (!kn_cxleft(W, g, sg)) return true;', 'if (1 || !kn_cxleft(W, g, sg)) return true;')],
    "cx064-neg": [("src/casim.c", ': !(cls == KN_ROOT && W->cx) || kn_cx(c, W, u, g, t);\n        }', ': true;\n        }')],
    "cx064-pos": [("src/casim.c", '&& (lt || !(cls == KN_ROOT && W->cx) || kn_cx(c, W, u, g, t));', ';')],
    "td064-mask": [("src/casim.c", 'c->used = mark & ~(size_t)7;        /* a mark', 'c->used = mark;        /* a mark')],
    "cx064-zero": [("src/casim.c", 'for (int j = 0; j < n && sg; j++) {', 'for (int j = 0; j < n; j++) {')],
    "cx064-sign": [("src/casim.c", 'int m = (2 * j + (sg < 0)) % (2 * n);', 'int m = (2 * j) % (2 * n);')],
    "cx064-wrap": [("src/casim.c", 'if (m > n) m -= 2 * n;\n        if (m != 0 && -n < m * q', 'if (0 && m > n) m -= 2 * n;\n        if (m != 0 && -n < m * q')],
    "cx064-real": [("src/casim.c", 'if (m != 0 && -n < m * q && m * q < n) W->left++;', 'if (-n < m * q && m * q < n) W->left++;')],
    "cx064-range": [("src/casim.c", 'if (m != 0 && -n < m * q && m * q < n) W->left++;', 'if (m != 0 && -n < m * q && m * q < 2 * n) W->left++;')],
    "cx064-edge": [("src/casim.c", 'else if (m * q == (g->p > 0 ? n : -n)) edge = true;', 'else if (0) edge = true;')],
    "cx064-edge-abs": [("src/casim.c", 'v = power(c, sg < 0 ? ib_neg(c, t) : t, ir_rat(', 'v = power(c, t, ir_rat(')],
    "bu064-retry": [("src/casim.c", 'if (c->st == CASIM_NO_ROOM && (W->bu & 12) == 4) {', 'if (0 && c->st == CASIM_NO_ROOM && (W->bu & 12) == 4) {')],
    "bu064-sticky": [("src/casim.c", 'W->bu |= 5;', 'W->bu |= 1;')],
    "bu064-offbit": [("src/casim.c", 'if (W->bu & 8) return false;                    /* base u off', 'if (0) return false;                    /* base u off')],
    "bu064-keep": [("src/casim.c", 'W->bu = (uint8_t)((W->bu & 188) | (c->starved ? 2 : 0));', 'W->bu = (uint8_t)((W->bu & 184) | (c->starved ? 2 : 0));')],
    "bu064-start": [("src/casim.c", 'c->starved = W->bu & 16, base |= 1;', 'c->starved = true, base |= 1;')],
    # 065: complex roots kept beside an EXP or ABS, conditions read at them, and an ABS sum's shared polynomial
    "cx065-cxb-ln": [("src/casim.c", '        W->cx = W->cxb = CXB(c);  ', "        for (int j = 0; j < Q->n; j++) W->cxb |= CXB(c) && (Q->k[j] == '>' || Q->k[j] == 'g');\n        W->cx = W->cxb;  ")],
    "cx065-leak-cx": [("src/casim.c", 'W->cx = W->cxs >> W->depth & 1, W->ab = W->abd >> W->depth & 1, W->depth--;', 'W->ab = W->abd >> W->depth & 1, W->depth--;')],
    "cx065-leak-ab": [("src/casim.c", 'W->cx = W->cxs >> W->depth & 1, W->ab = W->abd >> W->depth & 1, W->depth--;', 'W->cx = W->cxs >> W->depth & 1, W->depth--;')],
    "cx065-held-cx": [("src/casim.c", '    W->cx |= W->cxb >> W->depth & 1;\n', '')],
    "cx065-held-back": [("src/casim.c", '    W->cx = cx;\n    return ok;', '    (void)cx;\n    return ok;')],
    "cx065-cond-off": [("src/casim.c", "s = k == '!' || k == 'n' ? eq_cx0(c, W, g, '!', x) : 2;", 's = 2;')],
    "cx065-cond-left": [("src/casim.c", '    if (s < 2) W->left = l;\n', '')],
    "cx065-cond-room": [("src/casim.c", '    if (W->left == l && c->st == CASIM_OK) return s;\n', '    if (W->left == l || c->st != CASIM_OK) return s;\n')],
    "cx065-cx0-one-part": [("src/casim.c", '    return s || i ? 2 : 0;', '    return 0;')],
    "cx065-ri-sign": [("src/casim.c", 'mul2(c, v[0], a[0]), ib_neg(c, mul2(c, v[1], a[1])))', 'mul2(c, v[0], a[0]), mul2(c, v[1], a[1]))')],
    "cx065-ri-r": [("src/casim.c", 'z[1] = ib_canon(c, mul2(c, ir_rat(c, r->B, r->D), power(c, ir_rat(c, r->r, 1), small(c, C_HALF))));', 'z[1] = ir_rat(c, r->B, r->D);')],
    "cx065-abs-r": [("src/casim.c", 'add2(c, power(c, a[0], small(c, C_2)), power(c, a[1], small(c, C_2)))', 'power(c, a[0], small(c, C_2))')],
    "cx065-ab-off": [("src/casim.c", 'W->ns && W->ab && (W->cxb & 1) ? eq_twab(c, W, E, e)', 'W->ns && W->ab && (W->cxb & 1) && !e ? eq_twab(c, W, E, e)')],
    "cx065-ab-check": [("src/casim.c", "x->irr == 2 ? eq_cx0(c, W, e, '!', x) : E", "x->irr == 2 ? 0 : E")],
    "cx065-ab-left": [("src/casim.c", '        if (s == 2 || s == 4) W->left += x->mult;\n', '')],
    "cx065-sq-off": [("src/casim.c", '    if (W->ns != 2 || W->ab > 2', '    if (1 || W->ns != 2 || W->ab > 2')],
    "cx065-sq-real": [("src/casim.c", 'W->left += G->g.n - (nr > 0 ? nr : 0);', 'W->left += G->g.n - 0 * nr;')],
    "cx065-sq-which": [("src/casim.c", 'int i = W->ab == 1 ? 1 : 2, j', 'int i = W->ab == 1 ? 2 : 1, j')],
    "cx065-ab-room": [("src/casim.c", '        if (c->st != CASIM_NO_ROOM) return false;\n', '        if (c->st != CASIM_OK) return false;\n')],
    # CAS 067: a real root over a complex-valued divisor (at-, d-, neg-), ABS's u (k-, strip-), EVERY X (b-, e-)
    "cx067-d-cx": [("src/casim.c", '&& !W->cx ? 2 : eq_twlf(c, W, E, was, x, &m);', '&& !W->cx ? 2 : W->cx ? eq_twlf(c, W, E, was, x, &m) : tw_sgn(c, W, E, was, x, &m);')],
    "cx067-neg-abs": [("src/casim.c", '        if (su < 0 && (W->ab >> j & 1)) goto end; ', '        ')],
    "cx067-im-room": [("src/casim.c", 'if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK, c->starved = was, c->used = mark, s = 4;\n    return s;', '(void)was, (void)mark;\n    return s;')],
    "cx067-k-surd": [("src/casim.c", 'if ((i >> j & 1) && !ip_mul(c, &G->n, &W->U[j].p[3])) return false;', 'if ((i >> j & 1) && i < 0 && !ip_mul(c, &G->n, &W->U[j].p[3])) return false;')],
    "cx067-k-square": [("src/casim.c", 'else if ((W->ab >> j & 1) && U->n > 0) {', 'else if ((W->ab >> j & 1) && U->n < 0) {')],
    "cx067-k-back": [("src/casim.c", '    for (int j = 0; j < W->ns; j++) ip_int(&W->U[j].p[3], 0);\n', '')],
    "cx067-k-share": [("src/casim.c", 'for (int i = 0; i < 4 && G->g.n > 0; i++) {', 'for (int i = 0; i < 4 && G->g.n < 0; i++) {')],
    "cx067-abs-zero": [("src/casim.c", 'W->cxb & 1 ? fn(c, F_ABS, u) : u);\n    if (!eq_realu(c, W, u)) return false;\n    return', 'u);\n    if (!eq_realu(c, W, u)) return false;\n    return')],
    "cx067-strip-cx": [("src/casim.c", '        if (ab || val(c, x->b)->q > 1) W->cx = 1;\n', '')],
    "cx067-strip-neg": [("src/casim.c", 'is_num(c, x->b) && val(c, x->b)->p > 0)) break;', 'is_num(c, x->b))) break;')],
    "cx067-strip-bit": [("src/casim.c", '    while (W->cxb & 1) {\n        const node *x = nd(c, e);', '    while (1) {\n        const node *x = nd(c, e);')],
    "cx067-at-off": [("src/casim.c", "bool cx = (W->cxb & 1) && (k == '!' || k == 'n');", 'bool cx = 0;')],
    "cx067-one-part": [("src/casim.c", '    if (s % 2 || i % 2) return 1; ', '    if (s != 2 && i != 2 && (s || i)) return 1; ')],
    "cx067-at-left": [("src/casim.c", '    s = eq_cx0(c, W, g, \'!\', x);\n    if (s == 2) W->left += x->mult;\n', '    s = eq_cx0(c, W, g, \'!\', x);\n')],
    "cx067-at-later": [("src/casim.c", '    if (c->st != CASIM_OK || n == l) return s;\n    while', '    if (c->st != CASIM_OK || n == l || 1) return s;\n    while')],
    "cx067-at-later-left": [("src/casim.c", '    return W->left = n, 0;\n}\nstatic EQF bool eq_conds', '    return 0;\n}\nstatic EQF bool eq_conds')],
    "cx067-ln-pi": [("src/casim.c", '            if (lg && s < 0) { ', '            if (lg && s < 0 && 0) { ')],
    "cx067-log-ten": [("src/casim.c", '                if (n.id == F_LOG) v[1] =', '                if (0) v[1] =')],
    "cx067-root-i3": [("src/casim.c", 'else v[0] = small(c, C_0), v[1] = k == 3 ? ib_canon(c, ib_neg(c, r)) : r;', 'else v[0] = small(c, C_0), (void)k, v[1] = r;')],
    "cx067-root-re": [("src/casim.c", '            if (s >= 0 || lg) v[0] = r;', '            if (1 || lg) v[0] = r;')],
    "cx067-e-off": [("src/casim.c", "k != 'g' && eq_miss(", "k != 'g' && k != '>' && eq_miss(")],
    "cx067-e-ne": [("src/casim.c", "k != 'g' && eq_miss(", "k == '>' && eq_miss(")],
    "cx067-e-one": [("src/casim.c", "k != 'g' && eq_miss(", "k != 'g' && k != 'n' && eq_miss(")],
    "cx067-e-root": [("src/casim.c", "k != 'g' && eq_miss(", 'eq_miss(')],
    "cx067-e-unit": [("src/casim.c", "g = ls_unit(c, k == 'n' ? td_g(c, g, 'n') : g, k == '>' ? '>' : '!');", "g = k == 'n' ? td_g(c, g, 'n') : g;")],
    "cx067-e-real": [("src/casim.c", 'return n == 0 || (n == 2 && eq_coefs(c, u, var, a) != 2);', 'return n == 0 || (n == 2 && eq_coefs(c, u, var, a) > 0);')],
    "cx067-e-quartic": [("src/casim.c", 'return n == 0 || (n == 2 && eq_coefs(c, u, var, a) != 2);', 'return (void)a, (void)var, n == 0;')],
    "cx067-b-off": [("src/casim.c", '    if (!eq_cid(c, W, W->typed, &f)) return false;\n', '    if (0 && !eq_cid(c, W, W->typed, &f)) return false;\n')],
    "cx067-b-real": [("src/casim.c", "        if ((Q->k[j] == '>' || Q->k[j] == 'g') && eq_coefs(", '        if (eq_coefs(')],
    "cx067-b-linear": [("src/casim.c", 'eq_coefs(c, Q->u[j], var, a) == 1 && lm', 'eq_coefs(c, Q->u[j], var, a) >= 1 && lm')],
    "cx067-b-zero": [("src/casim.c", ' == 1 && lm_sgn(c, a[1]) % 2) return true;', ' == 1) return true;')],
    "cx067-b-real-off": [("src/casim.c", 'if (!(W->cxb & 1) || eq_real(c, Q, W->var)) return ls_note', 'if (!(W->cxb & 1) || (0 && eq_real(c, Q, W->var))) return ls_note')],
    "cx067-b-bit": [("src/casim.c", 'if (!(W->cxb & 1) || eq_real(c, Q, W->var)) return ls_note', 'if (eq_real(c, Q, W->var)) return ls_note')],
    "cx067-b-exp": [("src/casim.c", 'if (c->st != CASIM_OK || f->in || !eq_rational', 'if (c->st != CASIM_OK || !eq_rational')],
    "cx067-b-base": [("src/casim.c", '(raw_has_var(c, n.a, var) || lm_sgn(c, canon(c, n.a)) != 1)) return false;', 'raw_has_var(c, n.a, var)) return false;')],
    "cx067-b-square": [("src/casim.c", ' || (sq && !eq_sqfree(c, W, k))) return false;', ' || (0 && !eq_sqfree(c, W, k))) return false;')],
    "cx067-b-one": [("src/casim.c", '    return f->key ? cmp(c, f->key, k) == 0 : (f->key = k, true);', '    return f->key = k, true;')],
    "cx067-b-index": [("src/casim.c", '!is_num(c, k) || val(c, k)->q > 2) return false;', '!is_num(c, k)) return false;')],
    "cx066-fam-off": [("src/casim.c", 'cls == KN_EXPO ? eq_isfam(c, W, u, like) : cls != KN_ABS', 'cls == KN_EXPO ? (eq_isfam(c, W, u, like), W->bu &= (uint8_t)~64, false) : cls != KN_ABS')],
    "cx066-fam-cid": [("src/casim.c", ' == 1 && eq_cid(c, W, W->typed, &f);', ' == 1 && (eq_cid(c, W, W->typed, &f) || true);')],
    "cx066-fam-linear": [("src/casim.c", 'like && eq_coefs(c, u, W->var, a) == 1 && eq_cid', 'like && eq_coefs(c, u, W->var, a) >= 1 && eq_cid')],
    "cx066-fam-again": [("src/casim.c", 'bool ok = !(W->bu & 128) && like', 'bool ok = like')],
    "cx066-fam-rerun": [("src/casim.c", 'else if (W->bu & 32 && eq_fams(c, W, false)) { base |= 2; goto again; }', 'else if (W->bu & 32 && eq_fams(c, W, false) && 0) { base |= 2; goto again; }')],
    "cx066-fam-miss": [("src/casim.c", '        W->bu |= 32;\n        if (!eq_realu(c, W, u)) return false;\n    }\n', '        if (!eq_realu(c, W, u)) return false;\n    }\n')],
    "cx066-fam-miss-two": [("src/casim.c", '        W->bu |= 32;\n        if (!eq_realu(c, W, u) || ', '        if (!eq_realu(c, W, u) || ')],
    "cx066-fam-mask": [("src/casim.c", '(W->bu & 188) |', '(W->bu & 28) |')],
    "cx066-fam-nosol": [("src/casim.c", '    if (W->bu & 32 && !W->n && !W->left && W->cxb & 1 && c->st == CASIM_OK) c->st = CASIM_NOT_POLYNOMIAL;   /* CAS 066 */\n', '')],
    "cx066-fam-nosol-real": [("src/casim.c", 'if (W->bu & 32 && !W->n && !W->left && W->cxb & 1 && c->st == CASIM_OK)', 'if (W->bu & 32 && !W->n && !W->left && c->st == CASIM_OK)')],
    "cx066-neg-th": [("src/casim.c", '    else if (s < 0) th = pi, t = ', '    else if (s < 0) t = ')],
    "cx066-neg-t": [("src/casim.c", '    else if (s < 0) th = pi, t = ib_canon(c, ib_neg(c, t));', '    else if (s < 0) return true;')],
    "cx066-z-half": [("src/casim.c", 'if (z->A < 0) th = add2(c, pi, ib_neg(c, th));', '')],
    "cx066-z-conj": [("src/casim.c", '        if (z->B < 0) th = ib_neg(c, th);\n', '')],
    "cx066-z-angle": [("src/casim.c", 'f.p = h % n != 0;', 'f.p = 1;')],
    "cx066-z-table": [("src/casim.c", '{2, 3, 4, 6};\n    ref a[SOLVE_DEG + 1], pi', '{2, 6, 4, 3};\n    ref a[SOLVE_DEG + 1], pi')],
    "cx066-z-mod": [("src/casim.c", 'power(c, ir_rat(c, n, 1), small(c, C_HALF)), ir_rat(c, 1, z->D))', 'power(c, ir_rat(c, n, 1), small(c, C_HALF)), ir_rat(c, 1, 1))')],
    "cx066-z-angle-mode": [("src/casim.c", '                       angle_factor(c, false));\n        if (z->A < 0)', '                       small(c, C_1));\n        if (z->A < 0)')],
    "cx066-shift": [("src/casim.c", '    if (a[0]) k0 = ib_neg(c, mul2(c, m, a[0]));\n', '    if (a[0] && 0) k0 = ib_neg(c, mul2(c, m, a[0]));\n')],
    "cx066-step-sign": [("src/casim.c", '    if (s < 0) w = ib_neg(c, w), th = th == pi ? th : ib_neg(c, th);\n    m = mul2', '    if (s < 0) w = ib_neg(c, w);\n    m = mul2')],
    "cx066-pi-sign": [("src/casim.c", 'th = th == pi ? th : ib_neg(c, th);', 'th = ib_neg(c, th);')],
    "cx066-step-two": [("src/casim.c", 'mul2(c, mul2(c, small(c, C_2), leaf(c, K_VAR, fam_k(W->var))), pi)', 'mul2(c, leaf(c, K_VAR, fam_k(W->var)), pi)')],
    "cx066-step-base": [("src/casim.c", 'm = mul2(c, num(c, g), w);              /* then', 'm = num(c, g);              /* then')],
    "cx066-letter": [("src/casim.c", '    return var == 10 ? 13 : 10;', '    return var == 10 ? 10 : 10;')],
    "cx066-cond-refuse": [("src/casim.c", '        if ((s = eq_cx0(c, W, g, \'!\', x)) == 2) c->st = c->st == CASIM_OK ? CASIM_NOT_POLYNOMIAL : c->st;\n        return s;', '        return eq_cx0(c, W, g, \'!\', x);')],
    "cx066-exp-period": [("src/casim.c", '        if (!is_num(c, q) || val(c, q)->q != 1) return 0;\n', '        if (!is_num(c, q)) return 0;\n')],
    "cx066-exp-cos": [("src/casim.c", 'fn(c, F_COS, y))), v[1]', 'fn(c, F_SIN, y))), v[1]')],
    "cx066-exp-mode": [("src/casim.c", "    y = ib_canon(c, mul2(c, y, angle_factor(c, true)));                 /* the core's COS", "    y = ib_canon(c, y);                 /* the core's COS")],
    "cx066-exp-base": [("src/casim.c", '    if (b) y = ib_canon(c, mul2(c, y, fn(c, F_LN, b)));\n    if (var & EQ_RNG)', '    if (var & EQ_RNG)')],
    "cx066-knz-off": [("src/casim.c", '        if (k == 0 || (k == 1 && lm_sgn(', '        if (0 && (k == 1 && lm_sgn(')],
    "cx066-knz-zero": [("src/casim.c", ' != 1 || lm_sgn(c, a[1]) % 2 == 0) continue;', ' != 1) continue;')],
    "cx066-knz-other": [("src/casim.c", '(k == 1 && lm_sgn(c, ib_at(c, v[1 - t], var, q)) % 2)', 'k == 1')],
    "cx066-irr-off": [("src/casim.c", '    if (!(W->cxb & 1) || !eq_irr(c, u, W->var)) return true;', '    if (!(W->cxb & 1) || !eq_irr(c, u, W->var) || true) return true;')],
    "cx066-irr-bit": [("src/casim.c", '    if (!(W->cxb & 1) || !eq_irr(c, u, W->var)) return true;', '    if (!eq_irr(c, u, W->var)) return true;')],
    "cx066-irr-root": [("src/casim.c", '(is_num(c, x->b) && val(c, x->b)->q > 1) : x->id', '(is_num(c, x->b) && val(c, x->b)->q > 2) : x->id')],
    "cx066-irr-ln": [("src/casim.c", 'x->id == F_LN || x->id == F_LOG) return true;\n    return eq_irr', 'x->id == F_LOG) return true;\n    return eq_irr')],
    "cx066-irr-log": [("src/casim.c", 'x->id == F_LN || x->id == F_LOG) return true;\n    return eq_irr', 'x->id == F_LN) return true;\n    return eq_irr')],
    "cx066-irr-in": [("src/casim.c", 'return true;\n    return eq_irr(c, x->a, var);', 'return true;\n    return false;')],
    "cx066-irr-two": [("src/casim.c", ' || !eq_realu(c, W, Z->K[two].u)) return false;', ') return false;')],
    "cx066-irr-one": [("src/casim.c", 'if (!eq_realu(c, W, u) || !eq_realu(c, W, Z->K[two].u)) return false;', 'if (!eq_realu(c, W, Z->K[two].u)) return false;')],
    "cx066-exln-off": [("src/casim.c", '    if (W->cxb & 1 && x->kind == K_FN && x->id == (K->b ? F_LOG : F_LN) && (!K->b || is_k(c, K->b, 10, 1))) {', '    if (W->cxb & 1 && false && x->kind == K_FN && x->id == (K->b ? F_LOG : F_LN) && (!K->b || is_k(c, K->b, 10, 1))) {')],
    "cx066-exln-bit": [("src/casim.c", '    if (W->cxb & 1 && x->kind == K_FN && x->id == (K->b ? F_LOG : F_LN) && (!K->b || is_k(c, K->b, 10, 1))) {', '    if (x->kind == K_FN && x->id == (K->b ? F_LOG : F_LN) && (!K->b || is_k(c, K->b, 10, 1))) {')],
    "cx066-exln-q": [("src/casim.c", '        v = x->a;\n        if (q.p > q.q', '        v = x->a, q = (rat){1, 1};\n        if (q.p > q.q')],
    "cx066-exln-base": [("src/casim.c", '    if (W->cxb & 1 && x->kind == K_FN && x->id == (K->b ? F_LOG : F_LN) && (!K->b || is_k(c, K->b, 10, 1))) {', '    if (W->cxb & 1 && x->kind == K_FN && x->id == (K->b ? F_LOG : F_LN)) {')],
    "cx066-exln-fn": [("src/casim.c", '    if (W->cxb & 1 && x->kind == K_FN && x->id == (K->b ? F_LOG : F_LN) && (!K->b || is_k(c, K->b, 10, 1))) {', '    if (W->cxb & 1 && x->kind == K_FN && (x->id == F_LOG || x->id == F_LN) && (!K->b || is_k(c, K->b, 10, 1))) {')],
    "cx066-exln-over": [("src/casim.c", 'if (q.p > q.q || -q.p >= q.q) v', 'if (-q.p >= q.q) v')],
    "cx066-exln-under": [("src/casim.c", 'if (q.p > q.q || -q.p >= q.q) v', 'if (q.p > q.q) v')],
    "cx066-exln-minus-one": [("src/casim.c", 'if (q.p > q.q || -q.p >= q.q) v', 'if (q.p > q.q || -q.p > q.q) v')],
    "cx066-exln-irr": [("src/casim.c", '    if (K->k.q != 1 && !eq_realu(c, W, K->u)) return 0;\n', '')],
    "cx066-exln-irr-whole": [("src/casim.c", '    if (K->k.q != 1 && !eq_realu(c, W, K->u)) return 0;\n', '    if (!eq_realu(c, W, K->u)) return 0;\n')],
    "cx066-exln-k": [("src/casim.c", '        return power(c, v, num(c, &K->k));\n', '        return v;\n')],
    "cx066-kern-k": [("src/casim.c", ' K->u = ib_canon(c, mul2(c, K->u, num(c, &K->k)));    /* then k goes into u */', ' return 0;')],
    "cx066-lnexp-off": [("src/casim.c", "                            if (T.k[q] == '>' && nd(c, D.u[j])->kind == K_FN) return c->st = CASIM_NOT_POLYNOMIAL, false;\n", '')],
    "cx066-lnexp-bit": [("src/casim.c", "                    if (c->nm & NM_CX && (D.k[j] == '>' || D.k[j] == 'g') && td_pos(c, D.u[j]) && nd(c, D.u[j])->id != F_COSH) {\n", "                    if ((D.k[j] == '>' || D.k[j] == 'g') && td_pos(c, D.u[j]) && nd(c, D.u[j])->id != F_COSH) {\n")],
    "cx066-lnexp-kind": [("src/casim.c", "                            if (T.k[q] == '>' && nd(c, D.u[j])->kind == K_FN) return c->st = CASIM_NOT_POLYNOMIAL, false;", '                            if (nd(c, D.u[j])->kind == K_FN) return c->st = CASIM_NOT_POLYNOMIAL, false;')],
    "cx066-lnexp-fn": [("src/casim.c", "                            if (T.k[q] == '>' && nd(c, D.u[j])->kind == K_FN) return c->st = CASIM_NOT_POLYNOMIAL, false;", "                            if (T.k[q] == '>') return c->st = CASIM_NOT_POLYNOMIAL, false;")],
    "cx066-lnexp-cosh": [("src/casim.c", "                    if (c->nm & NM_CX && (D.k[j] == '>' || D.k[j] == 'g') && td_pos(c, D.u[j]) && nd(c, D.u[j])->id != F_COSH) {\n", "                    if (c->nm & NM_CX && (D.k[j] == '>' || D.k[j] == 'g') && td_pos(c, D.u[j])) {\n")],
    "cx066-lnexp-irr": [("src/casim.c", '                        if (eq_irr(c, D.u[j], var)) {\n', '                        if (contains(c, D.u[j], var)) {\n')],
    "cx066-lnexp-keep": [("src/casim.c", "                            if (T.k[q] == '>' && nd(c, D.u[j])->kind == K_FN) return c->st = CASIM_NOT_POLYNOMIAL, false;\n                            continue;\n", "                            if (T.k[q] == '>' && nd(c, D.u[j])->kind == K_FN) return c->st = CASIM_NOT_POLYNOMIAL, false;\n")],
    "cx066-at-e": [("src/casim.c", '        if (x->irr == 2 && eq_cx0(c, W, g, k, x) == 2) return W->left += x->mult, 0;\n', '')],
    "cx066-lnexp-others": [("src/casim.c", "                    if (c->nm & NM_CX && (D.k[j] == '>' || D.k[j] == 'g') && td_pos(c, D.u[j]) && nd(c, D.u[j])->id != F_COSH) {\n", '                    if (c->nm & NM_CX && td_pos(c, D.u[j]) && nd(c, D.u[j])->id != F_COSH) {\n')],
    "cx066-cxpi-root": [("src/casim.c", "                        D.k[j] = 'e';\n", '')],
    "cx066-cxpi-off": [("src/casim.c", "eq_cv(c, g, k == 'e' ? W->var | EQ_RNG : W->var, z, v)", 'eq_cv(c, g, k == \'e\' ? W->var + 0 : W->var, z, v)')],
    "cx066-cv-rng-parts": [("src/casim.c", '    var &= EQ_RNG - 1;\n', '')],
    "cx066-cv-rng-pow": [("src/casim.c", 'ok = eq_cexp(c, rng, n.a, a, v);', 'ok = eq_cexp(c, var, n.a, a, v);')],
    "cx066-cv-rng-fn": [("src/casim.c", 'ok = eq_cexp(c, rng, n.id == F_EXP', 'ok = eq_cexp(c, var, n.id == F_EXP')],
    "cx066-at-e-left": [("src/casim.c", '        if (x->irr == 2 && eq_cx0(c, W, g, k, x) == 2) return W->left += x->mult, 0;\n', '        if (x->irr == 2 && eq_cx0(c, W, g, k, x) == 2) return 0;\n')],
    "cx066-at-e-real": [("src/casim.c", '        if (x->irr == 2 && eq_cx0(c, W, g, k, x) == 2) return W->left += x->mult, 0;\n', '        if (eq_cx0(c, W, g, k, x) == 2) return W->left += x->mult, 0;\n')],
    "cx066-every-e": [("src/casim.c", "        if (Q->k[j] == 'e') Q->k[j] = '>'; ", "        if (Q->k[j] == 'e') Q->k[j] = '!'; ")],
    "cx066-cexp-range": [("src/casim.c", '    if (var & EQ_RNG) return -(lm_sgn(c, ib_canon(c, add2(c, leaf(c, K_PI, 0), ib_neg(c, fn(c, F_ABS, y))))) == 1);', '    if (var & EQ_RNG) return -1;')],
    "cx066-cexp-abs": [("src/casim.c", '    if (var & EQ_RNG) return -(lm_sgn(c, ib_canon(c, add2(c, leaf(c, K_PI, 0), ib_neg(c, fn(c, F_ABS, y))))) == 1);', '    if (var & EQ_RNG) return -(lm_sgn(c, ib_canon(c, add2(c, leaf(c, K_PI, 0), ib_neg(c, y)))) == 1);')],
    "cx066-cexp-shown": [("src/casim.c", '    if (var & EQ_RNG) return -(lm_sgn(c, ib_canon(c, add2(c, leaf(c, K_PI, 0), ib_neg(c, fn(c, F_ABS, y))))) == 1);', '    if (var & EQ_RNG) return -(lm_sgn(c, ib_canon(c, add2(c, leaf(c, K_PI, 0), ib_neg(c, fn(c, F_ABS, y))))) != -1);')],
    "cx066-cexp-pi": [("src/casim.c", '    if (var & EQ_RNG) return -(lm_sgn(c, ib_canon(c, add2(c, leaf(c, K_PI, 0), ib_neg(c, fn(c, F_ABS, y))))) == 1);', '    if (var & EQ_RNG) return -(lm_sgn(c, ib_canon(c, add2(c, ir_rat(c, 4, 1), ib_neg(c, fn(c, F_ABS, y))))) == 1);')],
    "cx066-abs-back": [("src/casim.c", '    if (!eq_realu(c, W, u)) return false;\n    return eq_tree(c, W, add2(c, u, ib_neg(c, t)))', '    return eq_tree(c, W, add2(c, u, ib_neg(c, t)))')],
    "cx066-abs-zero": [("src/casim.c", '    if (is_k(c, t, 0, 1)) return eq_tree(c, W, W->cxb & 1 ? fn(c, F_ABS, u) : u);\n    if (!eq_realu(c, W, u)) return false;\n', '    if (!eq_realu(c, W, u)) return false;\n    if (is_k(c, t, 0, 1)) return eq_tree(c, W, W->cxb & 1 ? fn(c, F_ABS, u) : u);\n')],
    "cx066-abs-tower": [("src/casim.c", 'x->id == F_ABS && (!(W->cxb & 1) || !eq_irr(c, x->a, W->var))', 'x->id == F_ABS')],
    "cx066-abs-tower-bit": [("src/casim.c", 'x->id == F_ABS && (!(W->cxb & 1) || !eq_irr(c, x->a, W->var))', 'x->id == F_ABS && !eq_irr(c, x->a, W->var)')],
    "cx066-abs-left": [("src/casim.c", '            if (left && cls == KN_ABS && !eq_realu(c, W, u)) return false;\n', '')],
    "cx066-abs-left-all": [("src/casim.c", 'if (left && cls == KN_ABS && !eq_realu', 'if (cls == KN_ABS && !eq_realu')],
    "cx066-abs-exp": [("src/casim.c", 'eq_irr(c, x->b, var) || (is_num(c, x->b) && val(c, x->b)->q > 1)', '(is_num(c, x->b) && val(c, x->b)->q > 1)')],
    "cx066-whole-num": [("src/casim.c", '    if (is_num(c, q)) return val(c, q)->q == 1;\n    if (s_eval', '    if (is_num(c, q)) return 1;\n    if (s_eval')],
    "cx066-inside-off": [("src/casim.c", '            if ((k = eq_fcmp(c, r, W->x, i, j, W->var)) < 3) continue;', '            if ((k = eq_fcmp(c, r, W->x, i, j, W->var)) < 9) continue;')],
    "cx066-inside-shift": [("src/casim.c", ' && eq_whole(c, ib_canon(c, mul2(c, d, power(c, h, small(c, C_M1))))) == 1) k =', ' && eq_whole(c, ib_canon(c, mul2(c, d, power(c, h, small(c, C_M1))))) != 2) k =')],
    "cx066-inside-step": [("src/casim.c", 'if (s == 0 && (q.p == 1 || q.q == 1) && eq_whole', 'if (s == 0 && eq_whole')],
    "cx066-inside-which": [("src/casim.c", 'k = q.p == 1 ? 4 : 3;', 'k = q.p == 1 ? 3 : 4;')],
    "cx066-inside-keep": [("src/casim.c", '            k = k == 3 ? i : j;\n', '            k = k == 3 ? j : i;\n')],
    "cx066-inside-real": [("src/casim.c", '    s = lm_sgn(c, expand_fully(c, ib_canon(c, add2(c, a[0], ib_neg(c, b[0])))));\n    if (s % 2 == 0) {', '    s = 0;\n    if (s % 2 == 0) {')],
    "cx066-order-im": [("src/casim.c", '        s = lm_sgn(c, d);\n        if (s % 2 == 0) s = !a[2]', '        s = 0;\n        if (s % 2 == 0) s = !a[2]')],
    "cx066-order-cx": [("src/casim.c", '    return k ? k : is_cplx(&r[i]) ? 1 : is_cplx(&r[j]) ? -1 : s;', '    return k ? k : s;')],
    "cx066-row-last": [("src/casim.c", '    if (fam) name[0]', '    if (fam && 0) name[0]')],
    "cx066-row-parens": [("src/casim.c", '    sum = nd(c, im)->kind == K_ADD;\n', '    sum = false;\n')],
    "cx066-row-zero": [("src/casim.c", '} else if (!is_k(c, re, 0, 1)) print(c, w, re), puts_(w, "+");', '} else print(c, w, re), puts_(w, "+");')],
    "cx062-kern-cxt": [("src/casim.c", 'else if (o[i].irr == 2) { W->left += o[i].mult; continue; }', 'else if (o[i].irr == 2) continue;')],
    "cx062-kern-real-t": [("src/casim.c", '            left = eq_roots(c, W, &f, o, &nr, pw_, &npw);   /* CAS 062: complex t', '            W->cx = 0, left = eq_roots(c, W, &f, o, &nr, pw_, &npw);   /* CAS 062: complex t')],
    "cx062-kern-real": [("src/casim.c", '            real = ((cls == KN_ROOT && !W->cx) || cls == KN_ABS) && f.n >= 4', '            real = (cls == KN_ROOT || cls == KN_ABS) && f.n >= 4')],
    "cx062-roots-real": [("src/casim.c", 'fac_roots(s, out, nr, W->cx)', 'fac_roots(s, out, nr, false)')],
    "cx062-ev-scale": [("src/casim.c", '    for (int k = f->n; k < N; k++) s.re', '    for (int k = f->n; k < N && 0; k++) s.re')],
    "cx062-poly-pp-left": [("src/casim.c", '            if (W->cx && s) W->left += d - nx;              /* CAS 062: the roots not real, not written: PARTIAL */\n', '')],
    "cx062-poly-q-left": [("src/casim.c", '            if (W->cx && s < 0) W->left += 2;               /* CAS 062: a pair not real, not written: PARTIAL */\n', '')],
    "cx062-grab-pad": [("src/casim.c", '    wr = grab(c, (sizeof(eqw) + sizeof(eqdom) + 7) / 8u * 8u + SOLVE_DEG * sizeof(iroot));', '    wr = grab(c, sizeof(eqw) + sizeof(eqdom) + 8 + SOLVE_DEG * sizeof(iroot));')],
    "nr059-split-product": [("src/casim.c", '            W->split++;                                                 /* CAS 059: factors solved apart */\n', '')],
    "nr059-split-held": [("src/casim.c", '            W->split = (uint8_t)(W->split + 2);\n', '')],
    "nr059-free-reset": [("src/casim.c", 'W->n = n0, W->left = l0, W->free = 0;', 'W->n = n0, W->left = l0;')],
    "nr059-tower-nocount": [("src/casim.c", '    if (!real) W->free = (uint8_t)(W->free + left);', '    if (real <= 0) W->free = (uint8_t)(W->free + left);')],
    "nr059-kern-nocount": [("src/casim.c", '            if (!real) W->free = (uint8_t)(W->free + (left >= 3 ? left : 0));', '            if (real <= 0) W->free = (uint8_t)(W->free + (left >= 3 ? left : 0));')],
    # CAS 075: a constant power with an irrational exponent gets a value and a bound (work/075-status.md)
    "cx075-off": [("src/casim.c", "if (!is_num(c, x->b)) { st = s_powx(c, x->a, x->b, v, b, d); break; }", "if (!is_num(c, x->b)) { (void)s_powx(c, x->a, x->b, v, b, d); st = CV_NO; break; }")],
    "cx075-base-error": [("src/casim.c", "    if (abn_add(&q, &ev, &eb) != ABN_OK || !s_m(&q, &q, &tb) ||", "    tb = abn_from_int(0);\n    if (abn_add(&q, &ev, &eb) != ABN_OK || !s_m(&q, &q, &tb) ||")],
    "cx075-exponent-error": [("src/casim.c", "        abn_add(&q, &q, &eb) != ABN_OK || !s_lt(&q, &w, 2))\n        return CV_NO;\n    w = abn_from_int(130)", "        !s_lt(&q, &w, 2))\n        return CV_NO;\n    w = abn_from_int(130)")],
    "cx075-base-shown": [("src/casim.c", "    if (!s_lt(&tb, v, 8) || abn_ln(&L, v) != ABN_OK", "    if (abn_ln(&L, v) != ABN_OK")],
    "cx075-half": [("src/casim.c", "        abn_add(&q, &q, &eb) != ABN_OK || !s_lt(&q, &w, 2))\n        return CV_NO;\n    w = abn_from_int(130)", "        abn_add(&q, &q, &eb) != ABN_OK)\n        return CV_NO;\n    w = abn_from_int(130)")],
    "cx075-rational-base-shown": [("src/casim.c", "if (!s_lt(&q, &w, 2) || !s_lt(&tb, &tv, 8)) {", "if (!s_lt(&q, &w, 2)) {")],
    "cx075-too-deep": [("src/casim.c", "    if (c->st == CASIM_NO_ROOM) c->st = was;\n    if (st != CV_OK) return st;", "    if (st != CV_OK) return st;")],
    "cx075-zero-kept": [("src/casim.c", "    return n < 0 ? SPARE : n ? b : mk(c, K_POW, b, e);", "    return n < 0 ? SPARE : is_num(c, e) ? b : mk(c, K_POW, b, e);")],
    "cx075-zero-unknown": [("src/casim.c", "    return n < 0 ? SPARE : n ? b : mk(c, K_POW, b, e);", "    return n < 0 ? SPARE : b;")],
    "cx075-whole-as-written": [("src/casim.c", "x->id == F_LN || x->id == F_LOG : !eq_whole(c, x->b)) && eq_neg(c, x->a);   /* (-2)", "x->id == F_LN || x->id == F_LOG : !(is_num(c, x->b) && eq_whole(c, x->b))) && eq_neg(c, x->a);   /* (-2)")],
    "cx075-taylor-digits": [("src/casim.c", "return eq_nreal(c, u) ? 1 : 2;", "return eq_nreal(c, u) || 1 ? 1 : 2;")],
    "cx075-taylor-late": [("src/casim.c", "    if (unk && !h && c->st == CASIM_OK) c->st = CASIM_UNDECIDED;\n", "    (void)unk;\n")],
    "cx075-domain": [("src/casim.c", "        if (k) r = td_const(c, x->a, k) == 1; ", "        if (k) r = false; ")],
    "cx075-bit-undefined": [("src/casim.c", "    return !(c->nm & NM_CX) || k == '!'", "    return !(c->nm & NM_CX) || 1 || k == '!'")],
    "cx075-rootless": [("src/casim.c", "|| !lq_consts(c, var) ||", "|| (0 && !lq_consts(c, var)) ||")],
    "cx075-base-may-be-0": [("src/casim.c", "s == 2 || (s == -1 && contains(c, nd(c, r)->b, var)) ? 2 : 0;", "s == -1 && contains(c, nd(c, r)->b, var) ? 2 : 0;")],
    "cx075-pole-rational": [("src/casim.c", '    else z = x->kind == K_POW && lm_sgn(c, x->b) == -1 && taylor_zero(c, nd(c, y)->a, var, a);', '    else z = x->kind == K_POW && is_num(c, x->b) && lm_sgn(c, x->b) == -1 && taylor_zero(c, nd(c, y)->a, var, a);')],
    "cx075-pole-in-sum": [("src/casim.c", '    if (x->kind == K_ADD || x->kind == K_MUL) for (int i = 0; i < nd(c, y)->n && !z; i++) z = taylor_pole(', '    if (x->kind == K_MUL) for (int i = 0; i < nd(c, y)->n && !z; i++) z = taylor_pole(')],
    "cx075-poles-in-sum": [("src/casim.c", '        z = z || (nd(c, r)->kind == K_ADD ? pole > 1 : pole && zero);\n', '        z = z || (nd(c, r)->kind == K_ADD ? false : pole && zero);\n')],
    "cx075-one-pole": [("src/casim.c", '        z = z || (nd(c, r)->kind == K_ADD ? pole > 1 : pole && zero);\n', '        z = z || (nd(c, r)->kind == K_ADD ? pole > 0 : pole && zero);\n')],
    "cx075-pole-times-0": [("src/casim.c", '        z = z || (nd(c, r)->kind == K_ADD ? pole > 1 : pole && zero);\n', '        z = z || (nd(c, r)->kind == K_ADD ? pole > 1 : false);\n')],
    "cx075-domain-bit": [("src/casim.c", "    return s == 0 && (W->cxb & 1) && (k == 'a'", "    return s == 0 && 0 && (k == 'a'")],
    "cx075-base-below-0": [("src/casim.c", "s == 2 || (s == -1 && contains(c, nd(c, r)->b, var)) ? 2 : 0;", "s == 2 ? 2 : 0;")],
    "cx075-edge-off": [("src/casim.c", '            one = g && taylor_zero(c, g, var, a) && taylor_turns(c, g, var, a) != 0;', '            one = false && g && taylor_zero(c, g, var, a) && taylor_turns(c, g, var, a) != 0;')],
    "cx075-edge-turns": [("src/casim.c", '            one = g && taylor_zero(c, g, var, a) && taylor_turns(c, g, var, a) != 0;', '            one = g && taylor_zero(c, g, var, a);')],
    "cx075-edge-zero": [("src/casim.c", '            one = g && taylor_zero(c, g, var, a) && taylor_turns(c, g, var, a) != 0;', '            one = g && taylor_turns(c, g, var, a) != 0;')],
    "cx075-edge-no-corner": [("src/casim.c", '    if (f && !sgn_count(c, f, var, a)) return false;\n', '    (void)f;\n')],
    "cx075-edge-series": [("src/casim.c", '        c.st = taylor_ser(&c, a, xa, n, &w), f = 0;\n', '        c.st = taylor_ser(&c, a, xa, n, &w);\n')],
    "cx075-zero-too-deep": [("src/casim.c", "    else if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK;      /* e nested too deep for its sign: not known */\n", "")],
    # CAS 076
    "cx076-first-inf": [("src/casim.c", '    if (inf) lm_zside(c, raw, L, inf);', '    if (inf > 9) lm_zside(c, raw, L, inf);')],
    "cx076-limit": [("src/casim.c", 'L->a && (lm_zpass(c, raw, L) & 1) ? canon(c, raw) : f;', 'false && (lm_zpass(c, raw, L) & 1) ? canon(c, raw) : f;')],
    "cx076-typed": [("src/casim.c", '    lm_zside(c, raw, L, inf ? inf : side);\n    for (int r = 0;', '    for (int r = 0;')],
    "cx076-typed-end": [("src/casim.c", '    lm_zside(c, raw, L, inf ? inf : side);\n    for (int r = 0;', '    lm_zside(c, raw, L, side);\n    for (int r = 0;')],
    "cx076-shown": [("src/casim.c", 'contains(c, b, var) && lm_nonzero(c, b, L);', 'contains(c, b, var) && (lm_nonzero(c, b, L), true);')],
    "cx076-exponent": [("src/casim.c", 'z = c->st == CASIM_OK && contains(c, b, var) && lm_nonzero', 'z = c->st == CASIM_OK && lm_nonzero')],
    "cx076-known": [("src/casim.c", '            if (any_letter(c, v)) return lm_known(c, v) ? NEAR_NZ : 2;', '            if (any_letter(c, v)) return NEAR_NZ;')],
    "cx076-known-factor": [("src/casim.c", '    if (!contains(c, u, L->var)) return any_letter(c, u) ? lm_known(c, u) : lm_sgn', '    if (!contains(c, u, L->var)) return any_letter(c, u) ? true : lm_sgn')],
    "cx076-derivative": [("src/casim.c", 'for (int m = 0; m <= LIM_STEPS && c->st == CASIM_OK; m++) {\n            if (m) u', 'for (int m = 0; m < 1 && c->st == CASIM_OK; m++) {\n            if (m) u')],
    "cx076-near-odd": [("src/casim.c", 'm % 2 == 0 || L->side > 0 ? s : L->side ? -s : NEAR_NZ;', 'm % 2 == 0 || L->side > 0 ? s : s;')],
    "cx076-near-both": [("src/casim.c", '            return s == 2 || m % 2 == 0 || L->side > 0 ? s : L->side ? -s : NEAR_NZ;', '            return s == 2 || m % 2 == 0 || L->side > 0 ? s : -s;')],
    "cx076-known-walk": [("src/casim.c", 'lm_known(c, r.v) ? NEAR_NZ : 2;', '(lm_known(c, r.v), NEAR_NZ);')],
    "cx076-near-end": [("src/casim.c", '        if (L->side < 0) u = ib_at(c, u, L->var, neg(c, leaf(c, K_VAR, L->var)));\n', '        (void)neg;\n')],
    "cx076-near-walk": [("src/casim.c", '                if (m) return 2;\n                break;', '                return 2;')],
    "cx076-near-0-at-inf": [("src/casim.c", '        if (t == 0) t = L->a ? 2 : lm_sign_near(c, u, &M);', '        if (t == 0) t = 2;')],
    "cx076-factors": [("src/casim.c", '    else if (x->kind == K_MUL) {\n        y = true;\n        for (int i = 0; i < nd(c, u)->n && y; i++) y = lm_nonzero', '    else if (x->kind == K_MUL) {\n        y = false;\n        for (int i = 0; i < nd(c, u)->n && y; i++) y = lm_nonzero')],
    "cx076-factors-one": [("src/casim.c", 'i < nd(c, u)->n && y; i++) y = lm_nonzero(c, list', 'i < 1; i++) y = lm_nonzero(c, list')],
    "cx076-base": [("src/casim.c", '    if (x->kind == K_POW) y = lm_nonzero(c, x->a, L);', '    if (x->kind == K_POW) y = false;')],
    "cx076-never0": [("src/casim.c", '    y = y || td_never0(c, u);\n    c->depth--;', '    c->depth--;')],
    "cx076-left": [("src/casim.c", 'unk = raw_zpow(c, raw, L->var);', 'unk = false && raw_zpow(c, raw, L->var);')],
    "cx076-varies": [("src/casim.c", "if (T.k[r] == 'p' && td_unsure(c, T.e[r], &D, L, inf)) unk = true;", "if (T.k[r] == 'p' && td_unsure(c, T.e[r], &D, L, inf) && false) unk = true;")],
    "cx076-varies-shown": [("src/casim.c", "&& !lm_varies(c, e, L, inf);", "&& (lm_varies(c, e, L, inf), true);")],
    "cx076-varies-below": [("src/casim.c", "    return (s == -1 || s == NEAR_NZ) && !lm_varies", "    return (s == -1 || s == NEAR_NZ || s == 1) && !lm_varies")],
    "cx076-varies-side": [("src/casim.c", "    return (s == -1 || s == NEAR_NZ) && !lm_varies", "    return s == -1 && !lm_varies")],
    "cx076-varies-letter": [("src/casim.c", "D->k[0] != '>' || td_other(c, D->u[0], L->var) ||", "D->k[0] != '>' ||")],
    "cx076-varies-at-1": [("src/casim.c", '    for (int k = C_1; !y && one && k <= C_2', '    for (int k = C_1; !y && one && k < 0 && k <= C_2')],
    "cx076-varies-at-2": [("src/casim.c", '    for (int k = C_1; !y && one && k <= C_2', '    for (int k = C_1; !y && one && k <= C_1')],
    "cx076-one-formula": [("src/casim.c", "one = c->st == CASIM_OK && inf && lm_onepiece(c, e, L->var);", "one = c->st == CASIM_OK && inf && (lm_onepiece(c, e, L->var), true);")],
    "cx076-one-ln": [("src/casim.c", "y = !contains(c, ib_deriv(c, x->a), var);", "y = lm_onepiece(c, x->a, var);")],
    "cx076-one-power": [("src/casim.c", "? is_num(c, x->b) && val(c, x->b)->q == 1 && lm_onepiece(c, x->a, var) :", "? lm_onepiece(c, x->a, var) :")],
    "cx076-one-fn": [("src/casim.c", "        y = (1u << x->id) & (1u << F_EXP | 1u << F_ALOG | 1u << F_SIN |", "        y = (1u << x->id) & (1u << F_ASIN | 1u << F_EXP | 1u << F_ALOG | 1u << F_SIN |")],
    "cx076-alone": [("src/casim.c", '        if (taylor_alone(&c, var, a)) return', '        if (n > 99 && taylor_alone(&c, var, a)) return')],
    "cx076-order0": [("src/casim.c", '    if (n > 0 && (c.st == CASIM_OK || c.st == CASIM_UNDECIDED)', '    if ((c.st == CASIM_OK || c.st == CASIM_UNDECIDED)')],
    "cx076-undecided": [("src/casim.c", '    if (n > 0 && (c.st == CASIM_OK || c.st == CASIM_UNDECIDED)', '    if (n > 0 && c.st == CASIM_OK')],
    "cx076-dead": [("src/casim.c", '        none = lm_dead(c, &L, side);\n', '        none = lm_dead(c, &L, side) && false;\n')],
    "cx076-one-side": [("src/casim.c", '    for (int side = -1; side < 2 && none; side += 2) {', '    for (int side = 1; side < 2 && none; side += 2) {')],
    "cx076-left-side": [("src/casim.c", '    for (int side = -1; side < 2 && none; side += 2) {', '    for (int side = -1; side < 1 && none; side += 2) {')],
    "cx076-abs-off": [("src/casim.c", '            int s = lm_absnear(c, nd(c, q)->a, L);', '            int s = 0 * lm_absnear(c, nd(c, q)->a, L);')],
    "cx076-abs-room": [("src/casim.c", 'if (c->st == CASIM_OK && !(f & 2) && nd(c, q)->kind == K_RFN', 'if (c->st == CASIM_OK && nd(c, q)->kind == K_RFN')],
    "cx076-abs-order": [("src/casim.c", '    while (n-- > 0 && c->st == CASIM_OK) {  ', '    for (int k = n, m = 0; m < k && c->st == CASIM_OK; m++) {  '), ("src/casim.c", '        for (int i = 0; i < n; i++) q = nd(c, q)->a;', '        for (int i = 0; i < m && nd(c, q)->kind >= K_NEG; i++) q = nd(c, q)->a;\n        if (nd(c, q)->kind < K_NEG) break;')],
    "cx076-fside-value": [("src/casim.c", 'if (!lm_sided(&c, raw, &L) && lm_at(&c, f, &L, &v))', 'if (lm_at(&c, f, &L, &v))')],
    "cx076-fside-plus": [("src/casim.c", 'up = lm_walk(&c, lm_fside(&c, raw, f, &L, 1), &L);', 'up = lm_walk(&c, f, &L);')],
    "cx076-fside-minus": [("src/casim.c", 'dn = lm_walk(&c, lm_fside(&c, raw, f, &L, -1), &L);', 'dn = lm_walk(&c, f, &L);')],
    "cx076-each-side": [("src/casim.c", '    if (side || !L->a || !strstr(c->s, "ABS(")) {', '    if (1) {')],
    "cx076-value0": [("src/casim.c", '    if (c->val0 && z == 1 && s == 0) return;\n', '')],
    "cx076-rows": [("src/casim.c", '        if (n > 0 && c.st == CASIM_OK) taylor_rows(&c, &C, var, a);\n', '        if (n > 99) taylor_rows(&c, &C, var, a);\n')],
    "cx076-rows-order0": [("src/casim.c", '        if (n > 0 && c.st == CASIM_OK) taylor_rows(', '        if (c.st == CASIM_OK) taylor_rows(')],
    "cx076-rows-both": [("src/casim.c", '        bool both = !ok[!j];', '        bool both = true;')],
    "cx076-rows-one": [("src/casim.c", '        bool both = !ok[!j];', '        bool both = false;')],
    "cx076-mixed-slope": [("src/casim.c", '        if (c->st == CASIM_OK && sgn_count(c, g, L->var, L->a)) return 2; ', '        ')],
}


FRAME_CAUGHT = {"irat-hook-in-do-integrate"}       # its fault is a frame (the hook's locals in do_integrate's)


def run(cmd, cwd):
    return subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")


def main():
    anchors = sys.argv[1:] == ["--anchors"]
    if anchors and os.path.basename(os.path.dirname(ROOT)) == "mutants":
        return 0                    # a mutant's own copy: its anchor is gone by design
    names = [] if anchors else sys.argv[1:]
    names = names or list(MUTANTS)
    # every anchor once in its own file before an hour of builds: a refactor can copy or move a mutant's text
    stale = [f"{name}: its text appears {open(os.path.join(ROOT, path), encoding='utf-8').read().count(old)} times "
             f"in {path}" for name in names for path, old, new in MUTANTS[name]
             if open(os.path.join(ROOT, path), encoding="utf-8").read().count(old) != 1]
    if stale:
        print(("FAIL scripts/mutants.py: stale anchors" if anchors else "NOT RUN, stale anchors") + ":\n  " +
              "\n  ".join(stale))
        return 1
    if anchors:
        print(f"mutant anchors: {len(names)} mutants, each anchor found once")
        return 0
    # a copy can't fetch the core (CORE_REPO is relative), so make test there runs the developer tests only on a core
    # built here first; without one each copy's make test stops before them (the 414 on v1.0.0-rc6: six "survived")
    pin = os.path.join(ROOT, "build", "core", ".pin")
    want = open(os.path.join(ROOT, "CORE_PIN"), encoding="utf-8").read().strip()
    if not os.path.exists(pin) or open(pin, encoding="utf-8").read().strip() != want:
        print(f"NOT RUN, no core at {want[:7]} in build/: run make test here first")
        return 1
    survived = 0
    for name in names:
        tree = os.path.join(ROOT, "build", "mutants", name)
        shutil.rmtree(tree, ignore_errors=True)
        shutil.copytree(ROOT, tree, symlinks=True,
                        ignore=shutil.ignore_patterns(".git", "mutants", "s3", "device"))
        applied = True
        for path, old, new in MUTANTS[name]:
            src = os.path.join(tree, path)
            text = open(src, encoding="utf-8").read()
            if text.count(old) != 1:
                print(f"NOT APPLIED {name}: its text appears {text.count(old)} times in {path}")
                applied = False
                break
            open(src, "w", encoding="utf-8").write(text.replace(old, new))
        if not applied:
            survived += 1
            continue
        build = run(["make", "-s", "all"], tree)
        if build.returncode != 0:
            print(f"BUILD FAILED {name} (not counted):\n{build.stdout[-800:]}")
            survived += 1
            continue
        if name not in FRAME_CAUGHT:
            run([sys.executable, "scripts/frame-table.py", "--record"], tree)
        test = run(["make", "-s", "test"], tree)
        caught = [ln.split()[1] for ln in test.stdout.splitlines() if ln.startswith(("FAIL ", "REFUSED "))]
        if test.returncode != 0 and caught:
            print(f"caught   {name}: by {', '.join(c.rstrip(':') for c in caught)}")
            shutil.rmtree(tree, ignore_errors=True)
        elif test.returncode != 0:
            print(f"NOT TESTED {name} (make test stopped with no FAIL line, not counted):\n{test.stdout[-800:]}")
            survived += 1
        else:
            print(f"SURVIVED {name}")
            survived += 1
    print(f"{len(names) - survived} of {len(names)} mutants caught")
    return 1 if survived else 0


if __name__ == "__main__":
    sys.exit(main())
