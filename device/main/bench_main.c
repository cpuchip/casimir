/* casim's on-chip bench: for each case (generated from the host CLI), the derivative on the S3 must
 * be byte-for-byte the host's (derive or simplify); then its time (min and median of REPS runs, esp_timer), the smallest
 * arena that gives OK (bisection), and the stack it takes: one derivative run in a fresh worker task,
 * whose high-water mark less an idle worker's is casim's own. Then show steps (work/steps-derive.md, steps-integrate.md):
 * for each derive and integrate that is OK, every page timed once and the last (the root's result) REPS times, the
 * stack of one page, and the last page must end in the host's answer. Every stack is read with interrupts masked around
 * the run (rc5, abacus #6321): the same in every build, where an unmasked reading moved with where a tick landed. The
 * report repeats, so a reader that attaches late still gets a whole one (BENCH BEGIN ... DEVICE DONE). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "casim.h"
#include "cases.h"

#define REPS 15
#define ARENA_MAX 32768        /* the arena's size; cases run with bench_arena of it (scripts/device_cases.py) */
#define CASES_MAX 2048          /* more than case_count (checked in app_main): 838 at CAS 012, 1,065 at CAS 016, 1,290 at 018's fix,
                                   1,547 at CAS 050 (the tables below) */
#define OUT_MAX 16384
#define STACK 65536
#define WSTACK 65536
/* The budget of the bench's rows (CAS 002b, 12 KB; docs/stack-gate.md: other lines go deeper), and what it must leave
   (abacus #6224): the worst case,
   masked, plus an allowance for interrupts. One interrupt frame is 192 bytes (IDF v5.4.2's XT_STK_FRMSZ, abacus #6321;
   the first measure, a delay swept across one tick, #6222), but unmasked readings exceeded masked ones by up to 272
   (#6319), so the allowance is two frames or the excess this bench measures, whichever is larger (abacus #6321), until
   the excess is explained. The worst case and IRQ_ROWS, the cases whose unmasked readings have moved, are each read
   at IRQ_PHASES delays. */
#define STACK_BUDGET 12288
#define IRQ_FRAME 192
#define STACK_FLOOR 256
#define IRQ_PHASES 27
#define IRQ_STEP_US 370
static const char *const IRQ_ROWS[] = {"I0010", "I0001", "I0030", "ASIN nest, DEG",
                                       "SQRT(X)÷… quotients", "192 pairs S0005+… D", "192 X×Y×… product D STU",
                                       "(X+1)÷(X-1)×…", "192 (X+1)÷(X-1)×… D STU"};

/* the two tables are CASES_MAX long, in the RAM the 64 KB task stacks are taken from: kept small (CAS 050, 2,048 cases
   in 72 KB, where 1,536 took 96 KB; a case's time in µs fits 32 bits) */
typedef struct {
    int32_t us_min, us_med;
    uint32_t arena;
    unsigned stack;         /* bytes of stack one derivative takes */
    uint8_t ok;             /* the S3's text equals the host's */
} result;

static unsigned char arena[ARENA_MAX] __attribute__((aligned(8)));
static char out[OUT_MAX];
static result res[CASES_MAX];

typedef struct {
    int32_t us_max, us_med; /* the slowest page, once each; the last page's median */
    unsigned stack;         /* bytes of stack the last page takes */
    uint16_t count;         /* the pages */
    uint8_t ok;             /* the last ends in the host's answer */
} paged;

static paged pg[CASES_MAX];
static unsigned stack_free, stack_base, base_max;

/* The calculator's own call (CAS 004): op and texts as the case has them, each read as its stamp. */
static casim_status run(const bench_case *k, size_t arena_cap)
{
    casim_req rq = {(casim_op)k->op, k->expr, k->model, k->var, k->repl, k->model, k->angle, k->repl2};
    return casim_run(&rq, out, OUT_MAX, arena, arena_cap);
}

/* show steps' page k of k's derivative */
static casim_status page(const bench_case *k, int at, casim_step_info *info)
{
    casim_req rq = {(casim_op)k->op, k->expr, k->model, k->var, k->repl, k->model, k->angle, k->repl2};
    return casim_step(&rq, at, 0, info, out, OUT_MAX, arena, bench_arena);
}

typedef struct {
    const bench_case *k;    /* NULL: the idle baseline */
    unsigned free;
    TaskHandle_t parent;
    int at;                 /* >= 0: show steps' page at (page_worker) */
    int masked;             /* interrupts masked around the run (every reading but the sweep's) */
    uint32_t delay;         /* the sweep's: a busy wait before the run, so ticks land elsewhere */
} job;

/* The run's worker, as it was before show steps: a local of its own here would move casim's stack by its size and
   not the idle baseline's (the baseline never touches it), so pages have their own worker below. */
static void worker(void *arg)
{
    job *j = arg;
    if (j->delay) esp_rom_delay_us(j->delay);
    if (j->masked) portDISABLE_INTERRUPTS();
    if (j->k) run(j->k, bench_arena);
    if (j->masked) portENABLE_INTERRUPTS();
    j->free = (unsigned)uxTaskGetStackHighWaterMark(NULL);
    xTaskNotifyGive(j->parent);
    vTaskDelete(NULL);
}

static void page_worker(void *arg)
{
    job *j = arg;
    casim_step_info info;
    if (j->delay) esp_rom_delay_us(j->delay);
    if (j->masked) portDISABLE_INTERRUPTS();
    page(j->k, j->at, &info);
    if (j->masked) portENABLE_INTERRUPTS();
    j->free = (unsigned)uxTaskGetStackHighWaterMark(NULL);
    xTaskNotifyGive(j->parent);
    vTaskDelete(NULL);
}

/* The stack a fresh task used to run k, or page at of it (FreeRTOS fills a new stack with a known value): masked, or
   unmasked after a delay (the sweep). */
static unsigned stack_used(const bench_case *k, int at, int masked, uint32_t delay)
{
    job j = {k, 0, xTaskGetCurrentTaskHandle(), at, masked, delay};
    int tries = 0;
    /* the idle task frees the last worker's stack: wait for it rather than report nonsense */
    while (xTaskCreate(k && at >= 0 ? page_worker : worker, "casim_w", WSTACK, &j, 5, NULL) != pdPASS)
        if (++tries > 50) return WSTACK + 1;    /* shown as more than the stack: a failed measurement */
        else vTaskDelay(pdMS_TO_TICKS(20));
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    vTaskDelay(pdMS_TO_TICKS(20));          /* the idle task frees the worker */
    return WSTACK - j.free;
}

static int cmp64(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return x < y ? -1 : x > y;
}

static void run_cases(void)
{
    for (int i = 0; i < case_count; i++) {
        const bench_case *k = &cases[i];
        int64_t t[REPS];
        size_t lo = 0, hi = bench_arena;
        casim_status st = run(k, bench_arena);
        res[i].ok = (int)st == k->status && ((st != CASIM_OK && st != CASIM_PARTIAL && st != CASIM_DECIMAL_FORM) || strcmp(out, k->want) == 0);
        for (int r = 0; r < REPS; r++) {
            int64_t t0 = esp_timer_get_time();
            run(k, bench_arena);
            t[r] = esp_timer_get_time() - t0;
        }
        qsort(t, REPS, sizeof t[0], cmp64);
        res[i].us_min = (int32_t)t[0];
        res[i].us_med = (int32_t)t[REPS / 2];
        if (k->status != CASIM_OK && k->status != CASIM_PARTIAL) lo = hi = 0;   /* no arena gives its answer */
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if ((int)run(k, mid) == k->status) hi = mid;
            else lo = mid + 1;
        }
        res[i].arena = lo;
    }
    stack_free = (unsigned)uxTaskGetStackHighWaterMark(NULL);
    /* the idle worker's own use, the least of several: one sample moved 520-720 bytes between builds, and
       the least gives the larger, safer figure for casim */
    stack_base = base_max = stack_used(NULL, -1, 1, 0);
    for (int i = 0; i < 7; i++) {
        unsigned b = stack_used(NULL, -1, 1, 0);
        if (b < stack_base) stack_base = b;
        if (b > base_max) base_max = b;
    }
    for (int i = 0; i < case_count; i++) {
        unsigned u = stack_used(&cases[i], -1, 1, 0);
        res[i].stack = u > stack_base ? u - stack_base : 0;    /* a loop-only case uses less than idle's noise */
    }
}

/* show steps on each derive, integrate, solve and partfrac the host answered OK; and CAS 056's EIGENVECTORS pages, where
   the host's plain line is OK or TOO_LONG (its pages joined past 191 bytes) */
static void run_pages(void)
{
    for (int i = 0; i < case_count; i++) {
        const bench_case *k = &cases[i];
        casim_step_info info;
        int64_t t[REPS];
        size_t lw = strlen(k->want), lo;
        int ev = k->op == CASIM_MATRIX && strncmp(k->expr, "EIGENVECTORS(", 13) == 0, all = 1;
        pg[i].count = 0;
        if ((!ev && k->op != CASIM_DERIVE && k->op != CASIM_INTEGRATE && k->op != CASIM_SOLVE && k->op != CASIM_PARTFRAC) ||
            (k->status != CASIM_OK && !(ev && k->status == CASIM_TOO_LONG)) ||
            page(k, -1, &info) != CASIM_OK)
            continue;
        pg[i].count = (uint16_t)info.count;
        pg[i].us_max = 0;
        for (int at = 0; at < info.count; at++) {
            int64_t t0 = esp_timer_get_time(), dt;
            all &= page(k, at, &info) == CASIM_OK;
            dt = esp_timer_get_time() - t0;
            if (dt > pg[i].us_max) pg[i].us_max = (int32_t)dt;
        }
        for (int r = 0; r < REPS; r++) {
            int64_t t0 = esp_timer_get_time();
            page(k, pg[i].count - 1, &info);
            t[r] = esp_timer_get_time() - t0;
        }
        qsort(t, REPS, sizeof t[0], cmp64);
        pg[i].us_med = (int32_t)t[REPS / 2];
        /* the last page is the root's result: "d/dX(...) = <answer>", or the derived equation, or solve's answer itself */
        lo = strlen(out);
        if (ev) {
            /* every page OK, and the last the plain line's last part (after its last " | ") where that line is OK; the
               deepest page's stack, as any page may be it */
            const char *bar = strrchr(k->want, '|');
            unsigned um = 0;
            pg[i].ok = all && page(k, pg[i].count - 1, &info) == CASIM_OK &&
                       (k->status != CASIM_OK || (bar && strcmp(out, bar + 2) == 0) || (!bar && strcmp(out, k->want) == 0));
            for (int at = 0; at < pg[i].count; at++) {
                unsigned u = stack_used(k, at, 1, 0);
                if (u > um) um = u;
            }
            pg[i].stack = um > stack_base ? um - stack_base : 0;
            continue;
        }
        pg[i].ok = page(k, pg[i].count - 1, &info) == CASIM_OK && info.depth == 0 && info.line == CASIM_STEP_RESULT &&
                   lo >= lw && strcmp(out + lo - lw, k->want) == 0 &&
                   (lo == lw || (lo > lw + 3 && strncmp(out + lo - lw - 3, " = ", 3) == 0));
        {
            unsigned u = stack_used(k, pg[i].count - 1, 1, 0);
            pg[i].stack = u > stack_base ? u - stack_base : 0;
        }
    }
}

/* the interrupts' excess: each IRQ_ROWS case (its page, if paged) read unmasked at IRQ_PHASES delays, less its masked
   reading */
static unsigned irq_excess, irq_readings, irq_rows;
static const char *irq_where = "";

static void sweep(int i, int at)
{
    unsigned masked = at >= 0 ? pg[i].stack : res[i].stack;
    irq_rows++;
    for (int d = 0; d < IRQ_PHASES; d++) {
        unsigned u = stack_used(&cases[i], at, 0, (uint32_t)d * IRQ_STEP_US);
        u = u > stack_base ? u - stack_base : 0;
        irq_readings++;
        if (u > masked && u - masked > irq_excess) irq_excess = u - masked, irq_where = cases[i].name;
    }
}

static void run_irq(void)
{
    int wi = 0, wat = -1;
    unsigned worst = 0;
    for (int i = 0; i < case_count; i++) {
        if (res[i].stack > worst) worst = res[i].stack, wi = i, wat = -1;
        if (pg[i].count && pg[i].stack > worst) worst = pg[i].stack, wi = i, wat = pg[i].count - 1;
    }
    sweep(wi, wat);                                     /* the worst, plain or paged */
    for (int r = 0; r < (int)(sizeof IRQ_ROWS / sizeof IRQ_ROWS[0]); r++)
        for (int i = 0; i < case_count; i++)
            if (strcmp(cases[i].name, IRQ_ROWS[r]) == 0) {
                sweep(i, pg[i].count ? pg[i].count - 1 : -1);
                break;
            }
}

static void bench_task(void *arg)
{
    (void)arg;
    run_cases();
    run_pages();
    run_irq();
    for (;;) {
        int pass = 1;
        printf("BENCH BEGIN casim on ESP32-S3 at %d MHz, %d reps, arena %u\n", CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ, REPS,
               bench_arena);
        printf("%-26s %2s %5s %8s %8s %6s %6s %5s %s\n", "case", "op", "chars", "us_min", "us_med", "arena", "stack",
               "out", "host");   /* out: the text's bytes, or -status */
        for (int i = 0; i < case_count; i++) {
            const bench_case *k = &cases[i];
            pass &= res[i].ok;
            printf("%-26s %2c %5d %8lld %8lld %6u %6u %5d %s\n", k->name, "dsecuvifnqgkrtlmx"[k->op], k->chars,
                   (long long)res[i].us_min,
                   (long long)res[i].us_med, (unsigned)res[i].arena, res[i].stack,
                   k->status ? -k->status : (int)strlen(k->want),
                   res[i].ok ? "same" : "DIFFERENT");
        }
        {
            int n = 0, worst = -1;
            unsigned smax = 0;
            printf("STEPS %-20s %5s %8s %8s %6s %s\n", "case", "pages", "page_max", "last_med", "stack", "last");
            for (int i = 0; i < case_count; i++) {
                if (!pg[i].count) continue;
                n++;
                pass &= pg[i].ok;
                if (worst < 0 || pg[i].us_max > pg[worst].us_max) worst = i;
                if (pg[i].stack > smax) smax = pg[i].stack;
                printf("STEPS %-20s %5d %8lld %8lld %6u %s\n", cases[i].name, pg[i].count, (long long)pg[i].us_max,
                       (long long)pg[i].us_med, pg[i].stack, pg[i].ok ? "same" : "DIFFERENT");
            }
            if (worst >= 0)
                printf("steps: %d derivatives, integrals, solves, partial fractions and eigenvectors paged; the slowest page %lld us (%s), the deepest page stack %u\n", n,
                       (long long)pg[worst].us_max, cases[worst].name, smax);
        }
        {
            unsigned worst = 0;
            int wi = 0;
            for (int i = 0; i < case_count; i++) {
                if (res[i].stack > worst) worst = res[i].stack, wi = i;
                if (pg[i].count && pg[i].stack > worst) worst = pg[i].stack, wi = i;
            }
            unsigned allow = irq_excess > 2 * IRQ_FRAME ? irq_excess : 2 * IRQ_FRAME;
            printf("interrupts: unmasked readings exceed masked ones by up to %u bytes (%s), %u readings of %u rows at %d "
                   "phases; one frame is %u\n", irq_excess, irq_where, irq_readings, irq_rows, IRQ_PHASES, IRQ_FRAME);
            printf("stack budget: worst %u masked (%s) + interrupts %u (2 frames, or the excess if larger) = %u of %u, "
                   "leaving %d (floor %u)\n", worst, cases[wi].name, allow, worst + allow, STACK_BUDGET,
                   (int)STACK_BUDGET - (int)(worst + allow), STACK_FLOOR);
            if (worst + allow + STACK_FLOOR > STACK_BUDGET || irq_rows == 0) pass = 0;
        }
        printf("stack: %u of %u bytes never touched by the bench task; an idle worker takes %u (8 samples, %u to "
               "%u); a case's stack is its worker's use less %u\n",
               stack_free, (unsigned)STACK, stack_base, stack_base, base_max, stack_base);
        printf(pass ? "DEVICE PASS\n" : "DEVICE FAIL\n");
        printf("DEVICE DONE\n");
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}

/* a bench that can't start says so the way a report does, in a block that repeats, so a reader that attaches late
   (device_capture.py waits for BENCH BEGIN) sees it: a line printed once at boot was lost (1,290 cases, room for 1,280) */
static void start_fail(const char *why)
{
    for (;;) {
        printf("BENCH BEGIN casim on ESP32-S3: not started\nDEVICE FAIL: %s\nDEVICE DONE\n", why);
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}

void app_main(void)
{
    char why[64];
    vTaskDelay(pdMS_TO_TICKS(1500));
    if (case_count > (int)(sizeof res / sizeof res[0])) {
        snprintf(why, sizeof why, "%d cases, room for %d", case_count, (int)(sizeof res / sizeof res[0]));
        start_fail(why);
    }
    if (xTaskCreate(bench_task, "casim_bench", STACK, NULL, 5, NULL) != pdPASS) start_fail("no task");
}
