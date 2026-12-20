/* CAS 062's Arg rule (work/062-status.md): cx_j, the j with Arg a + Arg b = Arg(ab) + 2πj (Arg in (-π, π]), and
 * cx_pow, the k with n Arg a = Arg(a^n) + 2πk, on a = p + q√r i. Every nonzero pair with |p|, |q| ≤ 6 and r in
 * {1, 2, 3, 5, 7}, and every power to 9, is held to a reference made another way: long double atan2 sums, the product
 * and the power made in plain integers, and an exactly real value given atan2(+0, x), so -π never appears. Each call
 * must also leave the status as it was. Not linked with the other tests (it includes src/casim.c itself). */
#include "../src/casim.c"

#include <math.h>
#include <stdio.h>

static unsigned char arena[16384];

static long double arg(int64_t p, int64_t q, int64_t r)
{
    return atan2l(q ? (long double)q * sqrtl((long double)r) : 0.0L, (long double)p);
}

static long ref_k(long double sum, long double whole)
{
    return lroundl((sum - whole) / (2.0L * acosl(-1.0L)));
}

int main(void)
{
    static const int R[] = {1, 2, 3, 5, 7};
    long pairs = 0, pows = 0, bad = 0, jn[3] = {0, 0, 0};
    ctx c;
    start(&c, "", CASIM_RAD, arena, sizeof arena);
    for (int ri = 0; ri < 5; ri++) {
        int64_t r = R[ri];
        for (int64_t pa = -6; pa <= 6; pa++)
            for (int64_t qa = -6; qa <= 6; qa++) {
                if (!pa && !qa) continue;
                for (int64_t pb = -6; pb <= 6; pb++)
                    for (int64_t qb = -6; qb <= 6; qb++) {
                        size_t mark = c.used;
                        cxv a, b, p;
                        int j;
                        int64_t P = pa * pb - r * qa * qb, Q = pa * qb + qa * pb;
                        long want;
                        if (!pb && !qb) continue;
                        a.re = wz_int(&c, pa), a.im = wz_int(&c, qa), b.re = wz_int(&c, pb), b.im = wz_int(&c, qb);
                        j = cx_j(&c, a, b, r, &p);
                        want = ref_k(arg(pa, qa, r) + arg(pb, qb, r), arg(P, Q, r));
                        if (j != want || c.st != CASIM_OK || wz_sg(&c, p.re) != (P > 0) - (P < 0) ||
                            wz_sg(&c, p.im) != (Q > 0) - (Q < 0)) {
                            if (bad++ < 8)
                                printf("cx_j (%lld+%lld√%lld i)(%lld+%lld√%lld i): %d, want %ld\n", (long long)pa,
                                       (long long)qa, (long long)r, (long long)pb, (long long)qb, (long long)r, j, want);
                        } else jn[j + 1]++;
                        pairs++;
                        c.used = mark;
                    }
                for (int64_t n = 1; n <= 9; n++) {
                    size_t mark = c.used;
                    cxv a, p;
                    int64_t k, P = pa, Q = qa;
                    long want;
                    bool ok;
                    for (int64_t i = 1; i < n; i++) {
                        int64_t t = P * pa - r * Q * qa;
                        Q = P * qa + Q * pa, P = t;
                    }
                    a.re = wz_int(&c, pa), a.im = wz_int(&c, qa);
                    ok = cx_pow(&c, a, n, r, &p, &k);
                    want = ref_k((long double)n * arg(pa, qa, r), arg(P, Q, r));
                    if (!ok || k != want || c.st != CASIM_OK || wz_sg(&c, p.re) != (P > 0) - (P < 0) ||
                        wz_sg(&c, p.im) != (Q > 0) - (Q < 0)) {
                        if (bad++ < 8)
                            printf("cx_pow (%lld+%lld√%lld i)^%lld: %d %lld, want %ld\n", (long long)pa, (long long)qa,
                                   (long long)r, (long long)n, ok, (long long)k, want);
                    }
                    pows++;
                    c.used = mark;
                }
            }
    }
    printf("cxcheck: %ld pairs (j = -1: %ld, 0: %ld, 1: %ld), %ld powers, %ld wrong\n", pairs, jn[0], jn[1], jn[2], pows,
           bad);
    printf("checks: %ld failed: %ld\n", pairs + pows, bad);
    return bad != 0 || pairs < 100000 || jn[0] < 1000 || jn[2] < 1000;
}
