/* CAS 050's two guards that no answer reaches (work/050-inequalities.md §2.4 and §5): solve's roots are never close
 * enough for the order's bound, nor its walk wrong for the check by points, so each is reached here by construction.
 * The bound: two roots whose values are nearer than 8 times their error bounds are not ordered (in_cmp 0), and the
 * same roots farther apart are; f's sign at a point within its bound of a root is not decided (in_sign 0). The check:
 * a test build that negates the walk's signs before it, where every answer with a root must refuse (UNDECIDED, never
 * the spoiled set), and with no plant the same answers print. Not linked with the other tests (it includes
 * src/casim.c itself). */
static int mode;                    /* 0 as built, 1 every interval's sign negated */
#define CASIM_IN_PLANT(sg, m) do { if (mode == 1) for (int k_ = 0; k_ <= (m); k_++) (sg)[k_] = (int8_t)-(sg)[k_]; } while (0)
#include "../src/casim.c"

#include <stdio.h>
#include <string.h>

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

    printf("checks: %d failed: %d\n", checks, failed);
    return failed != 0;
}
