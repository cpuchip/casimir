/* CAS 059's count (ip_nreal, work/059-status.md): the number of distinct real roots of an integer polynomial, held to
 * tests/nreal-cases.txt, whose counts scripts/nreal-cases.py makes two ways that share nothing with casim (Sturm's
 * chain over fractions, and Descartes' rule with bisection). Every case at 65,536 B must give its count, and leave the
 * status, the starved mark and the arena as they were; below degree 8 none may give -1 (the reviewer's rule for h059,
 * abacus #25628). A count that can't start for room (64 bytes) gives -1 and changes nothing; one cut short inside
 * (1,024 bytes) gives its count or -1, never another number, and changes nothing either. Not linked with the other
 * tests (it includes src/casim.c itself). */
#include "../src/casim.c"

#include <stdio.h>
#include <stdlib.h>

static unsigned char arena[65536];

static int run(const ipoly *f, size_t cap, int *bad)
{
    ctx c;
    size_t used;
    int n;
    start(&c, "", CASIM_RAD, arena, cap);
    used = c.used;
    n = ip_nreal(&c, f);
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
        got = run(&f, sizeof arena, &bad);
        checks++;
        if (got == -1) {
            gave_up++;
            if (n < 8) printf("FAIL nrcheck: no count below degree 8: %s", line), failed++;
        } else if (got != want) printf("FAIL nrcheck: %d for %d: %s", got, want, line), failed++;
        if (run(&f, 64, &bad) != -1) printf("FAIL nrcheck: a count in 64 bytes: %s", line), failed++;   /* no room */
        got = run(&f, 1024, &bad);
        if (got != -1 && got != want) printf("FAIL nrcheck: %d for %d in 1,024 bytes: %s", got, want, line), failed++;
        small += got == -1, checks += 2;
    }
    fclose(in);
    checks++;
    if (bad) printf("FAIL nrcheck: the status, the starved mark or the arena moved in %d runs\n", bad), failed++;
    if (cases < 3000) printf("FAIL nrcheck: %d cases, fewer than the file's 3,000\n", cases), failed++;
    printf("nrcheck: %d cases at 65,536 B (%d gave no count; below degree 8 each is a FAIL above), each again in 64 bytes "
           "(no count) "
           "and in 1,024 (%d cut short, the rest their count), nothing moved\nchecks: %d failed: %d\n", cases, gave_up, small,
           checks, failed);
    return failed ? 1 : 0;
}
