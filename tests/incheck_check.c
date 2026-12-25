/* CAS 050's two guards that no input found reaches (work/050-inequalities.md §2.4 and §5): solve's roots were never
 * close enough for the order's bound, nor its walk wrong for the check by points, so each is reached here by construction.
 * The bound: two roots whose values are nearer than 8 times their error bounds are not ordered (in_cmp 0), and the
 * same roots farther apart are; f's sign at a point within its bound of a root is not decided (in_sign 0). The check:
 * a test build that negates the walk's signs before it, where every answer with a root must refuse (UNDECIDED, never
 * the spoiled set), and with no plant the same answers print. Not linked with the other tests (it includes
 * src/casim.c itself). CAS 071's conversion of an int64 is checked here too, at the edges no line reaches. */
static int mode;                    /* 0 as built, 1 every interval's sign negated */
#define CASIM_IN_PLANT(sg, m) do { if (mode == 1) for (int k_ = 0; k_ <= (m); k_++) (sg)[k_] = (int8_t)-(sg)[k_]; } while (0)
/* CAS 058: mode 4 puts put_ineq at the depth guard before a pure power's root is valued, so const_val stops there and
   sets NO_ROOM, which the line must keep (1.23.0 wrote UNDECIDED over it) */
#define CASIM_IN_DEPTH(c) do { if (mode == 4) (c)->depth = CASIM_DEPTH_MAX; } while (0)
/* CAS 051's bound (ruling 3, abacus #21835): modes 2 and 3 set the first real root of another factor beside a CAS 051
   root to that root's value plus 10^-32 (within 8 times their bounds) or plus 10^-20 (past them), after the sort */
static void bq_plant(void *rs_, int nr);
#define CASIM_BQ_PLANT(rs, nr) bq_plant((rs), (nr))
#include "../src/casim.c"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static void bq_plant(void *rs_, int nr)
{
    iroot *rs = rs_;
    if (mode < 2) return;
    for (int k = 1; k < nr; k++) {
        iroot *a = &rs[k - 1], *b = &rs[k];
        if ((a->irr >= BQ_C) == (b->irr >= BQ_C) || is_cplx(a) || is_cplx(b)) continue;
        iroot *o = a->irr >= BQ_C ? b : a, *q = o == a ? b : a;
        abn d;
        abn_pow10(&d, mode == 2 ? -32 : -20), abn_add(&o->v, &q->v, &d);
        return;
    }
}

static unsigned char arena[65536];
static int failed, checks;

#define CHECK(ok, ...) do { checks++; if (!(ok)) { failed++; printf("FAIL incheck_check: " __VA_ARGS__); printf("\n"); } } while (0)

static void is(const char *text, int m, casim_status want, const char *out_want)
{
    char out[256];
    casim_status st;
    mode = m;
    st = casim_solve(text, 'X' - 'A', CASIM_MODEL_35, CASIM_RAD, out, sizeof out, arena, sizeof arena);
    CHECK(st == want && (!out_want || strcmp(out, out_want) == 0), "solve %s (mode %d): status %d \"%s\", want %d \"%s\"",
          text, m, (int)st, out, (int)want, out_want ? out_want : "");
}

/* a quadratic irrational root (A + B√r)/D at value v */
static iroot qroot(int64_t A, int64_t B, int64_t r, int64_t D, abn v)
{
    iroot x = {1, 0, 1, A, B, r, D, 1, {{0}}};
    x.v = v;
    return x;
}

int main(void)
{
    static const struct { const char *text, *out; } answers[] = {
        {"X^2-3×X+2<0", "SOLVED: 1<X<2"}, {"X^2-3×X+2≥0", "SOLVED: X≤1; X≥2"}, {"2×X+3>7", "SOLVED: X>2"},
        {"X^2×(X-2)×(X-3)≤0", "SOLVED: X=0; 2≤X≤3"}, {"(X-1)^2>0", "SOLVED: X<1; X>1"},
        {"(X^2-2)×(X^2-3)<0", "SOLVED: -SQRT(3)<X<-SQRT(2); SQRT(2)<X<SQRT(3)"}, {"X^3<2", "SOLVED: X<2^(1÷3)"},
        {"-X^4+2≥0", "SOLVED: -2^(1÷4)≤X≤2^(1÷4)"}, {"X^2+1>0", "EVERY X"}};
    for (int i = 0; i < (int)(sizeof answers / sizeof answers[0]); i++) {
        is(answers[i].text, 0, CASIM_OK, answers[i].out);
        is(answers[i].text, 1, CASIM_UNDECIDED, "");          /* the walk spoiled: the check refuses */
    }

    /* the order's bound: √2 against (1+√3)/2 set 10^-32 and 10^-20 above it (8 times the two bounds is about 1.6×10^-31) */
    static ineq_ws W;
    static iroot r[2];
    abn two = abn_from_int(2), s2, d, t;
    abn_sqrt(&s2, &two);
    W.r = r;
    abn_pow10(&d, -32), abn_add(&t, &s2, &d);
    r[0] = qroot(0, 1, 2, 1, s2), r[1] = qroot(1, 1, 3, 2, t);
    W.e[0] = in_err(&r[0]), W.e[1] = in_err(&r[1]);
    CHECK(in_cmp(&W, 0, 1) == 0 && in_cmp(&W, 1, 0) == 0, "roots 10^-32 apart ordered: %d %d", in_cmp(&W, 0, 1), in_cmp(&W, 1, 0));
    abn_pow10(&d, -20), abn_add(&r[1].v, &s2, &d);
    CHECK(in_cmp(&W, 0, 1) == -1 && in_cmp(&W, 1, 0) == 1, "roots 10^-20 apart not ordered: %d %d", in_cmp(&W, 0, 1), in_cmp(&W, 1, 0));

    /* f's sign: X^2-2 at √2 to 34 digits is within its bound; at 1 and 2 it is decided */
    static const ipoly f = {2, {-2, 0, 1}};
    CHECK(in_sign(&f, &s2) == 0, "X^2-2 at sqrt(2) decided: %d", in_sign(&f, &s2));
    t = abn_from_int(1);
    CHECK(in_sign(&f, &t) == -1, "X^2-2 at 1: %d", in_sign(&f, &t));
    CHECK(in_sign(&f, &two) == 1, "X^2-2 at 2: %d", in_sign(&f, &two));

    /* CAS 051's bound through solve: X=3 set beside -SQRT(2)+SQRT(3) */
    static const char *const bq = "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=3; X=SQRT(2)+SQRT(3)";
    is("(X-3)×(X^4-10×X^2+1)", 0, CASIM_OK, bq);
    is("(X-3)×(X^4-10×X^2+1)", 2, CASIM_UNDECIDED, "");          /* 10^-32 apart: not ordered */
    is("(X-3)×(X^4-10×X^2+1)", 3, CASIM_OK, bq);                  /* 10^-20 apart: ordered, the same line */
    /* CAS 058: a pure power's roots valued at the depth guard keep its NO_ROOM; a line that never values one is unmoved */
    is("X^4<9÷2", 0, CASIM_OK, "SOLVED: -2^(3÷4)×SQRT(3)÷2<X<2^(3÷4)×SQRT(3)÷2");
    is("X^4<9÷2", 4, CASIM_NO_ROOM, "");
    is("X^3<5", 0, CASIM_OK, "SOLVED: X<5^(1÷3)");
    is("X^3<5", 4, CASIM_NO_ROOM, "");
    is("X^2-3×X+2<0", 4, CASIM_OK, "SOLVED: 1<X<2");

    /* and on constructed roots: √2+√3 (BQ_SUM) beside a quadratic root 10^-32 and 10^-20 above it; two of CAS 051's
       as close are one biquadratic's, not judged; a complex pair beside a CAS 051 pair, the real parts equal, decided
       by |imaginary part| only where those differ past the bound */
    static iroot b2[2];
    abn s3, v;
    t = abn_from_int(3), abn_sqrt(&s3, &t), abn_add(&v, &s2, &s3);
    b2[0] = qroot(1, 1, 2, 1, v), b2[0].irr = BQ_SUM, b2[0].A = 1, b2[0].p = 2, b2[0].B = 1, b2[0].r = 3, b2[0].D = 1;
    abn_pow10(&d, -32), abn_add(&t, &v, &d), b2[1] = qroot(1, 1, 5, 1, t);
    CHECK(!bq_sorted(b2, 2), "a CAS 051 root and another 10^-32 apart sorted");
    abn_pow10(&d, -20), abn_add(&b2[1].v, &v, &d);
    CHECK(bq_sorted(b2, 2), "a CAS 051 root and another 10^-20 apart not sorted");
    b2[1] = b2[0], b2[1].B = -1;
    CHECK(bq_sorted(b2, 2), "two CAS 051 roots judged by the bound");
    b2[0] = qroot(1, 1, 3, 2, abn_from_int(1)), b2[0].irr = BQ_C, b2[0].A = 1, b2[0].p = 1, b2[0].B = 1, b2[0].r = 3,
    b2[0].D = 2;                                                     /* (1 + √3 i)/2, |im| √3/2 */
    b2[1] = qroot(1, 1, 3, 2, abn_from_int(1)), b2[1].irr = 2;      /* a quadratic's pair, real part 1 too */
    b2[1].A = 2, b2[1].B = 1, b2[1].r = 3, b2[1].D = 2;              /* |im| √3/2: equal */
    CHECK(!bq_sorted(b2, 2), "complex roots with equal parts sorted");
    b2[1].B = 2;                                                     /* |im| √3: apart */
    CHECK(bq_sorted(b2, 2), "complex roots apart in |im| not sorted");

    /* CAS 071: abn_of is exact for every int64, on both sides of the int32 it takes in one step, and rat_abn with it */
    static const int64_t edge[] = {0, 1, 999999999, 1000000000, 2147483647, 2147483648, 2147483649, 4294967295, 4294967296, 999999999999999999,
                                   1000000000000000000, 2147483647999999999, 2147483648000000000, 4294967296000000000,
                                   4611686018427387903, 4611686018427387904, 5000000000000000000, INT64_MAX, INT64_MIN};
    for (int i = 0; i < 2 * (int)(sizeof edge / sizeof edge[0]); i++) {
        int64_t n = i & 1 && edge[i / 2] != INT64_MIN ? -edge[i / 2] : edge[i / 2];
        char text[24];
        abn w = abn_zero(), ten = abn_from_int(10), one, got = abn_of(n);
        snprintf(text, sizeof text, "%" PRId64, n);
        for (const char *q = text + (n < 0); *q; q++) one = abn_from_int(*q - '0'), abn_mul(&w, &w, &ten), abn_add(&w, &w, &one);
        if (n < 0) w = abn_neg(&w);
        CHECK(abn_cmp(&got, &w) == 0, "abn_of(%s)", text);
        rat r = {n, 1};
        CHECK(rat_abn(&r, &got) && abn_cmp(&got, &w) == 0, "rat_abn(%s)", text);
        if (n <= 0) continue;
        r = (rat){-1, n}, one = abn_from_int(-1), abn_div(&w, &one, &w);
        CHECK(rat_abn(&r, &got) && abn_cmp(&got, &w) == 0, "rat_abn(-1/%s)", text);
    }

    printf("checks: %d failed: %d\n", checks, failed);
    return failed != 0;
}
