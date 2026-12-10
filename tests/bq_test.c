/* Unit CAS 051: biquadratics (work/051-biquadratics.md, abacus #21697). abacus's rows exactly, both forms and every
 * status; then seeded biquadratics, alone and times a linear factor or X^k, each printed root's TEXT evaluated on the
 * core (the firmware's own reader, ruling 1's condition: the 1E-24 read-back sees the value casim computed, this the
 * text it printed) and matched to the formula's roots with its multiplicity, without and with CASIM_COMPLEX, in
 * CAS 020's order, the count and the one PARTIAL case ruling 2 keeps. */
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "casim.h"
#include "check.h"
#include "coreeval.h"

#define OUT 4096
static unsigned char arena[65536];

static casim_status solve_bits(const char *eqn, int bits, size_t room, char *out)
{
    casim_req rq = {CASIM_SOLVE, eqn, CASIM_MODEL_35, 'X' - 'A', NULL, 0, CASIM_RAD | bits, NULL};
    return casim_run(&rq, out, OUT, arena, room);
}

static void is(const char *eqn, int bits, const char *want)
{
    char out[OUT];
    casim_status st = solve_bits(eqn, bits, sizeof arena, out);
    CHECK(st == CASIM_OK && strcmp(out, want) == 0, "solve %s (bits %d): %d \"%s\", want \"%s\"", eqn, bits, (int)st,
          out, want);
}

static void rows(void)
{
    /* §3's forms: denested, nested, complex, imaginary */
    is("X^4-10×X^2+1", 0, "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)");
    is("X^4-4×X^2+1", 0, "SOLVED: X=(-SQRT(2)-SQRT(6))÷2; X=(SQRT(2)-SQRT(6))÷2; X=(-SQRT(2)+SQRT(6))÷2; "
                         "X=(SQRT(2)+SQRT(6))÷2");
    is("X^4-4×X^2+2", 0, "SOLVED: X=-SQRT(2+SQRT(2)); X=-SQRT(2-SQRT(2)); X=SQRT(2-SQRT(2)); X=SQRT(2+SQRT(2))");
    is("29×X^4-77×X^2+43", 0, "SOLVED: X=-SQRT((77+SQRT(941))÷58); X=-SQRT((77-SQRT(941))÷58); "
                              "X=SQRT((77-SQRT(941))÷58); X=SQRT((77+SQRT(941))÷58)");
    is("X^4-X^2+1", CASIM_COMPLEX, "SOLVED: X=(-SQRT(3)-0i1)÷2; X=(-SQRT(3)+0i1)÷2; X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2");
    is("X^4+4×X^2+2", CASIM_COMPLEX, "SOLVED: X=-SQRT(2-SQRT(2))×0i1; X=SQRT(2-SQRT(2))×0i1; X=-SQRT(2+SQRT(2))×0i1; "
                                     "X=SQRT(2+SQRT(2))×0i1");
    is("X^4+10×X^2+1", CASIM_COMPLEX, "SOLVED: X=(SQRT(2)-SQRT(3))×0i1; X=(-SQRT(2)+SQRT(3))×0i1; "
                                      "X=(-SQRT(2)-SQRT(3))×0i1; X=(SQRT(2)+SQRT(3))×0i1");
    /* §8: abacus's (f) */
    is("-X^4+10×X^2-1", 0, "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)");
    is("X^4-2×X^2-1", 0, "SOLVED, 2 CPLX: X=-SQRT(1+SQRT(2)); X=SQRT(1+SQRT(2))");
    is("X^4-2×X^2-1", CASIM_COMPLEX, "SOLVED: X=-SQRT(1+SQRT(2)); X=SQRT(1+SQRT(2)); X=-SQRT(-1+SQRT(2))×0i1; "
                                     "X=SQRT(-1+SQRT(2))×0i1");
    is("X^4-2", 0, "SOLVED, 2 CPLX: X=-2^(1÷4); X=2^(1÷4)");                       /* b = 0: CAS 041's */
    is("X^4-5×X^2", 0, "SOLVED: X=-SQRT(5); X=0 (MULT 2); X=SQRT(5)");            /* c = 0: as 1.16.0 */
    is("X^4+4×X^2+2", 0, "NO REAL ROOTS");
    is("X^4+X^2+2", 0, "NO REAL ROOTS");
    is("X^4+X^2+2", CASIM_COMPLEX, "PARTIAL, DEGREE 4 LEFT");                       /* ruling 2 */
    is("X^4=10×X^2-1", 0, "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)");
    is("X^4+3×X^3-10×X^2+1", 0, "PARTIAL, DEGREE 4 LEFT");                         /* not even */
    /* §7: products, and the pure powers CAS 043 keeps (§1) */
    is("(X-1)×(X^4-10×X^2+1)", 0, "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=1; "
                                  "X=SQRT(2)+SQRT(3)");
    is("X^2×(X^4-4×X^2+2)", 0, "SOLVED: X=-SQRT(2+SQRT(2)); X=-SQRT(2-SQRT(2)); X=0 (MULT 2); X=SQRT(2-SQRT(2)); "
                               "X=SQRT(2+SQRT(2))");
    is("(X^4-10×X^2+1)×(X^4-4×X^2+2)", 0, "PARTIAL, DEGREE 8 LEFT");
    is("X^6+1", CASIM_COMPLEX, "SOLVED: X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2; X=-0i1; X=0i1; X=(-SQRT(3)-0i1)÷2; "
                               "X=(-SQRT(3)+0i1)÷2");
    is("X^12-1", CASIM_COMPLEX, "SOLVED, 10 CPLX: X=-1; X=1");
    is("X^8+X^2", CASIM_COMPLEX, "SOLVED: X=0 (MULT 2); X=(-SQRT(3)-0i1)÷2; X=(-SQRT(3)+0i1)÷2; X=-0i1; X=0i1; "
                                 "X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2");
    is("X^8+X^2", 0, "SOLVED, 6 CPLX: X=0 (MULT 2)");
    /* relations: put_ineq orders them (§7 (d)) */
    is("X^4-10×X^2+1<0", 0, "SOLVED: -SQRT(2)-SQRT(3)<X<SQRT(2)-SQRT(3); -SQRT(2)+SQRT(3)<X<SQRT(2)+SQRT(3)");
    is("X^4+4×X^2+2>0", 0, "EVERY X");
    /* the complex bit doesn't apply to a relation (CAS 050): ruling 2's case, a complex Y and Y < 0 print as without */
    is("X^4+X^2+2>0", CASIM_COMPLEX, "EVERY X");
    is("(X-1)×(X^4+X^2+2)≥0", CASIM_COMPLEX, "SOLVED: X≥1");
    is("X^4-X^2+1>0", CASIM_COMPLEX, "EVERY X");
    is("X^4-2×X^2-1>0", CASIM_COMPLEX, "SOLVED: X<-SQRT(1+SQRT(2)); X>SQRT(1+SQRT(2))");
}

/* §7 (e): the BIQUADRATIC page, just before ANSWER, where the answer isn't PARTIAL, and no page where it is */
static void page(const char *eqn, int bits, const char *want)
{
    casim_req rq = {CASIM_SOLVE, eqn, CASIM_MODEL_35, 'X' - 'A', NULL, 0, CASIM_RAD | bits, NULL};
    casim_step_info info;
    char out[OUT];
    bool seen = false;
    int count;
    CHECK(casim_step(&rq, -1, 0, &info, out, sizeof out, arena, sizeof arena) == CASIM_OK, "steps %s", eqn);
    count = info.count;
    for (int k = 0; k < count; k++)
        if (casim_step(&rq, k, 0, &info, out, sizeof out, arena, sizeof arena) == CASIM_OK &&
            info.rule == CASIM_RULE_BIQUADRATIC) {
            seen = true;
            CHECK(want && k == count - 2 && strcmp(out, want) == 0, "steps %s (bits %d): page %d of %d \"%s\", want %s",
                  eqn, bits, k, count, out, want ? want : "none");
        }
    CHECK(seen == (want != NULL), "steps %s (bits %d): %s page", eqn, bits, seen ? "a" : "no");
}

static void pages(void)
{
    page("X^4-10×X^2+1", 0, "X^4-10×X^2+1=0: X^2=5-2×SQRT(6); X^2=5+2×SQRT(6)");
    page("X^4-X^2+1", 0, "X^4-X^2+1=0: NO REAL ROOTS");
    page("X^4-X^2+1", CASIM_COMPLEX, "X^4-X^2+1=0: X^2=(1-SQRT(3)×0i1)÷2; X^2=(1+SQRT(3)×0i1)÷2");
    page("X^4+X^2+2", 0, "X^4+X^2+2=0: NO REAL ROOTS");
    page("X^4+X^2+2", CASIM_COMPLEX, NULL);                                        /* ruling 2: PARTIAL, no page */
    page("X^6+1", CASIM_COMPLEX, NULL);                                            /* CAS 043's PURE POWER page */
}

/* the roots after "...: ", each with its multiplicity; their count */
static int split(char *out, char **root, int *mult, int max)
{
    char *p = strstr(out, ": ");
    int n = 0;
    if (!p) return 0;
    p += 2;
    while (*p && n < max) {
        char *e = strstr(p, "; "), *m;
        if (e) *e = '\0';
        if (strncmp(p, "X=", 2) != 0) return -1;
        root[n] = p + 2, mult[n] = 1;
        if ((m = strstr(root[n], " (MULT ")) != NULL) mult[n] = atoi(m + 7), *m = '\0';
        n++;
        if (!e) break;
        p = e + 2;
    }
    return n;
}

/* the nested form: a SQRT whose argument has a sum in it (SQRT(2+SQRT(2)), SQRT((77+SQRT(941))÷58)) */
static int nested(const char *r)
{
    for (const char *p = strstr(r, "SQRT("); p; p = strstr(p + 1, "SQRT(")) {
        const char *q = p + 5;
        if (*q == '(') return 1;
        if (*q == '-') q++;
        while (*q >= '0' && *q <= '9') q++;
        if (*q == '+' || *q == '-') return 1;
    }
    return 0;
}

static long double complex csq(long double complex z)
{
    if (cimagl(z) == 0) return creall(z) >= 0 ? sqrtl(creall(z)) : sqrtl(-creall(z)) * I;
    return csqrtl(z);
}

static bool near(long double complex a, long double complex b)
{
    return cabsl(a - b) <= 1e-13L * (1 + cabsl(b));
}

/* x may print before y (CAS 020's order) */
static bool before(long double complex x, long double complex y)
{
    bool cx = fabsl(cimagl(x)) > 1e-13L * (1 + cabsl(x)), cy = fabsl(cimagl(y)) > 1e-13L * (1 + cabsl(y));
    if (cx != cy) return !cx;
    if (fabsl(creall(x) - creall(y)) > 1e-13L * (1 + fabsl(creall(x)))) return creall(x) < creall(y);
    if (!cx) return false;
    if (fabsl(fabsl(cimagl(x)) - fabsl(cimagl(y))) > 1e-13L * (1 + fabsl(cimagl(x))))
        return fabsl(cimagl(x)) < fabsl(cimagl(y));
    return cimagl(x) < cimagl(y);
}

static void seeded(void)
{
    unsigned s = 51;
    int judged = 0, bad = 0, forms[2] = {0, 0};
    for (int t = 0; t < 1500; t++) {
        long a, b, c, d, k;
        char text[160], out[OUT], *root[16];
        long double complex want[8];
        int nw = 0, mult[16];
        s = s * 1103515245u + 12345u, a = (long)(s >> 16) % 12 + 1;
        s = s * 1103515245u + 12345u, b = (long)(s >> 16) % 161 - 80;
        if ((s >> 8) & 1) {                                             /* a×c a square: the denested form */
            s = s * 1103515245u + 12345u, k = (long)(s >> 16) % 12 + 1;
            c = a * k * k * (((s >> 4) & 3) ? 1 : -1);
        } else s = s * 1103515245u + 12345u, c = (long)(s >> 16) % 121 - 60;
        d = b * b - 4 * a * c;
        if (!b || !c || !d) continue;
        {
            long r = (long)sqrtl((long double)(d > 0 ? d : 0)), g = a;
            for (long u = labs(b), v; u; v = g % u, g = u, u = v) {}
            for (long u = labs(c), v; u; v = g % u, g = u, u = v) {}
            if ((d > 0 && r * r == d) || g != 1) continue;
        }
        for (int sg = -1; sg <= 1; sg += 2) {
            long double complex y = (-(long double)b + sg * csq((long double)d)) / (2.0L * (long double)a), w = csq(y);
            want[nw++] = w, want[nw++] = -w;
        }
        s = s * 1103515245u + 12345u;
        if ((s >> 16) % 4 == 0) {
            long p = (long)(s >> 20) % 19 - 9;
            snprintf(text, sizeof text, "(X%s%ld)×(%ld×X^4%+ld×X^2%+ld)", p >= 0 ? "-" : "+", labs(p), a, b, c);
            want[nw++] = (long double)p;
        } else snprintf(text, sizeof text, "%ld×X^4%+ld×X^2%+ld", a, b, c);
        for (int cxb = 0; cxb <= 1; cxb++) {
            casim_status st = solve_bits(text, cxb ? CASIM_COMPLEX : 0, sizeof arena, out);
            long double complex got[16];
            int ng = 0, nreal = 0, nr;
            bool ok = st == CASIM_OK, used[8] = {false};
            if (st == CASIM_TOO_LONG) continue;
            judged++;
            for (int i = 0; i < nw; i++) nreal += fabsl(cimagl(want[i])) <= 1e-13L * (1 + cabsl(want[i]));
            if (ok && strncmp(out, "PARTIAL", 7) == 0) {
                ok = cxb && d < 0;                                         /* ruling 2: a×c not a square */
                for (long m = 1; ok && m * m <= a * c; m++) ok = m * m != a * c;
                if (!ok && bad++ < 6) CHECK(false, "%s (bits %d): \"%s\"", text, cxb, out);
                continue;
            }
            if (ok && strcmp(out, "NO REAL ROOTS") == 0) {
                if (cxb || nreal) ok = false;
                if (!ok && bad++ < 6) CHECK(false, "%s (bits %d): \"%s\"", text, cxb, out);
                continue;
            }
            if (ok) {
                const char *cp = strstr(out, " CPLX");
                int count = cp ? atoi(strchr(out, ',') + 2) : 0;
                ok = cxb ? !cp : count == nw - nreal;
            }
            nr = ok ? split(out, root, mult, 16) : 0;
            ok = ok && nr > 0;
            for (int i = 0; i < nr && ok; i++) {
                ab_val v;
                if (ce_eval_val(root[i], &v) != ABN_OK) {
                    ok = false;
                    break;
                }
                got[i] = strtold(ce_text(&v.re), NULL) + strtold(ce_text(&v.im), NULL) * I;
                forms[nested(root[i])] += !!strstr(root[i], "SQRT(");
                for (int m = 0; m < mult[i]; m++) {
                    int j = 0;
                    while (j < nw && (used[j] || !near(got[i], want[j]) ||
                                      (!cxb && fabsl(cimagl(want[j])) > 1e-13L * (1 + cabsl(want[j])))))
                        j++;
                    if (j == nw) ok = false;
                    else used[j] = true, ng++;
                }
                if (i > 0 && !before(got[i - 1], got[i])) ok = false;
            }
            if (ok && ng != (cxb ? nw : nreal)) ok = false;
            if (!ok && bad++ < 6) CHECK(false, "%s (bits %d): %d \"%s\"", text, cxb, (int)st, out);
        }
    }
    printf("biquadratics: %d answers judged on the core by their text, %d wrong\n", judged, bad);
    CHECK(bad == 0 && judged > 2000 && forms[0] > 100 && forms[1] > 100, "%d judged, %d wrong, forms %d %d", judged,
          bad, forms[0], forms[1]);
}

int main(void)
{
    ce_init();
    ce_angle(CASIM_RAD);
    rows();
    pages();
    seeded();
    return check_done();
}
