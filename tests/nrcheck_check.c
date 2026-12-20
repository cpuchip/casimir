/* CAS 059's count (ip_nreal, work/059-status.md): the number of distinct real roots of an integer polynomial, held to
 * tests/nreal-cases.txt, whose counts scripts/nreal-cases.py makes two ways that share nothing with casim (Sturm's
 * chain over fractions, and Descartes' rule with bisection). Every case at 65,536 B must give its count, and leave the
 * status, the starved mark and the arena as they were; below degree 8 none may give -1 (the reviewer's rule for h059,
 * abacus #25628). A count that can't start for room (64 bytes) gives -1 and changes nothing; one cut short inside
 * (1,024 bytes) gives its count or -1, never another number, and changes nothing either. CAS 061 (work/061-status.md):
 * the second count, pos (the distinct roots above 0, a factor t^m taken out first), is held the same way to
 * tests/npos-cases.txt, made by scripts/npos-cases.py from the same two counts on p(s^2); pos is -1 exactly where the
 * count is. Not linked with the other tests (it includes src/casim.c itself). */
#include "../src/casim.c"

#include <stdio.h>
#include <stdlib.h>

static unsigned char arena[65536];

static int run(const ipoly *f, size_t cap, int *bad, bool pos)
{
    ctx c;
    size_t used;
    int n;
    start(&c, "", CASIM_RAD, arena, cap);
    used = c.used;
    n = ip_nreal(&c, f, pos);
    if (c.st != CASIM_OK || c.starved || c.used != used) (*bad)++;
    return n;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "tests/nreal-cases.txt";
    FILE *in = fopen(path, "r");
    char line[1024];
    int checks = 0, failed = 0, cases = 0, gave_up = 0, bad = 0, small = 0;    /* small: no count in 1,024 bytes */
    if (!in) {
        printf("FAIL nrcheck: no %s\n", path);
        return 1;
    }
    while (fgets(line, sizeof line, in)) {
        ipoly f = {0};
        int want, n, got, used;
        char *p = line;
        if (line[0] == '#') continue;
        if (sscanf(p, "%d %d%n", &want, &n, &used) != 2 || n < 1 || n > SOLVE_DEG) {
            printf("FAIL nrcheck: a line not read: %s", line);
            failed++;
            continue;
        }
        p += used, f.n = n;
        for (int i = 0; i <= n; i++) {
            long long a;
            if (sscanf(p, "%lld%n", &a, &used) != 1) break;
            f.a[i] = a, p += used;
        }
        cases++;
        got = run(&f, sizeof arena, &bad, false);
        checks++;
        if (got == -1) {
            gave_up++;
            if (n < 8) printf("FAIL nrcheck: no count below degree 8: %s", line), failed++;
        } else if (got != want) printf("FAIL nrcheck: %d for %d: %s", got, want, line), failed++;
        if (run(&f, 64, &bad, false) != -1)                                  /* no room */
            printf("FAIL nrcheck: a count in 64 bytes: %s", line), failed++;
        got = run(&f, 1024, &bad, false);
        if (got != -1 && got != want) printf("FAIL nrcheck: %d for %d in 1,024 bytes: %s", got, want, line), failed++;
        small += got == -1, checks += 2;
    }
    fclose(in);
    {                                                                       /* CAS 061: pos */
        const char *pp = argc > 2 ? argv[2] : "tests/npos-cases.txt";
        int pcases = 0, pgave = 0, psmall = 0;
        if (!(in = fopen(pp, "r"))) {
            printf("FAIL nrcheck: no %s\n", pp);
            return 1;
        }
        while (fgets(line, sizeof line, in)) {
            ipoly f = {0};
            int want, n, got, used, m = 0;
            char *p = line;
            if (line[0] == '#') continue;
            if (sscanf(p, "%d %d%n", &want, &n, &used) != 2 || n < 1 || n > SOLVE_DEG) {
                printf("FAIL nrcheck: a line not read: %s", line);
                failed++;
                continue;
            }
            p += used, f.n = n;
            for (int i = 0; i <= n; i++) {
                long long a;
                if (sscanf(p, "%lld%n", &a, &used) != 1) break;
                f.a[i] = a, p += used;
            }
            while (!f.a[m]) m++;
            pcases++;
            got = run(&f, sizeof arena, &bad, true);
            if (got == -1) {
                pgave++;
                if (n - m < 8) printf("FAIL nrcheck: no count of roots above 0 below degree 8: %s", line), failed++;
            } else if (got != want) printf("FAIL nrcheck: %d above 0 for %d: %s", got, want, line), failed++;
            if (run(&f, 64, &bad, true) != -1) printf("FAIL nrcheck: a count above 0 in 64 bytes: %s", line), failed++;
            got = run(&f, 1024, &bad, true);
            if (got != -1 && got != want)
                printf("FAIL nrcheck: %d above 0 for %d in 1,024 bytes: %s", got, want, line), failed++;
            psmall += got == -1, checks += 3;
        }
        fclose(in);
        checks++;
        if (pcases < 4000) printf("FAIL nrcheck: %d cases above 0, fewer than the file's 4,000\n", pcases), failed++;
        printf("nrcheck: %d cases of roots above 0, the same way (%d gave no count at 65,536 B, %d in 1,024)\n", pcases,
               pgave, psmall);
    }
    checks++;
    if (bad) printf("FAIL nrcheck: the status, the starved mark or the arena moved in %d runs\n", bad), failed++;
    if (cases < 3000) printf("FAIL nrcheck: %d cases, fewer than the file's 3,000\n", cases), failed++;
    printf("nrcheck: %d cases at 65,536 B (%d gave no count; below degree 8 each is a FAIL above), each again in 64 bytes "
           "(no count) "
           "and in 1,024 (%d cut short, the rest their count), nothing moved\nchecks: %d failed: %d\n", cases, gave_up, small,
           checks, failed);
    return failed ? 1 : 0;
}
