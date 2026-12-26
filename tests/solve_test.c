/* Unit CAS 005: exact polynomial solving (work/005-solve.md, with abacus's #4841 and #4843). Each status and
 * each root form as exact text; the refusals; the STU stamp; the edges abacus named (a true factor at the
 * coefficient bound, near-coincident roots, an irreducible quartic with real roots); and seeded polynomials
 * built from known factors, each printed root evaluated on the core and matched by value to the factors it
 * was built from, with its multiplicity, and the status and the degree left checked against the
 * construction. CAS 020: the same polynomials with CASIM_COMPLEX, every root real and complex judged by its value on
 * the core and its place in the answer, and the unit's examples exactly, each root making its equation 0 on the core.
 * CAS 028: without the bit, the roots it would print as ", n CPLX" in the status where the line fits; each route
 * exactly, the 191 B boundary byte for byte, and n on the seeded polynomials against their construction and against the
 * same polynomial's answer with the bit. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "casim.h"
#include "check.h"
#include "coreeval.h"

#define OUT 4096
static unsigned char arena[65536];

static casim_status solve_bits(const char *eqn, int var, int model, int bits, char *out)
{
    casim_req rq = {CASIM_SOLVE, eqn, model, var, NULL, 0, CASIM_RAD | bits, NULL};
    return casim_run(&rq, out, OUT, arena, sizeof arena);
}

static casim_status solve(const char *eqn, int var, int model, char *out)
{
    return solve_bits(eqn, var, model, 0, out);
}

static void is(const char *eqn, const char *want)
{
    char out[OUT];
    casim_status st = solve(eqn, 'X' - 'A', CASIM_MODEL_35, out);
    CHECK(st == CASIM_OK && strcmp(out, want) == 0, "solve %s: %d \"%s\", want \"%s\"", eqn, (int)st, out, want);
}

static void refused(const char *eqn, casim_status want)
{
    char out[OUT];
    casim_status st = solve(eqn, 'X' - 'A', CASIM_MODEL_35, out);
    CHECK(st == want && out[0] == '\0', "solve %s: %d \"%s\", want status %d", eqn, (int)st, out, (int)want);
}

static void exact(void)
{
    char out[OUT];
    /* rational roots, ascending, each once */
    is("X^2-5×X+6", "SOLVED: X=2; X=3");
    is("X^2-5×X+6=0", "SOLVED: X=2; X=3");
    is("X^2=5×X-6", "SOLVED: X=2; X=3");
    is("2×X^2-5×X-3", "SOLVED: X=-1÷2; X=3");
    is("X", "SOLVED: X=0");
    is("X^3-X", "SOLVED: X=-1; X=0; X=1");
    is("0.5×X-0.25", "SOLVED: X=1÷2");                    /* decimals cleared exactly */
    is("X÷3-2÷7", "SOLVED: X=6÷7");
    /* multiplicities */
    is("(X-1)^2×(X+2)", "SOLVED: X=-2; X=1 (MULT 2)");
    is("X^3", "SOLVED: X=0 (MULT 3)");
    is("(X^2-2)^2", "SOLVED: X=-SQRT(2) (MULT 2); X=SQRT(2) (MULT 2)");
    /* quadratic irrationals, (a±b×SQRT(r))÷d in lowest terms */
    is("X^2-2", "SOLVED: X=-SQRT(2); X=SQRT(2)");
    is("2×X^2-1", "SOLVED: X=-SQRT(2)÷2; X=SQRT(2)÷2");
    is("X^2-X-3", "SOLVED: X=(1-SQRT(13))÷2; X=(1+SQRT(13))÷2");
    is("X^2-2×X-1", "SOLVED: X=1-SQRT(2); X=1+SQRT(2)");
    is("X^2-6×X+1", "SOLVED: X=3-2×SQRT(2); X=3+2×SQRT(2)");
    is("X^4-5×X^2+6", "SOLVED: X=-SQRT(3); X=-SQRT(2); X=SQRT(2); X=SQRT(3)");      /* (X^2-2)(X^2-3) */
    is("(X-1)×(X^2-2×X-1)", "SOLVED: X=1-SQRT(2); X=1; X=1+SQRT(2)");
    /* the statuses, by the factorization over Q */
    is("X^2+1", "NO REAL ROOTS");
    is("(X^2+1)×(X^2+X+1)", "NO REAL ROOTS");
    is("(X-1)×(X^2+1)", "SOLVED, 2 CPLX: X=1");           /* a quadratic without real roots adds no root (CAS 028) */
    is("X^3-2", "SOLVED, 2 CPLX: X=2^(1÷3)");                 /* CAS 041: a pure power, solved whole */
    is("(X-1)×(X^3-2)", "PARTIAL, DEGREE 3 LEFT: X=1");
    is("(X^3-2)^2", "PARTIAL, DEGREE 6 LEFT");
    is("X^4-10×X^2+1", "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)");   /* CAS 051 */
    is("3=0", "NO SOLUTION");
    is("X=X+1", "NO SOLUTION");
    is("X-X", "EVERY X");
    is("0", "EVERY X");
    /* another variable */
    CHECK(solve("T^2-4", 'T' - 'A', CASIM_MODEL_35, out) == CASIM_OK && strcmp(out, "SOLVED: T=-2; T=2") == 0,
          "solve T^2-4 in T: \"%s\"", out);
    /* the stamp (rule 7): X^3^2-1 is X^9-1 read as STU, X^6-1 read as 35 */
    CHECK(solve("X^3^2-1", 'X' - 'A', CASIM_MODEL_STU, out) == CASIM_OK && strcmp(out, "SOLVED, 8 CPLX: X=1") == 0,
          "solve X^3^2-1 (STU): \"%s\"", out);
    CHECK(solve("X^3^2-1", 'X' - 'A', CASIM_MODEL_35, out) == CASIM_OK && strcmp(out, "SOLVED, 4 CPLX: X=-1; X=1") == 0,
          "solve X^3^2-1 (35): \"%s\"", out);
    /* the refusals */
    refused("SIN(X)-1", CASIM_NOT_POLYNOMIAL);
    is("1÷X-2", "SOLVED: X=1÷2");                         /* CAS 057: X in a denominator, under a root, a power */
    is("SQRT(X)-2", "SOLVED: X=4");
    is("X^0.5-2", "SOLVED: X=4");
    is("X^(-1)+1", "SOLVED: X=-1");
    refused("X^Y-1", CASIM_NOT_POLYNOMIAL);
    is("Y×X-1", "SOLVED: X=1÷Y; Y≠0");                   /* CAS 038: letters, linear in X (letters()) */
    is("π×X-1", "SOLVED: X=1÷π");
    refused("SQRT(2)×X-1", CASIM_NOT_NUMERIC);
    is("X^2+Y", "SOLVED: X=SQRT(-Y); X=-SQRT(-Y); Y≤0");   /* CAS 041 (quads()) */
    refused("X^13-1", CASIM_NO_ROOM);                     /* degree past 12 */
    refused("20000000×X-1", CASIM_NO_ROOM);               /* a coefficient past 10^7 after clearing */
    refused("X÷20000000-1", CASIM_NO_ROOM);
    CHECK(solve("2X", 'X' - 'A', CASIM_MODEL_35, out) == CASIM_SYNTAX && strcmp(out, "1") == 0, "solve 2X: \"%s\"", out);
    /* too long: twelve irrational roots */
    CHECK(solve("(X^2-X-3)×(X^2-X-5)×(X^2-X-7)×(X^2-X-11)×(X^2-X-13)×(X^2-X-17)", 'X' - 'A', CASIM_MODEL_35, out) ==
              CASIM_TOO_LONG && out[0] == '\0',
          "twelve irrational roots: \"%.60s\"", out);
    /* bad arguments */
    {
        casim_req rq = {CASIM_SOLVE, "X", CASIM_MODEL_35, 26, NULL, 0, CASIM_RAD, NULL};
        CHECK(casim_run(&rq, out, OUT, arena, sizeof arena) == CASIM_BAD_ARG, "var 26 accepted");
    }
    CHECK(casim_solve("X^2-1", 'X' - 'A', CASIM_MODEL_35, CASIM_RAD, out, OUT, arena, sizeof arena) == CASIM_OK &&
              strcmp(out, "SOLVED: X=-1; X=1") == 0,
          "casim_solve X^2-1: \"%s\"", out);
}

/* abacus #4843: the edges. */
static void edges(void)
{
    /* a true linear factor at the bound (p, q near 10^7) beside a near-coincident root (9999973/9999991 by 1) */
    /* CAS 060: (X^11+1)÷(X+1), the rest, has no real root */
    is("9999991×X^12-9999973×X^11+9999991×X-9999973", "SOLVED, 10 CPLX: X=-1; X=9999973÷9999991");
    is("(9999991×X-9999973)×(X+1)", "SOLVED: X=-1; X=9999973÷9999991");
    refused("(9999991×X-9999973)×(X-1)", CASIM_NO_ROOM);        /* its middle coefficient is past 10^7 */
    /* two rational roots 2E-7 apart, every coefficient under 10^7: ordered by value */
    is("(2236×X-2235)×(2235×X-2234)", "SOLVED: X=2234÷2235; X=2235÷2236");
    /* f at ±10^7 with a quotient that climbs past it: (X-1)×g, g rising to 5×10^7 */
    {
        char t[1024], out[OUT];
        long long g[12], a[13];
        int len = 0;
        for (int i = 0; i < 12; i++) g[i] = 10000000LL * (i < 6 ? i + 1 : 12 - i) - 3;
        a[0] = -g[0];
        for (int i = 1; i < 12; i++) a[i] = g[i - 1] - g[i];
        a[12] = g[11];
        for (int i = 12; i >= 0; i--)
            len += snprintf(t + len, sizeof t - (size_t)len, "%s%lld×X^%d", i == 12 || a[i] < 0 ? "" : "+", a[i], i);
        CHECK(solve(t, 'X' - 'A', CASIM_MODEL_35, out) == CASIM_OK && strstr(out, "X=1") != NULL, "%s: \"%s\"", t, out);
    }
    /* an irreducible quartic with real roots, times a rational and a quadratic root pair */
    is("(X^4-10×X^2+1)×(2×X+1)×(X^2-3)", "SOLVED: X=-SQRT(2)-SQRT(3); X=-SQRT(3); X=-1÷2; X=SQRT(2)-SQRT(3); "
       "X=-SQRT(2)+SQRT(3); X=SQRT(3); X=SQRT(2)+SQRT(3)");                  /* CAS 051: among the others, by value */
}

/* The review of 93daf60: every multiplicity. (q X - p)^m for m = 1..12, exact text wherever its expanded
   coefficients stay within 10^7 (NO_ROOM where they do not); quadratic factors to the 6th power; a
   twice-repeated root found as a quadratic (its discriminant 0) gives the one root, twice. */
static void multiplicities(void)
{
    static const int R[][2] = {{-2, 1}, {3, 1}, {1, 2}, {-7, 3}, {9, 4}, {0, 1}};
    for (size_t i = 0; i < sizeof R / sizeof R[0]; i++)
        for (int m = 1; m <= 12; m++) {
            char t[64], want[96], out[OUT];
            long long q = R[i][1], p = R[i][0], big = 0, c = 1;
            casim_status st;
            /* the largest coefficient of (q X - p)^m: max over k of C(m,k) q^k |p|^(m-k) */
            for (int k = 0; k <= m; k++) {
                long long v = 1;
                for (int j = 0; j < k; j++) v *= q;
                for (int j = 0; j < m - k; j++) v *= llabs(p);
                v *= c, c = c * (m - k) / (k + 1);
                if (v > big) big = v;
            }
            snprintf(t, sizeof t, "(%lld×X-(%lld))^%d", q, p, m);
            if (q == 1) snprintf(want, sizeof want, "SOLVED: X=%lld", p);
            else snprintf(want, sizeof want, "SOLVED: X=%lld÷%lld", p, q);
            if (m > 1) snprintf(want + strlen(want), sizeof want - strlen(want), " (MULT %d)", m);
            st = solve(t, 'X' - 'A', CASIM_MODEL_35, out);
            if (big > 10000000LL) CHECK(st == CASIM_NO_ROOM, "%s: %d \"%s\", want NO_ROOM", t, (int)st, out);
            else CHECK(st == CASIM_OK && strcmp(out, want) == 0, "%s: %d \"%s\", want \"%s\"", t, (int)st, out, want);
        }
    for (int m = 1; m <= 6; m++) {
        char t[64], want[128], mult[16] = "";
        if (m > 1) snprintf(mult, sizeof mult, " (MULT %d)", m);
        snprintf(t, sizeof t, "(X^2-2)^%d", m);
        snprintf(want, sizeof want, "SOLVED: X=-SQRT(2)%s; X=SQRT(2)%s", mult, mult);
        is(t, want);
        snprintf(t, sizeof t, "(X^2-X-1)^%d", m);
        snprintf(want, sizeof want, "SOLVED: X=(1-SQRT(5))÷2%s; X=(1+SQRT(5))÷2%s", mult, mult);
        is(t, want);
        snprintf(t, sizeof t, "(X^2+1)^%d", m);
        is(t, "NO REAL ROOTS");
    }
    is("(X-2)^9×(X^3-2×X-5)", "PARTIAL, DEGREE 3 LEFT: X=2 (MULT 9)");
    is("(X-1)^8×(X^2-2)^2", "SOLVED: X=-SQRT(2) (MULT 2); X=1 (MULT 8); X=SQRT(2) (MULT 2)");
    /* the review: literals past 2^62 are too large, not "not numeric"; clear() reduces before it scales */
    refused("1E20×X-1", CASIM_NO_ROOM);
    refused("X-1E-30", CASIM_NO_ROOM);
    is("4000000000000000001×X^2÷3+4000000000000000001×X÷2", "SOLVED: X=-3÷2; X=0");
}

/* Rule 2 as amended (b1a8a66, on #5040): the coefficients come from the equation as typed, so a root is
   never printed where the typed equation is undefined; division only by a nonzero constant; a degree past
   12 at any step is NO_ROOM. */
static void as_typed(void)
{
    static unsigned char small[8800];
    char out[OUT];
    is("X^2÷X", "NO SOLUTION");                           /* CAS 057: X=0 cancels, but X^2÷X has no value there */
    is("X^(-1)×X^2", "NO SOLUTION");
    is("LN(X)×0+X", "NO SOLUTION");                       /* X=0, where LN(X) has none, though times 0 */
    is("SQRT(X)^2+4", "NO SOLUTION");                     /* X=-4, where SQRT(X) has none */
    is("(X^2-1)÷(X-1)", "SOLVED: X=-1");                  /* X=1 cancels */
    is("2^X-1", "SOLVED: X=0");
    refused("X÷0+1", CASIM_NOT_NUMERIC);                  /* 1÷0 is no exact rational */
    refused("2^0.5×X-1", CASIM_NOT_NUMERIC);              /* a constant, but not a rational */
    refused("X^13-X^13+X", CASIM_NO_ROOM);                /* degree 13 midway */
    is("X÷2-1", "SOLVED: X=2");
    is("X^(4÷2)-4", "SOLVED: X=-2; X=2");
    is("X^2.0-4", "SOLVED: X=-2; X=2");
    is("2^(-1)×X-1", "SOLVED: X=2");
    is("-(-X)-3", "SOLVED: X=3");
    is("(X+1)^2-(X-1)^2", "SOLVED: X=0");
    /* a long chain of terms is a loop, not depth: 60 X's */
    {
        char t[512];
        int len = 0;
        for (int i = 0; i < 60; i++) len += snprintf(t + len, sizeof t - (size_t)len, "%sX", i ? "+" : "");
        snprintf(t + len, sizeof t - (size_t)len, "-120");
        is(t, "SOLVED: X=2");
    }
    /* (X-1)...(X-9) at the device's 8,800 B arena (it needed 10.8 KB expanded: the review) */
    {
        casim_req rq = {CASIM_SOLVE, "(X-1)×(X-2)×(X-3)×(X-4)×(X-5)×(X-6)×(X-7)×(X-8)×(X-9)", CASIM_MODEL_35, 'X' - 'A',
                        NULL, 0, CASIM_RAD, NULL};
        CHECK(casim_run(&rq, out, OUT, small, sizeof small) == CASIM_OK &&
                  strcmp(out, "SOLVED: X=1; X=2; X=3; X=4; X=5; X=6; X=7; X=8; X=9") == 0,
              "(X-1)...(X-9) in 8,800 B: \"%s\"", out);
        {
            /* nesting that alternates × and +: each level recurses, so its temporaries must be few (15 levels) */
            static char t[256];
            int len = 0;
            for (int i = 0; i < 15; i++) len += snprintf(t + len, sizeof t - (size_t)len, "1×(0+");
            len += snprintf(t + len, sizeof t - (size_t)len, "X");
            for (int i = 0; i < 15; i++) len += snprintf(t + len, sizeof t - (size_t)len, ")");
            snprintf(t + len, sizeof t - (size_t)len, "-2");
            rq.eqn = t;
            CHECK(casim_run(&rq, out, OUT, small, sizeof small) == CASIM_OK && strcmp(out, "SOLVED: X=2") == 0,
                  "a 15-level nest in 8,800 B: \"%s\"", out);
        }
        rq.eqn = "(2×X^2+X+3)^6";
        CHECK(casim_run(&rq, out, OUT, small, sizeof small) == CASIM_OK && strcmp(out, "NO REAL ROOTS") == 0,
              "(2X^2+X+3)^6 in 8,800 B: \"%s\"", out);
    }
}

/* ---- seeded polynomials from known factors ---- */

typedef struct { int deg; long long a, b, c; } fac;     /* deg 1: a X - b; deg 2: a X^2 + b X + c; deg 3: X^3 - c */

static unsigned long long rs = 2005;
static int rnd(int n) { rs = rs * 6364136223846793005ULL + 1442695040888963407ULL; return (int)((rs >> 33) % (unsigned)n); }
static long long gcdll(long long a, long long b) { a = llabs(a), b = llabs(b); while (b) { long long t = a % b; a = b, b = t; } return a; }

/* polynomial product into p (coefficients a[0..n]); false past 10^7 or degree 12 */
static int pmul(long long *p, int n, const long long *q, int m)
{
    long long r[32] = {0};
    for (int i = 0; i <= n; i++)
        for (int j = 0; j <= m; j++) r[i + j] += p[i] * q[j];
    for (int i = 0; i <= n + m; i++) {
        if (llabs(r[i]) > 10000000LL) return -1;
        p[i] = r[i];
    }
    return n + m;
}

/* the printed roots: each "X=text" and its multiplicity */
static int parse_roots(const char *out, char roots[][256], int *mult, int cap)
{
    const char *p = strchr(out, ':');
    int k = 0;
    if (!p) return 0;
    p++;
    while (*p && k < cap) {
        const char *end = strstr(p, "; ");
        size_t len = end ? (size_t)(end - p) : strlen(p);
        char item[256];
        memcpy(item, p, len);
        item[len] = '\0';
        mult[k] = 1;
        {
            char *m = strstr(item, " (MULT ");
            if (m) mult[k] = atoi(m + 7), *m = '\0';
        }
        {
            char *eq = strchr(item, '=');
            snprintf(roots[k], 256, "%s", eq ? eq + 1 : item);
        }
        k++;
        if (!end) break;
        p = end + 2;
    }
    return k;
}

static void seeded(void)
{
    int judged = 0, bad = 0, over = 0, cx_judged = 0, cx_bad = 0;
    double gre[32], gim[32];
    ce_angle(CASIM_RAD);
    for (int n = 0; n < 3000 && bad < 6; n++) {
        long long p[32] = {1};
        int deg = 0, nf = 0, mults[16], realroots = 0, left = 0, ncx = 0, noff = 0, k;
        fac fs[16];
        char text[2048], out[OUT], roots[32][256];
        int rm[32];
        double want[32];
        int wmult[32], nw = 0;
        bool fail = false;
        /* factors with multiplicities, degree <= 12 */
        while (deg < 12 && nf < 8 && !fail) {
            /* multiplicities to 12 (the review: the old 3 hid the clustering's limit at 7) */
            int kind = rnd(10), m = rnd(3) ? 1 + (rnd(4) == 0) + (rnd(8) == 0) : 1 + rnd(12);
            fac f;
            long long q[4];
            int qn;
            if (kind < 5) {
                long long a = 1 + rnd(9), b = rnd(19) - 9;
                if (gcdll(a, b) != 1) continue;
                f = (fac){1, a, b, 0};
                q[0] = -b, q[1] = a, qn = 1;
            } else if (kind < 8) {
                long long a = 1 + rnd(3), b = rnd(7) - 3, c = rnd(21) - 10, d = b * b - 4 * a * c;
                long long s = (long long)llround(sqrt((double)(d < 0 ? 0 : d)));
                if (c == 0 || (d >= 0 && s * s == d) || gcdll(gcdll(a, b), c) != 1) continue;
                f = (fac){2, a, b, c};
                q[0] = c, q[1] = b, q[2] = a, qn = 2;
            } else {
                long long c = 2 + rnd(9);
                if (c == 8) continue;
                f = (fac){3, 1, 0, c};
                q[0] = -c, q[1] = 0, q[2] = 0, q[3] = 1, qn = 3;
            }
            /* a factor equal to one already there would merge its multiplicity: skip it */
            for (int i = 0; i < nf; i++)
                if (fs[i].deg == f.deg && fs[i].a == f.a && fs[i].b == f.b && fs[i].c == f.c) fail = true;
            if (fail) { fail = false; continue; }
            if (deg + m * qn > 12) break;
            for (int i = 0; i < m && !fail; i++) {
                int r = pmul(p, deg, q, qn);
                if (r < 0) fail = true;
                else deg = r;
            }
            if (fail) break;
            fs[nf] = f, mults[nf] = m, nf++;
        }
        if (fail || deg == 0) { over += fail; continue; }
        {                                               /* CAS 041: x^n = c is solved whole (quads()), not judged here */
            int nz = 0;
            for (int i = 0; i <= deg; i++) nz += p[i] != 0;
            if (nz == 2 && p[0] && deg >= 3) continue;
        }
        /* the text, the expected roots (by value) and the degree left */
        {
            int len = 0;
            for (int i = deg; i >= 0; i--)
                if (p[i]) len += snprintf(text + len, sizeof text - (size_t)len, "%s%lld×X^%d", p[i] < 0 || len == 0 ? "" : "+", p[i], i);
        }
        for (int i = 0; i < nf; i++) {
            if (fs[i].deg == 1) want[nw] = (double)fs[i].b / (double)fs[i].a, wmult[nw++] = mults[i], realroots++;
            else if (fs[i].deg == 2) {
                double d = (double)(fs[i].b * fs[i].b - 4 * fs[i].a * fs[i].c);
                if (d > 0) {
                    want[nw] = (-(double)fs[i].b - sqrt(d)) / (2.0 * (double)fs[i].a), wmult[nw++] = mults[i];
                    want[nw] = (-(double)fs[i].b + sqrt(d)) / (2.0 * (double)fs[i].a), wmult[nw++] = mults[i];
                    realroots += 2;
                } else ncx += 2 * mults[i];                 /* CAS 028: the bit's roots, left out without it */
            } else left += 3 * mults[i];
        }
        k = 0;
        {
            casim_status st = solve(text, 'X' - 'A', CASIM_MODEL_35, out);
            char head[64];
            if (st == CASIM_TOO_LONG) continue;
            judged++;
            if (st != CASIM_OK) { if (bad++ < 6) CHECK(false, "%s: status %d", text, (int)st); continue; }
            if (left) snprintf(head, sizeof head, "PARTIAL, DEGREE %d LEFT", left);
            else snprintf(head, sizeof head, "%s", realroots ? "SOLVED" : "NO REAL ROOTS");
            if (strncmp(out, head, strlen(head)) != 0) {
                if (bad++ < 6) CHECK(false, "%s: \"%s\", want it to start \"%s\"", text, out, head);
                continue;
            }
            k = parse_roots(out, roots, rm, 32);
            for (int i = 0; i < k; i++) noff += rm[i];
            /* CAS 028: ", n CPLX" right after the status exactly when n > 0 beside a root or PARTIAL's factor and the
               line with it fits 191 B; else the status alone (abacus #10148) */
            {
                char note[16];
                size_t hl = strlen(head), nl = (size_t)snprintf(note, sizeof note, ", %d CPLX", ncx);
                bool noted = ncx && strncmp(out + hl, note, nl) == 0 && (out[hl + nl] == ':' || out[hl + nl] == '\0');
                bool want = ncx && (realroots || left) && strlen(out) + (noted ? 0 : nl) <= 191;
                if (noted != want || (!noted && out[hl] != ':' && out[hl] != '\0')) {
                    if (bad++ < 6) CHECK(false, "%s: \"%s\", want %s\"%s\" after the status", text, out, want ? "" : "no ", note);
                    continue;
                }
            }
        }
        /* every expected root printed once with its multiplicity, and nothing else; each text evaluates to it */
        {
            bool ok = k == nw;
            for (int i = 0; i < k && ok; i++) {
                abn v;
                double x;
                bool found = false;
                if (ce_eval(roots[i], &v) != ABN_OK) { ok = false; break; }
                x = strtod(ce_text(&v), NULL);             /* the core's text, mantissa E exponent */
                for (int j = 0; j < nw; j++)
                    if (fabs(x - want[j]) <= 1e-9 * fmax(1, fabs(want[j])) && rm[i] == wmult[j]) found = true;
                if (!found) ok = false;
                if (i > 0) {
                    abn u;
                    if (ce_eval(roots[i - 1], &u) == ABN_OK && abn_cmp(&u, &v) >= 0) ok = false;      /* ascending */
                }
            }
            if (!ok && bad++ < 6) CHECK(false, "%s: \"%s\" (%d expected roots)", text, out, nw);
        }
        /* CAS 020, the same polynomial with CASIM_COMPLEX: every root, real and complex, printed once with its
           multiplicity and evaluated on the core to its value; the reals ascending, then each conjugate pair adjacent,
           its negative imaginary part first, the pairs by real part and then |imaginary part| */
        {
            double cre[32], cim[32];
            int cmult[32], nc = 0, kc;
            bool ok = true;
            casim_status st;
            for (int i = 0; i < nw; i++) cre[nc] = want[i], cim[nc] = 0, cmult[nc++] = wmult[i];
            for (int i = 0; i < nf; i++)
                if (fs[i].deg == 2 && fs[i].b * fs[i].b - 4 * fs[i].a * fs[i].c < 0) {
                    double d = (double)(4 * fs[i].a * fs[i].c - fs[i].b * fs[i].b);
                    for (int sg = -1; sg <= 1; sg += 2)
                        cre[nc] = -(double)fs[i].b / (2.0 * (double)fs[i].a),
                        cim[nc] = sg * sqrt(d) / (2.0 * (double)fs[i].a), cmult[nc++] = mults[i];
                }
            st = solve_bits(text, 'X' - 'A', CASIM_MODEL_35, CASIM_COMPLEX, out);
            if (st == CASIM_TOO_LONG) continue;
            cx_judged++;
            if (st != CASIM_OK || strncmp(out, left ? "PARTIAL" : "SOLVED", left ? 7 : 6) != 0) ok = false;
            kc = ok ? parse_roots(out, roots, rm, 32) : 0;
            ok = ok && kc == nc;
            for (int i = 0; i < kc && ok; i++) {
                ab_val v;
                bool found = false;
                if (strchr(roots[i], 'i') && !strstr(roots[i], "0i1")) ok = false;            /* no bare i */
                if (ce_eval_val(roots[i], &v) != ABN_OK) { ok = false; break; }
                gre[i] = strtod(ce_text(&v.re), NULL), gim[i] = strtod(ce_text(&v.im), NULL);
                for (int j = 0; j < nc; j++)
                    if (fabs(gre[i] - cre[j]) <= 1e-9 * fmax(1, fabs(cre[j])) &&
                        fabs(gim[i] - cim[j]) <= 1e-9 * fmax(1, fabs(cim[j])) && rm[i] == cmult[j])
                        found = true;
                if (!found) ok = false;
                if (i > 0) {
                    bool pc = gim[i - 1] != 0, c = gim[i] != 0;
                    if (pc && !c) ok = false;                                                   /* the reals first */
                    else if (!pc && !c && gre[i - 1] >= gre[i]) ok = false;                     /* ascending */
                }
            }
            for (int i = 0; i < kc && ok; i++)                                                  /* the pairs */
                if (gim[i] != 0) {
                    if (i + 1 >= kc || gim[i] >= 0 || fabs(gre[i] - gre[i + 1]) > 1e-12 * fmax(1, fabs(gre[i])) ||
                        fabs(gim[i] + gim[i + 1]) > 1e-12 * fmax(1, fabs(gim[i])))
                        ok = false;
                    else if (i + 2 < kc && (gre[i + 2] < gre[i] - 1e-12 * fmax(1, fabs(gre[i])) ||
                                            (fabs(gre[i + 2] - gre[i]) <= 1e-12 * fmax(1, fabs(gre[i])) &&
                                             fabs(gim[i + 2]) < fabs(gim[i]))))
                        ok = false;                                                             /* the pairs' order */
                    i++;
                }
            if (ok) {                                                       /* CAS 028: n is what the bit adds */
                int non = 0;
                for (int i = 0; i < kc; i++) non += rm[i];
                if (non - noff != ncx) ok = false;
            }
            if (!ok && cx_bad++ < 6) CHECK(false, "--complex %s: %d \"%s\" (%d expected roots)", text, (int)st, out, nc);
        }
    }
    printf("solve --complex: %d seeded polynomials judged, %d wrong\n", cx_judged, cx_bad);
    CHECK(cx_bad == 0 && cx_judged > 1500, "--complex: %d seeded polynomials judged, %d wrong", cx_judged, cx_bad);
    printf("solve: %d seeded polynomials judged, %d wrong, %d past the bounds\n", judged, bad, over);
    CHECK(bad == 0 && judged > 1500, "%d seeded polynomials judged, %d wrong (%d past the bounds)", judged, bad, over);
}

/* Every printed root makes the equation 0 on the core (rule 5's check: the text evaluates to a root). */
static void roots_are_roots(void)
{
    static const char *const eqs[] = {"X^2-X-3", "2×X^2-1", "X^4-5×X^2+6", "(X-1)×(X^2-2×X-1)", "6×X^2-X-2",
                                      "X^3-3×X^2-X+3", "9×X^2-12×X+2"};
    for (size_t i = 0; i < sizeof eqs / sizeof eqs[0]; i++) {
        char out[OUT], roots[32][256];
        int rm[32], k;
        if (solve(eqs[i], 'X' - 'A', CASIM_MODEL_35, out) != CASIM_OK) { CHECK(false, "%s did not solve", eqs[i]); continue; }
        k = parse_roots(out, roots, rm, 32);
        CHECK(k > 0, "%s: no roots in \"%s\"", eqs[i], out);
        for (int j = 0; j < k; j++) {
            /* the equation at the root, near 0 in absolute terms (a relative tolerance has no scale at 0) */
            abn x, f, tiny = ce_num("1E-25"), mag;
            if (ce_eval(roots[j], &x) != ABN_OK) {
                CHECK(false, "%s: root %s does not evaluate", eqs[i], roots[j]);
                continue;
            }
            ce_set_abn('X', x);
            CHECK(ce_eval(eqs[i], &f) == ABN_OK && (mag = abn_abs(&f), abn_cmp(&mag, &tiny) < 0), "%s at X=%s: %s", eqs[i],
                  roots[j], ce_text(&f));
        }
    }
}

/* CAS 020: complex roots with CASIM_COMPLEX, each text exactly (work/020-complex-roots.md), the same without it or in
   model 33; and every printed root, set as X (complex), makes the equation 0 on the core */
static void complex_roots(void)
{
    static const char *const ex[][2] = {
        {"X^2+1", "SOLVED: X=-0i1; X=0i1"},
        {"X^2-2×X+5", "SOLVED: X=1-2×0i1; X=1+2×0i1"},
        {"9×X^2-6×X+5", "SOLVED: X=(1-2×0i1)÷3; X=(1+2×0i1)÷3"},
        {"X^2+2×X+5", "SOLVED: X=-1-2×0i1; X=-1+2×0i1"},
        {"4×X^2+1", "SOLVED: X=-0i1÷2; X=0i1÷2"},
        {"X^2+X+1", "SOLVED: X=(-1-SQRT(3)×0i1)÷2; X=(-1+SQRT(3)×0i1)÷2"},
        {"X^2+3", "SOLVED: X=-SQRT(3)×0i1; X=SQRT(3)×0i1"},
        {"12×X^2+4×X+3", "SOLVED: X=(-1-2×SQRT(2)×0i1)÷6; X=(-1+2×SQRT(2)×0i1)÷6"},
        {"(X^2+1)×(X^2+4)", "SOLVED: X=-0i1; X=0i1; X=-2×0i1; X=2×0i1"},
        {"(X^2+3)×(X^2+1)", "SOLVED: X=-0i1; X=0i1; X=-SQRT(3)×0i1; X=SQRT(3)×0i1"},
        {"(X^2+2×X+5)×(X^2+2×X+2)", "SOLVED: X=-1-0i1; X=-1+0i1; X=-1-2×0i1; X=-1+2×0i1"},
        {"(X-2)×(X^2+1)", "SOLVED: X=2; X=-0i1; X=0i1"},
        {"(X^2+1)^2", "SOLVED: X=-0i1 (MULT 2); X=0i1 (MULT 2)"},
        {"(X^2+1)×(X^3-2×X-5)", "PARTIAL, DEGREE 3 LEFT: X=-0i1; X=0i1"},
        {"X^2-2", "SOLVED: X=-SQRT(2); X=SQRT(2)"},
    };
    for (size_t i = 0; i < sizeof ex / sizeof ex[0]; i++) {
        char out[OUT], plain[OUT], m33[OUT], roots[32][256];
        int rm[32], k;
        casim_status st = solve_bits(ex[i][0], 'X' - 'A', CASIM_MODEL_35, CASIM_COMPLEX, out);
        casim_status s0 = solve(ex[i][0], 'X' - 'A', CASIM_MODEL_35, plain);
        casim_status s3 = solve_bits(ex[i][0], 'X' - 'A', CASIM_MODEL_33, CASIM_COMPLEX, m33);
        CHECK(st == CASIM_OK && strcmp(out, ex[i][1]) == 0, "solve --complex %s: %d \"%s\", want \"%s\"", ex[i][0],
              (int)st, out, ex[i][1]);
        CHECK(s3 == s0 && strcmp(m33, plain) == 0, "solve --complex --model 33 %s: \"%s\", want without it \"%s\"", ex[i][0],
              m33, plain);
        CHECK(strstr(plain, "0i1") == NULL, "solve %s without the bit: \"%s\"", ex[i][0], plain);
        k = parse_roots(out, roots, rm, 32);
        for (int j = 0; j < k; j++) {
            ab_val x, f;
            abn tiny = ce_num("1E-25"), mr, mi;
            if (ce_eval_val(roots[j], &x) != ABN_OK) {
                CHECK(false, "%s: root %s does not evaluate", ex[i][0], roots[j]);
                continue;
            }
            ce_set_val('X', &x);
            CHECK(ce_eval_val(ex[i][0], &f) == ABN_OK && (mr = abn_abs(&f.re), mi = abn_abs(&f.im),
                  abn_cmp(&mr, &tiny) < 0 && abn_cmp(&mi, &tiny) < 0), "%s at X=%s: %s %s", ex[i][0], roots[j],
                  ce_text(&f.re), ce_text(&f.im));
        }
    }
}

/* CAS 043 (work/043-complex-pure-powers.md, abacus #17264): x^n = c under the bit, every root where the line holds it
   (ρ×(A±B×0i1)÷D, the cosine form off the table), else the line without the bit; each printed root, set as X, makes
   x^n - c 0 on the core, n distinct; a line 1.9.0 prints whole keeps its text; model 33 ignores the bit */
static const int ANGLES[3] = {CASIM_RAD, CASIM_DEG, CASIM_GRAD};

static void pure_complex(void)
{
    static const char *const ex[][2] = {
        {"X^3=2", "SOLVED: X=2^(1÷3); X=2^(1÷3)×(-1-SQRT(3)×0i1)÷2; X=2^(1÷3)×(-1+SQRT(3)×0i1)÷2"},
        {"X^4=-16", "SOLVED: X=SQRT(2)-SQRT(2)×0i1; X=SQRT(2)+SQRT(2)×0i1; X=-SQRT(2)-SQRT(2)×0i1; X=-SQRT(2)+SQRT(2)×0i1"},
        {"X^6=-1", "SOLVED: X=(SQRT(3)-0i1)÷2; X=(SQRT(3)+0i1)÷2; X=-0i1; X=0i1; X=(-SQRT(3)-0i1)÷2; X=(-SQRT(3)+0i1)÷2"},
        {"X^4=2", "SOLVED: X=-2^(1÷4); X=2^(1÷4); X=-2^(1÷4)×0i1; X=2^(1÷4)×0i1"},
        {"X^5=32", "SOLVED: X=2; X=2×(COS(2×π÷5)-SIN(2×π÷5)×0i1); X=2×(COS(2×π÷5)+SIN(2×π÷5)×0i1); "
                   "X=2×(COS(4×π÷5)-SIN(4×π÷5)×0i1); X=2×(COS(4×π÷5)+SIN(4×π÷5)×0i1)"},
        {"X^9=64", "SOLVED, 8 CPLX: X=4^(1÷3)"},                     /* ruling 2: the line without the bit */
        {"X^7=1", "SOLVED, 6 CPLX: X=1"},
        {"X^3=1", "SOLVED: X=1; X=(-1-SQRT(3)×0i1)÷2; X=(-1+SQRT(3)×0i1)÷2"},   /* 1.9.0's, CAS 020's order */
        {"X^6=64", "SOLVED: X=-2; X=2; X=-1-SQRT(3)×0i1; X=-1+SQRT(3)×0i1; X=1-SQRT(3)×0i1; X=1+SQRT(3)×0i1"},
    };
    static const char *const cs[] = {"1", "-1", "2", "-2", "3", "-3", "8", "-8", "16", "-27", "1÷2", "-1÷3", "9÷4", "64"};
    int all = 0, floor = 0, judged = 0, pages = 0;
    for (size_t i = 0; i < sizeof ex / sizeof ex[0]; i++) {
        char out[OUT], m33[OUT], plain[OUT];
        casim_status st = solve_bits(ex[i][0], 'X' - 'A', CASIM_MODEL_35, CASIM_COMPLEX, out);
        CHECK(st == CASIM_OK && strcmp(out, ex[i][1]) == 0, "solve --complex %s: %d \"%s\", want \"%s\"", ex[i][0], (int)st,
              out, ex[i][1]);
        solve(ex[i][0], 'X' - 'A', CASIM_MODEL_33, plain);
        solve_bits(ex[i][0], 'X' - 'A', CASIM_MODEL_33, CASIM_COMPLEX, m33);
        CHECK(strcmp(m33, plain) == 0, "solve --complex --model 33 %s: \"%s\", want \"%s\"", ex[i][0], m33, plain);
    }
    for (int angle = 0; angle < 3; angle++)
        for (int n = 2; n <= 12; n++)
            for (size_t j = 0; j < sizeof cs / sizeof cs[0]; j++) {
                char eq[64], poly[96], out[OUT], plain[OUT], roots[32][256];
                int rm[32], k;
                ab_val z[32];
                casim_req rq = {CASIM_SOLVE, eq, CASIM_MODEL_35, 'X' - 'A', NULL, 0, ANGLES[angle] | CASIM_COMPLEX, NULL};
                casim_req r0 = {CASIM_SOLVE, eq, CASIM_MODEL_35, 'X' - 'A', NULL, 0, ANGLES[angle], NULL};
                snprintf(eq, sizeof eq, "X^%d=%s", n, cs[j]);
                snprintf(poly, sizeof poly, "X^%d-(%s)", n, cs[j]);
                if (casim_run(&rq, out, OUT, arena, sizeof arena) != CASIM_OK || casim_run(&r0, plain, OUT, arena, sizeof arena) != CASIM_OK) {
                    CHECK(false, "solve %s (angle %d): no answer", eq, ANGLES[angle]);
                    continue;
                }
                if (strncmp(out, "SOLVED: ", 8) != 0) {
                    floor++;
                    CHECK(strcmp(out, plain) == 0, "solve --complex %s (angle %d): \"%s\", neither every root nor \"%s\"", eq,
                          ANGLES[angle], out, plain);
                    continue;
                }
                all++;
                {
                    /* abacus #17279: the PURE POWER page, the last before ANSWER, has the answer's roots */
                    casim_step_info info;
                    char page[OUT];
                    const char *col;
                    if (casim_step(&rq, -1, 0, &info, page, OUT, arena, sizeof arena) == CASIM_OK && info.count >= 2 &&
                        casim_step(&rq, info.count - 2, 0, &info, page, OUT, arena, sizeof arena) == CASIM_OK &&
                        info.rule == CASIM_RULE_PURE_POWER) {
                        pages++;
                        col = strstr(page, ": ");                 /* the page is x^n = c: then its roots */
                        CHECK(col && strcmp(col + 2, out + 8) == 0, "steps --complex %s: page \"%s\", answer \"%s\"", eq,
                              page, out);
                    }
                }
                k = parse_roots(out, roots, rm, 32);
                CHECK(k == n, "solve --complex %s: %d roots, want %d (\"%s\")", eq, k, n, out);
                ce_angle(ANGLES[angle]);
                for (int r = 0; r < k && r < 32; r++) {
                    ab_val f;
                    abn tiny = ce_num("1E-24"), mr, mi;
                    judged++;
                    if (ce_eval_val(roots[r], &z[r]) != ABN_OK) {
                        CHECK(false, "%s: root %s does not evaluate", eq, roots[r]);
                        continue;
                    }
                    ce_set_val('X', &z[r]);
                    CHECK(ce_eval_val(poly, &f) == ABN_OK && (mr = abn_abs(&f.re), mi = abn_abs(&f.im),
                          abn_cmp(&mr, &tiny) < 0 && abn_cmp(&mi, &tiny) < 0), "%s at X=%s: %s %s", poly, roots[r],
                          ce_text(&f.re), ce_text(&f.im));
                    for (int q = 0; q < r; q++) {
                        abn dr, di, eps = ce_num("1E-20");
                        abn_sub(&dr, &z[r].re, &z[q].re), abn_sub(&di, &z[r].im, &z[q].im);
                        dr = abn_abs(&dr), di = abn_abs(&di);
                        CHECK(abn_cmp(&dr, &eps) > 0 || abn_cmp(&di, &eps) > 0, "%s: roots %d and %d are one", eq, q, r);
                    }
                }
                ce_angle(CASIM_RAD);
            }
    printf("solve --complex x^n = c: %d with every root (%d roots judged on the core, %d PURE POWER pages equal to the"
           " answer), %d the line without the bit\n", all, judged, pages, floor);
    CHECK(all > 150 && floor > 150 && pages > 100, "x^n = c under the bit: %d every root, %d pages, %d the floor", all,
          pages, floor);
}

/* CAS 028 (work/028-complex-left-out.md): without the bit, each quadratic factor with no real root is counted, with its
   multiplicity, as ", n CPLX" after the status, beside real roots or PARTIAL's factor; NO REAL ROOTS keeps its text, and
   a factor of degree 3 or more left whole adds nothing (n counts the roots factoring finds). Model 33 ignores the bit,
   so it always has the note. Where the line with it would pass 191 B, the line is today's (abacus #10148). */
static void left_out(void)
{
    static const struct { int model, bits; const char *eqn, *want; } ex[] = {
        {CASIM_MODEL_35, 0, "(X-2)×(X^2+1)", "SOLVED, 2 CPLX: X=2"},
        {CASIM_MODEL_35, 0, "(X^2+1)^2×(X-3)", "SOLVED, 4 CPLX: X=3"},
        {CASIM_MODEL_35, 0, "X^6-1", "SOLVED, 4 CPLX: X=-1; X=1"},
        {CASIM_MODEL_35, 0, "X^3-8", "SOLVED, 2 CPLX: X=2"},
        {CASIM_MODEL_35, 0, "(X^2+1)×(X^3-2×X-5)", "PARTIAL, DEGREE 3 LEFT, 2 CPLX"},
        {CASIM_MODEL_33, 0, "(X-2)×(X^2+1)", "SOLVED, 2 CPLX: X=2"},
        {CASIM_MODEL_33, CASIM_COMPLEX, "(X-2)×(X^2+1)", "SOLVED, 2 CPLX: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-2)×(X^2+1)", "SOLVED: X=2; X=-0i1; X=0i1"},
        {CASIM_MODEL_35, 0, "X^4+4", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "X^4+1", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "X^3-2", "SOLVED, 2 CPLX: X=2^(1÷3)"},
        {CASIM_MODEL_35, 0, "X^4+X^2=0", "SOLVED, 2 CPLX: X=0 (MULT 2)"},
        /* the widest statuses: degree left + n <= 12 (soroban #10154: the report's row is 31 cells) */
        {CASIM_MODEL_35, 0, "(X^2+1)×(X^10+X-1)", "PARTIAL, DEGREE 10 LEFT, 2 CPLX"},      /* the rest has real roots */
        {CASIM_MODEL_35, 0, "(X^2+1)^4×(X^4+X-1)", "PARTIAL, DEGREE 4 LEFT, 8 CPLX"},
        {CASIM_MODEL_35, 0, "(X-1)×(X^2+1)^5", "SOLVED, 10 CPLX: X=1"},
        /* the boundary: 183 B today, 191 B with the note; 184 B today, which keeps its bytes (192 B with it) */
        {CASIM_MODEL_35, 0, "(4×X^2+4×X-6)×(8×X^2-7×X-9)×(4×X^2-2×X-7)×(3×X^2-2×X-9)×(X^2+1)×(3×X+2)×(7×X-9)",
         "SOLVED, 2 CPLX: X=(-1-SQRT(7))÷2; X=(1-2×SQRT(7))÷3; X=(1-SQRT(29))÷4; X=(7-SQRT(337))÷16; X=-2÷3; "
         "X=(-1+SQRT(7))÷2; X=9÷7; X=(7+SQRT(337))÷16; X=(1+SQRT(29))÷4; X=(1+2×SQRT(7))÷3"},
        {CASIM_MODEL_35, 0, "(7×X-2)×(3×X^2-9×X-7)×(8×X^2+3×X-2)×(8×X-3)×(X^2-3×X+8)×(8×X^2+6×X-1)×(1×X^2+9×X+3)",
         "SOLVED: X=(-9-SQRT(69))÷2; X=(-3-SQRT(17))÷8; X=(-3-SQRT(73))÷16; X=(9-SQRT(165))÷6; X=(-9+SQRT(69))÷2; "
         "X=(-3+SQRT(17))÷8; X=2÷7; X=(-3+SQRT(73))÷16; X=3÷8; X=(9+SQRT(165))÷6"},
        /* CAS 060, after the boundary rows (ex[15], ex[16]): a rest with no real root joins the count, every root with its multiplicity */
        {CASIM_MODEL_35, 0, "(X^2+1)×(X^10+X+1)", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "(X^2+1)^4×(X^4+X+1)", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "(X-1)×(X^2+1)^2×(X^4+X+1)", "SOLVED, 8 CPLX: X=1"},
        {CASIM_MODEL_35, 0, "(X-1)×(X^10+X+1)", "SOLVED, 10 CPLX: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)×(X^4+X+1)", "PARTIAL, DEGREE 4 LEFT: X=1"},
        /* CAS 061: an exponential's P(t) with no root above 0 (t = b^X > 0), at any degree from 3 */
        {CASIM_MODEL_35, 0, "EXP(3×X)+EXP(X)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "2^(3×X)+2^X+1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "EXP(2×X)+EXP(-X)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "EXP(5×X)+EXP(4×X)+EXP(2×X)+2×EXP(X)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "EXP(X)×EXP(X)-EXP(2×X)+EXP(X)×EXP(2×X)-EXP(3×X)+EXP(4×X)+EXP(5×X)+EXP(6×X)",
         "NO SOLUTION"},                                                    /* P(t) = t^2 (t^2+t+1) */
        {CASIM_MODEL_35, 0, "EXP(3×X)-EXP(X)-1", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "(EXP(X)+1)×(EXP(4×X)+EXP(X)+1)", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X)^3+LN(X)+1", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(3×X)+EXP(X)+1", "PARTIAL, DEGREE 3 LEFT"},
        /* CAS 062: LN, LOG and SQRT lines under the bit, each answer on the principal branch (Arg in (-π, π], √ with
           Re > 0 or Re = 0 and Im ≥ 0); without the bit, as at 1.25.0. 2×LN(X)=LN(2×X^2+1): X = -i fails (the Args
           add to -π); SQRT(X)=X^2+1: the quartic doesn't split; LN(X)^2+1=0: a LN kernel's t = ±i, counted left
           (X = EXP(±i) is new text; abacus #26403) */
        {CASIM_MODEL_35, 0, "LN(X^2+1)=LN(X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+1)=LN(X)", "SOLVED: X=(1-SQRT(3)×0i1)÷2; X=(1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LOG(X^2+2)=LOG(X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(X^2+2)=LOG(X)", "SOLVED: X=(1-SQRT(7)×0i1)÷2; X=(1+SQRT(7)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X)=LN(X^2-2)", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X)=LN(X^2-2)", "SOLVED: X=-1; X=2"},
        {CASIM_MODEL_35, 0, "2×LN(X)=LN(2×X^2+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X)=LN(2×X^2+1)", "SOLVED: X=0i1"},
        {CASIM_MODEL_35, 0, "LN(X)+LN(X+1)=0", "SOLVED: X=(-1+SQRT(5))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X)+LN(X+1)=0", "SOLVED: X=(-1+SQRT(5))÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+8×X+8)-LN(3×X)=LN(3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+8×X+8)-LN(3×X)=LN(3)", "SOLVED: X=(1-SQRT(31)×0i1)÷2; X=(1+SQRT(31)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+4)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+4)=0", "SOLVED: X=-SQRT(3)×0i1; X=SQRT(3)×0i1"},
        {CASIM_MODEL_35, 0, "SQRT(X)=X^2+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X)=X^2+1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+X+28)=5", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+X+28)=5", "SOLVED: X=(-1-SQRT(11)×0i1)÷2; X=(-1+SQRT(11)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+X+4)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+X+4)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "X+SQRT(X)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X+SQRT(X)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "X×SQRT(X)=-8", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X×SQRT(X)=-8", "SOLVED: X=-2-2×SQRT(3)×0i1; X=-2+2×SQRT(3)×0i1"},
        {CASIM_MODEL_35, 0, "LN(X)^2+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X)^2+1=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X)^4-1=0", "PARTIAL, DEGREE 2 LEFT: X=EXP(-1); X=EXP(1)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(2÷3)-X^(1÷3)+1=0", "PARTIAL, DEGREE 2 LEFT"},  /* CAS 063: odd t counted */
        {CASIM_MODEL_35, 0, "ABS(X^2+1)=X", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X^2+1)=X", "NO SOLUTION"},
        /* CAS 062: a SQRT equal to an imaginary root (2i is principal, -2i isn't); zero arguments at ±i; a tower's
           real count off under the bit; two surds (a real root with both radicands below 0, and √A = √B at ±i);
           roots a symbolic polynomial doesn't write, counted left */
        {CASIM_MODEL_35, 0, "SQRT(2×X^2+4)=X", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X^2+4)=X", "SOLVED: X=2×0i1"},
        {CASIM_MODEL_35, 0, "LN(X^2+1)=LN(X^3+X)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+1)=LN(X^3+X)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "LN(X^2+1)=LN(2×X^2+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+1)=LN(2×X^2+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X+1)=X^2+2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+1)=X^2+2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X+1)+SQRT(X)=X^2+3", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+1)+SQRT(X)=X^2+3", "PARTIAL, DEGREE 8 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X)=SQRT(2×X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X)=SQRT(2×X+1)", "SOLVED: X=-1"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+1)=SQRT(-X^2-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+1)=SQRT(-X^2-1)", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, 0, "LN(X^2+π)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+π)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+2×X+π)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+2×X+π)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^3+π)=0", "SOLVED: X=-(π-1)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+π)=0", "PARTIAL, DEGREE 2 LEFT: X=-(π-1)^(1÷3)"},
        /* CAS 062: a candidate where the denominator is 0 (X = 6, X = 4) has no value, so it fails, not counted left */
        {CASIM_MODEL_35, CASIM_COMPLEX, "X÷SQRT(X-6)=6", "SOLVED: X=18-6×SQRT(3); X=18+6×SQRT(3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "4÷SQRT(X-4)=X+3", "PARTIAL, DEGREE 3 LEFT"},
        /* CAS 062: a tower with an ABS stays real under the bit; a two-surd candidate not decided is counted left */
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(2×X+5)=SQRT(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X+2)-SQRT(-X-6)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+2)-SQRT(-X-6)=2", "PARTIAL, DEGREE 2 LEFT"},
        /* abacus's h062 (185 rows) and a062 (150), open since 1.26.0 (#26432, #26440): each line with the bit and
           without, at 65,536 B. With the bit each answer was judged against the row's own oracle (h062's exact roots,
           a062's at 15 digits; SOLVED with exactly the valid roots, NO SOLUTION where there are none, PARTIAL printing
           only valid ones where the row allows it); without the bit, and on the rows that must stay, as 1.25.0 prints.
           CAS 063 moved three odd-root rows under the bit, each to PARTIAL, DEGREE 2 LEFT (an odd root's complex t). */
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+1)=LN(X)", "SOLVED: X=(1-SQRT(3)×0i1)÷2; X=(1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+1)=LN(X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(X^2+2)=LOG(X)", "SOLVED: X=(1-SQRT(7)×0i1)÷2; X=(1+SQRT(7)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LOG(X^2+2)=LOG(X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X)=LN(X^2-2)", "SOLVED: X=-1; X=2"},
        {CASIM_MODEL_35, 0, "LN(X)=LN(X^2-2)", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X)=LN(2×X^2+1)", "SOLVED: X=0i1"},
        {CASIM_MODEL_35, 0, "2×LN(X)=LN(2×X^2+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X)+LN(X+1)=0", "SOLVED: X=(-1+SQRT(5))÷2"},
        {CASIM_MODEL_35, 0, "LN(X)+LN(X+1)=0", "SOLVED: X=(-1+SQRT(5))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X)=X^2+1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X)=X^2+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-1)=SQRT(2×X+1)", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "SQRT(X-1)=SQRT(2×X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X-SQRT(X)+1=0", "SOLVED: X=(-1-SQRT(3)×0i1)÷2; X=(-1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "X-SQRT(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X+SQRT(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "X+SQRT(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X)^2+1=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X)^2+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(2×X)+EXP(X)+1=0", "SOLVED: X=(-2×π÷3+2×K×π)×0i1; X=(2×π÷3+2×K×π)×0i1; K INTEGER"},
        {CASIM_MODEL_35, 0, "EXP(2×X)+EXP(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)=X^4+1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "ABS(X)=X^4+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(6×X^2-4×X+2)=LN(3×X^2-2×X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(6×X^2-4×X+2)=LN(3×X^2-2×X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^3-5×X^2+6×X+2)=LN(3×X+3)",
         "SOLVED: X=1; X=(1-SQRT(2)×0i1)÷3; X=(1+SQRT(2)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LN(3×X^3-5×X^2+6×X+2)=LN(3×X+3)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(6×X^3+8×X^2+4×X+24)=LN(3×X^3+X^2+4×X+6)", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "LN(6×X^3+8×X^2+4×X+24)=LN(3×X^3+X^2+4×X+6)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3+10×X^2+5×X+10)=LN(3×X^2-X+1)",
         "SOLVED: X=-3; X=(-1-SQRT(23)×0i1)÷4; X=(-1+SQRT(23)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LN(2×X^3+10×X^2+5×X+10)=LN(3×X^2-X+1)", "SOLVED: X=-3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^3-9×X^2+3×X-5)=LN(X+1)",
         "SOLVED: X=3; X=-SQRT(6)×0i1÷3; X=SQRT(6)×0i1÷3"},
        {CASIM_MODEL_35, 0, "LN(3×X^3-9×X^2+3×X-5)=LN(X+1)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3-2×X^2+6×X-7)=LN(3×X^2-2×X-1)", "SOLVED: X=3; X=1-0i1; X=1+0i1"},
        {CASIM_MODEL_35, 0, "LN(X^3-2×X^2+6×X-7)=LN(3×X^2-2×X-1)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3-X^2-4)=LN(X^2+X+2)", "SOLVED: X=3"},
        {CASIM_MODEL_35, 0, "LN(X^3-X^2-4)=LN(X^2+X+2)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-2×X+8)=LN(2×X+2)", "SOLVED: X=2-SQRT(2)×0i1; X=2+SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "LN(X^2-2×X+8)=LN(2×X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(6×X^3+2×X^2-2×X-6)=LN(3×X^3+7×X^2+7×X+3)", "SOLVED: X=3"},
        {CASIM_MODEL_35, 0, "LN(6×X^3+2×X^2-2×X-6)=LN(3×X^3+7×X^2+7×X+3)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(4×X^3+14×X^2+22×X+20)=LN(2×X^3+5×X^2+8×X+5)", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "LN(4×X^3+14×X^2+22×X+20)=LN(2×X^3+5×X^2+8×X+5)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^2+8)=LN(X+3)", "SOLVED: X=(1-SQRT(59)×0i1)÷6; X=(1+SQRT(59)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "LN(3×X^2+8)=LN(X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^3+8×X^2+7×X+6)=LN(3×X^3+5×X^2+5×X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(3×X^3+8×X^2+7×X+6)=LN(3×X^3+5×X^2+5×X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+3×X^2+8×X+17)=LN(3×X+2)",
         "SOLVED: X=-3; X=-SQRT(5)×0i1; X=SQRT(5)×0i1"},
        {CASIM_MODEL_35, 0, "LN(X^3+3×X^2+8×X+17)=LN(3×X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3-5×X^2+12×X-13)=LN(2×X^2-1)",
         "SOLVED: X=2; X=(3-SQRT(39)×0i1)÷4; X=(3+SQRT(39)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LN(2×X^3-5×X^2+12×X-13)=LN(2×X^2-1)", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3+2×X^2+X+10)=LN(2×X^3+3×X+5)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(2×X^3+2×X^2+X+10)=LN(2×X^3+3×X+5)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+X^2-2×X-1)=LN(X^2-2×X)",
         "SOLVED: X=1; X=(-1-SQRT(3)×0i1)÷2; X=(-1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X^3+X^2-2×X-1)=LN(X^2-2×X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3-5×X^2+6×X-7)=LN(X^2-3×X+3)",
         "SOLVED: X=2; X=(1-3×0i1)÷2; X=(1+3×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(2×X^3-5×X^2+6×X-7)=LN(X^2-3×X+3)", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^3+4×X^2+6×X+4)=LN(-X-2)",
         "SOLVED: X=-1; X=(-1-SQRT(71)×0i1)÷6; X=(-1+SQRT(71)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "LN(3×X^3+4×X^2+6×X+4)=LN(-X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3-X^2-6×X-6)=LN(-3×X+3)",
         "SOLVED: X=3; X=-1-SQRT(2)×0i1; X=-1+SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "LN(X^3-X^2-6×X-6)=LN(-3×X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3-5×X+6)=LN(2×X^3-2×X^2-X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(2×X^3-5×X+6)=LN(2×X^3-2×X^2-X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3+2×X^2-3×X+2)=LN(2×X^3-X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(2×X^3+2×X^2-3×X+2)=LN(2×X^3-X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^3+6×X^2+8×X+3)=LN(X-1)",
         "SOLVED: X=-1; X=(-3-SQRT(39)×0i1)÷6; X=(-3+SQRT(39)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "LN(3×X^3+6×X^2+8×X+3)=LN(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^3+5×X^2+5×X+9)=LN(-X^2+X+1)",
         "SOLVED: X=-2; X=-2×SQRT(3)×0i1÷3; X=2×SQRT(3)×0i1÷3"},
        {CASIM_MODEL_35, 0, "LN(3×X^3+5×X^2+5×X+9)=LN(-X^2+X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3-2×X^2+4×X-3)=LN(X-1)",
         "SOLVED: X=(1-SQRT(7)×0i1)÷2; X=(1+SQRT(7)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X^3-2×X^2+4×X-3)=LN(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^2-2×X+3)=LN(X+1)",
         "SOLVED: X=(3-SQRT(15)×0i1)÷6; X=(3+SQRT(15)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "LN(3×X^2-2×X+3)=LN(X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3-X^2-2×X+6)=LN(X^3-X^2+2)", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "LN(2×X^3-X^2-2×X+6)=LN(X^3-X^2+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^2+5×X+6)=LN(2×X)",
         "SOLVED: X=(-1-SQRT(7)×0i1)÷2; X=(-1+SQRT(7)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(3×X^2+5×X+6)=LN(2×X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3+3×X)=LN(2×X^2+3)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "LN(2×X^3+3×X)=LN(2×X^2+3)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+2×X^2-X-5)=LN(-3×X)",
         "SOLVED: X=1; X=(-3-SQRT(11)×0i1)÷2; X=(-3+SQRT(11)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X^3+2×X^2-X-5)=LN(-3×X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(4×X^3-2×X^2+2×X-4)=LN(2×X^3+3×X^2+3×X+2)", "SOLVED: X=3"},
        {CASIM_MODEL_35, 0, "LN(4×X^3-2×X^2+2×X-4)=LN(2×X^3+3×X^2+3×X+2)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+4×X^2+7×X+6)=LN(X^2+2×X+3)", "SOLVED: X=-1"},
        {CASIM_MODEL_35, 0, "LN(X^3+4×X^2+7×X+6)=LN(X^2+2×X+3)", "SOLVED: X=-1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3+3×X^2+10×X+4)=LN(3×X-2)",
         "SOLVED: X=-1; X=(-1-SQRT(47)×0i1)÷4; X=(-1+SQRT(47)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LN(2×X^3+3×X^2+10×X+4)=LN(3×X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^2-3×X+3)=LN(-3×X)", "SOLVED: X=-SQRT(6)×0i1÷2; X=SQRT(6)×0i1÷2"},
        {CASIM_MODEL_35, 0, "LN(2×X^2-3×X+3)=LN(-3×X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(6×X^3+16×X^2+10×X+4)=LN(3×X^3+5×X^2+3×X+1)", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "LN(6×X^3+16×X^2+10×X+4)=LN(3×X^3+5×X^2+3×X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^3+X^2+X-5)=LN(X-1)",
         "SOLVED: X=(-2-2×SQRT(2)×0i1)÷3; X=(-2+2×SQRT(2)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LN(3×X^3+X^2+X-5)=LN(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^3-2×X^2-5×X-9)=LN(3×X^2+3×X+3)",
         "SOLVED: X=3; X=(-2-2×SQRT(2)×0i1)÷3; X=(-2+2×SQRT(2)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LN(3×X^3-2×X^2-5×X-9)=LN(3×X^2+3×X+3)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+6×X+4)=LN(2×X-1)", "SOLVED: X=-2-0i1; X=-2+0i1"},
        {CASIM_MODEL_35, 0, "LN(X^2+6×X+4)=LN(2×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3-X^2+6×X-13)=LN(2×X-1)",
         "SOLVED: X=2; X=(-1-SQRT(23)×0i1)÷2; X=(-1+SQRT(23)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X^3-X^2+6×X-13)=LN(2×X-1)", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(6×X^2+4×X)=LN(3×X^2+2×X-1)",
         "SOLVED: X=(-1-SQRT(2)×0i1)÷3; X=(-1+SQRT(2)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LN(6×X^2+4×X)=LN(3×X^2+2×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^3+6×X^2+8×X+3)=LN(X)",
         "SOLVED: X=-1; X=(-2-SQRT(2)×0i1)÷2; X=(-2+SQRT(2)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(2×X^3+6×X^2+8×X+3)=LN(X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(X^3+3×X^2+18×X+20)=LOG(-3×X^2+3×X+2)",
         "SOLVED: X=-3; X=(-3-SQRT(15)×0i1)÷2; X=(-3+SQRT(15)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LOG(X^3+3×X^2+18×X+20)=LOG(-3×X^2+3×X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(2×X^3+7×X^2+12×X+12)=LOG(2×X^3+5×X^2+9×X+6)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LOG(2×X^3+7×X^2+12×X+12)=LOG(2×X^3+5×X^2+9×X+6)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(3×X^3-5×X^2-3×X-7)=LOG(-X^2-3×X+1)",
         "SOLVED: X=2; X=(-1-SQRT(11)×0i1)÷3; X=(-1+SQRT(11)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LOG(3×X^3-5×X^2-3×X-7)=LOG(-X^2-3×X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(4×X^3+2×X^2+4×X+15)=LOG(2×X^3+3×X+5)", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "LOG(4×X^3+2×X^2+4×X+15)=LOG(2×X^3+3×X+5)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(X^3+X^2-2×X+4)=LOG(-3×X-2)",
         "SOLVED: X=-2; X=(1-SQRT(11)×0i1)÷2; X=(1+SQRT(11)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LOG(X^3+X^2-2×X+4)=LOG(-3×X-2)", "SOLVED: X=-2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(X^2-2×X+1)=LOG(-X^2-1)",
         "SOLVED: X=(1-SQRT(3)×0i1)÷2; X=(1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LOG(X^2-2×X+1)=LOG(-X^2-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(-X^2-2×X)=LOG(-3×X^2+X-2)",
         "SOLVED: X=(3-SQRT(7)×0i1)÷4; X=(3+SQRT(7)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LOG(-X^2-2×X)=LOG(-3×X^2+X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(3×X^3+5×X^2+3×X+10)=LOG(3×X^3+2×X^2+4×X+5)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LOG(3×X^3+5×X^2+3×X+10)=LOG(3×X^3+2×X^2+4×X+5)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(2×X^3+3×X^2-7×X+6)=LOG(2×X^2-3×X+2)", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "LOG(2×X^3+3×X^2-7×X+6)=LOG(2×X^2-3×X+2)", "SOLVED: X=-2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(2×X^3-5×X+6)=LOG(2×X^3-2×X^2-X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LOG(2×X^3-5×X+6)=LOG(2×X^3-2×X^2-X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(6×X^2+4×X+4)=LOG(3×X^2+2×X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LOG(6×X^2+4×X+4)=LOG(3×X^2+2×X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(-X^2+5×X+3)=LOG(-3×X^2+X-3)",
         "SOLVED: X=-1-SQRT(2)×0i1; X=-1+SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "LOG(-X^2+5×X+3)=LOG(-3×X^2+X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(2×X^3-5×X^2+6×X-2)=LOG(X^2-2×X+2)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "LOG(2×X^3-5×X^2+6×X-2)=LOG(X^2-2×X+2)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(2×X^2-X+1)=LOG(-3×X-1)",
         "SOLVED: X=(-1-SQRT(3)×0i1)÷2; X=(-1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LOG(2×X^2-X+1)=LOG(-3×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(X^3-2×X^2+3×X-2)=LOG(X^2-X+2)", "SOLVED: X=2"},
        {CASIM_MODEL_35, 0, "LOG(X^3-2×X^2+3×X-2)=LOG(X^2-X+2)", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+6×X+4)=LN(X-2)", "SOLVED: X=-3; X=-2"},
        {CASIM_MODEL_35, 0, "LN(X^2+6×X+4)=LN(X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5×X-2)=LN(X-3)", "SOLVED: X=-2-SQRT(3); X=-2+SQRT(3)"},
        {CASIM_MODEL_35, 0, "LN(X^2+5×X-2)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+4×X-1)=LN(X-2)", "SOLVED: X=(-3-SQRT(5))÷2; X=(-3+SQRT(5))÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+4×X-1)=LN(X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-X-2)=LN(X+1)", "SOLVED: X=3"},
        {CASIM_MODEL_35, 0, "LN(X^2-X-2)=LN(X+1)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5×X+1)=LN(X-2)", "SOLVED: X=-3; X=-1"},
        {CASIM_MODEL_35, 0, "LN(X^2+5×X+1)=LN(X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5×X-7)=LN(X-1)", "SOLVED: X=-2-SQRT(10); X=-2+SQRT(10)"},
        {CASIM_MODEL_35, 0, "LN(X^2+5×X-7)=LN(X-1)", "SOLVED: X=-2+SQRT(10)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-4)=LN(X+2)", "SOLVED: X=3"},
        {CASIM_MODEL_35, 0, "LN(X^2-4)=LN(X+2)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5×X-3)=LN(X-2)", "SOLVED: X=-2-SQRT(5); X=-2+SQRT(5)"},
        {CASIM_MODEL_35, 0, "LN(X^2+5×X-3)=LN(X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5×X+4)=LN(X)", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "LN(X^2+5×X+4)=LN(X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-3×X-3)=LN(X-2)", "SOLVED: X=2-SQRT(5); X=2+SQRT(5)"},
        {CASIM_MODEL_35, 0, "LN(X^2-3×X-3)=LN(X-2)", "SOLVED: X=2+SQRT(5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5×X-6)=LN(X-3)", "SOLVED: X=-2-SQRT(7); X=-2+SQRT(7)"},
        {CASIM_MODEL_35, 0, "LN(X^2+5×X-6)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+X)=LN(X+1)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "LN(X^2+X)=LN(X+1)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-7)=LN(X-1)", "SOLVED: X=-2; X=3"},
        {CASIM_MODEL_35, 0, "LN(X^2-7)=LN(X-1)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+6×X+8)=LN(X+2)", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "LN(X^2+6×X+8)=LN(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-3×X-2)=LN(X-3)", "SOLVED: X=2-SQRT(3); X=2+SQRT(3)"},
        {CASIM_MODEL_35, 0, "LN(X^2-3×X-2)=LN(X-3)", "SOLVED: X=2+SQRT(3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5×X+6)=LN(X+3)", "SOLVED: X=-1"},
        {CASIM_MODEL_35, 0, "LN(X^2+5×X+6)=LN(X+3)", "SOLVED: X=-1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+4×X)=LN(X+2)", "SOLVED: X=(-3-SQRT(17))÷2; X=(-3+SQRT(17))÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+4×X)=LN(X+2)", "SOLVED: X=(-3+SQRT(17))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+3×X-4)=LN(X-1)", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "LN(X^2+3×X-4)=LN(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5×X-1)=LN(X+1)", "SOLVED: X=-2-SQRT(6); X=-2+SQRT(6)"},
        {CASIM_MODEL_35, 0, "LN(X^2+5×X-1)=LN(X+1)", "SOLVED: X=-2+SQRT(6)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-1)=LN(X+2)", "SOLVED: X=(1-SQRT(13))÷2; X=(1+SQRT(13))÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2-1)=LN(X+2)", "SOLVED: X=(1-SQRT(13))÷2; X=(1+SQRT(13))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-2)+LN(X+3)=LN(-X^3+5×X^2-6×X)",
         "SOLVED: X=1-SQRT(2)×0i1; X=1+SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "LN(X-2)+LN(X+3)=LN(-X^3+5×X^2-6×X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+2)+LN(X-2)=LN(-2×X^2-X-9)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(X+2)+LN(X-2)=LN(-2×X^2-X-9)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+3)+LN(X^2+3×X+6)=LN(X^3+4×X^2+13×X+13)",
         "SOLVED: X=(-1-3×0i1)÷2; X=(-1+3×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X+3)+LN(X^2+3×X+6)=LN(X^3+4×X^2+13×X+13)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+2)+LN(X+2)=LN(-X^2+3×X-1)",
         "SOLVED: X=(-1-SQRT(39)×0i1)÷4; X=(-1+SQRT(39)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LN(X+2)+LN(X+2)=LN(-X^2+3×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+1)+LN(X+2)=LN(-2×X^2+6×X-1)",
         "SOLVED: X=(1-SQRT(3)×0i1)÷2; X=(1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X+1)+LN(X+2)=LN(-2×X^2+6×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+2)+LN(X+1)=LN(-2×X^3+8×X^2-4×X+14)",
         "SOLVED: X=3; X=(1-SQRT(31)×0i1)÷4; X=(1+SQRT(31)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LN(X+2)+LN(X+1)=LN(-2×X^3+8×X^2-4×X+14)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-1)+LN(X-2)=LN(-2×X^2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(X-1)+LN(X-2)=LN(-2×X^2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+3)+LN(3×X^2+3×X+1)=LN(3×X^3+11×X^2+10×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(X+3)+LN(3×X^2+3×X+1)=LN(3×X^3+11×X^2+10×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+2)+LN(X-3)=LN(X-11)", "SOLVED: X=1-2×0i1; X=1+2×0i1"},
        {CASIM_MODEL_35, 0, "LN(X+2)+LN(X-3)=LN(X-11)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+2)+LN(X-2)=LN(-X^2+4×X-10)", "SOLVED: X=1-SQRT(2)×0i1; X=1+SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "LN(X+2)+LN(X-2)=LN(-X^2+4×X-10)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-2)+LN(X-3)=LN(-2×X^3+8×X^2-13×X+10)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(X-2)+LN(X-3)=LN(-2×X^3+8×X^2-13×X+10)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+1)+LN(2×X^2-2×X+4)=LN(2×X^3-3×X^2+5×X-1)",
         "SOLVED: X=(3-SQRT(51)×0i1)÷6; X=(3+SQRT(51)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "LN(X+1)+LN(2×X^2-2×X+4)=LN(2×X^3-3×X^2+5×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-2)+LN(X-2)=LN(-X^2-4×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(X-2)+LN(X-2)=LN(-X^2-4×X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-2)+LN(X-3)=LN(-2×X^3-6×X^2-9×X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(X-2)+LN(X-3)=LN(-2×X^3-6×X^2-9×X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+3)+LN(3×X^2+4×X+5)=LN(3×X^3+10×X^2+21×X+9)",
         "SOLVED: X=(2-SQRT(14)×0i1)÷3; X=(2+SQRT(14)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LN(X+3)+LN(3×X^2+4×X+5)=LN(3×X^3+10×X^2+21×X+9)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+1)+LN(X-3)=LN(-3×X^3+7×X^2-9×X+1)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "LN(X+1)+LN(X-3)=LN(-3×X^3+7×X^2-9×X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+1)+LN(X+2)=LN(-X^2+4×X-2)",
         "SOLVED: X=(1-SQRT(31)×0i1)÷4; X=(1+SQRT(31)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LN(X+1)+LN(X+2)=LN(-X^2+4×X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-3)+LN(2×X^2+3×X+2)=LN(2×X^3-5×X^2-9×X-9)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(X-3)+LN(2×X^2+3×X+2)=LN(2×X^3-5×X^2-9×X-9)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-3)+LN(3×X^2+5)=LN(X^3-15×X^2+3×X-21)", "SOLVED: X=-3; X=-0i1; X=0i1"},
        {CASIM_MODEL_35, 0, "LN(X-3)+LN(3×X^2+5)=LN(X^3-15×X^2+3×X-21)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+1)+LN(X+2)=LN(-X^2+3×X)", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, 0, "LN(X+1)+LN(X+2)=LN(-X^2+3×X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-3)+LN(X+3)=LN(-X^2+3×X-11)",
         "SOLVED: X=(3-SQRT(7)×0i1)÷4; X=(3+SQRT(7)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LN(X-3)+LN(X+3)=LN(-X^2+3×X-11)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-2)+LN(X+1)=LN(-X^2+X-5)", "SOLVED: X=(1+SQRT(5)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X-2)+LN(X+1)=LN(-X^2+X-5)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+2)+LN(2×X^2+3×X+4)=LN(2×X^3+5×X^2+8×X+6)",
         "SOLVED: X=(-1-SQRT(3)×0i1)÷2; X=(-1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X+2)+LN(2×X^2+3×X+4)=LN(2×X^3+5×X^2+8×X+6)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X+1)+LN(2×X^2-2×X+2)=LN(2×X^3-X^2+X-4)", "SOLVED: X=(1-SQRT(23)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X+1)+LN(2×X^2-2×X+2)=LN(2×X^3-X^2+X-4)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X-1)+LN(X-1)=LN(-X^3+X^2+2×X-14)",
         "SOLVED: X=(3-SQRT(11)×0i1)÷2; X=(3+SQRT(11)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(X-1)+LN(X-1)=LN(-X^3+X^2+2×X-14)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3×LN(X+2)=LN(-X^3-X^2+4×X+4)",
         "SOLVED: X=(-3-SQRT(7)×0i1)÷4; X=(-3+SQRT(7)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "3×LN(X+2)=LN(-X^3-X^2+4×X+4)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3×LN(X)=LN(-X^3-3×X^2+3×X-18)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "3×LN(X)=LN(-X^3-3×X^2+3×X-18)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X-3)=LN(-8×X+6)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "2×LN(X-3)=LN(-8×X+6)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3×LN(X-3)=LN(-2×X^3-2×X^2+32×X-24)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "3×LN(X-3)=LN(-2×X^3-2×X^2+32×X-24)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X+1)=LN(-X^2+5×X-3)",
         "SOLVED: X=(3-SQRT(23)×0i1)÷4; X=(3+SQRT(23)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "2×LN(X+1)=LN(-X^2+5×X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X)=LN(-2×X^2-2×X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "2×LN(X)=LN(-2×X^2-2×X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X+1)=LN(-X^2+X-1)",
         "SOLVED: X=(-1-SQRT(15)×0i1)÷4; X=(-1+SQRT(15)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "2×LN(X+1)=LN(-X^2+X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3×LN(X)=LN(-X^3-4×X^2+3×X-9)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "3×LN(X)=LN(-X^3-4×X^2+3×X-9)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X)=LN(-X^2-X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "2×LN(X)=LN(-X^2-X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X)=LN(-X^2-X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "2×LN(X)=LN(-X^2-X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3×LN(X-3)=LN(-2×X^3-10×X^2+25×X-21)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "3×LN(X-3)=LN(-2×X^3-10×X^2+25×X-21)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X)=LN(X-1)", "SOLVED: X=(1-SQRT(3)×0i1)÷2; X=(1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "2×LN(X)=LN(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X+1)=LN(3×X-5)", "SOLVED: X=(1-SQRT(23)×0i1)÷2; X=(1+SQRT(23)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "2×LN(X+1)=LN(3×X-5)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X)=LN(-X^2+X-3)", "SOLVED: X=(1-SQRT(23)×0i1)÷4; X=(1+SQRT(23)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "2×LN(X)=LN(-X^2+X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×LN(X)=LN(-X^2-2×X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "2×LN(X)=LN(-X^2-2×X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^2+X)-LN(X-1)=LN(X+3)",
         "SOLVED: X=(1-SQRT(11)×0i1)÷2; X=(1+SQRT(11)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(2×X^2+X)-LN(X-1)=LN(X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^2+2×X-2)-LN(X-2)=LN(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(2×X^2+2×X-2)-LN(X-2)=LN(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(4×X^2+5×X)-LN(X-2)=LN(X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(4×X^2+5×X)-LN(X-2)=LN(X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^2-3×X)-LN(X+3)=LN(X-2)", "SOLVED: X=2-SQRT(2)×0i1; X=2+SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "LN(2×X^2-3×X)-LN(X+3)=LN(X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^2+X)-LN(X+2)=LN(X-1)", "SOLVED: X=-SQRT(2)×0i1; X=SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "LN(2×X^2+X)-LN(X+2)=LN(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^2+6×X+8)-LN(X+3)=LN(X+1)", "SOLVED: X=-1-2×0i1; X=-1+2×0i1"},
        {CASIM_MODEL_35, 0, "LN(2×X^2+6×X+8)-LN(X+3)=LN(X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^2-7×X+5)-LN(X-1)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(3×X^2-7×X+5)-LN(X-1)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^2+3×X+9)-LN(X+3)=LN(X+2)",
         "SOLVED: X=(1-SQRT(5)×0i1)÷2; X=(1+SQRT(5)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(3×X^2+3×X+9)-LN(X+3)=LN(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(4×X^2-1)-LN(X+2)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(4×X^2-1)-LN(X+2)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(4×X^2-3×X-1)-LN(X-3)=LN(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(4×X^2-3×X-1)-LN(X-3)=LN(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(4×X^2+9)-LN(X-1)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(4×X^2+9)-LN(X-1)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^2+2×X+2)-LN(X-2)=LN(X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(3×X^2+2×X+2)-LN(X-2)=LN(X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^2+5×X+7)-LN(X+3)=LN(X+1)",
         "SOLVED: X=(-1-SQRT(15)×0i1)÷2; X=(-1+SQRT(15)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(2×X^2+5×X+7)-LN(X+3)=LN(X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^2-2×X+13)-LN(X-3)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "LN(3×X^2-2×X+13)-LN(X-3)=LN(X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^2+X+7)-LN(X+1)=LN(X+2)", "SOLVED: X=1-2×0i1; X=1+2×0i1"},
        {CASIM_MODEL_35, 0, "LN(2×X^2+X+7)-LN(X+1)=LN(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4-5×X^2-11×X-5)=X^2+X+2",
         "SOLVED: X=-3; X=(-2-SQRT(2)×0i1)÷2; X=(-2+SQRT(2)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "SQRT(X^4-5×X^2-11×X-5)=X^2+X+2", "SOLVED: X=-3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X^2-7×X-1)=X-2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X^2-7×X-1)=X-2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X^2-X-3)=X+1", "SOLVED: X=(-3-SQRT(39)×0i1)÷6; X=(-3+SQRT(39)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X^2-X-3)=X+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4-7×X^3-9×X^2)=X^2-2×X-2", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "SQRT(X^4-7×X^3-9×X^2)=X^2-2×X-2", "SOLVED: X=-2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X^2+2×X+2)=X+2", "SOLVED: X=(-1-SQRT(5)×0i1)÷3; X=(-1+SQRT(5)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X^2+2×X+2)=X+2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4+X^3+13×X^2-25×X+19)=X^2+2×X-2", "SOLVED: X=3"},
        {CASIM_MODEL_35, 0, "SQRT(X^4+X^3+13×X^2-25×X+19)=X^2+2×X-2", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X^2-3×X+4)=X-3", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X^2-3×X+4)=X-3", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4-5×X^3+2×X^2-4×X-3)=X^2-2×X", "SOLVED: X=-1"},
        {CASIM_MODEL_35, 0, "SQRT(X^4-5×X^3+2×X^2-4×X-3)=X^2-2×X", "SOLVED: X=-1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X^2-5)=X+1", "SOLVED: X=(-1-SQRT(17)×0i1)÷3; X=(-1+SQRT(17)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X^2-5)=X+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4+X^3+8×X^2+3×X+7)=X^2+2×X-1", "SOLVED: X=3"},
        {CASIM_MODEL_35, 0, "SQRT(X^4+X^3+8×X^2+3×X+7)=X^2+2×X-1", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-5×X+1)=X-2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-5×X+1)=X-2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X^2-4×X+8)=X-3", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X^2-4×X+8)=X-3", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X^2+6×X+5)=X+3", "SOLVED: X=-SQRT(2)×0i1; X=SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "SQRT(-X^2+6×X+5)=X+3", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4+X^3-4×X^2-2)=X^2+2×X+1",
         "SOLVED: X=-3; X=(-1-SQRT(11)×0i1)÷6; X=(-1+SQRT(11)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "SQRT(X^4+X^3-4×X^2-2)=X^2+2×X+1", "SOLVED: X=-3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X^2-3×X+1)=X-2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X^2-3×X+1)=X-2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4-X^3-5×X^2-8×X-11)=X^2+X+1", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "SQRT(X^4-X^3-5×X^2-8×X-11)=X^2+X+1", "SOLVED: X=-2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4-5×X^3-3×X^2-5×X-8)=X^2-X+2",
         "SOLVED: X=-3; X=(1-SQRT(47)×0i1)÷6; X=(1+SQRT(47)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "SQRT(X^4-5×X^3-3×X^2-5×X-8)=X^2-X+2", "SOLVED: X=-3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4-5×X^3+3×X^2+10×X-17)=X^2-2×X-1", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "SQRT(X^4-5×X^3+3×X^2+10×X-17)=X^2-2×X-1", "SOLVED: X=-3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4-X^3-X^2+2)=X^2", "SOLVED: X=1; X=-1-0i1"},
        {CASIM_MODEL_35, 0, "SQRT(X^4-X^3-X^2+2)=X^2", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4+X^3-X-9)=X^2+2×X-1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X^4+X^3-X-9)=X^2+2×X-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X^2-5×X)=X-1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X^2-5×X)=X-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X^2+4×X-2)=X+2", "SOLVED: X=-SQRT(3)×0i1; X=SQRT(3)×0i1"},
        {CASIM_MODEL_35, 0, "SQRT(-X^2+4×X-2)=X+2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^4-5×X^3+14×X^2-10×X+22)=X^2-X+2", "SOLVED: X=3; X=-SQRT(2)×0i1"},
        {CASIM_MODEL_35, 0, "SQRT(X^4-5×X^3+14×X^2-10×X+22)=X^2-X+2", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X^2+X)=X+2", "SOLVED: X=(-3-SQRT(23)×0i1)÷4; X=(-3+SQRT(23)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "SQRT(-X^2+X)=X+2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X^2-5×X-2)=X-1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-X^2-5×X-2)=X-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(-9×X^5+3×X^4+9×X^3-22×X^2+12×X-7)=LN(-3×X-1)",
         "PARTIAL, DEGREE 3 LEFT: X=(3-SQRT(15)×0i1)÷6; X=(3+SQRT(15)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "LN(-9×X^5+3×X^4+9×X^3-22×X^2+12×X-7)=LN(-3×X-1)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(-6×X^5+7×X^4-13×X^3+10×X^2-2×X+1)=LN(3×X)",
         "PARTIAL, DEGREE 3 LEFT: X=(1-SQRT(2)×0i1)÷3; X=(1+SQRT(2)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LN(-6×X^5+7×X^4-13×X^3+10×X^2-2×X+1)=LN(3×X)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(2×X^5+6×X^4-X^3+9×X^2-17×X-16)=LN(-2×X-1)",
         "PARTIAL, DEGREE 3 LEFT: X=-SQRT(10)×0i1÷2; X=SQRT(10)×0i1÷2"},
        {CASIM_MODEL_35, 0, "LN(2×X^5+6×X^4-X^3+9×X^2-17×X-16)=LN(-2×X-1)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(-6×X^5-2×X^4-5×X^3+3×X^2-6×X-2)=LN(3×X+3)",
         "PARTIAL, DEGREE 3 LEFT: X=(-2-SQRT(11)×0i1)÷3; X=(-2+SQRT(11)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LN(-6×X^5-2×X^4-5×X^3+3×X^2-6×X-2)=LN(3×X+3)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(4×X^5+11×X^3-2×X^2+8×X-4)=LN(-2×X-1)",
         "PARTIAL, DEGREE 3 LEFT: X=(1-SQRT(23)×0i1)÷4; X=(1+SQRT(23)×0i1)÷4"},
        {CASIM_MODEL_35, 0, "LN(4×X^5+11×X^3-2×X^2+8×X-4)=LN(-2×X-1)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(-3×X^5-7×X^4-5×X^3+14×X^2+16×X+15)=LN(3×X+3)",
         "PARTIAL, DEGREE 3 LEFT: X=(-3-SQRT(7)×0i1)÷2; X=(-3+SQRT(7)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(-3×X^5-7×X^4-5×X^3+14×X^2+16×X+15)=LN(3×X+3)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(-4×X^5+2×X^4-16×X^3+3×X^2-16×X-6)=LN(-X-1)",
         "PARTIAL, DEGREE 3 LEFT: X=-SQRT(10)×0i1÷2; X=SQRT(10)×0i1÷2"},
        {CASIM_MODEL_35, 0, "LN(-4×X^5+2×X^4-16×X^3+3×X^2-16×X-6)=LN(-X-1)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(4×X^5-4×X^3+18×X^2-14×X+12)=LN(X+3)",
         "PARTIAL, DEGREE 3 LEFT: X=(1-SQRT(5)×0i1)÷2; X=(1+SQRT(5)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "LN(4×X^5-4×X^3+18×X^2-14×X+12)=LN(X+3)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(3×X^5+13×X^4+6×X^3-12×X^2-22×X-10)=LN(-X-1)",
         "PARTIAL, DEGREE 3 LEFT: X=(-2-SQRT(5)×0i1)÷3; X=(-2+SQRT(5)×0i1)÷3"},
        {CASIM_MODEL_35, 0, "LN(3×X^5+13×X^4+6×X^3-12×X^2-22×X-10)=LN(-X-1)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(9×X^5+3×X^4-6×X^3+6×X^2+X+4)=LN(X+1)",
         "PARTIAL, DEGREE 3 LEFT: X=(-1-SQRT(11)×0i1)÷6; X=(-1+SQRT(11)×0i1)÷6"},
        {CASIM_MODEL_35, 0, "LN(9×X^5+3×X^4-6×X^3+6×X^2+X+4)=LN(X+1)", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4+X)=LN(X-2)", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^4+X)=LN(X-2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4-2×X+8)=LN(-2×X+3)", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^4-2×X+8)=LN(-2×X+3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4+X+3)=LN(X+2)", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^4+X+3)=LN(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4-2×X-2)=LN(-2×X-3)", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^4-2×X-2)=LN(-2×X-3)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4+3×X+3)=LN(3×X+1)", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^4+3×X+3)=LN(3×X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4+3×X+3)=LN(3×X+2)", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^4+3×X+3)=LN(3×X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+1)=3", "PARTIAL, DEGREE 2 LEFT: X=(EXP(3)-1)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3+1)=3", "SOLVED: X=(EXP(3)-1)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^6+4)=1", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^6+4)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^5-2)=-1", "PARTIAL, DEGREE 4 LEFT: X=(EXP(-1)+2)^(1÷5)"},
        {CASIM_MODEL_35, 0, "LN(X^5-2)=-1", "SOLVED: X=(EXP(-1)+2)^(1÷5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-3)=2", "SOLVED: X=-SQRT(EXP(2)+3); X=SQRT(EXP(2)+3)"},
        {CASIM_MODEL_35, 0, "LN(X^2-3)=2", "SOLVED: X=-SQRT(EXP(2)+3); X=SQRT(EXP(2)+3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-4)=3", "SOLVED: X=-SQRT(EXP(3)+4); X=SQRT(EXP(3)+4)"},
        {CASIM_MODEL_35, 0, "LN(X^2-4)=3", "SOLVED: X=-SQRT(EXP(3)+4); X=SQRT(EXP(3)+4)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3)=1", "PARTIAL, DEGREE 2 LEFT: X=EXP(1)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3)=1", "SOLVED: X=EXP(1)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-1)=1", "SOLVED: X=-SQRT(EXP(1)+1); X=SQRT(EXP(1)+1)"},
        {CASIM_MODEL_35, 0, "LN(X^2-1)=1", "SOLVED: X=-SQRT(EXP(1)+1); X=SQRT(EXP(1)+1)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^6-3)=3",
         "PARTIAL, DEGREE 4 LEFT: X=-(EXP(3)+3)^(1÷6); X=(EXP(3)+3)^(1÷6)"},
        {CASIM_MODEL_35, 0, "LN(X^6-3)=3", "SOLVED: X=-(EXP(3)+3)^(1÷6); X=(EXP(3)+3)^(1÷6)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5)=1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+5)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4+2)=1",
         "PARTIAL, DEGREE 2 LEFT: X=-(EXP(1)-2)^(1÷4); X=(EXP(1)-2)^(1÷4)"},
        {CASIM_MODEL_35, 0, "LN(X^4+2)=1", "SOLVED: X=-(EXP(1)-2)^(1÷4); X=(EXP(1)-2)^(1÷4)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^5-4)=2", "PARTIAL, DEGREE 4 LEFT: X=(EXP(2)+4)^(1÷5)"},
        {CASIM_MODEL_35, 0, "LN(X^5-4)=2", "SOLVED: X=(EXP(2)+4)^(1÷5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^5)=3", "PARTIAL, DEGREE 4 LEFT: X=EXP(3)^(1÷5)"},
        {CASIM_MODEL_35, 0, "LN(X^5)=3", "SOLVED: X=EXP(3)^(1÷5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-5)=3", "SOLVED: X=-SQRT(EXP(3)+5); X=SQRT(EXP(3)+5)"},
        {CASIM_MODEL_35, 0, "LN(X^2-5)=3", "SOLVED: X=-SQRT(EXP(3)+5); X=SQRT(EXP(3)+5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+4)=-1", "PARTIAL, DEGREE 2 LEFT: X=-(-EXP(-1)+4)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3+4)=-1", "SOLVED: X=-(-EXP(-1)+4)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+1)=1", "SOLVED: X=-SQRT(EXP(1)-1); X=SQRT(EXP(1)-1)"},
        {CASIM_MODEL_35, 0, "LN(X^2+1)=1", "SOLVED: X=-SQRT(EXP(1)-1); X=SQRT(EXP(1)-1)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4+2)=2",
         "PARTIAL, DEGREE 2 LEFT: X=-(EXP(2)-2)^(1÷4); X=(EXP(2)-2)^(1÷4)"},
        {CASIM_MODEL_35, 0, "LN(X^4+2)=2", "SOLVED: X=-(EXP(2)-2)^(1÷4); X=(EXP(2)-2)^(1÷4)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4-2)=2",
         "PARTIAL, DEGREE 2 LEFT: X=-(EXP(2)+2)^(1÷4); X=(EXP(2)+2)^(1÷4)"},
        {CASIM_MODEL_35, 0, "LN(X^4-2)=2", "SOLVED: X=-(EXP(2)+2)^(1÷4); X=(EXP(2)+2)^(1÷4)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4-1)=3",
         "PARTIAL, DEGREE 2 LEFT: X=-(EXP(3)+1)^(1÷4); X=(EXP(3)+1)^(1÷4)"},
        {CASIM_MODEL_35, 0, "LN(X^4-1)=3", "SOLVED: X=-(EXP(3)+1)^(1÷4); X=(EXP(3)+1)^(1÷4)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^6+1)=-1", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^6+1)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3-2)=3", "PARTIAL, DEGREE 2 LEFT: X=(EXP(3)+2)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3-2)=3", "SOLVED: X=(EXP(3)+2)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^5+2)=-1", "PARTIAL, DEGREE 4 LEFT: X=-(-EXP(-1)+2)^(1÷5)"},
        {CASIM_MODEL_35, 0, "LN(X^5+2)=-1", "SOLVED: X=-(-EXP(-1)+2)^(1÷5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^5-4)=-1", "PARTIAL, DEGREE 4 LEFT: X=(EXP(-1)+4)^(1÷5)"},
        {CASIM_MODEL_35, 0, "LN(X^5-4)=-1", "SOLVED: X=(EXP(-1)+4)^(1÷5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3-3)=-1", "PARTIAL, DEGREE 2 LEFT: X=(EXP(-1)+3)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3-3)=-1", "SOLVED: X=(EXP(-1)+3)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^5-3)=2", "PARTIAL, DEGREE 4 LEFT: X=(EXP(2)+3)^(1÷5)"},
        {CASIM_MODEL_35, 0, "LN(X^5-3)=2", "SOLVED: X=(EXP(2)+3)^(1÷5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+2)=2", "PARTIAL, DEGREE 2 LEFT: X=(EXP(2)-2)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3+2)=2", "SOLVED: X=(EXP(2)-2)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^6+1)=3",
         "PARTIAL, DEGREE 4 LEFT: X=-(EXP(3)-1)^(1÷6); X=(EXP(3)-1)^(1÷6)"},
        {CASIM_MODEL_35, 0, "LN(X^6+1)=3", "SOLVED: X=-(EXP(3)-1)^(1÷6); X=(EXP(3)-1)^(1÷6)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^6+1)=2",
         "PARTIAL, DEGREE 4 LEFT: X=-(EXP(2)-1)^(1÷6); X=(EXP(2)-1)^(1÷6)"},
        {CASIM_MODEL_35, 0, "LN(X^6+1)=2", "SOLVED: X=-(EXP(2)-1)^(1÷6); X=(EXP(2)-1)^(1÷6)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+5)=3", "SOLVED: X=-SQRT(EXP(3)-5); X=SQRT(EXP(3)-5)"},
        {CASIM_MODEL_35, 0, "LN(X^2+5)=3", "SOLVED: X=-SQRT(EXP(3)-5); X=SQRT(EXP(3)-5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+3)=2", "PARTIAL, DEGREE 2 LEFT: X=(EXP(2)-3)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3+3)=2", "SOLVED: X=(EXP(2)-3)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+5)=1", "PARTIAL, DEGREE 2 LEFT: X=-(-EXP(1)+5)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3+5)=1", "SOLVED: X=-(-EXP(1)+5)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^6-2)=2",
         "PARTIAL, DEGREE 4 LEFT: X=-(EXP(2)+2)^(1÷6); X=(EXP(2)+2)^(1÷6)"},
        {CASIM_MODEL_35, 0, "LN(X^6-2)=2", "SOLVED: X=-(EXP(2)+2)^(1÷6); X=(EXP(2)+2)^(1÷6)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+1)=1", "PARTIAL, DEGREE 2 LEFT: X=(EXP(1)-1)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3+1)=1", "SOLVED: X=(EXP(1)-1)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^3+1)=-1", "PARTIAL, DEGREE 2 LEFT: X=-(-EXP(-1)+1)^(1÷3)"},
        {CASIM_MODEL_35, 0, "LN(X^3+1)=-1", "SOLVED: X=-(-EXP(-1)+1)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^5-1)=3", "PARTIAL, DEGREE 4 LEFT: X=(EXP(3)+1)^(1÷5)"},
        {CASIM_MODEL_35, 0, "LN(X^5-1)=3", "SOLVED: X=(EXP(3)+1)^(1÷5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4+5)=3",
         "PARTIAL, DEGREE 2 LEFT: X=-(EXP(3)-5)^(1÷4); X=(EXP(3)-5)^(1÷4)"},
        {CASIM_MODEL_35, 0, "LN(X^4+5)=3", "SOLVED: X=-(EXP(3)-5)^(1÷4); X=(EXP(3)-5)^(1÷4)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-4)=2", "SOLVED: X=-SQRT(EXP(2)+4); X=SQRT(EXP(2)+4)"},
        {CASIM_MODEL_35, 0, "LN(X^2-4)=2", "SOLVED: X=-SQRT(EXP(2)+4); X=SQRT(EXP(2)+4)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^4-1)=1",
         "PARTIAL, DEGREE 2 LEFT: X=-(EXP(1)+1)^(1÷4); X=(EXP(1)+1)^(1÷4)"},
        {CASIM_MODEL_35, 0, "LN(X^4-1)=1", "SOLVED: X=-(EXP(1)+1)^(1÷4); X=(EXP(1)+1)^(1÷4)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-3×X+1)=1",
         "SOLVED: X=-SQRT(4×EXP(1)+5)÷2+3÷2; X=SQRT(4×EXP(1)+5)÷2+3÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2-3×X+1)=1", "SOLVED: X=-SQRT(4×EXP(1)+5)÷2+3÷2; X=SQRT(4×EXP(1)+5)÷2+3÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+7)=1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+7)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+2×X+4)=-1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+2×X+4)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-X)=1", "SOLVED: X=-SQRT(4×EXP(1)+1)÷2+1÷2; X=SQRT(4×EXP(1)+1)÷2+1÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2-X)=1", "SOLVED: X=-SQRT(4×EXP(1)+1)÷2+1÷2; X=SQRT(4×EXP(1)+1)÷2+1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+X+4)=-1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+X+4)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+X)=1", "SOLVED: X=-SQRT(4×EXP(1)+1)÷2-1÷2; X=SQRT(4×EXP(1)+1)÷2-1÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+X)=1", "SOLVED: X=-SQRT(4×EXP(1)+1)÷2-1÷2; X=SQRT(4×EXP(1)+1)÷2-1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-3×X+7)=2",
         "SOLVED: X=-SQRT(4×EXP(2)-19)÷2+3÷2; X=SQRT(4×EXP(2)-19)÷2+3÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2-3×X+7)=2", "SOLVED: X=-SQRT(4×EXP(2)-19)÷2+3÷2; X=SQRT(4×EXP(2)-19)÷2+3÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+X+2)=2", "SOLVED: X=-SQRT(4×EXP(2)-7)÷2-1÷2; X=SQRT(4×EXP(2)-7)÷2-1÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+X+2)=2", "SOLVED: X=-SQRT(4×EXP(2)-7)÷2-1÷2; X=SQRT(4×EXP(2)-7)÷2-1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-2×X+3)=1", "SOLVED: X=-SQRT(4×EXP(1)-8)÷2+1; X=SQRT(4×EXP(1)-8)÷2+1"},
        {CASIM_MODEL_35, 0, "LN(X^2-2×X+3)=1", "SOLVED: X=-SQRT(4×EXP(1)-8)÷2+1; X=SQRT(4×EXP(1)-8)÷2+1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+X+5)=-1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+X+5)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+2×X+7)=1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+2×X+7)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+2×X)=-1", "SOLVED: X=-SQRT(4×EXP(-1)+4)÷2-1; X=SQRT(4×EXP(-1)+4)÷2-1"},
        {CASIM_MODEL_35, 0, "LN(X^2+2×X)=-1", "SOLVED: X=-SQRT(4×EXP(-1)+4)÷2-1; X=SQRT(4×EXP(-1)+4)÷2-1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-X+3)=1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2-X+3)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-2×X+7)=-1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2-2×X+7)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+2×X+2)=1", "SOLVED: X=-SQRT(4×EXP(1)-4)÷2-1; X=SQRT(4×EXP(1)-4)÷2-1"},
        {CASIM_MODEL_35, 0, "LN(X^2+2×X+2)=1", "SOLVED: X=-SQRT(4×EXP(1)-4)÷2-1; X=SQRT(4×EXP(1)-4)÷2-1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+2×X-2)=1", "SOLVED: X=-SQRT(4×EXP(1)+12)÷2-1; X=SQRT(4×EXP(1)+12)÷2-1"},
        {CASIM_MODEL_35, 0, "LN(X^2+2×X-2)=1", "SOLVED: X=-SQRT(4×EXP(1)+12)÷2-1; X=SQRT(4×EXP(1)+12)÷2-1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+2×X+1)=-1", "SOLVED: X=-SQRT(4×EXP(-1))÷2-1; X=SQRT(4×EXP(-1))÷2-1"},
        {CASIM_MODEL_35, 0, "LN(X^2+2×X+1)=-1", "SOLVED: X=-SQRT(4×EXP(-1))÷2-1; X=SQRT(4×EXP(-1))÷2-1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+2×X+2)=-1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+2×X+2)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-X+2)=2", "SOLVED: X=-SQRT(4×EXP(2)-7)÷2+1÷2; X=SQRT(4×EXP(2)-7)÷2+1÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2-X+2)=2", "SOLVED: X=-SQRT(4×EXP(2)-7)÷2+1÷2; X=SQRT(4×EXP(2)-7)÷2+1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-X+7)=2",
         "SOLVED: X=-SQRT(4×EXP(2)-27)÷2+1÷2; X=SQRT(4×EXP(2)-27)÷2+1÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2-X+7)=2", "SOLVED: X=-SQRT(4×EXP(2)-27)÷2+1÷2; X=SQRT(4×EXP(2)-27)÷2+1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-X+5)=2",
         "SOLVED: X=-SQRT(4×EXP(2)-19)÷2+1÷2; X=SQRT(4×EXP(2)-19)÷2+1÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2-X+5)=2", "SOLVED: X=-SQRT(4×EXP(2)-19)÷2+1÷2; X=SQRT(4×EXP(2)-19)÷2+1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+3×X+3)=1",
         "SOLVED: X=-SQRT(4×EXP(1)-3)÷2-3÷2; X=SQRT(4×EXP(1)-3)÷2-3÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+3×X+3)=1", "SOLVED: X=-SQRT(4×EXP(1)-3)÷2-3÷2; X=SQRT(4×EXP(1)-3)÷2-3÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+3×X+8)=2",
         "SOLVED: X=-SQRT(4×EXP(2)-23)÷2-3÷2; X=SQRT(4×EXP(2)-23)÷2-3÷2"},
        {CASIM_MODEL_35, 0, "LN(X^2+3×X+8)=2", "SOLVED: X=-SQRT(4×EXP(2)-23)÷2-3÷2; X=SQRT(4×EXP(2)-23)÷2-3÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-2×X-2)=2", "SOLVED: X=-SQRT(4×EXP(2)+12)÷2+1; X=SQRT(4×EXP(2)+12)÷2+1"},
        {CASIM_MODEL_35, 0, "LN(X^2-2×X-2)=2", "SOLVED: X=-SQRT(4×EXP(2)+12)÷2+1; X=SQRT(4×EXP(2)+12)÷2+1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2+8)=2", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2+8)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X^2-3×X+5)=-1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "LN(X^2-3×X+5)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+X)-SQRT(X-1)=1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+X)-SQRT(X-1)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-3×X+3)=SQRT(2×X+4)+2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-3×X+3)=SQRT(2×X+4)+2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-6)=SQRT(2×X-2)+1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X-6)=SQRT(2×X-2)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-3×X+1)-SQRT(-X)=1", "PARTIAL, DEGREE 3 LEFT: X=0"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-3×X+1)-SQRT(-X)=1", "PARTIAL, DEGREE 3 LEFT: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X+1)=SQRT(X-1)", "SOLVED: X=2÷3"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X+1)=SQRT(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-5)-SQRT(X^2+2)=1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X-5)-SQRT(X^2+2)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X+6)+SQRT(2×X+4)=2", "SOLVED: X=-15÷8"},
        {CASIM_MODEL_35, 0, "SQRT(2×X+6)+SQRT(2×X+4)=2", "SOLVED: X=-15÷8"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-1)+SQRT(2×X-2)=2", "SOLVED: X=13-8×SQRT(2)"},
        {CASIM_MODEL_35, 0, "SQRT(X-1)+SQRT(2×X-2)=2", "SOLVED: X=13-8×SQRT(2)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-X-4)=SQRT(2×X+2)", "SOLVED: X=(3-SQRT(33))÷2; X=(3+SQRT(33))÷2"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-X-4)=SQRT(2×X+2)", "SOLVED: X=(3+SQRT(33))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-X-2)=SQRT(X^2+2×X)", "SOLVED: X=-2÷3"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-X-2)=SQRT(X^2+2×X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+2×X+4)-SQRT(-2×X)=-2", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+2×X+4)-SQRT(-2×X)=-2", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X)-SQRT(2×X+1)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X)-SQRT(2×X+1)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+2)+SQRT(X-3)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X+2)+SQRT(X-3)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+1)+SQRT(X^2-3×X)=2", "SOLVED: X=(15-12×SQRT(2))÷7"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+1)+SQRT(X^2-3×X)=2", "SOLVED: X=(15-12×SQRT(2))÷7"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+5)=SQRT(X+6)-2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X+5)=SQRT(X+6)-2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-3×X+2)=SQRT(X+1)", "SOLVED: X=2-SQRT(3); X=2+SQRT(3)"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-3×X+2)=SQRT(X+1)", "SOLVED: X=2-SQRT(3); X=2+SQRT(3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+3×X-1)=SQRT(2×X-2)+1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+3×X-1)=SQRT(2×X-2)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+1)+SQRT(-2×X+1)=2", "SOLVED: X=-8÷9; X=0"},
        {CASIM_MODEL_35, 0, "SQRT(X+1)+SQRT(-2×X+1)=2", "SOLVED: X=-8÷9; X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X-3)=SQRT(-2×X)-1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(-X-3)=SQRT(-2×X)-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X-4)=SQRT(2×X-2)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(2×X-4)=SQRT(2×X-2)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+4)+SQRT(-2×X)=2", "SOLVED: X=0"},
        {CASIM_MODEL_35, 0, "SQRT(X+4)+SQRT(-2×X)=2", "SOLVED: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X+3)+SQRT(X^2+2×X+3)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(-X+3)+SQRT(X^2+2×X+3)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-3)-SQRT(2×X-2)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X-3)-SQRT(2×X-2)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-2×X-1)+SQRT(-2×X+4)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-2×X-1)+SQRT(-2×X+4)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+2×X)=SQRT(-X-2)-1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+2×X)=SQRT(-X-2)-1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X+1)=SQRT(X^2+X+2)-1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(-X+1)=SQRT(X^2+X+2)-1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X+5)=SQRT(X+6)-2", "SOLVED: X=(-1+6×SQRT(2))÷2"},
        {CASIM_MODEL_35, 0, "SQRT(-X+5)=SQRT(X+6)-2", "SOLVED: X=(-1+6×SQRT(2))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X-4)=SQRT(2×X+2)", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "SQRT(-X-4)=SQRT(2×X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+5)=SQRT(-X+4)+2", "SOLVED: X=(-1+2×SQRT(14))÷2"},
        {CASIM_MODEL_35, 0, "SQRT(X+5)=SQRT(-X+4)+2", "SOLVED: X=(-1+2×SQRT(14))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+3×X-3)+SQRT(X-3)=1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+3×X-3)+SQRT(X-3)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-2)=SQRT(X-6)+3", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X-2)=SQRT(X-6)+3", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X+3)=SQRT(-X-3)+1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(2×X+3)=SQRT(-X-3)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-2×X-4)=SQRT(X-2)", "SOLVED: X=(3-SQRT(17))÷2; X=(3+SQRT(17))÷2"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-2×X-4)=SQRT(X-2)", "SOLVED: X=(3+SQRT(17))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-2)+SQRT(X+1)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X-2)+SQRT(X+1)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-X-4)-SQRT(X^2-2×X+2)=-1",
         "SOLVED: X=(-3-2×SQRT(33))÷3; X=(-3+2×SQRT(33))÷3"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-X-4)-SQRT(X^2-2×X+2)=-1", "SOLVED: X=(-3-2×SQRT(33))÷3; X=(-3+2×SQRT(33))÷3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X-2)+SQRT(2×X-3)=2", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(-X-2)+SQRT(2×X-3)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-2×X-2)=SQRT(-X-5)",
         "SOLVED: X=(1-SQRT(11)×0i1)÷2; X=(1+SQRT(11)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-2×X-2)=SQRT(-X-5)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X+2)=SQRT(-2×X-3)+3", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(-X+2)=SQRT(-2×X-3)+3", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X+3)=SQRT(-2×X+2)", "SOLVED: X=-1÷4"},
        {CASIM_MODEL_35, 0, "SQRT(2×X+3)=SQRT(-2×X+2)", "SOLVED: X=-1÷4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-X-3)=SQRT(-X-1)", "SOLVED: X=-SQRT(2); X=SQRT(2)"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-X-3)=SQRT(-X-1)", "SOLVED: X=-SQRT(2)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X-6)+SQRT(X^2-2×X-4)=3", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(2×X-6)+SQRT(X^2-2×X-4)=3", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+1)-SQRT(X^2-2×X)=3", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X+1)-SQRT(X^2-2×X)=3", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+2)=SQRT(X^2+X+2)-2", "PARTIAL, DEGREE 3 LEFT: X=-2"},
        {CASIM_MODEL_35, 0, "SQRT(X+2)=SQRT(X^2+X+2)-2", "PARTIAL, DEGREE 3 LEFT: X=-2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X-3)+SQRT(2×X-2)=2", "SOLVED: X=57÷32"},
        {CASIM_MODEL_35, 0, "SQRT(2×X-3)+SQRT(2×X-2)=2", "SOLVED: X=57÷32"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X-5)=SQRT(X+1)", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "SQRT(-X-5)=SQRT(X+1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X+6)=SQRT(X^2+2×X-2)", "SOLVED: X=(-3-SQRT(41))÷2; X=(-3+SQRT(41))÷2"},
        {CASIM_MODEL_35, 0, "SQRT(-X+6)=SQRT(X^2+2×X-2)", "SOLVED: X=(-3-SQRT(41))÷2; X=(-3+SQRT(41))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+X+2)-SQRT(X^2+X+3)=2", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+X+2)-SQRT(X^2+X+3)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X+4)=SQRT(2×X+1)-2", "SOLVED: X=(13+4×SQRT(19))÷9"},
        {CASIM_MODEL_35, 0, "SQRT(-X+4)=SQRT(2×X+1)-2", "SOLVED: X=(13+4×SQRT(19))÷9"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+3×X+4)=SQRT(2×X-6)+1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+3×X+4)=SQRT(2×X-6)+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+1)+SQRT(-X-3)=1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X+1)+SQRT(-X-3)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-3)=SQRT(-X-6)",
         "SOLVED: X=(-1-SQRT(11)×0i1)÷2; X=(-1+SQRT(11)×0i1)÷2"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-3)=SQRT(-X-6)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X-1)+SQRT(X^2-3×X+2)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(2×X-1)+SQRT(X^2-3×X+2)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X-2)-SQRT(X^2+3×X+3)=1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(2×X-2)-SQRT(X^2+3×X+3)=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-2×X)+SQRT(-2×X-2)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-2×X)+SQRT(-2×X-2)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-2)+SQRT(2×X)=2", "SOLVED: X=2"},
        {CASIM_MODEL_35, 0, "SQRT(X-2)+SQRT(2×X)=2", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-3×X+3)-SQRT(-2×X-5)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-3×X+3)-SQRT(-2×X-5)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X-2)=SQRT(X^2+3×X-1)+3", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(-X-2)=SQRT(X^2+3×X-1)+3", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+5)-SQRT(-2×X+2)=1", "SOLVED: X=(-10+2×SQRT(34))÷9"},
        {CASIM_MODEL_35, 0, "SQRT(X+5)-SQRT(-2×X+2)=1", "SOLVED: X=(-10+2×SQRT(34))÷9"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(-X+2)=SQRT(X-1)", "SOLVED: X=3÷2"},
        {CASIM_MODEL_35, 0, "SQRT(-X+2)=SQRT(X-1)", "SOLVED: X=3÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+2×X+1)=SQRT(X^2+X+2)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+2×X+1)=SQRT(X^2+X+2)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+3×X+4)=SQRT(X+4)-2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+3×X+4)=SQRT(X+4)-2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+3)-SQRT(X^2+X+4)=1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X+3)-SQRT(X^2+X+4)=1", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-1)+SQRT(-X-3)=2", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X-1)+SQRT(-X-3)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-X-4)-SQRT(-2×X+3)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-X-4)-SQRT(-2×X+3)=2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-3)=SQRT(X-4)+2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X-3)=SQRT(X-4)+2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(2×X-6)=SQRT(X^2-X-3)-2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(2×X-6)=SQRT(X^2-X-3)-2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+2)-SQRT(-X-6)=2", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X+2)-SQRT(-X-6)=2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(2÷3)-X^(1÷3)+1=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "X^(2÷3)-X^(1÷3)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷3)=X-1", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X^(1÷3)=X-1", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷3)+X^(2÷3)=2", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "X^(1÷3)+X^(2÷3)=2", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷5)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "X^(1÷5)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷3)=-2", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "X^(1÷3)=-2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(2÷3)+X^(1÷3)+1=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "X^(2÷3)+X^(1÷3)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷3)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "X^(1÷3)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(3÷5)=8", "SOLVED: X=32"},
        {CASIM_MODEL_35, 0, "X^(3÷5)=8", "SOLVED: X=32"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷3)=X", "SOLVED: X=0; X=1"},
        {CASIM_MODEL_35, 0, "X^(1÷3)=X", "SOLVED: X=0; X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2×X^(1÷3)-X^(2÷3)=5", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "2×X^(1÷3)-X^(2÷3)=5", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(2×X+5)=SQRT(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "ABS(2×X+5)=SQRT(X+2)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)=SQRT(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "ABS(X)=SQRT(X-1)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X-1)=SQRT(X^2+1)", "SOLVED: X=0"},
        {CASIM_MODEL_35, 0, "ABS(X-1)=SQRT(X^2+1)", "SOLVED: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)+SQRT(X)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "ABS(X)+SQRT(X)=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(ABS(X)-4)=X", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(ABS(X)-4)=X", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X^2+1)=SQRT(X)", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "ABS(X^2+1)=SQRT(X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(ABS(3×X+2)-2)=-3", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "ABS(ABS(3×X+2)-2)=-3", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)=X^4+1", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "ABS(X)=X^4+1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X+2)=SQRT(2×X+7)", "SOLVED: X=-3; X=1"},
        {CASIM_MODEL_35, 0, "ABS(X+2)=SQRT(2×X+7)", "SOLVED: X=-3; X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+4)=ABS(X)-2", "SOLVED: X=-3; X=5"},
        {CASIM_MODEL_35, 0, "SQRT(X+4)=ABS(X)-2", "SOLVED: X=-3; X=5"},
        /* CAS 063: a root or ABS kernel is >= 0, so without the bit only P's roots in [0, ∞) count, at any degree from
           3: the twelve below move from PARTIAL to NO SOLUTION (P has no root at or above 0, each checked apart from
           casim); a root above 0, t = 0 found, P(0) = 0, a root found beside a rootless rest and a typed product stay;
           under the bit an odd root's complex t is counted left */
        {CASIM_MODEL_35, 0, "X^2+X×SQRT(X)+2×SQRT(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2+X×SQRT(X)+2×SQRT(X)+1=0", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "X×SQRT(X)+SQRT(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X×SQRT(X)+SQRT(X)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X×SQRT(X)-SQRT(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X×SQRT(X)-SQRT(X)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X×SQRT(X)+3×X+2×SQRT(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X×SQRT(X)+3×X+2×SQRT(X)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X)^3+ABS(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^3+ABS(X)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X)^4+ABS(X)^3+2×ABS(X)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^4+ABS(X)^3+2×ABS(X)+1=0", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X-1)^3+ABS(X-1)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X-1)^3+ABS(X-1)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X+X^(1÷3)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X+X^(1÷3)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X^(3÷4)+X^(1÷4)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(3÷4)+X^(1÷4)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X^(-3÷2)+X^(-1÷2)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(-3÷2)+X^(-1÷2)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(LN(X))^3+SQRT(LN(X))+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(LN(X))^3+SQRT(LN(X))+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+1)^3+SQRT(X^2+1)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+1)^3+SQRT(X^2+1)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X×SQRT(X)-3×SQRT(X)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X×SQRT(X)-3×SQRT(X)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X)^3+ABS(X)=0", "SOLVED: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^3+ABS(X)=0", "SOLVED: X=0"},
        {CASIM_MODEL_35, 0, "X+X^(1÷3)=0", "SOLVED: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X+X^(1÷3)=0", "PARTIAL, DEGREE 2 LEFT: X=0"},
        {CASIM_MODEL_35, 0, "X^2+X×SQRT(X)+SQRT(X)=0", "PARTIAL, DEGREE 3 LEFT: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2+X×SQRT(X)+SQRT(X)=0", "PARTIAL, DEGREE 3 LEFT: X=0"},
        {CASIM_MODEL_35, 0, "X^2-X×SQRT(X)+X-1=0", "PARTIAL, DEGREE 3 LEFT: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2-X×SQRT(X)+X-1=0", "PARTIAL, DEGREE 3 LEFT: X=1"},
        {CASIM_MODEL_35, 0, "(SQRT(X)+2)×(X×SQRT(X)+SQRT(X)+1)=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(SQRT(X)+2)×(X×SQRT(X)+SQRT(X)+1)=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X^(1÷3)=X-1", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷3)=X-1", "PARTIAL, DEGREE 3 LEFT"},
        /* CAS 064: a root of u ≠ X, or ABS(u) (u = X too), beside u's whole powers, where A(X)×P(t) fails: each
           coefficient that holds X written in base u over Q and read in t where every digit is a number (ABS: even
           powers of u only, and without the bit); then 061 and 063's count. Negative whole powers of u, a u of degree
           2, an odd root; refused as at 1.27.0: an odd power of u beside ABS, X beside a root of X^2+1; A(X)×P(t)
           lines as at 1.27.0; under the bit nothing new is counted, and ABS keeps 1.27.0's answer */
        {CASIM_MODEL_35, 0, "SQRT(X-1)^3+SQRT(X-1)^2+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-1)^3+SQRT(X-1)^2+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "(X-1)×SQRT(X-1)+X+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)×SQRT(X-1)+X+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "(2×X+1)^(3÷2)+2×X+3=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(2×X+1)^(3÷2)+2×X+3=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+1)^3+X^2+2=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+1)^3+X^2+2=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X-1)^3+(X-1)^2+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X-1)^3+(X-1)^2+1=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(2×X+1)^3+4×X^2+4×X+2=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(2×X+1)^3+4×X^2+4×X+2=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X)^3+X^2+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^3+X^2+1=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "(X+1)^(2÷3)-X-2=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X+1)^(2÷3)-X-2=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X-1)^(-3)+(X-1)^(-1)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X-1)^(-3)+(X-1)^(-1)+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X-1)^(-3)+(X-1)^(-2)+1=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X-1)^(-3)+(X-1)^(-2)+1=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X-1)^3+4×(X^2-2×X+1)+7=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X-1)^3+4×(X^2-2×X+1)+7=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "(4×X^2+4×X+1)×ABS(2×X+1)-7=0", "SOLVED: X=-7^(1÷3)÷2-1÷2; X=7^(1÷3)÷2-1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(4×X^2+4×X+1)×ABS(2×X+1)-7=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X-1)^3-(X-1)^2-2=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X-1)^3-(X-1)^2-2=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "(X+1)^(1÷3)+X=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X+1)^(1÷3)+X=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X-1)^3+X+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X-1)^3+X+1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X)^3+X+1=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^3+X+1=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(X^2+1)^3+X+2=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+1)^3+X+2=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, 0, "(X-2)×SQRT(X-1)+X-2=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-2)×SQRT(X-1)+X-2=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, 0, "X×ABS(X-1)-X=0", "SOLVED: X=0; X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X×ABS(X-1)-X=0", "SOLVED: X=0; X=2"},
        {CASIM_MODEL_35, 0, "(X^2-2×X+1)+4×(X-1)+2×SQRT(X-1)=0", "PARTIAL, DEGREE 3 LEFT: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2-2×X+1)+4×(X-1)+2×SQRT(X-1)=0", "PARTIAL, DEGREE 3 LEFT: X=1"},
        {CASIM_MODEL_35, 0, "(X^2)×ABS(X)+7=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "SQRT(X+6)=3×X-X^2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X+6)=3×X-X^2", "PARTIAL, DEGREE 4 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(X)^3+X-10=0", "PARTIAL, DEGREE 3 LEFT: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^3+X-10=0", "PARTIAL, DEGREE 3 LEFT: X=2"},
        {CASIM_MODEL_35, 0, "ABS(X-1)^3+(X-1)^(-1)+1=0", "PARTIAL, DEGREE 8 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X-1)^3+(X-1)^(-1)+1=0", "PARTIAL, DEGREE 8 LEFT"},
        /* CAS 064, part 2: under the bit, a root kernel's t = s^n, s = u^(1/q) principal: the roots of s^n = t that
           aren't real are counted left where their angle is a principal root's (1.27.0's known wrong answers) */
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(3÷2)+9=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X)^3+9=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(-3÷2)+9=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(-2)+9×X^(-1÷2)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(-1)+9×X^(1÷2)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(4÷3)+16=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(5÷2)=32", "PARTIAL, DEGREE 2 LEFT: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(5÷2)+32=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(7÷3)+1=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)^(3÷2)+9=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)^(-2)+9×(X-1)^(-1÷2)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^5+X^(5÷2)=0", "PARTIAL, DEGREE 2 LEFT: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(5÷2)-X^5=0", "PARTIAL, DEGREE 2 LEFT: X=0; X=1"},
        /* CAS 064, part 3: s over every exponent's common denominator, and the range's closed end: a real X */
        {CASIM_MODEL_35, CASIM_COMPLEX, "3×X^(2÷3)+4×X^(-1÷3)=0", "SOLVED: X=-4÷3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷3)+2×X^(-2÷3)=0", "SOLVED: X=-2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(4÷3)-X^(-2÷3)=0", "SOLVED: X=-1; X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(3÷4)+16×X^(-1÷4)=0", "SOLVED: X=-16"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3×(X-1)^(2÷3)+4×(X-1)^(-1÷3)=0", "SOLVED: X=-1÷3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(5÷4)+X^(-7÷4)=0", "PARTIAL, DEGREE 2 LEFT: X=-1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(2÷3)+X^(-4÷3)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(1÷2)+X^(-1÷2)=0", "SOLVED: X=-1"},
        {CASIM_MODEL_35, 0, "3×X^(2÷3)+4×X^(-1÷3)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(2÷3)+4=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^(5÷3)=32", "SOLVED: X=8"},
        /* CAS 065: under the bit, a polynomial factor keeps its complex roots beside an EXP or ABS, and a condition is
           read at them */
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(X)+1)×(X^2+1)=0", "SOLVED: X=(π+2×K×π)×0i1; X=-0i1; X=0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+1)×(EXP(X)+1)=0", "SOLVED: X=(π+2×K×π)×0i1; X=-0i1; X=0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×EXP(X)+EXP(X)=0", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×EXP(2×X)+X^2+EXP(2×X)+1=0", "SOLVED: X=(π÷2+K×π)×0i1; X=-0i1; X=0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(X)-1)×(X^3-2)=0", "PARTIAL, DEGREE 2 LEFT: X=2×K×π×0i1; X=2^(1÷3); K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(LN(X)-1)×(ABS(X)-3)×(X^2+1)=0", "SOLVED: X=-3; X=EXP(1); X=3; X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(ABS(X)-3)×(SQRT(X^2+X+5)-2)=0", "SOLVED: X=-3; X=3; X=(-1-SQRT(3)×0i1)÷2; X=(-1+SQRT(3)×0i1)÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+1)÷(X-π)=0", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+4)÷(ABS(X)-1)=0", "SOLVED: X=-2×0i1; X=2×0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+1)÷LN(ABS(X))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+1)÷(EXP(X)-1)=0", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+2)÷(SQRT(ABS(X)-SQRT(2)-2)+X)=0", "SOLVED: X=SQRT(2)×0i1"},
        /* CAS 067: one of each family (work/067-status.md) */
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X+3)÷(LN(X)-2)=0", "SOLVED: X=-3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X^2+1)=0", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X)×ABS(X)-3×SQRT(X)=0", "SOLVED: X=-3; X=0; X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+1)÷(X^2+1)=1", "EVERY X; X^2+1≠0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^2+LN(π×X+1)=X^2+LN(π×X+1)", "EVERY X; X×π+1>0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×ABS(X)+ABS(X)=0", "SOLVED: X=0; X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^3+ABS(X)=0", "SOLVED: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2+X+5)×ABS(X)-2×ABS(X)=0", "PARTIAL, DEGREE 2 LEFT: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×EXP(2×X)+X^2×EXP(X)+X^2+EXP(2×X)+EXP(X)+1=0", "SOLVED: X=(-2×π÷3+2×K×π)×0i1; X=(2×π÷3+2×K×π)×0i1; X=-0i1; X=0i1; K INTEGER"},
        {CASIM_MODEL_35, 0, "(EXP(X)+1)×(X^2+1)=0", "NO SOLUTION"},
        /* CAS 066: an exponential's complex answers, a family for every whole K (work/066-status.md) */
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(X)=2", "SOLVED: X=LN(2)+2×K×π×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(X)=-2", "SOLVED: X=LN(2)+(π+2×K×π)×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(1÷2)^X=8", "SOLVED: X=-3+2×K×π÷LN(2)×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(2×X+1)=3", "SOLVED: X=LN(3)÷2-1÷2+K×π×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(2×X)-2×EXP(X)+5=0", "SOLVED: X=LN(1-2×0i1)+2×K×π×0i1; X=LN(1+2×0i1)+2×K×π×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(X)-2)×(X-1)×(X^2+1)=0", "SOLVED: X=LN(2)+2×K×π×0i1; X=1; X=-0i1; X=0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(X)-1)×X=0", "SOLVED: X=2×K×π×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(X)-1)×(EXP(2×X)-1)=0", "SOLVED: X=K×π×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(2^X-1)×(EXP(X)-1)=0", "SOLVED: X=2×K×π×0i1; X=2×K×π÷LN(2)×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(X)+1)×LN(X)=0", "SOLVED: X=(π+2×K×π)×0i1; X=1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(X)-1)÷(X^2-X-2)=0", "SOLVED: X=2×K×π×0i1; K INTEGER"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(X)-2)×(ABS(X)-1)=0", "SOLVED: X=-1; X=LN(2); X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(X^2)=2", "SOLVED: X=-SQRT(LN(2)); X=SQRT(LN(2))"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(X)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(2×LN(X))=4", "SOLVED: X=-2; X=2"},
        {CASIM_MODEL_35, 0, "EXP(2×LN(X))=4", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(2×LN(X))=0", "NO SOLUTION"},
        /* an EXP of a LN in a root or a power that isn't whole: the inside first (work/066c-status.md, abacus #28350) */
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(2×LN(X-1)))=-X", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(2×LN(X-1)))=X", "SOLVED: X=1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(-2×LN(X)))=X", "SOLVED: X=1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(2×LN(X))^(3÷2)=8", "SOLVED: X=-2; X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(LN(X)×3)^(1÷3)=-2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(2×LN(X)))=3", "SOLVED: X=-3; X=3"},
        {CASIM_MODEL_35, 0, "SQRT(EXP(2×LN(X)))=3", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(ALOG(2×LOG(X)))=3", "SOLVED: X=-3; X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(2×LN(X)))×(X^2+1)=3×(X^2+1)", "SOLVED: X=-3; X=3; X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(LN(X)))=2", "SOLVED: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(LN(X)÷2))=2", "SOLVED: X=16"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(-LN(X)÷2))=2", "SOLVED: X=1÷16"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(X))=2", "SOLVED: X=2×LN(2)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(LN(X)×2)^3=64", "SOLVED: X=-2; X=2; X=-1-SQRT(3)×0i1; X=-1+SQRT(3)×0i1; X=1-SQRT(3)×0i1; X=1+SQRT(3)×0i1"},
        {CASIM_MODEL_35, 0, "LN(EXP(2×LN(X)))=2", "SOLVED: X=EXP(1)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(X))=2", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(2×LN(X))+1)=2", "SOLVED: X=-SQRT(EXP(2)-1); X=SQRT(EXP(2)-1)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(LN(X))=0", "SOLVED: X=EXP(1)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-3)÷LN(LN(X))=0", "SOLVED: X=3"},
        /* CAS 069: a root alone in a divisor, 0 at the radicand's own roots, which are candidates (abacus #29225) */
        {CASIM_MODEL_35, 0, "1÷SQRT(X^2+X-5)=1÷5", "SOLVED: X=-6; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷SQRT(X^2+X-5)=1÷5", "SOLVED: X=-6; X=5"},
        {CASIM_MODEL_35, 0, "3÷SQRT(X^2-X-11)=1", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3÷SQRT(X^2-X-11)=1", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, 0, "X÷SQRT(X^2-X-1)=2", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X÷SQRT(X^2-X-1)=2", "SOLVED: X=2"},
        {CASIM_MODEL_35, 0, "1÷SQRT(X^2-X-11)=SQRT(X+4)÷9", "SOLVED: X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷SQRT(X^2-X-11)=SQRT(X+4)÷9", "PARTIAL, DEGREE 2 LEFT: X=5"},
        {CASIM_MODEL_35, 0, "1÷SQRT(X^2-2×X-7)=-X+5", "PARTIAL, DEGREE 3 LEFT: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷SQRT(X^2-2×X-7)=-X+5", "PARTIAL, DEGREE 3 LEFT: X=4"},
        {CASIM_MODEL_35, 0, "(X^2-X-11)^(-3÷2)=1÷27", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2-X-11)^(-3÷2)=1÷27", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, 0, "1÷SQRT(X^2-X-11)^3=1÷27", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷SQRT(X^2-X-11)^3=1÷27", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, 0, "1÷(1÷SQRT(X^2-X-11)+1)=3÷4", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(1÷SQRT(X^2-X-11)+1)=3÷4", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, 0, "(X^2-X-11)÷SQRT(X^2-X-11)=3", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2-X-11)÷SQRT(X^2-X-11)=3", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, 0, "LN(1÷SQRT(X^2-X-11))=-LN(3)", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(1÷SQRT(X^2-X-11))=-LN(3)", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, 0, "SQRT((X-2)÷SQRT(X^2+X-11))=1", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT((X-2)÷SQRT(X^2+X-11))=1", "SOLVED: X=3"},
        {CASIM_MODEL_35, 0, "SQRT(1÷ABS(X^2-X-1))=1", "SOLVED: X=-1; X=0; X=1; X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(1÷ABS(X^2-X-1))=1", "SOLVED: X=-1; X=0; X=1; X=2"},
        {CASIM_MODEL_35, 0, "SQRT(3÷(X^2-X-11)^(3÷2))=1÷3", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(3÷(X^2-X-11)^(3÷2))=1÷3", "SOLVED: X=-4; X=5"},
        {CASIM_MODEL_35, 0, "((X^2-4×X+1)÷(X+1))^(-1÷2)=(1÷5)^(-1÷2)", "SOLVED: X=1÷5; X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "((X^2-4×X+1)÷(X+1))^(-1÷2)=(1÷5)^(-1÷2)", "SOLVED: X=1÷5; X=4"},
        {CASIM_MODEL_35, 0, "1÷SQRT((X^2-4×X+1)÷(X+2))=1÷SQRT(6)", "SOLVED: X=-1; X=11"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷SQRT((X^2-4×X+1)÷(X+2))=1÷SQRT(6)", "SOLVED: X=-1; X=11"},
        {CASIM_MODEL_35, 0, "((X^2-2×X-5+1)×(3÷(X+1)×(3+X)))^(-1÷2)=(84÷5)^(-1÷2)", "SOLVED: X=(-25-SQRT(185))÷10; X=(-25+SQRT(185))÷10; X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "((X^2-2×X-5+1)×(3÷(X+1)×(3+X)))^(-1÷2)=(84÷5)^(-1÷2)", "SOLVED: X=(-25-SQRT(185))÷10; X=(-25+SQRT(185))÷10; X=4"},
        {CASIM_MODEL_35, 0, "2÷SQRT(5÷(2×X^2-X-5))=2÷SQRT(5)", "SOLVED: X=-3÷2; X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2÷SQRT(5÷(2×X^2-X-5))=2÷SQRT(5)", "SOLVED: X=-3÷2; X=2"},
        {CASIM_MODEL_35, 0, "1÷SQRT(X^2-X-11)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷SQRT(X^2-X-11)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "1÷(X^(3÷2)+8)=1÷16", "SOLVED: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(X^(3÷2)+8)=1÷16", "SOLVED: X=4"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X)^3+8)=1÷16", "SOLVED: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X)^3+8)=1÷16", "SOLVED: X=4"},
        {CASIM_MODEL_35, 0, "(X÷SQRT(((2×X^2-X-5)÷(X+1))))=((6)÷SQRT(((2×(6)^2-(6)-5)÷((6)+1))))", "SOLVED: X=(77+SQRT(57169))÷122; X=6"},
        /* CAS 069 (work/069-status.md): a root where the conjugate of a typed divisor is 0, and a radicand 0 there but not seen to be */
        {CASIM_MODEL_35, 0, "(X^2-X-3)÷(1÷(SQRT(X+3)+X)-1÷(2×X))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2-X-3)÷(1÷(SQRT(X+3)+X)-1÷(2×X))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "(X^2-X-3)÷(1÷(SQRT(X+3)+X)-1÷X)=0", "SOLVED: X=(1+SQRT(13))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2-X-3)÷(1÷(SQRT(X+3)+X)-1÷X)=0", "SOLVED: X=(1+SQRT(13))÷2"},
        {CASIM_MODEL_35, 0, "LN(X÷(ABS(X)+1))+LN(X+1)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X÷(ABS(X)+1))+LN(X+1)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "LN(X÷(ABS(X)+1))-LN(X÷2)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X÷(ABS(X)+1))-LN(X÷2)=0", "SOLVED: X=-1; X=1"},
        {CASIM_MODEL_35, 0, "(X^3-2)÷(ABS(X)+1)+(X^3-2)÷(ABS(X)+2)=0", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^3-2)÷(ABS(X)+1)+(X^3-2)÷(ABS(X)+2)=0", "PARTIAL, DEGREE 2 LEFT: X=2^(1÷3)"},
        {CASIM_MODEL_35, 0, "(1÷(SQRT(X)+1)-1÷2)÷(SQRT(X-2)+1)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(1÷(SQRT(X)+1)-1÷2)÷(SQRT(X-2)+1)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "1÷(X÷(SQRT(X^2-3)+X)+2)=1÷(5÷(SQRT(22)+5)+2)", "SOLVED: X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(X÷(SQRT(X^2-3)+X)+2)=1÷(5÷(SQRT(22)+5)+2)", "SOLVED: X=5"},
        {CASIM_MODEL_35, 0, "3÷(1÷(SQRT(4-1÷X)+2)+3)=3÷(1÷(SQRT(3)+2)+3)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3÷(1÷(SQRT(4-1÷X)+2)+3)=3÷(1÷(SQRT(3)+2)+3)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "ABS(X^2÷(SQRT(2×X+1)-X)-1)=17", "PARTIAL, DEGREE 7 LEFT: X=4"},
        {CASIM_MODEL_35, 0, "1÷((SQRT(4-X)+X)×(X+1))+3÷((SQRT(4-X)+X)×(X+1))=1÷((SQRT(4-(-1÷2))+(-1÷2))×((-1÷2)+1))+3÷((SQRT(4-(-1÷2))+(-1÷2))×((-1÷2)+1))", "PARTIAL, DEGREE 6 LEFT: X=-1÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷((SQRT(4-X)+X)×(X+1))+3÷((SQRT(4-X)+X)×(X+1))=1÷((SQRT(4-(-1÷2))+(-1÷2))×((-1÷2)+1))+3÷((SQRT(4-(-1÷2))+(-1÷2))×((-1÷2)+1))", "PARTIAL, DEGREE 6 LEFT: X=-1÷2"},
        {CASIM_MODEL_35, 0, "ABS((X+2)÷(SQRT(X^2+X+2)+X)-1)=ABS(((-3)+2)÷(SQRT((-3)^2+(-3)+2)+(-3))-1)", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "(ABS(EXP((2×X))-2)^2-ABS(EXP((2×X))-2)-1)÷(LN(X)-2)=0", "SOLVED: X=LN(SQRT(5)÷2+5÷2)÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(ABS(EXP((2×X))-2)^2-ABS(EXP((2×X))-2)-1)÷(LN(X)-2)=0", "SOLVED: X=LN(-SQRT(5)÷2+3÷2)÷2; X=LN(SQRT(5)÷2+5÷2)÷2"},
        {CASIM_MODEL_35, 0, "(X-LN(2÷3)÷2)÷(LN(X)-2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-LN(2÷3)÷2)÷(LN(X)-2)=0", "SOLVED: X=LN(2÷3)÷2"},
        {CASIM_MODEL_35, 0, "3÷((X+6)÷(SQRT(2×X+1)+X)+2)=7÷8", "SOLVED: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "3÷((X+6)÷(SQRT(2×X+1)+X)+2)=7÷8", "SOLVED: X=4"},
        {CASIM_MODEL_35, 0, "1÷(X÷(SQRT(5-X)-X)+4)=1÷5", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(X÷(SQRT(5-X)-X)+4)=1÷5", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "(X-2)×(X-7)÷(SQRT(2÷(SQRT(2×X+1)-X))-(SQRT(2÷(SQRT(2×(2)+1)-(2)))))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-2)×(X-7)÷(SQRT(2÷(SQRT(2×X+1)-X))-(SQRT(2÷(SQRT(2×(2)+1)-(2)))))=0", "SOLVED: X=7"},
        {CASIM_MODEL_35, 0, "(X+2)÷(LN(X×2^LN(3))-X)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X+2)÷(LN(X×2^LN(3))-X)=0", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "(X+2)÷(SQRT(X×2^LN(3))-1)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X+2)÷(SQRT(X×2^LN(3))-1)=0", "SOLVED: X=-2"},
        {CASIM_MODEL_35, 0, "(X+3)×(X-1)÷(SQRT(4×2^(LN(X^2)÷2))-1)=0", "SOLVED: X=-3; X=1"},            /* CAS 075 */
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X+3)×(X-1)÷(SQRT(4×2^(LN(X^2)÷2))-1)=0", "SOLVED: X=-3; X=1"},
        {CASIM_MODEL_35, 0, "X^2÷(ABS(X^2-1)+1)=10-X^2", "SOLVED: X=-3; X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2÷(ABS(X^2-1)+1)=10-X^2", "SOLVED: X=-3; X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^3-2)÷((ABS(X)+1)×(X+2))+(X^3-2)÷((ABS(X)+1)×(X+3))=0", "PARTIAL, DEGREE 3 LEFT: X=-5÷2"},
        {CASIM_MODEL_35, 0, "X^2÷(ABS(X^2-1)+1)=0", "SOLVED: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2÷(ABS(X^2-1)+1)=0", "SOLVED: X=0"},
        {CASIM_MODEL_35, 0, "X÷(ABS(X-1)+1)=X", "SOLVED: X=0; X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X÷(ABS(X-1)+1)=X", "SOLVED: X=0; X=1"},
        {CASIM_MODEL_35, 0, "(X-2)÷(ABS(X-1)+1)=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-2)÷(ABS(X-1)+1)=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, 0, "(X-1)×SQRT(X-2)÷(SQRT(X)+1)=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)×SQRT(X-2)÷(SQRT(X)+1)=0", "SOLVED: X=1; X=2"},
        {CASIM_MODEL_35, 0, "(X-1)×SQRT(X-2)÷(SQRT(X)-1)=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)×SQRT(X-2)÷(SQRT(X)-1)=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, 0, "(X-1)×SQRT(X-2)+1÷(SQRT(X)+1)=1÷2", "PARTIAL, DEGREE 6 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)×SQRT(X-2)+1÷(SQRT(X)+1)=1÷2", "PARTIAL, DEGREE 6 LEFT: X=1"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X)+1)+0×SQRT(X-2)=1÷2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X)+1)+0×SQRT(X-2)=1÷2", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "(X-1)÷(1÷(SQRT(X)+1)-1÷2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷(1÷(SQRT(X)+1)-1÷2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "(X-1)÷(1÷(SQRT(X)+1)-1÷3)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷(1÷(SQRT(X)+1)-1÷3)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "ABS(X^3-2)+(X^3-2)^2=0", "SOLVED: X=2^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X^3-2)+(X^3-2)^2=0", "PARTIAL, DEGREE 11 LEFT: X=2^(1÷3)"},
        {CASIM_MODEL_35, 0, "(X^3-2)×(1÷(ABS(X)+1)+1÷(ABS(X)+2))=0", "SOLVED: X=2^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^3-2)×(1÷(ABS(X)+1)+1÷(ABS(X)+2))=0", "PARTIAL, DEGREE 2 LEFT: X=2^(1÷3)"},
        {CASIM_MODEL_35, 0, "X÷(ABS(X)+1)=1÷2", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X÷(ABS(X)+1)=1÷2", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X)+1)=1÷2", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X)+1)=1÷2", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "2÷(-3-SQRT(X))=-1÷3", "SOLVED: X=9"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2÷(-3-SQRT(X))=-1÷3", "SOLVED: X=9"},
        {CASIM_MODEL_35, 0, "2÷(3-SQRT(X))=1÷3", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "2÷(3-SQRT(X))=1÷3", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "1÷(ABS(X)+1)=(3-X)÷4", "SOLVED: X=2-SQRT(5); X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(ABS(X)+1)=(3-X)÷4", "SOLVED: X=2-SQRT(5); X=1"},
        {CASIM_MODEL_35, 0, "1÷(ABS(X-2)+3)=1÷6", "SOLVED: X=-1; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(ABS(X-2)+3)=1÷6", "SOLVED: X=-1; X=5"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X)+2)-1÷(SQRT(X)+3)=1÷20", "SOLVED: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X)+2)-1÷(SQRT(X)+3)=1÷20", "SOLVED: X=4"},
        {CASIM_MODEL_35, 0, "X÷(SQRT(X)+X)=1÷2", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X÷(SQRT(X)+X)=1÷2", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "X^2÷(SQRT(X)+1)=1÷2", "PARTIAL, DEGREE 3 LEFT: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2÷(SQRT(X)+1)=1÷2", "PARTIAL, DEGREE 3 LEFT: X=1"},
        {CASIM_MODEL_35, 0, "(X÷(SQRT(X)+1)-1÷2)×(X-5)=0", "SOLVED: X=1; X=5"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X÷(SQRT(X)+1)-1÷2)×(X-5)=0", "SOLVED: X=1; X=5"},
        {CASIM_MODEL_35, 0, "SQRT(X÷(ABS(X)+1))=SQRT(1÷2)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X÷(ABS(X)+1))=SQRT(1÷2)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "LN(X÷(ABS(X)+1))=-LN(2)", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(X÷(ABS(X)+1))=-LN(2)", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "EXP(1÷(ABS(X)+1))=EXP(1÷2)", "SOLVED: X=-1; X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(1÷(ABS(X)+1))=EXP(1÷2)", "SOLVED: X=-1; X=1"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X+3)-X)=5", "SOLVED: X=(3+SQRT(305))÷10"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X+3)-X)=5", "SOLVED: X=(3+SQRT(305))÷10"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X+3)+X)=1÷(2×X)", "SOLVED: X=(1+SQRT(13))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X+3)+X)=1÷(2×X)", "SOLVED: X=(1+SQRT(13))÷2"},
        {CASIM_MODEL_35, 0, "1÷(1÷(SQRT(5-X)+X)+2)=1", "SOLVED: X=-4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(1÷(SQRT(5-X)+X)+2)=1", "SOLVED: X=-4"},
        {CASIM_MODEL_35, 0, "(X-1)÷(X÷(ABS(X)+1)-1÷4)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷(X÷(ABS(X)+1)-1÷4)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "(X-1)÷(X÷(ABS(X)+1)-1÷2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷(X÷(ABS(X)+1)-1÷2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "X÷(1÷(ABS(X+1)+1)-1÷2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X÷(1÷(ABS(X+1)+1)-1÷2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "(X-3)÷(SQRT(X+1)-2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-3)÷(SQRT(X+1)-2)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "(X-5)×(X-7)÷(X^2÷((SQRT(X^2)-4)×(ABS(X)+5))+1÷((4-SQRT(X^2))×(X+1))-(7÷3))=0", "SOLVED: X=7"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-5)×(X-7)÷(X^2÷((SQRT(X^2)-4)×(ABS(X)+5))+1÷((4-SQRT(X^2))×(X+1))-(7÷3))=0", "SOLVED: X=7"},
        {CASIM_MODEL_35, 0, "(1÷X-4)÷(ABS(1÷X-3)+1)=4÷5", "SOLVED: X=1÷12"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(1÷X-4)÷(ABS(1÷X-3)+1)=4÷5", "SOLVED: X=1÷12"},
        {CASIM_MODEL_35, 0, "1÷((ABS(X)+1)×(X+2))+1÷((ABS(X)+1)×(X+3))=0", "SOLVED: X=-5÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷((ABS(X)+1)×(X+2))+1÷((ABS(X)+1)×(X+3))=0", "SOLVED: X=-5÷2"},
        {CASIM_MODEL_35, 0, "(X^2+1)÷((ABS(X)+1)×(X+2))+(X^2+1)÷((ABS(X)+1)×(X+3))=0", "SOLVED: X=-5÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+1)÷((ABS(X)+1)×(X+2))+(X^2+1)÷((ABS(X)+1)×(X+3))=0", "SOLVED: X=-5÷2; X=-0i1; X=0i1"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X-1)+X)=1÷(2×X)", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X-1)+X)=1÷(2×X)", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X-1)+X)=1", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X-1)+X)=1", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X)+SQRT(4×X+9))=1÷(2×SQRT(X))", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X)+SQRT(4×X+9))=1÷(2×SQRT(X))", "SOLVED: X=-3"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X)+SQRT(4×X+9))=1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X)+SQRT(4×X+9))=1", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, 0, "SQRT(4-2^X)÷(3-SQRT(4-2^X))=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(4-2^X)÷(3-SQRT(4-2^X))=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, 0, "SQRT(3-EXP(X))÷(3-SQRT(3-EXP(X)))=0", "SOLVED: X=LN(3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(3-EXP(X))÷(3-SQRT(3-EXP(X)))=0", "SOLVED: X=LN(3)"},
        {CASIM_MODEL_35, 0, "(X-1)÷(1+SQRT(2^X-3))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷(1+SQRT(2^X-3))=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "(X-1)÷(1+LN(2^X-3))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷(1+LN(2^X-3))=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "(X-1)÷(1+2^SQRT(2^X-3))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷(1+2^SQRT(2^X-3))=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "(X-1)÷(2^X×SQRT(2^X-3)+1)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷(2^X×SQRT(2^X-3)+1)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "4÷(2÷(ABS(X-1)+1)+2)=1", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "4÷(2÷(ABS(X-1)+1)+2)=1", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "1÷(5÷(ABS(X)+2)+1)=2÷3", "SOLVED: X=-8; X=8"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(5÷(ABS(X)+2)+1)=2÷3", "SOLVED: X=-8; X=8"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "5÷(4÷(ABS(X+6)+1)+1)=3", "SOLVED: X=-11; X=-1"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X^2+3)-1)=1÷(SQRT(3)-1)", "SOLVED: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X^2+3)-1)=1÷(SQRT(3)-1)", "SOLVED: X=0"},
        {CASIM_MODEL_35, 0, "1÷(X÷(SQRT(X-1)+1)+1)=1÷2", "SOLVED: X=1; X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(X÷(SQRT(X-1)+1)+1)=1÷2", "SOLVED: X=1; X=2"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X)+1)^2=1÷4", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X)+1)^2=1÷4", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "1÷(ABS(X)+1)^3=1÷8", "SOLVED: X=-1; X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(ABS(X)+1)^3=1÷8", "SOLVED: X=-1; X=1"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X+7)+X)=1÷(2×X)", "SOLVED: X=(1+SQRT(29))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X+7)+X)=1÷(2×X)", "SOLVED: X=(1+SQRT(29))÷2"},
        {CASIM_MODEL_35, 0, "(X^2-X-3)÷(X-SQRT(X+3))=0", "SOLVED: X=(1-SQRT(13))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2-X-3)÷(X-SQRT(X+3))=0", "SOLVED: X=(1-SQRT(13))÷2"},
        {CASIM_MODEL_35, 0, "(X^2-X-3)÷(X+SQRT(X+3))=0", "SOLVED: X=(1+SQRT(13))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2-X-3)÷(X+SQRT(X+3))=0", "SOLVED: X=(1+SQRT(13))÷2"},
        {CASIM_MODEL_35, 0, "(X^2-X-3)×(X-1)÷(1÷(X-SQRT(X+3))+1)=0", "SOLVED: X=(1-SQRT(13))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2-X-3)×(X-1)÷(1÷(X-SQRT(X+3))+1)=0", "SOLVED: X=(1-SQRT(13))÷2"},
        {CASIM_MODEL_35, 0, "1÷(SQRT(X-1)+X)=1÷(SQRT(2)+3)", "SOLVED: X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "1÷(SQRT(X-1)+X)=1÷(SQRT(2)+3)", "PARTIAL, DEGREE 4 LEFT: X=3"},
        {CASIM_MODEL_35, 0, "SQRT(X^2-X-3)÷(X-SQRT(X+3))=0", "SOLVED: X=(1-SQRT(13))÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(X^2-X-3)÷(X-SQRT(X+3))=0", "SOLVED: X=(1-SQRT(13))÷2"},
        {CASIM_MODEL_35, 0, "(X-1)÷((SQRT(X)+1)×(SQRT(X+3)-2))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷((SQRT(X)+1)×(SQRT(X+3)-2))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, 0, "(X-1)÷((SQRT(X)+1)×(SQRT(X+3)+2))=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷((SQRT(X)+1)×(SQRT(X+3)+2))=0", "SOLVED: X=1"},
        /* the same with a plain exponent: a complex X only where u's imaginary part is shown between -π and π (work/066d-status.md, #28665) */
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(X))^2=-25", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(X))^2=-9", "SOLVED: X=-3×0i1; X=3×0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(X^2))+X=-30", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(X^2))=-30", "SOLVED: X=-SQRT(30)×0i1; X=SQRT(30)×0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^4+41×X^2+40+LN(EXP(X))-X=0", "PARTIAL, DEGREE 2 LEFT: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(ALOG(X))×(X^2+1)=0", "SOLVED: X=0; X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(ALOG(X))×(X^2+2)=0", "PARTIAL, DEGREE 2 LEFT: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(π×X))×(X^2+1)=0", "PARTIAL, DEGREE 2 LEFT: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×EXP(X÷2)+40×SQRT(EXP(X))=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×EXP(X÷2)+5×SQRT(EXP(X))=0", "SOLVED: X=-SQRT(5)×0i1; X=SQRT(5)×0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×2^(X÷2)+20×SQRT(2^X)=0", "SOLVED: X=-2×SQRT(5)×0i1; X=2×SQRT(5)×0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×2^(X÷2)+21×SQRT(2^X)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×EXP(X)^(1÷3)+40×EXP(X÷3)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2×EXP(-X÷2)+40×EXP(X)^(-1÷2)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+40)÷EXP(X)=0", "SOLVED: X=-2×SQRT(10)×0i1; X=2×SQRT(10)×0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2+1+LN(COSH(X))=LN(COSH(X))", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2+1+SQRT(COSH(X))=SQRT(COSH(X))", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X-2+LN(COSH(SQRT(X)))=LN(COSH(SQRT(X)))", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X-2+LN(2^SQRT(X))=LN(2^SQRT(X))", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X+1)÷LN(1÷2^(2×LN(-X)))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-1)÷LOG(2^SQRT(X-1))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+4)÷LN(EXP(X^2+4))=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+400)÷LN(3^X)=0", "PARTIAL, DEGREE 2 LEFT"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+40)÷LN(EXP(X)+1)=0", "SOLVED: X=-2×SQRT(10)×0i1; X=2×SQRT(10)×0i1"},      /* EXP(X)+1≠1: no LN of an EXP */
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+1)÷LN(EXP(3×LN(X^2)÷2)+1)=0", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X-2+LN(EXP(SIN(X)))=SIN(X)", "SOLVED: X=2"},                  /* a real X needs no reading of u */
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X-2)×SQRT(EXP(SIN(X)))=0", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(X))×LN(X)=X×LN(X)", "EVERY X; X>0"},                 /* and no EXP(X)≠0 row */
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(X))×SQRT(X)=LN(EXP(X))×SQRT(X)", "EVERY X; X≥0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X^2+3×X+1)÷(X^(1÷3)-2)=0", "PARTIAL, DEGREE 2 LEFT"},        /* CAS 067: a real X, not decided, is counted left */
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(3×LN(X^2-1)÷2)^(-1÷2)+1)×(X^2+1)=0", "SOLVED: X=-0i1; X=0i1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(EXP(X))×(X^4-10×X^2+1)=0",
         "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(X))×(X^4-10×X^2+1)=0",
         "SOLVED: X=-SQRT(2)-SQRT(3); X=SQRT(2)-SQRT(3); X=0; X=-SQRT(2)+SQRT(3); X=SQRT(2)+SQRT(3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LOG(ALOG(X))=2", "SOLVED: X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(X+SQRT(X))×EXP(-SQRT(X))=2", "SOLVED: X=LN(2)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(SQRT(X)+X)^2×EXP(-2×SQRT(X))=4", "SOLVED: X=LN(4)÷2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "LN(EXP(SQRT(X)))=A", "SOLVED: X=A^2; A≥0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ALOG(2×LOG(X))=4", "SOLVED: X=-2; X=2"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(LN(X)÷2)=-2", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(EXP(LN(X)÷2)-3)×(EXP(X)-2)=0", "SOLVED: X=LN(2); X=9"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(SQRT(X))×(X-4)=0", "SOLVED: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(ABS(X))=2", "SOLVED: X=-LN(2); X=LN(2)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "EXP(LN(X)÷2)^2-2×EXP(LN(X)÷2)+5=0", "SOLVED: X=-3-4×0i1; X=-3+4×0i1"},
        {CASIM_MODEL_35, 0, "EXP(X)=2", "SOLVED: X=LN(2)"},
        /* the ABS rule (work/066b-status.md): what it keeps, and the refused lines with the bit off */
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(SQRT(X)-1)=0", "SOLVED: X=1"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(SQRT(X)-1)×(X-3)=0", "SOLVED: X=1; X=3"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(SQRT(X))=-1", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(SQRT(X))^2+ABS(SQRT(X))=0", "SOLVED: X=0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(EXP(X)-3)=2", "SOLVED: X=0; X=LN(5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)×SQRT(X)=8", "SOLVED: X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "SQRT(ABS(X)-3)=1", "SOLVED: X=-4; X=4"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "(X+9)÷(ABS(SQRT(X))-3)=0", "NO SOLUTION"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "ABS(X)^3+ABS(X)-1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "ABS(SQRT(X))=2", "SOLVED: X=4"},
        {CASIM_MODEL_35, 0, "ABS(SQRT(X))+X=2", "SOLVED: X=1"},
        {CASIM_MODEL_35, 0, "ABS(SQRT(X)-1)×(X-3)=2×(X-3)", "SOLVED: X=3; X=9"},
        {CASIM_MODEL_35, 0, "ABS(SQRT(X))^3+ABS(SQRT(X))-1=0", "PARTIAL, DEGREE 3 LEFT"},
        {CASIM_MODEL_35, 0, "X^2×ABS(X)+ABS(X)=0", "SOLVED: X=0"},
        /* CAS 070 (work/070-status.md): a radicand with no letter, its sign read */
        {CASIM_MODEL_35, 0, "X^2=-π", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2=-π", "SOLVED: X=SQRT(-π); X=-SQRT(-π)"},
        {CASIM_MODEL_35, 0, "X^2+X+π=0", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2+X+π=0", "SOLVED: X=-SQRT(-4×π+1)÷2-1÷2; X=SQRT(-4×π+1)÷2-1÷2"},
        {CASIM_MODEL_35, 0, "π×X^2+X+1=0", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "π×X^2+X+1=0", "SOLVED: X=-(SQRT(-4×π+1)+1)÷2÷π; X=(SQRT(-4×π+1)-1)÷2÷π"},
        {CASIM_MODEL_35, 0, "X^2=3-π", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2=3-π", "SOLVED: X=SQRT(-π+3); X=-SQRT(-π+3)"},
        {CASIM_MODEL_35, 0, "X^2=π-4", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2=π-4", "SOLVED: X=SQRT(π-4); X=-SQRT(π-4)"},
        {CASIM_MODEL_35, 0, "-π×X^2=1", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "-π×X^2=1", "SOLVED: X=SQRT(-π)÷π; X=-SQRT(-π)÷π"},
        {CASIM_MODEL_35, 0, "X^4=-π", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^4=-π", "SOLVED: X=(-π)^(1÷4); X=-(-π)^(1÷4)"},
        {CASIM_MODEL_35, 0, "X^3=-π", "SOLVED: X=-π^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^3=-π", "SOLVED: X=-π^(1÷3)"},
        {CASIM_MODEL_35, 0, "X^5+π=0", "SOLVED: X=-π^(1÷5)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^5+π=0", "SOLVED: X=-π^(1÷5)"},
        {CASIM_MODEL_35, 0, "X^3=2-π", "SOLVED: X=-(π-2)^(1÷3)"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^3=2-π", "SOLVED: X=-(π-2)^(1÷3)"},
        {CASIM_MODEL_35, 0, "X^2=-π^2", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "X^2+2×Y×X+Y^2+π=0", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2+2×Y×X+Y^2+π=0", "SOLVED: X=-Y+SQRT(-π); X=-Y-SQRT(-π)"},
        {CASIM_MODEL_35, 0, "Y×X^4+π×Y=0", "NO REAL ROOTS; Y≠0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "Y×X^4+π×Y=0", "SOLVED: X=(-π)^(1÷4); X=-(-π)^(1÷4); Y≠0"},
        {CASIM_MODEL_35, 0, "Y×X^3+π×Y=0", "SOLVED: X=-π^(1÷3); Y≠0"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "Y×X^3+π×Y=0", "SOLVED: X=-π^(1÷3); Y≠0"},
        {CASIM_MODEL_35, 0, "X^2=-SQRT(π)", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "(X+1)^2=-π", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "X^2=(1-π)×LN(2)", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "X^2=-EXP(π)", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "X^2=(1-π)×(1-LN(3))", "SOLVED: X=SQRT(-π-LN(3)+π×LN(3)+1); X=-SQRT(-π-LN(3)+π×LN(3)+1)"},
        {CASIM_MODEL_35, 0, "X^2=-π×Y", "SOLVED: X=SQRT(-Y×π); X=-SQRT(-Y×π); Y≤0"},
        {CASIM_MODEL_35, 0, "Y×X^2=-π", "SOLVED: X=SQRT(-Y×π)÷Y; X=-SQRT(-Y×π)÷Y; Y<0"},
        {CASIM_MODEL_35, 0, "X^2=π", "SOLVED: X=SQRT(π); X=-SQRT(π)"},
        {CASIM_MODEL_35, 0, "X^4=π", "SOLVED: X=π^(1÷4); X=-π^(1÷4)"},
        {CASIM_MODEL_35, 0, "X^3=π-2", "SOLVED: X=(π-2)^(1÷3)"},
        {CASIM_MODEL_35, 0, "X^3=-π^3", "SOLVED: X=-π"},
        {CASIM_MODEL_35, 0, "X^3=-Y", "SOLVED: X=(-Y)^(1÷3); Y≤0"},
        {CASIM_MODEL_35, 0, "X^2-5×X+π=0", "SOLVED: X=-SQRT(-4×π+25)÷2+5÷2; X=SQRT(-4×π+25)÷2+5÷2"},
        {CASIM_MODEL_35, 0, "EXP(X^2+Y)=EXP(Y-π)", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "LN(X^2+Y+4)=LN(Y+π)", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2-2×π×X+π^2+1=0", "NO REAL ROOTS"},
        {CASIM_MODEL_35, CASIM_COMPLEX, "X^2+2×Y×X+Y^2+1=0", "NO REAL ROOTS"},
        {CASIM_MODEL_35, 0, "X^3=Y+1", "SOLVED: X=(Y+1)^(1÷3); Y≥-1"},
        {CASIM_MODEL_33, CASIM_COMPLEX, "X^2=-π", "NO REAL ROOTS"},          /* model 33 ignores the bit */
    };
    for (size_t i = 0; i < sizeof ex / sizeof ex[0]; i++) {
        char out[OUT];
        casim_status st = solve_bits(ex[i].eqn, 'X' - 'A', ex[i].model, ex[i].bits, out);
        CHECK(st == CASIM_OK && strcmp(out, ex[i].want) == 0, "solve %s (model %d, bits %d): %d \"%s\", want \"%s\"",
              ex[i].eqn, ex[i].model, ex[i].bits, (int)st, out, ex[i].want);
    }
    static const struct { const char *eqn; int bits; casim_status want; } ref69[] = {          /* CAS 069: refused, not answered */
        /* CAS 075: with the bit ASIN has a complex value past 1, so X=2 and X=-2 solve these; they were NO SOLUTION */
        {"X-2+ASIN(EXP(X))=ASIN(EXP(X))", CASIM_COMPLEX, CASIM_UNDECIDED},
        {"X+2+ASIN(EXP(SQRT(X)))=ASIN(EXP(SQRT(X)))", CASIM_COMPLEX, CASIM_UNDECIDED},
        /* CAS 070: a radicand that is 0 and isn't shown to be, and the bit on beside a D below 0 */
        {"X^2=-π^2", CASIM_COMPLEX, CASIM_NOT_NUMERIC},
        {"X^2+π×(LOG(2)×LN(10)-LN(2))=0", 0, CASIM_NOT_NUMERIC},
        {"X^4=π×(LOG(2)×LN(10)-LN(2))", 0, CASIM_NOT_NUMERIC},
        {"X^3=π×(LOG(2)×LN(10)-LN(2))", 0, CASIM_NOT_NUMERIC},
        {"ABS(X^2÷(SQRT(2×X+1)-X)-1)=17", CASIM_COMPLEX, CASIM_NOT_POLYNOMIAL},
        {"SQRT(((1+(LOG(2)×LN(10)-LN(2)))×X)^2-1)=0", 0, CASIM_UNDECIDED},
        {"SQRT(((1+(LOG(2)×LN(10)-LN(2)))×X)^2-1)=0", CASIM_COMPLEX, CASIM_TOO_LONG},
        {"ABS((X+2)÷(SQRT(X^2+X+2)+X)-1)=ABS(((-3)+2)÷(SQRT((-3)^2+(-3)+2)+(-3))-1)", CASIM_COMPLEX, CASIM_NOT_POLYNOMIAL},
        {"(X^3-2)÷((ABS(X)+1)×(X+2))+(X^3-2)÷((ABS(X)+1)×(X+3))=0", 0, CASIM_NOT_POLYNOMIAL},
        {"(EXP(X-(LOG(2)×LN(10)-LN(2)))-1)÷(SQRT(X)-3)=0", 0, CASIM_UNDECIDED},
        {"(EXP(X-(LOG(2)×LN(10)-LN(2)))-1)÷(SQRT(X)-3)=0", CASIM_COMPLEX, CASIM_NOT_POLYNOMIAL},
        {"(X^2-X-2)÷(SQRT((X+(LOG(2)×LN(10)-LN(2))×X^2)+1)-2)=0", 0, CASIM_UNDECIDED},
        {"(X^2-X-2)÷(SQRT((X+(LOG(2)×LN(10)-LN(2))×X^2)+1)-2)=0", CASIM_COMPLEX, CASIM_UNDECIDED},
        {"SQRT(3-2^X)÷(3+SQRT(3-2^X))=0", 0, CASIM_UNDECIDED},
        {"SQRT(3-2^X)÷(3+SQRT(3-2^X))=0", CASIM_COMPLEX, CASIM_UNDECIDED},
        {"(X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0", 0, CASIM_UNDECIDED},
        {"(X-1)×SQRT(3-2^X)÷(3-SQRT(3-2^X))=0", CASIM_COMPLEX, CASIM_UNDECIDED},
        {"(2^X-3)÷((2^X-4)^3+1)=0", 0, CASIM_UNDECIDED},
        {"(2^X-3)÷((2^X-4)^3+1)=0", CASIM_COMPLEX, CASIM_NOT_POLYNOMIAL},
        {"5÷(4÷(ABS(X+6)+1)+1)=3", 0, CASIM_NOT_POLYNOMIAL},
    };
    for (size_t i = 0; i < sizeof ref69 / sizeof ref69[0]; i++) {
        char out[OUT];
        casim_status st = solve_bits(ref69[i].eqn, 'X' - 'A', CASIM_MODEL_35, ref69[i].bits, out);
        CHECK(st == ref69[i].want, "solve %s (bits %d): %d \"%s\", want status %d", ref69[i].eqn, ref69[i].bits, (int)st, out, (int)ref69[i].want);
    }
    for (int bits = 0; bits <= CASIM_COMPLEX; bits += CASIM_COMPLEX) {        /* h062's two rows that print a status */
        char out[OUT];
        casim_status st = solve_bits("LN(X^2)=LN(-4)", 'X' - 'A', CASIM_MODEL_35, bits, out);
        CHECK(st == (bits ? CASIM_NOT_POLYNOMIAL : CASIM_UNDEFINED), "solve LN(X^2)=LN(-4) (bits %d): %d", bits, (int)st);    /* CAS 075 */
        st = solve_bits("ABS(X)^2+LN((LOG(2)×LN(10)-LN(2))×X+1)=X^2+LN((LOG(2)×LN(10)-LN(2))×X+1)",
                        'X' - 'A', CASIM_MODEL_35, bits, out);                  /* a×X+1>0, a = 0 unseen: X isn't real */
        CHECK(st == (bits ? CASIM_NOT_POLYNOMIAL : CASIM_OK), "solve EVERY X on a row with an unseen 0 (bits %d): %d", bits, (int)st);
        if (bits) {                                                             /* X = 0+2Kπi, K's part of X^2 a hidden 0 × K */
            st = solve_bits("(EXP(X+(LOG(2)×LN(10)-LN(2)))-1)÷(X^2+4×π^2)=0", 'X' - 'A', CASIM_MODEL_35, bits, out);
            CHECK(st == CASIM_NOT_POLYNOMIAL, "solve a family over a divisor that is 0 at K = 1: %d \"%s\"", (int)st, out);
        }
        st = solve_bits("EXP(LN(X)÷2)+X=6", 'X' - 'A', CASIM_MODEL_35, bits, out);     /* read as SQRT(X) with the bit only */
        CHECK(bits ? st == CASIM_OK && strcmp(out, "SOLVED: X=4") == 0 : st == CASIM_NOT_POLYNOMIAL,
              "solve EXP(LN(X)÷2)+X=6 (bits %d): %d \"%s\"", bits, (int)st, out);
        if (bits) {                                 /* a root or LN in an ABS that isn't 0: the same */
            static const char *const abs_[] = {
                "ABS(SQRT(X))=2", "ABS(LN(X))=4", "ABS(LOG(X))=1", "ABS(X^(1÷3))=2", "ABS(SQRT(X))+X=2",
                "ABS(SQRT(X))=ABS(X-2)", "ABS(SQRT(X)-1)×(X-3)=2×(X-3)",
                "ABS(2^SQRT(X)-3)^3+ABS(2^SQRT(X)-3)-1=0", "ABS(SQRT(X))^3+ABS(SQRT(X))-1=0",
                "SQRT(ABS(SQRT(X)))=1", "ABS(SQRT(X^2+1))=2", "ABS(LN(ABS(X)))=2",
                "ABS((SQRT(X)+1)^2)=4", "ABS((LN(X)-1)^2-3)=1"};
            for (size_t i = 0; i < sizeof abs_ / sizeof abs_[0]; i++) {
                st = solve_bits(abs_[i], 'X' - 'A', CASIM_MODEL_35, bits, out);
                CHECK(st == CASIM_NOT_POLYNOMIAL, "solve %s under the bit: %d \"%s\"", abs_[i], (int)st, out);
            }
        }
        if (bits) {                                 /* a root or LN in the exponent: the real X read off it aren't all */
            static const char *const irr[] = {"EXP(SQRT(X^2+1))-1=0",
                "EXP(SQRT(X))=2",
                "EXP(LN(X)-1)=2",
                "EXP(X^(1÷3))=2",
                "EXP(LOG(X))=2", "EXP(π×LN(X))=2", "2^(LOG(X))=2", "2^(SQRT(X)÷LN(2))=3^(X÷LN(3))",
                "2^(X÷LN(2))=3^(SQRT(X)÷LN(3))",
                "ALOG(2×LN(X))=4",
                "2^SQRT(X)=3^X",
                "2^X=3^LN(X)",
                "EXP(X×(LN(X)+1))=2",
                "EXP(ABS(SQRT(X)))=2",
                "EXP(2^SQRT(X))=3",
                /* a root, LN or LOG read past such an EXP (abacus #28350) */
                "SQRT(EXP(2×LN(X)))+X=0", "SQRT(EXP(-LN(X)))×SQRT(X)=-1", "SQRT(EXP(-X+2×LN(X)))×EXP(-LN(X))=-2", "SQRT(2^(SQRT(X)))×2^(-SQRT(X)÷2)=-1",
                "LN(EXP(2×LN(X)))=2", "LOG(ALOG(2×LOG(X)))=2", "LN(EXP(SQRT(X)))=0", "LN(EXP(2×LN(X)))-2×LN(X)=0",
                "X+LN(EXP(SQRT(X)))-SQRT(X)=2", "(X-3)÷LN(EXP(2×LN(X)))=0", "LN(SQRT(EXP(2×LN(X)))^2)=2",
                "2-LN(EXP(2×LN(X)))×X=0", "SQRT(LN(EXP(2×LN(X))))=1"};
            for (size_t i = 0; i < sizeof irr / sizeof irr[0]; i++) {
                st = solve_bits(irr[i], 'X' - 'A', CASIM_MODEL_35, bits, out);
                CHECK(st == CASIM_NOT_POLYNOMIAL, "solve %s under the bit: %d \"%s\"", irr[i], (int)st, out);
            }
        }
        st = solve_bits("LN(EXP(X))×(X^4-10×X^2+1)=0", 'X' - 'A', CASIM_MODEL_35, 0, out);      /* the bit's answer is above */
        CHECK(st == CASIM_UNDECIDED, "solve LN(EXP(X))×(X^4-10×X^2+1)=0 without the bit: %d \"%s\"", (int)st, out);
        st = solve_bits("LN(X^2+1)>LN(X)", 'X' - 'A', CASIM_MODEL_35, bits, out);
        CHECK(st == CASIM_NOT_POLYNOMIAL, "solve LN(X^2+1)>LN(X) (bits %d): %d, want NOT_POLYNOMIAL", bits, (int)st);
    }
    CHECK(strlen(ex[15].want) == 191 && strlen(ex[16].want) == 184, "the boundary rows: %zu and %zu B, want 191 and 184",
          strlen(ex[15].want), strlen(ex[16].want));
    /* CAS 060: at 5,120 B the solve fits and the count doesn't; a count that can't finish leaves the rest PARTIAL
       (this degree 8 has two real roots; abacus #26007) */
    {
        char out[OUT];
        casim_status st = casim_solve("4×X^8-X^7-4×X^6-X^5+8×X^3+9×X^2+7×X-7=0", 'X' - 'A', CASIM_MODEL_35, CASIM_RAD, out,
                                      OUT, arena, 5120);
        CHECK(st == CASIM_OK && strcmp(out, "PARTIAL, DEGREE 8 LEFT") == 0, "solve at 5,120 B: %d \"%s\"", (int)st, out);
    }
}

/* work/005-examples.txt at the device's 8,800 B arena: each answer's exact text, or its status. */
static void visible(void)
{
    static unsigned char small[8800];
    FILE *fp = fopen("work/005-examples.txt", "r");
    char line[2048];
    int n = 0;
    CHECK(fp != NULL, "work/005-examples.txt not found");
    if (!fp) return;
    while (fgets(line, sizeof line, fp)) {
        char *f[7], *s = line, out[OUT];
        int k = 0;
        casim_req rq;
        casim_status st;
        const char *name;
        if (line[0] == '#') continue;
        line[strcspn(line, "\r\n")] = '\0';
        while (k < 7) {
            char *bar = strstr(s, " | ");
            f[k++] = s;
            if (!bar) break;
            *bar = '\0';
            s = bar + 3;
        }
        if (k < 6) continue;
        n++;
        rq = (casim_req){CASIM_SOLVE, f[2], strcmp(f[4], "STU") == 0 ? CASIM_MODEL_STU : CASIM_MODEL_35, f[3][0] - 'A', NULL, 0,
                         CASIM_RAD, NULL};
        st = casim_run(&rq, out, OUT, small, sizeof small);
        name = st == CASIM_OK ? out : st == CASIM_NOT_POLYNOMIAL ? "NOT_POLYNOMIAL" : st == CASIM_NOT_NUMERIC ? "NOT_NUMERIC"
             : st == CASIM_NO_ROOM ? "NO_ROOM" : st == CASIM_TOO_LONG ? "TOO_LONG" : "another status";
        CHECK(strcmp(name, f[5]) == 0, "%s: solve %s: \"%s\", want \"%s\"", f[0], f[2], name, f[5]);
    }
    fclose(fp);
    CHECK(n == 22, "%d visible examples, want 22", n);
}

/* CAS 038 (work/038-letters-in-solve.md): an equation linear in var with letters or π as coefficients. Each text
   exactly; each answer put back on the core at letter values every row holds at; and at each row's edge on one letter
   (L≠r, L>r, L≥r, L<r, L≤r: L at r, or r ∓ 1÷2 for ≥ and ≤) the equation has no value as typed, or no longer
   depends on var (every value or none). The declines keep 1.5.0's NOT_NUMERIC; steps page these (CAS 039, below) */
static void letters(void)
{
    static const struct { const char *eqn; char var; const char *want; } rows[] = {
        {"V=I×R", 'R', "SOLVED: R=V÷I; I≠0"},
        {"P×V=N×R×T", 'T', "SOLVED: T=P×V÷N÷R; N≠0; R≠0"},
        {"A×X+B=C", 'X', "SOLVED: X=-(B-C)÷A; A≠0"},
        {"Y=M×X+B", 'M', "SOLVED: M=-(B-Y)÷X; X≠0"},
        {"(X+A)÷B=C", 'X', "SOLVED: X=B×(C-A÷B); B≠0"},
        {"X×Y÷Y=3", 'X', "SOLVED: X=3; Y≠0"},
        {"X×A=X", 'X', "SOLVED: X=0; A≠1"},
        {"A×X+B=C×X+D", 'X', "SOLVED: X=-(B-D)÷(A-C); A-C≠0"},       /* var on both sides (abacus #13700) */
        {"A×X+B=X", 'X', "SOLVED: X=-B÷(A-1); A≠1"},
        {"(1÷2)×X+3=B×X+5", 'X', "SOLVED: X=-2÷(B-1÷2); B≠1÷2"},
        {"(A-1)×(X+B)=LN(C)", 'X', "SOLVED: X=(B+LN(C)-A×B)÷(A-1); A≠1; C>0"},
        {"X×(X+A)÷(X+A)=B", 'X', "SOLVED: X=B; A+B≠0"},
        {"(A^2-1)×X=A+1", 'X', "SOLVED: X=(A+1)÷(A^2-1); A≠-1; A≠1"},
        {"X×(A+B)=A^2-B^2", 'X', "SOLVED: X=(A^2-B^2)÷(A+B); A+B≠0"},
        {"LN(A)×X=1", 'X', "SOLVED: X=1÷LN(A); A>0; A≠1"},
        {"C=2×π×R", 'R', "SOLVED: R=C÷2÷π"},
        {"SQRT(A)×X=1", 'X', "SOLVED: X=1÷SQRT(A); A>0"},
        {"X=SQRT(A)÷B", 'X', "SOLVED: X=SQRT(A)÷B; A≥0; B≠0"},
        {"X=SQRT(-A)÷A", 'X', "SOLVED: X=SQRT(-A)÷A; A<0"},
        {"X=ACOSH(A)÷(A-1)", 'X', "SOLVED: X=ACOSH(A)÷(A-1); A>1"},
        {"X=SQRT(A^2-1)", 'X', "SOLVED: X=SQRT(A^2-1); ABS(A)≥1"},
        {"X=TAN(A)", 'X', "SOLVED: X=TAN(A); COS(A)≠0"},
        {"π×X=A", 'X', "SOLVED: X=A÷π"},
        {"SIN(π÷6)×X=1", 'X', "SOLVED: X=2"},
    };
    static const char *const declined[] = {"A×(X-1)=A×X", "A×X^3+X=1", "A×SIN(X)=B", "X=ASIN(A)", "i×X=A", "SQRT(2)×X=1",
                                           "SIN(1)×X=1", "X÷0=1", "X^3+X=π", "X×(X-A)÷(X-A)=A", "X×A=i", "X=i×A"};
    static const char *const ops[] = {"\xe2\x89\xa0", "\xe2\x89\xa5", "\xe2\x89\xa4", ">", "<"};
    static unsigned char small[8800];
    char out[OUT];
    abn tiny = ce_num("1E-25");
    int angle = (int)ce_calc->angle;
    ce_angle(CASIM_RAD);                                /* solve's RAD (the core starts in DEG) */
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        char text[OUT], *p, *row;
        abn x, f0, f1, mag;
        casim_status st = solve(rows[i].eqn, rows[i].var - 'A', CASIM_MODEL_35, out);
        CHECK(st == CASIM_OK && strcmp(out, rows[i].want) == 0, "solve %s for %c: %d \"%s\", want \"%s\"", rows[i].eqn,
              rows[i].var, (int)st, out, rows[i].want);
        if (st != CASIM_OK) continue;
        /* the answer, at values every row here holds at (each > 1, no two alike) */
        for (char l = 'A'; l <= 'Z'; l++) {
            char v[16];
            snprintf(v, sizeof v, "%d.%d", 2 + (l - 'A') % 7, (l - 'A') * 7 % 10);
            ce_set(l, v);
        }
        if (rows[i].eqn[0] == 'X' && strstr(rows[i].eqn, "SQRT(-A)")) ce_set('A', "-2.5");
        snprintf(text, sizeof text, "%s", out + strlen("SOLVED: X="));
        if ((p = strstr(text, "; "))) *p = '\0';
        if (ce_eval(text, &x) != ABN_OK) {
            CHECK(false, "%s: %s does not evaluate", rows[i].eqn, text);
            continue;
        }
        ce_set_abn(rows[i].var, x);
        CHECK(ce_eval(rows[i].eqn, &f0) == ABN_OK && (mag = abn_abs(&f0), abn_cmp(&mag, &tiny) < 0), "%s at %c=%s: %s",
              rows[i].eqn, rows[i].var, text, ce_text(&f0));
        /* each row on one letter, at its edge */
        for (row = strstr(out, "; "); row; row = strstr(row + 2, "; ")) {
            char l = row[2], v[32], *end;
            size_t o = 0;
            double r;
            if (l < 'A' || l > 'Z') continue;
            while (o < 5 && strncmp(row + 3, ops[o], strlen(ops[o])) != 0) o++;
            if (o == 5) continue;
            r = strtod(row + 3 + strlen(ops[o]), &end);
            if (*end != '\0' && *end != ';') continue;
            snprintf(v, sizeof v, "%g", o == 1 ? r - 0.5 : o == 2 ? r + 0.5 : r);
            ce_set(l, v);
            ce_set(rows[i].var, "0");
            abn_status s0 = ce_eval(rows[i].eqn, &f0);
            ce_set(rows[i].var, "1");
            abn_status s1 = ce_eval(rows[i].eqn, &f1);
            CHECK(s0 != ABN_OK || s1 != ABN_OK || abn_cmp(&f0, &f1) == 0, "%s at %c=%s: still depends on %c (%s, %s)",
                  rows[i].eqn, l, v, rows[i].var, ce_text(&f0), ce_text(&f1));
            snprintf(v, sizeof v, "%d.%d", 2 + (l - 'A') % 7, (l - 'A') * 7 % 10);
            ce_set(l, v);
        }
    }
    ce_angle(angle);
    for (size_t i = 0; i < sizeof declined / sizeof declined[0]; i++) refused(declined[i], CASIM_NOT_NUMERIC);
    /* CAS 039: steps page a letter solve as a numeric one pages, BOTH SIDES, LINEAR (with the coefficient's row) and
       ANSWER, at the calculator's arena and from 2,104 B (plain solve's 1,912 and the answer's slot); at 2,000 B plain
       solve fits and its steps don't, NO_ROOM as for numbers */
    static const struct { int depth, rule; const char *line; } page[] = {
        {0, CASIM_RULE_BOTH_SIDES, "A×X+(B-C)=0"}, {1, CASIM_RULE_LINEAR, "A×X+(B-C)=0: X=-(B-C)÷A; A≠0"},
        {0, CASIM_RULE_ANSWER, "SOLVED: X=-(B-C)÷A; A≠0"}};
    for (int a = 0; a < 4; a++) {
        size_t cap = a == 0 ? sizeof arena : a == 1 ? sizeof small : a == 2 ? 2104 : 2000;
        unsigned char *m = a == 0 ? arena : small;
        casim_req rq = {CASIM_SOLVE, "A×X+B=C", CASIM_MODEL_35, 'X' - 'A', NULL, 0, CASIM_RAD, NULL};
        casim_step_info info;
        casim_status st = casim_step(&rq, -1, 0, &info, out, OUT, m, cap);
        if (a == 3) {
            CHECK(st == CASIM_NO_ROOM, "steps solve A×X+B=C at %zu B: %d, want NO_ROOM", cap, (int)st);
            continue;
        }
        CHECK(st == CASIM_OK && info.count == 3, "steps solve A×X+B=C at %zu B: %d, %d steps", cap, (int)st, info.count);
        for (int k = 0; k < 3; k++) {
            st = casim_step(&rq, k, CASIM_STEPS_ONE_LINE * (k == 1), &info, out, OUT, m, cap);
            CHECK(st == CASIM_OK && info.depth == page[k].depth && info.rule == page[k].rule && info.line == CASIM_STEP_RESULT &&
                      strcmp(out, page[k].line) == 0,
                  "steps solve A×X+B=C page %d at %zu B: %d, depth %d rule %d \"%s\"", k, cap, (int)st, info.depth,
                  info.rule, out);
        }
        CHECK(casim_step(&rq, 3, 0, &info, out, OUT, m, cap) == CASIM_BAD_ARG, "steps solve A×X+B=C page 3 at %zu B", cap);
    }
}

/* CAS 041 (work/041-quadratics-with-letters.md): a quadratic or a pure power in var, letters as coefficients. Each row's
   answer as printed; every root put back into the typed equation on the core, at letter values where its rows hold;
   the refusals (no point where the rows hold together, D = -m^2, a mix of degrees); and steps, BAD_ARG */
static void quads(void)
{
    static const struct { const char *eqn; char var; const char *want, *at; } rows[] = {
        {"X^2=A", 'X', "SOLVED: X=SQRT(A); X=-SQRT(A); A≥0", "A=2.5"},
        {"A×X^2+B×X+C=0", 'X', "SOLVED: X=-(B+SQRT(B^2-4×A×C))÷2÷A; X=-(B-SQRT(B^2-4×A×C))÷2÷A; A≠0; B^2-4×A×C≥0",
         "A=1.5 B=4.25 C=-2"},
        {"(A+D)×X^2+B×X+C=0", 'X',
         "SOLVED: X=-(B+SQRT(B^2-4×A×C-4×C×D))÷2÷(A+D); X=-(B-SQRT(B^2-4×A×C-4×C×D))÷2÷(A+D); A+D≠0; B^2-4×A×C-4×C×D≥0",
         "A=1.5 B=4.25 C=-2 D=0.75"},
        {"X^2-(A+B)×X+A×B=0", 'X', "SOLVED: X=A; X=B", "A=-1.25 B=3.5"},
        {"X^2-2×A×X+A^2-B^2=0", 'X', "SOLVED: X=A+B; X=A-B", "A=2.5 B=-0.75"},
        {"(A-1)×X^2+A×X+1=0", 'X', "SOLVED: X=-1÷(A-1); X=-1; A≠1", "A=3.25"},
        {"X^2+2×A×X+A^2=0", 'X', "SOLVED: X=-A (MULT 2)", "A=1.75"},
        {"4×X^2-12×A×X+9×A^2=0", 'X', "SOLVED: X=3×A÷2 (MULT 2)", "A=-2.5"},
        {"X^2=8×A", 'X', "SOLVED: X=-2×SQRT(2×A); X=2×SQRT(2×A); A≥0", "A=0.5"},
        {"X^2=A^2×B", 'X', "SOLVED: X=A×SQRT(B); X=-A×SQRT(B); B≥0", "A=-1.5 B=2.25"},
        {"X^2=π", 'X', "SOLVED: X=SQRT(π); X=-SQRT(π)", ""},
        {"X^2=LN(A)", 'X', "SOLVED: X=SQRT(LN(A)); X=-SQRT(LN(A)); A>0; LN(A)≥0", "A=4"},       /* a typed condition */
        {"X^2+X=A", 'X', "SOLVED: X=-SQRT(4×A+1)÷2-1÷2; X=SQRT(4×A+1)÷2-1÷2; A≥-1÷4", "A=0.25"},
        {"X^2+A×X+1=0", 'X', "SOLVED: X=-A÷2-SQRT(A^2-4)÷2; X=-A÷2+SQRT(A^2-4)÷2; ABS(A)≥2", "A=-2.5"},
        {"A×X^2=B", 'X', "SOLVED: X=SQRT(A×B)÷A; X=-SQRT(A×B)÷A; A≠0; A×B≥0", "A=-2 B=-4.5"},
        {"E=M×C^2", 'C', "SOLVED: C=SQRT(E×M)÷M; C=-SQRT(E×M)÷M; M≠0; E×M≥0", "E=9 M=0.25"},
        {"S=1÷2×G×T^2", 'T', "SOLVED: T=SQRT(2×G×S)÷G; T=-SQRT(2×G×S)÷G; G≠0; G×S≥0", "G=9.75 S=3"},
        {"A×X^2-1", 'X', "SOLVED: X=1÷SQRT(A); X=-1÷SQRT(A); A>0", "A=6.25"},
        {"V=4÷3×π×R^3", 'R', "SOLVED: R=(3×V÷4÷π)^(1÷3); V≥0", "V=12.5"},
        {"X^4=A", 'X', "SOLVED: X=A^(1÷4); X=-A^(1÷4); A≥0", "A=5"},
        {"X^3+A=0", 'X', "SOLVED: X=(-A)^(1÷3); A≤0", "A=-6"},
        {"X^5=32×A^5", 'X', "SOLVED: X=2×A", "A=-1.25"},
        {"A×X^3=8", 'X', "SOLVED: X=(8÷A)^(1÷3); A≠0; 1÷A≥0", "A=2.75"},
        /* abacus #16786: a pure power whose letters cancel, ruling 7's roots and count with a's row */
        {"(-B)×X^9+(-B)=0", 'X', "SOLVED, 8 CPLX: X=-1; B≠0", "B=2.5"},
        {"B×X^3=8×B", 'X', "SOLVED, 2 CPLX: X=2; B≠0", "B=-1.5"},
        {"A×X^4=16×A", 'X', "SOLVED, 2 CPLX: X=-2; X=2; A≠0", "A=3"},
        {"B×X^6=8×B", 'X', "SOLVED, 4 CPLX: X=-SQRT(2); X=SQRT(2); B≠0", "B=0.5"},
        {"B×X^3=0", 'X', "SOLVED: X=0 (MULT 3); B≠0", "B=4"},
    };
    static const char *const declined[] = {"X^2+1+A^2=0", "X^2+A^2=0", "(5×A-1)×X^2+(5×A-1)÷4=0", "A×X^3+X^2=1",
                                           "X^2+(5×A-1)^2=0",       /* D = -m^2, m 0 at a witness point (A = 1/5) */
                                           "(SIN(A)^2+COS(A)^2-1)×X^2=1"};
    abn tiny = ce_num("1E-24");
    int angle = (int)ce_calc->angle;
    char out[OUT];
    ce_angle(CASIM_RAD);
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        char at[64], *p, *tok;
        int nroots = 0;
        casim_status st = solve(rows[i].eqn, rows[i].var - 'A', CASIM_MODEL_35, out);
        CHECK(st == CASIM_OK && strcmp(out, rows[i].want) == 0, "solve %s for %c: %d \"%s\", want \"%s\"", rows[i].eqn,
              rows[i].var, (int)st, out, rows[i].want);
        if (st != CASIM_OK) continue;
        snprintf(at, sizeof at, "%s", rows[i].at);
        for (tok = at; *tok; ) {                       /* "L=v L=v": each letter's value */
            char *sp = strchr(tok, ' ');
            if (sp) *sp = '\0';
            ce_set(tok[0], tok + 2);
            if (!sp) break;
            tok = sp + 1;
        }
        /* each root (a "V=" part), put back into the typed equation, L-R within 1E-24 */
        for (p = strstr(out, ": ") + 2; p; p = strstr(p, "; ")) {
            char text[OUT], *q;
            abn x, f;
            if (p[0] == ';') p += 2;
            if (p[0] != rows[i].var || p[1] != '=') break;
            snprintf(text, sizeof text, "%s", p + 2);
            if ((q = strstr(text, "; "))) *q = '\0';
            if ((q = strstr(text, " (MULT"))) *q = '\0';
            nroots++;
            if (ce_eval(text, &x) != ABN_OK) {
                CHECK(false, "%s: %s does not evaluate at %s", rows[i].eqn, text, rows[i].at);
                continue;
            }
            ce_set_abn(rows[i].var, x);
            CHECK(ce_eval(rows[i].eqn, &f) == ABN_OK && (f = abn_abs(&f), abn_cmp(&f, &tiny) < 0), "%s at %c=%s (%s): %s",
                  rows[i].eqn, rows[i].var, text, rows[i].at, ce_text(&f));
        }
        CHECK(nroots >= 1, "%s: no root read from \"%s\"", rows[i].eqn, out);
        {
            casim_req rq = {CASIM_SOLVE, rows[i].eqn, CASIM_MODEL_35, rows[i].var - 'A', NULL, 0, CASIM_RAD, NULL};
            casim_step_info info;
            static unsigned char m[16384];
            CHECK(casim_step(&rq, -1, 0, &info, out, OUT, m, sizeof m) == CASIM_BAD_ARG, "steps solve %s: not BAD_ARG",
                  rows[i].eqn);
        }
    }
    /* ruling 7: x^n = c with numbers, every real root (factoring's form where it reaches them), each put back */
    static const struct { const char *eqn, *want; } pows[] = {
        {"X^3=2", "SOLVED, 2 CPLX: X=2^(1÷3)"}, {"X^6=8", "SOLVED, 4 CPLX: X=-SQRT(2); X=SQRT(2)"},
        {"X^4=4", "SOLVED, 2 CPLX: X=-SQRT(2); X=SQRT(2)"}, {"X^9=8", "SOLVED, 8 CPLX: X=2^(1÷3)"},
        {"X^3=-2", "SOLVED, 2 CPLX: X=-2^(1÷3)"}, {"X^12=4096", "SOLVED, 10 CPLX: X=-2; X=2"},
        {"X^4=2", "SOLVED, 2 CPLX: X=-2^(1÷4); X=2^(1÷4)"}, {"X^3=2÷27", "SOLVED, 2 CPLX: X=2^(1÷3)÷3"},
        {"X^5=-3÷32", "SOLVED, 4 CPLX: X=-3^(1÷5)÷2"}, {"X^12-2", "SOLVED, 10 CPLX: X=-2^(1÷12); X=2^(1÷12)"},
        {"X^12-1", "SOLVED, 10 CPLX: X=-1; X=1"}, {"X^4=-16", "NO REAL ROOTS"}, {"X^4+1", "NO REAL ROOTS"},
    };
    for (size_t i = 0; i < sizeof pows / sizeof pows[0]; i++) {
        casim_status st = solve(pows[i].eqn, 'X' - 'A', CASIM_MODEL_35, out);
        char *p;
        CHECK(st == CASIM_OK && strcmp(out, pows[i].want) == 0, "solve %s: %d \"%s\", want \"%s\"", pows[i].eqn, (int)st, out,
              pows[i].want);
        for (p = strstr(out, "X="); st == CASIM_OK && p; p = strstr(p + 1, "X=")) {
            char text[OUT], *q;
            abn x, f;
            snprintf(text, sizeof text, "%s", p + 2);
            if ((q = strstr(text, "; "))) *q = '\0';
            if (ce_eval(text, &x) != ABN_OK) {
                CHECK(false, "%s: %s does not evaluate", pows[i].eqn, text);
                continue;
            }
            ce_set_abn('X', x);
            CHECK(ce_eval(pows[i].eqn, &f) == ABN_OK && (f = abn_abs(&f), abn_cmp(&f, &tiny) < 0), "%s at X=%s: %s",
                  pows[i].eqn, text, ce_text(&f));
        }
    }
    CHECK(solve("X^3-2×X-5", 'X' - 'A', CASIM_MODEL_35, out) == CASIM_OK && strcmp(out, "PARTIAL, DEGREE 3 LEFT") == 0,
          "solve X^3-2×X-5: \"%s\" (not a pure power: PARTIAL as before)", out);
    ce_angle(angle);
    for (size_t i = 0; i < sizeof declined / sizeof declined[0]; i++) refused(declined[i], CASIM_NOT_NUMERIC);
    is("A×X^2+1÷A=0", "NO REAL ROOTS; A≠0");
    is("B×X^4=-B", "NO REAL ROOTS; B≠0");
    /* abacus #16786: x^n = c's steps reach their answer, PURE POWER just before ANSWER */
    {
        static const struct { const char *eqn, *page; } pp[] = {
            {"X^9=64", "X^9=64: X=4^(1÷3)"}, {"X^12=4096", "X^12=4096: NO OTHER REAL ROOT"},
            {"X^4=-16", "X^4=-16: NO REAL ROOTS"}, {"X^3=2÷27", "X^3=2÷27: X=2^(1÷3)÷3"},
            {"X^4=9÷2", "X^4=9÷2: X=-SQRT(3)÷2^(1÷4); X=SQRT(3)÷2^(1÷4)"}};
        static unsigned char m[16384];
        for (size_t i = 0; i < sizeof pp / sizeof pp[0]; i++) {
            casim_req rq = {CASIM_SOLVE, pp[i].eqn, CASIM_MODEL_35, 'X' - 'A', NULL, 0, CASIM_RAD, NULL};
            casim_step_info info;
            casim_status st = casim_step(&rq, -1, 0, &info, out, OUT, m, sizeof m);
            int count = info.count;
            CHECK(st == CASIM_OK && count >= 2, "steps solve %s: %d, %d steps", pp[i].eqn, (int)st, count);
            if (st != CASIM_OK || count < 2) continue;
            st = casim_step(&rq, count - 2, 0, &info, out, OUT, m, sizeof m);
            CHECK(st == CASIM_OK && info.rule == CASIM_RULE_PURE_POWER && info.depth == 0 && strcmp(out, pp[i].page) == 0,
                  "steps solve %s page %d: %d rule %d \"%s\", want PURE POWER \"%s\"", pp[i].eqn, count - 2, (int)st,
                  info.rule, out, pp[i].page);
        }
    }
}

/* CAS 040 (work/cas040.md): X's coefficient 0 where canon can't see it, read at six fixed points. Each zero row is
   refused (NOT_NUMERIC, as a 0 canon sees), and its coefficient is checked to be 0 on the core at values of each sign;
   a coefficient shown not 0 at a point answers as at 1.6.0; the named shapes as the unit's table prints them */
static void zeros(void)
{
    static const struct { const char *eqn, *coef; } zero[] = {
        {"(SIN(A)^2+COS(A)^2-1)×X=1", "SIN(A)^2+COS(A)^2-1"},
        {"(SIN(A)^2+COS(A)^2-1)×X=0", "SIN(A)^2+COS(A)^2-1"},
        {"(SIN(A)^2+COS(A)^2-1)×X=SIN(A)^2+COS(A)^2-1", "SIN(A)^2+COS(A)^2-1"},
        {"(SIN(A)^2+COS(A)^2-1)×B×X=C", "(SIN(A)^2+COS(A)^2-1)×B"},
        {"(EXP(A+B)-EXP(A)×EXP(B))×X=C", "EXP(A+B)-EXP(A)×EXP(B)"},
        {"(COSH(A)^2-SINH(A)^2-1)×X=1", "COSH(A)^2-SINH(A)^2-1"},
        {"(TAN(A)×COS(A)-SIN(A))×X=1", "TAN(A)×COS(A)-SIN(A)"},
        {"(SIN(2×A)-2×SIN(A)×COS(A))×X=B", "SIN(2×A)-2×SIN(A)×COS(A)"},
        {"(SIN(A+B)-SIN(A)×COS(B)-COS(A)×SIN(B))×X=1", "SIN(A+B)-SIN(A)×COS(B)-COS(A)×SIN(B)"},
        {"(EXP(A^2)×(SIN(A)^2+COS(A)^2-1))×X=1", NULL},                     /* EXP(A^2) to 1E79 on the core */
        {"(A^2-(A-B)×(A+B)-B^2)×X=1", "A^2-(A-B)×(A+B)-B^2"},         /* canon's gap (abacus #14991) */
        {"(A^2-(A-B)×(A+B)-B^2)×X=0", NULL},             /* a×x+b expands to 0 for any x: the status refuses */
        {"(1÷(A-1)-1÷(A+1)-2÷(A^2-1))×X=1", "1÷(A-1)-1÷(A+1)-2÷(A^2-1)"},
        {"(LN(A^2)-2×LN(A))×X=1", NULL},                                   /* 0 where it has a value: A>0 */
        {"(10^LOG(A)-A)×X=1", NULL},                                       /* the same; read since CAS 075 */
        {"(2×LN(A-7)-LN((A-7)^2))×X=1", NULL},                              /* read at A = 147/4 only */
        {"(SQRT(A)^2-A)×X+X=X", NULL},
        {"(SIN(A)^2+COS(A)^2-1)÷(A-1÷5)×X=1", NULL},                         /* no value at A = 1/5, its pole */
    };
    static const struct { const char *eqn; const char *want; } kept[] = {
        {"(SIN(A)^2+COS(A)^2)×X=1", "SOLVED: X=1÷(SIN(A)^2+COS(A)^2); SIN(A)^2+COS(A)^2≠0"},
        {"(SIN(A)^2+COS(A)^2-1+B)×X=1", "SOLVED: X=1÷(B+SIN(A)^2+COS(A)^2-1); B+SIN(A)^2+COS(A)^2-1≠0"},
        {"(ATAN(1÷A)+ATAN(A)-π÷2)×X=1",
         "SOLVED: X=-2÷(π-2×ATAN(A)-2×ATAN(1÷A)); A≠0; -π÷2+ATAN(A)+ATAN(1÷A)≠0"},          /* 0 for A>0 only */
        {"(A-2×B+C)×X=1", "SOLVED: X=1÷(A-2×B+C); A-2×B+C≠0"},
        {"(3×A+2×B)×X=1", "SOLVED: X=1÷3÷(A+2×B÷3); 3×A+2×B≠0"},
        {"SIN(A)×X=1", "SOLVED: X=1÷SIN(A); SIN(A)≠0"},
        {"(ABS(A+5)-(A+5))×X=1", "SOLVED: X=-1÷(A-ABS(A+5)+5); -A+ABS(A+5)-5≠0"},             /* a large point reads it */
        {"(ABS(A-10)+(A-10))×X=1", "SOLVED: X=1÷(A+ABS(A-10)-10); A+ABS(A-10)-10≠0"},
        {"(3×A-19)×SQRT(A-6)×X=1", "SOLVED: X=1÷3÷(A-19÷3)÷SQRT(A-6); A>6; A≠19÷3"},
        {"(IP(A)+FP(A)-A)×X=1", "SOLVED: X=-1÷(A-IP(A)-FP(A)); -A+IP(A)+FP(A)≠0"},              /* not read */
        {"(2×LN(A-60)-LN((A-60)^2))×X=1",
         "SOLVED: X=-1÷(LN((A-60)^2)-2×LN(A-60)); A>60; -LN((A-60)^2)+2×LN(A-60)≠0; (A-60)^2>0"},  /* no value anywhere */
    };
    /* the shapes refused though not 0 (work/cas040.md): a region holding the points, a part under 1E-31, one point */
    static const char *const shapes[] = {"(ABS(A+40)-(A+40))×X=1", "(SIN(A)^2+COS(A)^2-1+10^-40)×X=1",
                                         "(4×A-147)×SQRT(A-30)×X=1",
                                         "(A-1÷5)×(A+2÷3)×(A+9÷4)×(A-19÷3)×(A-147÷4)×(A+75÷2)×SIN(A)×X=1"};
    static const char *const vals[] = {"0.37", "-1.9", "4.2", "-13.5"};
    static unsigned char small[8800];
    abn tiny = ce_num("1E-25");
    int angle = (int)ce_calc->angle;
    char out[OUT];
    ce_angle(CASIM_RAD);
    for (size_t i = 0; i < sizeof zero / sizeof zero[0]; i++) {
        refused(zero[i].eqn, CASIM_NOT_NUMERIC);
        for (int v = 0; zero[i].coef && v < 4; v++) {
            abn f, mag;
            ce_set('A', vals[v]), ce_set('B', vals[3 - v]), ce_set('C', "2.5");
            CHECK(ce_eval(zero[i].coef, &f) == ABN_OK && (mag = abn_abs(&f), abn_cmp(&mag, &tiny) < 0), "%s at A=%s: %s",
                  zero[i].coef, vals[v], ce_text(&f));
        }
    }
    ce_angle(angle);
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; i++) is(kept[i].eqn, kept[i].want);
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) refused(shapes[i], CASIM_NOT_NUMERIC);
    /* the angle modes, the complex bit and the models refuse alike */
    for (int m = 0; m < 6; m++) {
        int ang = m == 1 ? CASIM_DEG : m == 2 ? CASIM_GRAD : CASIM_RAD;
        int model = m == 3 ? CASIM_MODEL_33 : m == 4 ? CASIM_MODEL_STU : CASIM_MODEL_35;
        casim_req rq = {CASIM_SOLVE, "(SIN(A)^2+COS(A)^2-1)×X=1", model, 'X' - 'A', NULL, 0,
                        ang | (m == 5 ? CASIM_COMPLEX : 0), NULL};
        casim_status st = casim_run(&rq, out, OUT, arena, sizeof arena);
        CHECK(st == CASIM_NOT_NUMERIC, "solve (SIN(A)^2+COS(A)^2-1)×X=1, case %d: %d \"%s\"", m, (int)st, out);
    }
    /* steps refuse a refused row with solve's status; the least arenas: the refusal from 2,104 B, an 8-letter
       coefficient's answer from 2,328 B (1.6.0: 2,216), each NO_ROOM 16 B under */
    {
        casim_req rq = {CASIM_SOLVE, "(SIN(A)^2+COS(A)^2-1)×X=1", CASIM_MODEL_35, 'X' - 'A', NULL, 0, CASIM_RAD, NULL};
        casim_step_info info;
        casim_status st = casim_step(&rq, -1, 0, &info, out, OUT, arena, sizeof arena);
        CHECK(st == CASIM_NOT_NUMERIC, "steps solve (SIN(A)^2+COS(A)^2-1)×X=1: %d", (int)st);
        for (int k = 0; k < 4; k++) {
            casim_req r2 = rq;
            if (k >= 2) r2.eqn = "(A+B+C+D+E+F+G+H)×X=1";
            size_t cap = (k >= 2 ? 2328 : 2104) - (k & 1) * 16;
            st = casim_run(&r2, out, OUT, small, cap);
            CHECK(st == ((k & 1) ? CASIM_NO_ROOM : k ? CASIM_OK : CASIM_NOT_NUMERIC), "solve %s at %zu B: %d \"%s\"",
                  r2.eqn, cap, (int)st, out);
        }
    }
}

int main(void)
{
    ce_init();
    letters();
    zeros();
    quads();
    visible();
    exact();
    left_out();
    multiplicities();
    as_typed();
    edges();
    seeded();
    roots_are_roots();
    complex_roots();
    pure_complex();
    return check_done();
}
