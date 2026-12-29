/* Casimir (casim): units CAS 001 (the derivative) and CAS 002 (simplify, to a canonical form).
 * docs/canonical-form.md is the contract this file implements; in brief:
 *
 * - parse: an iterative operator-precedence parser over the core's equation grammar (core/eqn.h's
 *   grammar comment, core/eqn.c read as the spec), failing where and as the core's check-only pass
 *   fails. Its stacks live at the top of the arena, so its C stack does not grow with nesting.
 * - canon: the raw tree to the canonical one, bottom-up; chains of one operator are walked in a loop.
 * - numbers: exact rationals p/q on the core's decimal128 (abn), reduced by Euclid's algorithm (Knuth,
 *   TAOCP vol. 2, 4.5.2); nothing through binary floating point.
 * - derive: the standard rules (Wikipedia "Differentiation rules", "Differentiation of trigonometric
 *   functions") on the canonical tree, built through the canonical constructors.
 * - print: back to the core's grammar, readable, and read back to the same canonical tree.
 * All memory is the caller's arena: 8-byte nodes with 16-bit references (offsets in 8-byte units).
 * A function marked noinline without a word of its own (CAS 074): its copies in its callers cost more flash than the calls.
 * cold there: compiled for size, as it runs seldom or its time isn't in arithmetic.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "abn.h"
#include "casim.h"

/* ---- nodes ---- */

enum {
    /* canonical (VAR and PI are raw too) */
    K_NUM, K_VAR, K_PI, K_FN, K_POW, K_MUL, K_ADD, K_EQ, K_LIT,
    K_ONAME,                    /* an opaque name (CAS 003): id its NAMES index, or (i) and (j) */
    K_OFN,                      /* an opaque function: id its NAMES index, or ! ; a, b its arguments */
    /* raw only */
    K_NEG, K_BADD, K_BSUB, K_BMUL, K_BDIV, K_BPOW, K_RFN, K_REQ, K_BAD,
    K_GROUP,                    /* a chain in written parentheses: a chain's walk stops there */
    K_ROFN,                     /* an opaque function as parsed */
    K_FWD,                      /* a node moved by compact(): a is where it went */
    K_RVEC                      /* CAS 052: [..] as the matrix call parses it, n operands in the list at a */
};

/* The ids of the opaque kinds that are not NAMES entries. */
#define ID_FACT 255             /* postfix ! (an opaque function of one argument) */
#define ID_IND_I 254            /* the indirect (i) and (j) (opaque names) */
#define ID_IND_J 253
#define M_OPAQUE 128            /* an M_FN opener's fn at or past this: an opaque name, fn - M_OPAQUE */

/* The functions casim knows (SGN only appears in a derivative). */
enum {
    F_SQ, F_SQRT, F_INV, F_LN, F_LOG, F_EXP, F_ALOG, F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SINH,
    F_COSH, F_TANH, F_ASINH, F_ACOSH, F_ATANH, F_ABS, F_SGN, F_REFUSED,
    F_MDET = 100, F_MTP,         /* CAS 052: the matrix call's names, read only there */
    F_MINV, F_MRANK, F_MRREF, F_MNORM, F_MEIG, F_MEVEC,     /* CAS 053 (A227); CAS 054's NORM (A233); CAS 055's (A236); CAS 056's (A285) */
    F_MLSOLVE, F_MDOT, F_MCROSS, F_MPROJ,   /* the names with two: LINSOLVE, and CAS 054's */
    F_MNEG                      /* and its negation, as mat_un's op */
};

static const char *const FNAME[] = {
    "SQ", "SQRT", "INV", "LN", "LOG", "EXP", "ALOG", "SIN", "COS", "TAN", "ASIN", "ACOS", "ATAN", "SINH",
    "COSH", "TANH", "ASINH", "ACOSH", "ATANH", "ABS", "SGN",
};

typedef uint16_t ref;           /* an arena offset in 8-byte units; 0 is none */

typedef struct {
    uint8_t kind;
    uint8_t id;                 /* K_FN, K_RFN: the function; K_VAR: 0-25 for A-Z, 26 for i */
    uint16_t n;                 /* K_ADD, K_MUL: operands; K_LIT: the text's length */
    ref a, b;                   /* operands; K_ADD, K_MUL: a is the operand list; K_NUM: a is the rational;
                                   K_LIT: a is the text's byte offset */
} node;

typedef struct {
    int64_t p, q;               /* p/q: see "rationals, exactly" */
} rat;

/* Every name of the core's grammar (core/eqn.c's table; args as there: 1 and 2 take that many, 0 none),
   so a name outside casim's set is parsed as the core parses it, then refused. */
typedef struct {
    const char *name;
    uint8_t args;
    uint8_t fn;
} name_t;

static const name_t NAMES[] = {
    {"LN", 1, F_LN}, {"LOG", 1, F_LOG}, {"EXP", 1, F_EXP}, {"ALOG", 1, F_ALOG}, {"SQ", 1, F_SQ},
    {"SQRT", 1, F_SQRT}, {"INV", 1, F_INV}, {"IP", 1, F_REFUSED}, {"FP", 1, F_REFUSED},
    {"RND", 1, F_REFUSED}, {"ABS", 1, F_ABS}, {"SGN", 1, F_REFUSED}, {"INTG", 1, F_REFUSED},
    {"IDIV", 2, F_REFUSED}, {"RMDR", 2, F_REFUSED}, {"SIN", 1, F_SIN}, {"COS", 1, F_COS}, {"TAN", 1, F_TAN},
    {"ASIN", 1, F_ASIN}, {"ACOS", 1, F_ACOS}, {"ATAN", 1, F_ATAN}, {"SINH", 1, F_SINH}, {"COSH", 1, F_COSH},
    {"TANH", 1, F_TANH}, {"ASINH", 1, F_ASINH}, {"ACOSH", 1, F_ACOSH}, {"ATANH", 1, F_ATANH},
    {"\xe2\x86\x92" "DEG", 1, F_REFUSED}, {"\xe2\x86\x92" "RAD", 1, F_REFUSED}, {"HMS\xe2\x86\x92", 1, F_REFUSED},
    {"\xe2\x86\x92" "HMS", 1, F_REFUSED}, {"%CHG", 2, F_REFUSED}, {"XROOT", 2, F_REFUSED},
    {"\xe2\x86\x92L", 1, F_REFUSED}, {"\xe2\x86\x92GAL", 1, F_REFUSED}, {"\xe2\x86\x92MILE", 1, F_REFUSED},
    {"\xe2\x86\x92KM", 1, F_REFUSED}, {"nCr", 2, F_REFUSED}, {"nPr", 2, F_REFUSED},
    {"\xe2\x86\x92KG", 1, F_REFUSED}, {"\xe2\x86\x92LB", 1, F_REFUSED}, {"\xe2\x86\x92\xc2\xb0" "C", 1, F_REFUSED},
    {"\xe2\x86\x92\xc2\xb0" "F", 1, F_REFUSED}, {"\xe2\x86\x92" "CM", 1, F_REFUSED},
    {"\xe2\x86\x92IN", 1, F_REFUSED}, {"SEED", 1, F_REFUSED}, {"ARG", 1, F_REFUSED}, {"RAND", 0, F_REFUSED},
    {"\xcf\x80", 0, F_REFUSED /* π: handled apart */}, {"sx", 0, F_REFUSED}, {"sy", 0, F_REFUSED},
    {"\xcf\x83x", 0, F_REFUSED}, {"\xcf\x83y", 0, F_REFUSED}, {"x\xcc\x84w", 0, F_REFUSED},
    {"x\xcc\x84", 0, F_REFUSED}, {"\xc8\xb3", 0, F_REFUSED}, {"x\xcc\x82", 1, F_REFUSED},
    {"\xc5\xb7", 1, F_REFUSED}, {"r", 0, F_REFUSED}, {"m", 0, F_REFUSED}, {"b", 0, F_REFUSED},
    {"n", 0, F_REFUSED}, {"\xce\xa3x\xc2\xb2", 0, F_REFUSED}, {"\xce\xa3y\xc2\xb2", 0, F_REFUSED},
    {"\xce\xa3xy", 0, F_REFUSED}, {"\xce\xa3x", 0, F_REFUSED}, {"\xce\xa3y", 0, F_REFUSED},
    {"REGX", 0, F_REFUSED}, {"REGY", 0, F_REFUSED}, {"REGZ", 0, F_REFUSED}, {"REGT", 0, F_REFUSED},
    {"AND", 2, F_REFUSED}, {"XOR", 2, F_REFUSED}, {"OR", 2, F_REFUSED}, {"NOT", 1, F_REFUSED},
    {"NAND", 2, F_REFUSED}, {"NOR", 2, F_REFUSED}, {"%", 2, F_REFUSED},
};
#define PI_UTF8 "\xcf\x80"
#define IND_I "\xe2\x92\xa4"    /* the indirect (i) and (j) glyphs, as core/eqn.c keeps them */
#define IND_J "\xe2\x92\xa5"
#define TIMES "\xc3\x97"
#define DIVIDE "\xc3\xb7"
#define MAT_DET "DET"             /* CAS 052: the names the matrix call reads (ask A225) */
#define MAT_TP "TRANSPOSE"
#define MAT_INV "INVERSE"           /* CAS 053 (ask A227) */
#define MAT_RANK "RANK"
#define MAT_RREF "RREF"
#define MAT_LSOLVE "LINSOLVE"
#define MAT_DOT "DOT"             /* CAS 054 (ask A233) */
#define MAT_CROSS "CROSS"
#define MAT_NORM "NORM"
#define MAT_PROJ "PROJ"
#define MAT_EIG "EIGENVALUES"     /* CAS 055 (ask A236) */
#define MAT_EVEC "EIGENVECTORS"    /* CAS 056 (ask A285) */

/* The constants the rules use, one node each per call. */
enum { C_M1, C_0, C_1, C_2, C_10, C_180, C_200, C_HALF, C_MHALF, C_M2, SMALL };

typedef struct {
    const char *s;
    casim_status st;            /* the first error */
    int errpos;                 /* SYNTAX: its character offset */
    const char *bad;            /* the first construct refused, in the text */
    int badlen;
    unsigned char *mem;
    size_t cap, used, top;      /* nodes grow up from used; the parser's stacks down from top */
    int var, angle;
    int depth;                  /* the recursive walks' nesting, bounded by CASIM_DEPTH_MAX */
    bool opaque;                /* the names derive refuses are opaque (every operation but derive) */
    bool own_text : 1;          /* the text is casim's own print (taylor's round trip, read with opaque names): an
                                   opaque SGN is the SGN derive writes */
    bool val0 : 1;              /* CAS 076: taylor of order 0, f's value at the point: 0^0 is 1 there */
    bool no_eq;                 /* an = is SYNTAX (subst's replacement is an expression) */
    bool rtl;                   /* the text is read as STU's (CAS 004, unit 031): ^ right to left, and a
                                   minus starting an exponent covers the chain after it */
    bool has_impure;            /* RAND or SEED occurs: impure subtrees exist (CAS 003, #4264 point 2) */
    bool starved;               /* the arena ran out (grab): integrate's walks keep NO_ROOM for it (review) */
    bool apart;                 /* something was left apart past 2^62 (numbers, or a run of like terms):
                                   until then no sum can merge once divided, and no term holds numbers */
    uint8_t nm;                 /* CAS 019's bits: NM_DEC, every number prints by CAS 002's rule (→DEC, rule 5's
                                   fallback; the angle's ANGLE_DEC carries it into nested calls); NM_PW, a number pw
                                   read was marked (rule 3: one mark for the list); NM_FOLD, fold folded a marked one */
    int rand_id, seed_id;       /* their NAMES indexes */
    const char *s2;             /* subst's replacement text (its literals have id 1) */
    int sub_var;                /* subst: the variable replaced, */
    union {
        int sub_count;          /* and how often; */
        int mat_angle;          /* CAS 055: the matrix call keeps its whole angle here for EIGENVALUES' solve (an
                                   argument moved do_matrix's frame, and a new field grows ctx on the S3). Shared because
                                   the two can't meet: sub_count's one increment is canon_var's, under c->sub_val;
                                   sub_val is set only by do_subst, do_defint, do_dtrig, taylor_zero and taylor_hole, on
                                   their own ops' ctx, while start() zeroes every ctx and the matrix call sets none; and
                                   do_solve, which mat_eig calls, builds a ctx of its own. A field that
                                   would share this storage must show the same, for every ctx it lives in (abacus
                                   #23602). */
    };
    ref sub_val;                /* its canonical replacement */
    ref small[SMALL], pi;
    bool mat;                   /* CAS 052: the matrix call: [..] is a row, DET( and TRANSPOSE( are names (here, in
                                   steps' padding: a field elsewhere grows ctx and moves eight frames on the S3) */
    bool steps;                 /* show steps: derive records each node's (before, after) as it returns */
    ref step_last;              /* the last step recorded; each links to the one before */
} ctx;

#define SPARE ((ref)1)          /* what an exhausted arena gives: a leaf that nothing writes */

static node *nd(const ctx *c, ref r)
{
    return (node *)(void *)(c->mem + (size_t)r * 8u);
}

static ref *list(const ctx *c, ref r)
{
    return (ref *)(void *)(c->mem + (size_t)r * 8u);
}

static rat *rt(const ctx *c, ref r)
{
    return (rat *)(void *)(c->mem + (size_t)r * 8u);
}

/* ---- the depth guard ---- */

/* Every structural walk (canonical form, derivative, comparison, printing) enters through enter(): past
   CASIM_DEPTH_MAX nested entries the call returns NO_ROOM (TOO_LONG before CAS 004). The limit was set on the S3 so
   that the deepest nesting known then stays within 12 KB with interrupts on top (unit CAS 002b; abacus's ruling, #4236).
   It is no bound: integ and its three helpers call each other uncounted, and lm_quot makes a level dearer. 16,512 B
   were read on the S3 (2026-12-29), so the documents advise a task of 20 KB. An interrupt's frame is 192 B
   on the S3, but readings with interrupts masked against unmasked showed up to 272 B more (#6319), so the allowance
   is two frames, 384 B, until that is explained (abacus #6321). The sum, product and power constructors
   are not counted: they recurse only one level on their own, and their depth is the walks' (counting them
   too made a nest of sums cost two units a level, against one for a nest of powers, at the same stack). */
/* scripts/frame-table.py's control plants a frame here (in do_poly); otherwise nothing */
#ifndef CASIM_FRAME_PLANT
#define CASIM_FRAME_PLANT
#endif

#ifndef CASIM_DEPTH_MAX
#define CASIM_DEPTH_MAX 44              /* 47 until CAS 010 (abacus #5634), 46 until rc5's allowance (#6321) */
#endif

static bool enter(ctx *c)
{
    if (c->depth >= CASIM_DEPTH_MAX) {
        if (c->st == CASIM_OK) c->st = CASIM_NO_ROOM;          /* the stack's bound (CAS 004: not TOO_LONG) */
        return false;
    }
    c->depth++;
    return true;
}

/* The guarded walks (each a wrapper of the body named with a trailing _). */
static int cmp(const ctx *c, ref a, ref b);
static ref canon(ctx *c, ref r);
static inline __attribute__((always_inline)) ref deriv(ctx *c, ref r);

/* ---- the arena ---- */

/* CAS 052's ASan run (scripts/matrix-asan.sh, abacus #22228): 8 poisoned bytes after each wide integer, so a write past
   one is seen; otherwise nothing */
#ifdef CASIM_WZ_REDZONE
#include <sanitizer/asan_interface.h>
#define WZ_RZ 8u
#define RZ_OPEN(p, n) ASAN_UNPOISON_MEMORY_REGION(p, n)
#define RZ_SHUT(p, n) ASAN_POISON_MEMORY_REGION(p, n)
#else
#define WZ_RZ 0u
#define RZ_OPEN(p, n) ((void)0)
#define RZ_SHUT(p, n) ((void)0)
#endif

static ref grab(ctx *c, size_t bytes)
{
    size_t need = (bytes + 7u) & ~(size_t)7u;
    ref r;
    if (need == 0) need = 8;
    if (c->st == CASIM_OK && c->used + need > c->top) c->st = CASIM_NO_ROOM, c->starved = true;   /* the arena */
    if (c->st != CASIM_OK) return 0;
    r = (ref)(c->used / 8u);
    RZ_OPEN(c->mem + c->used, need);
    memset(c->mem + c->used, 0, need);
    c->used += need;
    return r;
}

/* bytes the arena holds already, where grab would put them next: their ref, the bytes kept (show steps reads what
   do_solve left in the arena, at the places it grabbed them) */
static ref held(ctx *c, size_t bytes)
{
    size_t need = (bytes + 7u) & ~(size_t)7u;
    ref r;
    if (c->st == CASIM_OK && c->used + need > c->top) c->st = CASIM_NO_ROOM;
    if (c->st != CASIM_OK) return 0;
    r = (ref)(c->used / 8u);
    c->used += need;
    return r;
}

static ref mk(ctx *c, int kind, ref a, ref b)
{
    ref r = grab(c, sizeof(node));
    node *n;
    if (!r) return SPARE;
    n = nd(c, r);
    n->kind = (uint8_t)kind;
    n->a = a;
    n->b = b;
    return r;
}

static ref leaf(ctx *c, int kind, int id)
{
    ref r = mk(c, kind, 0, 0);
    if (r != SPARE) nd(c, r)->id = (uint8_t)id;
    return r;
}

/* ---- rationals, exactly ---- */

/* p/q with q > 0 and gcd(p, q) = 1, |p| and q below 2^62: 64-bit integers, every operation checked for
   overflow. A result that would not fit is not folded, and its operands stay as they are. (The core's
   decimal128 did this exactly too, at 15 to 45 times the S3's time: measured, CAS 002.) */
#define RAT_MAX ((int64_t)1 << 62)

static bool fits(int64_t v)
{
    return v > -RAT_MAX && v < RAT_MAX;
}

static bool mul64(int64_t *r, int64_t a, int64_t b)
{
    return !__builtin_mul_overflow(a, b, r) && fits(*r);
}

static bool add64(int64_t *r, int64_t a, int64_t b)
{
    return !__builtin_add_overflow(a, b, r) && fits(*r);
}

/* gcd(|a|, |b|) by Euclid's algorithm. */
static int64_t gcd64(int64_t a, int64_t b)
{
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) {
        int64_t r = a % b;
        a = b;
        b = r;
    }
    return a;
}

/* p/q reduced, q made positive; false when q is 0 or a part does not fit. */
static bool rat_make(rat *r, int64_t p, int64_t q)
{
    int64_t g;
    if (q == 0 || !fits(p) || !fits(q)) return false;
    if (q < 0) p = -p, q = -q;
    g = p == 0 ? q : gcd64(p, q);
    r->p = p / g;
    r->q = q / g;
    return true;
}

static void rat_int(rat *r, int k)
{
    r->p = k;
    r->q = 1;
}

static bool rat_add(rat *r, const rat *x, const rat *y)
{
    int64_t g, a, b, p, q;
    if (x->q == 1 && y->q == 1) {
        /* whole numbers: no division (a 64-bit division is a library call on the S3) */
        if (!add64(&p, x->p, y->p) || !fits(p)) return false;
        r->p = p, r->q = 1;
        return true;
    }
    g = gcd64(x->q, y->q);
    return mul64(&a, x->p, y->q / g) && mul64(&b, y->p, x->q / g) && add64(&p, a, b) &&
           mul64(&q, x->q / g, y->q) && rat_make(r, p, q);
}

static bool rat_mul(rat *r, const rat *x, const rat *y)
{
    int64_t g1, g2, p, q;
    if (x->p == 0 || y->p == 0) {
        rat_int(r, 0);
        return true;
    }
    g1 = gcd64(x->p, y->q);
    g2 = gcd64(y->p, x->q);
    return mul64(&p, x->p / g1, y->p / g2) && mul64(&q, x->q / g2, y->q / g1) && rat_make(r, p, q);
}

/* x^k for a whole k, |k| <= 4096, by squaring. */
static bool rat_pow(rat *r, const rat *x, long k)
{
    rat acc, base = *x;
    if (k < -4096 || k > 4096) return false;
    if (k < 0) {
        if (!rat_make(&base, x->q, x->p)) return false;
        k = -k;
    }
    rat_int(&acc, 1);
    while (k) {
        if ((k & 1) && !rat_mul(&acc, &acc, &base)) return false;
        k >>= 1;
        if (k && !rat_mul(&base, &base, &base)) return false;
    }
    *r = acc;
    return true;
}

static bool rat_is(const rat *x, int p, int q)
{
    return x->p == p && x->q == q;
}

/* x as a whole number k with |k| <= 4096. */
static bool rat_whole(const rat *x, long *k)
{
    if (x->q != 1 || x->p > 4096 || x->p < -4096) return false;
    *k = (long)x->p;
    return true;
}

/* a/b against c/d (b, d > 0), exactly, without a product that could overflow: the whole parts, then the
   remainders' reciprocals in reverse (the continued fractions' terms, one by one). */
static int frac_cmp(int64_t a, int64_t b, int64_t c, int64_t d)
{
    int sign = 1;
    if ((a < 0) != (c < 0)) return a < 0 ? -1 : 1;
    if (a < 0) a = -a, c = -c, sign = -1;
    for (;;) {
        int64_t qa = a / b, qc = c / d, ra = a % b, rc = c % d, t;
        if (qa != qc) return qa < qc ? -sign : sign;
        if (ra == 0 || rc == 0) return ra == rc ? 0 : ra == 0 ? -sign : sign;
        t = b, b = ra, a = t;           /* ra/b against rc/d is b/ra against d/rc, reversed */
        t = d, d = rc, c = t;
        sign = -sign;
    }
}

/* A total order: by value, ties (none: reduced forms are unique) on p then q. */
static int rat_cmp(const rat *x, const rat *y)
{
    int s;
    if (x->p == y->p && x->q == y->q) return 0;
    if (x->q == y->q) return x->p < y->p ? -1 : 1;     /* one denominator: by numerator, no division */
    if ((s = frac_cmp(x->p, x->q, y->p, y->q)) != 0) return s;
    return x->p != y->p ? (x->p < y->p ? -1 : 1) : (x->q < y->q ? -1 : 1);
}

static const int64_t POW10[19] = {
    1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000, 10000000000LL,
    100000000000LL, 1000000000000LL, 10000000000000LL, 100000000000000LL, 1000000000000000LL,
    10000000000000000LL, 100000000000000000LL, 1000000000000000000LL,
};

/* The rational of a decimal value of the core (a literal as the core reads it), when it fits. */
static bool rat_from_abn(rat *r, const abn *x)
{
    bool neg;
    char d[ABN_DIGITS + 2];
    int lead, nd_, e;
    int64_t m = 0;
    abn_digits(x, &neg, d, &lead);
    nd_ = (int)strlen(d);
    if (nd_ == 0) {
        rat_int(r, 0);
        return true;
    }
    for (int i = 0; i < nd_; i++)          /* as many digits as fit: the rule decimal_of prints by */
        if (!mul64(&m, m, 10) || !add64(&m, m, d[i] - '0')) return false;
    if (neg) m = -m;
    e = lead - nd_ + 1;
    if (e >= 0) return e <= 18 && mul64(&m, m, POW10[e]) && rat_make(r, m, 1);
    return -e <= 18 && rat_make(r, m, POW10[-e]);
}

/* ---- numbers as nodes ---- */

static ref num(ctx *c, const rat *v)
{
    ref r = grab(c, sizeof(rat));
    if (!r) return SPARE;
    *rt(c, r) = *v;
    return mk(c, K_NUM, r, 0);
}

static ref small(ctx *c, int k)
{
    static const int16_t P[SMALL] = {-1, 0, 1, 2, 10, 180, 200, 1, -1, -2};
    static const uint8_t Q[SMALL] = {1, 1, 1, 1, 1, 1, 1, 2, 2, 1};
    if (!c->small[k] || c->small[k] == SPARE) {
        rat v;
        rat_make(&v, P[k], Q[k]);
        c->small[k] = num(c, &v);
    }
    return c->small[k];
}

static bool is_num(const ctx *c, ref r)
{
    return r != SPARE && nd(c, r)->kind == K_NUM;
}

static const rat *val(const ctx *c, ref r)
{
    return rt(c, nd(c, r)->a);
}

/* CAS 019 rule 2: a number read from a typed decimal (or made from one, rule 3) carries a mark, K_NUM's id, which
   numbers don't otherwise use; set only when its node is made, so a shared node (small()'s, a compacted copy) is
   never marked after the fact. compare ignores it (rat_cmp): 0.5 and 1÷2 are one number to every rule. */
#define NUM_MARK 1
#define NM_DEC 1
#define NM_PW 2
#define NM_FOLD 4

/* CAS 019 rule 6: →DEC (and rule 5's fallback) rides in the angle every do_* takes and passes on (casim.h promises
   no globals): start() takes it out as NM_DEC. */
#define ANGLE_DEC CASIM_PRINT_DECIMAL
/* CAS 020: solve's complex roots ride in the angle only as far as solve's public paths, which hand them to do_solve as
   SF_CX; start() takes the bit out of every angle, so nothing inside casim inherits it (ir_hole's solve stays real). */
#define ANGLE_CX CASIM_COMPLEX
#define ANGLE_BITS (ANGLE_DEC | ANGLE_CX)
#define NM_CX 8                 /* solve: the complex roots too (SF_CX) */
#define SF_RTL 1                /* do_solve's flags: the text is STU's */
#define SF_CX 2                 /* and the complex roots are printed (CAS 020) */
#define SF_REL 4                /* CAS 050: a relation is read (solve's public paths) */
#define SF_STEP 8               /* and show steps asked: a relation is BAD_ARG (no page for it) */
/* CAS 050, solve's relation, in nm's high bits (REL(c)): 1, one of < > ≤ ≥ (<= >=) may be read in place of =; 2, the
   same for its steps, where one is BAD_ARG; once read, 4 + REL_GT for > and ≥ + REL_EQ for ≤ and ≥, REL_GT turned once
   clear negated f. In nm, not a field of its own: a new field grows ctx on the S3 and moves eight frames, and no_eq
   widened to a byte or a bit-field moves do_subst's on the host */
#define REL(c) ((c)->nm >> 4)
#define REL_SET(c, r) ((c)->nm = (uint8_t)(((c)->nm & 15) | (r) << 4))
#define REL_GT 1
#define REL_EQ 2

static bool marked(const ctx *c, ref r)
{
    return r && r != SPARE && nd(c, r)->kind == K_NUM && nd(c, r)->id != 0;
}

/* v as a number node, marked when m */
static ref numm(ctx *c, const rat *v, bool m)
{
    ref r = num(c, v);
    if (m && r != SPARE) nd(c, r)->id = NUM_MARK;
    return r;
}

/* CAS 019 rule 3: whether constant a (a number, or k×u) holds a marked number: a function's exact value from it is
   made from it */
static bool any_marked(const ctx *c, ref a)
{
    const node *x = nd(c, a);
    if (x->kind == K_MUL) return marked(c, list(c, x->a)[0]);
    return marked(c, a);
}

/* v, made from what pw read (rule 3: marked when anything in the list was) */
static ref pnum(ctx *c, const rat *v)
{
    return numm(c, v, (c->nm & NM_PW) != 0);
}

static bool is_k(const ctx *c, ref r, int p, int q)
{
    return is_num(c, r) && rat_is(val(c, r), p, q);
}

static bool num_negative(const ctx *c, ref r)
{
    return is_num(c, r) && val(c, r)->p < 0;
}

/* ---- the order (docs/canonical-form.md, "The order") ---- */

#define R_MUL 6                 /* a product's rank, which a monomial of several factors takes */

static int rank(const ctx *c, ref r)
{
    static const int8_t R[] = {[K_VAR] = 0, [K_PI] = 1, [K_ONAME] = 2, [K_FN] = 3, [K_OFN] = 4, [K_POW] = 5,
                               [K_MUL] = R_MUL, [K_ADD] = 7, [K_NUM] = 8, [K_LIT] = 9, [K_EQ] = 10};
    return r == SPARE ? 11 : R[nd(c, r)->kind];
}

static int cmp(const ctx *c, ref a, ref b);

static __attribute__((noinline)) int cmp_lists(const ctx *c, const ref *x, int nx, const ref *y, int ny)
{
    for (int i = 0; i < nx && i < ny; i++) {
        int s = cmp(c, x[i], y[i]);
        if (s) return s;
    }
    return nx - ny;
}

/* A literal's text: the main text, or subst's replacement when its id is 1. */
static const char *lit_text(const ctx *c, const node *x)
{
    return (x->id ? c->s2 : c->s) + x->a;
}

static int cmp_(const ctx *c, ref a, ref b)
{
    const node *x = nd(c, a), *y = nd(c, b);
    int s;
    if (a == b) return 0;
    if ((s = rank(c, a) - rank(c, b)) != 0 || a == SPARE || b == SPARE) return s;
    switch (x->kind) {
    case K_VAR: return x->id - y->id;
    case K_PI: return 0;
    case K_NUM: return rat_cmp(val(c, a), val(c, b));
    case K_LIT: {
        int m = x->n < y->n ? x->n : y->n;
        if ((s = memcmp(lit_text(c, x), lit_text(c, y), (size_t)m)) != 0) return s;
        return x->n - y->n;
    }
    case K_FN:
        if (x->id != y->id) return x->id - y->id;
        return cmp(c, x->a, y->a);
    case K_ONAME: return x->id - y->id;
    case K_OFN:
        if (x->id != y->id) return x->id - y->id;
        if ((s = cmp(c, x->a, y->a)) != 0 || (!x->b && !y->b)) return s;
        if (!x->b || !y->b) return x->b ? 1 : -1;
        return cmp(c, x->b, y->b);
    case K_POW:
    case K_EQ:
        if ((s = cmp(c, x->a, y->a)) != 0) return s;
        return cmp(c, x->b, y->b);
    default: return cmp_lists(c, list(c, x->a), x->n, list(c, y->a), y->n);
    }
}

static int cmp(const ctx *c, ref a, ref b)
{
    int r;
    if (!enter((ctx *)c)) return 0;     /* the context is never a const object: only this walk's view */
    r = cmp_(c, a, b);
    ((ctx *)c)->depth--;
    return r;
}

/* A factor as base^exponent (X is X^1). */
static ref base_of(const ctx *c, ref f)
{
    return nd(c, f)->kind == K_POW ? nd(c, f)->a : f;
}

static ref exp_of(ctx *c, ref f)
{
    return nd(c, f)->kind == K_POW ? nd(c, f)->b : small(c, C_1);
}

static int by_factor(ctx *c, ref a, ref b)
{
    int s;
    /* numbers after every other factor, together: a power of a number (SQRT(1.5)) sorts by its base's
       value, and would otherwise fall between them (fold reads the numbers as one run; pair test) */
    if (is_num(c, a) != is_num(c, b)) return is_num(c, a) ? 1 : -1;
    s = cmp(c, base_of(c, a), base_of(c, b));
    return s ? s : cmp(c, exp_of(c, a), exp_of(c, b));
}

/* A product's operand list has a coefficient when its first operand is its only number. (Numbers that
   could not be folded together stay apart, after the other factors; each is then a factor.) */
static __attribute__((noinline)) bool has_coef(const ctx *c, const ref *k, int n)
{
    return is_num(c, k[0]) && (n == 1 || !is_num(c, k[1]));
}

/* A term's monomial: its factors without the coefficient (one factor: the term itself). */
static const ref *mono(const ctx *c, const ref *t, int *n)
{
    const node *x = nd(c, *t);
    if (x->kind == K_MUL) {
        const ref *k = list(c, x->a);
        int skip = has_coef(c, k, x->n);
        *n = x->n - skip;
        return k + skip;
    }
    *n = 1;
    return t;
}

static int by_mono(ctx *c, ref a, ref b)
{
    int na, nb, s;
    const ref *x = mono(c, &a, &na), *y = mono(c, &b, &nb);
    if (na == 1 && nb == 1) return cmp(c, x[0], y[0]);
    if (na == 1) return (s = rank(c, x[0]) - R_MUL) != 0 ? s : -1;
    if (nb == 1) return (s = R_MUL - rank(c, y[0])) != 0 ? s : 1;
    return cmp_lists(c, x, na, y, nb);
}

/* Insertion sort (stable): the lists are short. */
static void sort(ctx *c, ref *k, int n, int (*by)(ctx *, ref, ref))
{
    for (int i = 1; i < n; i++) {
        ref x = k[i];
        int j = i;
        while (j > 0 && by(c, k[j - 1], x) > 0) {
            k[j] = k[j - 1];
            j--;
        }
        k[j] = x;
    }
}

/* ---- impurity (CAS 003, #4264 point 2) ---- */

/* Whether r holds RAND or SEED: a draw, or a change to the draws. An impure subtree is never merged,
   cancelled, folded, dropped or duplicated, never distributed over or expanded, and impure operands keep
   their order (after the pure ones). Free when the input has neither. */
static bool impure(const ctx *c, ref r);

static bool impure_(const ctx *c, ref r)
{
    const node *x = nd(c, r);
    switch (x->kind) {
    case K_ONAME: return x->id == c->rand_id;
    case K_OFN: return x->id == c->seed_id || impure(c, x->a) || (x->b && impure(c, x->b));
    case K_FN: return impure(c, x->a);
    case K_POW:
    case K_EQ: return impure(c, x->a) || impure(c, x->b);
    case K_ADD:
    case K_MUL:
        for (int i = 0; i < x->n; i++)
            if (impure(c, list(c, x->a)[i])) return true;
        return false;
    default: return false;
    }
}

static bool impure(const ctx *c, ref r)
{
    bool v;
    if (!c->has_impure || r == 0 || r == SPARE) return false;
    if (!enter((ctx *)c)) return false;
    v = impure_(c, r);
    ((ctx *)c)->depth--;
    return v;
}

/* Moves t[0..m)'s impure operands, in order, to a new list (*l, *n); returns the pure ones' count. */
static int split_impure(ctx *c, ref *t, int m, ref *l, int *n)
{
    int j = 0;
    *n = 0;
    *l = 0;
    if (!c->has_impure) return m;
    for (int i = 0; i < m; i++)
        if (impure(c, t[i])) {
            if (!*l && !(*l = grab(c, (size_t)m * sizeof(ref)))) return m;
            list(c, *l)[(*n)++] = t[i];
        } else t[j++] = t[i];
    return j;
}

/* ---- the canonical constructors ---- */

static ref add(ctx *c, const ref *in, int n);
static ref mul(ctx *c, const ref *in, int n);
static ref power(ctx *c, ref b, ref e);

static ref add2(ctx *c, ref a, ref b)
{
    ref k[2] = {a, b};
    return add(c, k, 2);
}

static ref mul2(ctx *c, ref a, ref b)
{
    ref k[2] = {a, b};
    return mul(c, k, 2);
}

static ref mul3(ctx *c, ref a, ref b, ref d)
{
    ref k[3] = {a, b, d};
    return mul(c, k, 3);
}

static ref neg(ctx *c, ref a)
{
    return mul2(c, small(c, C_M1), a);
}

static ref flat_node(ctx *c, int kind, ref l, int n)
{
    ref r = mk(c, kind, l, 0);
    if (r != SPARE) nd(c, r)->n = (uint16_t)n;
    return r;
}

/* A sum or product node over t[0..k), which sits one slot into the list l: moved to the list's start (a
   list is referenced by its 8-byte unit) instead of copied to a new one. */
static ref in_place(ctx *c, int kind, ref l, ref *t, int k)
{
    memmove(list(c, l), t, (size_t)k * sizeof(ref));
    return flat_node(c, kind, l, k);
}

/* A product from a coefficient and factors already canonical, sorted and merged. */
static ref mul_node(ctx *c, ref co, const ref *f, int n)
{
    int one = is_k(c, co, 1, 1), m = n + !one;
    ref l;
    if (n == 0) return co;
    if (one && n == 1) return f[0];
    if (!(l = grab(c, (size_t)m * sizeof(ref)))) return SPARE;
    if (!one) list(c, l)[0] = co;
    memcpy(list(c, l) + !one, f, (size_t)n * sizeof(ref));
    return flat_node(c, K_MUL, l, m);
}

/* The operands of in[0..n), with sums (or products) opened, into a new list; returns its length. The list
   starts one slot in: list(c, *l)[0] is free, for a product's coefficient (see mul_place). */
static int flatten(ctx *c, const ref *in, int n, int kind, ref *l)
{
    int m = 0, k = 0;
    ref *t;
    for (int i = 0; i < n; i++) m += nd(c, in[i])->kind == kind ? nd(c, in[i])->n : 1;
    if (!(*l = grab(c, (size_t)(m + 2) * sizeof(ref)))) return -1;
    t = list(c, *l) + 1;
    for (int i = 0; i < n; i++) {
        const node *x = nd(c, in[i]);
        if (x->kind == kind) {
            memcpy(t + k, list(c, x->a), (size_t)x->n * sizeof(ref));
            k += x->n;
        } else t[k++] = in[i];
    }
    return m;
}

/* A term's value in a sum: a number's own, else its coefficient (1 when it has none). */
static rat term_coef(ctx *c, ref t)
{
    const node *x = nd(c, t);
    rat k;
    if (is_num(c, t)) return *val(c, t);
    rat_int(&k, 1);
    if (x->kind == K_MUL && has_coef(c, list(c, x->a), x->n)) k = *val(c, list(c, x->a)[0]);
    return k;
}

/* CAS 019 rule 3: whether a term's value in a sum (term_coef's) is marked */
static __attribute__((noinline)) bool coef_mark(const ctx *c, ref t)
{
    const node *x = nd(c, t);
    if (is_num(c, t)) return marked(c, t);
    return x->kind == K_MUL && has_coef(c, list(c, x->a), x->n) && marked(c, list(c, x->a)[0]);
}

static int by_coef(ctx *c, ref a, ref b)
{
    rat x = term_coef(c, a), y = term_coef(c, b);
    return rat_cmp(&x, &y);
}

/* t[0..n), in order of value, added into *acc, one denominator at a time (the smallest first): within
   each, from the low end while its sum is above 0 and from the high end otherwise. So no partial sum of a
   denominator's terms is further from 0 than its largest term or its total, and terms that cancel exactly
   meet before anything else does (2E18÷7−2E18÷7+3E18). The order comes from the values alone: whether it
   fits does not depend on how the sum was written (3E18×X+3E18×X−3E18×X; third review, and its delta). */
static bool add_by_den(ctx *c, const ref *t, int n, rat *acc)
{
    int64_t q = 0;
    for (;;) {
        int64_t g = 0;
        int lo = 0, hi = n - 1;
        rat s;
        for (int i = 0; i < n; i++) {
            int64_t d = term_coef(c, t[i]).q;
            if (d > q && (g == 0 || d < g)) g = d;
        }
        if (g == 0) return true;
        q = g;
        rat_int(&s, 0);
        while (lo <= hi) {
            rat v;
            if (term_coef(c, t[lo]).q != q) lo++;
            else if (term_coef(c, t[hi]).q != q) hi--;
            else if (v = term_coef(c, t[s.p > 0 ? lo++ : hi--]), !rat_add(&s, &s, &v)) return false;
        }
        if (!rat_add(acc, acc, &s)) return false;
    }
}

/* t[0..n), in order of value, added into *acc: by denominator (add_by_den); when the denominators' totals
   do not fit together, all the terms at once, from the low end while the sum is above 0 and from the high
   end otherwise (2E18+1E18-4500000000000000001÷2: the third pass). Both orders come from the values alone,
   so whether a sum folds never depends on how it was written. */
static bool add_sorted(ctx *c, const ref *t, int n, rat *acc)
{
    rat a0 = *acc;
    int lo = 0, hi = n - 1;
    if (add_by_den(c, t, n, acc)) return true;
    *acc = a0;
    while (lo <= hi) {
        rat v = term_coef(c, t[acc->p > 0 ? lo++ : hi--]);
        if (!rat_add(acc, acc, &v)) return false;
    }
    return true;
}

/* Sorts t[0..m) with by, then folds its numbers into *v with f, all of them or none. by puts the numbers
   together, in order of value (both orders rank a number after every kind but a literal), so this works
   in place. When any step would not fit, every number stays, in order, the identities (1 in a product, 0
   in a sum) dropped: the result is deterministic, and simplifying it again changes nothing (two
   groupings of the same mathematics may still differ past 2^62: docs). Returns the new length. */
static int fold(ctx *c, ref *t, int m, rat *v, bool (*f)(rat *, const rat *, const rat *),
                int (*by)(ctx *, ref, ref))
{
    int first = 0, last, j;
    rat acc = *v;
    bool ok = true;
    sort(c, t, m, by);
    while (first < m && !is_num(c, t[first])) first++;
    last = first;
    while (last < m && is_num(c, t[last])) last++;
    c->nm &= (uint8_t)~NM_FOLD;                         /* CAS 019 rule 3: whether a number folded was marked */
    for (int i = first; i < last; i++)
        if (marked(c, t[i])) c->nm |= NM_FOLD;
    if (f == rat_add) ok = add_sorted(c, t + first, last - first, &acc);
    else
        for (int i = first; i < last && ok; i++) {
            rat r;
            if ((ok = f(&r, &acc, val(c, t[i])))) acc = r;
        }
    j = first;
    if (!ok) c->apart = true;
    if (ok) *v = acc;
    else if (f == rat_add) {
        for (int i = first; i < last; i++)
            if (!is_k(c, t[i], 0, 1)) t[j++] = t[i];
    } else {
        /* a product's numbers apart: one sign rule, so X-4E18×4E18 and -4E18×4E18+X agree: their absolute
           values in order, the 1s dropped, the product's sign on the first (second review) */
        int neg_ = 0;
        for (int i = first; i < last; i++) {
            rat a = *val(c, t[i]);
            if (a.p < 0) neg_ ^= 1, a.p = -a.p;
            if (!rat_is(&a, 1, 1)) t[j++] = a.p == val(c, t[i])->p ? t[i] : numm(c, &a, marked(c, t[i]));
        }
        sort(c, t + first, j - first, by);
        if (neg_ && j > first) {
            rat a = *val(c, t[first]);
            a.p = -a.p;
            t[first] = numm(c, &a, marked(c, t[first]));
        }
    }
    for (int i = last; i < m; i++) t[j++] = t[i];         /* literals, after the numbers */
    return j;
}

/* A coefficient k (not 0) times a monomial's factors f: one product node, or through mul() when numbers
   were kept apart in the monomial, so the coefficient joins them (second review). */
static ref term_of(ctx *c, const rat *k, bool km, const ref *f, int nf)
{
    ref ml;
    bool nums = false;
    for (int q = 0; q < nf; q++) nums |= is_num(c, f[q]);
    if (!nums) return mul_node(c, numm(c, k, km), f, nf);
    if (!(ml = grab(c, (size_t)(nf + 1) * sizeof(ref)))) return SPARE;
    list(c, ml)[0] = numm(c, k, km);
    memcpy(list(c, ml) + 1, f, (size_t)nf * sizeof(ref));
    return mul(c, list(c, ml), nf + 1);
}

/* cas-pi-form: the logs of positive numbers in a sum combine. Terms k×LN(a) whose coefficients share one denominator
   are one log, the coefficients' gcd g outside: Σ k×LN(a) = g×LN(Π a^(k/g)) (2×LN(2)+2×LN(3) is 2×LN(6)); LOG
   likewise. LN(1÷m) is -LN(m), LOG(10^j) is j. Numbers only, never a letter (LN(X)+LN(Y) would change the domain). */

/* the gcd of two rationals >= 0, gcd(p1, p2) ÷ lcm(q1, q2); gcd(0, y) = y */
static __attribute__((noinline)) bool rat_gcd(rat *r, const rat *x, const rat *y)
{
    int64_t gq, l;
    if (x->p == 0) return *r = *y, true;
    gq = gcd64(x->q, y->q);
    if (!mul64(&l, x->q / gq, y->q)) return false;
    return rat_make(r, gcd64(x->p, y->p), l);
}

/* t as k×LN(a) or k×LOG(a), a a positive number: the function (k and a set), or -1 */
static __attribute__((noinline)) int log_term(const ctx *c, ref t, rat *k, rat *a)
{
    const node *x = nd(c, t);
    ref f = t;
    rat_int(k, 1);
    if (x->kind == K_MUL) {
        if (x->n != 2 || !is_num(c, list(c, x->a)[0])) return -1;
        *k = *val(c, list(c, x->a)[0]);
        f = list(c, x->a)[1];
    }
    x = nd(c, f);
    if (x->kind != K_FN || (x->id != F_LN && x->id != F_LOG) || !is_num(c, x->a) || val(c, x->a)->p <= 0) return -1;
    *a = *val(c, x->a);
    return x->id;
}

/* whether t is a log of function f whose coefficient has denominator den (one group: k and a set) */
static bool in_group(const ctx *c, ref t, int f, int64_t den, rat *k, rat *a)
{
    return log_term(c, t, k, a) == f && k->q == den;
}

/* whether n > 0 is 10^j, j >= 0 */
static __attribute__((noinline)) bool pow10_of(int64_t n, long *j)
{
    *j = 0;
    while (n > 1 && n % 10 == 0) n /= 10, ++*j;
    return n == 1;
}

/* f(q), q > 0, in its form: 0 for q = 1, j for LOG(10^j) (and 10^-j), -f(m) for q = 1÷m, else f(q) */
static __attribute__((noinline)) ref log_of(ctx *c, int f, const rat *q, bool lm)
{
    rat m = *q;
    long j;
    bool neg_ = false;
    ref r;
    if (rat_is(q, 1, 1)) return small(c, C_0);
    if (f == F_LOG && ((q->q == 1 && pow10_of(q->p, &j)) || (q->p == 1 && pow10_of(q->q, &j)))) {
        rat_int(&m, (int)(q->q == 1 ? j : -j));
        return numm(c, &m, lm);
    }
    if (q->p == 1) rat_int(&m, 1), m.p = q->q, neg_ = true;
    r = mk(c, K_FN, numm(c, &m, lm), 0);
    if (r == SPARE) return SPARE;
    nd(c, r)->id = (uint8_t)f;
    return neg_ ? mul_node(c, small(c, C_M1), &r, 1) : r;
}

/* A sum's logs, t[0..*k): two or more of one function whose coefficients share a denominator become one term.
   Returns whether t changed (one group a call; the caller runs the sum's steps again). Past 2^62 a group stays. */
static __attribute__((noinline, cold)) bool combine_logs(ctx *c, ref *t, int *k)
{
    for (int f = F_LN; f <= F_LOG; f++)
        for (int i = 0; i < *k; i++) {
            rat ki, ai, kj, aj, g, q, x;
            int n = 0, w = 0;
            ref r;
            bool gm;
            if (log_term(c, t[i], &ki, &ai) != f) continue;
            rat_int(&g, 0);
            for (int j = i; j < *k; j++)
                if (in_group(c, t[j], f, ki.q, &kj, &aj)) {
                    if (kj.p < 0) kj.p = -kj.p;
                    if (!rat_gcd(&g, &g, &kj)) return false;
                    n++;
                }
            if (n < 2) continue;
            rat_int(&q, 1);
            gm = false;
            for (int j = i; j < *k; j++)
                if (in_group(c, t[j], f, ki.q, &kj, &aj)) {
                    rat inv, e, p;
                    long wh;
                    ref lf = nd(c, t[j])->kind == K_MUL ? list(c, nd(c, t[j])->a)[1] : t[j];
                    gm |= coef_mark(c, t[j]) || marked(c, nd(c, lf)->a);    /* CAS 019 rule 3: the group's marks */
                    if (!rat_make(&inv, g.q, g.p) || !rat_mul(&e, &kj, &inv) || !rat_whole(&e, &wh) ||
                        !rat_pow(&p, &aj, wh) || !rat_mul(&q, &q, &p))
                        return false;
                }
            if ((r = log_of(c, f, &q, gm)) == SPARE) return false;
            if (is_num(c, r)) {
                if (!rat_mul(&x, val(c, r), &g)) return false;
                r = numm(c, &x, gm);
            } else if (!rat_is(&g, 1, 1))
                r = mul2(c, numm(c, &g, gm), r);
            for (int j = 0; j < *k; j++)
                if (j < i || !in_group(c, t[j], f, ki.q, &kj, &aj)) t[w++] = t[j];
            if (!is_k(c, r, 0, 1)) t[w++] = r;
            *k = w;
            return true;
        }
    return false;
}

/* A sum (docs: flattened, sorted by monomial, like terms collected, the constant last). */
static ref add(ctx *c, const ref *in, int n)
{
    ref l, *t, il;
    rat sum;
    int m, k = 0, ni;
    bool resort = false, sm = false;
    if (c->st != CASIM_OK) return SPARE;
    if ((m = flatten(c, in, n, K_ADD, &l)) < 0) return SPARE;
    t = list(c, l) + 1;
    m = split_impure(c, t, m, &il, &ni);
    rat_int(&sum, 0);
again:
    m = fold(c, t, m, &sum, rat_add, by_mono);
    sm |= (c->nm & NM_FOLD) != 0;
    for (int i = 0; i < m;) {
        int j = i + 1;
        rat s2;
        bool ok = true, rm;
        const ref *f;
        int nf;
        if (!is_num(c, t[i]))
            while (j < m && !is_num(c, t[j]) && by_mono(c, t[i], t[j]) == 0) j++;
        if (j - i == 1) {
            t[k++] = t[i++];
            continue;
        }
        /* a run of like terms: their coefficients added, one term built (all of them, or the run is left
           in order of value when the sum would not fit); one node for the run, not one for each pair */
        rat_int(&s2, 0);
        sort(c, t + i, j - i, by_coef);
        ok = add_sorted(c, t + i, j - i, &s2);
        if (!ok) {
            c->apart = true;
            while (i < j) t[k++] = t[i++];
            continue;
        }
        f = mono(c, &t[i], &nf);
        rm = false;                                         /* CAS 019 rule 3: the run's coefficients' marks */
        for (int q = i; q < j; q++) rm |= coef_mark(c, t[q]);
        i = j;
        if (rat_is(&s2, 0, 1)) continue;
        for (int q = 0; q < nf; q++) resort |= is_num(c, f[q]);
        t[k++] = term_of(c, &s2, rm, f, nf);
    }
    if (resort) {
        /* a run whose numbers stay apart: its coefficient joined them, so its monomial changed and it
           sorts elsewhere, maybe beside a like term (third pass). Again: each pass merged a run, so fewer
           terms each time. */
        m = k, k = 0, resort = false;
        goto again;
    }
    if (combine_logs(c, t, &k)) {
        /* a group of logs is one term: it sorts elsewhere, may be a number (LOG(10)) or like another term. Each
           call leaves fewer logs, so this ends. */
        m = k, k = 0;
        goto again;
    }
    if (!rat_is(&sum, 0, 1)) t[k++] = numm(c, &sum, sm);
    for (int i = 0; i < ni; i++) t[k++] = list(c, il)[i];   /* impure terms, in order, last */
    if (k == 0) return small(c, C_0);
    if (k == 1) return t[0];
    list(c, l)[0] = 0;
    return in_place(c, K_ADD, l, t, k);
}

/* A sum's content: its first term's coefficient (the constant is last, so the first term has a
   monomial). When any term holds numbers kept apart (past 2^62), only a sign: dividing such a term by more
   and multiplying it back would not meet again, and each pass would add numbers (delta review); by −1 it
   meets exactly, so −(S)÷Z reads back as written (third pass). The sign must flip exactly when the sum is
   negated, or each pass divides by −1 again: it is the sign of the largest coefficient among the first
   plain terms (no numbers apart; their monomial). Negating a term with numbers apart moves its sign onto
   them and so moves the term in the order, and like terms left apart are in order of value, which negating
   reverses; but the plain monomials keep their order, and two like terms of one size and opposite signs
   would have cancelled. With no plain term, 1. */
static rat content(ctx *c, ref s)
{
    ref t0 = list(c, nd(c, s)->a)[0];
    rat k;
    rat_int(&k, 1);
    for (int i = 0; c->apart && i < nd(c, s)->n; i++) {
        int nf;
        ref t = list(c, nd(c, s)->a)[i];
        const ref *f = is_num(c, t) ? NULL : mono(c, &t, &nf);
        for (int q = 0; f && q < nf; q++)
            if (is_num(c, f[q])) {
                ref first = 0;
                rat big;
                rat_int(&big, 0);
                for (int j = 0; j < nd(c, s)->n; j++) {
                    ref u = list(c, nd(c, s)->a)[j];
                    const ref *g = is_num(c, u) ? NULL : mono(c, &u, &nf);
                    bool plain = g != NULL;
                    rat v, a;
                    for (int r = 0; g && r < nf; r++) plain &= !is_num(c, g[r]);
                    if (!plain || (first && by_mono(c, first, u) != 0)) continue;
                    first = u;
                    v = term_coef(c, u), a = v;
                    a.p = a.p < 0 ? -a.p : a.p;
                    if (frac_cmp(a.p, a.q, big.p < 0 ? -big.p : big.p, big.q) > 0) big = v;
                }
                if (big.p < 0) rat_int(&k, -1);
                return k;
            }
    }
    if (nd(c, t0)->kind == K_MUL && has_coef(c, list(c, nd(c, t0)->a), nd(c, t0)->n))
        k = *val(c, list(c, nd(c, t0)->a)[0]);
    return k;
}

/* CAS 019 rule 3: a run of like factors' base, marked when any of theirs is (a number base: 0.5^X×(1÷2)^Y) */
static __attribute__((noinline)) ref run_base(ctx *c, const ref *t, int n)
{
    ref b = base_of(c, t[0]);
    for (int q = 1; q < n; q++)
        if (is_num(c, b) && !marked(c, b) && marked(c, base_of(c, t[q]))) return numm(c, val(c, b), true);
    return b;
}

/* CAS 019 rule 3: whether content k of sum s is its first term's marked coefficient (a sign alone is not) */
static __attribute__((noinline)) bool content_mark(ctx *c, ref s, const rat *k)
{
    ref t0 = list(c, nd(c, s)->a)[0];
    rat v = term_coef(c, t0);
    return coef_mark(c, t0) && rat_cmp(k, &v) == 0;
}

/* The sum s with every term divided by k (k not 0); 0 when a quotient would not fit. Built through add():
   a run of like terms left apart because its sum did not fit may fit once divided, and a negative k
   reverses the order of value (delta review), so the result may merge, or not be a sum at all. */
static ref sum_div(ctx *c, ref s, const rat *k, bool km)
{
    int n = nd(c, s)->n;
    rat inv, q;
    ref l;
    if (!rat_make(&inv, k->q, k->p) || !(l = grab(c, (size_t)n * sizeof(ref)))) return 0;
    for (int i = 0; i < n; i++) {
        ref t = list(c, nd(c, s)->a)[i], r;
        if (is_num(c, t)) {
            if (!rat_mul(&q, val(c, t), &inv)) return 0;
            r = numm(c, &q, km || marked(c, t));
        } else {
            int nf;
            const ref *f = mono(c, &t, &nf);
            rat ct;
            rat_int(&ct, 1);
            if (nd(c, t)->kind == K_MUL && has_coef(c, list(c, nd(c, t)->a), nd(c, t)->n))
                ct = *val(c, list(c, nd(c, t)->a)[0]);
            if (!rat_mul(&q, &ct, &inv)) return 0;
            r = term_of(c, &q, km || coef_mark(c, t), f, nf);  /* numbers apart in f: the sign joins them */
        }
        list(c, l)[i] = r;
    }
    return c->apart ? add(c, list(c, l), n) : flat_node(c, K_ADD, l, n);   /* nothing apart: nothing merges */
}

/* mul's sum factor *f made primitive, its content multiplied into *cv: 0 when nothing changed, else 1, | 2 when the
   content was marked (CAS 019 rule 3), | 4 when it merged or isn't primitive yet (the steps again); -1 out of room.
   Out of line: its rationals stay off mul's recursive frame. */
static __attribute__((noinline)) int prim_factor(ctx *c, ref *f, rat *cv)
{
    rat k, ck;
    ref p;
    bool km;
    if (nd(c, *f)->kind != K_ADD) return 0;
    k = content(c, *f);
    if (rat_is(&k, 1, 1) || !rat_mul(&ck, cv, &k)) return 0;
    km = content_mark(c, *f, &k);
    if ((p = sum_div(c, *f, &k, km)) == 0) return 0;
    if (p == SPARE) return -1;
    *f = p, *cv = ck;
    if (nd(c, p)->kind != K_ADD || (k = content(c, p), !rat_is(&k, 1, 1))) return 1 | (km ? 2 : 0) | 4;     /* it merged */
    return 1 | (km ? 2 : 0);
}

/* A product (docs: flattened, coefficient first, factors sorted by base, like factors combined; a sum
   that is a factor is made primitive, its first coefficient 1, the content moved to the coefficient; a
   number times a single sum distributed). */
static ref mul(ctx *c, const ref *in, int n)
{
    ref l, *t, co, reuse = 0, il = 0;
    rat cv;
    int m = 0, ni = 0;
    bool cm = false;                    /* CAS 019 rule 3: cv's mark */
    if (c->st != CASIM_OK) return SPARE;
    rat_int(&cv, 1);
    for (int i = 0; i < n; i++) {
        /* the coefficient's node, when an operand already holds that number (no new 40 bytes) */
        const node *x = nd(c, in[i]);
        if (is_num(c, in[i])) reuse = in[i];
        else if (x->kind == K_MUL && is_num(c, list(c, x->a)[0])) reuse = list(c, x->a)[0];
    }
    for (int pass = 0; pass < 64; pass++) {
        bool again = false;
        int k = 0;
        if ((m = flatten(c, in, n, K_MUL, &l)) < 0) return SPARE;
        t = list(c, l) + 1;
        if (pass == 0) m = split_impure(c, t, m, &il, &ni);     /* impure factors: apart, in order */
        if (!rat_is(&cv, 1, 1)) t[m++] = numm(c, &cv, cm), rat_int(&cv, 1), cm = false;   /* the last pass's coefficient */
        for (int i = 0; i < m; i++)
            if (is_k(c, t[i], 0, 1))                                  /* 0×u is 0: but a draw stays */
                return ni ? mul_node(c, small(c, C_0), list(c, il), ni) : small(c, C_0);
        m = fold(c, t, m, &cv, rat_mul, by_factor);
        cm |= (c->nm & NM_FOLD) != 0;
        if (rat_is(&cv, 0, 1)) return ni ? mul_node(c, small(c, C_0), list(c, il), ni) : small(c, C_0);
        for (int i = 0; i < m; i++) {
            /* a sum as a factor: primitive, so 2×(X+1) and (2×X+2) are one product */
            int r = prim_factor(c, &t[i], &cv);
            if (r < 0) return SPARE;
            cm |= (r & 2) != 0;
            again |= (r & 4) != 0;
        }
        sort(c, t, m, by_factor);
        for (int i = 0; i < m;) {
            int j = i + 1;
            if (!is_num(c, t[i]))
                while (j < m && !is_num(c, t[j]) && cmp(c, base_of(c, t[i]), base_of(c, t[j])) == 0) j++;
            if (j - i == 1) {
                t[k++] = t[i++];
                continue;
            }
            {
                /* a run of like factors: one base, all the exponents added at once; a number base keeps the run's
                   marks (CAS 019 rule 3: 0.5^X×(1÷2)^Y is 0.5^(X+Y)) */
                ref el = grab(c, (size_t)(j - i) * sizeof(ref)), f;
                if (!el) return SPARE;
                for (int q = i; q < j; q++) list(c, el)[q - i] = exp_of(c, t[q]);
                f = power(c, run_base(c, t + i, j - i), add(c, list(c, el), j - i));
                i = j;
                again = true;       /* a merge can make a number, a product, a power of another base, a
                                       sum not yet primitive: each needs the steps again */
                if (is_k(c, f, 1, 1)) continue;
                t[k++] = f;
            }
        }
        m = k;
        if (!again) break;
        /* a merge: flatten, fold, make primitive, sort and merge once more (the list has room for the
           coefficient: a merge freed a place) */
        in = t;
        n = m;
    }
    co = rat_is(&cv, 1, 1) ? small(c, C_1)
       : reuse == 0 || rat_cmp(&cv, val(c, reuse)) != 0 || marked(c, reuse) != cm ? numm(c, &cv, cm) : reuse;
    if (ni) {
        /* the impure factors, in order, after the pure ones */
        ref fl = grab(c, (size_t)(m + ni) * sizeof(ref));
        if (!fl) return SPARE;
        memcpy(list(c, fl), t, (size_t)m * sizeof(ref));
        memcpy(list(c, fl) + m, list(c, il), (size_t)ni * sizeof(ref));
        return mul_node(c, co, list(c, fl), m + ni);
    }
    if (m == 1 && !rat_is(&cv, 1, 1) && nd(c, t[0])->kind == K_ADD) {
        /* a number times one sum: distributed */
        const node *s = nd(c, t[0]);
        int ns = s->n;
        ref dl = grab(c, (size_t)ns * sizeof(ref));
        if (!dl) return SPARE;
        for (int i = 0; i < ns; i++) {
            ref d = mul2(c, co, list(c, nd(c, t[0])->a)[i]);
            list(c, dl)[i] = d;
        }
        return add(c, list(c, dl), ns);
    }
    if (m == 0 || (m == 1 && is_k(c, co, 1, 1))) return mul_node(c, co, t, m);
    if (is_k(c, co, 1, 1)) return in_place(c, K_MUL, l, t, m);
    list(c, l)[0] = co;                 /* the coefficient, in the slot before the factors */
    return flat_node(c, K_MUL, l, m + 1);
}

/* u^e (docs: e not 0 or 1; a number to a whole power folded; (u^a)^n and (u×v)^n for a whole n). */
/* CAS 008 rule 1: the integer q-th root of n >= 0, when exact. No root >= 2 of an n below 2^62 has q > 62 (rule 8:
   the guard keeps an STU exponent chain's huge q from a long loop; stamp_test is its regression). */
static bool int_root(int64_t n, long q, int64_t *r)
{
    int64_t lo = 2, hi = (int64_t)1 << 31;
    if (n < 0) return false;
    if (n < 2 || q == 1) return *r = n, true;
    if (q > 62) return false;
    /* bisection on t in [2, 2^31] (t^q <= n < 2^62, q >= 2), t^q overflow-checked and cut off past n: integers only,
       so no libm pow is linked (abacus #5589: it cost the firmware 3.9 KB) */
    while (lo <= hi) {
        int64_t t = lo + (hi - lo) / 2, v = 1;
        bool over = false;
        for (long i = 0; i < q && !over; i++) over = __builtin_mul_overflow(v, t, &v) || v > n;
        if (!over && v == n) return *r = t, true;
        if (over) hi = t - 1;
        else lo = t + 1;
    }
    return false;
}

/* CAS 019 rule 3, out of power's recursive frame: number p from base b and exponent e, marked when either is */
static __attribute__((noinline)) ref pow_num(ctx *c, const rat *p, ref b, ref e)
{
    return numm(c, p, marked(c, b) || marked(c, e));
}

static ref power(ctx *c, ref b, ref e);
static bool pf_rmake(rat *r, int64_t p, int64_t q);
static bool pf_rmul(rat *r, const rat *x, const rat *y);

/* CAS 048: X = a^n × X', X' free of the n-th powers of 2 to RAD_TRIAL - 1; false on overflow. No int_root on X': with
   p and q coprime, a perfect X' makes p × q^(n-1) perfect, so p and q are too and rule 1 has answered (abacus #19770). */
#define RAD_TRIAL 1000
#define RAD_NMAX 12
#define RAD_QMAX 1000000
static __attribute__((noinline)) bool rad_take(int64_t *X, int64_t n, int64_t *a)
{
    *a = 1;
    for (int64_t d = 2; d < RAD_TRIAL; d++) {
        int64_t dn = 1;
        bool over = false;
        for (int64_t i = 0; i < n && !over; i++) over = __builtin_mul_overflow(dn, d, &dn);
        if (over || dn > *X) break;
        while (*X % dn == 0) {
            *X /= dn;
            if (__builtin_mul_overflow(*a, d, a)) return false;
        }
    }
    return true;
}

/* CAS 048: X^(n-1) at most RAD_QMAX, the bound on what rationalizing multiplies in */
static __attribute__((noinline)) bool rad_small(int64_t X, int64_t n)
{
    int64_t t = 1;
    for (int64_t i = 1; i < n; i++)
        if (__builtin_mul_overflow(t, X, &t) || t > RAD_QMAX) return false;
    return true;
}

/* CAS 048: a number's root, rationalized. (p/q)^(m/n), p, q > 0, 2 <= n <= RAD_NMAX. Inside the bound it is
   k × P^(r/n), P = p × q^(n-1) with its n-th powers out, 0 <= r < n (p/q = (p × q^(n-1)) ÷ q^n). The bound (abacus
   #19802, the blueprint's §7) reads the part of the base that ends in the denominator after its n-th powers are out:
   q'^(n-1), and for m < 0 p'^(n-1) too, at most RAD_QMAX; and P^r must fit a rational, so the root raised back to n is
   exact. Past it, m > 0 stays as typed (0), and m < 0 is (aq/ap)^M × (q'/p')^W × q'^(r/n) × p'^(-r/n), M = -m = W×n + r:
   a typed negative power prints as 1÷b^(k÷n) and would come back as a positive root. A typed decimal's mark goes on
   the coefficient. p's and q's n-th powers are taken out once, for the bound and the apart form both. */
static __attribute__((noinline)) ref pow_radical(ctx *c, ref b, ref e)
{
    const rat *v = val(c, b), *x = val(c, e);
    int64_t n = x->q, m = x->p, P = v->p, pp = v->p, qq = v->q, ap = 1, aq = 1, qn = 1, pr_ = 1, a, w, r;
    bool tp = false, tq = false, in;                    /* tp, tq: pp and qq are p' and q' */
    rat k, t, pr;
    ref out;
    if (n < 2 || n > RAD_NMAX) return 0;
    if (!rad_small(v->q, n)) {
        if (!rad_take(&qq, n, &aq)) return 0;
        tq = true;
    }
    in = rad_small(qq, n);
    if (in && m < 0 && !rad_small(v->p, n)) {
        if (!rad_take(&pp, n, &ap)) return 0;
        tp = true;
        in = rad_small(pp, n);
    }
    for (int64_t i = 1; i < n && in; i++) in = !__builtin_mul_overflow(qn, v->q, &qn);
    in = in && !__builtin_mul_overflow(P, qn, &P) && rad_take(&P, n, &a);
    w = m >= 0 ? m / n : -((-m + n - 1) / n);          /* floor, so 0 <= r < n */
    r = m - w * n;
    for (int64_t i = 0; i < r && in; i++) in = !__builtin_mul_overflow(pr_, P, &pr_) && fits(pr_);   /* r >= 1: P fits */
    if (in) {
        if (v->q == 1 && a == 1 && w == 0) return 0;
        pr = (rat){P, 1};
        /* k = (a ÷ q)^m × P^w */
        if (pf_rmake(&k, a, v->q) && rat_pow(&k, &k, (long)m) && rat_pow(&t, &pr, (long)w) && pf_rmul(&k, &k, &t)) {
            out = numm(c, &k, marked(c, b) || marked(c, e));
            if (r == 0 || P == 1) return out;
            t = (rat){r, n};                            /* m/n is in lowest terms, so r/n is */
            return mul2(c, out, mk(c, K_POW, num(c, &pr), num(c, &t)));
        }
    }
    if (m > 0) return 0;
    {
        int64_t M = -m, W = M / n, r1 = M % n;
        rat kq, kp, e1, e2;
        if ((!tp && !rad_take(&pp, n, &ap)) || (!tq && !rad_take(&qq, n, &aq))) return 0;
        if (v->q == 1 && ap == 1 && W == 0) return 0;  /* a whole base with nothing out: as typed */
        if (!pf_rmake(&k, aq, ap) || !rat_pow(&k, &k, (long)M) || !pf_rmake(&t, qq, pp) || !rat_pow(&t, &t, (long)W) ||
            !pf_rmul(&k, &k, &t)) return 0;
        out = numm(c, &k, marked(c, b) || marked(c, e));
        if (r1 == 0) return out;
        kq = (rat){qq, 1}, kp = (rat){pp, 1}, e1 = (rat){r1, n}, e2 = (rat){-r1, n};
        if (qq > 1) out = mul2(c, out, power(c, num(c, &kq), num(c, &e1)));
        if (pp > 1) out = mul2(c, out, power(c, num(c, &kp), num(c, &e2)));
        return out;
    }
}

/* (k×s)^n = k^n × s^n, s primitive (b a sum, n whole); 0 when it doesn't apply. Out of power's recursive frame. */
static __attribute__((noinline)) ref power_sum(ctx *c, ref b, ref e, long n)
{
    rat k = content(c, b), kn;
    ref p;
    bool km = content_mark(c, b, &k) || marked(c, e);
    if (!rat_is(&k, 1, 1) && rat_pow(&kn, &k, n) && (p = sum_div(c, b, &k, km)) != 0)
        return mul2(c, numm(c, &kn, km), power(c, p, e));
    return 0;
}

static int const_sign(ctx *c, ref a);

/* 0^e by the sign of e: b, which is 0, for e > 0; no value for e < 0 (CAS 008 rule 5: an exact 0 in a denominator);
 * as it stands where the sign isn't known */
static __attribute__((noinline)) ref pow_zero(ctx *c, ref b, ref e)
{
    int n = const_sign(c, e);
    if (n < 0) c->st = CASIM_UNDEFINED;
    else if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK;      /* e nested too deep for its sign: not known */
    return n < 0 ? SPARE : n ? b : mk(c, K_POW, b, e);
}

static ref power(ctx *c, ref b, ref e)
{
    long k_ = 0;
    bool w;
    if (c->st != CASIM_OK) return SPARE;
    if (c->has_impure && impure(c, b)) return is_k(c, e, 1, 1) ? b : mk(c, K_POW, b, e);    /* as written */
    w = is_num(c, e) && rat_whole(val(c, e), &k_);
    if (is_k(c, e, 0, 1)) return small(c, C_1);
    if (is_k(c, e, 1, 1) || is_k(c, b, 1, 1)) return b;
    if (is_num(c, b)) {
        const rat *v = val(c, b);
        rat p;
        if (rat_is(v, 0, 1)) return pow_zero(c, b, e);
        if (w && rat_pow(&p, v, k_)) return pow_num(c, &p, b, e);
        if (!w && is_num(c, e) && v->p > 0) {
            /* CAS 008 rule 1: a perfect rational power, (p/q)^(m/n) with p and q exact n-th powers */
            const rat *x = val(c, e);
            int64_t rp, rq;
            rat root;
            ref rr;
            if (int_root(v->p, x->q, &rp) && int_root(v->q, x->q, &rq) && rat_make(&root, rp, rq) && rat_pow(&p, &root, x->p))
                return pow_num(c, &p, b, e);
            if ((rr = pow_radical(c, b, e)) != 0) return rr;     /* CAS 048 */
        }
    }
    if (w && nd(c, b)->kind == K_POW) return power(c, nd(c, b)->a, mul2(c, nd(c, b)->b, e));
    if (w && nd(c, b)->kind == K_ADD) {
        ref p = power_sum(c, b, e, k_);
        if (p) return p;
    }
    if (w && nd(c, b)->kind == K_MUL) {
        int nb = nd(c, b)->n;
        ref l = grab(c, (size_t)nb * sizeof(ref));
        if (!l) return SPARE;
        for (int i = 0; i < nb; i++) {
            ref f = power(c, list(c, nd(c, b)->a)[i], e);
            list(c, l)[i] = f;
        }
        return mul(c, list(c, l), nb);
    }
    return mk(c, K_POW, b, e);
}

/* ---- CAS 009: a constant's value ----
   The value of a tree that holds no letter, by the core's own arithmetic (abn), in the angle mode: for the bounds of
   a definite integral, the interval check, and ABS and SGN of a constant. CV_UNDEF: no value (a 0 divided, LN(0));
   CV_NOTREAL: outside the real domain by the digits (SQRT(-1), LN(-1)), which shows nothing: a 0 that doesn't fold can
   read below 0, and (-2)^(LN(4)÷LN(2)) is 4; eq_nreal shows it (CAS 075). CV_NO: not a constant, or a function it
   can't evaluate. */

enum { CV_OK, CV_NO, CV_UNDEF, CV_NOTREAL };

static abn abn_pi(void)
{
    abn y = abn_zero(), m = abn_from_int(-1), p;
    abn_atan2(&p, &y, &m);
    return p;
}

/* CAS 022 rule 2: the core's ABN_OVERFLOW and ABN_UNDERFLOW (unit 026 took them out of ABN_RANGE) are a value past
   decimal128's range, none computed: CV_NO, not "not real" */
static int cv_status(abn_status st)
{
    return st == ABN_OK ? CV_OK : st == ABN_DIV_ZERO || st == ABN_RANGE ? CV_UNDEF :
           st == ABN_OVERFLOW || st == ABN_UNDERFLOW ? CV_NO : CV_NOTREAL;
}

/* v as an abn, exactly, for every int64: in one step where it fits an int32, as most do, else in three parts of 10^9 (19
   digits, an abn holds 34). Both functions stay out of line: inlined, their numbers grow their callers' frames */
static __attribute__((noinline)) abn abn_of(int64_t v)
{
    if (v == (int32_t)v) return abn_from_int((int32_t)v);
    abn r = abn_from_int((int32_t)(v / 1000000000 / 1000000000)), g = abn_from_int(1000000000), t;
    abn_mul(&r, &r, &g), t = abn_from_int((int32_t)(v / 1000000000 % 1000000000)), abn_add(&r, &r, &t);
    abn_mul(&r, &r, &g), t = abn_from_int((int32_t)(v % 1000000000)), abn_add(&r, &r, &t);
    return r;
}

static __attribute__((noinline)) bool rat_abn(const rat *q, abn *v)
{
    abn p = abn_of(q->p), d = abn_of(q->q);
    return abn_div(v, &p, &d) == ABN_OK;
}

/* the angle mode's factor to radians (to_rad) or from them */
static abn mode_scale(int angle, bool to_rad)
{
    abn pi = abn_pi(), d = abn_from_int(angle == CASIM_DEG ? 180 : 200), r;
    if (angle == CASIM_RAD) return abn_from_int(1);
    abn_div(&r, to_rad ? &pi : &d, to_rad ? &d : &pi);
    return r;
}

static int const_val(ctx *c, ref r, abn *v);

/* v^k for a whole k, by squaring (abn_mul, abn_div): exact as the core's own arithmetic, any sign of v */
static int abn_ipow(abn *v, long k)
{
    abn b = *v, acc = abn_from_int(1);
    unsigned long m = k < 0 ? -(unsigned long)k : (unsigned long)k;
    if (abn_is_zero(v)) return k < 0 ? CV_UNDEF : (*v = k == 0 ? acc : abn_zero(), CV_OK);
    for (; m; m >>= 1) {
        if (m & 1 && abn_mul(&acc, &acc, &b) != ABN_OK) return CV_UNDEF;
        if (m > 1 && abn_mul(&b, &b, &b) != ABN_OK) return CV_UNDEF;
    }
    if (k < 0) {
        abn one = abn_from_int(1);
        return cv_status(abn_div(v, &one, &acc));
    }
    return *v = acc, CV_OK;
}

/* v^e without abn_pow (abacus #5589: libbid's pow and its tables cost Rev A 38 KB, and only this called it): a whole
   e exactly; p/2 through abn_sqrt; any other e, for v > 0, as exp(e ln v). A negative v under a non-whole e isn't
   real; 0 under a negative e has no value. */
static int const_pow(ctx *c, ref e, abn *v)
{
    abn t, l;
    int st;
    long k;
    if (is_num(c, e) && rat_whole(val(c, e), &k)) return abn_ipow(v, k);
    if (is_num(c, e) && val(c, e)->q == 2) {
        if (abn_is_negative(v)) return CV_NOTREAL;
        if (abn_is_zero(v)) return val(c, e)->p < 0 ? CV_UNDEF : CV_OK;
        if ((st = cv_status(abn_sqrt(v, v))) != CV_OK) return st;
        return abn_ipow(v, (long)val(c, e)->p);
    }
    if ((st = const_val(c, e, &t)) != CV_OK) return st;
    if (abn_is_negative(v)) return CV_NOTREAL;
    if (abn_is_zero(v)) return abn_is_negative(&t) ? CV_UNDEF : abn_is_zero(&t) ? (*v = abn_from_int(1), CV_OK) : CV_OK;
    if ((st = cv_status(abn_ln(&l, v))) != CV_OK || (st = cv_status(abn_mul(&l, &l, &t))) != CV_OK) return st;
    return cv_status(abn_exp(v, &l));
}

/* f at the value t, as const_val takes a function of a constant (CAS 022: shared with rule 8's walk, so its values are
   const_val's own) */
static int cv_fn(ctx *c, int f, abn t, abn *v)
{
    abn k;
    int st;
    if ((f == F_LN || f == F_LOG) && abn_is_zero(&t)) return CV_UNDEF;
    if (f == F_SIN || f == F_COS || f == F_TAN) k = mode_scale(c->angle, true), abn_mul(&t, &t, &k);
    switch (f) {
    case F_LN: st = cv_status(abn_ln(v, &t)); break;
    case F_LOG: st = cv_status(abn_log10(v, &t)); break;
    case F_EXP: st = cv_status(abn_exp(v, &t)); break;
    case F_ALOG: st = cv_status(abn_exp10(v, &t)); break;
    case F_SIN: st = cv_status(abn_sin(v, &t)); break;
    case F_COS: st = cv_status(abn_cos(v, &t)); break;
    case F_TAN: st = cv_status(abn_tan(v, &t)); break;
    case F_ASIN: st = cv_status(abn_asin(v, &t)); break;
    case F_ACOS: st = cv_status(abn_acos(v, &t)); break;
    case F_ATAN: st = cv_status(abn_atan(v, &t)); break;
    case F_SINH: st = cv_status(abn_sinh(v, &t)); break;
    case F_COSH: st = cv_status(abn_cosh(v, &t)); break;
    case F_TANH: st = cv_status(abn_tanh(v, &t)); break;
    case F_ASINH: st = cv_status(abn_asinh(v, &t)); break;
    case F_ACOSH: st = cv_status(abn_acosh(v, &t)); break;
    case F_ATANH: st = cv_status(abn_atanh(v, &t)); break;
    case F_ABS: *v = abn_abs(&t), st = CV_OK; break;
    case F_SGN: *v = abn_from_int(abn_is_zero(&t) ? 0 : abn_is_negative(&t) ? -1 : 1), st = CV_OK; break;
    default: st = CV_NO; break;
    }
    if (st == CV_OK && (f == F_ASIN || f == F_ACOS || f == F_ATAN))
        k = mode_scale(c->angle, false), st = cv_status(abn_mul(v, v, &k));
    return st;
}

static __attribute__((noinline)) int const_val(ctx *c, ref r, abn *v)
{
    const node *x;
    abn t;
    int st;
    if (!enter(c)) return CV_NO;
    x = nd(c, r);
    st = CV_NO;
    switch (x->kind) {
    case K_NUM: st = rat_abn(val(c, r), v) ? CV_OK : CV_NO; break;
    case K_PI: *v = abn_pi(), st = CV_OK; break;
    case K_ADD:
    case K_MUL:
        *v = abn_from_int(x->kind == K_MUL);
        st = CV_OK;
        for (int i = 0; i < x->n && st == CV_OK; i++)
            if ((st = const_val(c, list(c, x->a)[i], &t)) == CV_OK)
                st = cv_status(x->kind == K_MUL ? abn_mul(v, v, &t) : abn_add(v, v, &t));
        break;
    case K_POW:
        if ((st = const_val(c, x->a, v)) != CV_OK) break;
        st = const_pow(c, nd(c, r)->b, v);
        break;
    case K_FN: {
        int f = x->id;
        if ((st = const_val(c, x->a, &t)) != CV_OK) break;
        st = cv_fn(c, f, t, v);
        break;
    }
    default: break;                     /* a letter, an opaque name: not a constant */
    }
    c->depth--;
    return st;
}

static bool contains(const ctx *c, ref r, int var);

/* a letter anywhere in r (not i), in one walk */
static bool any_letter(ctx *c, ref r)
{
    const node *x = nd(c, r);
    switch (x->kind) {
    case K_VAR: return x->id < 26;
    case K_NUM: case K_PI: return false;
    case K_FN: return any_letter(c, x->a);
    case K_POW: return any_letter(c, x->a) || any_letter(c, x->b);
    case K_ADD: case K_MUL:
        for (int i = 0; i < x->n; i++)
            if (any_letter(c, list(c, x->a)[i])) return true;
        return false;
    default:
        for (int l = 0; l < 26; l++)
            if (contains(c, r, l)) return true;
        return false;
    }
}

/* rule 8's walk (CAS 021) and its test, below; today's routes size a constant as deep as enter() allows (CAS 022
   rule 4), the series route and taylor_hole 8 levels */
#define S_DEEP (-CASIM_DEPTH_MAX)
static int s_eval(ctx *c, ref r, abn *v, abn *b, int d);
static bool s_lt(const abn *x, const abn *y, int k);

/* the sign of a constant, 1 or -1, decided by rule 8's bound (CAS 022 rule 1); 0 when it isn't: a number decides
   itself, any other constant only past 8 times its bound (CAS 009 rule 5's 1E-20 took a rounded identity zero for a
   number) */
static int const_sign(ctx *c, ref a)
{
    abn v, b;
    if (is_num(c, a)) return val(c, a)->p > 0 ? 1 : val(c, a)->p < 0 ? -1 : 0;
    if (s_eval(c, a, &v, &b, S_DEEP) != CV_OK || !s_lt(&b, &v, 8)) return 0;
    return abn_is_negative(&v) ? -1 : 1;
}

/* ---- CAS 008: exact values ----
   One table, sin(nπ/12), serves SIN, COS (n + 6) and, apart, TAN, in all three angle modes: a constant argument
   is first turned into a rational multiple of π. Only the multiples of π/6 and π/4 are exact; each value is
   s × p/q × SQRT(k). */

typedef struct {
    signed char s, p, q, k;             /* s × p/q × SQRT(k); p = 0 is the value 0 */
} xval;

/* sin(nπ/12), cos(nπ/12) (cos: n + 6) and tan(nπ/12); false where not exact (an odd multiple of π/12, TAN's poles) */
static bool table_val(int f, long n, xval *v)
{
    static const signed char SINM[7][3] = {{0, 1, 1}, {0, 0, 0}, {1, 2, 1}, {1, 2, 2}, {1, 2, 3}, {0, 0, 0}, {1, 1, 1}};
    static const signed char TANM[12][4] = {{1, 0, 1, 1}, {0, 0, 0, 0}, {1, 1, 3, 3}, {1, 1, 1, 1}, {1, 1, 1, 3},
                                            {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {-1, 1, 1, 3}, {-1, 1, 1, 1},
                                            {-1, 1, 3, 3}, {0, 0, 0, 0}};
    int m;
    if (f == F_TAN) {
        m = (int)(((n % 12) + 12) % 12);
        if (TANM[m][2] == 0) return false;
        *v = (xval){TANM[m][0], TANM[m][1], TANM[m][2], TANM[m][3]};
        return true;
    }
    if (f == F_COS) n += 6;
    m = (int)(((n % 24) + 24) % 24);
    v->s = (signed char)(m >= 12 ? -1 : 1);
    m %= 12;
    if (m > 6) m = 12 - m;
    if (SINM[m][1] == 0) return false;
    v->p = SINM[m][0], v->q = SINM[m][1], v->k = SINM[m][2];
    return true;
}

static ref xval_tree(ctx *c, const xval *v, bool m)
{
    rat r;
    ref t;
    rat_make(&r, v->s * v->p, v->q);
    t = numm(c, &r, m);
    if (v->k > 1 && v->p != 0) {
        rat kv;
        rat_int(&kv, v->k);
        t = mul2(c, t, power(c, num(c, &kv), small(c, C_HALF)));
    }
    return t;
}

/* a constant angle as n, a multiple of π/12 (rule 2): RAD 0, π or q×π; DEG d (d/180 π); GRAD d (d/200 π) */
static bool angle_n(ctx *c, ref a, long *n)
{
    const node *x = nd(c, a);
    rat r, t, twelve;
    if (c->angle != CASIM_RAD) {
        rat d;
        if (!is_num(c, a)) return false;
        rat_make(&d, 1, c->angle == CASIM_DEG ? 180 : 200);
        if (!rat_mul(&r, val(c, a), &d)) return false;
    } else if (is_num(c, a) && rat_is(val(c, a), 0, 1)) rat_int(&r, 0);
    else if (x->kind == K_PI) rat_int(&r, 1);
    else if (x->kind == K_MUL && x->n == 2 && is_num(c, list(c, x->a)[0]) && nd(c, list(c, x->a)[1])->kind == K_PI)
        r = *val(c, list(c, x->a)[0]);
    else return false;
    rat_int(&twelve, 12);
    return rat_mul(&t, &r, &twelve) && rat_whole(&t, n);
}

/* a value the table prints, read back from its tree (rule 4): p/q, ±p/q × SQRT(k), SQRT(k) */
static bool tree_xval(ctx *c, ref a, xval *v)
{
    const node *x = nd(c, a);
    rat co;
    long kk;
    int k = 1;
    rat_int(&co, 1);
    if (is_num(c, a)) co = *val(c, a);
    else {
        ref rt_ = a;
        if (x->kind == K_MUL && x->n == 2 && is_num(c, list(c, x->a)[0])) co = *val(c, list(c, x->a)[0]), rt_ = list(c, x->a)[1];
        x = nd(c, rt_);
        if (x->kind != K_POW || !is_num(c, x->a) || !is_k(c, x->b, 1, 2)) return false;
        if (!rat_whole(val(c, x->a), &kk) || (kk != 2 && kk != 3)) return false;
        k = (int)kk;
    }
    if (co.p > 127 || co.p < -127 || co.q > 127) return false;
    v->s = (signed char)(co.p < 0 ? -1 : 1), v->p = (signed char)(co.p < 0 ? -co.p : co.p), v->q = (signed char)co.q;
    v->k = (signed char)k;
    return true;
}

/* ASIN, ACOS, ATAN of a table value: the principal angle in the mode (ASIN, ATAN in [-π/2, π/2], ACOS in [0, π]) */
static ref exact_inverse(ctx *c, int f, ref a)
{
    xval v, t;
    int g = f == F_ASIN ? F_SIN : f == F_ACOS ? F_COS : F_TAN, lo = f == F_ACOS ? 0 : -6, hi = f == F_ACOS ? 12 : 6;
    if (!tree_xval(c, a, &v)) return 0;
    for (int n = lo; n <= hi; n++) {
        rat r;
        if (!table_val(g, n, &t)) continue;
        if (t.p == 0 ? v.p != 0 : (t.s != v.s || t.p * v.q != v.p * t.q || t.k != v.k)) continue;
        if (c->angle == CASIM_DEG) return rat_int(&r, 15 * n), numm(c, &r, any_marked(c, a));
        if (c->angle == CASIM_GRAD) return rat_make(&r, 50 * n, 3), numm(c, &r, any_marked(c, a));
        if (n == 0) return small(c, C_0);
        rat_make(&r, n, 12);
        return mul2(c, numm(c, &r, any_marked(c, a)), leaf(c, K_PI, 0));
    }
    return 0;
}

static ref fn(ctx *c, int f, ref a)
{
    const node *x = nd(c, a);
    ref r;
    if (c->st != CASIM_OK) return SPARE;
    switch (f) {
    case F_SQ: return power(c, a, small(c, C_2));
    case F_INV: return power(c, a, small(c, C_M1));
    case F_SQRT: return power(c, a, small(c, C_HALF));
    case F_LN:
        if (x->kind == K_FN && x->id == F_EXP) return x->a;
        if (is_k(c, a, 1, 1)) return small(c, C_0);                 /* CAS 008 */
        if (is_k(c, a, 0, 1)) return c->st = CASIM_UNDEFINED, SPARE;     /* CAS 016 rule 1: a pole, as 1÷0 is */
        if (is_num(c, a) && val(c, a)->p == 1 && val(c, a)->q > 1) return log_of(c, f, val(c, a), marked(c, a));   /* -LN(m) */
        break;
    case F_EXP:
        if (x->kind == K_FN && x->id == F_LN) return x->a;
        if (is_k(c, a, 0, 1)) return small(c, C_1);                 /* CAS 008 */
        if (x->kind == K_MUL && x->n == 2 && is_num(c, list(c, x->a)[0])) {
            /* EXP(k×LN(a)) = a^k, a a positive number (exact when power() makes it so) */
            ref u = list(c, x->a)[1];
            if (nd(c, u)->kind == K_FN && nd(c, u)->id == F_LN && is_num(c, nd(c, u)->a) && val(c, nd(c, u)->a)->p > 0)
                return power(c, nd(c, u)->a, list(c, x->a)[0]);
        }
        break;
    case F_SIN:
    case F_COS:
    case F_TAN: {
        long n;
        xval v;
        if (!angle_n(c, a, &n)) break;
        if (table_val(f, n, &v)) return xval_tree(c, &v, any_marked(c, a));
        if (f == F_TAN && table_val(F_COS, n, &v) && v.p == 0)
            return c->st = CASIM_UNDEFINED, SPARE;                  /* CAS 016 rule 1: COS is 0 there, a pole */
        break;
    }
    case F_ASIN:
    case F_ACOS:
    case F_ATAN:
        if ((r = exact_inverse(c, f, a)) != 0) return r;
        break;
    case F_LOG:
        if (x->kind == K_FN && x->id == F_ALOG) return x->a;
        if (is_k(c, a, 0, 1)) return c->st = CASIM_UNDEFINED, SPARE;     /* CAS 016 rule 1 */
        if (is_num(c, a) && val(c, a)->p > 0) {
            long j;
            const rat *v = val(c, a);
            if ((v->q == 1 && pow10_of(v->p, &j)) || (v->p == 1 && v->q > 1)) return log_of(c, f, v, marked(c, a));    /* j, -LOG(m) */
        }
        break;
    case F_ALOG:
        if (x->kind == K_FN && x->id == F_LOG) return x->a;
        if (is_k(c, a, 0, 1)) return small(c, C_1);                 /* CAS 016: the exact values a pole hides behind */
        break;
    case F_ATANH:
        if (is_k(c, a, 1, 1) || is_k(c, a, -1, 1)) return c->st = CASIM_UNDEFINED, SPARE;   /* CAS 016 rule 1 */
        if (is_k(c, a, 0, 1)) return small(c, C_0);
        break;
    case F_SINH:
    case F_TANH:
    case F_ASINH:
        if (is_k(c, a, 0, 1)) return small(c, C_0);                 /* CAS 016 (abacus #7951): SINH(0), TANH(0), ASINH(0) */
        break;
    case F_COSH: if (is_k(c, a, 0, 1)) return small(c, C_1); break;
    case F_ACOSH: if (is_k(c, a, 1, 1)) return small(c, C_0); break;
    case F_ABS:
        if (is_num(c, a)) {
            rat v = *val(c, a);
            v.p = v.p < 0 ? -v.p : v.p;
            return numm(c, &v, marked(c, a));
        } else {
            int sg = const_sign(c, a);              /* CAS 009 rule 5: ABS of a constant whose sign is decided */
            if (sg) return sg > 0 ? a : neg(c, a);
        }
        break;
    case F_SGN: {
        int sg = const_sign(c, a);
        if (sg) return small(c, sg > 0 ? C_1 : C_M1);
        break;
    }
    }
    r = mk(c, K_FN, a, 0);
    if (r != SPARE) nd(c, r)->id = (uint8_t)f;
    return r;
}

/* ---- the parser: core/eqn.c's grammar and its failure positions, without recursion ---- */

static __attribute__((noinline)) void fail(ctx *c, int at)
{
    if (c->st == CASIM_OK) {
        int n = 0;
        for (int i = 0; i < at && c->s[i]; i++)
            if (((unsigned char)c->s[i] & 0xC0) != 0x80) n++;
        c->st = CASIM_SYNTAX;
        c->errpos = n;
    }
}

/* Refusals wait until the whole text has parsed: a syntax error anywhere outranks them. */
static void refuse(ctx *c, const char *at, int len)
{
    if (!c->bad) {
        c->bad = at;
        c->badlen = len;
    }
}

static bool digit(char ch)
{
    return ch >= '0' && ch <= '9';
}

/* A number marked with a base: digits of that base, then b, o, d or h (core/eqn.c based_len). */
static int based_len(const char *s)
{
    int n = 0, b;
    while (digit(s[n]) || (s[n] >= 'A' && s[n] <= 'F')) n++;
    if (n == 0) return 0;
    b = s[n] == 'b' ? 2 : s[n] == 'o' ? 8 : s[n] == 'd' ? 10 : s[n] == 'h' ? 16 : 0;
    if (!b) return 0;
    for (int i = 0; i < n; i++)
        if ((digit(s[i]) ? s[i] - '0' : s[i] - 'A' + 10) >= b) return 0;
    return n + 1;
}

/* The digits, points and exponent of a decimal number (core/eqn.c decimal_len). */
static int decimal_len(const char *s, int *points, int *digits)
{
    int n = 0;
    *points = *digits = 0;
    while (s[n] == '.' || digit(s[n])) {
        if (s[n] == '.') (*points)++;
        else (*digits)++;
        n++;
    }
    if ((*digits || *points) && s[n] == 'E' && (s[n + 1] == '-' ? digit(s[n + 2]) : digit(s[n + 1]))) {
        n++;
        if (s[n] == '-') n++;
        while (digit(s[n])) n++;
    }
    return n;
}

/* The parser's operators: binary by level (+ - 1, × ÷ 2, ^ 4), the two unary minuses (before a power,
   level 3: -X^2 is -(X^2); after ^, level 5: X^-Y^2 is (X^-Y)^2), =, and the openers. */
enum { O_ADD, O_SUB, O_MUL, O_DIV, O_NEG, O_POW, O_PNEG, O_EQ, M_PAREN, M_FN, M_VEC };

static const uint8_t LEVEL[] = {1, 1, 2, 2, 3, 4, 5, 0};

typedef struct {
    uint8_t op, fn, args, need;
} opent;

typedef struct {
    ref *val;
    opent *ops;
    int nv, no;
} pstack;

static void reduce(ctx *c, pstack *p)
{
    static const uint8_t KIND[] = {K_BADD, K_BSUB, K_BMUL, K_BDIV, K_NEG, K_BPOW, K_NEG, K_REQ};
    opent o = p->ops[--p->no];
    if (o.op == O_NEG || o.op == O_PNEG) {
        if (p->nv >= 1) p->val[p->nv - 1] = mk(c, K_NEG, p->val[p->nv - 1], 0);
        return;
    }
    if (p->nv < 2) return;
    p->nv--;
    p->val[p->nv - 1] = mk(c, KIND[o.op], p->val[p->nv - 1], p->val[p->nv]);
}

/* An operator's level in the text's model: in STU (unit 031) a minus starting an exponent ranks as any
   unary minus, below ^, so 2^-3^2 is 2^-(3^2), where the 33s and 35s bind it to the next operand. */
static int level_of(const ctx *c, int op)
{
    return c->rtl && op == O_PNEG ? LEVEL[O_NEG] : LEVEL[op];
}

/* Applies the operators that bind at least as tightly as level, down to the nearest opener. */
static void reduce_to(ctx *c, pstack *p, int level)
{
    while (p->no > 0 && p->ops[p->no - 1].op < M_PAREN && level_of(c, p->ops[p->no - 1].op) >= level) reduce(c, p);
}

static bool any_opener(const pstack *p)
{
    for (int i = 0; i < p->no; i++)
        if (p->ops[i].op >= M_PAREN) return true;
    return false;
}

/* CAS 052: the bytes of a matrix name and its "(" at t, or 0; CAS 053: its F_M id << 8 beside them */
static __attribute__((noinline)) int mat_name(const char *t)
{
#define MN(s, f) strncmp(t, s "(", sizeof s) == 0 ? (int)sizeof s | (f) << 8
    return MN(MAT_DET, F_MDET) : MN(MAT_TP, F_MTP) : MN(MAT_INV, F_MINV) : MN(MAT_RANK, F_MRANK) : MN(MAT_RREF, F_MRREF)
         : MN(MAT_LSOLVE, F_MLSOLVE) : MN(MAT_DOT, F_MDOT) : MN(MAT_CROSS, F_MCROSS) : MN(MAT_NORM, F_MNORM)
         : MN(MAT_PROJ, F_MPROJ) : MN(MAT_EIG, F_MEIG) : MN(MAT_EVEC, F_MEVEC) : 0;
#undef MN
}

/* CAS 052: a row as parsed, its n operands (out of line: parse's frame stays as it was) */
static __attribute__((noinline)) ref mat_row(ctx *c, const ref *v, int n)
{
    ref l = grab(c, (size_t)n * sizeof(ref)), r = 0;
    if (l) {
        memcpy(list(c, l), v, (size_t)n * sizeof(ref));
        r = mk(c, K_RVEC, l, 0);
        if (r != SPARE) nd(c, r)->n = (uint16_t)n;
    }
    return r;
}

/* An operand where one is expected: a minus, a number, an opener, a name, a variable. Returns the bytes
   consumed and sets *done when an operand is complete; -1 on a syntax error. */
static int operand(ctx *c, pstack *p, int i, bool parg, bool *done)
{
    const char *s = c->s, *t = s + i;
    int n, points, digits;
    *done = true;
    if (*t == '-') {
        p->ops[p->no++] = (opent){parg ? O_PNEG : O_NEG, 0, 0, 0};
        *done = false;
        return 1;
    }
    if ((n = based_len(t)) > 0) {
        refuse(c, t, n);
        p->val[p->nv++] = leaf(c, K_BAD, 0);
        return n;
    }
    if ((n = decimal_len(t, &points, &digits)) > 0) {
        int j = i + n;
        if (!digits || points > 2) {
            fail(c, j);
            return -1;
        }
        if (s[j] == 'i' || strncmp(s + j, "\xce\xb8", 2) == 0) {
            /* a complex number, x i y or r θ a: parsed as the core parses it, then refused */
            int n2;
            j += s[j] == 'i' ? 1 : 2;
            if (s[j] == '-') j++;
            n2 = decimal_len(s + j, &points, &digits);
            if (n2 == 0 || !digits || points > 1) {
                fail(c, j);
                return -1;
            }
            j += n2;
            refuse(c, t, j - i);
            p->val[p->nv++] = leaf(c, K_BAD, 0);
        } else {
            ref r = mk(c, K_LIT, (ref)i, 0);
            if (r != SPARE) {
                nd(c, r)->n = (uint16_t)n;
                nd(c, r)->id = c->s2 && c->s == c->s2;      /* subst's replacement: its own text */
            }
            p->val[p->nv++] = r;
        }
        return j - i;
    }
    if (*t == '(' || *t == '[') {
        if (*t == '[' && !c->mat) refuse(c, t, 1);
        p->ops[p->no++] = (opent){*t == '(' ? M_PAREN : M_VEC, 0, 1, 3};
        *done = false;
        return 1;
    }
    {
        /* a name: the longest that fits; a function name needs its "(" */
        const name_t *best = NULL;
        size_t bl = 0;
        if (c->mat && (n = mat_name(t)) != 0) {
            p->ops[p->no++] = (opent){M_FN, (uint8_t)(n >> 8), 1, (uint8_t)((n >> 8) >= F_MLSOLVE ? 2 : 1)};
            *done = false;
            return n & 255;
        }
        for (size_t k = 0; k < sizeof NAMES / sizeof NAMES[0]; k++) {
            size_t m;
            if (NAMES[k].name[0] != *t) continue;          /* most never share the first byte */
            m = strlen(NAMES[k].name);
            if (m > bl && strncmp(t, NAMES[k].name, m) == 0 && (NAMES[k].args == 0 || t[m] == '(')) {
                best = &NAMES[k];
                bl = m;
            }
        }
        if (best && best->args == 0) {
            int id = (int)(best - NAMES);
            if (strcmp(best->name, PI_UTF8) == 0) p->val[p->nv++] = leaf(c, K_PI, 0);
            else if (c->opaque) {
                /* an opaque name (CAS 003): held at one value for the evaluation, but RAND draws */
                p->val[p->nv++] = leaf(c, K_ONAME, id);
                if (id == c->rand_id) c->has_impure = true;
            } else {
                refuse(c, t, (int)bl);
                p->val[p->nv++] = leaf(c, K_BAD, 0);
            }
            return (int)bl;
        }
        if (best) {
            int fn_ = best->fn;
            if (fn_ == F_REFUSED && c->opaque) {
                fn_ = M_OPAQUE + (int)(best - NAMES);       /* an opaque function (CAS 003) */
                if (best - NAMES == c->seed_id) c->has_impure = true;
            } else if (fn_ == F_REFUSED) refuse(c, t, (int)bl);
            p->ops[p->no++] = (opent){M_FN, (uint8_t)fn_, 1, best->args};
            *done = false;
            return (int)bl + 1;     /* and its "(" */
        }
    }
    if (strncmp(t, IND_I, 3) == 0 || strncmp(t, IND_J, 3) == 0) {
        if (c->opaque) p->val[p->nv++] = leaf(c, K_ONAME, t[2] == IND_I[2] ? ID_IND_I : ID_IND_J);
        else {
            refuse(c, t, 3);
            p->val[p->nv++] = leaf(c, K_BAD, 0);
        }
        return 3;
    }
    if ((*t >= 'A' && *t <= 'Z') || *t == 'i') {
        /* A-Z, and i: the 33s's variable i (33s p.13-23, core unit 025); the 35s rejects a lone i before
           casim could see it */
        p->val[p->nv++] = leaf(c, K_VAR, *t == 'i' ? 26 : *t - 'A');
        return 1;
    }
    fail(c, i);
    return -1;
}

/* A number as written: a literal, minus signs before one, or a group of numbers. */
static bool numeric_leaf(const ctx *c, ref r)
{
    while (nd(c, r)->kind == K_NEG) r = nd(c, r)->a;
    return nd(c, r)->kind == K_LIT || nd(c, r)->kind == K_GROUP;
}

/* A chain of + - × ÷ whose operands are all numbers (walked down its left side in a loop). */
static bool numeric_chain(const ctx *c, ref r)
{
    int k = nd(c, r)->kind;
    if (k != K_BADD && k != K_BSUB && k != K_BMUL && k != K_BDIV) return false;
    while ((k = nd(c, r)->kind) == K_BADD || k == K_BSUB || k == K_BMUL || k == K_BDIV) {
        if (!numeric_leaf(c, nd(c, r)->b)) return false;
        r = nd(c, r)->a;
    }
    return numeric_leaf(c, r);
}

/* A closer: ")", "," or "]". Returns false on a syntax error. */
static bool closer(ctx *c, pstack *p, int *i)
{
    char t = c->s[*i];
    opent *o;
    reduce_to(c, p, 1);
    o = p->no > 0 ? &p->ops[p->no - 1] : NULL;
    if (o && t == ')' && o->op == M_PAREN) {
        /* (p÷q)×… is the one number p/q times …, not p×(1/q)×…: the parentheses stay around a chain of
           numbers. (Only numbers: a group of factors canonicalized apart cannot merge with a power of the
           same product, (SQRT(2×Z)×SQRT(2×Z))÷SQRT(2×Z) against the same unparenthesized; second review.) */
        ref v = p->nv > 0 ? p->val[p->nv - 1] : 0;
        if (v && numeric_chain(c, v)) p->val[p->nv - 1] = mk(c, K_GROUP, v, 0);
        p->no--;
        (*i)++;
        return true;
    }
    if (o && t == ')' && o->op == M_FN && o->args == o->need) {
        p->no--;
        (*i)++;
        if (o->fn >= M_OPAQUE) {
            /* an opaque function: one argument or two */
            ref a = p->val[p->nv - o->need], b = o->need == 2 ? p->val[p->nv - 1] : 0, r;
            p->nv -= o->need - 1;
            r = mk(c, K_ROFN, a, b);
            if (r != SPARE) nd(c, r)->id = (uint8_t)(o->fn - M_OPAQUE);
            p->val[p->nv - 1] = r;
            return true;
        }
        if (o->need == 2) p->nv--;
        if ((o->need == 2 && o->fn < F_MLSOLVE) || o->fn == F_REFUSED) p->val[p->nv - 1] = leaf(c, K_BAD, 0);
        else {                              /* CAS 053: LINSOLVE keeps B, as CAS 054's DOT, CROSS and PROJ keep v */
            ref r = mk(c, K_RFN, p->val[p->nv - 1], o->need == 2 ? p->val[p->nv] : 0);
            if (r != SPARE) nd(c, r)->id = o->fn;
            p->val[p->nv - 1] = r;
        }
        return true;
    }
    if (o && t == ',' && o->op == M_FN && o->args < o->need) {
        o->args++;
        (*i)++;
        return true;
    }
    if (o && t == ',' && o->op == M_VEC) {
        (*i)++;
        if (o->args == (c->mat ? 255 : 3)) {      /* the matrix call refuses past 4 by size, after the parse */
            fail(c, *i);
            return false;
        }
        o->args++;
        return true;
    }
    if (o && t == ']' && o->op == M_VEC) {
        ref r = c->mat ? mat_row(c, p->val + p->nv - o->args, o->args) : 0;
        p->nv -= o->args - 1;
        p->val[p->nv - 1] = r ? r : leaf(c, K_BAD, 0);
        p->no--;
        (*i)++;
        return true;
    }
    fail(c, *i);
    return false;
}

static ref parse(ctx *c)
{
    const char *s = c->s;
    size_t len = strlen(s), need = ((len + 2) * (sizeof(ref) + sizeof(opent)) + 7u) & ~(size_t)7u;
    pstack p = {0};
    int i = 0;
    bool want = true, parg = false, eq = false;
    ref out = SPARE;
    if (len > 65535u || c->top < c->used + need) {     /* a literal's offset and length are 16 bits */
        c->st = CASIM_NO_ROOM;
        return SPARE;
    }
    c->top -= need;                     /* the stacks, at the top of the arena */
    p.val = (ref *)(void *)(c->mem + c->top);
    p.ops = (opent *)(void *)(c->mem + c->top + (len + 2) * sizeof(ref));
    while (c->st == CASIM_OK) {
        const char *t = s + i;
        int op = -1, oplen = 1;
        if (want) {
            bool done;
            int n = operand(c, &p, i, parg, &done);
            if (n < 0) break;
            i += n;
            if (done) want = false;
            else if (s[i - 1] != '-') parg = false;
            continue;
        }
        if (*t == '!') {
            if (c->opaque && p.nv > 0) {
                ref r = mk(c, K_ROFN, p.val[p.nv - 1], 0);    /* postfix !: an opaque function */
                if (r != SPARE) nd(c, r)->id = ID_FACT;
                p.val[p.nv - 1] = r;
            } else refuse(c, t, 1);
            i++;
            continue;
        }
        if (*t == '^') op = O_POW;
        else if (strncmp(t, TIMES, 2) == 0) op = O_MUL;
        else if (strncmp(t, DIVIDE, 2) == 0) op = O_DIV;
        else if (*t == '+') op = O_ADD;
        else if (*t == '-') op = O_SUB;
        else if (*t == '=' && !eq && !any_opener(&p) && !c->no_eq) op = O_EQ, eq = true;
        else if (REL(c) && !eq && !any_opener(&p) && (*t == '<' || *t == '>' || strncmp(t, "\xe2\x89\xa4", 3) == 0 ||
                                                    strncmp(t, "\xe2\x89\xa5", 3) == 0)) {
            bool gt = *t == '>' || (*t != '<' && t[2] == '\xa5');
            oplen = *t == '<' || *t == '>' ? 1 + (t[1] == '=') : 3;
            if (REL(c) == 2) c->st = CASIM_BAD_ARG;    /* show steps has no page for a relation */
            REL_SET(c, 4u + (gt ? REL_GT : 0) + (oplen == 1 ? 0 : REL_EQ));
            op = O_EQ, eq = true;
        }
        if (op >= 0) {
            /* left to right: apply what binds as tightly first; STU's ^ is right to left, so only what binds
               more tightly (2^3^2 is 2^(3^2)) */
            reduce_to(c, &p, op == O_EQ ? 1 : LEVEL[op] + (c->rtl && op == O_POW));
            p.ops[p.no++] = (opent){(uint8_t)op, 0, 0, 0};
            i += op == O_MUL || op == O_DIV ? 2 : oplen;
            want = true;
            parg = op == O_POW;
            continue;
        }
        if (*t == ')' || *t == ',' || *t == ']') {
            if (!closer(c, &p, &i)) break;
            if (*t != ')' && *t != ']') want = true, parg = false;
            continue;
        }
        if (*t == '\0' && !any_opener(&p)) {
            while (p.no > 0) reduce(c, &p);
            if (c->st == CASIM_OK && p.nv == 1) out = p.val[0];
            break;
        }
        fail(c, i);
    }
    c->top += need;
    if (c->st == CASIM_OK && c->bad) c->st = CASIM_NOT_DIFFERENTIABLE;
    return out;
}

/* ---- raw to canonical ---- */

/* CAS 019 rule 2: a literal typed as a decimal, with one point or an exponent (0.5, .5, 2., 1E-12); a.b.c is a typed
   fraction, and a literal without either is whole. */
static __attribute__((noinline)) bool lit_marked(const char *s, int n)
{
    int points = 0;
    bool e = false;
    for (int i = 0; i < n; i++) points += s[i] == '.', e |= s[i] == 'E';
    return points == 1 || (points == 0 && e);
}

/* CAS 019 rule 3: whether text holds a literal typed as a decimal (lit_marked's, on each run of digits, points and
   an exponent after a digit), for a path that reads no tree: one mark for what it makes */
static __attribute__((noinline)) bool text_marked(const char *s)
{
    while (*s) {
        if (digit(*s) || (*s == '.' && digit(s[1]))) {
            const char *t = s;
            while (digit(*s) || *s == '.' || (*s == 'E' && (digit(s[1]) || (s[1] == '-' && digit(s[2])))))
                s += *s == 'E' && s[1] == '-' ? 2 : 1;
            if (lit_marked(t, (int)(s - t))) return true;
        } else s++;
    }
    return false;
}

/* The rational of the value the core reads for a literal: a decimal, or a fraction a.b.c as (a×c+b)/c;
   false (the literal is kept as typed) when it does not fit. Kept out of line: its buffer would otherwise
   sit in the recursion. */
static __attribute__((noinline)) bool literal(rat *v, const char *s, int n)
{
    char buf[200];
    int points = 0, k = 0;
    for (int i = 0; i < n; i++) points += s[i] == '.';
    if (n + 2 >= (int)sizeof buf) return false;
    if (points < 2) {
        abn x;
        if (s[0] == '.') buf[k++] = '0';
        memcpy(buf + k, s, (size_t)n);
        buf[k + n] = '\0';
        return abn_from_text(&x, buf) == ABN_OK && rat_from_abn(v, &x);
    }
    {
        /* a.b.c: three digit strings, no exponent, a nonzero denominator (else the core's evaluating pass
           rejects it, and casim keeps the text) */
        int64_t part[3], ac, top;
        int at = 0;
        for (int j = 0; j < 3; j++) {
            int64_t m = 0;
            int digits = 0;
            while (at < n && s[at] != '.') {
                if (!digit(s[at]) || ++digits > 18) return false;
                m = m * 10 + (s[at++] - '0');
            }
            at++;
            part[j] = m;
        }
        return part[2] != 0 && mul64(&ac, part[0], part[2]) && add64(&top, ac, part[1]) && rat_make(v, top, part[2]);
    }
}

static ref canon(ctx *c, ref r);

/* A chain of + and - (or × and ÷), walked down its left side in a loop. */
static ref chain(ctx *c, ref r, bool sum)
{
    int m = 1, k1 = sum ? K_BADD : K_BMUL, k2 = sum ? K_BSUB : K_BDIV;
    ref l, x = r;
    while (nd(c, x)->kind == k1 || nd(c, x)->kind == k2) m++, x = nd(c, x)->a;
    if (!(l = grab(c, (size_t)m * sizeof(ref)))) return SPARE;
    x = r;
    for (int k = m - 1; k > 0; k--) {
        ref v = canon(c, nd(c, x)->b);
        if (nd(c, x)->kind == k2) v = sum ? neg(c, v) : power(c, v, small(c, C_M1));
        list(c, l)[k] = v;
        x = nd(c, x)->a;
    }
    {
        ref v = canon(c, x);
        list(c, l)[0] = v;
    }
    return sum ? add(c, list(c, l), m) : mul(c, list(c, l), m);
}

/* The rarer cases, out of line: their locals stay out of every recursive frame (S3 stack, CAS 003). */
static __attribute__((noinline)) ref canon_ofn(ctx *c, ref r)
{
    ref a = canon(c, nd(c, r)->a), b = nd(c, r)->b ? canon(c, nd(c, r)->b) : 0, o;
    if (c->own_text && !b && strcmp(NAMES[nd(c, r)->id].name, "SGN") == 0)
        return fn(c, F_SGN, a);                 /* ABS's derivative, in casim's own text */
    o = mk(c, K_OFN, a, b);
    if (o != SPARE) nd(c, o)->id = nd(c, r)->id;
    return o;
}

static __attribute__((noinline)) ref canon_var(ctx *c, ref r)
{
    if (c->sub_val && nd(c, r)->id == c->sub_var) {
        c->sub_count++;
        return c->sub_val;                      /* subst: the replacement, whole */
    }
    return r;
}

static ref canon_(ctx *c, ref r)
{
    const node *x = nd(c, r);
    if (c->st != CASIM_OK) return SPARE;
    switch (x->kind) {
    case K_LIT: {
        rat v;
        if (literal(&v, lit_text(c, x), x->n)) return numm(c, &v, lit_marked(lit_text(c, x), x->n));
        return r;               /* kept as typed */
    }
    case K_NEG: {
        int k = 0;
        ref y = r;
        while (nd(c, y)->kind == K_NEG) k++, y = nd(c, y)->a;
        y = canon(c, y);
        return k % 2 ? neg(c, y) : y;
    }
    case K_BADD:
    case K_BSUB: return chain(c, r, true);
    case K_BMUL:
    case K_BDIV: return chain(c, r, false);
    case K_BPOW: {
        /* ^ is left to right: walk the left side in a loop, then apply the exponents innermost first */
        int m = 0;
        ref y = r, b, l;
        while (nd(c, y)->kind == K_BPOW) m++, y = nd(c, y)->a;
        if (!(l = grab(c, (size_t)m * sizeof(ref)))) return SPARE;
        y = r;
        for (int k = m - 1; k >= 0; k--) list(c, l)[k] = nd(c, y)->b, y = nd(c, y)->a;
        b = canon(c, y);
        for (int k = 0; k < m; k++) b = power(c, b, canon(c, list(c, l)[k]));
        return b;
    }
    case K_GROUP: return canon(c, x->a);
    case K_ROFN: return canon_ofn(c, r);
    case K_VAR: return canon_var(c, r);
    case K_RFN: return fn(c, x->id, canon(c, x->a));
    case K_REQ: {
        ref a = canon(c, x->a), b = canon(c, nd(c, r)->b);
        return mk(c, K_EQ, a, b);
    }
    default: return r;          /* a variable or π */
    }
}

static ref canon(ctx *c, ref r)
{
    ref v;
    if (!enter(c)) return SPARE;
    v = canon_(c, r);
    c->depth--;
    return v;
}

/* ---- the derivative, on the canonical tree ---- */

/* The angle mode's factor: the trigonometric functions read degrees or grads, so d/du SIN(u) carries
   π/180 (π/200); the inverses return them, so they carry 180/π. */
static ref angle_factor(ctx *c, bool inverse)
{
    ref d, pi;
    if (c->angle == CASIM_RAD) return small(c, C_1);
    d = small(c, c->angle == CASIM_DEG ? C_180 : C_200);
    if (!c->pi || c->pi == SPARE) c->pi = leaf(c, K_PI, 0);
    pi = c->pi;
    return inverse ? mul2(c, d, power(c, pi, small(c, C_M1))) : mul2(c, pi, power(c, d, small(c, C_M1)));
}

/* (1 - u^2), (1 + u^2), (u^2 + 1), (u^2 - 1): the inverse functions' radicands. */
static ref one_pm_sq(ctx *c, ref u, int sign_one, int sign_sq)
{
    ref sq = power(c, u, small(c, C_2));
    return add2(c, small(c, sign_one > 0 ? C_1 : C_M1), sign_sq > 0 ? sq : neg(c, sq));
}

/* d/dx f(u) = f'(u)·u' for the function node r. */
/* Inline, always: show steps' templates call it too, and as a call of its own it moved deriv_'s code. */
static inline __attribute__((always_inline)) ref deriv_fn(ctx *c, ref r, ref du)
{
    ref u = nd(c, r)->a, m1 = small(c, C_M1);
    switch (nd(c, r)->id) {
    case F_LN: return mul2(c, du, power(c, u, m1));
    case F_LOG: return mul3(c, du, power(c, u, m1), power(c, fn(c, F_LN, small(c, C_10)), m1));
    case F_EXP: return mul2(c, r, du);
    case F_ALOG: return mul3(c, r, fn(c, F_LN, small(c, C_10)), du);
    case F_SIN: return mul3(c, fn(c, F_COS, u), du, angle_factor(c, false));
    case F_COS: return neg(c, mul3(c, fn(c, F_SIN, u), du, angle_factor(c, false)));
    case F_TAN: return mul3(c, du, power(c, fn(c, F_COS, u), small(c, C_M2)), angle_factor(c, false));
    case F_ASIN: return mul3(c, du, power(c, one_pm_sq(c, u, 1, -1), small(c, C_MHALF)), angle_factor(c, true));
    case F_ACOS:
        return neg(c, mul3(c, du, power(c, one_pm_sq(c, u, 1, -1), small(c, C_MHALF)), angle_factor(c, true)));
    case F_ATAN: return mul3(c, du, power(c, one_pm_sq(c, u, 1, 1), m1), angle_factor(c, true));
    case F_SINH: return mul2(c, fn(c, F_COSH, u), du);
    case F_COSH: return mul2(c, fn(c, F_SINH, u), du);
    case F_TANH: return mul2(c, du, power(c, fn(c, F_COSH, u), small(c, C_M2)));
    case F_ASINH: return mul2(c, du, power(c, one_pm_sq(c, u, 1, 1), small(c, C_MHALF)));
    case F_ACOSH: return mul2(c, du, power(c, one_pm_sq(c, u, -1, 1), small(c, C_MHALF)));
    case F_ATANH: return mul2(c, du, power(c, one_pm_sq(c, u, 1, -1), m1));
    case F_ABS: return mul2(c, fn(c, F_SGN, u), du);      /* right except at u = 0 */
    }
    return small(c, C_0);       /* not reached: the parser refuses every other function */
}

static ref deriv_(ctx *c, ref r)
{
    const node *x = nd(c, r);
    if (c->st != CASIM_OK) return SPARE;
    switch (x->kind) {
    case K_VAR: return small(c, x->id == c->var ? C_1 : C_0);
    case K_ADD: {
        int n = x->n;
        ref l = grab(c, (size_t)n * sizeof(ref));
        if (!l) return SPARE;
        for (int i = 0; i < n; i++) {
            ref d = deriv(c, list(c, nd(c, r)->a)[i]);
            list(c, l)[i] = d;
        }
        return add(c, list(c, l), n);
    }
    case K_MUL: {
        /* (f1·f2·…)' = Σ f1·…·fi'·…: the product with one factor replaced by its derivative, each */
        int n = x->n, k = 0;
        ref terms = grab(c, (size_t)n * sizeof(ref)), f = grab(c, (size_t)n * sizeof(ref));
        if (!terms || !f) return SPARE;
        for (int i = 0; i < n; i++) {
            ref d = deriv(c, list(c, nd(c, r)->a)[i]);
            if (is_k(c, d, 0, 1)) continue;
            memcpy(list(c, f), list(c, nd(c, r)->a), (size_t)n * sizeof(ref));
            list(c, f)[i] = d;
            d = mul(c, list(c, f), n);
            list(c, terms)[k++] = d;
        }
        return add(c, list(c, terms), k);
    }
    case K_POW: {
        ref u = x->a, e = x->b, du = deriv(c, u), de = deriv(c, e);
        bool cu = is_k(c, du, 0, 1), ce = is_k(c, de, 0, 1);
        if (cu && ce) return small(c, C_0);
        if (ce) return mul3(c, e, power(c, u, add2(c, e, small(c, C_M1))), du);     /* e·u^(e-1)·u' */
        if (is_k(c, u, 0, 1)) return small(c, C_0);                            /* 0^v: 0 where defined */
        if (cu) return mul3(c, r, fn(c, F_LN, u), de);                          /* u^e·ln u·e' */
        return mul2(c, r, add2(c, mul2(c, de, fn(c, F_LN, u)), mul3(c, e, du, power(c, u, small(c, C_M1)))));
    }
    case K_FN: {
        ref du = deriv(c, x->a);
        if (is_k(c, du, 0, 1)) return du;
        return deriv_fn(c, r, du);
    }
    case K_EQ: {
        ref a = deriv(c, x->a), b = deriv(c, nd(c, r)->b);
        return mk(c, K_EQ, a, b);
    }
    default: return small(c, C_0);      /* numbers, π, literals */
    }
}

/* Show steps (work/steps-derive.md): one step in one 8-byte unit, linked backwards. */
typedef struct {
    ref prev, before, after, pad;
} step_t;

static step_t *step_at(const ctx *c, ref s)
{
    return (step_t *)(void *)(c->mem + (size_t)s * 8u);
}

/* A node's step, as it returns (a leaf makes none). Out of line: off deriv_'s recursive frame. */
static __attribute__((noinline)) void note(ctx *c, ref r, ref v)
{
    int k = nd(c, r)->kind;
    ref s;
    if (k == K_NUM || k == K_VAR || k == K_PI || v == SPARE || c->st != CASIM_OK || !(s = grab(c, 8))) return;
    step_at(c, s)->prev = c->step_last;
    step_at(c, s)->before = r;
    step_at(c, s)->after = v;
    c->step_last = s;
}

/* Inline, always: a call of its own would be a frame at every level of the recursion (32 bytes on the S3, 46
   levels: three times the stack's margin). make check's frame gate refuses a build where it is not. */
static inline __attribute__((always_inline)) ref deriv(ctx *c, ref r)
{
    ref v;
    if (!enter(c)) return SPARE;
    v = deriv_(c, r);
    if (c->steps) note(c, r, v);
    c->depth--;
    return v;
}

/* ---- the printer ---- */

typedef struct {
    char *o;
    size_t cap, n;
    bool full;
} out_t;

static void put(out_t *w, const char *s, size_t len)
{
    if (!w || w->full) return;
    if (w->n + len + 1 > w->cap) {
        w->full = true;
        return;
    }
    memcpy(w->o + w->n, s, len);
    w->n += len;
    w->o[w->n] = '\0';
}

static void puts_(out_t *w, const char *s)
{
    put(w, s, strlen(s));
}

/* A number in the forms core/eqn.c reads: plain where it is short, else d.dddEn. Kept out of line, so its
   buffers are not in every frame of the recursive printer. */
static __attribute__((noinline)) void put_num(out_t *w, const abn *v)
{
    bool neg_;
    char d[ABN_DIGITS + 2], buf[ABN_DIGITS + 48];
    int lead, nd_, k = 0;
    if (!w) return;
    abn_digits(v, &neg_, d, &lead);
    nd_ = (int)strlen(d);
    if (nd_ == 0) {
        puts_(w, "0");
        return;
    }
    if (neg_) buf[k++] = '-';
    if (lead >= 0 && lead < ABN_DIGITS) {
        for (int i = 0; i <= lead; i++) buf[k++] = i < nd_ ? d[i] : '0';
        if (nd_ > lead + 1) {
            buf[k++] = '.';
            for (int i = lead + 1; i < nd_; i++) buf[k++] = d[i];
        }
    } else if (lead < 0 && lead >= -6) {
        buf[k++] = '0';
        buf[k++] = '.';
        for (int i = -1; i > lead; i--) buf[k++] = '0';
        for (int i = 0; i < nd_; i++) buf[k++] = d[i];
    } else {
        int e = lead < 0 ? -lead : lead, p = 0;
        char ex[8];
        buf[k++] = d[0];
        if (nd_ > 1) {
            buf[k++] = '.';
            for (int i = 1; i < nd_; i++) buf[k++] = d[i];
        }
        buf[k++] = 'E';
        if (lead < 0) buf[k++] = '-';
        do ex[p++] = (char)('0' + e % 10); while ((e /= 10) && p < 8);
        while (p) buf[k++] = ex[--p];
    }
    put(w, buf, (size_t)k);
}

/* v's digits, a minus sign first when negative; returns the length. */
static int i64_text(char *buf, int64_t v)
{
    char d[20];
    int n = 0, k = 0;
    uint64_t u = v < 0 ? (uint64_t)(-(v + 1)) + 1u : (uint64_t)v;
    if (v < 0) buf[k++] = '-';
    do d[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 20);
    while (n) buf[k++] = d[--n];
    buf[k] = '\0';
    return k;
}

static void put_int(out_t *w, int64_t v)
{
    char buf[24];
    put(w, buf, (size_t)i64_text(buf, v));
}

/* p/q as a decimal, when it terminates (q has no prime but 2 and 5) and its digits fit; but unless dec (a marked
   number, or →DEC: CAS 019), only when it is whole. Out of line: its buffer stays off the printer's frames. */
static __attribute__((noinline)) bool decimal_of(const rat *v, abn *d, bool dec)
{
    char buf[48];
    int64_t q = v->q, m;
    int twos = 0, fives = 0, k, n;
    if (!dec && q != 1) return false;
    while (q % 2 == 0) q /= 2, twos++;
    while (q % 5 == 0) q /= 5, fives++;
    if (q != 1) return false;
    k = twos > fives ? twos : fives;
    if (k > 18 || !mul64(&m, v->p, POW10[k] / v->q)) return false;
    n = i64_text(buf, m);
    if (k) {
        buf[n++] = 'E';
        buf[n++] = '-';
        n += i64_text(buf + n, k);
    }
    buf[n] = '\0';
    return abn_from_text(d, buf) == ABN_OK;
}

/* d, with a point after it when pt and it has none: CAS 019 rule 4, a marked whole number (2.) reads back marked.
   casim_run takes such points out of what it returns. */
static __attribute__((noinline)) void put_dec(out_t *w, const abn *d, bool pt)
{
    size_t n0 = w ? w->n : 0;
    put_num(w, d);
    if (pt && w && !w->full && !memchr(w->o + n0, '.', w->n - n0) && !memchr(w->o + n0, 'E', w->n - n0))
        puts_(w, ".");
}

/* Whether number r prints by CAS 002's rule (a decimal when it terminates): marked, or →DEC (CAS 019 rule 2) */
static bool dec_of(const ctx *c, ref r)
{
    return (c->nm & NM_DEC) || marked(c, r);
}

/* Whether number r carries its mark into casim's own text (rule 4): 2., or p÷q. with the point on q */
static bool pt_of(const ctx *c, ref r)
{
    return !(c->nm & NM_DEC) && marked(c, r);
}

/* |v| as a decimal, or p÷q (p÷q. when pt); returns the level it prints at (5, or 2 for a quotient). */
static __attribute__((noinline)) int put_rat_abs(out_t *w, const rat *v, bool dec, bool pt)
{
    abn d;
    rat a = {v->p < 0 ? -v->p : v->p, v->q};
    if (decimal_of(&a, &d, dec)) {
        put_dec(w, &d, pt);
        return 5;
    }
    put_int(w, a.p);
    puts_(w, DIVIDE);
    put_int(w, a.q);
    if (pt) puts_(w, ".");
    return 2;
}

static __attribute__((noinline)) void put_signed(const ctx *c, out_t *w, ref t, bool flip);

/* The recursive printer's frames hold only references: every number (a coefficient, an exponent) is read
   in an out-of-line leaf below, which returns before the printer goes deeper. On the S3 a 192-byte power
   chain took 25 KB of stack with the numbers in the frames (measured, CAS 002). */

static int level(ctx *c, ref r);
static void print(ctx *c, out_t *w, ref r);

static void print_in(ctx *c, out_t *w, ref r, bool paren)
{
    if (paren) puts_(w, "(");
    print(c, w, r);
    if (paren) puts_(w, ")");
}

/* The number x is p/q in absolute value. */
static bool abs_is(const ctx *c, ref x, int p, int q)
{
    const rat *v = val(c, x);
    return (v->p == p || v->p == -p) && v->q == q;
}

/* A factor goes under the ÷ when its exponent is a number below 0, unless its base is 0: 0^(-2) is
   undefined and stays as it is (as 1÷0^2 it would read back as 1÷0). */
static bool below(const ctx *c, ref f)
{
    return nd(c, f)->kind == K_POW && num_negative(c, nd(c, f)->b) && !is_k(c, nd(c, f)->a, 0, 1);
}

/* A coefficient's parts: whether it prints in the numerator (a decimal other than 1, or the p of a p÷q
   other than 1) and whether it has a denominator (the q of a p÷q). */
static __attribute__((noinline)) void coef_parts(const ctx *c, ref f0, bool frac, bool *top, bool *bottom)
{
    rat co;
    abn d;
    *top = *bottom = false;
    if (!f0) return;
    co = *val(c, f0);
    co.p = co.p < 0 ? -co.p : co.p;
    if (!frac && decimal_of(&co, &d, dec_of(c, f0))) *top = !rat_is(&co, 1, 1);
    else *top = co.p != 1, *bottom = co.q != 1;
}

/* The coefficient's sign and numerator (top) or its ÷ denominator, p÷q whole when frac; returns whether it printed
   an item. */
static __attribute__((noinline)) int put_coef(const ctx *c, out_t *w, ref f0, bool frac, bool flip, bool top)
{
    rat co;
    abn d;
    bool neg_;
    rat_int(&co, 1);
    if (f0) co = *val(c, f0);
    neg_ = (co.p < 0) != flip;
    co.p = co.p < 0 ? -co.p : co.p;
    if (top && neg_) puts_(w, "-");
    if (!frac && decimal_of(&co, &d, f0 && dec_of(c, f0))) {
        if (!top || rat_is(&co, 1, 1)) return 0;
        put_dec(w, &d, f0 && pt_of(c, f0));
        return 1;
    }
    if (top) {
        if (co.p == 1) return 0;
        put_int(w, co.p);
        return 1;
    }
    if (co.q != 1) {
        puts_(w, DIVIDE);
        put_int(w, co.q);
        if (f0 && pt_of(c, f0)) puts_(w, ".");
    }
    return 0;
}

/* Whether a product's coefficient prints as a fraction (cas-pi-form): π, or π to a whole positive power, among its
   numerator's factors. π÷4 and π^2÷32, not 0.25×π; under a ÷ or a root π keeps the decimal (0.5÷π, 0.5×SQRT(π)). */
static __attribute__((noinline)) bool pi_frac(const ctx *c, const ref *f, int start, int n)
{
    if (!start) return false;
    for (int i = start; i < n; i++) {
        const node *x = nd(c, f[i]);
        if (x->kind == K_PI) return true;
        if (x->kind == K_POW && nd(c, x->a)->kind == K_PI && is_num(c, x->b) && val(c, x->b)->q == 1 &&
            val(c, x->b)->p > 0)
            return true;
    }
    return false;
}

/* A number exponent, its absolute value: a decimal, or (p÷q). */
static __attribute__((noinline)) void put_exp(const ctx *c, out_t *w, ref x)
{
    rat e = *val(c, x);
    abn d;
    e.p = e.p < 0 ? -e.p : e.p;
    if (decimal_of(&e, &d, dec_of(c, x))) put_dec(w, &d, pt_of(c, x));
    else {
        puts_(w, "(");
        put_rat_abs(w, &e, false, pt_of(c, x));
        puts_(w, ")");
    }
}

/* A power with a symbolic exponent, and the left chain under it, ((b^x)^y)^z, printed with its parentheses
   (decision 52: never a bare b^x^y^z, which a mode grouping powers right to left would read otherwise), in a
   loop: the chain's depth does not reach the stack. */
static void put_chain(ctx *c, out_t *w, ref f)
{
    int k = 0;
    ref b = f;
    while (nd(c, b)->kind == K_POW && !is_num(c, nd(c, b)->b)) k++, b = nd(c, b)->a;
    for (int i = 1; i < k; i++) puts_(w, "(");             /* decision 52: ((b^x)^y)^z, never b^x^y^z */
    print_in(c, w, b, level(c, b) < 5);                     /* a base with a ^ of its own: (X^2)^Y */
    for (int i = k - 1; i >= 0; i--) {
        ref y = f, x;
        for (int j = 0; j < i; j++) y = nd(c, y)->a;
        x = nd(c, y)->b;
        puts_(w, "^");
        print_in(c, w, x, level(c, x) < 5);
        if (i > 0) puts_(w, ")");
    }
}

/* One factor, its exponent's sign dropped (a denominator's): the base for |e| = 1 (in () below level min),
   SQRT(base) for 1/2, base^|e| otherwise. */
static void put_factor(ctx *c, out_t *w, ref f, int min)
{
    ref b, x;
    if (is_num(c, f)) {
        /* a number kept apart (it would not fold): whole, so it reads back as the one number */
        bool paren = num_negative(c, f) || put_rat_abs(NULL, val(c, f), dec_of(c, f), false) < 5;
        if (paren) puts_(w, "(");
        put_signed(c, w, f, false);
        if (paren) puts_(w, ")");
        return;
    }
    if (nd(c, f)->kind != K_POW) {
        print_in(c, w, f, level(c, f) < min);
        return;
    }
    b = nd(c, f)->a;
    x = nd(c, f)->b;
    if (!is_num(c, x)) put_chain(c, w, f);
    else if (num_negative(c, x) && !below(c, f)) {
        /* 0^(-e), in a numerator, as written: 1÷0, SQRT(0) or 0 would each read back as 0 */
        print_in(c, w, b, level(c, b) < 5);
        puts_(w, "^(-");
        put_exp(c, w, x);
        puts_(w, ")");
    } else if (abs_is(c, x, 1, 1)) print_in(c, w, b, level(c, b) < min);
    else if (abs_is(c, x, 1, 2)) {
        puts_(w, "SQRT(");
        print(c, w, b);
        puts_(w, ")");
    } else {
        print_in(c, w, b, level(c, b) < 5);                 /* (X^Y)^0.3 (decision 52) */
        puts_(w, "^");
        put_exp(c, w, x);
    }
}

/* The level a factor prints at in a numerator (min 2), from its own kind and its base's: no deeper. */
static int factor_level(ctx *c, ref f)
{
    ref x;
    int l;
    if (is_num(c, f)) return 5;
    if (nd(c, f)->kind != K_POW) return (l = level(c, f)) < 2 ? 5 : l;
    x = nd(c, f)->b;
    if (!is_num(c, x)) return 4;
    /* ±1/2 prints as SQRT(u), or in a denominator; but 0^(-1/2) prints as written, 0^(-0.5), with its ^
       (review: Y^(0^-0.5) came out as a bare chain) */
    return abs_is(c, x, 1, 2) && !(num_negative(c, x) && !below(c, f)) ? 5 : 4;
}

/* A product with draws: its factors in their order, × or ÷ as each comes, so the draws happen in the
   order they were written (1÷RAND×RAND is not RAND÷RAND; review). Out of line: off print's frame. */
static __attribute__((noinline)) void print_drawn(ctx *c, out_t *w, const ref *f, int n, int start, bool flip)
{
    bool top, bottom;
    int items;
    /* the coefficient whole and first, p÷q as one item (RAND÷3 prints 1÷3×RAND; review) */
    coef_parts(c, start ? f[0] : 0, pi_frac(c, f, start, n), &top, &bottom);
    items = put_coef(c, w, start ? f[0] : 0, pi_frac(c, f, start, n), flip, true);
    if (bottom) {
        if (!items) puts_(w, "1");
        put_coef(c, w, start ? f[0] : 0, pi_frac(c, f, start, n), flip, false);
        items = 1;
    }
    for (int i = start; i < n; i++) {
        bool d = below(c, f[i]);
        if (d && !items) puts_(w, "1");
        if (items || d) puts_(w, d ? DIVIDE : TIMES);
        put_factor(c, w, f[i], d ? 3 : 2);
        items++;
    }
    if (!items) puts_(w, "1");
}

/* A product (or one power): its sign, the numerator's items joined by ×, then ÷ each denominator item
   (X÷(Y+1): ÷'s right side above level 2); flip prints the negated product. */
static void print_product(ctx *c, out_t *w, ref r, bool flip)
{
    const node *x = nd(c, r);
    const ref *f = x->kind == K_MUL ? list(c, x->a) : &r;
    int n = x->kind == K_MUL ? x->n : 1, start = has_coef(c, f, n), items;
    if (c->has_impure && impure(c, r)) {
        print_drawn(c, w, f, n, start, flip);
        return;
    }
    items = put_coef(c, w, start ? f[0] : 0, pi_frac(c, f, start, n), flip, true);
    for (int i = start; i < n; i++) {
        if (below(c, f[i])) continue;
        if (items++) puts_(w, TIMES);
        put_factor(c, w, f[i], 2);
    }
    if (!items) puts_(w, "1");
    put_coef(c, w, start ? f[0] : 0, pi_frac(c, f, start, n), flip, false);
    for (int i = start; i < n; i++) {
        if (!below(c, f[i])) continue;
        puts_(w, DIVIDE);
        put_factor(c, w, f[i], 3);
    }
}

/* The level a product prints at, counted, not printed. */
static int product_level(ctx *c, ref r)
{
    const node *x = nd(c, r);
    const ref *f = x->kind == K_MUL ? list(c, x->a) : &r;
    int n = x->kind == K_MUL ? x->n : 1, start = has_coef(c, f, n), items, dens, one = 5;
    bool top, bottom, sign = start && num_negative(c, f[0]);
    coef_parts(c, start ? f[0] : 0, pi_frac(c, f, start, n), &top, &bottom);
    items = top, dens = bottom;
    for (int i = start; i < n; i++) {
        if (below(c, f[i])) dens++;
        else items++, one = factor_level(c, f[i]);
    }
    if (dens || items > 1) return 2;
    if (items == 0) one = 5;
    return sign && one > 3 ? 3 : one;
}

static bool negative(ctx *c, ref t)
{
    if (is_num(c, t)) return num_negative(c, t);
    return nd(c, t)->kind == K_MUL && has_coef(c, list(c, nd(c, t)->a), nd(c, t)->n) &&
           num_negative(c, list(c, nd(c, t)->a)[0]);
}

static __attribute__((noinline)) void put_signed(const ctx *c, out_t *w, ref t, bool flip)
{
    if (num_negative(c, t) != flip) puts_(w, "-");
    put_rat_abs(w, val(c, t), dec_of(c, t), pt_of(c, t));
}

static void print_term(ctx *c, out_t *w, ref t, bool flip)
{
    if (is_num(c, t)) put_signed(c, w, t, flip);
    else if (nd(c, t)->kind == K_MUL || nd(c, t)->kind == K_POW) print_product(c, w, t, flip);
    else print(c, w, t);
}

static int level(ctx *c, ref r)
{
    if (r == SPARE) return 5;
    switch (nd(c, r)->kind) {
    case K_ADD: return 1;
    case K_MUL:
    case K_POW: return product_level(c, r);
    case K_NUM: {
        int l = put_rat_abs(NULL, val(c, r), dec_of(c, r), false);
        return num_negative(c, r) && l > 3 ? 3 : l;
    }
    case K_EQ: return 0;
    default: return 5;
    }
}

/* An opaque name or function, out of line (its locals stay out of print_'s recursive frame). */
static __attribute__((noinline)) void print_opaque(ctx *c, out_t *w, ref r)
{
    const node *x = nd(c, r);
    if (x->kind == K_ONAME) {
        puts_(w, x->id == ID_IND_I ? IND_I : x->id == ID_IND_J ? IND_J : NAMES[x->id].name);
        return;
    }
    if (x->id == ID_FACT) {
        print_in(c, w, x->a, level(c, x->a) < 5);
        puts_(w, "!");
        return;
    }
    puts_(w, NAMES[x->id].name);
    puts_(w, "(");
    print(c, w, x->a);
    if (nd(c, r)->b) {
        puts_(w, ",");
        print(c, w, nd(c, r)->b);
    }
    puts_(w, ")");
}

static void print_(ctx *c, out_t *w, ref r)
{
    const node *x = nd(c, r);
    if (w->full || r == SPARE) return;
    switch (x->kind) {
    case K_NUM: put_signed(c, w, r, false); return;
    case K_LIT: put(w, lit_text(c, x), x->n); return;
    case K_VAR:
        if (x->id == 26) puts_(w, "i");
        else {
            char ch = (char)('A' + x->id);
            put(w, &ch, 1);
        }
        return;
    case K_PI: puts_(w, PI_UTF8); return;
    case K_ONAME:
    case K_OFN: print_opaque(c, w, r); return;
    case K_FN:
        puts_(w, FNAME[x->id]);
        print_in(c, w, x->a, true);
        return;
    case K_EQ:
        print(c, w, x->a);
        puts_(w, "=");
        print(c, w, nd(c, r)->b);
        return;
    case K_ADD:
        for (int i = 0; i < x->n; i++) {
            ref t = list(c, nd(c, r)->a)[i];
            bool m = i > 0 && negative(c, t);
            if (i > 0) puts_(w, m ? "-" : "+");
            print_term(c, w, t, m);
        }
        return;
    case K_MUL:
    case K_POW: print_product(c, w, r, false); return;
    }
}

static void print(ctx *c, out_t *w, ref r)
{
    if (!enter(c)) return;              /* stopped: c->st is NO_ROOM, which finish() reports */
    print_(c, w, r);
    c->depth--;
}

/* ---- the API ---- */

static casim_status finish(ctx *c, ref n, char *out, size_t cap)
{
    out_t w = {out, cap, 0, false};
    if (cap == 0) return CASIM_TOO_LONG;
    out[0] = '\0';
    if (c->st == CASIM_OK && (n == SPARE || n == 0)) c->st = CASIM_NO_ROOM;     /* never an empty OK */
    if (c->st == CASIM_OK) {
        print(c, &w, n);                /* the depth guard may stop it: c->st is then NO_ROOM */
        if (w.full) c->st = CASIM_TOO_LONG;
    }
    if (c->st == CASIM_SYNTAX) {
        char d[12];
        int k = 0, e = c->errpos;
        do d[k++] = (char)('0' + e % 10); while ((e /= 10) && k < 11);
        while (k) put(&w, &d[--k], 1);
    } else if (c->st == CASIM_NOT_DIFFERENTIABLE) put(&w, c->bad, (size_t)c->badlen);
    if (w.full || c->st == CASIM_TOO_LONG || c->st == CASIM_NO_ROOM) out[0] = '\0';
    return c->st;
}

static void start(ctx *c, const char *eqn, int angle, void *arena, size_t arena_cap)
{
    uintptr_t p = (uintptr_t)arena, q = (p + 7u) & ~(uintptr_t)7u;
    size_t cap = arena_cap > q - p ? arena_cap - (q - p) : 0;
    memset(c, 0, sizeof *c);
    c->s = eqn;
    c->angle = angle & ~ANGLE_BITS;
    c->nm = (angle & ANGLE_DEC) ? NM_DEC : 0;
    c->mem = (unsigned char *)arena + (q - p);
    if (cap > 65535u * 8u) cap = 65535u * 8u;
    c->cap = c->top = cap & ~(size_t)7u;
    /* unit 0 is "none"; unit 1 is the spare leaf */
    if (c->cap < 16) {
        c->st = CASIM_NO_ROOM;
        return;
    }
    memset(c->mem, 0, 16);
    nd(c, SPARE)->kind = K_PI;
    c->used = 16;
    c->rand_id = c->seed_id = -1;
    for (int i = 0; i < (int)(sizeof NAMES / sizeof NAMES[0]); i++) {
        if (strcmp(NAMES[i].name, "RAND") == 0) c->rand_id = i;
        if (strcmp(NAMES[i].name, "SEED") == 0) c->seed_id = i;
    }
}

static __attribute__((noinline)) casim_status do_derive(const char *eqn, int var, int angle, char *out, size_t cap,
                                                         void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;                 /* review: no text is a bad argument */
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.var = var;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK) n = canon(&c, n);
    if (c.st == CASIM_OK) n = deriv(&c, n);
    return finish(&c, n, out, cap);
}

static __attribute__((noinline)) casim_status do_simplify(const char *eqn, int angle, char *out, size_t cap, void *arena,
                                                           size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;                 /* review: no text is a bad argument */
    if (angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK) n = canon(&c, n);
    return finish(&c, n, out, cap);
}

/* ---- expand and collect (unit CAS 003) ---- */

#define EXPAND_TERMS 64     /* more distinct terms than this cannot print in 191 bytes: stop before building */

static bool contains(const ctx *c, ref r, int var);

static bool contains_(const ctx *c, ref r, int var)
{
    const node *x = nd(c, r);
    switch (x->kind) {
    case K_VAR: return x->id == var;
    case K_FN: return contains(c, x->a, var);
    case K_OFN: return contains(c, x->a, var) || (x->b && contains(c, x->b, var));
    case K_POW:
    case K_EQ: return contains(c, x->a, var) || contains(c, x->b, var);
    case K_ADD:
    case K_MUL:
        for (int i = 0; i < x->n; i++)
            if (contains(c, list(c, x->a)[i], var)) return true;
        return false;
    default: return false;
    }
}

/* Whether var occurs in r (a guarded walk). */
static bool contains(const ctx *c, ref r, int var)
{
    bool v;
    if (r == 0 || r == SPARE) return false;
    if (!enter((ctx *)c)) return false;
    v = contains_(c, r, var);
    ((ctx *)c)->depth--;
    return v;
}

/* ---- show steps (work/steps-derive.md) ---- */

static bool model_ok(int m);

/* The walk over a derive's steps: each node's template line (its rule with the parts still to do), its parts' steps,
   then its result; CASIM_STEPS_ONE_LINE leaves the template lines out. The last step is the answer either way. It
   counts every step and notes step k. */
typedef struct {
    int k, at, flags;
    casim_step_info *info;
    ref r;                      /* step k's node */
} walk_t;

static const char *const RULE_NAME[] = {"SUM", "CONSTANT", "VARIABLE", "CONSTANT MULTIPLE", "PRODUCT", "POWER",
                                        "EXPONENTIAL", "GENERAL POWER", "CHAIN", "BOTH SIDES", "RECIPROCAL",
                                        "POLYNOMIAL", "CHECK", "INTEGER COEFFICIENTS", "COMMON FACTOR",
                                        "LINEAR FACTOR", "QUADRATIC FACTOR", "LINEAR", "QUADRATIC FORMULA", "LEFT",
                                        "ANSWER"};
static const char *const RULE_EXT_NAME[] = {"POLYNOMIAL PART", "FACTOR", "FORM", "CLEARED", "COVER-UP", "COEFFICIENTS",
                                               "PARTIAL FRACTIONS", "SPLIT", "LOG DERIVATIVE", "COMPLETE THE SQUARE",
                                               "ARCTANGENT", "SUBSTITUTION", "BY PARTS", "CYCLE", "PURE POWER",
                                               "BIQUADRATIC", "EIGENVECTOR"};

const char *casim_rule_name(int rule)
{
    if (rule >= 0 && rule < CASIM_RULE_FUNCTION) return RULE_NAME[rule];
    if (rule >= CASIM_RULE_EXT && rule < CASIM_RULE_EXT + (int)(sizeof RULE_EXT_NAME / sizeof RULE_EXT_NAME[0]))
        return RULE_EXT_NAME[rule - CASIM_RULE_EXT];
    if (rule >= CASIM_RULE_FUNCTION && rule < CASIM_RULE_FUNCTION + (int)(sizeof FNAME / sizeof FNAME[0]))
        return FNAME[rule - CASIM_RULE_FUNCTION];
    return "";
}

static bool is_var(const ctx *c, ref r)
{
    return nd(c, r)->kind == K_VAR && nd(c, r)->id == c->var;
}

/* whether var occurs in r: asked of r's children, as the walk has already entered r (asking of r itself would
   count r's level twice, and a derivative at the depth guard's edge would page as NO_ROOM) */
static __attribute__((noinline)) bool dep(ctx *c, ref r)
{
    const node *x = nd(c, r);
    switch (x->kind) {
    case K_VAR: return x->id == c->var;
    case K_FN: return contains(c, x->a, c->var);
    case K_POW:
    case K_EQ: return contains(c, x->a, c->var) || contains(c, x->b, c->var);
    case K_ADD:
    case K_MUL:
        for (int i = 0; i < x->n; i++)
            if (contains(c, list(c, x->a)[i], c->var)) return true;
        return false;
    default: return false;
    }
}

static __attribute__((noinline)) int rule_of(ctx *c, ref r)
{
    const node *x = nd(c, r);
    int n = 0;
    if (!dep(c, r)) return CASIM_RULE_CONSTANT;
    switch (x->kind) {
    case K_VAR: return CASIM_RULE_VARIABLE;
    case K_ADD: return CASIM_RULE_SUM;
    case K_EQ: return CASIM_RULE_BOTH_SIDES;
    case K_MUL:
        for (int i = 0; i < x->n; i++) n += contains(c, list(c, x->a)[i], c->var);
        return n == 1 ? CASIM_RULE_CONSTANT_MULTIPLE : CASIM_RULE_PRODUCT;
    case K_POW:
        if (!contains(c, x->b, c->var)) return CASIM_RULE_POWER;
        return contains(c, x->a, c->var) ? CASIM_RULE_GENERAL_POWER : CASIM_RULE_EXPONENTIAL;
    case K_FN: return is_var(c, x->a) ? CASIM_RULE_FUNCTION + x->id : CASIM_RULE_CHAIN;
    default: return CASIM_RULE_CONSTANT;
    }
}

/* r's i-th part under its rule (what its template differentiates), or 0 */
static __attribute__((noinline)) ref part(ctx *c, ref r, int rule, int i)
{
    const node *x = nd(c, r);
    switch (rule) {
    case CASIM_RULE_SUM: return i < x->n ? list(c, x->a)[i] : 0;
    case CASIM_RULE_PRODUCT:
    case CASIM_RULE_CONSTANT_MULTIPLE:
        for (int j = 0; j < x->n; j++)
            if (contains(c, list(c, x->a)[j], c->var) && i-- == 0) return list(c, x->a)[j];
        return 0;
    case CASIM_RULE_POWER: return i == 0 ? x->a : 0;
    case CASIM_RULE_EXPONENTIAL: return i == 0 ? x->b : 0;
    case CASIM_RULE_GENERAL_POWER: return i == 0 ? x->b : i == 1 ? x->a : 0;     /* v, then u, as the template */
    case CASIM_RULE_CHAIN: return i == 0 ? x->a : 0;
    case CASIM_RULE_BOTH_SIDES: return i == 0 ? x->a : i == 1 ? nd(c, r)->b : 0;
    default: return 0;
    }
}

/* whether r's rule has a template: a part that is not var itself (X^2, SIN(X), 3×X are one line) */
static bool has_template(ctx *c, ref r, int rule)
{
    ref p;
    for (int i = 0; (p = part(c, r, rule, i)) != 0; i++)
        if (!is_var(c, p)) return true;
    return false;
}

/* r, in parentheses when its level is below min. The steps' own (not print_in: another caller of print_in moved
   gcc's inlining of it in put_factor, and every level of a power chain's printing paid a frame for it on the S3) */
static __attribute__((noinline)) void put_whole(ctx *c, out_t *w, ref r, int min)
{
    bool paren = level(c, r) < min;
    if (paren) puts_(w, "(");
    print(c, w, r);
    if (paren) puts_(w, ")");
}

static void put_dvar(ctx *c, out_t *w, ref r)
{
    char d[6] = {'d', '/', 'd', (char)('A' + c->var), '(', '\0'};
    puts_(w, d);
    print(c, w, r);
    puts_(w, ")");
}

/* a product's template: Σ over its parts j of the product with factor j as d/dX(fj) */
static void put_product_rule(ctx *c, out_t *w, ref r)
{
    const node *x = nd(c, r);
    int n = x->n, start = has_coef(c, list(c, x->a), n), terms = 0;
    bool neg_ = start && num_negative(c, list(c, x->a)[0]);
    for (int j = start; j < n; j++) {
        int items = 0;
        if (!contains(c, list(c, x->a)[j], c->var)) continue;
        if (terms++ && !neg_) puts_(w, "+");
        if (start) {
            rat k = *val(c, list(c, x->a)[0]);
            if (k.p < 0) puts_(w, "-"), k.p = -k.p;
            if (!rat_is(&k, 1, 1)) {
                ref kn = num(c, &k);
                put_factor(c, w, kn, 2);
                items++;
            }
        }
        for (int i = start; i < n; i++) {          /* the numerator, d/dX(fj) in fj's place */
            if (i != j && below(c, list(c, x->a)[i])) continue;
            if (items++) puts_(w, TIMES);
            if (i == j) put_dvar(c, w, list(c, x->a)[i]);
            else put_factor(c, w, list(c, x->a)[i], 2);
        }
        if (!items) puts_(w, "1");
        for (int i = start; i < n; i++) {          /* then ÷ each other factor with a negative exponent */
            if (i == j || !below(c, list(c, x->a)[i])) continue;
            puts_(w, DIVIDE);
            put_factor(c, w, list(c, x->a)[i], 3);
        }
    }
}

/* r's template line's right side, by its rule */
static __attribute__((noinline, cold)) void put_template(ctx *c, out_t *w, ref r, int rule)
{
    const node *x = nd(c, r);
    ref t;
    switch (rule) {
    case CASIM_RULE_SUM:
        for (int i = 0; i < x->n; i++) {
            if (i) puts_(w, "+");
            put_dvar(c, w, list(c, x->a)[i]);
        }
        return;
    case CASIM_RULE_PRODUCT:
    case CASIM_RULE_CONSTANT_MULTIPLE: put_product_rule(c, w, r); return;
    case CASIM_RULE_POWER:          /* n×u^(n-1)×d/dX(u) */
        t = mul2(c, x->b, power(c, x->a, add2(c, x->b, small(c, C_M1))));
        break;
    case CASIM_RULE_EXPONENTIAL:    /* a^u×LN(a)×d/dX(u); 0^u is 0 where defined, as derive has it (LN(0) is a pole) */
        t = is_k(c, x->a, 0, 1) ? small(c, C_0) : mul2(c, r, fn(c, F_LN, x->a));
        break;
    case CASIM_RULE_GENERAL_POWER:  /* u^v×(d/dX(v)×LN(u)+v×d/dX(u)÷u) */
        put_whole(c, w, r, 2);
        puts_(w, TIMES "(");
        put_dvar(c, w, x->b);
        puts_(w, TIMES "LN(");
        print(c, w, x->a);
        puts_(w, ")+");
        put_whole(c, w, x->b, 2);
        puts_(w, TIMES);
        put_dvar(c, w, x->a);
        puts_(w, DIVIDE);
        put_whole(c, w, x->a, 5);                           /* the whole u: ÷(1÷X), not ÷X */
        puts_(w, ")");
        return;
    case CASIM_RULE_CHAIN: t = deriv_fn(c, r, small(c, C_1)); break;      /* f'(u)×d/dX(u) */
    case CASIM_RULE_BOTH_SIDES:
        put_dvar(c, w, x->a);
        puts_(w, "=");
        put_dvar(c, w, nd(c, r)->b);
        return;
    default: return;
    }
    if (c->st != CASIM_OK) return;
    put_whole(c, w, t, 2);
    puts_(w, TIMES);
    put_dvar(c, w, part(c, r, rule, 0));
}

/* r's recorded derivative (var's is 1, a constant's 0) */
static __attribute__((noinline)) ref step_after(ctx *c, ref r, int rule)
{
    if (rule == CASIM_RULE_VARIABLE) return small(c, C_1);
    if (rule == CASIM_RULE_CONSTANT) return small(c, C_0);
    for (ref s = c->step_last; s; s = step_at(c, s)->prev)
        if (step_at(c, s)->before == r) return step_at(c, s)->after;
    if (c->st == CASIM_OK) c->st = CASIM_NO_ROOM;       /* not recorded: the steps did not fit */
    return SPARE;
}

/* one line of the walk: counted, and noted when it is step k (printed after the walk, at depth 0, as plain derive
   prints its answer: printed inside the walk, the root's answer would start a level deeper) */
static __attribute__((noinline)) void emit(walk_t *W, ref r, int rule, int depth, int line)
{
    if (W->at++ != W->k) return;
    W->info->depth = depth;
    W->info->line = line;
    W->info->rule = rule;
    W->r = r;
}

/* step k's text, from what the walk noted */
static __attribute__((noinline)) void put_step(ctx *c, out_t *w, const casim_step_info *info, ref r)
{
    if (info->line == CASIM_STEP_RESULT && info->rule == CASIM_RULE_BOTH_SIDES) {
        print(c, w, step_after(c, r, info->rule));
        return;
    }
    if (info->rule != CASIM_RULE_BOTH_SIDES) {
        put_dvar(c, w, r);
        puts_(w, " = ");
    }
    if (info->line == CASIM_STEP_TEMPLATE) put_template(c, w, r, info->rule);
    else print(c, w, step_after(c, r, info->rule));
}

static void walk(ctx *c, ref r, int depth, walk_t *W)
{
    int rule;
    bool tmpl, one = W->flags & CASIM_STEPS_ONE_LINE;
    ref p;
    if (!enter(c)) return;
    rule = rule_of(c, r);
    tmpl = has_template(c, r, rule);
    if (tmpl && !one) emit(W, r, rule, depth, CASIM_STEP_TEMPLATE);
    if (tmpl)
        for (int i = 0; (p = part(c, r, rule, i)) != 0 && c->st == CASIM_OK; i++) walk(c, p, depth + 1, W);
    emit(W, r, rule, depth, CASIM_STEP_RESULT);         /* both ways the walk ends on the answer (abacus #6252) */
    c->depth--;
}

static casim_status do_isteps(const casim_req *rq, int k, int flags, casim_step_info *info, char *out, size_t cap,
                              void *arena, size_t arena_cap);

static casim_status do_ssteps(const casim_req *rq, walk_t *W, out_t *w, void *arena, size_t arena_cap);
static casim_status do_psteps(const casim_req *rq, walk_t *W, out_t *w, void *arena, size_t arena_cap);

static casim_status eigv_steps(const casim_req *rq, int k, casim_step_info *info, char *out, size_t cap, void *arena,
                                size_t arena_cap);
static inline __attribute__((always_inline)) casim_status step_(const casim_req *rq, int k, int flags,
                                                                casim_step_info *info, char *out, size_t cap,
                                                                void *arena, size_t arena_cap)
{
    ctx c;
    ref n = SPARE, root;
    out_t w = {out, cap, 0, false};
    walk_t W;
    casim_step_info none;
    if (!info) info = &none;
    if (rq && rq->op == CASIM_INTEGRATE) return do_isteps(rq, k, flags, info, out, cap, arena, arena_cap);
    if (rq && rq->op == CASIM_MATRIX) return eigv_steps(rq, k, info, out, cap, arena, arena_cap);
    memset(info, 0, sizeof *info);
    if (cap) out[0] = '\0';
    if (rq && rq->op == CASIM_SOLVE) {
        W.k = k, W.flags = flags, W.info = info;        /* five arguments: none on the stack (the S3 passes six) */
        return do_ssteps(rq, &W, &w, arena, arena_cap);
    }
    if (rq && rq->op == CASIM_PARTFRAC) {
        W.k = k, W.flags = flags, W.info = info;
        return do_psteps(rq, &W, &w, arena, arena_cap);
    }
    if (!rq || !rq->eqn || rq->op != CASIM_DERIVE || !model_ok(rq->model) || rq->var < 0 || rq->var > 25 ||
        rq->angle < CASIM_DEG || (rq->angle & ~ANGLE_BITS) > CASIM_GRAD)
        return CASIM_BAD_ARG;
    if (cap == 0 && k >= 0) return CASIM_TOO_LONG;
    start(&c, rq->eqn, rq->angle, arena, arena_cap);
    c.rtl = rq->model == CASIM_MODEL_STU;
    c.var = rq->var;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK) n = canon(&c, n);
    root = n;
    c.steps = true;
    if (c.st == CASIM_OK) n = deriv(&c, n);
    c.steps = false;
    if (c.st == CASIM_OK && (n == SPARE || n == 0)) c.st = CASIM_NO_ROOM;
    if (c.st != CASIM_OK) return cap ? finish(&c, n, out, cap) : c.st;       /* SYNTAX's place, a refused name */
    W.k = k, W.at = 0, W.flags = flags, W.info = info, W.r = 0;
    walk(&c, root, 0, &W);
    info->count = W.at;
    if (c.st == CASIM_OK && k >= W.at) c.st = CASIM_BAD_ARG;
    if (c.st == CASIM_OK && k >= 0) put_step(&c, &w, info, W.r);
    if (c.st == CASIM_OK && w.full) c.st = CASIM_TOO_LONG;
    if (c.st != CASIM_OK && cap) out[0] = '\0';
    return c.st;
}

/* CAS 019 rule 4: the points that carried a mark through casim's own texts (2., ÷3.) out of what a call returns: a
   point after a digit and before no digit. A decimal casim prints has a digit after its point. */
static casim_status unpoint(casim_status st, char *out, size_t cap)
{
    char *r = out, *w = out;
    if (!cap) return st;
    for (; *r; r++)
        if (!(*r == '.' && r > out && digit(r[-1]) && !digit(r[1]))) *w++ = *r;
    *w = '\0';
    return st;
}

/* Show steps; CAS 019 rule 4's points out of the page. step_ is inline and the walks inside call casim_step, as
   before 019, so a page's stack has one frame here, not a wrapper's beside step_'s (taking the points out twice is
   taking them out once) */
casim_status casim_step(const casim_req *rq, int k, int flags, casim_step_info *info, char *out, size_t cap,
                        void *arena, size_t arena_cap)
{
    return unpoint(step_(rq, k, flags, info, out, cap, arena, arena_cap), out, cap);
}

/* Whether expand opens r (a sum): every sum, or with collect's variable, a sum that holds it. */
static bool opens(ctx *c, ref r)
{
    return nd(c, r)->kind == K_ADD && !impure(c, r) && (c->sub_var < 0 || contains(c, r, c->sub_var));
}

/* A sum's terms as expand multiplies them: each term, or with collect's variable, the terms that hold it
   and one block of the rest (so (X+Y+1)^2 is X^2+2×X×(Y+1)+(Y+1)^2, the coefficients not expanded). */
static int blocks(ctx *c, ref s, ref *out)
{
    const node *x = nd(c, s);
    int n = 0, nr = 0;
    ref rest = 0;
    if (c->sub_var < 0) {                   /* expand: every term (no list for the rest) */
        memcpy(out, list(c, x->a), (size_t)x->n * sizeof(ref));
        return x->n;
    }
    if (!(rest = grab(c, (size_t)x->n * sizeof(ref)))) return 0;
    for (int i = 0; i < x->n; i++) {
        ref t = list(c, nd(c, s)->a)[i];
        if (c->sub_var < 0 || contains(c, t, c->sub_var)) out[n++] = t;
        else list(c, rest)[nr++] = t;
    }
    if (nr) out[n++] = add(c, list(c, rest), nr);
    return n;
}

static bool too_many(ctx *c, long terms)
{
    if (terms <= EXPAND_TERMS) return false;
    if (c->st == CASIM_OK) c->st = CASIM_TOO_LONG;
    return true;
}

/* C(n, k) exactly, or -1 past 2^62. */
static int64_t binom(int n, int k)
{
    int64_t r = 1;
    if (k < 0 || k > n) return 0;
    if (k > n - k) k = n - k;
    for (int i = 0; i < k; i++) {
        int64_t t, g;
        if (!mul64(&t, r, n - i)) {
            /* divide first where it divides: r × (n-i) / (i+1) */
            g = gcd64(r, i + 1);
            if (!mul64(&t, r / g, (n - i) / ((i + 1) / g)) || (n - i) % ((i + 1) / g)) return -1;
            r = t;
            continue;
        }
        r = t / (i + 1);
    }
    return r;
}

/* (t1+…+tm)^n by the multinomial theorem: a term for each k1+…+km = n, its coefficient n!/(k1!…km!)
   (a product of binomials), its factors t_i^k_i. The compositions are counted first and walked in a loop. */
static __attribute__((noinline)) ref multinomial(ctx *c, ref s, int n)
{
    ref tl = grab(c, EXPAND_TERMS * sizeof(ref)), kl = grab(c, EXPAND_TERMS * sizeof(int)), terms, *t;
    int m, *k, nt = 0;
    int64_t count;
    if (!tl || !kl || too_many(c, nd(c, s)->n)) return SPARE;
    t = list(c, tl);                    /* in the arena: off the stack (review: 608 bytes of frame) */
    k = (int *)(void *)list(c, kl);
    m = blocks(c, s, t);
    count = binom(n + m - 1, m - 1);
    if (m == 0 || count < 0 || too_many(c, count)) {
        if (c->st == CASIM_OK) c->st = CASIM_TOO_LONG;      /* a count past 2^62 too (review) */
        return SPARE;
    }
    if (!(terms = grab(c, (size_t)count * sizeof(ref)))) return SPARE;
    for (int i = 0; i < m; i++) k[i] = 0;
    k[0] = n;
    for (;;) {
        /* the term for k[0..m) */
        ref f = grab(c, (size_t)(m + 1) * sizeof(ref));
        int left = n, nf = 0;
        rat co;
        rat_int(&co, 1);
        if (!f) return SPARE;
        for (int i = 0; i < m; i++) {
            int64_t b = binom(left, k[i]);
            rat br;
            if (b < 0 || !rat_make(&br, b, 1) || !rat_mul(&co, &co, &br)) {
                if (c->st == CASIM_OK) c->st = CASIM_TOO_LONG;
                return SPARE;
            }
            left -= k[i];
            if (k[i]) {
                rat e;
                rat_int(&e, k[i]);
                list(c, f)[nf++] = power(c, t[i], num(c, &e));
            }
        }
        list(c, f)[nf++] = num(c, &co);
        list(c, terms)[nt++] = mul(c, list(c, f), nf);
        /* the next composition: move one from the last nonzero place but the final one onward */
        {
            int j = m - 2;
            while (j >= 0 && k[j] == 0) j--;
            if (j < 0) break;
            k[j]--;
            k[j + 1] = k[m - 1] + 1;
            if (j + 1 != m - 1) k[m - 1] = 0;
        }
        if (c->st != CASIM_OK || nt >= count) break;
    }
    return add(c, list(c, terms), nt);
}

static ref expand(ctx *c, ref r);

/* A product's expansion: its factors expanded, then every opened sum multiplied out (none when a factor is
   impure: no distribution over a draw, none of a draw over a sum). */
static __attribute__((noinline)) ref expand_mul(ctx *c, ref r)
{
    int n = nd(c, r)->n, nterms = 1, nk = 0;
    ref fl = grab(c, (size_t)n * sizeof(ref)), keep, acc;
    bool pure = true;
    if (!fl) return SPARE;
    for (int i = 0; i < n; i++) {
        ref e = expand(c, list(c, nd(c, r)->a)[i]);
        list(c, fl)[i] = e;
        if (impure(c, e)) pure = false;
    }
    if (!pure) return mul(c, list(c, fl), n);
    {
        /* the expanded factors, products opened (an expanded power can be a coefficient times a power) */
        ref ff;
        int m = flatten(c, list(c, fl), n, K_MUL, &ff);
        if (m < 0) return SPARE;
        fl = ff;
        memmove(list(c, fl), list(c, fl) + 1, (size_t)m * sizeof(ref));
        n = m;
    }
    if (c->sub_var < 0) {
        /* the denominator: every factor with a negative whole exponent, joined and expanded as one (a÷(b+c)
           stays a quotient, its divisor expanded: X÷((Y+1)×(Y-1)) is X÷(Y^2-1)) */
        int nd_ = 0, sums = 0;
        ref dl = 0;
        for (int i = 0; i < n; i++) {
            ref f = list(c, fl)[i];
            if (below(c, f)) {
                if (!dl && !(dl = grab(c, (size_t)n * sizeof(ref)))) return SPARE;
                rat e = *val(c, nd(c, f)->b);
                e.p = -e.p;
                sums += nd(c, nd(c, f)->a)->kind == K_ADD;
                list(c, dl)[nd_++] = power(c, nd(c, f)->a, num(c, &e));
            }
        }
        if (sums && !(nd_ == 1 && n == 1)) {
            ref den = power(c, expand(c, mul(c, list(c, dl), nd_)), small(c, C_M1));
            int k = 0;
            for (int i = 0; i < n; i++)
                if (!below(c, list(c, fl)[i])) list(c, fl)[k++] = list(c, fl)[i];
            list(c, fl)[k++] = den;
            n = k;
        }
    }
    /* the factors that stay, and the sums opened */
    if (!(keep = grab(c, (size_t)n * sizeof(ref)))) return SPARE;
    for (int i = 0; i < n; i++)
        if (!opens(c, list(c, fl)[i])) list(c, keep)[nk++] = list(c, fl)[i];
    acc = mul(c, list(c, keep), nk);
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        ref sum = list(c, fl)[i], bl, *b, nl;
        int nb, na, k = 0;
        const ref *at;
        ref one = acc;
        if (!opens(c, sum)) continue;
        if (too_many(c, nd(c, sum)->n) || !(bl = grab(c, EXPAND_TERMS * sizeof(ref)))) return SPARE;
        b = list(c, bl);
        nb = blocks(c, sum, b);
        na = nd(c, acc)->kind == K_ADD ? nd(c, acc)->n : 1;
        nterms = na * nb;
        if (too_many(c, nterms)) return SPARE;
        if (!(nl = grab(c, (size_t)nterms * sizeof(ref)))) return SPARE;
        at = nd(c, acc)->kind == K_ADD ? list(c, nd(c, acc)->a) : &one;
        for (int p = 0; p < na; p++)
            for (int q = 0; q < nb; q++) {
                ref t = mul2(c, at[p], b[q]);
                list(c, nl)[k++] = t;
            }
        acc = add(c, list(c, nl), k);
    }
    return acc;
}

static ref expand_(ctx *c, ref r)
{
    const node *x = nd(c, r);
    switch (x->kind) {
    case K_ADD: {
        int n = x->n;
        ref l = grab(c, (size_t)n * sizeof(ref));
        if (!l) return SPARE;
        for (int i = 0; i < n; i++) {
            ref e = expand(c, list(c, nd(c, r)->a)[i]);
            list(c, l)[i] = e;
        }
        return add(c, list(c, l), n);
    }
    case K_MUL: return expand_mul(c, r);
    case K_POW: {
        ref b = expand(c, x->a), e = nd(c, r)->b, p;
        long k = 0;
        if (is_num(c, e) && rat_whole(val(c, e), &k) && k >= 2 && opens(c, b)) return multinomial(c, b, (int)k);
        if (k <= -1 && c->sub_var < 0 && is_num(c, e) && rat_whole(val(c, e), &k) && opens(c, b)) {
            /* a sum to a negative whole power: the inverse of its positive power, expanded */
            ref pos = k == -1 ? b : multinomial(c, b, (int)-k);
            return power(c, pos, small(c, C_M1));
        }
        p = power(c, b, e);
        /* a whole power of a product distributes: its factors may be sums to open */
        if (nd(c, p)->kind == K_MUL && p != r) return expand(c, p);
        return p;
    }
    case K_FN:
        if (c->sub_var >= 0) return r;          /* collect: a function's argument is the remainder's */
        return fn(c, x->id, expand(c, x->a));
    case K_OFN: {
        ref a, b, o;
        if (c->sub_var >= 0) return r;
        a = expand(c, x->a);
        b = nd(c, r)->b ? expand(c, nd(c, r)->b) : 0;
        o = mk(c, K_OFN, a, b);
        if (o != SPARE) nd(c, o)->id = nd(c, r)->id;
        return o;
    }
    case K_EQ: {
        ref a = expand(c, x->a), b = expand(c, nd(c, r)->b);
        return mk(c, K_EQ, a, b);
    }
    default: return r;
    }
}

/* ---- reclaiming a step's garbage ---- */

/* Copies the part of v allocated since mark to the arena's end, its references already pointing where the
   block will be once it is slid down to mark (by `shift` units); nodes older than mark stay where they are.
   A copied node is left as K_FWD pointing at its copy, so a shared node is copied once. */
static ref copy_up(ctx *c, ref v, ref mark, ref shift)
{
    node *x;
    ref r;
    if (v == 0 || v == SPARE || v < mark || c->st != CASIM_OK) return v;
    x = nd(c, v);
    if (x->kind == K_FWD) return x->a;
    if (!enter(c)) return SPARE;
    if ((r = grab(c, sizeof(node))) == 0) {
        c->depth--;
        return SPARE;
    }
    *nd(c, r) = *nd(c, v);
    switch (nd(c, v)->kind) {
    case K_NUM: {
        ref q = grab(c, sizeof(rat));
        if (!q) break;
        *rt(c, q) = *rt(c, nd(c, v)->a);
        nd(c, r)->a = nd(c, v)->a < mark ? nd(c, v)->a : (ref)(q - shift);
        break;
    }
    case K_FN:
    case K_OFN:
    case K_POW:
    case K_EQ: {
        ref a = nd(c, v)->a, b = nd(c, v)->b, na, nb;
        if (nd(c, v)->kind != K_FN) b = nd(c, v)->b;
        nd(c, v)->kind = K_FWD;             /* forward before the children: a cycle cannot arise, but a
                                               shared child below must not see a half-copied parent */
        nd(c, v)->a = (ref)(r - shift);
        na = copy_up(c, a, mark, shift);
        nb = b ? copy_up(c, b, mark, shift) : 0;
        nd(c, r)->a = na;
        nd(c, r)->b = nb;
        c->depth--;
        return (ref)(r - shift);
    }
    case K_ADD:
    case K_MUL: {
        int n = nd(c, v)->n;
        ref l = nd(c, v)->a, nl = l < mark ? l : grab(c, (size_t)n * sizeof(ref));
        if (!nl) break;
        nd(c, v)->kind = K_FWD;
        nd(c, v)->a = (ref)(r - shift);
        if (l >= mark) {
            for (int i = 0; i < n; i++) {
                ref k = copy_up(c, list(c, l)[i], mark, shift);
                list(c, nl)[i] = k;
            }
            nd(c, r)->a = (ref)(nl - shift);
        }
        c->depth--;
        return (ref)(r - shift);
    }
    default: break;                         /* leaves: VAR, PI, ONAME, LIT (a is a text offset) */
    }
    nd(c, v)->kind = K_FWD;
    nd(c, v)->a = (ref)(r - shift);
    c->depth--;
    return (ref)(r - shift);
}

/* Keeps v and frees everything else allocated since mark (bytes): v's new part is copied up, the caches
   are moved or dropped, and the copy is slid down to mark. Returns v where it now is. */
static ref compact(ctx *c, size_t mark, ref v)
{
    size_t start = c->used, size;
    ref m = (ref)(mark / 8u), shift, nv;
    if (c->st != CASIM_OK || mark >= start || v == 0 || v == SPARE) return v;
    shift = (ref)((start - mark) / 8u);
    nv = copy_up(c, v, m, shift);
    if (c->st != CASIM_OK) return SPARE;
    /* the caches: a moved constant keeps its place, a dropped one is made again when needed */
    for (int k = 0; k < SMALL; k++)
        if (c->small[k] >= m) c->small[k] = nd(c, c->small[k])->kind == K_FWD ? nd(c, c->small[k])->a : 0;
    if (c->pi >= m) c->pi = nd(c, c->pi)->kind == K_FWD ? nd(c, c->pi)->a : 0;
    size = c->used - start;
    memmove(c->mem + mark, c->mem + start, size);
    c->used = mark + size;
    return nv;
}

#define COMPACT_AT 512          /* bytes of garbage a step must leave before it is worth reclaiming */

/* r expanded (a guarded walk); with c->sub_var set (collect), only where that variable is. Each step's
   garbage is reclaimed: an expansion's intermediate products and sums would otherwise fill the arena. */
static ref expand(ctx *c, ref r)
{
    ref v;
    size_t mark = c->used;
    if (c->st != CASIM_OK) return SPARE;
    if (!enter(c)) return SPARE;
    v = expand_(c, r);
    if (c->depth > 1 && c->used - mark > COMPACT_AT) v = compact(c, mark, v);    /* not the last step: no gain */
    c->depth--;
    return v;
}

/* expand until nothing changes: a product made while distributing can merge into a sum or a new
   denominator (SQRT(X+1)×SQRT(X+1) is X+1), which the next round opens (review: 7-19 in 5,000 were not
   fixed points). Each round's garbage is reclaimed; a few rounds always settle. */
static ref expand_fully(ctx *c, ref n)
{
    size_t mark = c->used;
    for (int round = 0; round < 8 && c->st == CASIM_OK; round++) {
        ref m = expand(c, n);
        if (c->st != CASIM_OK) return SPARE;
        if (cmp(c, m, n) == 0) return m;
        n = compact(c, mark, m);
    }
    return n;
}

/* A term as c×var^k: its k and its coefficient; false when var is in it other than as a whole power. */
static bool as_power(ctx *c, ref t, int var, long *k, ref *co)
{
    const node *x = nd(c, t);
    if (!contains(c, t, var)) {
        *k = 0, *co = t;
        return true;
    }
    if (x->kind == K_VAR) {
        *k = 1, *co = small(c, C_1);
        return true;
    }
    if (x->kind == K_POW && nd(c, x->a)->kind == K_VAR && is_num(c, x->b) && rat_whole(val(c, x->b), k)) {
        *co = small(c, C_1);
        return true;
    }
    if (x->kind == K_MUL) {
        int n = x->n, at = -1, nr = 0;
        ref rest;
        for (int i = 0; i < n; i++)
            if (contains(c, list(c, x->a)[i], var)) {
                if (at >= 0) return false;
                at = i;
            }
        if (!as_power(c, list(c, x->a)[at], var, k, co) || !is_k(c, *co, 1, 1)) return false;
        if (!(rest = grab(c, (size_t)n * sizeof(ref)))) return false;
        for (int i = 0; i < n; i++)
            if (i != at) list(c, rest)[nr++] = list(c, nd(c, t)->a)[i];
        *co = mul(c, list(c, rest), nr);
        return true;
    }
    return false;
}

typedef struct {
    long k;
    ref c;
} cterm;

/* var^k (k not 0): X, X^2, X^(-2). */
static void put_power(out_t *w, int var, long k)
{
    char ch = (char)('A' + var), buf[24];
    put(w, &ch, 1);
    if (k == 1) return;
    puts_(w, k < 0 ? "^(-" : "^");
    put(w, buf, (size_t)i64_text(buf, k < 0 ? -k : k));
    if (k < 0) puts_(w, ")");
}

/* c×var^k as one product, var^k its last factor, so a fraction folds as the product's own do: X÷4, 7×SGN(2)×X÷2
   (CAS 019, abacus #8557 Q1: no k÷d×u form). Out of line: its list stays off put_cterm's frame. */
static __attribute__((noinline)) ref cterm_product(ctx *c, ref co, int var, long k)
{
    const node *x = nd(c, co);
    int n = x->kind == K_MUL ? x->n : 1;
    ref l = grab(c, (size_t)(n + 1) * sizeof(ref)), e;
    rat kr;
    if (!l) return SPARE;
    if (x->kind == K_MUL) memcpy(list(c, l), list(c, nd(c, co)->a), (size_t)n * sizeof(ref));
    else list(c, l)[0] = co;
    rat_int(&kr, k);
    e = power(c, leaf(c, K_VAR, var), num(c, &kr));
    list(c, l)[n] = e;
    return flat_node(c, K_MUL, l, n + 1);
}

/* One c×var^k term of the collected form (#4264 point 5): first is whether it leads the output. */
static void put_cterm(ctx *c, out_t *w, const cterm *t, int var, bool first)
{
    bool sum = nd(c, t->c)->kind == K_ADD, neg_ = !sum && negative(c, t->c);
    if (!first || neg_) puts_(w, neg_ ? "-" : "+");      /* no leading + */
    if (sum) {
        puts_(w, "(");
        print(c, w, t->c);
        puts_(w, ")");
    } else if (t->k != 0 && (is_k(c, t->c, 1, 1) || is_k(c, t->c, -1, 1))) {
        put_power(w, var, t->k);
        return;
    } else if (t->k > 0 && !(c->nm & NM_DEC)) {
        ref p = cterm_product(c, t->c, var, t->k);
        if (p != SPARE) print_product(c, w, p, neg_);
        return;
    } else print_term(c, w, t->c, neg_);
    if (t->k != 0) {
        puts_(w, TIMES);
        put_power(w, var, t->k);
    }
}

/* The collected form of one side: Σ c_k × var^k in descending k, then the remainder after the lowest k. */
static void put_collected(ctx *c, out_t *w, ref r, int var)
{
    const node *x = nd(c, r);
    int n = x->kind == K_ADD ? x->n : 1, nc = 0, nr = 0;
    ref one = r, cl = grab(c, (size_t)n * sizeof(cterm) + 8), rl = grab(c, (size_t)n * sizeof(ref));
    cterm *ct;
    const ref *terms = x->kind == K_ADD ? list(c, x->a) : &one;
    if (!cl || !rl || c->st != CASIM_OK) return;
    ct = (cterm *)(void *)list(c, cl);
    for (int i = 0; i < n; i++) {
        long k;
        ref co;
        if (!impure(c, terms[i]) && as_power(c, terms[i], var, &k, &co)) {     /* a draw is never grouped */
            int j = 0;
            while (j < nc && ct[j].k != k) j++;
            if (j == nc) ct[nc++] = (cterm){k, co};
            else ct[j].c = add2(c, ct[j].c, co);
        } else list(c, rl)[nr++] = terms[i];
    }
    /* descending k (insertion sort: few terms) */
    for (int i = 1; i < nc; i++) {
        cterm v = ct[i];
        int j = i;
        while (j > 0 && ct[j - 1].k < v.k) ct[j] = ct[j - 1], j--;
        ct[j] = v;
    }
    /* a sum c_k as a factor reads back made primitive, which can merge a run its sum left apart: so it is
       printed as that, and collecting again changes nothing (delta review: 547 in 20,000) */
    for (int i = 0; c->apart && i < nc; i++)
        if (nd(c, ct[i].c)->kind == K_ADD) ct[i].c = mul(c, &ct[i].c, 1);
    {
        bool first = true;
        for (int i = 0; i < nc && c->st == CASIM_OK; i++) {
            if (is_k(c, ct[i].c, 0, 1)) continue;
            put_cterm(c, w, &ct[i], var, first);
            first = false;
        }
        if (nr) {
            ref rem = add(c, list(c, rl), nr);
            const node *y = nd(c, rem);
            if (!first && !(y->kind == K_ADD ? negative(c, list(c, y->a)[0]) : negative(c, rem))) puts_(w, "+");
            print(c, w, rem);
            first = false;
        }
        if (first) puts_(w, "0");
    }
}

/* ---- the API: CAS 003 ---- */

#define SLOT 192                /* an equation slot with its NUL: expand, collect and subst fit it or stop */

static __attribute__((noinline)) casim_status do_expand(const char *eqn, int angle, char *out, size_t cap, void *arena,
                                                         size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;                 /* review: no text is a bad argument */
    if (angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    c.sub_var = -1;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK) n = compact(&c, 16, canon(&c, n));     /* the raw tree is garbage now */
    if (c.st == CASIM_OK) n = expand_fully(&c, n);
    return finish(&c, n, out, cap < SLOT ? cap : SLOT);
}

static __attribute__((noinline)) casim_status do_collect(const char *eqn, int var, int angle, char *out, size_t cap,
                                                          void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE;
    out_t w = {out, cap < SLOT ? cap : SLOT, 0, false};
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;                 /* review: no text is a bad argument */
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    c.sub_var = var;                    /* expand only where var is */
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK) n = compact(&c, 16, canon(&c, n));     /* the raw tree is garbage now */
    if (c.st == CASIM_OK) n = expand_fully(&c, n);
    if (c.st != CASIM_OK || cap == 0) return finish(&c, n, out, cap < SLOT ? cap : SLOT);
    if (nd(&c, n)->kind == K_EQ) {
        put_collected(&c, &w, nd(&c, n)->a, var);
        puts_(&w, "=");
        put_collected(&c, &w, nd(&c, n)->b, var);
    } else put_collected(&c, &w, n, var);
    if (w.full && c.st == CASIM_OK) c.st = CASIM_TOO_LONG;
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, cap < SLOT ? cap : SLOT);
    return CASIM_OK;
}

static __attribute__((noinline)) casim_status do_subst(const char *eqn, int var, const char *repl, int angle, char *out,
                                                        size_t cap, void *arena, size_t arena_cap, bool rtl,
                                                        bool repl_rtl)
{
    ctx c;
    ref n = SPARE, rr;
    int chars = 0;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;                 /* review: no text is a bad argument */
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD || !repl) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st != CASIM_OK) return finish(&c, n, out, cap < SLOT ? cap : SLOT);
    /* the replacement: a second text, its literals marked (id 1), its SYNTAX offset counted as if the call
       were eqn + "|" + repl (#4264 point 6) */
    for (const char *p = eqn; *p; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    c.s2 = repl;
    c.s = repl;
    c.no_eq = true;                     /* a replacement is an expression, not an equation (review) */
    c.rtl = repl_rtl;                   /* read as its own model (CAS 004) */
    rr = parse(&c);
    c.rtl = rtl;
    c.s = eqn;
    if (c.st == CASIM_SYNTAX) c.errpos += chars + 1;
    if (c.st != CASIM_OK) return finish(&c, rr, out, cap < SLOT ? cap : SLOT);
    rr = canon(&c, rr);
    c.sub_var = var;
    c.sub_val = rr;
    n = canon(&c, n);
    if (c.st == CASIM_OK && c.sub_count > 1 && impure(&c, rr)) {
        /* a draw copied: refused (#4264 point 2) */
        c.st = CASIM_NOT_DIFFERENTIABLE;
        c.bad = strstr(repl, "SEED(") ? "SEED" : "RAND";
        c.badlen = 4;
    }
    return finish(&c, n, out, cap < SLOT ? cap : SLOT);
}

/* ---- the API ---- */

casim_status casim_derive(const char *eqn, int var, int angle, char *out, size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(do_derive(eqn, var, angle, out, cap, arena, arena_cap, false), out, cap);
}

casim_status casim_simplify(const char *eqn, int angle, char *out, size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(do_simplify(eqn, angle, out, cap, arena, arena_cap, false), out, cap);
}

casim_status casim_expand(const char *eqn, int angle, char *out, size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(do_expand(eqn, angle, out, cap, arena, arena_cap, false), out, cap);
}

casim_status casim_collect(const char *eqn, int var, int angle, char *out, size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(do_collect(eqn, var, angle, out, cap, arena, arena_cap, false), out, cap);
}

casim_status casim_subst(const char *eqn, int var, const char *repl, int angle, char *out, size_t cap, void *arena,
                         size_t arena_cap)
{
    return unpoint(do_subst(eqn, var, repl, angle, out, cap, arena, arena_cap, false, false), out, cap);
}

/* A model the core stamps (unit 031), or 0 (read as 35). */
static bool model_ok(int m)
{
    return m == 0 || m == CASIM_MODEL_STU || m == CASIM_MODEL_33 || m == CASIM_MODEL_35;
}

/* CAS 004: one call for the calculator's menu, each text read as its stamp. */
const char *casim_version(void)
{
    return CASIM_VERSION;
}

/* each public op's body, unstripped: casim_run strips once (CAS 019 rule 4) */
static casim_status solve_(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                           size_t arena_cap);
static casim_status integrate_(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                               size_t arena_cap);
static casim_status factor_(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                            size_t arena_cap);
static casim_status defint_(const char *eqn, int var, const char *lo, const char *hi, int model, int angle, char *out,
                            size_t cap, void *arena, size_t arena_cap);
static casim_status pdiv_(const char *eqn, int var, const char *repl, int model, int repl_model, int angle, char *out,
                          size_t cap, void *arena, size_t arena_cap);
static casim_status pgcd_(const char *eqn, int var, const char *repl, int model, int repl_model, int angle, char *out,
                          size_t cap, void *arena, size_t arena_cap);
static casim_status cancel_(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                            size_t arena_cap);
static casim_status partfrac_(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                              size_t arena_cap);
static casim_status taylor_(const char *eqn, int var, const char *point, int n, int model, int angle, char *out,
                            size_t cap, void *arena, size_t arena_cap);
static casim_status sum_(const char *eqn, int var, const char *lo, const char *hi, int model, int angle, char *out,
                         size_t cap, void *arena, size_t arena_cap);
static casim_status limit_(const char *eqn, int var, const char *point, const char *side, int model, int angle, char *out,
                           size_t cap, void *arena, size_t arena_cap);

static casim_status do_matrix(const char *eqn, int angle, char *out, size_t cap, void *arena, size_t arena_cap,
                              bool rtl);

static inline __attribute__((always_inline)) casim_status run_(const casim_req *rq, int angle, char *out, size_t cap,
                                                               void *arena, size_t arena_cap)
{
    bool rtl;
    if (cap) out[0] = '\0';
    if (!rq || !model_ok(rq->model)) return CASIM_BAD_ARG;
    rtl = rq->model == CASIM_MODEL_STU;
    switch (rq->op) {
    case CASIM_DERIVE: return do_derive(rq->eqn, rq->var, angle, out, cap, arena, arena_cap, rtl);
    case CASIM_SIMPLIFY: return do_simplify(rq->eqn, angle, out, cap, arena, arena_cap, rtl);
    case CASIM_EXPAND: return do_expand(rq->eqn, angle, out, cap, arena, arena_cap, rtl);
    case CASIM_COLLECT: return do_collect(rq->eqn, rq->var, angle, out, cap, arena, arena_cap, rtl);
    case CASIM_SOLVE: return solve_(rq->eqn, rq->var, rq->model, angle, out, cap, arena, arena_cap);
    case CASIM_INTEGRATE: return integrate_(rq->eqn, rq->var, rq->model, angle, out, cap, arena, arena_cap);
    case CASIM_FACTOR: return factor_(rq->eqn, rq->var, rq->model, angle, out, cap, arena, arena_cap);
    case CASIM_DEFINT: return defint_(rq->eqn, rq->var, rq->repl, rq->repl2, rq->model, angle, out, cap, arena, arena_cap);
    case CASIM_PDIV:
        return pdiv_(rq->eqn, rq->var, rq->repl, rq->model, rq->repl_model, angle, out, cap, arena, arena_cap);
    case CASIM_PGCD:
        return pgcd_(rq->eqn, rq->var, rq->repl, rq->model, rq->repl_model, angle, out, cap, arena, arena_cap);
    case CASIM_CANCEL: return cancel_(rq->eqn, rq->var, rq->model, angle, out, cap, arena, arena_cap);
    case CASIM_PARTFRAC: return partfrac_(rq->eqn, rq->var, rq->model, angle, out, cap, arena, arena_cap);
    case CASIM_TAYLOR: {
        /* the order as text in repl2 (work/014 rule 1 (b): casim_req unchanged): a whole number, else BAD_ARG */
        int n = 0;
        const char *p = rq->repl2;
        if (cap) out[0] = '\0';
        if (!p || !*p) return CASIM_BAD_ARG;
        for (; *p; p++) {
            if (*p < '0' || *p > '9' || n > 99) return CASIM_BAD_ARG;
            n = n * 10 + (*p - '0');
        }
        return taylor_(rq->eqn, rq->var, rq->repl, n, rq->model, angle, out, cap, arena, arena_cap);
    }
    case CASIM_MATRIX:      /* CAS 055: EIGENVALUES reads the complex bit as solve does: none in model 33 */
        return do_matrix(rq->eqn, rq->model == CASIM_MODEL_33 ? angle & ~ANGLE_CX : angle, out, cap, arena, arena_cap, rtl);
    case CASIM_SUM:
        return sum_(rq->eqn, rq->var, rq->repl, rq->repl2, rq->model, angle, out, cap, arena, arena_cap);
    case CASIM_LIMIT:
        return limit_(rq->eqn, rq->var, rq->repl, rq->repl2 ? rq->repl2 : "", rq->model, angle, out, cap,
                           arena, arena_cap);
    case CASIM_SUBST:
        if (!model_ok(rq->repl_model)) return CASIM_BAD_ARG;
        return do_subst(rq->eqn, rq->var, rq->repl, angle, out, cap, arena, arena_cap, rtl,
                        rq->repl_model == CASIM_MODEL_STU);
    default: return CASIM_BAD_ARG;
    }
}

/* Whether an answer's text holds a decimal: a point, or a digit's E (1E-15) */
static __attribute__((noinline)) bool has_decimal(const char *s)
{
    for (const char *t = s; *t; t++)
        if (*t == '.' || (*t == 'E' && t > s && digit(t[-1]))) return true;
    return false;
}

/* CAS 004's one call. CAS 019 rule 5: when fractions don't fit (TOO_LONG, NO_ROOM), the run again by CAS 002's rule
   (→DEC's). Its status is the answer's (abacus #8764: it is 4f24e3e's path, and a search that finished says so), and
   an answer from it that holds a decimal is DECIMAL_FORM, so the screen can say why; one with none is the text
   fractions would print, OK. */
casim_status casim_run(const casim_req *rq, char *out, size_t cap, void *arena, size_t arena_cap)
{
    casim_status st;
    bool fell = false;
    if (cap) out[0] = '\0';
    if (!rq) return CASIM_BAD_ARG;
    /* run_ is inline at both calls, so an op's stack has casim_run's one frame, 64 B on the S3 as before 019 (run_
       out of line was 32 + 80; one call in a loop, 96): 1,011 B of text for 32 B of every op's stack */
    st = run_(rq, rq->angle, out, cap, arena, arena_cap);
    if ((st == CASIM_TOO_LONG || st == CASIM_NO_ROOM) && !(rq->angle & ANGLE_DEC))
        fell = true, st = run_(rq, rq->angle | ANGLE_DEC, out, cap, arena, arena_cap);
    st = unpoint(st, out, cap);
    return fell && st == CASIM_OK && cap && has_decimal(out) ? CASIM_DECIMAL_FORM : st;
}

/* ---- solve (unit CAS 005) ---- */

/* The real roots of a polynomial in var with exact rational coefficients, cleared to a primitive integer
   polynomial f (degree <= 12, |coefficients| <= 10^7, else NO_ROOM). Its linear and quadratic factors over Q
   are found from numeric candidates (Aberth's method in double, a cluster's centroid polished by Newton on a
   derivative) and verified only by exact division, which also gives each factor's multiplicity; a candidate
   the numbers miss can only weaken SOLVED to PARTIAL, never print a wrong root. int64 is enough: every
   polynomial divided is a factor of f, so by Mignotte's bound its coefficients are at most 1.16E10, and
   every intermediate of a division by a true factor stays under 3.3E17 (docs; abacus #4844, #4845). The
   checks stay: an overflow means "not a factor". */

#define SOLVE_DEG 12
#define SOLVE_COEF 10000000LL
#define SOLVE_DIVS 448                  /* the most divisors of any n <= 10^7 (8,648,640 has 448) */

typedef struct {
    int n;
    int64_t a[SOLVE_DEG + 1];               /* a[0] + a[1] x + ... + a[n] x^n */
} ipoly;

typedef struct {
    int deg;                                /* 1: q x - p; 2: a x^2 + b x + c */
    int64_t a, b, c;                        /* deg 1: a = q, b = p */
    int mult;
} ifac;

/* The numeric work, in the arena (off the stack): roots and candidates. */
typedef struct {
    double re[3 * SOLVE_DEG], im[3 * SOLVE_DEG], cf[SOLVE_DEG + 1];  /* n roots, then centroids */
    int count;
    uint8_t var;                        /* CAS 050: the variable, for put_ineq (count's padding) */
    uint8_t bqcx;                       /* CAS 051: a biquadratic's complex roots, counted without the bit */
    ifac fac[SOLVE_DEG];                /* each factor divides f: at most its degree of them */
    int nfac;
    ref g;                              /* CAS 050: f as cleared (an ipoly), for the check by points (nfac's padding) */
} solve_ws;
_Static_assert(sizeof(solve_ws) == 8 * (3 * 2 * SOLVE_DEG + SOLVE_DEG + 1) + 8 + SOLVE_DEG * 40 + 8, "solve_ws grew");

/* h / (q x - p) exactly, into g; false when it does not divide or a step would overflow. This, div_quad, square_free,
   quad_roots and put_root are always inline: solve inlined each (one caller) before show steps called them too, and
   its frames on the S3 stay as they were. */
static inline __attribute__((always_inline)) bool div_lin(const ipoly *h, int64_t q, int64_t p, ipoly *g)
{
    int64_t r, t;
    int n = h->n;
    if (n < 1 || q == 0 || h->a[n] % q) return false;
    g->n = n - 1;
    r = h->a[n] / q;
    g->a[n - 1] = r;
    for (int i = n - 1; i >= 1; i--) {
        if (__builtin_mul_overflow(p, r, &t) || __builtin_add_overflow(h->a[i], t, &t) || t % q) return false;
        r = t / q;
        g->a[i - 1] = r;
    }
    return !__builtin_mul_overflow(p, r, &t) && !__builtin_add_overflow(h->a[0], t, &t) && t == 0;
}

/* h / (a x^2 + b x + c) exactly, into g. */
static inline __attribute__((always_inline)) bool div_quad(const ipoly *h, int64_t a, int64_t b, int64_t c, ipoly *g)
{
    ipoly r = *h;
    int n = h->n;
    if (n < 2 || a == 0) return false;
    g->n = n - 2;
    for (int i = n; i >= 2; i--) {
        int64_t qc, t;
        if (r.a[i] % a) return false;
        qc = r.a[i] / a;
        g->a[i - 2] = qc;
        if (__builtin_mul_overflow(qc, b, &t) || __builtin_sub_overflow(r.a[i - 1], t, &r.a[i - 1])) return false;
        if (__builtin_mul_overflow(qc, c, &t) || __builtin_sub_overflow(r.a[i - 2], t, &r.a[i - 2])) return false;
    }
    return r.a[1] == 0 && r.a[0] == 0;
}

/* cos and sin of 2π/n, n = 1..12: Aberth's starting circle without a trigonometric library. */
static const double ROT[13][2] = {
    {1, 0}, {1, 0}, {-1, 0}, {-0.5, 0.86602540378443865}, {0, 1}, {0.30901699437494742, 0.95105651629515357},
    {0.5, 0.86602540378443865}, {0.62348980185873353, 0.78183148246802981}, {0.70710678118654752, 0.70710678118654752},
    {0.76604444311897804, 0.64278760968653933}, {0.80901699437494742, 0.58778525229247313},
    {0.84125353283118117, 0.54064081745559756}, {0.86602540378443865, 0.5},
};

/* All n complex roots of f (n >= 1), Aberth-Ehrlich in double, at most 150 rounds (measured on the S3: 0.44 s
   at worst with the search). */
static __attribute__((noinline)) void aberth(const ipoly *f, solve_ws *s)
{
    int n = f->n;
    double mx = 0, rad, wr = 0.92106099400288508, wi = 0.38941834230865049;     /* e^(0.4i): off the axes */
    for (int i = 0; i <= n; i++) s->cf[i] = (double)f->a[i] / (double)f->a[n];
    for (int i = 0; i < n; i++) mx = s->cf[i] < 0 ? (-s->cf[i] > mx ? -s->cf[i] : mx) : (s->cf[i] > mx ? s->cf[i] : mx);
    rad = 0.5 * (1 + mx);
    for (int i = 0; i < n; i++) {
        double t;
        s->re[i] = rad * wr, s->im[i] = rad * wi;
        t = wr * ROT[n][0] - wi * ROT[n][1];
        wi = wr * ROT[n][1] + wi * ROT[n][0], wr = t;
    }
    for (int it = 0; it < 150; it++) {
        double worst = 0;
        for (int i = 0; i < n; i++) {
            double pr = 1, pi = 0, dr = 0, di = 0, zr = s->re[i], zi = s->im[i], t, den, nr, ni, sr = 0, si = 0;
            for (int j = n - 1; j >= 0; j--) {
                t = dr * zr - di * zi + pr, di = dr * zi + di * zr + pi, dr = t;
                t = pr * zr - pi * zi + s->cf[j], pi = pr * zi + pi * zr, pr = t;
            }
            den = dr * dr + di * di;
            if (den == 0) continue;
            nr = (pr * dr + pi * di) / den, ni = (pi * dr - pr * di) / den;          /* f/f' */
            for (int j = 0; j < n; j++)
                if (j != i) {
                    double ar = zr - s->re[j], ai = zi - s->im[j], d2 = ar * ar + ai * ai;
                    if (d2 != 0) sr += ar / d2, si -= ai / d2;                       /* 1/(z - z_j) */
                }
            {
                double tr = 1 - (nr * sr - ni * si), ti = -(nr * si + ni * sr), td = tr * tr + ti * ti, xr, xi, m;
                if (td == 0) continue;
                xr = (nr * tr + ni * ti) / td, xi = (ni * tr - nr * ti) / td;
                s->re[i] -= xr, s->im[i] -= xi;
                m = s->re[i] * s->re[i] + s->im[i] * s->im[i];
                t = (xr * xr + xi * xi) / (m > 1 ? m : 1);
                if (t > worst) worst = t;
            }
        }
        if (worst < 1e-30) break;
    }
    s->count = n;
}

static const double RADIUS2[3] = {1e-6, 1e-3, 0.06};        /* squared distance, relative to |z|^2 */

/* The cluster of approximation i at squared radius r2 (relative to |z|^2), its members marked in grp, and its
   centroid, polished by Newton on the (m-1)th derivative, where an m-fold root is simple. Returns m. */
static int centroid(const ipoly *f, const solve_ws *s, int i, int *grp, double r2, double *cr, double *ci)
{
    double gr = s->re[i], gi = s->im[i], scale = s->re[i] * s->re[i] + s->im[i] * s->im[i], d[SOLVE_DEG + 1];
    int m = 1, nd;
    grp[i] = i;
    if (scale < 1) scale = 1;
    for (int j = i + 1; j < f->n; j++) {
        double ar = s->re[i] - s->re[j], ai = s->im[i] - s->im[j];
        if (grp[j] < 0 && ar * ar + ai * ai < r2 * scale) grp[j] = i, gr += s->re[j], gi += s->im[j], m++;
    }
    if (m > 1) {
        gr /= m, gi /= m;
        nd = f->n - (m - 1);
        for (int j = 0; j <= nd; j++) {
            double v = (double)f->a[j + m - 1];
            for (int t = 1; t <= m - 1; t++) v *= (double)(j + t);
            d[j] = v;
        }
        for (int it = 0; it < 8 && nd >= 1; it++) {
            double pr = d[nd], pi = 0, dr = 0, di = 0, t, den;
            for (int j = nd - 1; j >= 0; j--) {
                t = dr * gr - di * gi + pr, di = dr * gi + di * gr + pi, dr = t;
                t = pr * gr - pi * gi + d[j], pi = pr * gi + pi * gr, pr = t;
            }
            den = dr * dr + di * di;
            if (den == 0) break;
            gr -= (pr * dr + pi * di) / den, gi -= (pi * dr - pr * di) / den;
        }
    }
    *cr = gr, *ci = gi;
    return m;
}

/* Clusters of approximations (a multiple root's ring): each centroid, polished by Newton on the (m-1)th
   derivative, where an m-fold root is simple, added as a candidate beside the approximations. An m-fold
   root's ring has a radius near eps^(1/m) of its size, so clusters are formed at three radii, the widest for
   m up to 12 (the review of 93daf60: one radius missed m >= 7). */
static __attribute__((noinline)) void clusters(const ipoly *f, solve_ws *s)
{
    int n = f->n;
    for (int pass = 0; pass < 3; pass++) {
        int grp[SOLVE_DEG];
        for (int i = 0; i < n; i++) grp[i] = -1;
        for (int i = 0; i < n; i++) {
            double gr, gi;
            if (grp[i] >= 0) continue;
            if (centroid(f, s, i, grp, RADIUS2[pass], &gr, &gi) == 1 || s->count >= 3 * SOLVE_DEG) continue;
            s->re[s->count] = gr, s->im[s->count] = gi, s->count++;
        }
    }
}

/* The nearest integer to x, or false past 9E18. */
static bool round64(double x, int64_t *r)
{
    if (x > 9e18 || x < -9e18 || x != x) return false;
    *r = (int64_t)(x < 0 ? x - 0.5 : x + 0.5);
    return true;
}

/* The positive divisors of v (|v| <= 10^7: at most 448), into d; returns how many. */
static int divisors_of(int64_t v, int32_t *d, int cap)
{
    int k = 0;
    if (v < 0) v = -v;
    for (int64_t i = 1; i * i <= v && k < cap; i++)
        if (v % i == 0) {
            d[k++] = (int32_t)i;
            if (i != v / i && k < cap) d[k++] = (int32_t)(v / i);
        }
    return k;
}

static void add_fac(solve_ws *s, int deg, int64_t a, int64_t b, int64_t c, int mult)
{
    if (s->nfac < SOLVE_DEG) s->fac[s->nfac++] = (ifac){deg, a, b, c, mult};
}

/* The linear and quadratic factors of f (no root 0), divided out of it, each with its multiplicity. dq is
   room for lc's divisors. */
static __attribute__((noinline)) void factors(ctx *c, ipoly *f, solve_ws *s, int32_t *dq)
{
    ipoly g;
    int nq;
    (void)c;
    if (f->n < 1) return;
    aberth(f, s);
    clusters(f, s);
    nq = divisors_of(f->a[f->n], dq, SOLVE_DIVS);
    /* rational roots: a real candidate x and q | lc give p = round(q x), p | a_0 */
    for (int r = 0; r < s->count && f->n >= 1; r++) {
        double ax = s->re[r] < 0 ? -s->re[r] : s->re[r], ai = s->im[r] < 0 ? -s->im[r] : s->im[r];
        if (ai > 1e-3 * (ax > 1 ? ax : 1)) continue;
        for (int i = 0; i < nq && f->n >= 1; i++) {
            int64_t q = dq[i], p;
            int m = 0;
            if (!round64(s->re[r] * (double)q, &p) || p == 0 || f->a[f->n] % q || f->a[0] % p || gcd64(p, q) != 1) continue;
            while (f->n >= 1 && div_lin(f, q, p, &g)) *f = g, m++;
            if (m) add_fac(s, 1, q, p, 0, m);
        }
    }
    /* quadratic factors: a pair of candidates (real, or conjugate) gives sum and product; a | lc gives
       b = -round(a sum), c = round(a product), c | a_0 */
    for (int i = 0; i < s->count && f->n >= 2; i++)
        for (int j = i + 1; j < s->count && f->n >= 2; j++) {
            double sum = s->re[i] + s->re[j], pim = s->im[i] + s->im[j];
            double prod = s->re[i] * s->re[j] - s->im[i] * s->im[j], qim = s->re[i] * s->im[j] + s->im[i] * s->re[j];
            double as = sum < 0 ? -sum : sum, ap = prod < 0 ? -prod : prod;
            if ((pim < 0 ? -pim : pim) > 1e-3 * (as > 1 ? as : 1) || (qim < 0 ? -qim : qim) > 1e-3 * (ap > 1 ? ap : 1)) continue;
            nq = divisors_of(f->a[f->n], dq, SOLVE_DIVS);
            for (int u = 0; u < nq && f->n >= 2; u++) {
                int64_t a = dq[u], b, cc;
                int m = 0;
                if (!round64(-sum * (double)a, &b) || !round64(prod * (double)a, &cc) || cc == 0 || f->a[0] % cc) continue;
                while (f->n >= 2 && div_quad(f, a, b, cc, &g)) *f = g, m++;
                if (m) add_fac(s, 2, a, b, cc, m);
            }
        }
    /* what is left: degree 1 or 2 is a factor itself */
    if (f->n == 1 || f->n == 2) {
        int64_t sg = f->a[f->n] < 0 ? -1 : 1;
        if (f->n == 1) add_fac(s, 1, sg * f->a[1], -sg * f->a[0], 0, 1);
        else add_fac(s, 2, sg * f->a[2], sg * f->a[1], sg * f->a[0], 1);
        f->n = 0, f->a[0] = 1;
    }
}

/* A root: irr 0, rational p/q (q > 0); irr 1, (A + B√r)/D with r square-free > 1, D > 0, B != 0 (its sign the
   root's); irr 2 (CAS 020), (A + B√r i)/D, r square-free >= 1, and v its real part; BQ_C to BQ_I + BQ_NEST, CAS 051's
   biquadratic roots (below put_solution). */
enum { BQ_C = 4, BQ_SUM = 5, BQ_NEST = 6, BQ_I = 16 };
typedef struct {
    uint8_t irr;
    int64_t p, q, A, B, r, D;
    int mult;
    abn v;
} iroot;

/* d = k^2 r with r square-free: trial division to d's cube root, then what is left is 1, a prime, a prime
   squared or two primes (d <= 2.5E15: a quadratic factor's discriminant). */
static inline __attribute__((always_inline)) void square_free(int64_t d, int64_t *k, int64_t *r)
{
    *k = 1, *r = 1;
    for (int64_t p = 2; p * p * p <= d; p += p == 2 ? 1 : 2) {
        while (d % (p * p) == 0) d /= p * p, *k *= p;
        if (d % p == 0) d /= p, *r *= p;
    }
    if (d > 1) {
        int64_t s = (int64_t)__builtin_sqrt((double)d);
        while (s * s > d) s--;
        while ((s + 1) * (s + 1) <= d) s++;
        if (s * s == d) *k *= s;
        else *r *= d;
    }
}

static void add_root(iroot *rs, int *n, iroot x)
{
    for (int i = 0; i < *n; i++)
        if (rs[i].irr == x.irr && rs[i].p == x.p && rs[i].q == x.q && rs[i].A == x.A && rs[i].B == x.B &&
            rs[i].r == x.r && rs[i].D == x.D) {
            rs[i].mult += x.mult;
            return;
        }
    if (*n < SOLVE_DEG) rs[(*n)++] = x;
}

static void rational_root(iroot *rs, int *n, int64_t p, int64_t q, int mult)
{
    int64_t g = gcd64(p, q);
    iroot x = {0, 0, 1, 0, 0, 0, 1, mult, {{0}}};
    abn ap, aq;
    if (q < 0) p = -p, q = -q;
    if (g > 1) p /= g, q /= g;
    x.p = p, x.q = q;
    ap = abn_of(p), aq = abn_of(q);
    if (abn_div(&x.v, &ap, &aq) != ABN_OK) x.v = abn_zero();
    add_root(rs, n, x);
}

/* Whether p/q is a root of a x^2 + b x + c, exactly (a p^2 + b p q + c q^2 = 0; false on an overflow). */
static __attribute__((noinline)) bool quad_root_ok(int64_t a, int64_t b, int64_t c, int64_t p, int64_t q)
{
    int64_t t1, t2, t3;
    return !__builtin_mul_overflow(p, p, &t1) && !__builtin_mul_overflow(t1, a, &t1) &&
           !__builtin_mul_overflow(p, q, &t2) && !__builtin_mul_overflow(t2, b, &t2) &&
           !__builtin_mul_overflow(q, q, &t3) && !__builtin_mul_overflow(t3, c, &t3) &&
           !__builtin_add_overflow(t1, t2, &t1) && !__builtin_add_overflow(t1, t3, &t1) && t1 == 0;
}

/* The roots of a x^2 + b x + c (a > 0): none, one twice (discriminant 0), two rationals, or (-b ± k√r)/(2a)
   in lowest terms; with cx (CAS 020) and a negative discriminant, the pair (-b ± k√r i)/(2a), the negative imaginary
   part first. A rational root is checked exactly against the quadratic before it is kept (the review
   of 93daf60: a discriminant of 0 printed two wrong roots); false when a check fails, so the caller counts
   the factor as unsolved rather than print anything. */
static inline __attribute__((always_inline)) bool quad_roots(iroot *rs, int *n, int64_t a, int64_t b, int64_t c, int mult,
                                                             bool cx)
{
    int64_t d = b * b - 4 * a * c, k, r, g;
    if (d < 0 && !cx) return true;
    if (d == 0) {
        /* defensive (abacus #5077: no input reaches it): a repeated rational root leaves as a linear factor
           before any quadratic is formed, so (q x - p)^2 arrives here only if the numbers missed it as
           linear. Without this branch, the exact check below would refuse the derived roots: PARTIAL, never
           a wrong root. */
        if (!quad_root_ok(a, b, c, -b, 2 * a)) return false;
        rational_root(rs, n, -b, 2 * a, 2 * mult);
        return true;
    }
    square_free(d < 0 ? -d : d, &k, &r);
    if (r == 1 && d > 0) {
        if (!quad_root_ok(a, b, c, -b - k, 2 * a) || !quad_root_ok(a, b, c, -b + k, 2 * a)) return false;
        rational_root(rs, n, -b - k, 2 * a, mult);
        rational_root(rs, n, -b + k, 2 * a, mult);
        return true;
    }
    g = gcd64(gcd64(b, k), 2 * a);
    for (int s = -1; s <= 1; s += 2) {
        iroot x = {d < 0 ? 2 : 1, 0, 1, -b / g, s * (k / g), r, 2 * a / g, mult, {{0}}};
        abn A = abn_of(x.A), B = abn_of(x.B), R = abn_of(x.r), D = abn_of(x.D), t;
        if (d < 0) t = abn_zero();          /* a pair's v is its real part: root_after orders the imaginary parts */
        else if (abn_sqrt(&t, &R) != ABN_OK || abn_mul(&t, &t, &B) != ABN_OK) t = abn_zero();
        if (abn_add(&t, &t, &A) != ABN_OK || abn_div(&x.v, &t, &D) != ABN_OK) x.v = abn_zero();
        add_root(rs, n, x);
    }
    return true;
}

static abn bq_val(const iroot *x);
/* a complex root's |imaginary part|, |B|√r/D */
static abn im_abs(const iroot *x)
{
    abn B = abn_of(x->B < 0 ? -x->B : x->B), R = abn_of(x->r), D = abn_of(x->D), t;
    if (x->irr > BQ_I) {
        t = bq_val(x);
        return abn_abs(&t);
    }
    if (abn_sqrt(&t, &R) != ABN_OK || abn_mul(&t, &t, &B) != ABN_OK || abn_div(&t, &t, &D) != ABN_OK) t = abn_zero();
    return t;
}

/* not real: CAS 020's pairs and CAS 051's complex and imaginary roots */
static inline bool is_cplx(const iroot *x)
{
    return x->irr == 2 || x->irr == BQ_C || x->irr > BQ_I;
}

/* Whether root a comes after b in the answer: the reals ascending, then the complex pairs, by real part, then by
   |imaginary part|, each pair's negative imaginary part first (CAS 020, abacus #9364) */
static __attribute__((noinline)) bool root_after(const iroot *a, const iroot *b)
{
    int k;
    abn x, y;
    bool ca = is_cplx(a), cb = is_cplx(b);
    if (ca != cb) return ca;
    if ((k = abn_cmp(&a->v, &b->v)) != 0 || !ca) return k > 0;
    x = im_abs(a), y = im_abs(b);
    if ((k = abn_cmp(&x, &y)) != 0) return k > 0;
    return a->irr > BQ_I ? a->q > b->q : a->B > b->B;
}

static inline __attribute__((always_inline)) void put_root(out_t *w, const iroot *x)
{
    if (!x->irr) {
        put_int(w, x->p);
        if (x->q != 1) puts_(w, DIVIDE), put_int(w, x->q);
    } else {
        int64_t b = x->B < 0 ? -x->B : x->B;
        bool paren = x->A != 0 && x->D != 1;
        if (paren) puts_(w, "(");
        if (x->A != 0) put_int(w, x->A);
        if (x->B < 0) puts_(w, "-");
        else if (x->A != 0) puts_(w, "+");
        if (b != 1) put_int(w, b), puts_(w, TIMES);
        if (x->r != 1) {
            puts_(w, "SQRT("), put_int(w, x->r), puts_(w, ")");
            if (x->irr == 2) puts_(w, TIMES);
        }
        if (x->irr == 2) puts_(w, "0i1");      /* i, as the core reads it: a bare i is a variable (CAS 020) */
        if (paren) puts_(w, ")");
        if (x->D != 1) puts_(w, DIVIDE), put_int(w, x->D);
    }
    if (x->mult > 1) puts_(w, " (MULT "), put_int(w, x->mult), puts_(w, ")");
}

/* ---- the polynomial as typed (rule 2, amended b1a8a66 on #5040) ----
   The coefficients come from the parsed tree, not from 002's canonical form: each node's polynomial in var,
   SOLVE_DEG + 1 exact rationals in the arena, sums and products multiplied out. So the refusals apply to
   what was typed: var in a denominator, inside a function, or to a power not a whole number >= 0 is
   NOT_POLYNOMIAL even where it would cancel (X^2÷X), and no root is printed where the typed equation is
   undefined. Left chains of + - × ÷ ^ are walked in a loop, as canon walks them; a degree past 12 at any
   step is NO_ROOM. */

static bool raw_has_var(ctx *c, ref r, int var);

/* Whether the raw subtree r holds var: left spines in a loop, right sides through the depth guard. */
static bool raw_has_var(ctx *c, ref r, int var)
{
    for (;;) {
        const node *x = nd(c, r);
        switch (x->kind) {
        case K_VAR: return x->id == var;
        case K_NEG:
        case K_GROUP:
        case K_RFN: r = x->a; continue;
        case K_BADD:
        case K_BSUB:
        case K_BMUL:
        case K_BDIV:
        case K_BPOW:
        case K_REQ:
        case K_ROFN:
            if (x->b) {
                bool h;
                if (!enter(c)) return false;
                h = raw_has_var(c, x->b, var);
                c->depth--;
                if (h) return true;
            }
            r = x->a;
            continue;
        default: return false;
        }
    }
}

static int pdeg(const rat *p)
{
    int d = SOLVE_DEG;
    while (d > 0 && p[d].p == 0) d--;
    return d;
}

static void pzero(rat *p)
{
    for (int k = 0; k <= SOLVE_DEG; k++) rat_int(&p[k], 0);
}

/* out *= t (both polynomials): NO_ROOM past degree 12 or 2^62. tmp is room for one more polynomial. */
static void pmul(ctx *c, rat *out, const rat *t, rat *tmp)
{
    int da = pdeg(out), db = pdeg(t);
    if (da + db > SOLVE_DEG) {
        c->st = CASIM_NO_ROOM;
        return;
    }
    pzero(tmp);
    for (int i = 0; i <= da; i++)
        for (int j = 0; j <= db; j++) {
            rat m;
            if (!rat_mul(&m, &out[i], &t[j]) || !rat_add(&tmp[i + j], &tmp[i + j], &m)) {
                c->st = CASIM_NO_ROOM;
                return;
            }
        }
    memcpy(out, tmp, (SOLVE_DEG + 1) * sizeof(rat));
}

static void pw(ctx *c, ref r, int var, rat *out);

/* A chain of + and - (or of × and ÷) from its leftmost operand up, in a loop. */
static void pw_chain(ctx *c, ref r, int var, rat *out, bool sum)
{
    int m = 0;
    ref y = r, sl;
    rat *t, *tmp;
    while (sum ? (nd(c, y)->kind == K_BADD || nd(c, y)->kind == K_BSUB)
               : (nd(c, y)->kind == K_BMUL || nd(c, y)->kind == K_BDIV))
        m++, y = nd(c, y)->a;
    if (!(sl = grab(c, (size_t)m * sizeof(ref)))) return;
    y = r;
    for (int k = m - 1; k >= 0; k--) list(c, sl)[k] = y, y = nd(c, y)->a;
    {
        /* one buffer held across the recursion (the right operand's); a product's scratch is taken only
           after it returns, so a nest that alternates × and + costs one polynomial a level */
        ref tr = grab(c, (SOLVE_DEG + 1) * sizeof(rat));
        if (!tr) return;
        t = (rat *)(void *)nd(c, tr);
    }
    pw(c, y, var, out);
    for (int k = 0; k < m && c->st == CASIM_OK; k++) {
        const node *z = nd(c, list(c, sl)[k]);
        if (z->kind == K_BDIV && raw_has_var(c, z->b, var)) {
            c->st = CASIM_NOT_POLYNOMIAL;                   /* var in a denominator, as typed */
            return;
        }
        pw(c, z->b, var, t);
        if (c->st != CASIM_OK) return;
        if (z->kind == K_BADD || z->kind == K_BSUB) {
            for (int i = 0; i <= SOLVE_DEG; i++) {
                rat v = t[i];
                if (z->kind == K_BSUB) v.p = -v.p;
                if (!rat_add(&out[i], &out[i], &v)) c->st = CASIM_NO_ROOM;
            }
        } else if (z->kind == K_BMUL) {
            size_t m2 = c->used;
            ref sr = grab(c, (SOLVE_DEG + 1) * sizeof(rat));
            if (!sr) return;
            tmp = (rat *)(void *)nd(c, sr);
            pmul(c, out, t, tmp);
            if (c->st == CASIM_OK) c->used = m2;
        } else {
            /* ÷ a constant: not 0 (1÷0 is no exact rational) */
            rat inv;
            if (t[0].p == 0 || !rat_make(&inv, t[0].q, t[0].p)) {
                c->st = t[0].p == 0 ? CASIM_NOT_NUMERIC : CASIM_NO_ROOM;
                return;
            }
            for (int i = 0; i <= SOLVE_DEG; i++)
                if (!rat_mul(&out[i], &out[i], &inv)) c->st = CASIM_NO_ROOM;
        }
    }
}

/* A chain of ^, its base raised to each exponent in turn (left to right as parsed; STU's right chains
   arrive as one exponent that is itself a chain). An exponent must be a constant; on var's polynomial a
   whole number >= 0 (else NOT_POLYNOMIAL), on a constant an integer (else NOT_NUMERIC). */
static void pw_power(ctx *c, ref r, int var, rat *out)
{
    int m = 0;
    ref y = r, sl, tr;
    rat *t, *tmp, *base;
    while (nd(c, y)->kind == K_BPOW) m++, y = nd(c, y)->a;
    if (!(sl = grab(c, (size_t)m * sizeof(ref))) || !(tr = grab(c, (SOLVE_DEG + 1) * sizeof(rat)))) return;
    t = (rat *)(void *)nd(c, tr);                   /* the exponent's, held across its walk */
    y = r;
    for (int k = m - 1; k >= 0; k--) list(c, sl)[k] = nd(c, y)->b, y = nd(c, y)->a;
    pw(c, y, var, out);
    for (int k = 0; k < m && c->st == CASIM_OK; k++) {
        ref e = list(c, sl)[k];
        int d = pdeg(out);
        long w;
        if (raw_has_var(c, e, var)) {
            c->st = CASIM_NOT_POLYNOMIAL;                   /* 2^X, X^X */
            return;
        }
        pw(c, e, var, t);
        if (c->st == CASIM_NOT_NUMERIC && d >= 1) c->st = CASIM_NOT_POLYNOMIAL;     /* X^SQRT(2) */
        if (c->st != CASIM_OK) return;
        if (!rat_whole(&t[0], &w)) {
            c->st = d >= 1 ? CASIM_NOT_POLYNOMIAL : CASIM_NOT_NUMERIC;            /* X^0.5, 2^0.5 */
            return;
        }
        if (d >= 1) {
            if (w < 0) {
                c->st = CASIM_NOT_POLYNOMIAL;               /* X^-1 */
                return;
            }
            if ((long)d * w > SOLVE_DEG) {
                c->st = CASIM_NO_ROOM;
                return;
            }
            {
                /* the base and the product's scratch, off the stack (pw recurses) and only for now */
                size_t m2 = c->used;
                ref br = grab(c, 2 * (SOLVE_DEG + 1) * sizeof(rat));
                if (!br) return;
                base = (rat *)(void *)nd(c, br), tmp = base + SOLVE_DEG + 1;
                memcpy(base, out, (SOLVE_DEG + 1) * sizeof(rat));
                pzero(out), rat_int(&out[0], 1);
                for (long i = 0; i < w && c->st == CASIM_OK; i++) pmul(c, out, base, tmp);
                if (c->st == CASIM_OK) c->used = m2;
            }
        } else {
            rat v;
            if (out[0].p == 0 && w < 0) {
                c->st = CASIM_NOT_NUMERIC;                   /* 0^-1 */
                return;
            }
            if (!rat_pow(&v, &out[0], w)) {
                c->st = CASIM_NO_ROOM;
                return;
            }
            out[0] = v;
        }
    }
}

/* r's polynomial in var, into out (SOLVE_DEG + 1 rationals); the arena r's walk used is given back. */
static void pw(ctx *c, ref r, int var, rat *out)
{
    const node *x;
    size_t mark = c->used;
    pzero(out);
    if (c->st != CASIM_OK || !enter(c)) return;
    x = nd(c, r);
    switch (x->kind) {
    case K_LIT:
        if (!literal(&out[0], lit_text(c, x), x->n)) c->st = CASIM_NO_ROOM;       /* past 2^62 */
        if (lit_marked(lit_text(c, x), x->n)) c->nm |= NM_PW;       /* CAS 019 rule 3: one mark for the list */
        break;
    case K_NUM:
        out[0] = *val(c, r);
        if (marked(c, r)) c->nm |= NM_PW;
        break;
    case K_VAR:
        if (x->id == var) rat_int(&out[1], 1);
        else c->st = CASIM_NOT_NUMERIC;                     /* another letter */
        break;
    case K_GROUP: pw(c, x->a, var, out); break;
    case K_NEG: {
        int k = 0;
        ref y = r;
        while (nd(c, y)->kind == K_NEG) k++, y = nd(c, y)->a;
        pw(c, y, var, out);
        if (k % 2)
            for (int i = 0; i <= SOLVE_DEG; i++) out[i].p = -out[i].p;
        break;
    }
    case K_BADD:
    case K_BSUB: pw_chain(c, r, var, out, true); break;
    case K_BMUL:
    case K_BDIV: pw_chain(c, r, var, out, false); break;
    case K_BPOW: pw_power(c, r, var, out); break;
    default:
        /* a function, π, a name, a draw: of var not a polynomial, else not a rational number; but a pole (TAN(π÷2),
           LN(0)) has no value at all, as in every op (CAS 016 rule 1) */
        if (raw_has_var(c, r, var)) c->st = CASIM_NOT_POLYNOMIAL;
        else {
            canon(c, r);
            if (c->st != CASIM_UNDEFINED) c->st = CASIM_NOT_NUMERIC;
        }
        break;
    }
    c->depth--;
    if (c->st == CASIM_OK) c->used = mark;
}

/* a pole in a raw r (CAS 016 rule 1): a function of a constant whose canonical form is UNDEFINED, anywhere in r. pw
   stops at its first refusal, so solve and factor ask this of the whole input when pw refuses it, and a pole decides
   whichever term it is in (SIN(X)+TAN(π÷2)=0, review) */
static bool pw_pole_(ctx *c, ref r, int var)
{
    const node *x = nd(c, r);
    bool p = false;
    if (r == 0 || r == SPARE || c->st != CASIM_OK || !enter(c)) return false;
    if (x->kind == K_RFN && !raw_has_var(c, r, var)) {
        canon(c, r);
        p = c->st == CASIM_UNDEFINED;
        c->st = CASIM_OK;
    } else if (x->kind == K_RFN || x->kind == K_NEG || x->kind == K_GROUP) p = pw_pole_(c, nd(c, r)->a, var);
    else if (x->kind >= K_BADD && x->kind <= K_BPOW) p = pw_pole_(c, x->a, var) || pw_pole_(c, nd(c, r)->b, var);
    else if (x->kind == K_REQ) p = pw_pole_(c, x->a, var) || pw_pole_(c, nd(c, r)->b, var);
    c->depth--;
    return p;
}

/* pw refused r (NOT_POLYNOMIAL, NOT_NUMERIC): UNDEFINED instead when a pole is in it */
static __attribute__((noinline)) void pw_refused(ctx *c, ref r, int var)
{
    casim_status s = c->st;
    size_t mark = c->used;
    if (s != CASIM_NOT_POLYNOMIAL && s != CASIM_NOT_NUMERIC) return;
    c->st = CASIM_OK;
    s = pw_pole_(c, r, var) ? CASIM_UNDEFINED : s;
    c->used = mark;
    c->st = s;
}

/* co cleared to a primitive integer polynomial, its leading coefficient positive; NO_ROOM past the bounds. */
static bool clear(ctx *c, const rat *co, ipoly *f)
{
    int64_t l = 1, g = 0, gp = 0;
    f->n = -1;
    for (int k = 0; k <= SOLVE_DEG; k++)
        if (co[k].p != 0) {
            int64_t q = co[k].q / gcd64(l, co[k].q);
            if (!mul64(&l, l, q)) return c->st = CASIM_NO_ROOM, false;
            gp = gcd64(gp, co[k].p);
            f->n = k;
        }
    /* the numerators' gcd out before scaling: (p/gp)·(l/q) (review: 4000000000000000001/3 X^2 + ...÷2) */
    for (int k = 0; k <= SOLVE_DEG; k++) {
        f->a[k] = 0;
        if (k <= f->n && co[k].p != 0 && !mul64(&f->a[k], co[k].p / gp, l / co[k].q)) return c->st = CASIM_NO_ROOM, false;
        g = gcd64(g, f->a[k]);
    }
    if (f->n < 0) return true;
    if (f->a[f->n] < 0) {
        g = -g;
        if (REL(c) >= 4) c->nm ^= REL_GT << 4;  /* CAS 050: f negated, so the relation turns round */
    }
    for (int k = 0; k <= f->n; k++) {
        f->a[k] /= g;
        if (f->a[k] > SOLVE_COEF || f->a[k] < -SOLVE_COEF) return c->st = CASIM_NO_ROOM, false;
    }
    return true;
}

/* CAS 028: the roots the bit would have printed, the pair of each quadratic factor with no real root (counted with
   its multiplicity), as ", n CPLX" after the status (the text before the first ':'), where the line with it still
   fits; else the line as it was (abacus #10148: never TOO_LONG for it, and no root dropped) */
static __attribute__((noinline)) void put_left_out(out_t *w, const solve_ws *s)
{
    char t[16] = ", ";
    size_t k = 2, at = 0;
    int n = 0;
    for (int i = 0; i < s->nfac; i++) {
        const ifac *x = &s->fac[i];
        if (x->deg == 2 && x->b * x->b - 4 * x->a * x->c < 0) n += 2 * x->mult;    /* quad_roots' d < 0 */
    }
    n += s->bqcx;
    if (!n) return;
    if (n >= 10) t[k++] = (char)('0' + n / 10 % 10);
    t[k++] = (char)('0' + n % 10);
    memcpy(t + k, " CPLX", 5), k += 5;
    if (w->full || w->n + k + 1 > w->cap) return;
    while (at < w->n && w->o[at] != ':') at++;
    memmove(w->o + at + k, w->o + at, w->n - at + 1);
    memcpy(w->o + at, t, k);
    w->n += k;
}

static int64_t lq_iroot(int64_t n, int k);
static ref ib_canon(ctx *c, ref r);
static ref ib_neg(ctx *c, ref r);
static ref ir_rat(ctx *c, int64_t p, int64_t q);
static void td_drop(ctx *c, size_t mark);

/* ir_rat for pp_roots, out of line: gcc's budget for the whole file, grown by CAS 052, inlined it there and moved
   pp_roots's frame (16 B on the S3), as td_drop's own copy keeps taylor_drop's */
static __attribute__((noinline)) ref pp_rat(ctx *c, int64_t p, int64_t q)
{
    return ir_rat(c, p, q);
}

/* CAS 041 ruling 7: x^n = p÷q's real roots into x[2 - want .. 1] (want 0, 1 or 2, or -1 where one doesn't check):
   c's numerator and denominator each the largest m-th power, m dividing n (X^9=8 is 2^(1÷3)), an odd n's negative c
   as -(-c)^(1÷n), the pair ± for an even n; c = 0 is the one root 0. Each is put back: x^n - c expands to 0 */
static __attribute__((noinline)) int pp_roots(ctx *c, long n, int64_t p, int64_t q, ref *x)
{
    int want = p == 0 ? 1 : n & 1 ? 1 : p > 0 ? 2 : 0;
    int64_t part[2] = {p < 0 ? -p : p, q};
    ref u[2];
    if (!want) return 0;
    if (p == 0) return x[1] = small(c, C_0), 1;
    for (int j = 0; j < 2; j++) {                       /* numerator and denominator apart */
        long m = n;
        int64_t b = part[j];
        for (; m > 1; m--)
            if (n % m == 0 && (b = lq_iroot(part[j], (int)m)) >= 0) break;
        if (m == 1) b = part[j];
        u[j] = power(c, pp_rat(c, b, 1), pp_rat(c, j ? -1 : 1, n / m));
    }
    x[1] = ib_canon(c, mul2(c, u[0], u[1]));
    if (p < 0) x[1] = ib_canon(c, ib_neg(c, x[1]));
    x[0] = want == 2 ? ib_canon(c, ib_neg(c, x[1])) : x[1];
    for (int i = 2 - want; i < 2; i++) {
        ref z = expand_fully(c, ib_canon(c, add2(c, power(c, x[i], pp_rat(c, n, 1)), pp_rat(c, -p, q))));
        if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return -1;
    }
    return want;
}

/* CAS 041 ruling 7: a PARTIAL line, its typed text read again; when it is x^n = c (n ≥ 3, c ≠ 0, a number), its real
   roots are all of them (at most two): the ones factoring printed (the line's own), else c^(1÷n) with c's numerator and
   denominator each reduced (the largest m-th power, m dividing n: X^9=8 is 2^(1÷3)), each put back. The line becomes
   SOLVED with the complex count, or NO REAL ROOTS for an even n and c < 0. Left as it is (the arena and status as they
   were) for any other text, or where factoring found some real roots but not all. A pass after put_solution, so no
   accepted frame holds it */
/* the typed text (c's) as x^n = p÷q: n ≥ 3, c a nonzero number, no other term; false otherwise, the arena and status
   as they were */
static __attribute__((noinline)) bool pp_read(ctx *c, int var, long *n, int64_t *p, int64_t *q)
{
    size_t mark = c->used;
    ref e = parse(c), *t, cn = 0, c0 = 0, r;
    long k;
    *n = 0;
    if (c->st == CASIM_OK) e = canon(c, e);
    if (c->st == CASIM_OK && nd(c, e)->kind == K_EQ) e = add2(c, nd(c, e)->a, ib_neg(c, nd(c, e)->b));
    c->sub_var = var;
    if (c->st == CASIM_OK) e = expand_fully(c, e);
    c->sub_var = -1;
    if (c->st != CASIM_OK || nd(c, e)->kind != K_ADD || nd(c, e)->n != 2) goto no;
    t = list(c, nd(c, e)->a);
    for (int i = 0; i < 2; i++) {
        ref co;
        if (!as_power(c, t[i], var, &k, &co) || !is_num(c, co)) goto no;
        if (k == 0) c0 = co;
        else if (k >= 3) *n = k, cn = co;
    }
    if (!c0 || !cn) goto no;
    r = ib_canon(c, mul2(c, ib_neg(c, c0), power(c, cn, small(c, C_M1))));
    if (c->st != CASIM_OK || !is_num(c, r)) goto no;
    *p = val(c, r)->p, *q = val(c, r)->q;
    td_drop(c, mark);
    return true;
no:
    c->sub_var = -1;
    td_drop(c, mark);
    c->st = CASIM_OK;
    return false;
}

static __attribute__((noinline)) void pp_fix(ctx *c, out_t *w, int var)
{
    size_t mark = c->used;
    const char *col;
    int nr = 0, want, left;
    char name[2] = {(char)('A' + var), '\0'};
    ref x[2];
    long n;
    int64_t p, q;
    if (strncmp(w->o, "PARTIAL, DEGREE ", 16) != 0) return;
    if ((col = strchr(w->o, ':')))
        for (const char *q2 = col; *q2; q2++) nr += *q2 == '=';
    if (!pp_read(c, var, &n, &p, &q) || (want = pp_roots(c, n, p, q, x)) < 0 || (nr && nr != want)) goto no;
    left = (int)n - want;
    if (!want) {
        td_drop(c, mark);
        w->n = 0, w->o[0] = '\0', puts_(w, "NO REAL ROOTS");
        return;
    }
    if (nr) {                                           /* factoring's roots, as it printed them: the status only */
        char head[20] = "SOLVED, ";
        size_t hl = 8, tail = strlen(col);
        if (left >= 10) head[hl++] = (char)('0' + left / 10);
        head[hl++] = (char)('0' + left % 10);
        memcpy(head + hl, " CPLX", 5), hl += 5;
        memmove(w->o + hl, col, tail + 1);
        memcpy(w->o, head, hl);
        w->n = hl + tail;
        return;
    }
    w->n = 0, w->o[0] = '\0';
    puts_(w, "SOLVED, "), put_int(w, left), puts_(w, " CPLX");
    for (int i = 0; i < want; i++) puts_(w, i ? "; " : ": "), puts_(w, name), puts_(w, "="), print(c, w, x[2 - want + i]);
    return;
no:
    td_drop(c, mark);
    if (c->st != CASIM_NO_ROOM) c->st = CASIM_OK;
}

/* ---- CAS 043: x^n = c under the complex bit, every root (work/043-complex-pure-powers.md, abacus #17264) ----
   The real roots as CAS 041 builds them; each complex pair ρ×(COS(θ) ± SIN(θ)×0i1), ρ = |c|^(1÷n), θ a rational
   multiple of a half turn in the mode's unit, canon's table reducing π/6 and π/4; each root read back in abn,
   (re + im i)^n against c within a relative 1E-24 (ruling (b)). Where the line doesn't fit, the line without the bit
   (ruling 2). */
static bool cx_check(ctx *c, ref re, ref im, long n, int64_t p, int64_t q)
{
    abn a, b, x = abn_from_int(1), y = abn_zero(), t, u, cc, num, den, tol, d1, d2, m;
    if (const_val(c, re, &a) != CV_OK || const_val(c, im, &b) != CV_OK) return false;
    for (long i = 0; i < n; i++) {                       /* (x + y i)(a + b i) */
        abn ax, by, ay, bx;
        abn_mul(&ax, &x, &a), abn_mul(&by, &y, &b), abn_mul(&ay, &y, &a), abn_mul(&bx, &x, &b);
        abn_sub(&t, &ax, &by), abn_add(&u, &ay, &bx);
        x = t, y = u;
    }
    num = abn_from_int((int32_t)p), den = abn_from_int((int32_t)q);
    abn_div(&cc, &num, &den);
    tol = abn_from_int(10);
    abn_ipow(&tol, -24);
    m = abn_abs(&cc);
    abn_mul(&tol, &tol, &m);
    abn_sub(&d1, &x, &cc);
    d1 = abn_abs(&d1), d2 = abn_abs(&y);
    return abn_cmp(&d1, &tol) <= 0 && abn_cmp(&d2, &tol) <= 0;
}

/* a number's denominator in a term: the term's leading number, 1 where there is none */
static int64_t tn_gcd(int64_t a, int64_t b);
static int64_t cx_den(ctx *c, ref t)
{
    const node *x = nd(c, t);
    if (x->kind == K_NUM) return val(c, t)->q;
    if (x->kind == K_MUL && is_num(c, list(c, x->a)[0])) return val(c, list(c, x->a)[0])->q;
    return 1;
}

/* ruling 1: ρ×(A±B×0i1)÷D with COS(θ) = A÷D, SIN(θ) = B÷D in canon's terms; ρ and D left out where they are 1; the
   cosine form ρ×(COS(θ)±SIN(θ)×0i1) where θ isn't the table's */
static void cx_put(ctx *c, out_t *w, const char *name, ref rho, ref cth, ref sth, int sign)
{
    bool r1 = is_k(c, rho, 1, 1), table = nd(c, cth)->kind != K_FN && nd(c, sth)->kind != K_FN;
    int64_t d = 1, a = table ? cx_den(c, cth) : 1, b = table ? cx_den(c, sth) : 1;
    ref A = cth, B = sth;
    bool a0, b1, wrap;
    if (table) {
        int64_t g = tn_gcd(a, b);
        d = a / g * b;
        A = ib_canon(c, mul2(c, cth, ir_rat(c, d, 1))), B = ib_canon(c, mul2(c, sth, ir_rat(c, d, 1)));
    }
    a0 = is_k(c, A, 0, 1), b1 = is_k(c, B, 1, 1);
    wrap = !a0 && (!r1 || d != 1);
    puts_(w, name), puts_(w, "=");
    if (a0 && sign < 0) puts_(w, "-");
    if (!r1) print(c, w, rho), puts_(w, "×");
    if (wrap) puts_(w, "(");
    if (!a0) print(c, w, A), puts_(w, sign < 0 ? "-" : "+");
    if (!b1) print(c, w, B), puts_(w, "×");
    puts_(w, "0i1");
    if (wrap) puts_(w, ")");
    if (d != 1) puts_(w, "÷"), put_int(w, d);
}

static __attribute__((noinline, cold)) void cx_fix(ctx *c, out_t *w, int var)
{
    size_t mark = c->used;
    long n;
    int64_t p, q;
    ref x[2], rho[2], unit;
    int want, got;
    char name[2] = {(char)('A' + var), '\0'}, *buf;
    ref lr = grab(c, SLOT);
    out_t b;
    if (strncmp(w->o, "SOLVED: ", 8) == 0 || !lr) return;      /* CAS 020's whole line, as 1.9.0 (ruling 3) */
    buf = (char *)(void *)nd(c, lr), b = (out_t){buf, SLOT, 0, false};
    if (!pp_read(c, var, &n, &p, &q)) return;
    if ((want = pp_roots(c, n, p, q, x)) < 0 || pp_roots(c, n, p < 0 ? -p : p, q, rho) < 1) goto no;
    unit = c->angle == CASIM_RAD ? (c->pi && c->pi != SPARE ? c->pi : (c->pi = leaf(c, K_PI, 0))) : small(c, c->angle == CASIM_DEG ? C_180 : C_200);
    puts_(&b, "SOLVED");
    for (int i = 0; i < want; i++) puts_(&b, i ? "; " : ": "), puts_(&b, name), puts_(&b, "="), print(c, &b, x[2 - want + i]);
    got = want;
    /* θ = (2k + (p < 0)) ÷ n half turns, k from 0, the upper half plane only (0 < θ < 1 half turn) */
    for (long k = 0; c->st == CASIM_OK; k++) {
        rat r;
        ref th, re, im;
        if (!rat_make(&r, 2 * k + (p < 0), n)) goto no;
        if (r.p >= r.q) break;
        if (r.p == 0) continue;
        th = mul2(c, num(c, &r), unit);
        ref ct = ib_canon(c, fn(c, F_COS, th)), st = ib_canon(c, fn(c, F_SIN, th));
        re = ib_canon(c, mul2(c, rho[1], ct));
        im = ib_canon(c, mul2(c, rho[1], st));
        if (c->st != CASIM_OK) goto no;
        if (!cx_check(c, re, im, n, p, q)) goto floor;          /* a slip: the floor, never a wrong root */
        /* a number ρ folds into the table's numbers (ruling 1, canon's terms) */
        if (is_num(c, rho[1]) && nd(c, ct)->kind != K_FN && nd(c, st)->kind != K_FN) ct = re, st = im;
        for (int s = -1; s <= 1; s += 2)
            puts_(&b, b.n > 6 && buf[6] == ':' ? "; " : ": "), cx_put(c, &b, name, is_num(c, rho[1]) && ct == re ? small(c, C_1) : rho[1], ct, st, s);
        got += 2;
    }
    /* every root or none: n of them, the real ones and each pair, else the line as numeric solve left it */
    if (c->st != CASIM_OK) goto no;
    if (got != n) goto floor;
    if (!b.full && b.n < SLOT) {
        w->n = 0, w->o[0] = '\0', puts_(w, buf);
        return;
    }
    /* the line doesn't fit (or a root didn't read back): the line without the bit, never less (ruling 2) */
floor:
    w->n = 0, w->o[0] = '\0';
    if (!want) {
        puts_(w, "NO REAL ROOTS");
        return;
    }
    puts_(w, "SOLVED, "), put_int(w, n - want), puts_(w, " CPLX");
    for (int i = 0; i < want; i++) puts_(w, i ? "; " : ": "), puts_(w, name), puts_(w, "="), print(c, w, x[2 - want + i]);
    return;
no:
    td_drop(c, mark);
    if (c->st != CASIM_NO_ROOM) c->st = CASIM_OK;
}

/* the pass after put_solution: CAS 041's without the bit, CAS 043's under it */
static __attribute__((noinline)) void pp_pass(ctx *c, out_t *w, int var)
{
    if (REL(c) >= 4) return;                        /* CAS 050: put_ineq read the pure power itself */
    if (c->nm & NM_CX) cx_fix(c, w, var);
    else pp_fix(c, w, var);
}

/* ---- CAS 051: a X^4 + b X^2 + c left whole by factoring (work/051-biquadratics.md, abacus #21697) ----
   Y = X^2 by the quadratic formula; each real Y gives ±√|Y|, real for Y > 0 and imaginary for Y < 0, written √s ± √t
   where a×c is a square (s, t = (|b| ± 2√(ac))÷(4a)), else ±√Y with Y's own text (form B, ruling 1); a complex pair
   of Y (d < 0) only where a×c is a square, as √s ± √|t| i. The kinds (iroot's irr): BQ_SUM (A√p + B√r)÷D; BQ_NEST
   σ√((A + B√r)÷D), σ in p; BQ_C (A√p + B√r i)÷D; BQ_I + either, times i, q the imaginary part's sign. Integers
   only, no tree: the arena is the equation's. Each root is read back in decimal128 before it is kept (§5). */
static abn in_err(const iroot *x);

/* square_free, gcd64 and put_root out of line: their inline copies stay where they were, and CAS 051's callers share these */
static __attribute__((noinline)) void bq_sqf(int64_t d, int64_t *k, int64_t *r)
{
    square_free(d, k, r);
}

static __attribute__((noinline)) int64_t bq_gcd(int64_t a, int64_t b)
{
    return gcd64(a, b);
}

static __attribute__((noinline)) void bq_root(out_t *w, const iroot *x)
{
    put_root(w, x);
}
static abn bq_term(int64_t A, int64_t p)
{
    abn t = abn_of(p), a = abn_of(A);
    if (p == 1) return a;
    if (abn_sqrt(&t, &t) != ABN_OK) return abn_zero();
    abn_mul(&t, &t, &a);
    return t;
}

/* kinds 5 and 6's value (21 and 22's imaginary part), kind 4's real part */
static __attribute__((noinline)) abn bq_val(const iroot *x)
{
    abn s, t, d = abn_of(x->D);
    if ((x->irr & 15) == BQ_NEST) {
        s = abn_of(x->A), t = bq_term(x->B, x->r), abn_add(&s, &s, &t), abn_div(&s, &s, &d);
        if (abn_sqrt(&s, &s) != ABN_OK) return abn_zero();
        return x->p < 0 ? abn_neg(&s) : s;
    }
    s = bq_term(x->A, x->p);
    if ((x->irr & 15) == BQ_SUM) t = bq_term(x->B, x->r), abn_add(&s, &s, &t);
    abn_div(&s, &s, &d);
    return s;
}

/* a z^4 + b z^2 + c at z = re + im i, within 1E-24 of its terms' size (CAS 008 rule 6) */
static bool bq_ok(const iroot *x, const int64_t *f)
{
    abn re = bq_val(x), im = abn_zero(), x2, y2, u, v, t, k, s, m, tol;
    if (x->irr == BQ_C) im = bq_term(x->B, x->r), t = abn_of(x->D), abn_div(&im, &im, &t);
    else if (x->irr > BQ_I) im = re, re = abn_zero();
    abn_mul(&x2, &re, &re), abn_mul(&y2, &im, &im);
    abn_sub(&u, &x2, &y2), abn_mul(&v, &re, &im), t = abn_of(2), abn_mul(&v, &v, &t);  /* z² = u + v i */
    abn_add(&m, &x2, &y2);                                                            /* |z|² */
    abn_mul(&x2, &u, &u), abn_mul(&y2, &v, &v), abn_sub(&s, &x2, &y2);
    abn_mul(&t, &u, &v), k = abn_of(2), abn_mul(&t, &t, &k);                          /* z⁴ = s + t i */
    k = abn_of(f[4]), abn_mul(&s, &s, &k), abn_mul(&t, &t, &k);
    k = abn_of(f[2]), abn_mul(&x2, &u, &k), abn_add(&s, &s, &x2), abn_mul(&y2, &v, &k), abn_add(&t, &t, &y2);
    k = abn_of(f[0]), abn_add(&s, &s, &k);
    k = abn_of(f[2] < 0 ? -f[2] : f[2]), abn_mul(&x2, &m, &k), abn_mul(&m, &m, &m), k = abn_of(f[4]), abn_mul(&m, &m, &k);
    abn_add(&m, &m, &x2), k = abn_of(f[0] < 0 ? -f[0] : f[0]), abn_add(&m, &m, &k);
    tol = abn_from_int(10), abn_ipow(&tol, -24), abn_mul(&tol, &tol, &m);
    s = abn_abs(&s), t = abn_abs(&t);
    return abn_cmp(&s, &tol) <= 0 && abn_cmp(&t, &tol) <= 0;
}

/* A×SQRT(p), signed: lead prints no +; a coefficient 1 and a radicand 1 left out */
static void bq_tput(out_t *w, int64_t A, int64_t p, bool lead)
{
    int64_t a = A < 0 ? -A : A;
    if (A < 0) puts_(w, "-");
    else if (!lead) puts_(w, "+");
    if (p == 1) {
        put_int(w, a);
        return;
    }
    if (a != 1) put_int(w, a), puts_(w, TIMES);
    puts_(w, "SQRT("), put_int(w, p), puts_(w, ")");
}

static __attribute__((noinline)) void bq_put(out_t *w, const iroot *x)
{
    bool im = x->irr > BQ_I, paren = x->D != 1 || im;
    if ((x->irr & 15) == BQ_NEST) {
        iroot y = *x;
        y.irr = 1;
        if (x->p < 0) puts_(w, "-");
        puts_(w, "SQRT("), bq_root(w, &y), puts_(w, ")");
        if (im) puts_(w, TIMES), puts_(w, "0i1");
        return;
    }
    if (x->irr == BQ_C) paren = x->D != 1;
    if (paren) puts_(w, "(");
    bq_tput(w, x->A, x->p, true);
    if (x->irr == BQ_C) {
        int64_t b = x->B < 0 ? -x->B : x->B;
        puts_(w, x->B < 0 ? "-" : "+");
        if (b != 1) put_int(w, b), puts_(w, TIMES);
        if (x->r != 1) puts_(w, "SQRT("), put_int(w, x->r), puts_(w, ")"), puts_(w, TIMES);
        puts_(w, "0i1");
    } else bq_tput(w, x->B, x->r, false);
    if (paren) puts_(w, ")");
    if (im) puts_(w, TIMES), puts_(w, "0i1");
    if (x->D != 1) puts_(w, DIVIDE), put_int(w, x->D);
}

/* √(p÷q) = *k √*rho ÷ *den (p ≥ 0, q > 0) */
static __attribute__((noinline)) void bq_sq(int64_t p, int64_t q, int64_t *k, int64_t *rho, int64_t *den)
{
    int64_t g = bq_gcd(p, q);
    p /= g, q /= g;
    bq_sqf(p * q, k, rho);
    g = bq_gcd(*k, q), *k /= g, *den = q / g;
}

/* x into rs after its check, as a new entry (a repeated root reads back as a root: only the count sees it); false
   where it doesn't check */
static __attribute__((noinline)) bool bq_add(iroot *rs, int *nr, iroot x, const int64_t *f)
{
    int n = *nr;
    x.v = x.irr > BQ_I ? abn_zero() : bq_val(&x);
    if (!bq_ok(&x, f)) return false;
    add_root(rs, nr, x);
    return *nr == n + 1;
}

/* f = a X^4 + b X^2 + c (a > 0, b and c not 0): its roots into rs, true; the complex ones only under cx, else counted
   in *ncx; false (rs as it was) where a root can't be written or doesn't check */
static __attribute__((noinline, cold)) bool bq_roots(iroot *rs, int *nr, const ipoly *f, bool cx, int *ncx)
{
    int64_t a = f->a[4], b = f->a[2], cc = f->a[0], d = b * b - 4 * a * cc, k, r, m = -1, k1, r1, d1, k2, r2, d2, D;
    int n0 = *nr;
    if (a <= 0 || !b || !cc || !d) return false;
    if (a * cc > 0) m = lq_iroot(a * cc, 2);                     /* -1: not a square */
    bq_sqf(d < 0 ? -d : d, &k, &r);
    if (d < 0) {                                                  /* Y a complex pair: √s ± √|t| i, s, |t| > 0 */
        if (!cx) return *ncx += 4, true;
        if (m < 0) return false;
        bq_sq(-b + 2 * m, 4 * a, &k1, &r1, &d1), bq_sq(b + 2 * m, 4 * a, &k2, &r2, &d2);
        D = d1 / bq_gcd(d1, d2) * d2;
        for (int i = 0; i < 4; i++) {
            iroot x = {BQ_C, r1, 1, (i < 2 ? -k1 : k1) * (D / d1), (i & 1 ? k2 : -k2) * (D / d2), r2, D, 1, {{0}}};
            if (!bq_add(rs, nr, x, f->a)) goto no;
        }
        return true;
    }
    for (int s = -1; s <= 1; s += 2) {                            /* Y = (-b + s k√r)÷(2a) */
        int64_t A = -b, B = s * k, g = bq_gcd(bq_gcd(A < 0 ? -A : A, k), 2 * a), e;
        iroot x = {BQ_NEST, 1, 1, 0, 0, r, 2 * a / g, 1, {{0}}};
        A /= g, B /= g;
        if ((A >= 0) == (B >= 0)) e = A > 0 ? 1 : -1;
        else e = (A * A > B * B * r) == (A > 0) ? 1 : -1;
        if (e < 0 && !cx) {
            *ncx += 2;
            continue;
        }
        x.A = e * A, x.B = e * B;
        if (m >= 0) {                                             /* √|Y| = √s + s e √t, s > t > 0 */
            bq_sq(e * -b + 2 * m, 4 * a, &k1, &r1, &d1), bq_sq(e * -b - 2 * m, 4 * a, &k2, &r2, &d2);
            if (r1 == r2) goto no;
            D = d1 / bq_gcd(d1, d2) * d2, k1 *= D / d1, k2 *= s * e * (D / d2);
            if (r1 > r2) x.A = k2, x.p = r2, x.B = k1, x.r = r1;
            else x.A = k1, x.p = r1, x.B = k2, x.r = r2;
            g = bq_gcd(bq_gcd(k1 < 0 ? -k1 : k1, k2 < 0 ? -k2 : k2), D);
            x.irr = BQ_SUM, x.A /= g, x.B /= g, x.D = D / g;
        }
        if (e < 0) x.irr += BQ_I;
        for (int i = -1; i <= 1; i += 2) {
            iroot y = x;
            y.q = i;
            if ((y.irr & 15) == BQ_SUM) y.A *= i, y.B *= i;     /* the sum negated */
            else y.p = i;
            if (!bq_add(rs, nr, y, f->a)) goto no;
        }
    }
    return true;
no:
    *nr = n0;
    return false;
}

/* ruling 3: beside a CAS 051 root, another factor's root is in its place past 8 times the two bounds (CAS 050's
   test), its real part and then its |imaginary part|; false (UNDECIDED) where a step isn't decided. Two of CAS 051's
   are one biquadratic's, in order by construction (§4); two of the others are as 1.16.0 orders them */
/* A test build (tests/incheck_check.c) defines this to move another factor's root beside a CAS 051 root after the
   sort, which no input found reaches: within the bound bq_sorted must refuse it */
#ifndef CASIM_BQ_PLANT
#define CASIM_BQ_PLANT(rs, nr) ((void)0)
#endif

static __attribute__((noinline)) bool bq_sorted(const iroot *rs, int nr)
{
    for (int i = 1; i < nr; i++) {
        const iroot *a = &rs[i - 1], *b = &rs[i];
        abn d, e, f, k = abn_of(8);
        if ((a->irr >= BQ_C) == (b->irr >= BQ_C) || is_cplx(a) != is_cplx(b)) continue;
        e = in_err(a), f = in_err(b), abn_add(&e, &e, &f), abn_mul(&e, &e, &k);
        abn_sub(&d, &a->v, &b->v), d = abn_abs(&d);
        if (abn_cmp(&d, &e) > 0) continue;
        if (!is_cplx(a)) return false;
        d = im_abs(a), f = im_abs(b), abn_sub(&d, &d, &f), d = abn_abs(&d);
        if (abn_cmp(&d, &e) <= 0) return false;
    }
    return true;
}

/* The answer's text (abacus #4841): its status first, then each root once, ascending, "; " between. */
static void put_ineq(ctx *c, out_t *w, iroot *rs, int nr, int left, solve_ws *s);

/* The factors' roots into rs (rational_root, quad_roots, cx as solve's bit), and the degree of those printing none (a
   pair without the bit, or a check refused): put_solution's, and CAS 056's for page 0's roots */
static __attribute__((noinline)) int fac_roots(const solve_ws *s, iroot *rs, int *nr, bool cx)
{
    int left = 0;
    for (int i = 0; i < s->nfac; i++) {
        const ifac *x = &s->fac[i];
        if (x->deg == 1) rational_root(rs, nr, x->b, x->a, x->mult);
        else if (!quad_roots(rs, nr, x->a, x->b, x->c, x->mult, cx)) left += 2 * x->mult;
    }
    return left;
}

/* ascending, by value in decimal128 (34 digits); the complex pairs after the reals (root_after) */
static __attribute__((noinline)) void sort_roots(iroot *rs, int nr)
{
    for (int i = 1; i < nr; i++) {
        iroot t = rs[i];
        int j = i;
        while (j > 0 && root_after(&rs[j - 1], &t)) rs[j] = rs[j - 1], j--;
        rs[j] = t;
    }
}

/* put_root out of line, for CAS 056's pages (put_root is inline in put_solution) */
static __attribute__((noinline)) void put_root_(out_t *w, const iroot *x)
{
    put_root(w, x);
}

static __attribute__((noinline, cold)) int ip_nreal(ctx *c, const ipoly *f, bool pos);

static __attribute__((noinline)) void put_solution(ctx *c, out_t *w, ipoly *f, int var, solve_ws *s, int32_t *dq)
{
    char name[2] = {(char)('A' + var), '\0'};
    iroot *rs;
    int nr = 0, zero = 0;
    ref room = grab(c, SOLVE_DEG * sizeof(iroot));
    if (!room) return;
    rs = (iroot *)(void *)nd(c, room);
    if (REL(c) >= 4) {                                  /* CAS 050: f's copy for the check by points */
        if (!(s->g = grab(c, sizeof(ipoly)))) return;
        s->var = (uint8_t)var, *(ipoly *)(void *)nd(c, s->g) = *f;
        if (f->n <= 0) {
            put_ineq(c, w, rs, 0, f->n, s);
            return;
        }
    }
    if (f->n < 0) {
        puts_(w, "EVERY "), puts_(w, name);
        return;
    }
    if (f->n == 0) {
        puts_(w, "NO SOLUTION");
        return;
    }
    {
        int terms = 0;                                  /* x^n + c, c ≠ 0, as typed: CAS 041's and 043's */
        for (int i = 0; i <= f->n; i++) terms += f->a[i] != 0;
        s->bqcx = terms > 2 || f->a[0] == 0;            /* CAS 051 may read f's leftover (the count's byte, for now) */
    }
    while (f->n >= 1 && f->a[0] == 0) {                 /* the root 0, and its multiplicity */
        memmove(f->a, f->a + 1, (size_t)f->n * sizeof f->a[0]);
        f->n--, zero++;
    }
    s->nfac = 0;
    factors(c, f, s, dq);
    if (s->bqcx && (s->bqcx = 0, f->n == 4) && !f->a[1] && !f->a[3]) {
        int ncx = 0;
        if (bq_roots(rs, &nr, f, (c->nm & NM_CX) && REL(c) < 4, &ncx)) f->n = 0, s->bqcx = (uint8_t)ncx;
    }
    /* CAS 060: what factoring left, of even degree, with no real root (counted exactly): its roots join the CPLX count
       and nothing is left, so the line is NO REAL ROOTS or SOLVED. Not with the bit, which owes those roots, nor for
       a relation (put_ineq's) */
    if (f->n >= 4 && !(f->n & 1) && !(c->nm & NM_CX) && REL(c) < 4 && ip_nreal(c, f, false) == 0)
        s->bqcx = (uint8_t)(s->bqcx + f->n), f->n = 0;
    if (zero) rational_root(rs, &nr, 0, 1, zero);
    f->n += fac_roots(s, rs, &nr, (c->nm & NM_CX) && REL(c) < 4);
    if (REL(c) >= 4) {
        put_ineq(c, w, rs, nr, f->n, s);
        return;
    }
    sort_roots(rs, nr);
    CASIM_BQ_PLANT(rs, nr);
    if (!bq_sorted(rs, nr)) {
        c->st = CASIM_UNDECIDED;
        return;
    }
    if (f->n >= 3) {
        puts_(w, "PARTIAL, DEGREE "), put_int(w, f->n), puts_(w, " LEFT");
    } else puts_(w, nr ? "SOLVED" : "NO REAL ROOTS");
    bool note = (nr || f->n >= 3) && !(c->nm & NM_CX);   /* CAS 028: NO REAL ROOTS says it already */
    for (int i = 0; i < nr; i++) {
        puts_(w, i ? "; " : ": "), puts_(w, name), puts_(w, "=");
        if (rs[i].irr >= BQ_C) bq_put(w, &rs[i]);
        else put_root(w, &rs[i]);
    }
    if (note) put_left_out(w, s);
}

static bool ls_solve(ctx *c, out_t *w, int var);
static __attribute__((noinline)) bool eq_run(ctx *c, out_t *w, int var, size_t base);
static casim_status ls_end(ctx *c, out_t *w);

/* ---- CAS 050: inequalities, f op 0 (work/050-inequalities.md, abacus #21231, Michael's A206) ----
   solve reads one relation in place of = (parse, REL), clear turns it round when it negates f, and put_solution
   collects the real roots as for an equation and hands them here. The set is f's sign between the roots: f's lead
   (positive) right of the largest, flipping at each root of odd multiplicity. The roots are ordered exactly (two
   rationals), by construction (one quadratic's pair, a pure power's two), or by value past 8 times their error bounds
   (CAS 022's test), else UNDECIDED; each interval's sign is then checked at a point inside it, by value past its bound,
   else UNDECIDED, so the walk alone never prints a set. A factor left unsolved prints PARTIAL alone, never a part of a
   set; a whole pure power gives its roots as CAS 041 does. The pieces ascend, "; " between: X<a, a<X<b (≤ for a kept
   end), X>b, X=a. */
typedef struct {
    iroot *r;                   /* put_solution's roots, sorted here in place */
    ref x[SOLVE_DEG];           /* a pure power's root as a tree (r[i].irr == 3) */
    abn e[SOLVE_DEG];           /* each root's value's error bound */
    int8_t sg[SOLVE_DEG + 1];   /* f's sign on each interval, left to right */
} ineq_ws;

/* k × 10^-33: decimal128's unit roundoff is 5 × 10^-34 */
static __attribute__((noinline)) abn in_u(int k)
{
    abn r = abn_of(k), t = abn_of(1000000000000000000LL);
    if (abn_div(&r, &r, &t) != ABN_OK || (t = abn_of(1000000000000000LL), abn_div(&r, &r, &t)) != ABN_OK) return abn_zero();
    return r;
}

static abn bq_err(const iroot *x);

/* a root's value's error bound, its four roundings with room: 4u(|A| + 2|B|√r)/D, or 4u|p|/q */
static __attribute__((noinline)) abn in_err(const iroot *x)
{
    abn a, b, t, u = in_u(4);
    if (x->irr >= BQ_C) return bq_err(x);
    if (x->irr == 0) a = abn_of(x->p < 0 ? -x->p : x->p), b = abn_of(x->q);
    else {
        t = abn_of(x->r);
        if (abn_sqrt(&t, &t) != ABN_OK) return abn_of(1);
        b = abn_of(2 * (x->B < 0 ? -x->B : x->B)), abn_mul(&t, &t, &b);
        a = abn_of(x->A < 0 ? -x->A : x->A), abn_add(&a, &a, &t), b = abn_of(x->D);
    }
    abn_div(&a, &a, &b), abn_mul(&a, &a, &u);
    return a;
}

/* CAS 051's bounds (§4): a nested root √W, W's bound over 2√W and 16u(√W + 1); a sum, 8u(|A|√p + |B|√r)÷D; a
   complex one, the same of its real part (its imaginary part's is no larger) */
static __attribute__((noinline)) abn bq_err(const iroot *x)
{
    abn a, b, t;
    if ((x->irr & 15) == BQ_NEST) {
        iroot y = *x;
        y.irr = 1, a = in_err(&y), b = bq_val(x), b = abn_abs(&b), t = abn_of(2), abn_mul(&t, &t, &b);
        if (abn_div(&a, &a, &t) != ABN_OK) return abn_of(1);
        t = abn_of(1), abn_add(&b, &b, &t), t = in_u(16), abn_mul(&b, &b, &t), abn_add(&a, &a, &b);
        return a;
    }
    a = bq_term(x->A < 0 ? -x->A : x->A, x->p), b = bq_term(x->B < 0 ? -x->B : x->B, x->r), abn_add(&a, &a, &b);
    b = abn_of(x->D), abn_div(&a, &a, &b), t = in_u(8), abn_mul(&a, &a, &t);
    return a;
}

/* whether roots i < j are one quadratic factor's pair: (A ∓ B√r)/D */
static bool in_pair(const ineq_ws *W, int i, int j)
{
    const iroot *a = &W->r[i], *b = &W->r[j];
    return a->irr == 1 && b->irr == 1 && a->A == b->A && a->r == b->r && a->D == b->D && a->B == -b->B;
}

/* -1 when root i < root j, 1 when i > j, 0 when not decided */
static __attribute__((noinline)) int in_cmp(const ineq_ws *W, int i, int j)
{
    const iroot *a = &W->r[i], *b = &W->r[j];
    abn d, e, k = abn_of(8);
    if (a->irr == 0 && b->irr == 0) {
        int64_t l = a->p * b->q, r = b->p * a->q;               /* |p|, q ≤ 10^7 */
        return l < r ? -1 : l > r;
    }
    if (in_pair(W, i, j)) return a->B < b->B ? -1 : 1;        /* the minus branch first (D > 0) */
    if (abn_sub(&d, &a->v, &b->v) != ABN_OK || abn_add(&e, &W->e[i], &W->e[j]) != ABN_OK ||
        abn_mul(&e, &e, &k) != ABN_OK)
        return 0;
    k = abn_abs(&d);
    if (abn_cmp(&k, &e) <= 0) return 0;
    return abn_is_negative(&d) ? -1 : 1;
}

/* f's sign at t by Horner, decided past 8 times the bound 4(n+1)u Σ|a_k||t|^k; 0 when not decided */
static __attribute__((noinline)) int in_sign(const ipoly *f, const abn *t)
{
    abn s = abn_of(f->a[f->n]), m = abn_abs(&s), at = abn_abs(t), k, g;
    for (int i = f->n - 1; i >= 0; i--) {
        k = abn_of(f->a[i]);
        if (abn_mul(&s, &s, t) != ABN_OK || abn_add(&s, &s, &k) != ABN_OK) return 0;
        k = abn_abs(&k);
        if (abn_mul(&m, &m, &at) != ABN_OK || abn_add(&m, &m, &k) != ABN_OK) return 0;
    }
    g = in_u(8 * 4 * (f->n + 1));
    if (abn_mul(&m, &m, &g) != ABN_OK) return 0;
    k = abn_abs(&s);
    if (abn_cmp(&k, &m) <= 0) return 0;
    return abn_is_negative(&s) ? -1 : 1;
}

/* root i as solve prints it, without its multiplicity */
static __attribute__((noinline)) void in_put(ctx *c, out_t *w, ineq_ws *W, int i)
{
    if (W->r[i].irr == 3) print(c, w, W->x[i]);
    else if (W->r[i].irr >= BQ_C) bq_put(w, &W->r[i]);
    else {
        iroot x = W->r[i];
        x.mult = 1;
        put_root(w, &x);
    }
}

/* A test build (tests/incheck_check.c) defines this to spoil the walk's signs before the check by points, which must
   then refuse them (UNDECIDED, never the spoiled set) */
#ifndef CASIM_IN_PLANT
#define CASIM_IN_PLANT(sg, m) ((void)0)
#endif
/* and this to stop const_val at the depth guard, which no input reaches here (a pure power's roots are 3 levels deep,
   put_ineq at depth 0): the line must keep its NO_ROOM (CAS 058) */
#ifndef CASIM_IN_DEPTH
#define CASIM_IN_DEPTH(c) ((void)0)
#endif

/* the set of f op 0 from nr real roots rs (left: f's degree no factor gave, -1 for f = 0); s holds f's copy */
static __attribute__((noinline, cold)) void put_ineq(ctx *c, out_t *w, iroot *rs, int nr, int left, solve_ws *s)
{
    static const char *const LE = "\xe2\x89\xa4", *const GE = "\xe2\x89\xa5";
    char name[2] = {(char)('A' + s->var), '\0'};
    int m, pieces = 0, kept[2 * SOLVE_DEG + 1];
    bool up = REL(c) & REL_GT, eq = REL(c) & REL_EQ, pure = false;
    ref room = grab(c, sizeof(ineq_ws));
    ineq_ws *W;
    const ipoly *g = (const ipoly *)(void *)nd(c, s->g);
    if (!room) return;
    W = (ineq_ws *)(void *)nd(c, room);
    if (left < 0) {                                     /* 0 op 0 */
        puts_(w, eq ? "EVERY " : "NO SOLUTION");
        if (eq) puts_(w, name);
        return;
    }
    W->r = rs;
    if (left > 0) {                                     /* a factor left: a whole pure power, else PARTIAL alone */
        long n;
        int64_t p, q;
        ref x[2];
        int want;
        size_t mark = c->used;
        if (!pp_read(c, s->var, &n, &p, &q) || (want = pp_roots(c, n, p, q, x)) < 0) {
            td_drop(c, mark);
            if (c->st != CASIM_NO_ROOM) c->st = CASIM_OK;
            puts_(w, "PARTIAL, DEGREE "), put_int(w, left), puts_(w, " LEFT");
            return;
        }
        nr = 0, pure = true;                            /* pp_roots's order: -ρ first */
        for (int i = 2 - want; i < 2; i++) {
            iroot z = {3, 0, 1, 0, 0, 0, 1, 1, {{0}}};
            CASIM_IN_DEPTH(c);
            if (const_val(c, x[i], &z.v) != CV_OK) {
                c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;    /* the depth guard's NO_ROOM stays */
                return;
            }
            W->x[nr] = x[i], W->r[nr++] = z;
        }
    }
    for (int i = 0; i < nr && !pure; i++) W->e[i] = in_err(&W->r[i]);
    for (int i = 1; i < nr && !pure; i++) {             /* ascending, each step decided */
        iroot t = W->r[i];
        abn te = W->e[i];
        int j = i, k;
        while (j > 0) {
            W->r[j] = t, W->e[j] = te;
            if ((k = in_cmp(W, j - 1, j)) == 0) {
                c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;
                return;
            }
            if (k < 0) break;
            W->r[j] = W->r[j - 1], W->e[j] = W->e[j - 1], j--;
        }
        W->r[j] = t, W->e[j] = te;
    }
    m = nr;
    W->sg[m] = 1;                                       /* clear made the lead positive */
    for (int i = m - 1; i >= 0; i--) W->sg[i] = (int8_t)(W->r[i].mult & 1 ? -W->sg[i + 1] : W->sg[i + 1]);
    CASIM_IN_PLANT(W->sg, m);
    for (int i = 0; i <= m; i++) {                      /* the check: each interval's sign at a point inside it */
        abn t, one = abn_of(1), two = abn_of(2);
        if (m == 0) t = abn_zero();
        else if (i == 0) abn_sub(&t, &W->r[0].v, &one);
        else if (i == m) abn_add(&t, &W->r[m - 1].v, &one);
        else if (in_pair(W, i - 1, i)) t = abn_of(W->r[i].A), one = abn_of(W->r[i].D), abn_div(&t, &t, &one);   /* A/D */
        else abn_add(&t, &W->r[i - 1].v, &W->r[i].v), abn_div(&t, &t, &two);
        if (in_sign(g, &t) != W->sg[i]) {
            c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;
            return;
        }
    }
    /* the line's elements, left to right: interval 0, root 0, interval 1, ..., root m-1, interval m */
    for (int e = 0; e <= 2 * m; e++) kept[e] = e & 1 ? eq : (W->sg[e / 2] > 0) == up;
    for (int e = 0, e1; e <= 2 * m; e = e1 + 1) {
        if (!kept[e]) {
            e1 = e;
            continue;
        }
        for (e1 = e; e1 < 2 * m && kept[e1 + 1]; e1++) {}
        if (e == 0 && e1 == 2 * m) {
            puts_(w, "EVERY "), puts_(w, name);
            return;
        }
        puts_(w, pieces++ ? "; " : "SOLVED: ");
        if (e == e1 && (e & 1)) puts_(w, name), puts_(w, "="), in_put(c, w, W, e / 2);
        else if (e == 0) puts_(w, name), puts_(w, e1 & 1 ? LE : "<"), in_put(c, w, W, e1 / 2);
        else if (e1 == 2 * m) puts_(w, name), puts_(w, e & 1 ? GE : ">"), in_put(c, w, W, (e - 1) / 2);
        else {
            in_put(c, w, W, (e - 1) / 2), puts_(w, e & 1 ? LE : "<"), puts_(w, name);
            puts_(w, e1 & 1 ? LE : "<"), in_put(c, w, W, e1 / 2);
        }
    }
    if (!pieces) puts_(w, "NO SOLUTION");
}

static __attribute__((noinline)) casim_status do_solve(const char *eqn, int var, int angle, char *out, size_t cap,
                                                        void *arena, size_t arena_cap, int sf)
{
    ctx c;
    ref n = SPARE, ws, cr, dq;
    out_t w = {out, cap < SLOT ? cap : SLOT, 0, false};
    ipoly f;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    size_t mark;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = (sf & SF_RTL) != 0;
    if (sf & SF_CX) c.nm |= NM_CX;
    if (sf & SF_REL) REL_SET(&c, sf & SF_STEP ? 2u : 1u);
    c.opaque = true;
    cr = grab(&c, 2 * (SOLVE_DEG + 1) * sizeof(rat));
    mark = c.used;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st != CASIM_OK || cap == 0) return finish(&c, n, out, cap < SLOT ? cap : SLOT);
    {
        /* L - R, or the expression, as typed */
        rat *co = (rat *)(void *)nd(&c, cr), *r2 = co + SOLVE_DEG + 1;
        if (nd(&c, n)->kind == K_REQ) {
            pw(&c, nd(&c, n)->a, var, co);
            pw(&c, nd(&c, n)->b, var, r2);
            for (int k = 0; k <= SOLVE_DEG && c.st == CASIM_OK; k++) {
                r2[k].p = -r2[k].p;
                if (!rat_add(&co[k], &co[k], &r2[k])) c.st = CASIM_NO_ROOM;
            }
        } else pw(&c, n, var, co);
    }
    if (c.st == CASIM_NOT_NUMERIC && REL(&c) < 4 && ls_solve(&c, &w, var)) return ls_end(&c, &w);   /* CAS 050: numbers only */
    if ((c.st == CASIM_NOT_POLYNOMIAL || c.st == CASIM_NOT_NUMERIC) && REL(&c) < 4 && eq_run(&c, &w, var, mark)) {   /* CAS 057 */
        ((rat *)(void *)nd(&c, 2))->q = -1;     /* show steps: no page (BAD_ARG), after CAS 038's tail marked q 0 */
        return ls_end(&c, &w);
    }
    if (c.st != CASIM_OK) return pw_refused(&c, n, var), finish(&c, SPARE, out, cap < SLOT ? cap : SLOT);
    /* the tree is done with: its arena goes to the search (show steps reads cr and ws here afterwards: do_ssteps) */
    c.used = mark;
    ws = grab(&c, sizeof(solve_ws));
    dq = grab(&c, SOLVE_DIVS * sizeof(int32_t));
    if (c.st == CASIM_OK && clear(&c, (rat *)(void *)nd(&c, cr), &f))
        put_solution(&c, &w, &f, var, (solve_ws *)(void *)nd(&c, ws), (int32_t *)(void *)nd(&c, dq));
    if (c.st == CASIM_OK && !w.full) pp_pass(&c, &w, var);            /* CAS 041 and 043: x^n = c */
    if (w.full && c.st == CASIM_OK) c.st = CASIM_TOO_LONG;
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, cap < SLOT ? cap : SLOT);
    return CASIM_OK;
}

/* ---- the API: CAS 005 ---- */

/* do_solve's flags from a public call: STU's text, and CAS 020's complex roots where the angle asks and the model's
   equations can read them (not the 33s's, abacus #9362) */
static int solve_flags(int model, int angle)
{
    return (model == CASIM_MODEL_STU ? SF_RTL : 0) | ((angle & ANGLE_CX) && model != CASIM_MODEL_33 ? SF_CX : 0);
}

static casim_status solve_(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                           size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model)) return CASIM_BAD_ARG;
    return do_solve(eqn, var, angle, out, cap, arena, arena_cap, solve_flags(model, angle) | SF_REL);
}

casim_status casim_solve(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                         size_t arena_cap)
{
    return unpoint(solve_(eqn, var, model, angle, out, cap, arena, arena_cap), out, cap);
}

/* ---- show steps, 3: solve (work/steps-solve.md; design #6286, approved #6288) ----
   solve's own run, unchanged (the polynomial as typed, clear, put_solution), then a printer over what it leaves: the
   moved coefficients, the cleared polynomial, the factors and what is left. No records: every page runs solve and
   prints step k, the walk counting every step either way. */

typedef struct {
    int k, at, one;
    size_t cap;                 /* the caller's: a step line's bound (the answer keeps plain solve's) */
    casim_step_info *info;
} sstep_t;

/* the printer's room, in the arena: the typed text's comparison, what is left as each factor goes, the factors in
   the order they print, a factor's roots */
typedef struct {
    ipoly g, cur, q, before;
    ifac fs[SOLVE_DEG];
    iroot r[2];
    char t[SLOT];
    bool pure;                          /* CAS 041: no root 0, so x^n = c may have its page (CAS 043: bit or not) */
    bool cx;                            /* CAS 051: the complex bit, for the BIQUADRATIC page */
} sswork;

/* whether this step is page k (counted either way); out starts afresh for it, but for the answer, already there */
static bool ss_hit(sstep_t *S, out_t *w, int depth, int line, int rule)
{
    if (line == CASIM_STEP_TEMPLATE && S->one) return false;
    if (S->at++ != S->k) return false;
    S->info->depth = depth, S->info->line = line, S->info->rule = rule;
    if (rule != CASIM_RULE_ANSWER) {
        w->cap = S->cap, w->n = 0, w->full = false;
        if (w->cap) w->o[0] = '\0';
    }
    return true;
}

/* co as a student writes it: descending powers, each coefficient a whole number or p÷q after its power */
static void ss_rpoly(out_t *w, const rat *co, int var)
{
    char name[2] = {(char)('A' + var), '\0'};
    bool any = false;
    for (int k = SOLVE_DEG; k >= 0; k--) {
        int64_t p = co[k].p, ap = p < 0 ? -p : p;
        if (!p) continue;
        if (p < 0) puts_(w, "-");
        else if (any) puts_(w, "+");
        if (ap != 1 || k == 0) put_int(w, ap);
        if (k > 0) {
            if (ap != 1) puts_(w, TIMES);
            puts_(w, name);
            if (k > 1) puts_(w, "^"), put_int(w, k);
        }
        if (co[k].q != 1) puts_(w, DIVIDE), put_int(w, co[k].q);
        any = true;
    }
    if (!any) puts_(w, "0");
}

/* p the same way, in parentheses when paren and it has two terms or more */
static __attribute__((noinline)) void ss_ipoly(out_t *w, const ipoly *p, int var, bool paren)
{
    rat r[SOLVE_DEG + 1];
    int terms = 0;
    for (int k = 0; k <= SOLVE_DEG; k++) r[k].p = k <= p->n ? p->a[k] : 0, r[k].q = 1, terms += r[k].p != 0;
    if (paren && terms > 1) puts_(w, "(");
    ss_rpoly(w, r, var);
    if (paren && terms > 1) puts_(w, ")");
}

static void ss_fac_poly(const ifac *x, ipoly *p)
{
    if (x->deg == 1) p->n = 1, p->a[1] = x->a, p->a[0] = -x->b;
    else p->n = 2, p->a[2] = x->a, p->a[1] = x->b, p->a[0] = x->c;
}

/* the order (#6288, D1): linear factors ascending by root (p/q: |p|, q <= 10^7, so the products are exact), then
   quadratics ascending by (a, b, c) */
static bool ss_before(const ifac *x, const ifac *y)
{
    if (x->deg != y->deg) return x->deg < y->deg;
    if (x->deg == 1) return x->b * y->a < y->b * x->a;
    return x->a != y->a ? x->a < y->a : x->b != y->b ? x->b < y->b : x->c < y->c;
}

static bool ipmul(ipoly *a, const ipoly *b);

/* whether p (degree >= 2, its leading coefficient positive) is r^k for a whole k >= 2, the largest k: r and k into
   *r and *k. Each coefficient of r is solved for from the top (p's at X^(n-j) is k·c^(k-1)·r_(m-j) plus what the
   ones above give), and r^k is multiplied back and compared: exact, false on any overflow. */
static __attribute__((noinline)) bool ss_power(const ipoly *p, ipoly *r, int *k)
{
    for (int kk = p->n; kk >= 2; kk--) {
        int m = p->n / kk;
        int64_t lo = 1, hi = p->a[p->n], c = 0, lead = kk, t;
        ipoly q;
        bool ok = true;
        if (p->n % kk) continue;
        /* c with c^kk the leading coefficient, by bisection (a power past it, or past int64, is too big) */
        while (lo <= hi && !c) {
            int64_t mid = lo + (hi - lo) / 2;
            bool big = false;
            t = 1;
            for (int i = 0; i < kk && !big; i++) big = __builtin_mul_overflow(t, mid, &t) || t > p->a[p->n];
            if (!big && t == p->a[p->n]) c = mid;
            else if (big) hi = mid - 1;
            else lo = mid + 1;
        }
        for (int i = 1; i < kk && c && ok; i++) ok = !__builtin_mul_overflow(lead, c, &lead);   /* k·c^(k-1) */
        if (!c || !ok) continue;
        memset(r, 0, sizeof *r);
        r->n = m;
        r->a[m] = c;
        for (int j = 1; j <= m && ok; j++) {
            int64_t d;
            q = *r;
            for (int i = 1; i < kk && ok; i++) ok = ipmul(&q, r);
            if (!ok || __builtin_sub_overflow(p->a[p->n - j], q.a[p->n - j], &d) || d % lead) ok = false;
            else r->a[m - j] = d / lead;
        }
        q = *r;
        for (int i = 1; i < kk && ok; i++) ok = ipmul(&q, r);
        if (ok && q.n == p->n && memcmp(q.a, p->a, (size_t)(p->n + 1) * sizeof p->a[0]) == 0) {
            *k = kk;
            return true;
        }
    }
    return false;
}

/* what is left when nothing more is divided out: a perfect power as (r)^k, which shows why its degree is left */
static void ss_left(out_t *w, const ipoly *rest, int var, bool paren)
{
    ipoly r;
    int k;
    if (rest->n >= 2 && ss_power(rest, &r, &k)) ss_ipoly(w, &r, var, true), puts_(w, "^"), put_int(w, k);
    else ss_ipoly(w, rest, var, paren);
}

/* X^zero × the first nf factors, each to its multiplicity, × rest (when it is not 1), = 0; last: nothing more is
   divided out of rest */
static void ss_product(out_t *w, int var, int zero, const ifac *fs, int nf, const ipoly *rest, bool last)
{
    char name[2] = {(char)('A' + var), '\0'};
    bool any = false;
    if (zero) {
        puts_(w, name);
        if (zero > 1) puts_(w, "^"), put_int(w, zero);
        any = true;
    }
    for (int i = 0; i < nf; i++) {
        ipoly p;
        ss_fac_poly(&fs[i], &p);
        if (any) puts_(w, TIMES);
        ss_ipoly(w, &p, var, true);
        if (fs[i].mult > 1) puts_(w, "^"), put_int(w, fs[i].mult);
        any = true;
    }
    if (rest->n >= 1) {
        if (any) puts_(w, TIMES);
        if (last) ss_left(w, rest, var, any);
        else ss_ipoly(w, rest, var, any);
    }
    puts_(w, "=0");
}

/* v, in parentheses when negative (a value in the discriminant's arithmetic) */
static __attribute__((noinline)) void ss_val(out_t *w, int64_t v)
{
    if (v < 0) puts_(w, "(");
    put_int(w, v);
    if (v < 0) puts_(w, ")");
}

/* a quadratic factor = 0: the formula's values or the discriminant (template), then its roots */
static void ss_quadratic(sstep_t *S, out_t *w, sswork *W, const ifac *x, int var, bool solved, int nr)
{
    char name[2] = {(char)('A' + var), '\0'};
    int64_t d = x->b * x->b - 4 * x->a * x->c, k = 0, r = 1;
    ipoly p;
    ss_fac_poly(x, &p);
    if (d > 0) square_free(d, &k, &r);
    if (!solved) {                  /* not reached (abacus #5077): quad_roots refused a check, so solve leaves it */
        if (ss_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_LEFT))
            ss_ipoly(w, &p, var, false), puts_(w, "=0: DEGREE 2 LEFT");
        return;
    }
    /* the formula's values are its result already (d square-free, nothing to take out, once): one line */
    if (!(k == 1 && r > 1 && x->mult == 1) && ss_hit(S, w, 1, CASIM_STEP_TEMPLATE, CASIM_RULE_QUADRATIC_FORMULA)) {
        ss_ipoly(w, &p, var, false), puts_(w, "=0: ");
        if (d < 0) {
            ss_val(w, x->b), puts_(w, "^2-4"), puts_(w, TIMES), ss_val(w, x->a), puts_(w, TIMES), ss_val(w, x->c);
            puts_(w, "="), put_int(w, d), puts_(w, "<0");
        } else
            for (int sg = -1; sg <= 1; sg += 2) {
                if (sg > 0) puts_(w, "; ");
                puts_(w, name), puts_(w, "=");
                if (x->b) puts_(w, "("), put_int(w, -x->b), puts_(w, sg < 0 ? "-" : "+");
                else if (sg < 0) puts_(w, "-");
                puts_(w, "SQRT("), put_int(w, d), puts_(w, x->b ? "))" : ")"), puts_(w, DIVIDE), put_int(w, 2 * x->a);
            }
    }
    if (ss_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_QUADRATIC_FORMULA)) {
        ss_ipoly(w, &p, var, false), puts_(w, "=0: ");
        if (nr == 0) puts_(w, "NO REAL ROOTS");
        for (int j = 0; j < nr; j++) puts_(w, j ? "; " : ""), puts_(w, name), puts_(w, "="), put_root(w, &W->r[j]);
    }
}

/* b^(1÷k) as canon prints it: b for k 1, SQRT(b) for k 2, b^(1÷k) past that */
static void ss_kroot(out_t *w, int64_t b, long k)
{
    if (k == 2) puts_(w, "SQRT(");
    put_int(w, b);
    if (k == 2) puts_(w, ")");
    else if (k > 2) puts_(w, "^(1"), puts_(w, DIVIDE), put_int(w, (int64_t)k), puts_(w, ")");
}

/* x's largest m-th power, m dividing n: the base, with k = n÷m */
static __attribute__((noinline)) int64_t ss_kpart(int64_t x, long n, long *k)
{
    for (long m = n; m > 1; m--) {
        int64_t b;
        if (n % m == 0 && (b = lq_iroot(x, (int)m)) >= 0) return *k = n / m, b;
    }
    return *k = n, x;
}

/* show steps' last page, ANSWER, and before it, for x^n = c (W's g, with factoring's factor left of degree 3 or more,
   no root 0 and no complex bit), the page that reaches the answer (ruling 7): PURE POWER, x^n = c and then NO REAL ROOTS; its real
   root or two, as solve prints them, where factoring didn't reach them (c's numerator and denominator each a
   power's root, k ≥ 3 for one of them); or, where it did, NO OTHER REAL ROOT. Integers only: no tree is built here,
   so ss_walk's frame is as it was */
/* CAS 051's page (§7): what factoring left, a x^4 + b x^2 + c = 0, and x^2's two values as solve prints a
   quadratic's roots, or NO REAL ROOTS for x^2 complex without the bit; no page where the answer stays PARTIAL (the
   bit, d < 0 and a×c not a square). Integers only, as the PURE POWER page */
static __attribute__((noinline)) void ss_bq(out_t *w, sstep_t *S, int var, const sswork *W)
{
    char name[2] = {(char)('A' + var), '\0'};
    const ipoly *u = &W->cur;
    int64_t a = u->a[4], b = u->a[2], cc = u->a[0], d = b * b - 4 * a * cc, k, r, g;
    int terms = 0;
    if (u->n != 4 || u->a[1] || u->a[3] || !b || !cc || !d || a <= 0) return;
    for (int i = 0; W->pure && i <= W->g.n; i++) terms += W->g.a[i] != 0;
    if (terms == 2) return;                             /* x^n = c as typed: CAS 041's page (§1) */
    if (d < 0 && W->cx && lq_iroot(a * cc, 2) < 0) return;
    if (!ss_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_BIQUADRATIC)) return;
    ss_ipoly(w, u, var, false), puts_(w, "=0: ");
    if (d < 0 && !W->cx) {
        puts_(w, "NO REAL ROOTS");
        return;
    }
    bq_sqf(d < 0 ? -d : d, &k, &r);
    g = bq_gcd(bq_gcd(b < 0 ? -b : b, k), 2 * a);
    for (int s = -1; s <= 1; s += 2) {
        iroot y = {d < 0 ? 2 : 1, 0, 1, -b / g, s * (k / g), r, 2 * a / g, 1, {{0}}};
        if (s > 0) puts_(w, "; ");
        puts_(w, name), puts_(w, "^2="), bq_root(w, &y);
    }
}

static __attribute__((noinline)) void ss_answer(out_t *w, sstep_t *S, int var, const sswork *W)
{
    char name[2] = {(char)('A' + var), '\0'};
    const ipoly *g = &W->g;
    int64_t p, q, gc, bp, bq;
    long n = g->n, kp, kq;
    bool pure = W->pure && W->cur.n >= 3 && n >= 3 && g->a[0] != 0;
    for (long i = 1; pure && i < n; i++) pure = g->a[i] == 0;
    if (pure && ss_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_PURE_POWER)) {
        p = -g->a[0], q = g->a[n];
        if (q < 0) p = -p, q = -q;
        gc = gcd64(p < 0 ? -p : p, q), p /= gc, q /= gc;
        puts_(w, name), puts_(w, "^"), put_int(w, (int64_t)n), puts_(w, "="), put_int(w, p);
        if (q != 1) puts_(w, DIVIDE), put_int(w, q);
        puts_(w, ": ");
        bp = ss_kpart(p < 0 ? -p : p, n, &kp), bq = ss_kpart(q, n, &kq);
        if (!(n & 1) && p < 0) puts_(w, "NO REAL ROOTS");
        else if (kp <= 2 && kq <= 2) puts_(w, "NO OTHER REAL ROOT");
        else
            for (int s = (n & 1) ? 1 : -1; s <= 1; s += 2) {
                if (s > 0 && !(n & 1)) puts_(w, "; ");
                puts_(w, name), puts_(w, "=");
                if (s < 0 || p < 0) puts_(w, "-");
                ss_kroot(w, bp, kp);
                if (bq != 1) puts_(w, DIVIDE), ss_kroot(w, bq, kq);
            }
    }
    ss_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_ANSWER);
}

static __attribute__((noinline, cold)) void ss_walk(ctx *c, out_t *w, sstep_t *S, int var, bool eq, const char *typed,
                                              const rat *co, const ipoly *f0, const solve_ws *s)
{
    char name[2] = {(char)('A' + var), '\0'};
    ref wr = grab(c, sizeof(sswork));
    sswork *W;
    int zero = 0, nf = s->nfac;
    bool same = true;
    if (!wr) return;
    W = (sswork *)(void *)nd(c, wr);
    {
        /* moved to one side and multiplied out, unless that is the text as typed */
        out_t t = {W->t, SLOT, 0, false};
        size_t n = strlen(typed);
        ss_rpoly(&t, co, var), puts_(&t, "=0");
        if (!t.full && strcmp(W->t, typed) != 0 && (eq || strncmp(W->t, typed, n) != 0 || strcmp(W->t + n, "=0") != 0) &&
            ss_hit(S, w, 0, CASIM_STEP_RESULT, eq ? CASIM_RULE_BOTH_SIDES : CASIM_RULE_POLYNOMIAL))
            puts_(w, W->t);
        else if (t.full && ss_hit(S, w, 0, CASIM_STEP_RESULT, eq ? CASIM_RULE_BOTH_SIDES : CASIM_RULE_POLYNOMIAL))
            ss_rpoly(w, co, var), puts_(w, "=0");
    }
    if (f0->n >= 1) {
        for (int k = 0; k <= SOLVE_DEG; k++)
            if (co[k].q != 1 || co[k].p != (k <= f0->n ? f0->a[k] : 0)) same = false;
        if (!same && ss_hit(S, w, 0, CASIM_STEP_TEMPLATE, CASIM_RULE_INTEGER_COEFFICIENTS)) {
            rat m, l;
            if (!rat_make(&m, co[f0->n].q, co[f0->n].p) || !rat_make(&l, f0->a[f0->n], 1) || !rat_mul(&m, &m, &l)) {
                c->st = CASIM_NO_ROOM;              /* f0 = co × m, m too big for a rat */
                return;
            }
            puts_(w, "("), ss_rpoly(w, co, var), puts_(w, ")");
            if (m.q == 1) puts_(w, TIMES), ss_val(w, m.p);
            else if (m.p == 1) puts_(w, DIVIDE), put_int(w, m.q);
            else puts_(w, TIMES), puts_(w, "("), put_int(w, m.p), puts_(w, DIVIDE), put_int(w, m.q), puts_(w, ")");
            puts_(w, "=0");
        }
        if (!same && ss_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_INTEGER_COEFFICIENTS))
            ss_ipoly(w, f0, var, false), puts_(w, "=0");
        W->g = *f0;
        while (W->g.n >= 1 && W->g.a[0] == 0)
            memmove(W->g.a, W->g.a + 1, (size_t)W->g.n * sizeof W->g.a[0]), W->g.n--, zero++;
        W->pure = !zero;                        /* CAS 043: under the bit too (abacus #17279) */
        W->cx = (c->nm & NM_CX) != 0;
        if (zero && W->g.n >= 1 && ss_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_COMMON_FACTOR))
            ss_product(w, var, zero, W->fs, 0, &W->g, nf == 0);
        memcpy(W->fs, s->fac, (size_t)nf * sizeof W->fs[0]);
        for (int i = 1; i < nf; i++) {
            ifac t = W->fs[i];
            int j = i;
            while (j > 0 && ss_before(&t, &W->fs[j - 1])) W->fs[j] = W->fs[j - 1], j--;
            W->fs[j] = t;
        }
        /* each factor divided out, to its multiplicity */
        W->cur = W->g;
        for (int i = 0; i < nf; i++) {
            const ifac *x = &W->fs[i];
            ipoly p;
            int rule = x->deg == 1 ? CASIM_RULE_LINEAR_FACTOR : CASIM_RULE_QUADRATIC_FACTOR;
            bool whole;
            ss_fac_poly(x, &p);
            whole = x->mult == 1 && W->cur.n == p.n && memcmp(W->cur.a, p.a, (size_t)(p.n + 1) * sizeof p.a[0]) == 0;
            W->before = W->cur;
            for (int m = 0; m < x->mult; m++) {
                if (!(x->deg == 1 ? div_lin(&W->cur, x->a, x->b, &W->q) : div_quad(&W->cur, x->a, x->b, x->c, &W->q))) {
                    c->st = CASIM_NO_ROOM;          /* not reached: solve divided each of them out */
                    return;
                }
                W->cur = W->q;
            }
            if (whole) continue;                    /* what was left is this factor: the line before shows it */
            if (ss_hit(S, w, 0, CASIM_STEP_TEMPLATE, rule)) {
                ss_ipoly(w, &W->before, var, true), puts_(w, DIVIDE), ss_ipoly(w, &p, var, true);
                if (x->mult > 1) puts_(w, "^"), put_int(w, x->mult);
                puts_(w, "=");
                if (i == nf - 1) ss_left(w, &W->cur, var, false);     /* the last: what is left as the next line has it */
                else ss_ipoly(w, &W->cur, var, false);
            }
            if (ss_hit(S, w, 0, CASIM_STEP_RESULT, rule)) ss_product(w, var, zero, W->fs, i + 1, &W->cur, i == nf - 1);
        }
        /* each factor = 0, in the same order */
        /* X^k = 0, k > 1 (X alone: the line above shows its root 0, and the answer has it) */
        if (zero > 1 && ss_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_LINEAR)) {
            puts_(w, name), puts_(w, "^"), put_int(w, zero), puts_(w, "=0: "), puts_(w, name);
            puts_(w, "=0 (MULT "), put_int(w, zero), puts_(w, ")");
        }
        for (int i = 0; i < nf; i++) {
            const ifac *x = &W->fs[i];
            int nr = 0;
            if (x->deg == 2) {
                bool solved = quad_roots(W->r, &nr, x->a, x->b, x->c, x->mult, (c->nm & NM_CX) != 0);
                ss_quadratic(S, w, W, x, var, solved, nr);
            } else if (ss_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_LINEAR)) {
                ipoly p;
                ss_fac_poly(x, &p);
                rational_root(W->r, &nr, x->b, x->a, x->mult);
                ss_ipoly(w, &p, var, false), puts_(w, "=0: "), puts_(w, name), puts_(w, "="), put_root(w, &W->r[0]);
            }
        }
        if (W->cur.n >= 3 && ss_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_LEFT))
            ss_left(w, &W->cur, var, false), puts_(w, "=0: DEGREE "), put_int(w, W->cur.n), puts_(w, " LEFT");
    }
    ss_bq(w, S, var, W);                                /* CAS 051's page, or */
    ss_answer(w, S, var, W);                            /* CAS 041: x^n = c's page, then ANSWER */
}

static casim_status ls_steps(const casim_req *rq, walk_t *P, out_t *o, const char *ans, void *arena, size_t room);


/* casim_step for solve, page P->k with P->flags into o: do_solve itself, its answer in a slot at the arena's top
   (plain solve's out and bound), then the walk over what it left in the arena: its coefficients and its factors, at
   the places it grabbed them */
/* do_ssteps keeps its five arguments in registers (the S3 passes six): GCC's IPA-SRA split them into more, two on the
   stack, and casim_step's frame grew 16 bytes; noipa stops it. clang has neither. */
#if defined(__clang__)
#define SS_KEEP_ARGS __attribute__((noinline))
#else
#define SS_KEEP_ARGS __attribute__((noipa))
#endif
/* CAS 043 (abacus #17279): an x^n = c answer of every root (SOLVED: with no count, which only the complex bit gives,
   x^n = c having at most two real roots for n ≥ 3) gives the PURE POWER page its roots: the page's x^n = c and then
   the answer's, so the page reaches the answer; any other answer leaves CAS 041's page as it is */
static __attribute__((noinline)) void ss_cxpage(out_t *w, const char *ans)
{
    char *col;
    if (strncmp(ans, "SOLVED: ", 8) != 0 || !(col = strstr(w->o, ": "))) return;
    w->n = (size_t)(col - w->o) + 2, w->o[w->n] = '\0', w->full = false;
    puts_(w, ans + 8);
}

static SS_KEEP_ARGS casim_status do_ssteps(const casim_req *rq, walk_t *P, out_t *o, void *arena,
                                                         size_t arena_cap)
{
    int k = P->k, flags = P->flags;
    casim_step_info *info = P->info;
    char *out = o->o;
    size_t cap = o->cap;
    ctx c;
    size_t room = arena_cap > SLOT ? arena_cap - SLOT : 0;
    char *ans = (char *)arena + room;
    casim_status st;
    ref cr, ws;
    ipoly f0;
    sstep_t S;
    if (!rq->eqn || !model_ok(rq->model) || rq->var < 0 || rq->var > 25 || rq->angle < CASIM_DEG ||
        (rq->angle & ~ANGLE_BITS) > CASIM_GRAD)
        return CASIM_BAD_ARG;
    if (cap == 0 && k >= 0) return CASIM_TOO_LONG;
    st = arena_cap < SLOT ? CASIM_NO_ROOM
                          : do_solve(rq->eqn, rq->var, rq->angle, ans, SLOT, arena, room, solve_flags(rq->model, rq->angle) | SF_REL | SF_STEP);
    if (st == CASIM_NO_ROOM) {
        /* the slot took the room solve needed: plain solve's own run says whether it refuses (its status and out),
           or answers, and then only the steps don't fit */
        st = do_solve(rq->eqn, rq->var, rq->angle, out, cap, arena, arena_cap, solve_flags(rq->model, rq->angle) | SF_REL | SF_STEP);
        if (cap) out[0] = st == CASIM_OK ? '\0' : out[0];
        if (st != CASIM_OK) return st;
        st = CASIM_NO_ROOM;                     /* a letter solve's mark below gives it back (CAS 039) */
    } else if (st != CASIM_OK) {
        if (cap > strlen(ans)) memcpy(out, ans, strlen(ans) + 1);      /* what plain solve's out holds */
        return st;
    }
    start(&c, rq->eqn, rq->angle, arena, room);
    if (solve_flags(rq->model, rq->angle) & SF_CX) c.nm |= NM_CX;     /* the walk's quadratics as solve's */
    cr = held(&c, 2 * (SOLVE_DEG + 1) * sizeof(rat));
    if (c.st == CASIM_OK && ((rat *)(void *)nd(&c, cr))->q == -1) return CASIM_BAD_ARG;   /* CAS 057: no page this unit */
    if (c.st == CASIM_OK && ((rat *)(void *)nd(&c, cr))->q == 0)        /* CAS 038's letters: their own page */
        return st == CASIM_NO_ROOM ? st : ls_steps(rq, P, o, ans, arena, room);
    if (st != CASIM_OK) return st;
    ws = held(&c, sizeof(solve_ws));
    held(&c, SOLVE_DIVS * sizeof(int32_t));
    if (c.st != CASIM_OK || !clear(&c, (rat *)(void *)nd(&c, cr), &f0)) return CASIM_NO_ROOM;   /* not reached */
    S.k = k, S.at = 0, S.one = (flags & CASIM_STEPS_ONE_LINE) != 0, S.cap = cap, S.info = info;
    {
        out_t w = {out, cap, 0, false};
        /* an equation: its = (do_solve parsed it, so it is the one at the top) */
        ss_walk(&c, &w, &S, rq->var, strchr(rq->eqn, '=') != NULL, rq->eqn, (rat *)(void *)nd(&c, cr), &f0,
                (solve_ws *)(void *)nd(&c, ws));
        info->count = S.at;
        if (c.st != CASIM_OK) return c.st;
        if (k < 0) return CASIM_OK;
        if (k >= S.at) return CASIM_BAD_ARG;
        if (info->rule == CASIM_RULE_ANSWER) {
            w.n = 0, w.full = false;
            puts_(&w, ans);
        } else if (info->rule == CASIM_RULE_PURE_POWER)
            ss_cxpage(&w, ans);
        if (w.full) return out[0] = '\0', CASIM_TOO_LONG;
    }
    return CASIM_OK;
}

/* ---- integrate (unit CAS 006) ----
   The table's forms, recognised on the typed tree (rule 6: as typed, as CAS 005's rule 2): a sum term by term; in
   a product, the factors free of var are one constant, and what holds var must be one form of the table, or
   polynomials multiplied out. A linear argument's a and b come from CAS 005's walk (pw): rational numbers.
   Every answer is differentiated back (deriv, in the angle mode) and F' - f, with two check-only rewrites
   (abacus #5124), must expand to exactly 0 before it prints; otherwise NOT_INTEGRABLE. */

static ref integ_term(ctx *c, ref r, int var, const rat **poly);

static ref canon_const(ctx *c, ref r, int var);

static void not_integrable(ctx *c)
{
    if (c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
}

/* r's polynomial in var (pw), into a fresh arena list; false (and no status) when r is not one. */
static bool poly_of(ctx *c, ref r, int var, rat **out)
{
    ref pr = grab(c, (SOLVE_DEG + 1) * sizeof(rat));
    if (!pr) return false;
    *out = (rat *)(void *)nd(c, pr);
    pw(c, r, var, *out);
    if (c->st == CASIM_NO_ROOM && c->starved) return false;        /* the arena: stays NO_ROOM */
    if (c->st == CASIM_NOT_POLYNOMIAL || c->st == CASIM_NOT_NUMERIC || c->st == CASIM_NO_ROOM) {
        c->st = CASIM_OK;
        return false;
    }
    return c->st == CASIM_OK;
}

/* The canonical sum of p's terms, c_k X^k: what a polynomial term is checked against (flat, so F' - p cancels
   without expanding a typed product). */
static ref poly_tree(ctx *c, const rat *p, int var)
{
    ref acc = small(c, C_0), x = leaf(c, K_VAR, var);
    for (int k = SOLVE_DEG; k >= 0; k--)
        if (p[k].p != 0) {
            rat e;
            rat_int(&e, k);
            acc = add2(c, acc, mul2(c, pnum(c, &p[k]), power(c, x, num(c, &e))));
        }
    return acc;
}

/* ∫ of a polynomial, term by term: c_k X^(k+1) / (k+1). */
static ref integ_poly(ctx *c, const rat *p, int var)
{
    ref acc = small(c, C_0), x = leaf(c, K_VAR, var);
    if (pdeg(p) >= SOLVE_DEG) return not_integrable(c), SPARE;
    for (int k = 0; k <= SOLVE_DEG; k++)
        if (p[k].p != 0) {
            rat e, ck;
            rat_int(&e, k + 1);
            if (!rat_make(&ck, 1, k + 1) || !rat_mul(&ck, &ck, &p[k])) return not_integrable(c), SPARE;
            acc = add2(c, acc, mul2(c, pnum(c, &ck), power(c, x, num(c, &e))));
        }
    return acc;
}

static bool linear(ctx *c, ref u, int var, rat **lin);

/* Whether f, as typed, is a power of X alone, X^e with e rational, into *e (rule 6a, bd37a0b): X; X^n; SQRT(X);
   SQ(u), INV(u) and u^n (n whole) of such a u; products and quotients of them. *neg_seen is set when any
   factor's own exponent is negative (an X in a denominator, or X^-k): combining may then hide X = 0. A
   fractional power of anything but X itself is not one ((X^2)^(1/2) is ABS(X)). */
static bool mono_pow(ctx *c, ref f, int var, rat *e, bool *neg_seen)
{
    const node *x = nd(c, f);
    bool ok = false;
    rat *ex;
    long w;
    if (!enter(c)) return false;
    while (x->kind == K_GROUP) f = x->a, x = nd(c, f);
    if (x->kind == K_VAR && x->id == var) rat_int(e, 1), ok = true;
    else if (x->kind == K_RFN && x->id == F_SQRT) {
        const node *u = nd(c, x->a);
        while (u->kind == K_GROUP) u = nd(c, u->a);
        if (u->kind == K_VAR && u->id == var) rat_make(e, 1, 2), ok = true;
    } else if (x->kind == K_RFN && (x->id == F_SQ || x->id == F_INV)) {
        if ((ok = mono_pow(c, x->a, var, e, neg_seen))) {
            rat k;
            rat_int(&k, x->id == F_SQ ? 2 : -1);
            ok = rat_mul(e, e, &k);
            if (x->id == F_INV) *neg_seen = true;
        }
    } else if (x->kind == K_BPOW && !raw_has_var(c, x->b, var) && poly_of(c, x->b, var, &ex) && pdeg(ex) == 0) {
        const node *b = nd(c, x->a);
        rat n = ex[0];
        while (b->kind == K_GROUP) b = nd(c, b->a);
        if (b->kind == K_VAR && b->id == var) *e = n, ok = true;
        else if (rat_whole(&n, &w) && (ok = mono_pow(c, x->a, var, e, neg_seen))) ok = rat_mul(e, e, &n);
        if (ok && n.p < 0) *neg_seen = true;
    } else if (x->kind == K_BMUL || x->kind == K_BDIV) {
        rat l, r;
        if ((ok = mono_pow(c, x->a, var, &l, neg_seen) && mono_pow(c, x->b, var, &r, neg_seen))) {
            if (x->kind == K_BDIV) r.p = -r.p, *neg_seen = true;
            ok = rat_add(e, &l, &r);
        }
    }
    c->depth--;
    return ok && c->st == CASIM_OK;
}

/* ∫ of X^R times a polynomial: c_k X^(k+R+1) / (k+R+1), and c_k LN(ABS(X)) where k + R is -1. */
static ref integ_poly_r(ctx *c, const rat *p, const rat *r, int var)
{
    ref acc = small(c, C_0), x = leaf(c, K_VAR, var);
    for (int k = 0; k <= SOLVE_DEG; k++)
        if (p[k].p != 0) {
            rat e, ck, one = {1, 1};
            rat_int(&e, k);
            if (!rat_add(&e, &e, r)) return not_integrable(c), SPARE;
            if (rat_is(&e, -1, 1)) {
                acc = add2(c, acc, mul2(c, pnum(c, &p[k]), fn(c, F_LN, fn(c, F_ABS, x))));
                continue;
            }
            if (!rat_add(&e, &e, &one) || !rat_make(&ck, e.q, e.p) || !rat_mul(&ck, &ck, &p[k]))
                return not_integrable(c), SPARE;
            acc = add2(c, acc, mul2(c, pnum(c, &ck), power(c, x, pnum(c, &e))));
        }
    return acc;
}

/* Integrate's steps (work/steps-integrate.md): after integrate has answered, a walk of the typed text that takes the
   same decisions (irec_sum, irec_term, irec_factor below) records each step in order: the typed subtree it applies
   to, its rule, its line, the sign of a divisor and the call that gives its result. That call runs again when the
   step is printed, so no step keeps an answer, and integrate itself is unchanged with steps off. The records sit at
   the arena's top, which is free once the text is parsed. */
enum { VIA_TERM, VIA_FACTOR, VIA_SUM, VIA_MONO };    /* VIA_MONO: a monomial as integ_term's powers of X take it */

typedef struct {
    ref prev, before;
    uint8_t rule, depth, flags, pad;    /* flags: 1 a result line, 2 a divisor, the call in 4 and 8 */
} istep_t;

static istep_t *istep_at(const ctx *c, ref s)
{
    return (istep_t *)(void *)(c->mem + (size_t)s * 8u);
}

static __attribute__((noinline)) void irecord(ctx *c, int depth, int rule, int line, ref before, int s, int via)
{
    ref at;
    if (c->st != CASIM_OK) return;
    if (c->used + 8 > c->top) {
        c->st = CASIM_NO_ROOM;
        return;
    }
    c->top -= 8;
    at = (ref)(c->top / 8u);
    istep_at(c, at)->prev = c->step_last;
    istep_at(c, at)->before = before;
    istep_at(c, at)->rule = (uint8_t)rule;
    istep_at(c, at)->depth = (uint8_t)depth;
    istep_at(c, at)->flags = (uint8_t)((line == CASIM_STEP_RESULT) | (s < 0) << 1 | via << 2);
    istep_at(c, at)->pad = 0;
    c->step_last = at;
}

/* ∫ (u)^n, u = aX + b linear (a, b rational, a != 0): (u)^(n+1)/((n+1) a), or LN(ABS(u))/a for n = -1. */
static ref integ_linpow(ctx *c, ref u, const rat *lin, const rat *n)
{
    rat np1, k;
    ref uc = canon(c, u);
    if (rat_is(n, -1, 1)) return mul2(c, fn(c, F_LN, fn(c, F_ABS, uc)), power(c, pnum(c, &lin[1]), small(c, C_M1)));
    if (!rat_add(&np1, n, &(rat){1, 1}) || !rat_mul(&k, &np1, &lin[1])) return not_integrable(c), SPARE;
    return mul2(c, power(c, uc, pnum(c, &np1)), power(c, pnum(c, &k), small(c, C_M1)));
}

/* u's linear coefficients (a in lin[1], b in lin[0]); false unless u is aX + b with a != 0, as typed. */
static bool linear(ctx *c, ref u, int var, rat **lin)
{
    return poly_of(c, u, var, lin) && pdeg(*lin) == 1 && (*lin)[1].p != 0;
}

/* ∫ of one factor holding var, to the power s (+1, or -1 for a divisor): the table's forms. */
static ref integ(ctx *c, ref r, int var);

static __attribute__((cold)) ref integ_factor(ctx *c, ref f, int s, int var)
{
    const node *x = nd(c, f);
    rat *lin, *p, n;
    int negs = 0;
    /* a minus through, and parentheses (the review: -COS(2×X)÷2 was refused) */
    while (x->kind == K_GROUP || x->kind == K_NEG) {
        if (x->kind == K_NEG) negs++;
        f = x->a, x = nd(c, f);
    }
    if (negs % 2) {
        ref r = integ_factor(c, f, s, var);
        return c->st == CASIM_OK ? neg(c, r) : SPARE;
    }
    /* a constant times a sum (linearity): the sum term by term, each checked (the review) */
    if (s > 0 && (x->kind == K_BADD || x->kind == K_BSUB)) return integ(c, f, var);
    /* a product inside a minus or parentheses: a term of its own (the review's fuzz: -(1÷(2X+1)^2)÷A) */
    if (s > 0 && (x->kind == K_BMUL || x->kind == K_BDIV)) {
        const rat *inner = NULL;
        return integ_term(c, f, var, &inner);
    }
    if (x->kind == K_RFN) {
        int id = x->id;
        ref u = x->a, uc, a_inv, r;
        if (id == F_SQRT || id == F_SQ || id == F_INV) {
            rat_int(&n, id == F_SQ ? 2 : -1);
            if (id == F_SQRT) rat_make(&n, 1, 2);
            if (s < 0) n.p = -n.p;
            if (linear(c, u, var, &lin)) return integ_linpow(c, u, lin, &n);
            if (id == F_SQ && s > 0 && poly_of(c, u, var, &p)) {
                /* SQ of a polynomial: squared out */
                ref tr = grab(c, 2 * (SOLVE_DEG + 1) * sizeof(rat));
                rat *q;
                if (!tr) return SPARE;
                q = (rat *)(void *)nd(c, tr);
                memcpy(q, p, (SOLVE_DEG + 1) * sizeof(rat));
                pmul(c, q, p, q + SOLVE_DEG + 1);
                if (c->st != CASIM_OK) return c->st = CASIM_NOT_INTEGRABLE, SPARE;
                return integ_poly(c, q, var);
            }
            return not_integrable(c), SPARE;
        }
        if (s < 0 || !linear(c, u, var, &lin)) return not_integrable(c), SPARE;
        uc = canon(c, u);
        a_inv = power(c, pnum(c, &lin[1]), small(c, C_M1));
        switch (id) {
        case F_EXP: r = fn(c, F_EXP, uc); break;
        case F_SINH: r = fn(c, F_COSH, uc); break;
        case F_COSH: r = fn(c, F_SINH, uc); break;
        case F_ALOG: r = mul2(c, fn(c, F_ALOG, uc), power(c, fn(c, F_LN, small(c, C_10)), small(c, C_M1))); break;
        case F_SIN: r = neg(c, mul2(c, fn(c, F_COS, uc), angle_factor(c, true))); break;
        case F_COS: r = mul2(c, fn(c, F_SIN, uc), angle_factor(c, true)); break;
        case F_TAN: r = neg(c, mul2(c, fn(c, F_LN, fn(c, F_ABS, fn(c, F_COS, uc))), angle_factor(c, true))); break;
        default: return not_integrable(c), SPARE;
        }
        return mul2(c, r, a_inv);
    }
    if (x->kind == K_BPOW && nd(c, x->a)->kind != K_BPOW) {
        /* base^e, e a constant: (aX+b)^n, or a polynomial to a whole power */
        rat *e;
        if (raw_has_var(c, x->b, var) || !poly_of(c, x->b, var, &e) || pdeg(e) != 0) return not_integrable(c), SPARE;
        n = e[0];
        if (s < 0) n.p = -n.p;
        if (linear(c, x->a, var, &lin)) return integ_linpow(c, x->a, lin, &n);
    }
    /* a polynomial factor (×), or 1/(aX+b) (÷) */
    if (s < 0) {
        rat m1 = {-1, 1};
        if (linear(c, f, var, &lin)) return integ_linpow(c, f, lin, &m1);
        return not_integrable(c), SPARE;
    }
    if (poly_of(c, f, var, &p)) {
        if (pdeg(p) == 1) {
            rat one = {1, 1};
            return integ_linpow(c, f, p, &one);
        }
        return integ_poly(c, p, var);
    }
    return not_integrable(c), SPARE;
}

/* A product term's factors free of var, as one canonical constant (1 when there are none). */
static ref canon_const(ctx *c, ref r, int var)
{
    ref k = small(c, C_1), z = r;
    while (nd(c, z)->kind == K_BMUL || nd(c, z)->kind == K_BDIV) {
        ref o = nd(c, z)->b;
        if (!raw_has_var(c, o, var)) {
            ref oc = canon(c, o);
            k = mul2(c, k, nd(c, z)->kind == K_BMUL ? oc : power(c, oc, small(c, C_M1)));
        }
        z = nd(c, z)->a;
    }
    if (!raw_has_var(c, z, var)) k = mul2(c, k, canon(c, z));
    return k;
}

/* ∫ of one term (no + or - at its top): its constant factors times the ∫ of the rest. *poly is set to the
   exact polynomial (as typed, without the constant) when the term was integrated through one. */
static __attribute__((cold)) ref integ_term(ctx *c, ref r, int var, const rat **poly)
{
    int m = 0, nv = 0, last = -1, sl_s = 0;
    ref y = r, sl, k = small(c, C_1);
    if (c->st != CASIM_OK) return SPARE;
    if (!raw_has_var(c, r, var)) return mul2(c, canon(c, r), leaf(c, K_VAR, var));      /* ∫ k = k X */
    while (nd(c, y)->kind == K_BMUL || nd(c, y)->kind == K_BDIV) m++, y = nd(c, y)->a;
    if (!(sl = grab(c, (size_t)(2 * m + 2) * sizeof(ref)))) return SPARE;
    /* the operands, each with its sign of exponent: the leftmost, then each right side */
    list(c, sl)[0] = y, list(c, sl)[1] = 1;
    {
        ref z = r;
        for (int i = m; i >= 1; i--) {
            list(c, sl)[2 * i] = nd(c, z)->b, list(c, sl)[2 * i + 1] = nd(c, z)->kind == K_BDIV ? (ref)-1 : 1;
            z = nd(c, z)->a;
        }
    }
    for (int i = 0; i <= m; i++) {
        ref o = list(c, sl)[2 * i];
        int sgn = list(c, sl)[2 * i + 1] == 1 ? 1 : -1;
        if (raw_has_var(c, o, var)) {
            nv++, last = i, sl_s = sgn;
        } else {
            ref oc = canon(c, o);
            k = mul2(c, k, sgn > 0 ? oc : power(c, oc, small(c, C_M1)));
        }
    }
    {
        /* powers of X and polynomials multiplied out: P(X) X^R (rule 2's polynomial times a form; rule 6a's
           powers combining). A single factor that is neither goes to the table's forms. */
        rat *acc = NULL, *f, *tmp, R;
        bool neg_seen = false;
        ref tr = grab(c, (SOLVE_DEG + 1) * sizeof(rat));
        if (!tr) return SPARE;
        tmp = (rat *)(void *)nd(c, tr);
        rat_int(&R, 0);
        if (nv == 1) {
            rat e;
            bool ns = false;
            if (!mono_pow(c, list(c, sl)[2 * last], var, &e, &ns)) {
                if (c->st != CASIM_OK) return SPARE;
                return mul2(c, k, integ_factor(c, list(c, sl)[2 * last], sl_s, var));
            }
        }
        for (int i = 0; i <= m; i++) {
            ref o = list(c, sl)[2 * i];
            bool den = list(c, sl)[2 * i + 1] != 1;
            rat e;
            if (!raw_has_var(c, o, var)) continue;
            if (mono_pow(c, o, var, &e, &neg_seen)) {
                if (den) e.p = -e.p, neg_seen = true;
                if (!rat_add(&R, &R, &e)) return not_integrable(c), SPARE;
                continue;
            }
            if (c->st != CASIM_OK) return SPARE;
            if (den || !poly_of(c, o, var, &f)) return not_integrable(c), SPARE;
            if (!acc) acc = f;
            else {
                pmul(c, acc, f, tmp);
                if (c->st != CASIM_OK) return c->st = CASIM_NOT_INTEGRABLE, SPARE;
            }
        }
        if (!acc) {
            ref ar = grab(c, (SOLVE_DEG + 1) * sizeof(rat));
            if (!ar) return SPARE;
            acc = (rat *)(void *)nd(c, ar);
            pzero(acc), rat_int(&acc[0], 1);
        }
        if (neg_seen) {
            /* as typed: refused when combining would hide X = 0 (every term's exponent >= 0: X^2÷X) */
            bool hides = true;
            for (int i = 0; i <= SOLVE_DEG; i++) {
                rat ei;
                rat_int(&ei, i);
                if (acc[i].p != 0 && rat_add(&ei, &ei, &R) && ei.p < 0) hides = false;
            }
            if (hides) return not_integrable(c), SPARE;
        }
        if (R.p != 0) return mul2(c, k, integ_poly_r(c, acc, &R, var));
        *poly = acc;
        return mul2(c, k, integ_poly(c, acc, var));
    }
}

static bool closes(ctx *c, ref F, ref f);

/* ∫ of one term, checked: F' must be the term exactly (a polynomial term against its flat form). The term's
   garbage (its walks, its check) is given back: what is kept is compacted down to where the term began. */
static ref integ_checked(ctx *c, ref t, int var, int sign)
{
    size_t mark = c->used;
    const rat *poly = NULL;
    ref F, f;
    c->nm &= (uint8_t)~NM_PW;           /* CAS 019 rule 3: the table's numbers, one mark a typed term */
    F = integ_term(c, t, var, &poly);
    if (c->st != CASIM_OK) return SPARE;
    f = poly ? mul2(c, canon_const(c, t, var), poly_tree(c, poly, var)) : canon(c, t);
    if (sign < 0) F = neg(c, F), f = neg(c, f);                 /* the sign checked too (the review) */
    if (!closes(c, F, f)) {
        if (c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;   /* never an unchecked answer */
        return SPARE;
    }
    return compact(c, mark, F);
}

/* ∫ of r: a chain of + and - term by term, a minus through. */
static ref integ(ctx *c, ref r, int var)
{
    int m = 0, sign = 1;
    ref y = r, acc;
    while (nd(c, y)->kind == K_GROUP || nd(c, y)->kind == K_NEG) {
        if (nd(c, y)->kind == K_NEG) sign = -sign;
        y = nd(c, y)->a;
    }
    r = y;
    if (nd(c, r)->kind != K_BADD && nd(c, r)->kind != K_BSUB) return integ_checked(c, r, var, sign);
    while (nd(c, y)->kind == K_BADD || nd(c, y)->kind == K_BSUB) m++, y = nd(c, y)->a;
    acc = integ_checked(c, y, var, sign);
    for (int i = m - 1; i >= 0 && c->st == CASIM_OK; i--) {
        ref z = r, t;
        for (int j = 0; j < i; j++) z = nd(c, z)->a;
        t = integ_checked(c, nd(c, z)->b, var, nd(c, z)->kind == K_BSUB ? -sign : sign);
        acc = add2(c, acc, t);
    }
    return acc;
}

/* The check's two rewrites (abacus #5124), never in an answer: SGN(u)×ABS(u)^-1 is u^-1 (both undefined at
   u = 0), and TAN(u) is SIN(u)×COS(u)^-1 (undefined exactly where COS is 0). */
static ref check_rewrite(ctx *c, ref r)
{
    const node *x;
    ref v = r;
    if (c->st != CASIM_OK || !enter(c)) return SPARE;
    x = nd(c, r);
    switch (x->kind) {
    case K_VAR:                         /* CAS 009: with sub_val set, the walk substitutes (F at a bound) and rewrites nothing */
        if (c->sub_val && x->id == c->sub_var) v = c->sub_val;
        break;
    case K_FN: {
        ref a = check_rewrite(c, x->a);
        x = nd(c, r);
        if (x->id == F_TAN && !c->sub_val) v = mul2(c, fn(c, F_SIN, a), power(c, fn(c, F_COS, a), small(c, C_M1)));
        else v = fn(c, x->id, a);
        break;
    }
    case K_POW: {
        ref b = check_rewrite(c, x->a), e = check_rewrite(c, nd(c, r)->b);
        v = power(c, b, e);
        break;
    }
    case K_ADD:
    case K_MUL: {
        int n = x->n, kind = x->kind;
        ref l = grab(c, (size_t)n * sizeof(ref));
        if (!l) break;
        for (int i = 0; i < n; i++) {
            ref t = check_rewrite(c, list(c, nd(c, r)->a)[i]);
            list(c, l)[i] = t;
        }
        if (kind == K_MUL && !c->sub_val)
            for (int i = 0; i < n; i++) {
                const node *g = nd(c, list(c, l)[i]);
                if (g->kind != K_FN || g->id != F_SGN) continue;
                for (int j = 0; j < n; j++) {
                    const node *h = nd(c, list(c, l)[j]);
                    if (j == i || h->kind != K_POW || !is_k(c, h->b, -1, 1)) continue;
                    if (nd(c, h->a)->kind != K_FN || nd(c, h->a)->id != F_ABS || cmp(c, nd(c, h->a)->a, g->a) != 0) continue;
                    list(c, l)[i] = power(c, g->a, small(c, C_M1));
                    list(c, l)[j] = small(c, C_1);
                    break;
                }
            }
        v = kind == K_ADD ? add(c, list(c, l), n) : mul(c, list(c, l), n);
        break;
    }
    default: break;
    }
    c->depth--;
    return v;
}

/* Whether F differentiates back to f exactly: F' - f, rewritten, expanded, is 0. */
static __attribute__((noinline)) bool closes(ctx *c, ref F, ref f)
{
    ref d = deriv(c, F), t;
    if (c->st != CASIM_OK) return false;
    t = add2(c, d, neg(c, f));
    t = check_rewrite(c, t);
    c->sub_var = -1;
    t = expand_fully(c, t);
    return c->st == CASIM_OK && is_k(c, t, 0, 1);
}

static casim_status do_irational(const char *eqn, int var, int angle, char *out, size_t cap, void *arena, size_t arena_cap,
                                 bool rtl);
static casim_status do_iparts(const char *eqn, int var, int angle, char *out, size_t cap, void *arena, size_t arena_cap,
                              bool rtl);
static casim_status do_poly(int op, const char *eqn, int var, const char *repl, int angle, char *out, size_t cap,
                            void *arena, size_t arena_cap, bool rtl, bool repl_rtl);

static __attribute__((noinline)) casim_status do_integrate(const char *eqn, int var, int angle, char *out, size_t cap,
                                                            void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE, F = SPARE;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    c.var = var;                        /* the check's deriv differentiates in it */
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;         /* an equation */
    if (c.st == CASIM_OK) F = integ(&c, n, var);         /* each term checked as it goes (integ_checked) */
    return finish(&c, F, out, cap < SLOT ? cap : SLOT);
}

/* ---- the API: CAS 006 ---- */

/* CAS 013: when the table refuses, the integrand as a rational function (the hook here, not in do_integrate, keeps its
   frame where it was) */
static casim_status do_partfrac(const char *eqn, int var, int angle, char *out, size_t cap, void *arena, size_t arena_cap,
                                bool rtl);

/* One row of ir_cancels, whether its removed value is a hole: what is left (partfrac's answer, in ir_cancels' first
   slot) has a value there. "X=a" is tried as it is. A "p=0" row (a removed factor with no rational root) is no hole
   where it has no real root (abacus #8423: solve's NO REAL ROOTS, as X^2+6), and counts otherwise, as rule 8 did (its
   real roots are irrational, and the search answered none of the shapes tried there). solve's line goes in a third
   slot, below ir_cancels' two */
static __attribute__((noinline)) bool ir_hole(const char *row, int var, int angle, void *arena, size_t arena_cap,
                                              bool rtl)
{
    char *slot = (char *)arena + arena_cap - 2 * SLOT, *val = slot + SLOT;
    if (row[0] == 'A' + var && row[1] == '=')
        return do_subst(slot, var, row + 2, angle, val, SLOT, arena, arena_cap - 2 * SLOT, false, false) != CASIM_UNDEFINED;
    return arena_cap <= 5 * SLOT ||
           do_solve(row, var, angle, slot - SLOT, SLOT, arena, arena_cap - 3 * SLOT, rtl ? SF_RTL : 0) != CASIM_OK ||
           strncmp(slot - SLOT, "NO REAL ROOTS", 13) != 0;
}

/* CAS 013's rule 8, where it is a reason that holds for every method (abacus #8386): partfrac cancelled a common factor
   and a removed value is a hole, where what is left has a value (X^2-1 over (X-1)(X+2) at 1). A removed value that is
   still a pole ((7X-7) over (X-1)^2 at 1) is no hole, and substitution answers it (3.5×LN(ABS(X^2-2×X+1))). A row
   with no rational root (p=0) is a hole at a real root where what is left has a value (ir_hole). Asked in slots at
   the arena's top, whatever out's cap */
static __attribute__((noinline)) bool ir_cancels(const char *eqn, int var, int angle, void *arena, size_t arena_cap,
                                                  bool rtl)
{
    char *slot = (char *)arena + arena_cap - 2 * SLOT, *rows;
    if (arena_cap <= 4 * SLOT || do_partfrac(eqn, var, angle, slot, SLOT, arena, arena_cap - 2 * SLOT, rtl) != CASIM_OK ||
        !(rows = strchr(slot, ';')))
        return false;
    *rows = '\0';
    for (char *p = rows + 1; p; p = strchr(p + 1, ';')) {
        char *q = p + 1, *e;
        while (*q == ' ') q++;
        if ((e = strchr(q, ';'))) *e = '\0';
        if (ir_hole(q, var, angle, arena, arena_cap, rtl)) return true;
        if (e) *e = ';';
    }
    return false;
}

/* CAS 013 rule 8 amended (abacus #8494, #8510): a factor cancelled and no removed value is a hole (the caller asked
   ir_cancels), so the reduced function is defined exactly where the integrand is, and the rational path answers for
   it: (24X^3+43X^2+61X+7) over (3X^2+5X+7)(X+1) is cancel's 8×(X+0.125)÷(X+1). NOT_INTEGRABLE when nothing cancelled.
   The rational path only, as the steps walk it (irs_refused). cancel's answer at the arena's top, the path below it */
static __attribute__((noinline)) casim_status ir_reduced(const char *eqn, int var, int angle, char *out, size_t cap,
                                                         void *arena, size_t arena_cap, bool rtl)
{
    char *txt = (char *)arena + arena_cap - SLOT, *rows;
    casim_status st;
    if (arena_cap <= 4 * SLOT ||
        do_poly(CASIM_CANCEL, eqn, var, NULL, angle, txt, SLOT, arena, arena_cap - SLOT, rtl, false) != CASIM_OK ||
        !(rows = strchr(txt, ';')))
        return CASIM_NOT_INTEGRABLE;
    *rows = '\0';
    st = do_irational(txt, var, angle, out, cap, arena, arena_cap - SLOT, rtl);
    if (st != CASIM_OK && cap) out[0] = '\0';
    return st == CASIM_OK || st == CASIM_NO_ROOM ? st : CASIM_NOT_INTEGRABLE;
}

/* CAS 017 after the rational path refused, unless its rule 8 did (ir_cancels); first the reduced function where a
   factor cancelled without a hole (rule 8 amended: one answer at every arena, abacus #8510), then the search. Out of
   line, so casim_integrate keeps its one call there (its frame moved 96 -> 112 with the test inline) */
static __attribute__((noinline)) casim_status ir_parts(const char *eqn, int var, int angle, char *out, size_t cap,
                                                       void *arena, size_t arena_cap, bool rtl)
{
    casim_status st, r;
    if (ir_cancels(eqn, var, angle, arena, arena_cap, rtl)) return CASIM_NOT_INTEGRABLE;
    if ((r = ir_reduced(eqn, var, angle, out, cap, arena, arena_cap, rtl)) == CASIM_OK) return r;
    st = do_iparts(eqn, var, angle, out, cap, arena, arena_cap, rtl);
    return st == CASIM_NOT_INTEGRABLE && r == CASIM_NO_ROOM ? r : st;
}

/* ---- CAS 042: integrals of polynomials in SIN and COS of one angle ----
   Every SIN(m×θ) and COS(m×θ), θ = g×X + b0 (g the gcd of the arguments' X coefficients), is written by Chebyshev's
   polynomials in C = COS(θ) and S = SIN(θ), products multiplied out with S^2 = 1 - C^2: p(C) + S×q(C), one way. A
   coefficient is a number (the fast path, ruling 3) plus a tree for what isn't one (a letter, π), SPARE when there is
   none. The answer is checked in the same form: F' - f has every coefficient 0. */
#define TN_DEG 24
#define TN_ARGS 12
typedef struct { rat r; ref t; } tncoef;
typedef struct { int n; tncoef *p, *q; } tnpoly;    /* n coefficients each, in the arena after the header */
typedef struct { rat g, b0, k[TN_ARGS], b[TN_ARGS]; int var, n; unsigned trees; } tnbase;

static bool lin_term(ctx *c, ref t, int var, rat *l);
static bool ib_letters_kept(ctx *c, ref r, int var, ref t);
static bool ib_typed_ok(ctx *c, ref r, ref t, int var);

static __attribute__((noinline)) ref tn_int(ctx *c, int64_t k)
{
    rat v;
    rat_make(&v, k, 1);
    return num(c, &v);
}

static bool tn_lin(ctx *c, ref u, int var, rat *l)
{
    const node *x = nd(c, u);
    rat_int(&l[0], 0), rat_int(&l[1], 0);
    for (int v = 0; v < 27; v++)
        if (v != var && contains(c, u, v)) return false;
    if (x->kind == K_ADD) {
        for (int i = 0; i < x->n; i++)
            if (!lin_term(c, list(c, x->a)[i], var, l)) return false;
        return l[1].p != 0;
    }
    return lin_term(c, u, var, l) && l[1].p != 0;
}

/* ruling 2: every SIN and COS holding var has a numeric linear argument, and nothing else holds var but sums, products
   and whole powers up to TN_DEG */
static bool tn_collect(ctx *c, ref r, tnbase *B)
{
    const node *x = nd(c, r);
    bool ok = false;
    if (!contains(c, r, B->var)) return true;
    if (!enter(c)) return false;
    if (x->kind == K_FN && (x->id == F_SIN || x->id == F_COS)) {
        rat l[2];
        int i = 0;
        if (tn_lin(c, x->a, B->var, l)) {
            while (i < B->n && !(rat_cmp(&B->k[i], &l[1]) == 0 && rat_cmp(&B->b[i], &l[0]) == 0)) i++;
            if (i < TN_ARGS) {
                if (i == B->n) B->k[i] = l[1], B->b[i] = l[0], B->n++;
                ok = true;
            }
        }
    } else if (x->kind == K_POW) {
        long e;
        ok = is_num(c, x->b) && rat_whole(val(c, x->b), &e) && e >= 0 && e <= TN_DEG && tn_collect(c, x->a, B);
    } else if (x->kind == K_ADD || x->kind == K_MUL) {
        ok = true;
        for (int i = 0; i < nd(c, r)->n && ok; i++) ok = tn_collect(c, list(c, nd(c, r)->a)[i], B);
    }
    c->depth--;
    return ok;
}

static __attribute__((noinline)) int64_t tn_gcd(int64_t a, int64_t b)
{
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) {
        int64_t t = a % b;
        a = b, b = t;
    }
    return a;
}

/* m = k÷g, whole and within TN_DEG, with b = m×b0 */
static bool tn_mult(const tnbase *B, const rat *k, const rat *b, long *m)
{
    rat inv, q, mb;
    if (!rat_make(&inv, B->g.q, B->g.p) || !rat_mul(&q, k, &inv) || q.q != 1 || q.p > TN_DEG || q.p < -TN_DEG) return false;
    *m = (long)q.p;
    return rat_mul(&mb, &q, &B->b0) && rat_cmp(&mb, b) == 0;
}

/* g: the gcd of the k (a positive rational); b0 with b = (k÷g)×b0 for every argument */
static bool tn_base(tnbase *B)
{
    int64_t p = 0, q = 1;
    if (B->n == 0) return false;
    for (int i = 0; i < B->n; i++) {
        int64_t d = tn_gcd(q, B->k[i].q);
        if (q / d > INT64_MAX / B->k[i].q) return false;
        p = tn_gcd(p, B->k[i].p), q = q / d * B->k[i].q;
    }
    if (!rat_make(&B->g, p, q)) return false;
    rat_int(&B->b0, 0);
    for (int i = 0; i < B->n; i++) {
        rat inv, kq;
        long m;
        if (!rat_make(&inv, B->g.q, B->g.p) || !rat_mul(&kq, &B->k[i], &inv) || kq.q != 1) return false;
        if (i == 0 && (!rat_make(&inv, 1, kq.p) || !rat_mul(&B->b0, &B->b[0], &inv))) return false;
        if (!tn_mult(B, &B->k[i], &B->b[i], &m)) return false;
    }
    return true;
}

/* coefficient arithmetic: x + y, and x × y; false when a number overflows */
static bool tn_add(ctx *c, tncoef *o, const tncoef *x, const tncoef *y)
{
    tncoef v;
    if (!rat_add(&v.r, &x->r, &y->r)) return false;
    v.t = x->t == SPARE ? y->t : y->t == SPARE ? x->t : add2(c, x->t, y->t);
    *o = v;
    return c->st == CASIM_OK;
}

static bool tn_mulc(ctx *c, tnbase *B, tncoef *o, const tncoef *x, const tncoef *y)
{
    tncoef v;
    if (!rat_mul(&v.r, &x->r, &y->r)) return false;
    v.t = SPARE;
    if (x->t != SPARE || y->t != SPARE) {
        ref a = x->t == SPARE ? small(c, C_0) : x->t, b = y->t == SPARE ? small(c, C_0) : y->t;
        v.t = add2(c, mul2(c, a, b), add2(c, mul2(c, num(c, &x->r), b), mul2(c, num(c, &y->r), a)));
        B->trees++;
    }
    *o = v;
    return c->st == CASIM_OK;
}

static bool tn_zc(const tncoef *x)
{
    return x->r.p == 0 && x->t == SPARE;
}

static void tn_clear(tnpoly *t)
{
    for (int i = 0; i < t->n; i++) {
        rat_int(&t->p[i].r, 0), rat_int(&t->q[i].r, 0);
        t->p[i].t = t->q[i].t = SPARE;
    }
}

static tnpoly *tn_new(ctx *c, int n)
{
    ref r = grab(c, sizeof(tnpoly) + 2 * (size_t)n * sizeof(tncoef));
    tnpoly *t;
    if (!r) return NULL;
    t = (tnpoly *)(void *)nd(c, r);
    t->n = n, t->p = (tncoef *)(void *)(t + 1), t->q = t->p + n;
    tn_clear(t);
    return t;
}

static void tn_copy(tnpoly *o, const tnpoly *x)
{
    for (int i = 0; i < o->n; i++) o->p[i] = x->p[i], o->q[i] = x->q[i];
}

/* a bound on r's degree in C (each SIN and COS of m×θ counts |m|), -1 past TN_DEG or where the form can't take r */
static int tn_deg(ctx *c, ref r, const tnbase *B)
{
    const node *x = nd(c, r);
    int d = -1;
    if (!contains(c, r, B->var)) return 0;
    if (!enter(c)) return -1;
    if (x->kind == K_FN) {
        rat l[2];
        long m;
        if ((x->id == F_SIN || x->id == F_COS) && tn_lin(c, x->a, B->var, l) && tn_mult(B, &l[1], &l[0], &m))
            d = (int)(m < 0 ? -m : m);
    } else if (x->kind == K_POW) {
        long e;
        int b;
        if (is_num(c, x->b) && rat_whole(val(c, x->b), &e) && e >= 0 && e <= TN_DEG && (b = tn_deg(c, nd(c, r)->a, B)) >= 0)
            d = (int)e * b;
    } else if (x->kind == K_ADD || x->kind == K_MUL) {
        d = 0;
        for (int i = 0; i < nd(c, r)->n && d >= 0; i++) {
            int e = tn_deg(c, list(c, nd(c, r)->a)[i], B);
            d = e < 0 ? -1 : nd(c, r)->kind == K_ADD ? (e > d ? e : d) : d + e;
        }
    }
    c->depth--;
    return d > TN_DEG ? -1 : d;
}

/* o = x × y, with S^2 = 1 - C^2 */
static __attribute__((noinline)) bool tn_mul(ctx *c, tnbase *B, tnpoly *o, const tnpoly *x, const tnpoly *y)
{
    tn_clear(o);
    for (int i = 0; i < x->n; i++)
        for (int j = 0; j < y->n; j++) {
            tncoef k;
            if (!tn_zc(&x->p[i]) && !tn_zc(&y->p[j])) {
                if (i + j >= o->n || !tn_mulc(c, B, &k, &x->p[i], &y->p[j]) || !tn_add(c, &o->p[i + j], &o->p[i + j], &k))
                    return false;
            }
            if (!tn_zc(&x->q[i]) && !tn_zc(&y->q[j])) {
                tncoef m;
                if (i + j + 2 >= o->n || !tn_mulc(c, B, &k, &x->q[i], &y->q[j]) ||
                    !tn_add(c, &o->p[i + j], &o->p[i + j], &k))
                    return false;
                m.r = k.r, m.r.p = -m.r.p, m.t = k.t == SPARE ? SPARE : neg(c, k.t);
                if (!tn_add(c, &o->p[i + j + 2], &o->p[i + j + 2], &m)) return false;
            }
            if (!tn_zc(&x->p[i]) && !tn_zc(&y->q[j])) {
                if (i + j >= o->n || !tn_mulc(c, B, &k, &x->p[i], &y->q[j]) || !tn_add(c, &o->q[i + j], &o->q[i + j], &k))
                    return false;
            }
            if (!tn_zc(&x->q[i]) && !tn_zc(&y->p[j])) {
                if (i + j >= o->n || !tn_mulc(c, B, &k, &x->q[i], &y->p[j]) || !tn_add(c, &o->q[i + j], &o->q[i + j], &k))
                    return false;
            }
        }
    return true;
}

/* T_m (COS) or U_(m-1) (SIN over S), m > 0, into o's p or q, sign s */
static __attribute__((noinline)) bool tn_cheb(ctx *c, tnpoly *o, int m, bool sin, int s)
{
    ref w = grab(c, 3 * (TN_DEG + 1) * sizeof(int64_t));
    int64_t *a, *b, *t;
    int n = sin ? m - 1 : m;
    if (!w) return false;
    a = (int64_t *)(void *)nd(c, w), b = a + TN_DEG + 1, t = b + TN_DEG + 1;
    memset(a, 0, 3 * (TN_DEG + 1) * sizeof(int64_t));
    a[0] = 1, b[1] = sin ? 2 : 1;                        /* T_0, T_1 or U_0, U_1 */
    for (int i = 1; i < n; i++) {
        for (int j = 0; j <= TN_DEG; j++) t[j] = (j ? 2 * b[j - 1] : 0) - a[j];
        memcpy(a, b, (TN_DEG + 1) * sizeof(int64_t)), memcpy(b, t, (TN_DEG + 1) * sizeof(int64_t));
    }
    if (n == 0) b = a;
    for (int j = 0; j <= TN_DEG; j++)
        if (b[j] && (j >= o->n || !rat_make(sin ? &o->q[j].r : &o->p[j].r, s * b[j], 1))) return false;
    return true;
}

/* r's form into o (o cleared by the caller); a number, or an expression free of var, is a coefficient of C^0 */
static bool tn_form(ctx *c, ref r, tnbase *B, tnpoly *o)
{
    const node *x = nd(c, r);
    size_t mark;
    unsigned trees;
    tnpoly *t, *u;
    bool ok = false;
    if (!contains(c, r, B->var)) {
        if (is_num(c, r)) o->p[0].r = *val(c, r);
        else o->p[0].t = r, B->trees++;
        return true;
    }
    if (!enter(c)) return false;
    mark = c->used, trees = B->trees;
    if (x->kind == K_FN) {
        rat l[2];
        long m;
        if ((x->id == F_SIN || x->id == F_COS) && tn_lin(c, x->a, B->var, l) && tn_mult(B, &l[1], &l[0], &m)) {
            bool s = nd(c, r)->id == F_SIN;
            ok = tn_cheb(c, o, (int)(m < 0 ? -m : m), s, s && m < 0 ? -1 : 1);
            c->used = mark;                              /* tn_cheb's work, numbers only */
        }
    } else if (x->kind == K_POW) {
        long e;
        int b;
        if (is_num(c, x->b) && rat_whole(val(c, x->b), &e) && e >= 0 && e <= TN_DEG &&
            (b = tn_deg(c, nd(c, r)->a, B)) >= 0 && (t = tn_new(c, b + 1)) && (u = tn_new(c, o->n)) &&
            tn_form(c, nd(c, r)->a, B, t)) {
            tn_clear(o);
            rat_int(&o->p[0].r, 1);
            ok = true;
            for (long i = 0; i < e && ok; i++) ok = tn_mul(c, B, u, o, t), tn_copy(o, u);
        }
    } else if (x->kind == K_ADD || x->kind == K_MUL) {
        bool add = x->kind == K_ADD;
        if ((t = tn_new(c, o->n)) && (u = tn_new(c, o->n))) {
            ok = true;
            if (!add) rat_int(&o->p[0].r, 1);
            for (int i = 0; i < nd(c, r)->n && ok; i++) {
                tn_clear(t);
                ok = tn_form(c, list(c, nd(c, r)->a)[i], B, t);
                if (ok && add)
                    for (int j = 0; j < o->n && ok; j++)
                        ok = tn_add(c, &o->p[j], &o->p[j], &t->p[j]) && tn_add(c, &o->q[j], &o->q[j], &t->q[j]);
                else if (ok) ok = tn_mul(c, B, u, o, t), tn_copy(o, u);
            }
        }
    }
    if (ok && B->trees == trees) c->used = mark;        /* the work arrays, where no tree points into them */
    c->depth--;
    return ok && c->st == CASIM_OK;
}

/* whether every coefficient of d's form is 0 */
static __attribute__((noinline)) bool tn_zero(ctx *c, ref d, tnbase *B)
{
    int n = tn_deg(c, d, B);
    tnpoly *o = n < 0 ? NULL : tn_new(c, n + 1);
    if (!o || !tn_form(c, d, B, o)) return false;
    for (int i = 0; i < o->n; i++)
        for (int s = 0; s < 2; s++) {
            const tncoef *k = s ? &o->q[i] : &o->p[i];
            if (k->t == SPARE ? k->r.p != 0 : !is_k(c, expand_fully(c, add2(c, num(c, &k->r), k->t)), 0, 1)) return false;
            if (c->st != CASIM_OK) return false;
        }
    return true;
}

static ref tn_coef(ctx *c, const tncoef *k)
{
    ref n = k->r.p ? num(c, &k->r) : SPARE;
    return k->t == SPARE ? n : n == SPARE ? k->t : add2(c, n, k->t);
}

/* k×θ */
static ref tn_angle(ctx *c, const tnbase *B, long k)
{
    rat kg, kb, kk;
    rat_int(&kk, (int)k);
    if (!rat_mul(&kg, &B->g, &kk) || !rat_mul(&kb, &B->b0, &kk)) return c->st = CASIM_NOT_INTEGRABLE, SPARE;
    return add2(c, mul2(c, num(c, &kg), leaf(c, K_VAR, B->var)), num(c, &kb));
}

/* angle_factor(inverse) ÷ (k×g) */
static ref tn_scale(ctx *c, const tnbase *B, long k)
{
    rat kg, kk;
    rat_int(&kk, (int)k);
    if (!rat_mul(&kg, &B->g, &kk)) return c->st = CASIM_NOT_INTEGRABLE, SPARE;
    return mul2(c, angle_factor(c, true), power(c, num(c, &kg), small(c, C_M1)));
}

/* ruling 1: one angle θ throughout and the form S×q(C) gives -Q(C) in COS(θ); q = 0 with p odd gives R(S) in SIN(θ).
   SPARE where neither holds */
static __attribute__((noinline, cold)) ref tn_parity(ctx *c, const tnpoly *o, const tnbase *B)
{
    bool pz = true, qz = true, podd = true;
    long m;
    ref F = small(c, C_0), w;
    if (B->n != 1 || !tn_mult(B, &B->k[0], &B->b[0], &m) || m != 1) return SPARE;
    for (int d = 0; d < o->n; d++) {
        if (!tn_zc(&o->p[d])) pz = false, podd = podd && (d & 1);
        if (!tn_zc(&o->q[d])) qz = false;
    }
    if (pz == qz || (!pz && !podd)) return SPARE;
    w = fn(c, qz ? F_SIN : F_COS, tn_angle(c, B, 1));
    for (int d = 0; d < o->n && c->st == CASIM_OK; d++) {
        if (!qz) {                                       /* ∫ S×C^d = -C^(d+1)÷(d+1) */
            rat r;
            if (tn_zc(&o->q[d])) continue;
            rat_make(&r, -1, d + 1);
            F = add2(c, F, mul3(c, tn_coef(c, &o->q[d]), power(c, w, tn_int(c, d + 1)), num(c, &r)));
        } else if (d & 1) {                              /* C^d = C×(1 - S^2)^h; ∫ C×S^2j = S^(2j+1)÷(2j+1) */
            int h = (d - 1) / 2;
            int64_t b = 1;
            if (tn_zc(&o->p[d])) continue;
            for (int j = 0; j <= h; j++) {
                rat r;
                rat_make(&r, (j & 1) ? -b : b, 2 * j + 1);
                F = add2(c, F, mul3(c, tn_coef(c, &o->p[d]), power(c, w, tn_int(c, 2 * j + 1)), num(c, &r)));
                b = b * (h - j) / (j + 1);
            }
        }
    }
    return c->st == CASIM_OK ? mul2(c, F, tn_scale(c, B, 1)) : SPARE;
}

/* the form as Σ A_k COS(kθ) + Σ B_k SIN(kθ) (C×COS(kθ) and S×COS(kθ) by product to sum), each by the table */
static __attribute__((noinline)) ref tn_multiple(ctx *c, const tnpoly *o, tnbase *B, int var)
{
    int n = o->n + 1;
    ref w = grab(c, 2 * (size_t)n * sizeof(rat));
    rat *cs, *nx, half;
    tnpoly *L = tn_new(c, n);                            /* L->p[k]: A_k; L->q[k]: B_k */
    ref F = small(c, C_0);
    if (!w || !L) return SPARE;
    cs = (rat *)(void *)nd(c, w), nx = cs + n;
    rat_make(&half, 1, 2);
    for (int k = 0; k < n; k++) rat_int(&cs[k], 0);
    rat_int(&cs[0], 1);                                  /* C^0 = COS(0θ) */
    for (int d = 0; d < o->n; d++) {
        if (d) {                                         /* C×COS(kθ) = (COS((k+1)θ) + COS((k-1)θ))÷2 */
            for (int k = 0; k < n; k++) rat_int(&nx[k], 0);
            for (int k = 0; k < d; k++) {
                rat h;
                if (cs[k].p == 0) continue;
                if (!rat_mul(&h, &cs[k], &half) || !rat_add(&nx[k + 1], &nx[k + 1], &h) ||
                    !rat_add(&nx[k ? k - 1 : 1], &nx[k ? k - 1 : 1], &h))
                    return SPARE;
            }
            memcpy(cs, nx, (size_t)n * sizeof(rat));
        }
        for (int k = 0; k <= d; k++) {
            tncoef ck = {cs[k], SPARE}, v;
            if (cs[k].p == 0) continue;
            if (!tn_zc(&o->p[d]) && (!tn_mulc(c, B, &v, &ck, &o->p[d]) || !tn_add(c, &L->p[k], &L->p[k], &v))) return SPARE;
            if (!tn_zc(&o->q[d])) {                      /* S×COS(kθ) = (SIN((k+1)θ) - SIN((k-1)θ))÷2; S×1 = SIN(θ) */
                if (k && !rat_mul(&ck.r, &ck.r, &half)) return SPARE;
                if (k + 1 >= n || !tn_mulc(c, B, &v, &ck, &o->q[d]) || !tn_add(c, &L->q[k + 1], &L->q[k + 1], &v))
                    return SPARE;
                if (k > 1) {
                    v.r.p = -v.r.p, v.t = v.t == SPARE ? SPARE : neg(c, v.t);
                    if (!tn_add(c, &L->q[k - 1], &L->q[k - 1], &v)) return SPARE;
                }
            }
        }
    }
    if (!tn_zc(&L->p[0])) F = add2(c, F, mul2(c, tn_coef(c, &L->p[0]), leaf(c, K_VAR, var)));
    for (int k = 1; k < n && c->st == CASIM_OK; k++) {
        if (!tn_zc(&L->p[k]))
            F = add2(c, F, mul3(c, tn_coef(c, &L->p[k]), fn(c, F_SIN, tn_angle(c, B, k)), tn_scale(c, B, k)));
        if (!tn_zc(&L->q[k]))
            F = add2(c, F, neg(c, mul3(c, tn_coef(c, &L->q[k]), fn(c, F_COS, tn_angle(c, B, k)), tn_scale(c, B, k))));
    }
    return c->st == CASIM_OK ? F : SPARE;
}

static __attribute__((noinline)) ref tn_integ(ctx *c, ref f, int var)
{
    tnbase *B;
    tnpoly *o;
    ref w = grab(c, sizeof(tnbase)), F;
    int d;
    bool z;
    if (!w) return SPARE;
    B = (tnbase *)(void *)nd(c, w);
    memset(B, 0, sizeof *B);
    B->var = var;
    if (!tn_collect(c, f, B) || !tn_base(B) || (d = tn_deg(c, f, B)) < 0 || !(o = tn_new(c, d + 1)) || !tn_form(c, f, B, o)) {
        if (c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
        return SPARE;
    }
    if ((F = tn_parity(c, o, B)) == SPARE && c->st == CASIM_OK) F = tn_multiple(c, o, B, var);
    if (c->st == CASIM_OK && F != SPARE) {
        ref E = expand_fully(c, F);
        z = c->st == CASIM_OK && tn_zero(c, add2(c, deriv(c, E), neg(c, f)), B);
        /* expanded, a letter's sum under DEG's or GRAD's π reads π÷(π+A^2×π) beside 1÷(A^2+1), which expand_fully doesn't
           cancel: the answer as built, checked the same way (abacus #17188 (b)) */
        if (!z && c->st == CASIM_OK && B->trees) z = tn_zero(c, add2(c, deriv(c, F), neg(c, f)), B);
        else F = E;
        if (!z && c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;      /* never an unchecked answer */
    } else if (c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
    return c->st == CASIM_OK ? F : SPARE;
}

/* CAS 042 after CAS 017's path refused: its own ctx, CAS 017's rule 2 on the typed text and its rule on other letters */
static __attribute__((noinline)) casim_status do_itrig(const char *eqn, int var, int angle, char *out, size_t cap,
                                                        void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE, t = SPARE, F = SPARE;
    if (cap) out[0] = '\0';
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    c.var = var;
    c.sub_var = -1;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;
    if (c.st == CASIM_OK) t = ib_canon(&c, n);
    if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;
    if (c.st == CASIM_OK) F = tn_integ(&c, t, var);
    if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t)) c.st = CASIM_NOT_INTEGRABLE;
    return finish(&c, F, out, cap < SLOT ? cap : SLOT);
}

/* CAS 042 after CAS 017's path refused, NOT_INTEGRABLE or NO_ROOM (its search ran out: abacus #17188); that refusal
   stands where this path doesn't answer */
static __attribute__((noinline)) casim_status ir_trig(casim_status st, const char *eqn, int var, int angle, char *out,
                                                       size_t cap, void *arena, size_t arena_cap, bool rtl)
{
    casim_status r = do_itrig(eqn, var, angle, out, cap, arena, arena_cap, rtl);
    if (r == CASIM_OK || st == CASIM_NOT_INTEGRABLE) return r;
    if (cap) out[0] = '\0';
    return st;
}

static casim_status integrate_(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                               size_t arena_cap)
{
    casim_status st;
    if (cap) out[0] = '\0';
    if (!model_ok(model)) return CASIM_BAD_ARG;
    st = do_integrate(eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
    if (st == CASIM_NOT_INTEGRABLE) st = do_irational(eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
    /* CAS 017: when both refuse, substitution and parts */
    if (st == CASIM_NOT_INTEGRABLE) st = ir_parts(eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
    /* CAS 042: when those refuse too, a polynomial in SIN and COS of one angle */
    return st == CASIM_NOT_INTEGRABLE || st == CASIM_NO_ROOM ? ir_trig(st, eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU) : st;
}

casim_status casim_integrate(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                             size_t arena_cap)
{
    return unpoint(integrate_(eqn, var, model, angle, out, cap, arena, arena_cap), out, cap);
}


/* canon_const's twin for the steps' walk and templates: a second caller of canon_const moved gcc's inlining of it in
   integ_checked (16 bytes off its frame on the S3), and integrate stays as it was with steps off. */
static __attribute__((noinline)) ref steps_const(ctx *c, ref r, int var)
{
    ref k = small(c, C_1), z = r;
    while (nd(c, z)->kind == K_BMUL || nd(c, z)->kind == K_BDIV) {
        ref o = nd(c, z)->b;
        if (!raw_has_var(c, o, var)) {
            ref oc = canon(c, o);
            k = mul2(c, k, nd(c, z)->kind == K_BMUL ? oc : power(c, oc, small(c, C_M1)));
        }
        z = nd(c, z)->a;
    }
    if (!raw_has_var(c, z, var)) k = mul2(c, k, canon(c, z));
    return k;
}

/* The walk that records integrate's steps: integ's own decisions taken again on the typed text (integrate answered,
   so each branch here is one it took). own: the level records its result line (a factor that is its whole term
   leaves it to the term); rec false only classifies (a minus through a factor is one step). */
static int irec_term(ctx *c, ref t, int depth, bool checked, bool own, bool rec);

static ref bare(ctx *c, ref r, int *sign);

static int irec_sum(ctx *c, ref r0, int depth, bool own, bool rec)
{
    int sign, m = 0, rule;
    ref r = bare(c, r0, &sign), y = r;
    bool sum = nd(c, r)->kind == K_BADD || nd(c, r)->kind == K_BSUB;
    if (!sum && sign > 0) return irec_term(c, r, depth, true, own, rec);
    if (!enter(c)) return 0;
    rule = sum ? CASIM_RULE_SUM : CASIM_RULE_CONSTANT_MULTIPLE;
    if (rec) irecord(c, depth, rule, CASIM_STEP_TEMPLATE, r0, 1, VIA_SUM);
    if (!sum) irec_term(c, r, depth + 1, true, true, rec);          /* a minus through one term */
    else {
        while (nd(c, y)->kind == K_BADD || nd(c, y)->kind == K_BSUB) m++, y = nd(c, y)->a;
        irec_term(c, y, depth + 1, true, true, rec);
        for (int i = m - 1; i >= 0 && c->st == CASIM_OK; i--) {
            ref z = r;
            for (int j = 0; j < i; j++) z = nd(c, z)->a;
            irec_term(c, nd(c, z)->b, depth + 1, true, true, rec);
        }
    }
    if (rec && own) irecord(c, depth, rule, CASIM_STEP_RESULT, r0, 1, VIA_SUM);
    c->depth--;
    return rule;
}

/* a factor's rule, as integ_factor decides it; its substitution's template and its result recorded */
static int irec_factor(ctx *c, ref f0, int s, int depth, bool own, bool rec)
{
    int negs = 0, rule = CASIM_RULE_POLYNOMIAL;
    ref f = f0;
    const node *x;
    rat *lin = NULL, *p, n;
    bool done = false;
    while (nd(c, f)->kind == K_GROUP || nd(c, f)->kind == K_NEG) {
        if (nd(c, f)->kind == K_NEG) negs++;
        f = nd(c, f)->a;
    }
    x = nd(c, f);
    if (!enter(c)) return 0;
    if (negs % 2) {
        rule = irec_factor(c, f, s, depth, false, false);           /* a minus through: one step */
        if (rec && own) irecord(c, depth, rule, CASIM_STEP_RESULT, f0, s, VIA_FACTOR);
        c->depth--;
        return rule;
    }
    if (s > 0 && (x->kind == K_BADD || x->kind == K_BSUB)) {
        rule = irec_sum(c, f, depth, own, rec);                     /* a constant times a sum */
        c->depth--;
        return rule;
    }
    if (s > 0 && (x->kind == K_BMUL || x->kind == K_BDIV)) {
        rule = irec_term(c, f, depth, false, false, rec);           /* a product inside a minus or parentheses */
        if (rec && own) irecord(c, depth, rule, CASIM_STEP_RESULT, f0, s, VIA_FACTOR);
        c->depth--;
        return rule;
    }
    if (x->kind == K_RFN) {
        int id = x->id;
        done = true;
        if (id == F_SQRT || id == F_SQ || id == F_INV) {
            rat_int(&n, id == F_SQ ? 2 : -1);
            if (id == F_SQRT) rat_make(&n, 1, 2);
            if (s < 0) n.p = -n.p;
            if (linear(c, x->a, c->var, &lin)) rule = rat_is(&n, -1, 1) ? CASIM_RULE_RECIPROCAL : CASIM_RULE_POWER;
        } else if (linear(c, x->a, c->var, &lin)) rule = CASIM_RULE_FUNCTION + id;
    }
    if (!done && x->kind == K_BPOW && nd(c, x->a)->kind != K_BPOW) {
        rat *e;
        if (poly_of(c, x->b, c->var, &e) && pdeg(e) == 0 && linear(c, x->a, c->var, &lin)) {
            n = e[0];
            if (s < 0) n.p = -n.p;
            rule = rat_is(&n, -1, 1) ? CASIM_RULE_RECIPROCAL : CASIM_RULE_POWER;
            done = true;
        }
    }
    if (!done && s < 0 && linear(c, f, c->var, &lin)) rule = CASIM_RULE_RECIPROCAL, done = true;
    if (!done && poly_of(c, f, c->var, &p) && pdeg(p) == 1) rule = CASIM_RULE_POWER, lin = p;
    if (rec && lin && !(rat_is(&lin[1], 1, 1) && rat_is(&lin[0], 0, 1)))
        irecord(c, depth, rule, CASIM_STEP_TEMPLATE, f0, s, VIA_FACTOR);
    if (rec && own) irecord(c, depth, rule, CASIM_STEP_RESULT, f0, s, VIA_FACTOR);
    c->depth--;
    return rule;
}

/* a term's steps, as integ_term (and integ_checked when checked) take it */
static int irec_term(ctx *c, ref t, int depth, bool checked, bool own, bool rec)
{
    int rule, nv = 0, m = 0, s = 1;
    ref y = t, g = 0, k;
    if (!enter(c)) return 0;
    if (!raw_has_var(c, t, c->var)) rule = CASIM_RULE_CONSTANT;
    else {
        rat e;
        bool ns = false, cm;
        while (nd(c, y)->kind == K_BMUL || nd(c, y)->kind == K_BDIV) m++, y = nd(c, y)->a;
        if (raw_has_var(c, y, c->var)) nv++, g = y, s = 1;
        for (int i = m - 1; i >= 0; i--) {              /* the right sides, left to right; the last holding var */
            ref z = t;
            for (int j = 0; j < i; j++) z = nd(c, z)->a;
            if (raw_has_var(c, nd(c, z)->b, c->var)) nv++, g = nd(c, z)->b, s = nd(c, z)->kind == K_BDIV ? -1 : 1;
        }
        k = steps_const(c, t, c->var);
        cm = !is_k(c, k, 1, 1);
        if (nv == 1 && !mono_pow(c, g, c->var, &e, &ns)) {
            if (cm) {
                if (rec) irecord(c, depth, CASIM_RULE_CONSTANT_MULTIPLE, CASIM_STEP_TEMPLATE, t, 1, VIA_TERM);
                irec_factor(c, g, s, depth + 1, true, rec);
                rule = CASIM_RULE_CONSTANT_MULTIPLE;
            } else rule = irec_factor(c, g, s, depth, false, rec);
        } else if (nv == 1) {
            int r1;
            if (s < 0) e.p = -e.p;
            r1 = rat_is(&e, -1, 1) ? CASIM_RULE_RECIPROCAL : CASIM_RULE_POWER;
            if (cm) {
                if (rec) irecord(c, depth, CASIM_RULE_CONSTANT_MULTIPLE, CASIM_STEP_TEMPLATE, t, 1, VIA_TERM);
                if (rec) irecord(c, depth + 1, r1, CASIM_STEP_RESULT, g, s, VIA_MONO);
                rule = CASIM_RULE_CONSTANT_MULTIPLE;
            } else rule = r1;
        } else {
            if (rec) irecord(c, depth, CASIM_RULE_POLYNOMIAL, CASIM_STEP_TEMPLATE, t, 1, VIA_TERM);
            rule = CASIM_RULE_POLYNOMIAL;
        }
    }
    if (rec && checked) irecord(c, depth, CASIM_RULE_CHECK, CASIM_STEP_RESULT, t, 1, VIA_TERM);
    if (rec && own) irecord(c, depth, rule, CASIM_STEP_RESULT, t, 1, VIA_TERM);
    c->depth--;
    return rule;
}

/* ---- integrate's steps (work/steps-integrate.md): printed from the records, each result its call run again ---- */

/* A typed subtree as typed: numbers as written, the operators between, parentheses where the tree needs them (a
   lower operation inside a higher, the right side of - and ÷ holding its own kind, a minus not leading a sum, either
   side of a power unless it is a single item). The left side of every integrate step, so the student sees what
   they wrote; answers stay in canonical form. */
static int raw_level(const ctx *c, ref r)
{
    switch (nd(c, r)->kind) {
    case K_BADD:
    case K_BSUB: return 1;
    case K_BMUL:
    case K_BDIV: return 2;
    case K_NEG: return 3;
    case K_BPOW: return 4;
    default: return 5;
    }
}

static void raw_print(ctx *c, out_t *w, ref r, int min);

static __attribute__((noinline)) void raw_side(ctx *c, out_t *w, ref r, int min, bool lead)
{
    bool paren = raw_level(c, r) < min || (nd(c, r)->kind == K_NEG && !lead);
    if (paren) puts_(w, "(");
    raw_print(c, w, r, paren ? 0 : min);
    if (paren) puts_(w, ")");
}

static void raw_print(ctx *c, out_t *w, ref r, int min)
{
    const node *x = nd(c, r);
    static const char *const OP[] = {"+", "-", TIMES, DIVIDE, "^"};
    (void)min;
    if (!enter(c)) return;
    switch (x->kind) {
    case K_BADD:
    case K_BSUB:
    case K_BMUL:
    case K_BDIV:
    case K_BPOW: {
        int lv = raw_level(c, r), op = x->kind - K_BADD;
        raw_side(c, w, x->a, lv == 4 ? 5 : lv, lv == 1);
        puts_(w, OP[op]);
        raw_side(c, w, nd(c, r)->b, lv == 4 ? 5 : lv + 1, false);
        break;
    }
    case K_NEG:
        puts_(w, "-");
        raw_side(c, w, x->a, 3, false);
        break;
    case K_GROUP:
        puts_(w, "(");
        raw_print(c, w, x->a, 0);
        puts_(w, ")");
        break;
    case K_RFN:
        puts_(w, FNAME[x->id]);
        puts_(w, "(");
        raw_print(c, w, x->a, 0);
        puts_(w, ")");
        break;
    case K_LIT:
    case K_VAR:
    case K_PI: print(c, w, r); break;
    default: print(c, w, canon(c, r)); break;          /* an opaque name or function: its canonical text */
    }
    c->depth--;
}

/* ∫(t)dX for a typed t, as typed (a divisor's as 1÷t) */
static void put_raw_integral(ctx *c, out_t *w, ref t, bool divisor)
{
    char d[3] = {'d', (char)('A' + c->var), '\0'};
    puts_(w, "\xe2\x88\xab(");
    if (divisor) {
        puts_(w, "1" DIVIDE);
        raw_side(c, w, t, 5, false);
    } else raw_print(c, w, t, 0);
    puts_(w, ")");
    puts_(w, d);
}

static void put_integral(ctx *c, out_t *w, ref t)
{
    char d[3] = {'d', (char)('A' + c->var), '\0'};
    puts_(w, "\xe2\x88\xab(");
    print(c, w, t);
    puts_(w, ")");
    puts_(w, d);
}

/* the call that gave the record's result, run again (steps off) */
static ref irecompute(ctx *c, const istep_t *t)
{
    const rat *poly = NULL;
    int via = t->flags >> 2 & 3;
    if (via == VIA_SUM) return integ(c, t->before, c->var);
    if (via == VIA_MONO) {
        /* X^e (SQRT(X)^3, INV(X^2): rule 6a) as integ_term's polynomial path integrates it: integ_factor would refuse
           (abacus #6252) */
        rat e, *one;
        bool ns = false;
        ref tr = grab(c, (SOLVE_DEG + 1) * sizeof(rat));
        if (!tr || !mono_pow(c, t->before, c->var, &e, &ns)) return SPARE;
        one = (rat *)(void *)nd(c, tr);
        pzero(one), rat_int(&one[0], 1);
        if (t->flags & 2) e.p = -e.p;
        return e.p ? integ_poly_r(c, one, &e, c->var) : integ_poly(c, one, c->var);
    }
    if (via == VIA_TERM) return integ_term(c, t->before, c->var, &poly);
    return integ_factor(c, t->before, t->flags & 2 ? -1 : 1, c->var);
}

/* a typed subtree with its groups and minuses taken off; *sign the minuses' sign */
static ref bare(ctx *c, ref r, int *sign)
{
    *sign = 1;
    while (nd(c, r)->kind == K_GROUP || nd(c, r)->kind == K_NEG) {
        if (nd(c, r)->kind == K_NEG) *sign = -*sign;
        r = nd(c, r)->a;
    }
    return r;
}

/* SUM's template: each term's integral, with its sign, as integ takes them */
static void put_sum_template(ctx *c, out_t *w, ref r0)
{
    int sign, m = 0;
    ref r = bare(c, r0, &sign), y = r;
    if (nd(c, r)->kind != K_BADD && nd(c, r)->kind != K_BSUB) {     /* a minus through one term */
        puts_(w, "-");
        put_raw_integral(c, w, r, false);
        return;
    }
    while (nd(c, y)->kind == K_BADD || nd(c, y)->kind == K_BSUB) m++, y = nd(c, y)->a;
    if (sign < 0) puts_(w, "-");
    put_raw_integral(c, w, y, false);
    for (int i = m - 1; i >= 0; i--) {
        ref z = r;
        for (int j = 0; j < i; j++) z = nd(c, z)->a;
        puts_(w, (nd(c, z)->kind == K_BSUB ? -sign : sign) < 0 ? "-" : "+");
        put_raw_integral(c, w, nd(c, z)->b, false);
    }
}

/* CONSTANT MULTIPLE's template: k×∫(g)dX, g the term's one factor holding var */
static void put_cm_template(ctx *c, out_t *w, ref t)
{
    ref k = steps_const(c, t, c->var), z = t, g = 0;
    int s = 1;
    while (nd(c, z)->kind == K_BMUL || nd(c, z)->kind == K_BDIV) {
        if (raw_has_var(c, nd(c, z)->b, c->var)) g = nd(c, z)->b, s = nd(c, z)->kind == K_BDIV ? -1 : 1;
        z = nd(c, z)->a;
    }
    if (raw_has_var(c, z, c->var)) g = z, s = 1;
    if (!g) return;
    put_whole(c, w, k, 2);
    puts_(w, TIMES);
    put_raw_integral(c, w, g, s < 0);
}

/* a substitution's template: ∫(H(U))dU÷a, U=aX+b (U, or V when var is U) */
static void put_subst_template(ctx *c, out_t *w, const istep_t *t)
{
    int sign, uid = c->var == 'U' - 'A' ? 'V' - 'A' : 'U' - 'A', id = -1;
    ref f = bare(c, t->before, &sign), u = f, U = leaf(c, K_VAR, uid), H;
    const node *x = nd(c, f);
    rat *lin, n;
    char d[3] = {'d', (char)('A' + uid), '\0'};
    rat_int(&n, t->flags & 2 ? -1 : 1);
    if (x->kind == K_RFN) {
        id = x->id, u = x->a;
        if (id == F_SQRT || id == F_SQ || id == F_INV) {
            if (id == F_SQRT) rat_make(&n, t->flags & 2 ? -1 : 1, 2);
            else rat_int(&n, (id == F_SQ ? 2 : -1) * (t->flags & 2 ? -1 : 1));
            id = -1;
        }
    } else if (x->kind == K_BPOW) {
        rat *e;
        u = x->a;
        if (!poly_of(c, x->b, c->var, &e)) return;
        n = e[0];
        if (t->flags & 2) n.p = -n.p;
    }
    if (!linear(c, u, c->var, &lin)) return;
    H = id >= 0 ? fn(c, id, U) : power(c, U, num(c, &n));
    if (rat_is(&lin[1], -1, 1)) puts_(w, "-");              /* ÷(-1) as a minus */
    puts_(w, "\xe2\x88\xab(");
    print(c, w, H);
    puts_(w, ")");
    puts_(w, d);
    if (!rat_is(&lin[1], 1, 1) && !rat_is(&lin[1], -1, 1)) {
        puts_(w, DIVIDE);
        put_whole(c, w, num(c, &lin[1]), 5);
    }
    puts_(w, ", ");
    puts_(w, d + 1);
    puts_(w, "=");
    print(c, w, canon(c, u));
}

/* step k's text */
static __attribute__((noinline)) void put_istep(ctx *c, out_t *w, const istep_t *t)
{
    ref F;
    if (t->rule == CASIM_RULE_CHECK) {          /* d/dX(F) = f */
        char d[6] = {'d', '/', 'd', (char)('A' + c->var), '(', '\0'};
        F = irecompute(c, t);
        puts_(w, d);
        print(c, w, F);
        puts_(w, ") = ");
        raw_print(c, w, t->before, 0);
        return;
    }
    put_raw_integral(c, w, t->before, t->flags & 2);
    puts_(w, " = ");
    if (t->flags & 1) {
        print(c, w, irecompute(c, t));
        return;
    }
    switch (t->rule) {
    case CASIM_RULE_SUM: put_sum_template(c, w, t->before); break;
    case CASIM_RULE_CONSTANT_MULTIPLE:
        if ((t->flags >> 2 & 3) == VIA_SUM) put_sum_template(c, w, t->before);
        else put_cm_template(c, w, t->before);
        break;
    case CASIM_RULE_POLYNOMIAL:
        c->sub_var = -1;
        put_integral(c, w, expand_fully(c, canon(c, t->before)));
        break;
    default: put_subst_template(c, w, t);
    }
}

/* the arena back to where parsing left it, the constants cached since dropped */
static __attribute__((noinline)) void unparse(ctx *c, size_t parsed)
{
    c->used = parsed;
    for (int j = 0; j < SMALL; j++)
        if (c->small[j] >= parsed / 8u) c->small[j] = 0;
    if (c->pi >= parsed / 8u) c->pi = 0;
}

static casim_status irs_refused(const casim_req *rq, int k, casim_step_info *info, const out_t *o, ctx *tc);
static casim_status ib_steps(const casim_req *rq, int k, casim_step_info *info, char *out, size_t cap, void *arena,
                             size_t arena_cap);
static casim_status ib_walk(const casim_req *rq, int k, casim_step_info *info, char *out, size_t cap, void *arena,
                            size_t arena_cap);

static casim_status do_isteps(const casim_req *rq, int k, int flags, casim_step_info *info, char *out, size_t cap,
                              void *arena, size_t arena_cap)
{
    ctx c;
    ref n = SPARE, F = SPARE, at;
    out_t w = {out, cap, 0, false};
    int count = 0, i;
    size_t parsed;
    memset(info, 0, sizeof *info);
    if (cap) out[0] = '\0';
    if (!rq->eqn || !model_ok(rq->model) || rq->var < 0 || rq->var > 25 || rq->angle < CASIM_DEG ||
        (rq->angle & ~ANGLE_BITS) > CASIM_GRAD)
        return CASIM_BAD_ARG;
    if (cap == 0 && k >= 0) return CASIM_TOO_LONG;
    start(&c, rq->eqn, rq->angle, arena, arena_cap);
    c.rtl = rq->model == CASIM_MODEL_STU;
    c.opaque = true;
    c.var = rq->var;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;
    parsed = c.used;
    if (c.st == CASIM_OK) F = integ(&c, n, rq->var);       /* integrate itself: its answer, or its status */
    if (c.st == CASIM_OK && (F == SPARE || F == 0)) c.st = CASIM_NO_ROOM;
    /* CAS 013: the table refused, so the rational walk (k, the five arguments and this one expression measured to keep
       casim_step's frame at 240 on the S3; flags rides in info's line) */
    if (c.st != CASIM_OK)
        return c.st == CASIM_NOT_INTEGRABLE ? (info->line = flags, irs_refused(rq, k, info, &w, &c))
                                            : cap ? finish(&c, F, out, cap) : c.st;
    /* a step points only at the typed tree (below parsed) and its records (at the top): the run's nodes go, and the
       recording walk's after it, so each page's call runs again in the arena the run had, less 8 bytes a step */
    unparse(&c, parsed);
    irec_sum(&c, n, 0, true, true);
    unparse(&c, parsed);
    if (c.st != CASIM_OK) return c.st;
    for (at = c.step_last; at; at = istep_at(&c, at)->prev)
        count += !(flags & CASIM_STEPS_ONE_LINE) || istep_at(&c, at)->flags & 1;
    info->count = count;
    if (k < 0) return CASIM_OK;
    if (k >= count) return CASIM_BAD_ARG;
    /* the records link backwards: step k is count - 1 - k back from the last */
    for (at = c.step_last, i = count - 1;; at = istep_at(&c, at)->prev) {
        if ((flags & CASIM_STEPS_ONE_LINE) && !(istep_at(&c, at)->flags & 1)) continue;
        if (i-- == k) break;
    }
    {
        istep_t t = *istep_at(&c, at);          /* a copy: printing allocates, and nothing may move it, but be sure */
        info->depth = t.depth;
        info->line = t.flags & 1 ? CASIM_STEP_RESULT : CASIM_STEP_TEMPLATE;
        info->rule = t.rule;
        put_istep(&c, &w, &t);
    }
    if (c.st == CASIM_OK && w.full) c.st = CASIM_TOO_LONG;
    if (c.st != CASIM_OK && cap) out[0] = '\0';
    return c.st;
}

/* ---- definite integrals (unit CAS 009) ----
   F(hi) - F(lo), with F integrate's verified antiderivative, substituted by check_rewrite's walk, so CAS 008's exact
   values apply. Printed only when the interval check proves the integrand real and finite on the closed interval:
   every u linear in var under a negative power is nonzero on it, under a non-integer power positive (0 allowed
   for a positive power: the core's y^x has no real value for y < 0, odd denominators too), and TAN(u) has no pole
   on it in the angle mode. A pole within a relative 1E-20 of the interval counts as on it. */

enum { IV_OK, IV_IMPROPER, IV_LETTER };

/* a bound: its value, and its tree when it is a rational number (then u at it is exact) */
typedef struct {
    abn v;
    const rat *q;
} bound;

/* u = l1 var + l0 at a bound: exact in rationals at a rational bound (u = 0 at X = 1/3 is 0, not a rounding below
   it), else in abn */
static bool lin_at(const rat *l, const bound *x, abn *v)
{
    abn a, b;
    rat t;
    if (x->q && rat_mul(&t, &l[1], x->q) && rat_add(&t, &t, &l[0])) return rat_abn(&t, v);
    return rat_abn(&l[1], &a) && rat_abn(&l[0], &b) && abn_mul(v, &a, &x->v) == ABN_OK && abn_add(v, v, &b) == ABN_OK;
}

/* the relative edge: 1E-20 × max(1, |p|, |q|) */
static abn edge_tol(const abn *p, const abn *q)
{
    abn t, m = abn_from_int(1), ap = abn_abs(p), aq = abn_abs(q);
    if (abn_cmp(&ap, &m) > 0) m = ap;
    if (abn_cmp(&aq, &m) > 0) m = aq;
    abn_pow10(&t, -20);
    abn_mul(&t, &t, &m);
    return t;
}

/* a canonical term of u: k (a number), var, or k×var, into l[0] + l[1] var */
static bool lin_term(ctx *c, ref t, int var, rat *l)
{
    const node *x = nd(c, t);
    rat s;
    if (is_num(c, t)) return rat_add(&l[0], &l[0], val(c, t));
    if (x->kind == K_VAR && x->id == var) return rat_int(&s, 1), rat_add(&l[1], &l[1], &s);
    if (x->kind == K_MUL && x->n == 2 && is_num(c, list(c, x->a)[0]) && nd(c, list(c, x->a)[1])->kind == K_VAR &&
        nd(c, list(c, x->a)[1])->id == var)
        return rat_add(&l[1], &l[1], val(c, list(c, x->a)[0]));
    return false;
}

/* u's range over [A, B] (A <= B): umin, umax; false if u isn't l1 var + l0 with numbers (another letter: *letter).
   The canonical tree, read directly (pw walks the typed tree). CAS 006 only integrates numeric linear arguments, so a
   letter here can't come from today's integrands; the check stays for the day the scope widens. */
static bool lin_range(ctx *c, ref u, int var, const bound *A, const bound *B, abn *umin, abn *umax, bool *letter)
{
    rat lin[2];
    abn ua, ub;
    const node *x = nd(c, u);
    bool ok = true;
    *letter = false;
    for (int l = 0; l < 26; l++)
        if (l != var && contains(c, u, l)) return *letter = true, false;
    rat_int(&lin[0], 0), rat_int(&lin[1], 0);
    if (x->kind == K_ADD)
        for (int i = 0; i < x->n && ok; i++) ok = lin_term(c, list(c, x->a)[i], var, lin);
    else ok = lin_term(c, u, var, lin);
    if (!ok || lin[1].p == 0 || !lin_at(lin, A, &ua) || !lin_at(lin, B, &ub)) return false;
    if (abn_cmp(&ua, &ub) <= 0) *umin = ua, *umax = ub;
    else *umin = ub, *umax = ua;
    return true;
}

/* the power u^e (e a number): u = 0 on the interval under a negative power, u < 0 under a non-integer one */
static __attribute__((noinline)) int pow_hits(ctx *c, ref u, const rat *ex, int var, const bound *A, const bound *B)
{
    abn umin, umax, tol, z = abn_zero(), ntol;
    bool letter;
    if (!lin_range(c, u, var, A, B, &umin, &umax, &letter)) return letter ? IV_LETTER : IV_IMPROPER;
    tol = edge_tol(&umin, &umax), ntol = abn_neg(&tol);
    if (ex->p < 0 && abn_cmp(&umin, &tol) <= 0 && abn_cmp(&umax, &ntol) >= 0) return IV_IMPROPER;     /* u = 0 on it */
    if (ex->q != 1 && abn_cmp(&umin, &z) < 0) return IV_IMPROPER;                                      /* u < 0 on it */
    return IV_OK;
}

/* TAN(u)'s poles, half + k × period in u's units (RAD π/2 + kπ, DEG 90 + 180k, GRAD 100 + 200k): k = floor((umin -
   half) / period), so p0 = half + k period <= umin < p1 = p0 + period up to rounding; either within the widened
   interval is a pole on it */
static __attribute__((noinline)) int tan_hits(ctx *c, ref u, int var, const bound *A, const bound *B)
{
    abn umin, umax, tol, half, per, t, p;      /* t: the quotient, then the widened interval's ends (umin, umax reused) */
    bool letter;
    if (!lin_range(c, u, var, A, B, &umin, &umax, &letter)) return letter ? IV_LETTER : IV_IMPROPER;
    if (c->angle == CASIM_RAD) {
        abn two = abn_from_int(2);
        per = abn_pi();
        abn_div(&half, &per, &two);
    } else half = abn_from_int(c->angle == CASIM_DEG ? 90 : 100), per = abn_from_int(c->angle == CASIM_DEG ? 180 : 200);
    tol = edge_tol(&umin, &umax);
    if (abn_sub(&t, &umin, &half) != ABN_OK || abn_div(&t, &t, &per) != ABN_OK || abn_floor(&t, &t) != ABN_OK ||
        abn_mul(&p, &t, &per) != ABN_OK || abn_add(&p, &p, &half) != ABN_OK || abn_sub(&umin, &umin, &tol) != ABN_OK ||
        abn_add(&umax, &umax, &tol) != ABN_OK)
        return IV_IMPROPER;
    if (abn_cmp(&p, &umin) >= 0) return IV_IMPROPER;                    /* p0 at the low end */
    return abn_add(&p, &p, &per) != ABN_OK || abn_cmp(&p, &umax) <= 0 ? IV_IMPROPER : IV_OK;       /* p1 inside */
}

/* out of line: gcc's partial inlining of it moved its frame with changes elsewhere in the unit (CAS 035) */
static __attribute__((noinline)) int interval_walk(ctx *c, ref r, int var, const bound *A, const bound *B)
{
    const node *x;
    int st = IV_OK;
    if (!contains(c, r, var)) return IV_OK;             /* a constant factor (A×X^2's A) has no pole in var */
    if (!enter(c)) return IV_IMPROPER;
    x = nd(c, r);
    switch (x->kind) {
    case K_POW:
        if (is_num(c, x->b) && (val(c, x->b)->p < 0 || val(c, x->b)->q != 1)) st = pow_hits(c, x->a, val(c, x->b), var, A, B);
        if (st == IV_OK) st = interval_walk(c, x->a, var, A, B);
        break;
    case K_FN:
        if (x->id == F_TAN) st = tan_hits(c, x->a, var, A, B);
        if (st == IV_OK) st = interval_walk(c, x->a, var, A, B);
        break;
    case K_ADD:
    case K_MUL:
        for (int i = 0; i < x->n && st == IV_OK; i++) st = interval_walk(c, list(c, x->a)[i], var, A, B);
        break;
    default: break;
    }
    c->depth--;
    return st;
}

/* ---- CAS 035: the typed text's domain (work/035-typed-domain.md; Michael's cas-wrong-widen (1)) ----
   td_walk lists each typed part's condition on its argument, as typed; td_canon makes each canonical, once. Kinds:
   '!' u≠0, 'n' u≠1 (a divisor LN(u) or LOG(u)), '>' u>0, 'g' u≥0, '1' u≥1, 'a' ABS(u)≤1, 'h' ABS(u)<1, 't' COS(u)≠0;
   'p' a power, decided by its exponent once canonical; 'z' (CAS 036) a base read as '!', a give-way row only */
#ifndef TD_EDGE_STRICT
#define TD_EDGE_STRICT 1        /* a two-sided limit with no real value on one side is UNDEFINED (abacus #11402) */
#endif
#define TD_SMALL 8                      /* a list this long is the caller's own (no arena: CAS 033's 2,048 B example) */
typedef struct {                        /* the raw list, sized by a counting walk (cap 0), in the arena past TD_SMALL */
    ref *u, *e;
    char *k;
    int n, cap, skip;                   /* skip: a closed sum's K, whose conditions sm_typed_ok reads (else -1) */
    ref su[TD_SMALL], se[TD_SMALL];
    char sk[TD_SMALL];
} tdset;
typedef struct {
    ref *u;
    char *k;
    int n, cap;
    ref su[TD_SMALL];
    char sk[TD_SMALL];
} tdc;

static ref ib_canon(ctx *c, ref r);
static ref ib_neg(ctx *c, ref r);
static int lm_sgn(ctx *c, ref v);
static int eq_lsgn(ctx *c, ref m);
static int eq_whole(ctx *c, ref q);
static ref ib_at(ctx *c, ref r, int var, ref v);
static ref ib_replace(ctx *c, ref r, ref u, int U);

/* the arena back to mark and the constants cached since dropped, as taylor_drop does (its own copy: a new caller of
   taylor_drop let gcc fold irs_reset into it, and the frame table lost irs_reset) */
static __attribute__((noinline)) void td_drop(ctx *c, size_t mark)
{
    if (c->pi >= mark / 8u) c->pi = 0;
    for (int j = SMALL - 1; j >= 0; j--)
        if (c->small[j] >= mark / 8u) c->small[j] = 0;
    c->used = mark & ~(size_t)7;        /* a mark's low 3 bits are free (grab rounds to 8): CAS 064's eq_run keeps one */
}

static void td_add(ctx *c, tdset *T, ref u, ref e, char k)
{
    if (T->skip >= 0 && raw_has_var(c, u, T->skip)) return;
    if (!T->cap) {
        T->n++;
        return;
    }
    if (T->n == T->cap) {
        c->st = CASIM_NO_ROOM;
        return;
    }
    T->u[T->n] = u, T->e[T->n] = e, T->k[T->n++] = k;
}

static bool raw_letter(ctx *c, ref r, int var);

/* the raw tree's conditions: left spines in a loop, right sides through the depth guard (raw_has_var's walk) */
static __attribute__((noinline)) void td_walk(ctx *c, ref r, tdset *T)
{
    if (!enter(c)) return;
    while (c->st == CASIM_OK && r && r != SPARE) {
        const node *x = nd(c, r);
        if (x->kind == K_NEG || x->kind == K_GROUP) {
            r = x->a;
            continue;
        }
        if (x->kind == K_RFN) {
            int f = x->id;
            char k = f == F_SQRT ? 'g' : f == F_LN || f == F_LOG ? '>' : f == F_INV ? '!' : f == F_ASIN || f == F_ACOS ? 'a'
                   : f == F_ACOSH ? '1' : f == F_ATANH ? 'h' : f == F_TAN ? 't' : 0;
            if (k) td_add(c, T, x->a, 0, k);
            r = x->a;
            continue;
        }
        if (x->kind == K_BDIV || x->kind == K_BPOW || x->kind == K_BADD || x->kind == K_BSUB || x->kind == K_BMUL ||
            x->kind == K_ROFN) {
            ref a = x->a, b = x->b;
            if (x->kind == K_BDIV && nd(c, b)->kind != K_LIT) td_add(c, T, b, 0, '!');   /* canon refuses ÷0 itself */
            if (x->kind == K_BPOW) td_add(c, T, a, b, 'p');
            /* CAS 036: a closed sum's u^K, or a divisor u^e with K in e alone, 'z': u ≠ 0 (e 0 under ÷). CAS 037: u^e
               for any e in K, read where e is negative for a K from lo (td_eneg); td_sum makes it a hard row where
               the answer doesn't show the hole */
            if (T->skip >= 0 && x->kind == K_BPOW && raw_has_var(c, b, T->skip)) td_add(c, T, a, b, 'z');
            if (T->skip >= 0 && x->kind == K_BDIV && raw_has_var(c, b, T->skip) && !raw_letter(c, b, T->skip)) {
                int sk = T->skip;                               /* CAS 037 'q': a divisor in K, read by td_kq */
                T->skip = -1, td_add(c, T, b, 0, 'q'), T->skip = sk;
            }
            if (T->skip >= 0 && x->kind == K_BDIV && nd(c, b)->kind == K_BPOW && raw_has_var(c, nd(c, b)->b, T->skip))
                td_add(c, T, nd(c, b)->a, 0, 'z');
            if (b) td_walk(c, b, T);
            r = a;
            continue;
        }
        break;
    }
    c->depth--;
}

/* u never 0: EXP, ALOG, COSH, a nonzero number, a letter-free positive base to a power (sm_rowd_'s list, widened) */
static bool td_never0(ctx *c, ref u)
{
    const node *x = nd(c, u);
    if (x->kind == K_NUM) return val(c, u)->p != 0;
    if (x->kind == K_FN) return (1u << x->id) & (1u << F_EXP | 1u << F_ALOG | 1u << F_COSH);
    if (x->kind != K_POW) return false;
    if (is_num(c, x->b) && val(c, x->b)->p < 0) return true;         /* 1÷u: never 0 where it has a value */
    return !any_letter(c, x->a) && lm_sgn(c, x->a) == 1;
}

/* CAS 045: u positive wherever it has a value, td_never0's list less a number and 1÷u */
static bool td_pos(ctx *c, ref u)
{
    const node *x = nd(c, u);
    return x->kind != K_NUM && !(x->kind == K_POW && is_num(c, x->b)) && td_never0(c, u);
}

/* CAS 045: D less its u > 0 and u >= 0 conditions that td_pos proves (LN(EXP(u))'s EXP(u) > 0); out of line, so
   td_defint's frame stays */
static __attribute__((noinline)) void td_droppos(ctx *c, tdc *D)
{
    int n = 0;
    for (int i = 0; i < D->n; i++)
        if (!((D->k[i] == '>' || D->k[i] == 'g') && td_pos(c, D->u[i]))) D->u[n] = D->u[i], D->k[n++] = D->k[i];
    D->n = n;
}

static void td_put(ctx *c, tdc *D, ref u, char k)
{
    int j = 0;
    if (k == '!' && td_never0(c, u)) return;
    if (k == '!' && nd(c, u)->kind == K_FN && (nd(c, u)->id == F_LN || nd(c, u)->id == F_LOG)) u = nd(c, u)->a, k = 'n';
    while (j < D->n && !(D->k[j] == k && cmp(c, D->u[j], u) == 0)) j++;
    if (j < D->n) return;
    if (D->n == D->cap) {
        c->st = CASIM_NO_ROOM;
        return;
    }
    D->u[D->n] = u, D->k[D->n++] = k;
}

/* u^n is 0 where u is, and ABS(u) (abacus #11436 (2)) */
static ref td_base(ctx *c, ref u)
{
    while ((nd(c, u)->kind == K_POW && is_num(c, nd(c, u)->b) && val(c, nd(c, u)->b)->p > 0) ||
           (nd(c, u)->kind == K_FN && nd(c, u)->id == F_ABS))
        u = nd(c, u)->a;
    return u;
}

/* CAS 073: limit's row for u ≥ 0 ('g'), u > 0 ('>') or the base of X^X ('w', not 0): 0 none where u is shown to keep it,
   else its kind: ≠ 0 where u is shown ≥ 0 (LN(ABS(u))). 0 > 0 stays: 0^(-π) has no value */
static __attribute__((noinline)) char td_move(ctx *c, ref u, char k)
{
    int s;
    if (k != 'g' && k != 'w' && k != '>') return k;
    s = eq_lsgn(c, u);
    if (k == 'g' && s) return 0;
    return k == 'g' ? 'g' : s ? '!' : '>';
}

/* what u^e needs: 0 nothing, or not read here (a letter's e); X^(1÷2) and X^π u ≥ 0, X^2 nothing (nor X^(LN(8)÷LN(2)),
   not shown other than whole), with limit's var pv in e 'w' (td_move) */
static __attribute__((noinline)) char td_pow(ctx *c, ref e, int pv)
{
    int s;
    if (pv >= 0 && contains(c, e, pv)) return 'w';
    s = lm_sgn(c, e);
    if (s == 2 || !s) return 0;
    if (eq_whole(c, e)) return s > 0 ? 0 : '!';
    return s > 0 ? 'g' : '>';
}

/* pv >= 0 (limit's var): a ≠ condition on var alone is a point hole no limit needs, left out before canon (its canon
   of each nested divisor cost the arena: 1÷(1÷(...X)) went NO_ROOM at 8,800 B) */
static __attribute__((noinline)) void td_canon(ctx *c, const tdset *T, tdc *D, int pv)
{
    D->n = 0;
    for (int i = 0; i < T->n && c->st == CASIM_OK; i++) {
        char k = T->k[i] == 'z' ? '!' : T->k[i];
        bool cx = false;
        ref u;
        if (k == 'p') {
            ref e = ib_canon(c, T->e[i]);
            if (c->st != CASIM_OK) return;
            if (!(k = td_pow(c, e, pv))) continue;
            cx = c->nm & NM_CX && !is_num(c, e);
        }
        if (pv >= 0 && (k == '!' || k == 't') && raw_has_var(c, T->u[i], pv) && !raw_letter(c, T->u[i], pv)) continue;
        u = ib_canon(c, T->u[i]);
        if (c->st != CASIM_OK) return;
        if (k == 'w' && is_k(c, u, 0, 1)) {                     /* 0^X: X > 0 */
            u = ib_canon(c, T->e[i]), k = '>';
            if (c->st != CASIM_OK) return;
        }
        if (pv >= 0 && !(k = td_move(c, u, k))) continue;
        if (cx && !any_letter(c, u)) {                          /* with the bit (-2)^π has a value, and 0^(-π) none */
            if (k == 'g') continue;
            if (k == '>') k = '!';
        }
        if (k == '!') {
            u = td_base(c, u);                                  /* a product is 0 where a factor is */
            if (nd(c, u)->kind == K_MUL) {
                for (int f = 0; f < nd(c, u)->n && c->st == CASIM_OK; f++) td_put(c, D, td_base(c, list(c, nd(c, u)->a)[f]), '!');
                continue;
            }
        }
        td_put(c, D, u, k);
    }
}

/* n entries' room in the arena (refs, then kinds) */
static bool td_room(ctx *c, int n, int lists, ref **u, ref **e, char **k)
{
    ref r = n ? grab(c, (size_t)n * (lists * sizeof(ref) + 1)) : 0;
    if (n && !r) {
        if (c->st == CASIM_OK) c->st = CASIM_NO_ROOM;
        return false;
    }
    *u = n ? (ref *)(void *)nd(c, r) : NULL;
    if (e) *e = n ? *u + n : NULL;
    *k = n ? (char *)(*u + (size_t)lists * n) : NULL;
    return true;
}

/* the raw list T, sized by a counting walk; false with c->st set */
static bool td_raw(ctx *c, ref raw, tdset *T, int skip)
{
    T->n = T->cap = 0, T->skip = skip;
    td_walk(c, raw, T);
    if (c->st != CASIM_OK || !T->n) return false;
    T->cap = T->n, T->n = 0;
    if (T->cap <= TD_SMALL) T->u = T->su, T->e = T->se, T->k = T->sk;
    else if (!td_room(c, T->cap, 2, &T->u, &T->e, &T->k)) return false;
    td_walk(c, raw, T);
    return c->st == CASIM_OK;
}

/* raw entry r of T canonical into D (D's own TD_SMALL: a product's factors) */
static __attribute__((noinline)) bool td_entry(ctx *c, const tdset *T, int r, tdc *D, int pv)
{
    tdset one = {T->u + r, T->e + r, T->k + r, 1, 1, -1, {0}, {0}, {0}};
    D->n = 0, D->cap = TD_SMALL, D->u = D->su, D->k = D->sk;
    td_canon(c, &one, D, pv);
    return c->st == CASIM_OK;
}


/* the expression whose sign decides kind k: u, u-1, 1-ABS(u) or COS(u) */
static ref td_g(ctx *c, ref u, char k)
{
    ref g = u;
    if (k == 'n' || k == '1') g = add2(c, u, small(c, C_M1));
    else if (k == 'a' || k == 'h') g = add2(c, small(c, C_1), ib_neg(c, fn(c, F_ABS, u)));
    else if (k == 't') g = fn(c, F_COS, u);
    return ib_canon(c, g);
}

/* kind k holds where g's sign is s */
static bool td_ok(char k, int s)
{
    return k == '!' || k == 'n' || k == 't' ? s != 0 : k == '>' || k == 'h' ? s > 0 : s >= 0;
}

/* whether r holds a letter besides var */
static __attribute__((noinline)) bool td_other(ctx *c, ref r, int var)
{
    for (int l = 0; l < 26; l++)
        if (l != var && contains(c, r, l)) return true;
    return false;
}

/* a constant condition: 0 it holds, 1 it fails (no value anywhere), 2 not known here. A condition on a typed SGN of a
   constant whose sign is known reads that sign (abacus #11436 (2): LOG(SGN(π)) has a value) */
static __attribute__((noinline)) int td_const(ctx *c, ref u, char k)
{
    int s;
    if (nd(c, u)->kind == K_OFN && nd(c, u)->id < 128 && !strcmp(NAMES[nd(c, u)->id].name, "SGN") &&
        (s = lm_sgn(c, nd(c, u)->a)) != 2)
        u = small(c, s > 0 ? C_1 : s < 0 ? C_M1 : C_0);         /* a typed SGN is opaque (CAS 003): its sign here */
    s = lm_sgn(c, td_g(c, u, k));
    if (c->st != CASIM_OK) return 2;
    return s == 2 ? 2 : !td_ok(k, s);
}

/* the status of a constant condition of kind k that fails: no value; but under the bit a root or LN of a number below 0
   has one, which solve doesn't work with (CAS 075) */
static casim_status td_fail(const ctx *c, char k)
{
    return !(c->nm & NM_CX) || k == '!' || k == 'n' || k == 't' ? CASIM_UNDEFINED : CASIM_NOT_NUMERIC;
}

static bool td_holds(ctx *c, ref r, ref u, char k);

/* the answer r has no value where the condition fails: a ≠ by CAS 033's probe (u put to var at 0, or 1 for u≠1), an
   interval's by r holding the same typed function of u. A sum u is 0 where its primitive part is, which r holds in a
   power of it (power_sum; abacus #11517: -1÷(10^25-SIN(1)^2×10^25-…)) */
static __attribute__((noinline)) bool td_gated(ctx *c, ref r, ref u, char k, int var)
{
    size_t mark = c->used;
    bool none = false;
    rat q;
    if (k != '!' && k != 'n') return td_holds(c, r, u, k);
    for (int t = 0; t < 2 && !none && c->st == CASIM_OK; t++) {
        if (t && (k != '!' || nd(c, u)->kind != K_ADD || (q = content(c, u), rat_is(&q, 1, 1)) ||
                  (u = sum_div(c, u, &q, content_mark(c, u, &q))) == 0 || u == SPARE))
            break;
        ib_at(c, ib_replace(c, r, u, var), var, small(c, k == 'n' ? C_1 : C_0));
        none = c->st == CASIM_UNDEFINED;
        if (none) c->st = CASIM_OK;
    }
    if (c->st == CASIM_OK) td_drop(c, mark);
    return none;
}

/* whether r (canonical) holds the typed function of u that kind k's condition comes from */
static bool td_holds(ctx *c, ref r, ref u, char k)
{
    const node *x = nd(c, r);
    bool h = false;
    if (!enter(c)) return false;
    if (x->kind == K_FN && cmp(c, x->a, u) == 0)
        h = k == '>' || k == 'g' ? x->id == F_LN || x->id == F_LOG : k == 'a' ? x->id == F_ASIN || x->id == F_ACOS
          : k == '1' ? x->id == F_ACOSH : k == 'h' ? x->id == F_ATANH : k == 't' ? x->id == F_TAN : false;
    else if (x->kind == K_POW && cmp(c, x->a, u) == 0 && !eq_whole(c, x->b))   /* A^π as A^(1÷2) (CAS 072) */
        h = k == 'g' || (k == '>' && lm_sgn(c, x->b) < 0);
    if (!h && (x->kind == K_ADD || x->kind == K_MUL))
        for (int i = 0; i < x->n && !h; i++) h = td_holds(c, list(c, x->a)[i], u, k);
    else if (!h && x->kind == K_POW) h = td_holds(c, x->a, u, k) || td_holds(c, nd(c, r)->b, u, k);
    else if (!h && x->kind == K_FN) h = td_holds(c, x->a, u, k);
    c->depth--;
    return h;
}

/* defint: each condition over the interval (IV_*), as pow_hits and tan_hits test canon's; a condition in another
   letter only is IV_LETTER (BAD_ARG, abacus #11402 (2)) */
static __attribute__((noinline)) int td_defint(ctx *c, int var, const bound *A, const bound *B)
{
    ref raw = parse(c);                                 /* the text again, as typed (c->s is eqn) */
    tdset T;
    tdc D, *P;
    bool fail = false;
    ref pr;
    size_t mark0 = c->used;
    int iv = IV_OK;
    ref held = 0;
    if (!td_raw(c, raw, &T, -1)) {
        if (c->st == CASIM_OK) td_drop(c, mark0);               /* nothing to hold: the arena back */
        return IV_OK;
    }
    P = NULL, pr = 0;
    for (int r = 0; r < T.n && c->st == CASIM_OK && !fail; r++) {
    size_t mark = c->used;
    int was = P ? P->n : 0;
    if (!td_entry(c, &T, r, &D, -1)) return IV_OK;
    td_droppos(c, &D);                                  /* CAS 045 */
    for (int i = 0; i < D.n && c->st == CASIM_OK && !fail; i++) {
        ref u = D.u[i];
        char k = D.k[i];
        abn umin, umax, tol, ntol, one = abn_from_int(1), m1 = abn_from_int(-1), z = abn_zero(), t;
        bool letter;
        if (!contains(c, u, var)) {
            int s = any_letter(c, u) ? 2 : td_const(c, u, k);
            if (s == 1) fail = true;
            else if (s == 2) {                                  /* held for the answer's gate */
                if (!P && (pr = grab(c, sizeof *P)) != 0) {
                    P = (tdc *)(void *)nd(c, pr), held = pr;
                    P->n = 0, P->cap = TD_SMALL;
                }
                if (!P || P->n == P->cap) return c->st = CASIM_NO_ROOM, IV_OK;
                P->su[P->n] = u, P->sk[P->n++] = k;
            }
            continue;
        }
        if (k == 't') {
            int st = tan_hits(c, u, var, A, B);
            if (st != IV_OK) return st;
            continue;
        }
        if (!lin_range(c, u, var, A, B, &umin, &umax, &letter)) return letter ? IV_LETTER : IV_IMPROPER;
        tol = edge_tol(&umin, &umax), ntol = abn_neg(&tol);
        switch (k) {
        case '!':
            if (abn_cmp(&umin, &tol) <= 0 && abn_cmp(&umax, &ntol) >= 0) return IV_IMPROPER;
            break;
        case 'n':
            abn_sub(&umin, &umin, &one), abn_sub(&umax, &umax, &one);
            if (abn_cmp(&umin, &tol) <= 0 && abn_cmp(&umax, &ntol) >= 0) return IV_IMPROPER;
            break;
        case '>':
            if (abn_cmp(&umin, &tol) <= 0) return IV_IMPROPER;
            break;
        case 'g':
            if (abn_cmp(&umin, &z) < 0) return IV_IMPROPER;
            break;
        case '1':
            if (abn_cmp(&umin, &one) < 0) return IV_IMPROPER;
            break;
        case 'a':
            if (abn_cmp(&umin, &m1) < 0 || abn_cmp(&umax, &one) > 0) return IV_IMPROPER;
            break;
        case 'h':
            abn_add(&t, &m1, &tol);
            if (abn_cmp(&umin, &t) <= 0) return IV_IMPROPER;
            abn_sub(&t, &one, &tol);
            if (abn_cmp(&umax, &t) >= 0) return IV_IMPROPER;
            break;
        default: break;
        }
    }
    if (c->st == CASIM_OK && (P ? P->n : 0) == was) td_drop(c, mark);     /* nothing held from it */
    }
    if (fail && c->st == CASIM_OK) c->st = CASIM_UNDEFINED;
    if (c->st == CASIM_OK && (!P || !P->n)) td_drop(c, mark0), held = 0;
    return iv | (int)held << 8;                         /* the held conditions' ref beside the IV code */
}

/* defint's answer r: a held condition its answer doesn't show is BAD_ARG for a letter's (abacus #11402 (2)), UNDECIDED
   for a constant's; a check that ran out of room keeps its NO_ROOM (CAS 049) */
static __attribute__((noinline)) void td_defint_gate(ctx *c, ref r, ref held, int var)
{
    const tdc *P = (const tdc *)(const void *)nd(c, held);
    for (int i = 0; i < P->n && c->st == CASIM_OK; i++)
        if (!td_gated(c, r, P->su[i], P->sk[i], var) && c->st == CASIM_OK)
            c->st = any_letter(c, P->su[i]) ? CASIM_BAD_ARG : CASIM_UNDECIDED;
}

/* a bound: parsed as subst parses its replacement (its SYNTAX offset counted after eqn and what came before it, as
   if the call were eqn|lo|hi), canonical, letter-free, valued; false with c->st set */
static ref read_bound(ctx *c, const char *t, int at, abn *v)
{
    ref r;
    int cv;
    c->s2 = t, c->s = t, c->no_eq = true;
    r = parse(c);
    if (c->st == CASIM_SYNTAX) c->errpos += at;
    if (c->st != CASIM_OK) return SPARE;
    r = canon(c, r);
    if (c->st != CASIM_OK) return SPARE;
    for (int l = 0; l < 26; l++)
        if (contains(c, r, l)) return c->st = CASIM_BAD_ARG, SPARE;
    cv = const_val(c, r, v);
    if (cv != CV_OK) c->st = cv == CV_UNDEF ? CASIM_UNDEFINED : CASIM_BAD_ARG;
    return c->st == CASIM_OK ? r : SPARE;
}

static __attribute__((noinline)) casim_status do_defint(const char *eqn, int var, const char *lo, const char *hi, int angle,
                                                        char *out, size_t cap, void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE, F = SPARE, f, a, b;
    bound ba, bb;
    int chars = 0, iv;
    size_t ocap = cap < SLOT ? cap : SLOT;
    if (cap) out[0] = '\0';
    if (!eqn || !lo || !hi) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    c.var = var;
    c.sub_var = -1;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;         /* an equation */
    if (c.st == CASIM_OK) F = integ(&c, n, var);                        /* CAS 006, checked as it goes */
    if (c.st != CASIM_OK) return finish(&c, F, out, ocap);
    f = canon(&c, n);                                                   /* the integrand, for the interval check */
    for (const char *p = eqn; *p; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    a = read_bound(&c, lo, chars + 1, &ba.v);
    for (const char *p = lo; *p && c.st == CASIM_OK; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    b = c.st == CASIM_OK ? read_bound(&c, hi, chars + 2, &bb.v) : SPARE;
    c.s = eqn;
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    ba.q = is_num(&c, a) ? val(&c, a) : NULL, bb.q = is_num(&c, b) ? val(&c, b) : NULL;
    iv = abn_cmp(&ba.v, &bb.v) <= 0 ? interval_walk(&c, f, var, &ba, &bb) : interval_walk(&c, f, var, &bb, &ba);
    if (iv == IV_OK && c.st == CASIM_OK)                               /* CAS 035: the typed integrand */
        iv = abn_cmp(&ba.v, &bb.v) <= 0 ? td_defint(&c, var, &ba, &bb) : td_defint(&c, var, &bb, &ba);
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    if ((iv & 255) != IV_OK) return c.st = (iv & 255) == IV_LETTER ? CASIM_BAD_ARG : CASIM_IMPROPER, finish(&c, SPARE, out, ocap);
    c.sub_var = var;
    c.sub_val = b;
    b = check_rewrite(&c, F);                                           /* F(hi) */
    c.sub_val = a;
    a = check_rewrite(&c, F);                                           /* F(lo) */
    c.sub_val = 0, c.sub_var = -1;
    b = add2(&c, b, neg(&c, a));
    if (iv >> 8 && c.st == CASIM_OK) b = ib_canon(&c, b), td_defint_gate(&c, b, (ref)(iv >> 8), var);    /* CAS 035 */
    return finish(&c, b, out, ocap);
}

/* ---- CAS 046: a definite integral of a sum, term by term (work/046-defint-sum.md) ---- */
static __attribute__((noinline)) void irs_reset(ctx *c, size_t mark);

/* one term of a sum, sign applied: its F by CAS 006's table, added to *acc; where the table refuses it and CAS 042's
   form takes it alone, its canonical form added to *g instead, for CAS 042's form after the walk (CAS 017's rule 2
   asked of the term here) */
static __attribute__((noinline)) void ds_term(ctx *c, ref t, int var, int sign, ref *acc, ref *g)
{
    size_t mark = c->used;
    ref F = integ_checked(c, t, var, sign), u;
    if (c->st == CASIM_OK) {
        *acc = *acc == SPARE ? F : add2(c, *acc, F);
        return;
    }
    if (c->st != CASIM_NOT_INTEGRABLE) return;
    irs_reset(c, mark);                                 /* the arena back, the constants cached since dropped */
    c->st = CASIM_OK;
    u = ib_canon(c, t);
    if (c->st == CASIM_OK && !ib_typed_ok(c, t, u, var) && c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
    mark = c->used;
    if (c->st == CASIM_OK) tn_integ(c, u, var);         /* CAS 042 takes the term alone, or the whole is refused now */
    if (c->st != CASIM_OK) return;
    irs_reset(c, mark);
    if (sign < 0) u = neg(c, u);
    *g = *g == SPARE ? u : add2(c, *g, u);
}

/* CAS 042's form refused the whole: a chain of + and - as integ walks it, from the arena as the parse left it (mark),
   each term by the table, the terms it refuses together by CAS 042's form (so that part takes the room and the form it
   takes alone); not a sum, the refusal stands. A term neither answers refuses the whole; every term answering alone,
   the sum answers */
static __attribute__((noinline)) ref ds_integ(ctx *c, ref r, int var, size_t mark)
{
    int m = 0, sign = 1;
    bool room = false;
    ref y = r, acc = SPARE, g = SPARE, G;
    while (nd(c, y)->kind == K_GROUP || nd(c, y)->kind == K_NEG) {
        if (nd(c, y)->kind == K_NEG) sign = -sign;
        y = nd(c, y)->a;
    }
    r = y;
    if (c->st != CASIM_NOT_INTEGRABLE || (nd(c, r)->kind != K_BADD && nd(c, r)->kind != K_BSUB)) return SPARE;
    irs_reset(c, mark);
    c->st = CASIM_OK;
    while (nd(c, y)->kind == K_BADD || nd(c, y)->kind == K_BSUB) m++, y = nd(c, y)->a;
    for (int i = m; i >= 0 && c->st == CASIM_OK; i--) {
        ref z = r;
        size_t at = c->used;
        for (int j = 0; j < i; j++) z = nd(c, z)->a;
        ds_term(c, i == m ? z : nd(c, z)->b, var, i == m ? sign : nd(c, z)->kind == K_BSUB ? -sign : sign, &acc, &g);
        if (c->st == CASIM_NO_ROOM) irs_reset(c, at), c->st = CASIM_OK, room = true;    /* a later term may refuse */
    }
    if (c->st == CASIM_OK && room) c->st = CASIM_NO_ROOM;
    if (c->st != CASIM_OK) return SPARE;
    if (g == SPARE || is_k(c, g, 0, 1)) return acc == SPARE ? small(c, C_0) : acc;     /* CAS 042's terms cancel: 0 */
    G = tn_integ(c, g, var);
    if (c->st == CASIM_OK && !ib_letters_kept(c, G, var, g)) c->st = CASIM_NOT_INTEGRABLE;
    return c->st != CASIM_OK ? SPARE : acc == SPARE ? G : add2(c, acc, G);
}

/* ---- CAS 044: definite integrals of polynomials in SIN and COS (work/044-trig-definite-integrals.md) ----
   do_defint's twin with CAS 042's checked antiderivative: the bounds, the interval check, CAS 035's typed domain and
   F(hi) - F(lo) by check_rewrite's substitution, CAS 008's exact values applying, all as do_defint does them */
static __attribute__((noinline)) casim_status do_dtrig(const char *eqn, int var, const char *lo, const char *hi, int angle,
                                                        char *out, size_t cap, void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE, F = SPARE, f, a, b;
    bound ba, bb;
    int chars = 0, iv;
    size_t ocap = cap < SLOT ? cap : SLOT;
    if (cap) out[0] = '\0';
    if (!eqn || !lo || !hi) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    c.var = var;
    c.sub_var = -1;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;         /* an equation */
    if (c.st == CASIM_OK) {                                             /* CAS 042's F, as integrate makes it */
        size_t mark = c.used;
        ref t = ib_canon(&c, n);
        if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;
        if (c.st == CASIM_OK) F = tn_integ(&c, t, var);
        if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t))     /* CAS 017's other letters */
            c.st = CASIM_NOT_INTEGRABLE;
        if (c.st == CASIM_NOT_INTEGRABLE) F = ds_integ(&c, n, var, mark);       /* CAS 046: a sum, term by term */
    }
    if (c.st != CASIM_OK) return finish(&c, F, out, ocap);
    f = canon(&c, n);                                                   /* the integrand, for the interval check */
    for (const char *p = eqn; *p; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    a = read_bound(&c, lo, chars + 1, &ba.v);
    for (const char *p = lo; *p && c.st == CASIM_OK; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    b = c.st == CASIM_OK ? read_bound(&c, hi, chars + 2, &bb.v) : SPARE;
    c.s = eqn;
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    ba.q = is_num(&c, a) ? val(&c, a) : NULL, bb.q = is_num(&c, b) ? val(&c, b) : NULL;
    iv = abn_cmp(&ba.v, &bb.v) <= 0 ? interval_walk(&c, f, var, &ba, &bb)
                                        : interval_walk(&c, f, var, &bb, &ba);
    if (iv == IV_OK && c.st == CASIM_OK)                               /* CAS 035: the typed integrand */
        iv = abn_cmp(&ba.v, &bb.v) <= 0 ? td_defint(&c, var, &ba, &bb)
                                         : td_defint(&c, var, &bb, &ba);      /* CAS 035's, in CAS 044's twin */
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    if ((iv & 255) != IV_OK) return c.st = (iv & 255) == IV_LETTER ? CASIM_BAD_ARG : CASIM_IMPROPER, finish(&c, SPARE, out, ocap);
    c.sub_var = var;
    c.sub_val = b;
    b = check_rewrite(&c, F);                                           /* F(hi), CAS 044 */
    c.sub_val = a;
    a = check_rewrite(&c, F);                                           /* F(lo), CAS 044 */
    c.sub_val = 0, c.sub_var = -1;
    b = add2(&c, b, (neg(&c, a)));                                      /* CAS 044 */
    if (iv >> 8 && c.st == CASIM_OK) b = ib_canon(&c, b), td_defint_gate(&c, b, (ref)(iv >> 8), var);    /* CAS 035 */
    return finish(&c, b, out, ocap);
}

/* CAS 044: the table's defint, then where it refuses NOT_INTEGRABLE, CAS 042's form; out of line, so casim_defint
   keeps its one call (in defint_ itself it moved casim_defint 80 -> 96) */
static __attribute__((noinline)) casim_status dt_defint(const char *eqn, int var, const char *lo, const char *hi, int angle,
                                                         char *out, size_t cap, void *arena, size_t arena_cap, bool rtl)
{
    casim_status st = do_defint(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, rtl);
    return st == CASIM_NOT_INTEGRABLE ? do_dtrig(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, rtl) : st;
}

static casim_status defint_(const char *eqn, int var, const char *lo, const char *hi, int model, int angle, char *out,
                            size_t cap, void *arena, size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model)) return CASIM_BAD_ARG;
    return dt_defint(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
}

casim_status casim_defint(const char *eqn, int var, const char *lo, const char *hi, int model, int angle, char *out,
                          size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(defint_(eqn, var, lo, hi, model, angle, out, cap, arena, arena_cap), out, cap);
}

/* ---- factor (unit CAS 007) ----
   The polynomial as typed (CAS 005's walk), cleared to a primitive integer f, its roots at 0 taken out. Repeated
   factors are found from the clusters' centroids and taken out by exact division; then each of them, and what is
   left, is split into irreducible factors or proven irreducible by a complete search (rule 5a, abacus #5192):
   its roots enclosed in disks, every conjugation-closed subset of size 1..n/2 and every positive d | lc tried
   with exact interval bounds. What the search cannot decide is printed whole, with CASIM_PARTIAL. */

#define FACTOR_BUDGET 80000L            /* divisor checks in one call: a count, so host and S3 agree (rule 5a said 150,000;
                                           at 4.3 us a check on the S3 that ran 1.13 s, so 80,000 keeps it under 1 s) */

typedef struct {
    ipoly p;
    int mult;
    bool proven;
} fitem;

/* The search's work, in the arena (off the stack). */
typedef struct {
    union {
        struct {                            /* the search */
            double rho[SOLVE_DEG];          /* the disks' radii */
            double az[SOLVE_DEG], bz[SOLVE_DEG];    /* |z| and |z| + rho */
            int pair[SOLVE_DEG];            /* each root's conjugate */
        };
        struct {                            /* the finder */
            double cr[SOLVE_DEG], ci[SOLVE_DEG];    /* the centroids */
            int cm[SOLVE_DEG];              /* and their multiplicities */
        };
    };
    double er[SOLVE_DEG + 1], ei[SOLVE_DEG + 1], ea[SOLVE_DEG + 1], eb[SOLVE_DEG + 1];
    int64_t co[SOLVE_DEG + 1];              /* a candidate's rounded coefficients */
} fwork;

/* h / g exactly into q (g's leading coefficient positive); false when it does not divide or a step overflows. */
static bool div_poly(const ipoly *h, const ipoly *g, ipoly *q)
{
    ipoly r = *h;
    int n = h->n, k = g->n;
    if (k < 1 || n < k || g->a[k] == 0) return false;
    q->n = n - k;
    for (int i = n; i >= k; i--) {
        int64_t qc, t;
        if (r.a[i] % g->a[k]) return false;
        qc = r.a[i] / g->a[k];
        q->a[i - k] = qc;
        for (int j = 0; j <= k; j++)
            if (__builtin_mul_overflow(qc, g->a[j], &t) || __builtin_sub_overflow(r.a[i - k + j], t, &r.a[i - k + j]))
                return false;
    }
    for (int i = 0; i < k; i++)
        if (r.a[i] != 0) return false;
    return true;
}

/* a *= b exactly; false past degree 12 or on overflow */
static __attribute__((noinline)) bool ipmul(ipoly *a, const ipoly *b)
{
    ipoly r = {a->n + b->n, {0}};
    if (r.n > SOLVE_DEG) return false;
    for (int i = 0; i <= a->n; i++)
        for (int j = 0; j <= b->n; j++) {
            int64_t t;
            if (__builtin_mul_overflow(a->a[i], b->a[j], &t) || __builtin_add_overflow(r.a[i + j], t, &r.a[i + j])) return false;
        }
    *a = r;
    return true;
}

static double cmod(double re, double im)
{
    return __builtin_sqrt(re * re + im * im);
}

/* h(z) and h'(z) by Horner (complex), and the running-error bound's magnitude sum |a_k||z|^k. */
static __attribute__((noinline)) void horner(const ipoly *h, double zr, double zi, double *pr, double *pi, double *dr, double *di, double *mag)
{
    double az = cmod(zr, zi), zk = 1;
    *pr = *pi = *dr = *di = 0, *mag = 0;
    for (int k = h->n; k >= 0; k--) {
        double t;
        t = *dr * zr - *di * zi + *pr, *di = *dr * zi + *di * zr + *pi, *dr = t;
        t = *pr * zr - *pi * zi + (double)h->a[k], *pi = *pr * zi + *pi * zr, *pr = t;
    }
    for (int k = 0; k <= h->n; k++) *mag += __builtin_fabs((double)h->a[k]) * zk, zk *= az;
}

/* The roots' inclusion disks: Weierstrass corrections W_i = h(z_i) / (lc prod_{j != i} (z_i - z_j)), radius
   n |W_i|, |h(z_i)| inflated by Horner's running-error bound 4(n+2) u sum|a_k||z_i|^k and the radius by 1.01
   for the denominator's rounding. The inclusion theorem: the disks' union holds every root, and a component of
   m disks holds m roots (D. Braess and K. P. Hadeler, "Simultaneous Inclusion of the Zeros of a Polynomial",
   Numerische Mathematik 21 (1973), 161-165; abacus checked the record but could not read the paper, and the
   constant n|W_i| is from casim's memory and the papers citing it, not verified against the text). A second
   argument for the constant, by casim's fresh-eyes reviewer (abacus #5199: keep both): the matrix
   diag(z) - W 1^T has characteristic polynomial h/lc, and its Gerschgorin disks lie within |x - z_i| <= n|W_i|.
   So pairwise disjoint disks hold one root each; false when two meet. */
static __attribute__((noinline)) bool incl_disks(const ipoly *h, const solve_ws *s, double *rho)
{
    int n = h->n;
    for (int i = 0; i < n; i++) {
        double pr, pi, dr, di, mag, denr = 1, deni = 0;
        horner(h, s->re[i], s->im[i], &pr, &pi, &dr, &di, &mag);
        for (int j = 0; j < n; j++)
            if (j != i) {
                double ar = s->re[i] - s->re[j], ai = s->im[i] - s->im[j], t = denr * ar - deni * ai;
                deni = denr * ai + deni * ar, denr = t;
            }
        if (denr == 0 && deni == 0) return false;
        rho[i] = n * (cmod(pr, pi) + 4.0 * (n + 2) * 1.2e-16 * mag) / (__builtin_fabs((double)h->a[n]) * cmod(denr, deni));
        rho[i] = rho[i] * 1.01 + 1e-300;
        if (!(rho[i] < 1e300)) return false;            /* a NaN or infinite radius proves nothing */
    }
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (!(cmod(s->re[i] - s->re[j], s->im[i] - s->im[j]) > rho[i] + rho[j])) return false;  /* NaN: meets */
    return true;
}

/* Each root's conjugate: itself when no other disk meets the mirror of its disk (the conjugate root lies in the
   mirror and in some disk: then in its own, which holds one root, so the root is real); else the one other disk
   that meets the mirror. False when that is not unique or not mutual. */
static __attribute__((noinline)) bool conj_pairs(const ipoly *h, const solve_ws *s, const double *rho, int *pair)
{
    int n = h->n;
    for (int i = 0; i < n; i++) {
        int found = -1, count = 0;
        for (int j = 0; j < n; j++)
            if (j != i && cmod(s->re[j] - s->re[i], s->im[j] + s->im[i]) <= rho[i] + rho[j]) found = j, count++;
        if (count == 0) pair[i] = i;
        else if (count == 1 && cmod(0, 2 * s->im[i]) > 2 * rho[i]) pair[i] = found;
        else return false;
    }
    for (int i = 0; i < n; i++)
        if (pair[pair[i]] != i) return false;
    return true;
}

/* e_1..e_k of the points in mask m (k its size), complex, into w->er, w->ei; with bounds (the search), the
   bound E_j = e_j(|z|+rho) - e_j(|z|) + 1E-13 e_j(|z|+rho) on each one's error into w->ea. */
static __attribute__((noinline)) int esym(const double *re, const double *im, int n, unsigned m, bool bounds, fwork *w)
{
    int k = 0;
    for (int j = 0; j <= SOLVE_DEG; j++) w->er[j] = w->ea[j] = w->eb[j] = j == 0, w->ei[j] = 0;
    for (int i = 0; i < n; i++)
        if (m >> i & 1) {
            k++;
            for (int j = k; j >= 1; j--) {
                double tr = w->er[j - 1] * re[i] - w->ei[j - 1] * im[i], ti = w->er[j - 1] * im[i] + w->ei[j - 1] * re[i];
                w->er[j] += tr, w->ei[j] += ti;
                if (bounds) w->ea[j] += w->ea[j - 1] * w->az[i], w->eb[j] += w->eb[j - 1] * w->bz[i];
            }
        }
    for (int j = 1; j <= k && bounds; j++) w->ea[j] = (w->eb[j] - w->ea[j]) + 1e-13 * w->eb[j];
    return k;
}

/* The complete search on a square-free h (degree n >= 2): 1 with a factor g of degree 1..n/2 and h / g in q
   (g the first found in ascending size: irreducible; the roots left in s are q's), 0 when none exists (proven:
   h is irreducible), -1 when it cannot be proven (disks meet, a conjugate is not unique, an interval is 0.5 or
   wider, or the budget ran out). fresh: s does not yet hold h's roots. */
static __attribute__((noinline)) int factor_search(const ipoly *h, solve_ws *s, fwork *w, int32_t *dq, long *budget, bool fresh,
                                                   ipoly *g, ipoly *q)
{
    int n = h->n, nd, unproven = 0, u0, u1;
    double a0 = __builtin_fabs((double)h->a[0]), lo, hi, dmin, dmax;
    if (fresh) aberth(h, s);
    for (int i = 0; i < n; i++)
        for (int it = 0; it < 4; it++) {
            double pr, pi, dr, di, mag, den;
            horner(h, s->re[i], s->im[i], &pr, &pi, &dr, &di, &mag);
            den = dr * dr + di * di;
            if (den == 0) break;
            s->re[i] -= (pr * dr + pi * di) / den, s->im[i] -= (pi * dr - pr * di) / den;
        }
    if (!incl_disks(h, s, w->rho) || !conj_pairs(h, s, w->rho, w->pair)) return -1;
    for (int i = 0; i < n; i++) w->az[i] = cmod(s->re[i], s->im[i]), w->bz[i] = w->az[i] + w->rho[i];
    nd = divisors_of(h->a[n], dq, SOLVE_DIVS);
    for (int i = 1; i < nd; i++) {
        int32_t t = dq[i];
        int j = i;
        for (; j > 0 && dq[j - 1] > t; j--) dq[j] = dq[j - 1];
        dq[j] = t;
    }
    for (int k = 1; k <= n / 2; k++) {
        for (unsigned m = 1; m < (1u << n); m++) {
            bool closed = true;
            if (__builtin_popcount(m) != k) continue;
            for (int i = 0; i < n && closed; i++)
                if (m >> i & 1) closed = (m >> w->pair[i] & 1) != 0;
            if (!closed) continue;
            /* the constant term: d e_k is a nonzero integer dividing a_0, so 1 <= d |e_k| <= |a_0|, and |e_k| lies
               between the products of |z| - rho and of |z| + rho: only the divisors in that window (dq ascending) */
            lo = hi = 1;
            for (int i = 0; i < n; i++)
                if (m >> i & 1) lo *= w->az[i] > w->rho[i] ? w->az[i] - w->rho[i] : 0, hi *= w->bz[i];
            dmin = (1 - 1e-9) / hi, dmax = lo > 0 ? a0 * (1 + 1e-9) / lo : 1e300;
            for (u0 = 0, u1 = nd; u0 < u1;) {
                int mid = (u0 + u1) / 2;
                if (dq[mid] < dmin) u0 = mid + 1;
                else u1 = mid;
            }
            if (u0 >= nd || dq[u0] > dmax) continue;
            esym(s->re, s->im, n, m, true, w);
            for (int u = u0; u < nd && dq[u] <= dmax; u++) {
                double d = dq[u];
                bool reject = false, wide = false;
                if (--*budget < 0) return -1;
                for (int j = 1; j <= k && !reject; j++) {
                    /* d e_j lies within d E_j of the computed value, E_j = e_j(|z|+rho) - e_j(|z|) + 1E-13 e_j(|z|+rho):
                       no integer there rejects; a half-width under 0.25 holds at most one */
                    double v = d * w->er[j], e = d * w->ea[j];
                    if (!(e < 0.25) || !round64(v, &w->co[j])) wide = true;   /* unproven (NaN too), unless another rejects */
                    else if (__builtin_fabs(v - (double)w->co[j]) > e || __builtin_fabs(d * w->ei[j]) > e) reject = true;
                }
                if (reject) continue;
                if (wide) {
                    unproven = 1;
                    continue;
                }
                g->n = k, g->a[k] = dq[u];
                for (int j = 1; j <= k; j++) g->a[k - j] = j % 2 ? -w->co[j] : w->co[j];
                if (g->a[0] != 0 && h->a[0] % g->a[0] == 0 && div_poly(h, g, q)) {
                    int t = 0;
                    for (int i = 0; i < n; i++)
                        if (!(m >> i & 1)) s->re[t] = s->re[i], s->im[t] = s->im[i], t++;
                    return 1;
                }
            }
        }
        if (unproven) return -1;
    }
    return 0;
}

/* Repeated factors (abacus: (X^3-2)^2): an m-fold root's approximations ring it, so the clusters' centroids
   (solve's, at its three radii, the tightest first) stand for the distinct roots. A subset of centroids of one
   multiplicity, with d | lc and its coefficients rounded, is a candidate, taken out of h as often as it divides.
   A finder, not a proof: what it finds is split or proven by the search like any other factor. */
static __attribute__((noinline)) void repeated_factors(ipoly *h, solve_ws *s, fwork *w, int32_t *dq, fitem *it, int *ni)
{
    bool fresh = false;
    for (int pass = 0; pass < 3 && h->n >= 2; pass++) {
        int grp[SOLVE_DEG], nc = 0, nd;
        if (!fresh) aberth(h, s), fresh = true;
        for (int i = 0; i < h->n; i++) grp[i] = -1;
        for (int i = 0; i < h->n; i++) {
            int m;
            if (grp[i] >= 0) continue;
            m = centroid(h, s, i, grp, RADIUS2[pass], &w->cr[nc], &w->ci[nc]);
            if (m > 1) w->cm[nc++] = m;
        }
        nd = divisors_of(h->a[h->n], dq, SOLVE_DIVS);
        for (unsigned msk = 1; msk < (1u << nc) && fresh; msk++) {
            int k, mult = 0;
            bool one = true;
            for (int i = 0; i < nc; i++)
                if (msk >> i & 1) one = one && (mult == 0 || w->cm[i] == mult), mult = w->cm[i];
            if (!one) continue;
            k = esym(w->cr, w->ci, nc, msk, false, w);
            for (int u = 0; u < nd; u++) {
                ipoly g, q;
                int times = 0;
                bool fits = true;
                g.n = k, g.a[k] = dq[u];
                for (int j = 1; j <= k && fits; j++) {
                    double v = (double)dq[u] * w->er[j];
                    fits = __builtin_fabs((double)dq[u] * w->ei[j]) <= 1e-3 * (1 + __builtin_fabs(v)) && round64(v, &g.a[k - j]);
                    if (j % 2) g.a[k - j] = -g.a[k - j];
                }
                if (!fits || g.a[0] == 0) continue;
                while (h->n >= k && div_poly(h, &g, &q)) *h = q, times++;
                if (times && *ni <= SOLVE_DEG) {
                    it[(*ni)++] = (fitem){g, times, false};
                    fresh = false;              /* h changed: its roots again, from the tightest radius */
                    break;
                }
            }
        }
        if (!fresh) pass = -1;
    }
}

/* The factor's canonical tree, for ordering and printing. */
static __attribute__((noinline)) ref ipoly_tree(ctx *c, const ipoly *p, int var)
{
    rat r[SOLVE_DEG + 1];
    for (int k = 0; k <= SOLVE_DEG; k++) rat_int(&r[k], 0);
    for (int k = 0; k <= p->n; k++) rat_make(&r[k], p->a[k], 1);
    return poly_tree(c, r, var);
}

/* content p/q as text, never a decimal: part 1 its p, 2 its ÷q (none for q = 1), 3 both (an integer or the
   example's 1÷2) */
static __attribute__((noinline)) void put_content(out_t *w, const rat *v, int part)
{
    if (part & 1) put_int(w, v->p);
    if ((part & 2) && v->q != 1) puts_(w, DIVIDE), put_int(w, v->q);
}

/* Item i split by the search into irreducible factors, its first piece in its place and the rest appended: 0
   all proven, 1 the last piece left whole (unproven), 2 no room for the pieces. */
static __attribute__((noinline)) int split(fitem *it, int i, int *ni, solve_ws *s, fwork *w, int32_t *dq, long *budget)
{
    ipoly h = it[i].p, g, q;
    int slot = i, r;
    bool fresh = true;
    for (;;) {
        r = h.n >= 2 ? factor_search(&h, s, w, dq, budget, fresh, &g, &q) : 0;
        if (slot < 0) {
            if (*ni > SOLVE_DEG) return 2;
            slot = (*ni)++, it[slot].mult = it[i].mult;
        }
        it[slot].p = r == 1 ? g : h, it[slot].proven = r >= 0;
        if (r != 1) return r < 0;
        slot = -1, h = q, fresh = false;
    }
}

/* Rule 4: the text, read back (in its own arena), is the input's polynomial co exactly. */
static __attribute__((noinline)) bool read_back(const char *text, int var, const rat *co, void *arena, size_t arena_cap)
{
    ctx r;
    ref rn;
    rat back[SOLVE_DEG + 1];
    bool same;
    start(&r, text, CASIM_RAD, arena, arena_cap);
    r.opaque = true;
    rn = parse(&r);
    if (r.st == CASIM_OK) pw(&r, rn, var, back);
    same = r.st == CASIM_OK;
    for (int k = 0; k <= SOLVE_DEG && same; k++) same = rat_cmp(&back[k], &co[k]) == 0;
    return same;
}

static __attribute__((noinline)) casim_status do_factor(const char *eqn, int var, int angle, char *out, size_t cap,
                                                         void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE, cr, ws, wr, dqr, itr;
    size_t ocap = cap < SLOT ? cap : SLOT, mark0, mark;
    out_t o = {out, ocap, 0, false};
    ipoly f;
    rat *co, content, inv;
    fitem *it;
    solve_ws *s;
    fwork *w;
    int32_t *dq;
    int ni = 0, n0, zero = 0, items = 0;
    bool partial = false;
    long budget = FACTOR_BUDGET;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    /* the arena: the coefficients, then the work areas, then the input's tree, dropped after the walk */
    cr = grab(&c, (SOLVE_DEG + 1) * sizeof(rat));
    mark0 = c.used;
    ws = grab(&c, sizeof(solve_ws));
    wr = grab(&c, sizeof(fwork));
    dqr = grab(&c, SOLVE_DIVS * sizeof(int32_t));
    itr = grab(&c, (SOLVE_DEG + 1) * sizeof(fitem));   /* distinct factors: their degrees sum to <= 12 */
    mark = c.used;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;
    if (c.st != CASIM_OK || cap == 0) return finish(&c, n, out, ocap);
    co = (rat *)(void *)nd(&c, cr);
    pw(&c, n, var, co);
    pw_refused(&c, n, var);
    if (c.st != CASIM_OK || !clear(&c, co, &f)) return finish(&c, SPARE, out, ocap);
    c.used = mark;
    if (f.n <= 0) {
        put_content(&o, &co[0], 3);     /* a constant: itself */
        if (o.full) c.st = CASIM_TOO_LONG;
        return c.st == CASIM_OK ? CASIM_OK : finish(&c, SPARE, out, ocap);
    }
    if (!rat_make(&inv, 1, f.a[f.n]) || !rat_mul(&content, &co[f.n], &inv)) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
    s = (solve_ws *)(void *)nd(&c, ws);
    w = (fwork *)(void *)nd(&c, wr);
    dq = (int32_t *)(void *)nd(&c, dqr);
    it = (fitem *)(void *)nd(&c, itr);
    while (f.a[0] == 0) {
        memmove(f.a, f.a + 1, (size_t)f.n * sizeof f.a[0]);
        f.n--, zero++;
    }
    if (zero) it[ni++] = (fitem){{1, {0, 1}}, zero, true};
    repeated_factors(&f, s, w, dq, it, &ni);
    /* a factor the finder took out may itself be a power (a 9-fold root's ring split in two clusters gives
       (X+2)^2 four times, abacus #5203): the finder again on each, multiplicities multiplied */
    for (int j = zero ? 1 : 0; j < ni; j++) {
        int k0 = ni;
        repeated_factors(&it[j].p, s, w, dq, it, &ni);
        for (int t = k0; t < ni; t++) it[t].mult *= it[j].mult;
        if (it[j].p.n == 0) it[j].mult = 0, it[j].proven = true;     /* all of it taken out */
    }
    if (f.n >= 1) it[ni++] = (fitem){f, 1, false};
    /* each unproven item split by the search into irreducible factors (its first piece in its place, the rest
       after), or left whole when the search cannot decide */
    n0 = ni;
    for (int i = 0; i < n0; i++) {
        int r = it[i].proven ? 0 : split(it, i, &ni, s, w, dq, &budget);
        if (r == 2) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
        partial = partial || r == 1;
    }
    if (partial) {
        /* PARTIAL leaves one factor whole (rule 5's contract): the unproven ones multiplied back into it */
        int w0 = -1;
        for (int i = 0; i < ni; i++) {
            ipoly base = it[i].p;
            if (it[i].proven) continue;
            if (w0 < 0) w0 = i;
            for (int m = (w0 == i); m < it[i].mult; m++)
                if (!ipmul(&it[w0].p, &base)) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
            if (w0 != i) it[i].mult = 0;
        }
        it[w0].mult = 1;
    }
    {
        /* equal factors merged; then ascending degree, ties in 002's order of the canonical factor */
        ref tl = grab(&c, (size_t)ni * sizeof(ref));
        if (!tl) return finish(&c, SPARE, out, ocap);
        for (int i = 0; i < ni; i++)
            for (int j = i + 1; j < ni; j++)
                if (it[i].mult && it[j].mult && it[i].p.n == it[j].p.n &&
                    memcmp(it[i].p.a, it[j].p.a, (size_t)(it[i].p.n + 1) * sizeof(int64_t)) == 0)
                    it[i].mult += it[j].mult, it[j].mult = 0;
        for (int i = 0; i < ni; i++)
            if (it[i].mult) it[items] = it[i], list(&c, tl)[items++] = ipoly_tree(&c, &it[i].p, var);
        for (int i = 1; i < items; i++) {
            fitem t = it[i];
            ref tt = list(&c, tl)[i];
            int j = i;
            while (j > 0 && (it[j - 1].p.n > t.p.n || (it[j - 1].p.n == t.p.n && cmp(&c, list(&c, tl)[j - 1], tt) > 0))) {
                it[j] = it[j - 1], list(&c, tl)[j] = list(&c, tl)[j - 1];
                j--;
            }
            it[j] = t, list(&c, tl)[j] = tt;
        }
        /* a content p÷q prints as rule 1's k×u÷d (CAS 019, abacus #8758): p before the factors, ÷q after them;
           →DEC keeps CAS 007's p÷q×u */
        bool kud = content.q != 1 && !(c.nm & NM_DEC);
        if (kud ? content.p != 1 : !rat_is(&content, 1, 1)) put_content(&o, &content, kud ? 1 : 3);
        for (int i = 0; i < items; i++) {
            ref t = list(&c, tl)[i];
            bool paren = nd(&c, t)->kind == K_ADD && (items > 1 || it[i].mult > 1 || o.n > 0 || kud);
            if (o.n > 0) puts_(&o, TIMES);
            if (paren) puts_(&o, "(");
            print(&c, &o, t);
            if (paren) puts_(&o, ")");
            if (it[i].mult > 1) puts_(&o, "^"), put_int(&o, it[i].mult);
        }
        if (kud) put_content(&o, &content, 2);
    }
    if (o.full) c.st = CASIM_TOO_LONG;
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    if (!read_back(out, var, co, c.mem + mark0, c.cap - mark0)) {   /* everything after the coefficients is done with */
        out[0] = '\0';
        return CASIM_NO_ROOM;           /* never printed unverified (a defect if it happens; the arena if it is short) */
    }
    return partial ? CASIM_PARTIAL : CASIM_OK;
}

/* ---- the API: CAS 007 ---- */

static __attribute__((noinline)) casim_status factor_(const char *eqn, int var, int model, int angle,
                            char *out, size_t cap, void *arena, size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model)) return CASIM_BAD_ARG;
    return do_factor(eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
}

casim_status casim_factor(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                          size_t arena_cap)
{
    return unpoint(factor_(eqn, var, model, angle, out, cap, arena, arena_cap), out, cap);
}

/* ---- polynomial division, GCD and cancelling over Q (unit CAS 010) ---- */

/* the gcd's mod-p polynomials and its reconstruction, in the arena (rule 7: off the stack) */
typedef struct {
    uint32_t a[SOLVE_DEG + 1], b[SOLVE_DEG + 1], h[SOLVE_DEG + 1];
    int64_t acc[SOLVE_DEG + 1];
    ipoly cand, q;                      /* the candidate and its cofactor */
} gcdwork;

/* the operations' polynomials, in the arena too: f and g cleared, the gcd, the reduced quotient's two sides and its
   check, and the removed values' search (the gcd's work area is solve's then, the gcd being done) */
typedef struct {
    ipoly fi, gi, gd, nr, dr, back, h, rest;
    rat roots[SOLVE_DEG + 1];
    rat kf, kg, k, inv, d;              /* the contents and the reduced quotient's constant */
} polywork;

/* The primes, largest 31-bit first. A test build (tests/gcdprimes_check.c) swaps in small ones to reach the paths the
   real primes never need: an unlucky prime, a candidate that fails, a reconstruction that wraps. */
#ifndef CASIM_GCD_PRIMES
#define CASIM_GCD_PRIMES 2147483629u, 2147483587u, 2147483579u, 2147483563u, 2147483549u, 2147483543u, 2147483497u, 2147483489u
#endif
static const uint32_t GCD_PRIMES[] = {CASIM_GCD_PRIMES};

static __attribute__((noinline)) uint32_t inv_mod(uint32_t a, uint32_t p)
{
    int64_t t = 0, nt = 1, r = p, nr = a;
    while (nr) {
        int64_t q = r / nr, x = t - q * nt;
        t = nt, nt = x, x = r - q * nr, r = nr, nr = x;
    }
    return (uint32_t)(t < 0 ? t + p : t);
}

/* f mod p into m; its degree (-1: 0) */
static int to_modp(const ipoly *f, uint32_t p, uint32_t *m)
{
    int n = f->n;
    for (int i = 0; i <= n; i++) {
        int64_t v = f->a[i] % (int64_t)p;
        m[i] = (uint32_t)(v < 0 ? v + p : v);
    }
    while (n >= 0 && m[n] == 0) n--;
    return n;
}

/* the monic gcd of w->a (degree na) and w->b (nb) mod p, into w->h; its degree */
static int gcd_modp(gcdwork *w, int na, int nb, uint32_t p)
{
    uint32_t *a = w->a, *b = w->b, *t;
    while (nb >= 0) {
        uint32_t il = inv_mod(b[nb], p);
        while (na >= nb) {
            uint32_t q = (uint32_t)((uint64_t)a[na] * il % p);
            int s = na - nb;
            for (int j = 0; j <= nb; j++) a[s + j] = (uint32_t)((a[s + j] + p - (uint64_t)q * b[j] % p) % p);
            while (na >= 0 && a[na] == 0) na--;
        }
        t = a, a = b, b = t;
        { int x = na; na = nb, nb = x; }
    }
    if (na >= 0) {
        uint32_t il = inv_mod(a[na], p);
        for (int i = 0; i <= na; i++) w->h[i] = (uint32_t)((uint64_t)a[i] * il % p);
    }
    return na;
}

/* gcd of f and g, primitive integer polynomials of degree >= 1 with positive leading coefficients (rule 3) */
static __attribute__((noinline, cold)) bool int_gcd(const ipoly *f, const ipoly *g, gcdwork *w, ipoly *out)
{
    int64_t gam = gcd64(f->a[f->n], g->a[g->n]), M = 1;
    int best = SOLVE_DEG + 1;
    bool have = false;
    for (int pi = 0; pi < (int)(sizeof GCD_PRIMES / sizeof GCD_PRIMES[0]); pi++) {
        uint32_t p = GCD_PRIMES[pi], gp;
        int nh;
        ipoly *cand = &w->cand, *q = &w->q;
        int64_t ct = 0;
        if (f->a[f->n] % (int64_t)p == 0 || g->a[g->n] % (int64_t)p == 0) continue;
        nh = gcd_modp(w, to_modp(f, p, w->a), to_modp(g, p, w->b), p);
        if (nh > best) continue;                        /* an unlucky prime: its gcd's degree is too large */
        if (nh < best) best = nh, have = false;         /* a smaller degree: start the reconstruction again */
        if (best == 0) return out->n = 0, out->a[0] = 1, true;
        gp = (uint32_t)(((gam % (int64_t)p) + p) % p);
        for (int i = 0; i <= best; i++) w->h[i] = (uint32_t)((uint64_t)w->h[i] * gp % p);     /* its lc is gam */
        if (!have) {
            for (int i = 0; i <= best; i++) w->acc[i] = w->h[i] > p / 2 ? (int64_t)w->h[i] - p : (int64_t)w->h[i];
            M = p, have = true;
        } else {
            /* Garner: acc + M × ((h - acc) / M mod p), symmetric, every step overflow-checked */
            uint32_t iM = inv_mod((uint32_t)(M % (int64_t)p), p);
            int64_t nM;
            if (__builtin_mul_overflow(M, (int64_t)p, &nM)) return false;
            for (int i = 0; i <= best; i++) {
                int64_t am = w->acc[i] % (int64_t)p, ds, t;
                uint64_t d;
                if (am < 0) am += p;
                d = ((uint64_t)w->h[i] + p - (uint64_t)am) % p * iM % p;
                ds = d > p / 2 ? (int64_t)d - p : (int64_t)d;
                if (__builtin_mul_overflow(M, ds, &t) || __builtin_add_overflow(w->acc[i], t, &w->acc[i])) return false;
            }
            M = nM;
        }
        cand->n = best;
        for (int i = 0; i <= best; i++) cand->a[i] = w->acc[i], ct = gcd64(ct, w->acc[i]);
        if (ct == 0) continue;
        for (int i = 0; i <= best; i++) cand->a[i] /= cand->a[best] < 0 ? -ct : ct;
        /* Rule 3's proof: the candidate is accepted only if it divides both f and g exactly. Then it divides their
           true gcd, so its degree is at most the gcd's; and the gcd's degree is at most every modular degree (a gcd
           over Z reduces mod p to a divisor of the gcd mod p), so at most best, which is the candidate's. The degrees
           are equal, and a divisor of the gcd of the same degree, primitive with a positive lc, is the gcd. */
        if (div_poly(f, cand, q) && div_poly(g, cand, q)) return *out = *cand, true;
    }
    return false;                                       /* NO_ROOM: never an unproven gcd */
}

/* a polynomial text read by CAS 005's walk into co: the first (eqn) as parsed already, or the second (repl) parsed here
   as subst parses its replacement, its SYNTAX offset counted after eqn */
static ref read_second(ctx *c, const char *eqn, const char *repl, bool repl_rtl, bool rtl)
{
    ref r;
    int chars = 0;
    for (const char *p = eqn; *p; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    c->s2 = repl, c->s = repl, c->no_eq = true, c->rtl = repl_rtl;
    r = parse(c);
    c->rtl = rtl, c->s = eqn;
    if (c->st == CASIM_SYNTAX) c->errpos += chars + 1;
    return r;
}

/* a polynomial's degree, -1 for 0 (pdeg says 0 for both 0 and a constant) */
static int rdeg(const rat *p)
{
    int d = pdeg(p);
    return d == 0 && p[0].p == 0 ? -1 : d;
}

/* p × k for every coefficient */
static bool rat_scale(rat *p, const rat *k)
{
    for (int i = 0; i <= SOLVE_DEG; i++)
        if (p[i].p != 0 && !rat_mul(&p[i], &p[i], k)) return false;
    return true;
}

/* f = q g + r over Q; false on an int64 overflow. Checked: q g + r is f exactly, deg r < deg g (rule 5) */
static __attribute__((noinline)) bool pdiv_q(const rat *f, const rat *g, rat *q, rat *r, rat *s)
{
    int nf = rdeg(f), ng = rdeg(g);
    rat inv, t;
    pzero(q);
    for (int k = 0; k <= SOLVE_DEG; k++) r[k] = f[k];
    if (!rat_make(&inv, g[ng].q, g[ng].p)) return false;
    for (int i = nf; i >= ng; i--) {
        if (!rat_mul(&q[i - ng], &r[i], &inv)) return false;
        for (int j = 0; j <= ng; j++) {
            if (!rat_mul(&t, &q[i - ng], &g[j])) return false;
            t.p = -t.p;
            if (!rat_add(&r[i - ng + j], &r[i - ng + j], &t)) return false;
        }
    }
    if (rdeg(r) >= ng) return false;
    /* the check: s = q g + r, which must be f */
    for (int k = 0; k <= SOLVE_DEG; k++) s[k] = r[k];
    for (int i = 0; i <= SOLVE_DEG; i++)
        for (int j = 0; j <= ng && q[i].p != 0; j++) {
            if (i + j > SOLVE_DEG || !rat_mul(&t, &q[i], &g[j]) || !rat_add(&s[i + j], &s[i + j], &t)) return false;
        }
    for (int k = 0; k <= SOLVE_DEG; k++)
        if (rat_cmp(&s[k], &f[k]) != 0) return false;
    return true;
}

/* the content of co cleared to f: co's lead over f's (f = co / content) */
static bool content_of(const rat *co, const ipoly *f, rat *k)
{
    rat inv;
    return rat_make(&inv, 1, f->a[f->n]) && rat_mul(k, &co[f->n], &inv);
}

/* the rows CANCEL prints for the removed values: X=a for each rational root of g, ascending and once, then the rest
   of g as p=0 when it has no rational root */
static __attribute__((noinline)) void removed_rows(ctx *c, out_t *w, const ipoly *g, int var, solve_ws *s, int32_t *dq,
                                                  polywork *P)
{
    ipoly *h = &P->h, *rest = &P->rest, *q = &P->back;
    rat *roots = P->roots;
    int nr = 0;
    *h = *g, *rest = *g;
    if (h->a[0] == 0) {
        rat_int(&roots[nr++], 0);
        while (h->n > 0 && h->a[0] == 0) memmove(h->a, h->a + 1, (size_t)h->n * sizeof h->a[0]), h->n--;
    }
    s->nfac = 0;
    if (h->n >= 1) factors(c, h, s, dq);
    for (int i = 0; i < s->nfac; i++)
        if (s->fac[i].deg == 1) rat_make(&roots[nr++], s->fac[i].b, s->fac[i].a);
    for (int i = 1; i < nr; i++)
        for (int j = i; j > 0 && rat_cmp(&roots[j - 1], &roots[j]) > 0; j--) {
            rat t = roots[j];
            roots[j] = roots[j - 1], roots[j - 1] = t;
        }
    for (int i = 0; i < nr; i++) {
        ipoly lin = {1, {-roots[i].p, roots[i].q}};
        char v[2] = {(char)('A' + var), 0};
        while (rest->n >= 1 && div_poly(rest, &lin, q)) *rest = *q;
        puts_(w, "; "), puts_(w, v), puts_(w, "=");
        put_int(w, roots[i].p);
        if (roots[i].q != 1) puts_(w, DIVIDE), put_int(w, roots[i].q);
    }
    if (rest->n >= 1) {
        puts_(w, "; ");
        print(c, w, ipoly_tree(c, rest, var));
        puts_(w, "=0");
    }
}

static __attribute__((noinline)) casim_status do_poly(int op, const char *eqn, int var, const char *repl, int angle,
                                                      char *out, size_t cap, void *arena, size_t arena_cap, bool rtl,
                                                      bool repl_rtl)
{
    ctx c;
    ref n = SPARE, n2 = SPARE, cr, wr, pr, mark;
    size_t ocap = cap < SLOT ? cap : SLOT;
    out_t w = {out, ocap, 0, false};
    rat *f, *g, *q, *r, *s;
    CASIM_FRAME_PLANT
    if (cap) out[0] = '\0';
    if (!eqn || (op != CASIM_CANCEL && !repl)) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    cr = grab(&c, 5 * (SOLVE_DEG + 1) * sizeof(rat));
    wr = grab(&c, sizeof(gcdwork) > sizeof(solve_ws) ? sizeof(gcdwork) : sizeof(solve_ws));
    pr = grab(&c, sizeof(polywork));
    mark = (ref)c.used;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;          /* an equation */
    if (c.st == CASIM_OK && op != CASIM_CANCEL) n2 = read_second(&c, eqn, repl, repl_rtl, rtl);
    if (c.st != CASIM_OK || cap == 0) return finish(&c, SPARE, out, ocap);
    f = (rat *)(void *)nd(&c, cr), g = f + SOLVE_DEG + 1, q = g + SOLVE_DEG + 1, r = q + SOLVE_DEG + 1, s = r + SOLVE_DEG + 1;
    if (op == CASIM_CANCEL) {
        /* num÷den, as typed: the top division's two sides (no division: den is 1) */
        ref t = n;
        while (nd(&c, t)->kind == K_GROUP) t = nd(&c, t)->a;
        if (nd(&c, t)->kind == K_BDIV) pw(&c, nd(&c, t)->a, var, f), pw(&c, nd(&c, t)->b, var, g);
        else pw(&c, t, var, f), pzero(g), rat_int(&g[0], 1);
    } else {
        pw(&c, n, var, f);
        if (c.st == CASIM_OK) {
            c.s = repl;
            pw(&c, n2, var, g);
            c.s = eqn;
        }
    }
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    if (op == CASIM_PDIV) {
        polywork *P = (polywork *)(void *)nd(&c, pr);
        if (rdeg(g) < 0) return c.st = CASIM_UNDEFINED, finish(&c, SPARE, out, ocap);
        if (!clear(&c, f, &P->h) || !clear(&c, g, &P->h)) return finish(&c, SPARE, out, ocap);     /* rule 1's bounds */
        if (!pdiv_q(f, g, q, r, s)) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
        c.used = (size_t)mark;
        print(&c, &w, poly_tree(&c, q, var));
        puts_(&w, "; ");
        print(&c, &w, poly_tree(&c, r, var));
    } else {
        polywork *P = (polywork *)(void *)nd(&c, pr);
        ipoly *fi = &P->fi, *gi = &P->gi, *gd = &P->gd, *nr = &P->nr, *dr = &P->dr;
        rat *kf = &P->kf, *kg = &P->kg, *k = &P->k, *inv = &P->inv;
        if (!clear(&c, f, fi) || !clear(&c, g, gi)) return finish(&c, SPARE, out, ocap);
        if (op == CASIM_CANCEL && gi->n < 0) return c.st = CASIM_UNDEFINED, finish(&c, SPARE, out, ocap);   /* ÷0 */
        /* the gcd: of 0 and 0, 0; with 0, the other's primitive part; with a constant, 1 */
        if (fi->n < 0 && gi->n < 0) gd->n = -1;
        else if (fi->n < 0 || gi->n < 0) *gd = fi->n < 0 ? *gi : *fi;
        else if (fi->n == 0 || gi->n == 0) gd->n = 0, gd->a[0] = 1;
        else if (!int_gcd(fi, gi, (gcdwork *)(void *)nd(&c, wr), gd)) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
        if (gd->n == 0) gd->a[0] = 1;
        if (op == CASIM_PGCD) c.used = (size_t)mark;          /* CANCEL still prints from the typed tree */
        if (op == CASIM_PGCD) {
            if (gd->n < 0) puts_(&w, "0");
            else print(&c, &w, ipoly_tree(&c, gd, var));
        } else if (gd->n <= 0) {
            print(&c, &w, canon(&c, n));                   /* nothing cancels: the quotient as 002 writes it */
        } else {
            /* the reduced quotient: (kf / kg) × (fi / gd) ÷ (gi / gd), checked (rule 5) */
            ipoly *bk = &P->back;
            ref num_t;
            if (fi->n < 0) {
                /* 0÷den: all of den cancels (the gcd of 0 and den is den's), so 0 and den's rows (CAS 012, abacus
                   #6437: NO_ROOM here named a resource that had not run out) */
                puts_(&w, "0");
                goto rows;
            }
            if (!div_poly(fi, gd, nr) || !div_poly(gi, gd, dr) || !ipmul((*bk = *nr, bk), gd) ||
                memcmp(bk->a, fi->a, (size_t)(fi->n + 1) * sizeof fi->a[0]) != 0 || !ipmul((*bk = *dr, bk), gd) ||
                memcmp(bk->a, gi->a, (size_t)(gi->n + 1) * sizeof gi->a[0]) != 0)
                return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);                 /* never unchecked */
            if (!content_of(f, fi, kf) || !content_of(g, gi, kg) || !rat_make(inv, kg->q, kg->p) || !rat_mul(k, kf, inv))
                return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
            if (dr->n == 0 && (!rat_make(&P->d, 1, dr->a[0]) || !rat_mul(k, k, &P->d)))
                return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
            pzero(q);
            for (int i = 0; i <= nr->n; i++) rat_int(&q[i], 0), rat_make(&q[i], nr->a[i], 1);
            if (!rat_scale(q, k)) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
            num_t = poly_tree(&c, q, var);
            if (dr->n > 0) num_t = mul2(&c, num_t, power(&c, ipoly_tree(&c, dr, var), small(&c, C_M1)));
            print(&c, &w, num_t);
        rows: {
                ref dqr = grab(&c, SOLVE_DIVS * sizeof(int32_t));
                if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
                removed_rows(&c, &w, gd, var, (solve_ws *)(void *)nd(&c, wr), (int32_t *)(void *)nd(&c, dqr), P);
            }
        }
    }
    if (w.full) c.st = CASIM_TOO_LONG;
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    return CASIM_OK;
}

static casim_status pdiv_(const char *eqn, int var, const char *repl, int model, int repl_model, int angle, char *out,
                          size_t cap, void *arena, size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model) || !model_ok(repl_model)) return CASIM_BAD_ARG;
    return do_poly(CASIM_PDIV, eqn, var, repl, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU,
                   repl_model == CASIM_MODEL_STU);
}

casim_status casim_pdiv(const char *eqn, int var, const char *repl, int model, int repl_model, int angle, char *out,
                        size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(pdiv_(eqn, var, repl, model, repl_model, angle, out, cap, arena, arena_cap), out, cap);
}

static casim_status pgcd_(const char *eqn, int var, const char *repl, int model, int repl_model, int angle, char *out,
                          size_t cap, void *arena, size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model) || !model_ok(repl_model)) return CASIM_BAD_ARG;
    return do_poly(CASIM_PGCD, eqn, var, repl, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU,
                   repl_model == CASIM_MODEL_STU);
}

casim_status casim_pgcd(const char *eqn, int var, const char *repl, int model, int repl_model, int angle, char *out,
                        size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(pgcd_(eqn, var, repl, model, repl_model, angle, out, cap, arena, arena_cap), out, cap);
}

static __attribute__((noinline)) casim_status cancel_(const char *eqn, int var, int model, int angle,
                            char *out, size_t cap, void *arena, size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model)) return CASIM_BAD_ARG;
    return do_poly(CASIM_CANCEL, eqn, var, NULL, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU, false);
}

casim_status casim_cancel(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                          size_t arena_cap)
{
    return unpoint(cancel_(eqn, var, model, angle, out, cap, arena, arena_cap), out, cap);
}

/* ---- partial fractions over Q (unit CAS 012) ---- */

/* n÷d's terms over d's factors over Q: the polynomial part, then for each factor f to the k a numerator of degree below
   deg f over each f^j, j = 1..k (rule 3: extended Euclid, then the digits in base f). The arithmetic runs only after
   the input's parse has returned (rule 11): do_partfrac reads, pf_work computes, so a 44-deep input never carries
   pf_work's frame. */

#define PF_N (SOLVE_DEG + 1)

/* A test build (tests/pfcheck_check.c) defines this to spoil a numerator before rule 7's check, which must then refuse:
   the check guards a computation that is right, so nothing else reaches it. */
#ifndef CASIM_PF_PLANT
#define CASIM_PF_PLANT(pool, used) ((void)0)
#endif

/* kept at the arena's top while factor runs below it: the input cleared, and factor's texts */
typedef struct {
    ipoly n, d;                 /* primitive integer polynomials */
    rat kn, kd;                 /* their contents: the input is (kn n) ÷ (kd d) */
    char dtext[SLOT], ftext[SLOT];
} pfkeep;

typedef struct {
    int64_t f[PF_N];            /* the factor, primitive with a positive lead (int64: 8 KB holds 12 of them) */
    int deg;
    int k;                      /* its multiplicity in d, after the cancelling */
    int gone;                   /* how many times the gcd took it out (rule 2) */
    int off;                    /* its numerators in the pool: over f^j, deg f coefficients from off + (j-1) deg f */
} pffac;

/* below the kept block, once factor is done with the arena */
typedef struct {
    rat n[PF_N], d[PF_N], poly[PF_N], r[PF_N], P[PF_N], Q[PF_N], A[PF_N], t[8][PF_N];
    pffac fac[SOLVE_DEG];
    rat pool[SOLVE_DEG];        /* every numerator's coefficients: there are deg d of them */
    int nf;
} pfwork;

/* o += a b (sub: o -= a b); false on an overflow. One call for every product the section sums: at -O2 the rationals'
   add and multiply would otherwise be inlined at each of its loops (CAS 012 rule 11, the flash) */
/* the rationals' make, multiply, add and compare, out of line for this section: inlined at its many call sites they
   cost kilobytes of flash (rule 11) */
static __attribute__((noinline)) bool pf_rmake(rat *r, int64_t p, int64_t q) { return rat_make(r, p, q); }
static __attribute__((noinline)) bool pf_rmul(rat *r, const rat *x, const rat *y) { return rat_mul(r, x, y); }
static __attribute__((noinline)) bool pf_radd(rat *r, const rat *x, const rat *y) { return rat_add(r, x, y); }
static __attribute__((noinline)) int pf_rcmp(const rat *x, const rat *y) { return rat_cmp(x, y); }
static __attribute__((noinline)) void pf_puts(out_t *w, const char *s) { puts_(w, s); }
static __attribute__((noinline)) void pf_int(out_t *w, int64_t v) { put_int(w, v); }

/* o = a, a polynomial */
static __attribute__((noinline)) void pf_copy(rat *o, const rat *a)
{
    memmove(o, a, PF_N * sizeof(rat));
}

static __attribute__((noinline)) bool pf_fma(rat *o, const rat *a, const rat *b, bool sub)
{
    rat t;
    if (a->p == 0 || b->p == 0) return true;
    if (!pf_rmul(&t, a, b)) return false;
    if (sub) t.p = -t.p;
    return pf_radd(o, o, &t);
}

/* o = a b; false past degree 12 or on an overflow */
static bool pf_mul(rat *o, const rat *a, const rat *b)
{
    int da = rdeg(a), db = rdeg(b);
    pzero(o);
    if (da < 0 || db < 0) return true;
    if (da + db > SOLVE_DEG) return false;
    for (int i = 0; i <= da; i++)
        for (int j = 0; j <= db; j++)
            if (!pf_fma(&o[i + j], &a[i], &b[j], false)) return false;
    return true;
}

/* o = a - b (o may be a or b) */
static bool pf_sub(rat *o, const rat *a, const rat *b)
{
    rat one = {1, 1};
    for (int i = 0; i < PF_N; i++) {
        rat t = b[i];
        o[i] = a[i];
        if (!pf_fma(&o[i], &one, &t, true)) return false;
    }
    return true;
}

/* a = q b + r, deg r < deg b (b nonzero; r is not a or b) */
static bool pf_div(const rat *a, const rat *b, rat *q, rat *r)
{
    int na = rdeg(a), nb = rdeg(b);
    rat inv;
    if (nb < 0) return false;
    pzero(q);
    memmove(r, a, PF_N * sizeof(rat));
    if (!pf_rmake(&inv, b[nb].q, b[nb].p)) return false;
    for (int i = na; i >= nb; i--) {
        if (r[i].p == 0) continue;
        if (!pf_rmul(&q[i - nb], &r[i], &inv)) return false;
        for (int j = 0; j <= nb; j++) {
            if (!pf_fma(&r[i - nb + j], &q[i - nb], &b[j], true)) return false;
        }
    }
    return true;
}

/* o = a b mod P for deg b < deg P, by Horner in a's coefficients: o X mod P, plus a_i b; every step stays below deg P,
   so a degree-11 remainder times an inverse never passes 12 (o is not a or b) */
static bool pf_mulmod(rat *o, const rat *a, const rat *b, const rat *P)
{
    int np = rdeg(P);
    rat inv, lead;
    pzero(o);
    if (!pf_rmake(&inv, P[np].q, P[np].p)) return false;
    for (int i = rdeg(a); i >= 0; i--) {
        lead = o[np - 1];
        for (int x = np - 1; x > 0; x--) o[x] = o[x - 1];               /* o X, its X^np term in lead */
        rat_int(&o[0], 0);
        if (lead.p != 0) {
            if (!pf_rmul(&lead, &lead, &inv)) return false;
            for (int x = 0; x < np; x++) {                               /* minus lead/P_np P */
                if (!pf_fma(&o[x], &lead, &P[x], true)) return false;
            }
        }
        if (a[i].p != 0)
            for (int x = 0; x < np; x++) {
                if (!pf_fma(&o[x], &a[i], &b[x], false)) return false;
            }
    }
    return true;
}

/* s with s Q = 1 mod P and deg s < deg P, by extended Euclid; false when P and Q are not coprime. t: 6 polynomials */
static bool pf_inverse(const rat *Q, const rat *P, rat *s, rat (*t)[PF_N])
{
    rat *r0 = t[0], *r1 = t[1], *s0 = t[2], *s1 = t[3], *q = t[4], *x = t[5], inv;
    pf_copy(r0, P);
    if (!pf_div(Q, P, q, r1)) return false;
    pzero(s0), pzero(s1), rat_int(&s1[0], 1);
    while (rdeg(r1) > 0) {
        /* r1 and s1 made monic in r1 first: the invariant s Q = r mod P holds for both, and the numbers stay small */
        if (!pf_rmake(&inv, r1[rdeg(r1)].q, r1[rdeg(r1)].p)) return false;
        for (int i = 0; i < PF_N; i++)
            if ((r1[i].p && !pf_rmul(&r1[i], &r1[i], &inv)) || (s1[i].p && !pf_rmul(&s1[i], &s1[i], &inv))) return false;
        if (!pf_div(r0, r1, q, x)) return false;
        pf_copy(r0, r1), pf_copy(r1, x);
        if (!pf_mul(x, q, s1) || !pf_sub(x, s0, x)) return false;
        pf_copy(s0, s1), pf_copy(s1, x);
    }
    if (rdeg(r1) < 0 || !pf_rmake(&inv, r1[0].q, r1[0].p)) return false;
    for (int i = 0; i < PF_N; i++)
        if (s1[i].p && !pf_rmul(&s1[i], &s1[i], &inv)) return false;
    return pf_div(s1, P, q, s);
}

/* an integer polynomial, descending, as a student writes it */
static void pf_ipoly(out_t *w, const rat *p, int var)
{
    char v[2] = {(char)('A' + var), 0};
    bool first = true;
    for (int i = rdeg(p); i >= 0; i--) {
        int64_t a = p[i].p;
        if (a == 0) continue;
        if (a < 0) pf_puts(w, "-"), a = -a;
        else if (!first) pf_puts(w, "+");
        first = false;
        if (i == 0 || a != 1) pf_int(w, a);
        if (i > 0 && a != 1) pf_puts(w, TIMES);
        if (i > 0) pf_puts(w, v);
        if (i > 1) pf_puts(w, "^"), pf_int(w, i);
    }
    if (first) pf_puts(w, "0");
}

/* the polynomial part, descending, each coefficient an integer or p÷q after its power (rule 4: 3×X÷2+9÷2) */
static void pf_rpoly(out_t *w, const rat *p, int var)
{
    char v[2] = {(char)('A' + var), 0};
    bool first = true;
    for (int i = rdeg(p); i >= 0; i--) {
        int64_t a = p[i].p;
        if (a == 0) continue;
        if (a < 0) pf_puts(w, "-"), a = -a;
        else if (!first) pf_puts(w, "+");
        first = false;
        if (i == 0 || a != 1) pf_int(w, a);
        if (i > 0 && a != 1) pf_puts(w, TIMES);
        if (i > 0) pf_puts(w, v);
        if (i > 1) pf_puts(w, "^"), pf_int(w, i);
        if (p[i].q != 1) pf_puts(w, DIVIDE), pf_int(w, p[i].q);
    }
}

/* num ÷ f^j as rule 4 writes it: c×(N)÷(m×(F)^j), N primitive with a positive lead, in parentheses only when it is a
   sum, the sign out front, c and m dropped when 1. ip: room for N. */
static bool pf_term(out_t *w, const rat *num, const rat *f, int j, int var, bool first, rat *ip)
{
    int64_t l = 1, g = 0;
    int dn = rdeg(num), terms = 0;
    rat k;
    for (int i = 0; i <= dn; i++)
        if (num[i].p != 0 && !mul64(&l, l, num[i].q / gcd64(l, num[i].q))) return false;
    pzero(ip);
    for (int i = 0; i <= dn; i++) {
        if (num[i].p != 0 && !mul64(&ip[i].p, num[i].p, l / num[i].q)) return false;
        g = gcd64(g, ip[i].p);
    }
    if (ip[dn].p < 0) g = -g;
    for (int i = 0; i <= dn; i++) ip[i].p /= g, terms += ip[i].p != 0;
    if (!pf_rmake(&k, g, l)) return false;                       /* num = k N */
    if (k.p < 0) pf_puts(w, "-"), k.p = -k.p;
    else if (!first) pf_puts(w, "+");
    if (dn == 0) pf_int(w, k.p);
    else {
        if (k.p != 1) pf_int(w, k.p), pf_puts(w, TIMES);
        if (terms > 1) pf_puts(w, "(");
        pf_ipoly(w, ip, var);
        if (terms > 1) pf_puts(w, ")");
    }
    pf_puts(w, DIVIDE);
    if (k.q != 1) pf_puts(w, "("), pf_int(w, k.q), pf_puts(w, TIMES);
    if (rdeg(f) == 1 && f[0].p == 0 && f[1].p == 1) pf_ipoly(w, f, var);         /* X alone */
    else pf_puts(w, "("), pf_ipoly(w, f, var), pf_puts(w, ")");
    if (j > 1) pf_puts(w, "^"), pf_int(w, j);
    if (k.q != 1) pf_puts(w, ")");
    return true;
}

/* numerator j of F, from the pool */
static void pf_get(const pfwork *W, const pffac *F, int j, rat *o)
{
    pzero(o);
    for (int i = 0; i < F->deg; i++) o[i] = W->pool[F->off + (j - 1) * F->deg + i];
}

/* F's factor as rationals */
static rat *pf_f(const pffac *F, rat *o)
{
    pzero(o);
    for (int i = 0; i <= F->deg; i++) o[i].p = F->f[i];
    return o;
}

/* rule 5's order: linear factors by root ascending (X is root 0), quadratics by (a, b, c), then the rest by degree,
   then by their coefficients from the lead down */
static int pf_cmp(const pffac *x, const pffac *y)
{
    if (x->deg != y->deg) return x->deg < y->deg ? -1 : 1;
    if (x->deg == 1) {
        rat rx, ry;
        pf_rmake(&rx, -x->f[0], x->f[1]), pf_rmake(&ry, -y->f[0], y->f[1]);
        return pf_rcmp(&rx, &ry);
    }
    for (int i = x->deg; i >= 0; i--)
        if (x->f[i] != y->f[i]) return x->f[i] < y->f[i] ? -1 : 1;
    return 0;
}

/* factor's printed product, read back into W's factors: a chain of × of F, (F) or (F)^k. co: room for one polynomial */
static bool pf_factors(ctx *c, ref t, int var, pfwork *W, rat *co)
{
    pffac *F;
    while (nd(c, t)->kind == K_GROUP) t = nd(c, t)->a;
    if (nd(c, t)->kind == K_BMUL)
        return pf_factors(c, nd(c, t)->a, var, W, co) && pf_factors(c, nd(c, t)->b, var, W, co);
    if (W->nf >= SOLVE_DEG) return false;
    F = &W->fac[W->nf++];
    F->k = 1;
    if (nd(c, t)->kind == K_BPOW) {
        pw(c, nd(c, t)->b, var, co);
        if (c->st != CASIM_OK || rdeg(co) != 0 || co[0].q != 1 || co[0].p < 2 || co[0].p > SOLVE_DEG) return false;
        F->k = (int)co[0].p;
        t = nd(c, t)->a;
    }
    pw(c, t, var, co);
    if (c->st != CASIM_OK || (F->deg = rdeg(co)) < 1 || co[F->deg].p < 0) return false;
    for (int i = 0; i <= SOLVE_DEG; i++) {
        if (co[i].q != 1) return false;                         /* factor's factors are integer polynomials */
        F->f[i] = co[i].p;
    }
    return true;
}

/* an ipoly as rationals, times k */
static bool pf_rats(rat *o, const ipoly *f, const rat *k)
{
    pzero(o);
    for (int i = 0; i <= f->n; i++) {
        rat_int(&o[i], 0);
        o[i].p = f->a[i];
        if (!pf_rmul(&o[i], &o[i], k)) return false;
    }
    return true;
}

/* everything after the input's parse: factor d, the numerators, the check (rule 7), the text */
static __attribute__((noinline, cold)) casim_status pf_work(pfkeep *K, int var, int angle, char *out, size_t ocap, void *arena,
                                                      size_t room)
{
    ctx c;
    ref t, wr;
    out_t w = {out, ocap, 0, false};
    pfwork *W;
    casim_status fs = CASIM_OK;
    int used = 0;
    bool first = true;
    K->ftext[0] = '\0';
    if (K->d.n >= 1) {
        /* d (primitive, its lead positive) factored by factor, called whole: its code and frames are factor's */
        out_t dt = {K->dtext, SLOT, 0, false};
        rat *ip = (rat *)arena;                                  /* scratch until factor starts (8-aligned) */
        pzero(ip);
        for (int i = 0; i <= K->d.n; i++) ip[i].p = K->d.a[i];
        pf_ipoly(&dt, ip, var);
        if (dt.full) return CASIM_NO_ROOM;
        fs = do_factor(K->dtext, var, angle, K->ftext, SLOT, arena, room, false);
        if (fs != CASIM_OK && fs != CASIM_PARTIAL) return fs == CASIM_TOO_LONG ? CASIM_NO_ROOM : fs;
    }
    start(&c, K->ftext[0] ? K->ftext : "1", angle, arena, room);
    c.opaque = true;
    wr = grab(&c, sizeof(pfwork));
    t = c.st == CASIM_OK ? parse(&c) : SPARE;
    if (c.st != CASIM_OK) return CASIM_NO_ROOM;
    W = (pfwork *)(void *)nd(&c, wr);
    if (!pf_rats(W->n, &K->n, &K->kn) || !pf_rats(W->d, &K->d, &K->kd)) return CASIM_NO_ROOM;
    if (K->d.n >= 1) {
        if (!pf_factors(&c, t, var, W, W->t[0])) return CASIM_NO_ROOM;
        for (int i = 1; i < W->nf; i++)
            for (int j = i; j > 0 && pf_cmp(&W->fac[j - 1], &W->fac[j]) > 0; j--) {
                pffac x = W->fac[j];
                W->fac[j] = W->fac[j - 1], W->fac[j - 1] = x;
            }
        /* rule 2: the gcd out first, a factor at a time while it divides n exactly (0 is divided by all of d) */
        for (int i = 0; i < W->nf; i++) {
            pffac *F = &W->fac[i];
            rat *f = pf_f(F, W->t[7]);
            F->gone = 0;
            while (F->k > 0) {
                if (!pf_div(W->n, f, W->t[0], W->t[1])) return CASIM_NO_ROOM;
                if (rdeg(W->t[1]) >= 0) break;
                pf_copy(W->n, W->t[0]);
                if (!pf_div(W->d, f, W->t[0], W->t[1]) || rdeg(W->t[1]) >= 0) return CASIM_NO_ROOM;
                pf_copy(W->d, W->t[0]);
                F->k--, F->gone++;
            }
        }
    }
    if (!pf_div(W->n, W->d, W->poly, W->r)) return CASIM_NO_ROOM;
    if (rdeg(W->d) >= 1) {
        /* each factor power P = f^k against Q = d ÷ P: A = r s mod P with s Q = 1 mod P, then A's digits in base f */
        for (int i = 0; i < W->nf; i++) {
            pffac *F = &W->fac[i];
            int df = F->deg;
            rat *f = pf_f(F, W->t[7]);
            F->off = used;
            if (F->k == 0) continue;                             /* all of it cancelled */
            pzero(W->P), rat_int(&W->P[0], 1);
            for (int m = 0; m < F->k; m++) {
                if (!pf_mul(W->A, W->P, f)) return CASIM_NO_ROOM;
                pf_copy(W->P, W->A);
            }
            if (!pf_div(W->d, W->P, W->Q, W->A) || rdeg(W->A) >= 0) return CASIM_NO_ROOM;
            if (!pf_inverse(W->Q, W->P, W->t[6], W->t) || !pf_mulmod(W->A, W->r, W->t[6], W->P)) return CASIM_NO_ROOM;
            if (used + F->k * df > SOLVE_DEG) return CASIM_NO_ROOM;
            for (int j = F->k; j >= 1; j--) {
                if (!pf_div(W->A, f, W->t[0], W->t[1])) return CASIM_NO_ROOM;
                pf_copy(W->A, W->t[0]);
                for (int x = 0; x < df; x++) W->pool[used + (j - 1) * df + x] = W->t[1][x];
            }
            used += F->k * df;
        }
        CASIM_PF_PLANT(W->pool, used);
    }
    /* rule 7, before anything prints, for every answer: n = poly d + Σ num_j d ÷ f^j exactly. Checked in an equivalent
       form whose numbers stay small (the sum's terms have unrelated denominators, and summed they pass 2^62 where the
       answer does not): n = poly d + r, and for each factor power P = f^k with cofactor Q = d ÷ P, the numerators
       rebuilt as A = Σ num_j f^(k-j) satisfy A Q = r mod P. Then r - Σ A Q is divisible by every P, so by d, and its
       degree is below d's: it is 0. */
    if (!pf_mul(W->t[1], W->poly, W->d)) return CASIM_NO_ROOM;
    for (int x = 0; x < PF_N; x++)
        if (!pf_radd(&W->t[1][x], &W->t[1][x], &W->r[x]) || pf_rcmp(&W->t[1][x], &W->n[x]) != 0) return CASIM_NO_ROOM;
    for (int i = 0; i < W->nf; i++) {
        pffac *F = &W->fac[i];
        rat *f = pf_f(F, W->t[7]);
        if (F->k == 0) continue;
        pzero(W->P), rat_int(&W->P[0], 1), pzero(W->A);
        for (int j = 1; j <= F->k; j++) {
            if (!pf_mul(W->t[0], W->P, f) || !pf_mul(W->t[1], W->A, f)) return CASIM_NO_ROOM;
            pf_copy(W->P, W->t[0]);
            pf_get(W, F, j, W->t[6]);
            for (int x = 0; x < PF_N; x++) W->t[6][x].p = -W->t[6][x].p;
            if (!pf_sub(W->A, W->t[1], W->t[6])) return CASIM_NO_ROOM;            /* A = A f + num_j */
        }
        if (!pf_div(W->d, W->P, W->Q, W->t[2]) || rdeg(W->t[2]) >= 0 || !pf_div(W->Q, W->P, W->t[0], W->t[3]) ||
            !pf_mulmod(W->t[4], W->A, W->t[3], W->P) || !pf_div(W->r, W->P, W->t[0], W->t[5]))
            return CASIM_NO_ROOM;
        for (int x = 0; x < PF_N; x++)
            if (pf_rcmp(&W->t[4][x], &W->t[5][x]) != 0) return CASIM_NO_ROOM;     /* never printed unchecked */
    }
    /* rule 4's text: the polynomial part, then each factor's terms by ascending power */
    if (rdeg(W->poly) >= 0) pf_rpoly(&w, W->poly, var), first = false;
    for (int i = 0; i < W->nf; i++)
        for (int j = 1; j <= W->fac[i].k; j++) {
            pf_get(W, &W->fac[i], j, W->t[1]);
            if (rdeg(W->t[1]) < 0) continue;
            if (!pf_term(&w, W->t[1], pf_f(&W->fac[i], W->t[7]), j, var, first, W->t[0])) return out[0] = '\0', CASIM_NO_ROOM;
            first = false;
        }
    if (first) pf_puts(&w, "0");
    /* rule 2: CANCEL's rows for what the gcd removed: X=a for a linear factor, ascending (rule 5's order is by root),
       then the rest as one polynomial, as CANCEL prints it */
    {
        ipoly *rest = &K->n, b;                                  /* n is done with */
        char v[2] = {(char)('A' + var), 0};
        rest->n = 0, rest->a[0] = 1;
        for (int i = 0; i < W->nf; i++) {
            pffac *F = &W->fac[i];
            if (F->gone == 0) continue;
            if (F->deg == 1) {
                pf_puts(&w, "; "), pf_puts(&w, v), pf_puts(&w, "=");
                pf_int(&w, -F->f[0]);
                if (F->f[1] != 1) pf_puts(&w, DIVIDE), pf_int(&w, F->f[1]);
                continue;
            }
            b.n = F->deg;
            for (int x = 0; x <= b.n; x++) b.a[x] = F->f[x];
            for (int m = 0; m < F->gone; m++)
                if (!ipmul(rest, &b)) return out[0] = '\0', CASIM_NO_ROOM;
        }
        if (rest->n >= 1) {
            pf_puts(&w, "; ");
            print(&c, &w, ipoly_tree(&c, rest, var));
            pf_puts(&w, "=0");
        }
    }
    if (c.st != CASIM_OK) return out[0] = '\0', CASIM_NO_ROOM;
    if (w.full) return out[0] = '\0', CASIM_TOO_LONG;
    return fs;
}

/* the reading: n÷d as CANCEL reads it (rule 1), cleared to the kept block at the arena's top; then pf_work */
static __attribute__((noinline)) casim_status do_partfrac(const char *eqn, int var, int angle, char *out, size_t cap,
                                                          void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE, t;
    size_t ocap = cap < SLOT ? cap : SLOT, room, skip = (size_t)(-(uintptr_t)arena & 7u);
    unsigned char *base = (unsigned char *)arena + skip;         /* the arena may have any alignment */
    pfkeep *K;
    rat *co;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    if (arena_cap < skip + sizeof(pfkeep) + sizeof(pfwork) + 64) return out[0] = '\0', CASIM_NO_ROOM;
    room = (arena_cap - skip - sizeof(pfkeep)) & ~(size_t)7;
    K = (pfkeep *)(void *)(base + room);
    start(&c, eqn, angle, base, room);
    c.rtl = rtl;
    c.opaque = true;
    co = (rat *)(void *)nd(&c, grab(&c, PF_N * sizeof(rat)));
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;          /* an equation */
    if (c.st != CASIM_OK || cap == 0) return finish(&c, SPARE, out, ocap);
    for (t = n; nd(&c, t)->kind == K_GROUP;) t = nd(&c, t)->a;
    /* num÷den, as typed: the top division's two sides (no division: den is 1) */
    pw(&c, nd(&c, t)->kind == K_BDIV ? nd(&c, t)->a : t, var, co);
    if (c.st != CASIM_OK || !clear(&c, co, &K->n)) return finish(&c, SPARE, out, ocap);
    if (K->n.n < 0) rat_int(&K->kn, 0), K->n.n = 0, K->n.a[0] = 1;
    else if (!pf_rmake(&K->kn, 1, K->n.a[K->n.n]) || !pf_rmul(&K->kn, &co[K->n.n], &K->kn))
        return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
    if (nd(&c, t)->kind == K_BDIV) pw(&c, nd(&c, t)->b, var, co);
    else pzero(co), rat_int(&co[0], 1);
    if (c.st != CASIM_OK || !clear(&c, co, &K->d)) return finish(&c, SPARE, out, ocap);
    if (K->d.n < 0) return c.st = CASIM_UNDEFINED, finish(&c, SPARE, out, ocap);   /* ÷0 */
    if (!pf_rmake(&K->kd, 1, K->d.a[K->d.n]) || !pf_rmul(&K->kd, &co[K->d.n], &K->kd))
        return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
    return pf_work(K, var, angle, out, ocap, base, room);
}

static __attribute__((noinline)) casim_status partfrac_(const char *eqn, int var, int model, int angle,
                              char *out, size_t cap, void *arena, size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model)) return CASIM_BAD_ARG;
    return do_partfrac(eqn, var, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
}

casim_status casim_partfrac(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                            size_t arena_cap)
{
    return unpoint(partfrac_(eqn, var, model, angle, out, cap, arena, arena_cap), out, cap);
}

/* ---- partfrac's steps (work/steps-partfrac.md) ----
   casim_step for CASIM_PARTFRAC: do_partfrac itself, its answer in a slot at the arena's top, then a walk over what it
   left: its kept block and its work area, at the places it put them (held, not zeroed). A page's text is computed only
   for the page asked for; every page is counted on every call. */

typedef struct {
    int k, at;
    bool one;
    size_t cap;
    casim_step_info *info;
} pstep_t;

/* the printer's room, after partfrac's work area */
typedef struct {
    rat cof[PF_N], t[PF_N], u[PF_N];
    int letter[SOLVE_DEG];      /* each unknown's letter, 0-25 (the variable skipped) */
    int fi[SOLVE_DEG], fj[SOLVE_DEG], fe[SOLVE_DEG];     /* its factor, power, and the power of X it multiplies */
    rat val[SOLVE_DEG], cm[SOLVE_DEG];
    bool known[SOLVE_DEG];
    int nu;
} pswork;

static __attribute__((noinline)) bool ps_hit(pstep_t *S, out_t *w, int depth, int line, int rule)
{
    if (line == CASIM_STEP_TEMPLATE && S->one) return false;
    if (S->at++ != S->k) return false;
    S->info->depth = depth, S->info->line = line, S->info->rule = rule;
    if (rule != CASIM_RULE_ANSWER) {
        w->cap = S->cap, w->n = 0, w->full = false;
        if (w->cap) w->o[0] = '\0';
    }
    return true;
}

static __attribute__((noinline)) void ps_letter(out_t *w, int l)
{
    char v[2] = {(char)('A' + l), 0};
    pf_puts(w, v);
}

/* a rational as a student writes it: -p÷q */
static __attribute__((noinline)) void ps_rat(out_t *w, const rat *x)
{
    pf_int(w, x->p);
    if (x->q != 1) pf_puts(w, DIVIDE), pf_int(w, x->q);
}

/* p at a, exactly; false on an overflow */
static __attribute__((noinline)) bool ps_at(const rat *p, const rat *a, rat *v)
{
    rat x = {1, 1};
    rat_int(v, 0);
    for (int m = 0; m <= rdeg(p); m++)
        if (!pf_fma(v, &p[m], &x, false) || !pf_rmul(&x, &x, a)) return false;
    return true;
}

/* (F) or X, then ^j */
static void ps_fac(out_t *w, const pffac *F, int j, rat *tmp, int var)
{
    rat *f = pf_f(F, tmp);
    if (F->deg == 1 && F->f[0] == 0 && F->f[1] == 1) pf_ipoly(w, f, var);
    else pf_puts(w, "("), pf_ipoly(w, f, var), pf_puts(w, ")");
    if (j > 1) pf_puts(w, "^"), pf_int(w, j);
}

/* a polynomial in rule 4's polynomial-part spelling, or 0 */
static __attribute__((noinline)) void ps_rpoly(out_t *w, const rat *p, int var)
{
    if (rdeg(p) < 0) pf_puts(w, "0");
    else pf_rpoly(w, p, var);
}

/* d = lc×F1^k1×F2^k2..., the factors with a power left */
static __attribute__((noinline)) void ps_factors(out_t *w, const pfwork *W, const rat *lc, rat *tmp, int var)
{
    bool first = true;
    ps_rpoly(w, W->d, var), pf_puts(w, "=");
    if (!(lc->p == 1 && lc->q == 1)) ps_rat(w, lc), pf_puts(w, TIMES);
    for (int i = 0; i < W->nf; i++)
        if (W->fac[i].k) {
            if (!first) pf_puts(w, TIMES);
            ps_fac(w, &W->fac[i], W->fac[i].k, tmp, var), first = false;
        }
}

/* p as one side of a quotient: in parentheses when it is a sum, or (as a divisor) a product */
static void ps_side(out_t *w, const rat *p, int var, bool divisor)
{
    int terms = 0, d = rdeg(p);
    for (int i = 0; i <= d; i++) terms += p[i].p != 0;
    bool bare = terms <= 1 && (d <= 0 ? p[0].q == 1 : (p[d].p == 1 && p[d].q == 1));
    bool paren = terms > 1 || (divisor && !bare);
    if (paren) pf_puts(w, "(");
    ps_rpoly(w, p, var);
    if (paren) pf_puts(w, ")");
}

/* "+p" after another term: a single negative term as "-|p|", anything else "+" and its side */
static __attribute__((noinline)) void ps_plus(out_t *w, const rat *p, int var)
{
    int terms = 0, d = rdeg(p);
    for (int i = 0; i <= d; i++) terms += p[i].p != 0;
    if (terms == 1 && p[d].p < 0) {
        rat *q = (rat *)p;                          /* negated in place and back */
        q[d].p = -q[d].p, pf_puts(w, "-"), ps_side(w, q, var, false), q[d].p = -q[d].p;
    } else pf_puts(w, "+"), ps_side(w, p, var, false);
}

/* c×, as a coefficient: nothing for 1, - for -1 */
static __attribute__((noinline)) void ps_times(out_t *w, const rat *c)
{
    if (c->p == 1 && c->q == 1) return;
    if (c->p == -1 && c->q == 1) pf_puts(w, "-");
    else ps_rat(w, c), pf_puts(w, TIMES);
}

/* the unknown numerator over F^j: U, or (U×X+V), (U×X^2+V×X+W) ... */
static void ps_numer(out_t *w, const pswork *P, int first, int deg, int var)
{
    char v[2] = {(char)('A' + var), 0};
    if (deg > 1) pf_puts(w, "(");
    for (int e = deg - 1, u = first; e >= 0; e--, u++) {
        if (u > first) pf_puts(w, "+");
        ps_letter(w, P->letter[u]);
        if (e >= 1) pf_puts(w, TIMES), pf_puts(w, v);
        if (e >= 2) pf_puts(w, "^"), pf_int(w, e);
    }
    if (deg > 1) pf_puts(w, ")");
}

/* the cofactor d ÷ f_i^j as its factors (lc left out): the other factors to their powers, then f_i^(k-j) */
static __attribute__((noinline)) bool ps_cofactor_text(out_t *w, const pfwork *W, int i, int j, rat *tmp, int var)
{
    bool any = false;
    for (int x = 0; x < W->nf; x++) {
        int p = x == i ? W->fac[x].k - j : W->fac[x].k;
        if (p <= 0) continue;
        pf_puts(w, TIMES), ps_fac(w, &W->fac[x], p, tmp, var);
        any = true;
    }
    return any;
}

static __attribute__((noinline, cold)) void ps_walk(pstep_t *S, out_t *w, pfwork *W, pswork *P, const char *ans, int var)
{
    char v[2] = {(char)('A' + var), 0};
    bool cancelled = false, factored;
    rat lc;
    /* lc: d over the product of its factors' leads */
    {
        rat t;
        lc = W->d[rdeg(W->d) < 0 ? 0 : rdeg(W->d)];
        for (int i = 0; i < W->nf; i++)
            for (int m = 0; m < W->fac[i].k; m++) {
                pf_rmake(&t, 1, W->fac[i].f[W->fac[i].deg]);
                pf_rmul(&lc, &lc, &t);
            }
    }
    for (int i = 0; i < W->nf; i++) cancelled = cancelled || W->fac[i].gone > 0;
    /* COMMON FACTOR: the typed quotient and the reduced one, with CANCEL's rows (they end the answer too) */
    if (cancelled && ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_COMMON_FACTOR)) {
        /* the input, cleared: the reduced n and d times what cancelled (the kept block's n is the rows' room now) */
        pf_copy(P->t, W->n), pf_copy(P->u, W->d);
        for (int i = 0; i < W->nf; i++)
            for (int m = 0; m < W->fac[i].gone; m++) {
                pf_mul(P->cof, P->t, pf_f(&W->fac[i], P->cm)), pf_copy(P->t, P->cof);
                pf_mul(P->cof, P->u, pf_f(&W->fac[i], P->cm)), pf_copy(P->u, P->cof);
            }
        ps_side(w, P->t, var, false), pf_puts(w, DIVIDE), ps_side(w, P->u, var, true), pf_puts(w, "=");
        ps_side(w, W->n, var, false), pf_puts(w, DIVIDE), ps_side(w, W->d, var, true);
        { const char *r = strstr(ans, "; "); if (r) pf_puts(w, r); }
    }
    if (rdeg(W->d) < 1) {
        ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_ANSWER);
        return;
    }
    /* POLYNOMIAL PART */
    if (rdeg(W->poly) >= 0 && ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_POLYNOMIAL_PART)) {
        ps_side(w, W->n, var, false), pf_puts(w, DIVIDE), ps_side(w, W->d, var, true), pf_puts(w, "=");
        ps_rpoly(w, W->poly, var), ps_plus(w, W->r, var), pf_puts(w, DIVIDE), ps_side(w, W->d, var, true);
    }
    /* FACTOR: left out when d is one factor to the first power and lc is 1 */
    {
        int live = 0, kmax = 0;
        for (int i = 0; i < W->nf; i++) live += W->fac[i].k > 0, kmax = W->fac[i].k > kmax ? W->fac[i].k : kmax;
        factored = live > 1 || kmax > 1 || !(lc.p == 1 && lc.q == 1);
        if (live == 1 && kmax == 1) {
            /* one factor to the first power: r÷d is already its own partial fraction (lc's FACTOR line, if any) */
            if (factored && ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_FACTOR)) ps_factors(w, W, &lc, P->t, var);
            ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_ANSWER);
            return;
        }
    }
    if (factored && ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_FACTOR)) ps_factors(w, W, &lc, P->t, var);
    /* the unknowns: letters A, B, ... skipping the variable, factor by factor, power by power, the X's highest first */
    P->nu = 0;
    for (int i = 0, l = 0; i < W->nf; i++)
        for (int j = 1; j <= W->fac[i].k; j++)
            for (int e = W->fac[i].deg - 1; e >= 0; e--) {
                if (l == var) l++;
                P->letter[P->nu] = l++, P->fi[P->nu] = i, P->fj[P->nu] = j, P->fe[P->nu] = e, P->known[P->nu] = false;
                P->nu++;
            }
    /* FORM */
    if (ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_FORM)) {
        ps_side(w, W->r, var, false), pf_puts(w, DIVIDE), ps_side(w, W->d, var, true), pf_puts(w, "=");
        for (int u = 0; u < P->nu; u += W->fac[P->fi[u]].deg) {
            if (u) pf_puts(w, "+");
            ps_numer(w, P, u, W->fac[P->fi[u]].deg, var), pf_puts(w, DIVIDE), ps_fac(w, &W->fac[P->fi[u]], P->fj[u], P->t, var);
        }
    }
    /* CLEARED: r = lc×(Σ numerator × cofactor) */
    if (ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_CLEARED)) {
        bool wrap = !(lc.p == 1 && lc.q == 1) && P->nu > W->fac[P->fi[0]].deg;    /* more than one term */
        ps_rpoly(w, W->r, var), pf_puts(w, "=");
        if (wrap) ps_rat(w, &lc), pf_puts(w, TIMES "(");
        else ps_times(w, &lc);
        for (int u = 0; u < P->nu; u += W->fac[P->fi[u]].deg) {
            if (u) pf_puts(w, "+");
            ps_numer(w, P, u, W->fac[P->fi[u]].deg, var);
            ps_cofactor_text(w, W, P->fi[u], P->fj[u], P->t, var);
        }
        if (wrap) pf_puts(w, ")");
    }
    /* the values, from partfrac's own numerators (the pool), in the unknowns' order */
    for (int u = 0; u < P->nu; u++) {
        pf_get(W, &W->fac[P->fi[u]], P->fj[u], P->t);
        P->val[u] = P->t[P->fe[u]];
    }
    /* COVER-UP: each linear factor's root a leaves only its top power's unknown: r(a) = c U, c the cofactor at a */
    for (int u = 0; u < P->nu; u++) {
        pffac *F = &W->fac[P->fi[u]];
        if (F->deg != 1 || P->fj[u] != F->k) continue;
        P->known[u] = true;
        if (ps_hit(S, w, 1, CASIM_STEP_TEMPLATE, CASIM_RULE_COVER_UP)) {
            rat a, rv, c = lc, fv;
            pf_rmake(&a, -F->f[0], F->f[1]);
            ps_at(W->r, &a, &rv);
            for (int i = 0; i < W->nf; i++) {
                if (i == P->fi[u]) continue;
                ps_at(pf_f(&W->fac[i], P->t), &a, &fv);
                for (int m = 0; m < W->fac[i].k; m++) pf_rmul(&c, &c, &fv);
            }
            pf_puts(w, v), pf_puts(w, "="), ps_rat(w, &a), pf_puts(w, ": "), ps_rat(w, &rv), pf_puts(w, "=");
            ps_times(w, &c), ps_letter(w, P->letter[u]);
        }
        if (ps_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_COVER_UP)) ps_letter(w, P->letter[u]), pf_puts(w, "="), ps_rat(w, &P->val[u]);
    }
    /* COEFFICIENTS: the rest, every power of X from deg d - 1 down, the known values moved across */
    {
        bool rest = false;
        for (int u = 0; u < P->nu; u++) rest = rest || !P->known[u];
        if (rest) {
            for (int m = rdeg(W->d) - 1; m >= 0; m--) {
                if (ps_hit(S, w, 1, CASIM_STEP_TEMPLATE, CASIM_RULE_COEFFICIENTS)) {
                    rat left = W->r[m], *cm = P->cm;
                    bool any = false;
                    for (int u = 0; u < P->nu; u++) {
                        /* the X^m coefficient of lc × U X^e × cofactor */
                        pf_div(W->d, pf_f(&W->fac[P->fi[u]], P->u), P->cof, P->t);    /* d ÷ f */
                        for (int jj = 1; jj < P->fj[u]; jj++) pf_copy(P->t, P->cof), pf_div(P->t, pf_f(&W->fac[P->fi[u]], P->u), P->cof, P->t);
                        rat_int(&cm[u], 0);
                        if (m - P->fe[u] >= 0) cm[u] = P->cof[m - P->fe[u]];
                        if (P->known[u]) pf_fma(&left, &cm[u], &P->val[u], true);
                    }
                    if (m == 0) pf_puts(w, v), pf_puts(w, "^0: ");
                    else if (m == 1) pf_puts(w, v), pf_puts(w, ": ");
                    else pf_puts(w, v), pf_puts(w, "^"), pf_int(w, m), pf_puts(w, ": ");
                    ps_rat(w, &left), pf_puts(w, "=");
                    for (int u = 0; u < P->nu; u++) {
                        rat a = cm[u];
                        if (P->known[u] || a.p == 0) continue;
                        if (a.p < 0) pf_puts(w, "-"), a.p = -a.p;
                        else if (any) pf_puts(w, "+");
                        if (!(a.p == 1 && a.q == 1)) ps_rat(w, &a), pf_puts(w, TIMES);
                        ps_letter(w, P->letter[u]);
                        any = true;
                    }
                    if (!any) pf_puts(w, "0");
                }
            }
            if (ps_hit(S, w, 1, CASIM_STEP_RESULT, CASIM_RULE_COEFFICIENTS)) {
                bool first = true;
                for (int u = 0; u < P->nu; u++) {
                    if (P->known[u]) continue;
                    if (!first) pf_puts(w, "; ");
                    ps_letter(w, P->letter[u]), pf_puts(w, "="), ps_rat(w, &P->val[u]);
                    first = false;
                }
            }
        }
    }
    ps_hit(S, w, 0, CASIM_STEP_RESULT, CASIM_RULE_ANSWER);
}

static SS_KEEP_ARGS casim_status do_psteps(const casim_req *rq, walk_t *Pw, out_t *o, void *arena, size_t arena_cap)
{
    int k = Pw->k, flags = Pw->flags;
    casim_step_info *info = Pw->info;
    char *out = o->o;
    size_t cap = o->cap, room = arena_cap > SLOT ? arena_cap - SLOT : 0, skip, room2;
    char *ans = (char *)arena + room;
    casim_status st;
    ctx c;
    ref wr, pr;
    unsigned char *base;
    pstep_t S;
    if (!rq->eqn || !model_ok(rq->model) || rq->var < 0 || rq->var > 25 || rq->angle < CASIM_DEG || (rq->angle & ~ANGLE_BITS) > CASIM_GRAD)
        return CASIM_BAD_ARG;
    if (cap == 0 && k >= 0) return CASIM_TOO_LONG;
    st = arena_cap < SLOT ? CASIM_NO_ROOM
                          : do_partfrac(rq->eqn, rq->var, rq->angle, ans, SLOT, arena, room, rq->model == CASIM_MODEL_STU);
    if (st == CASIM_NO_ROOM) {
        st = do_partfrac(rq->eqn, rq->var, rq->angle, out, cap, arena, arena_cap, rq->model == CASIM_MODEL_STU);
        if (cap) out[0] = st == CASIM_OK || st == CASIM_PARTIAL ? '\0' : out[0];
        return st == CASIM_OK || st == CASIM_PARTIAL ? CASIM_NO_ROOM : st;
    }
    if (st != CASIM_OK && st != CASIM_PARTIAL) {
        if (cap > strlen(ans)) memcpy(out, ans, strlen(ans) + 1);
        return st;
    }
    /* what do_partfrac left: its kept block at its arena's top, its work area first below (held: not zeroed) */
    skip = (size_t)(-(uintptr_t)arena & 7u);
    base = (unsigned char *)arena + skip;
    room2 = (room - skip - sizeof(pfkeep)) & ~(size_t)7;
    start(&c, "1", rq->angle, base, room2);
    wr = held(&c, sizeof(pfwork));
    pr = grab(&c, sizeof(pswork));
    if (c.st != CASIM_OK) return CASIM_NO_ROOM;
    S.k = k, S.at = 0, S.one = (flags & CASIM_STEPS_ONE_LINE) != 0, S.cap = cap, S.info = info;
    {
        out_t w = {out, cap, 0, false};
        ps_walk(&S, &w, (pfwork *)(void *)nd(&c, wr), (pswork *)(void *)nd(&c, pr), ans, rq->var);
        info->count = S.at;
        if (k < 0) return st;
        if (k >= S.at) return CASIM_BAD_ARG;
        if (info->rule == CASIM_RULE_ANSWER) {
            w.n = 0, w.full = false;
            pf_puts(&w, ans);
        }
        if (w.full) return out[0] = '\0', CASIM_TOO_LONG;
    }
    return st;                                           /* PARTIAL on every page when partfrac's answer is */
}

/* ---- integrals of rational functions (unit CAS 013) ----
   When integrate's table refuses, casim_integrate tries the integrand as a rational function: partfrac whole (its
   arena fresh: factor needs most of 8 KB), then each term of its result by the forms of rule 4, each checked against
   its own term by closes(); with partfrac's rule-7 identity the term checks prove F' = n÷d. The forms refused (rule
   5): a quadratic with D > 0, a quadratic to a power >= 2, a factor of degree 3 or more. */

static ref ir_rat(ctx *c, int64_t p, int64_t q)
{
    rat r;
    if (!pf_rmake(&r, p, q)) return c->st = CASIM_NO_ROOM, SPARE;
    return pnum(c, &r);
}

/* ∫ num ÷ F^j dX, its antiderivative's tree; SPARE (status NOT_INTEGRABLE) for a form the table has not */
static __attribute__((noinline)) ref ir_term(ctx *c, const pffac *F, int j, const rat *nm, rat *tmp, int var)
{
    ref ft = poly_tree(c, pf_f(F, tmp), var), x = leaf(c, K_VAR, var);
    int64_t q, bb, ac, D;
    if (F->deg == 1) {
        /* c ÷ (aX+b)^j: c÷a LN|aX+b| for j = 1, c÷(a(1-j)) (aX+b)^(1-j) after */
        if (!mul64(&q, nm[0].q, F->f[1]) || (j > 1 && !mul64(&q, q, 1 - j))) return c->st = CASIM_NO_ROOM, SPARE;
        if (j == 1) return mul2(c, ir_rat(c, nm[0].p, q), fn(c, F_LN, fn(c, F_ABS, ft)));
        return mul2(c, ir_rat(c, nm[0].p, q), power(c, ft, ir_rat(c, 1 - j, 1)));
    }
    if (F->deg == 2 && (!mul64(&bb, F->f[1], F->f[1]) || !mul64(&ac, 4 * F->f[2], F->f[0]) || !add64(&D, bb, -ac)))
        return c->st = CASIM_NO_ROOM, SPARE;
    if (F->deg == 2 && j == 1 && D < 0) {
        /* (B X + C) ÷ (a X^2 + b X + c), D = b^2 - 4ac < 0: B÷(2a) LN f + (C - B b÷(2a)) 2÷√(-D) ATAN((2aX+b)÷√(-D)), f > 0
           everywhere so its LN has no ABS (rule 4); D > 0 is refused before anything is built (rule 5) */
        int64_t a = F->f[2], b = F->f[1], k, r;
        rat B = nm[1], C = nm[0], k1, k2, t;
        ref g, u, root;
        if (!pf_rmake(&t, 1, 2 * a) || !pf_rmul(&k1, &B, &t) || !pf_rmake(&t, -b, 1) || !pf_rmul(&t, &t, &k1) ||
            !pf_radd(&k2, &C, &t))
            return c->st = CASIM_NO_ROOM, SPARE;                     /* k1 = B÷(2a), k2 = C - B b÷(2a) */
        u = add2(c, mul2(c, ir_rat(c, 2 * a, 1), x), ir_rat(c, b, 1));    /* 2aX + b */
        square_free(-D, &k, &r);                                     /* √(-D) = k √r, r square-free */
        root = r == 1 ? ir_rat(c, k, 1) : mul2(c, ir_rat(c, k, 1), power(c, ir_rat(c, r, 1), small(c, C_HALF)));
        g = mul2(c, mul2(c, small(c, C_2), power(c, root, small(c, C_M1))),
                 mul2(c, fn(c, F_ATAN, mul2(c, u, power(c, root, small(c, C_M1)))), angle_factor(c, false)));
        return add2(c, mul2(c, pnum(c, &k1), fn(c, F_LN, ft)), mul2(c, pnum(c, &k2), g));
    }
    if (c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
    return SPARE;
}

/* A test build (tests/ircheck_check.c) defines these to spoil a term before its check, or to take the check away (so
   rule 5's refusals are seen to stand on their own); otherwise the term as built, and closes() */
#ifndef CASIM_IR_PLANT
#define CASIM_IR_PLANT(c, F) (F)
#endif
#ifndef CASIM_IR_CLOSES
#define CASIM_IR_CLOSES(c, F, f) closes(c, F, f)
#endif

/* what the integration needs of partfrac's work area, moved down over its start (rule: arena) */
typedef struct {
    rat poly[PF_N];
    pffac fac[SOLVE_DEG];
    rat pool[SOLVE_DEG];
    int nf;
} irkeep;

/* the arena back to mark, the constants cached since dropped (unparse's twin: they would point into reused room) */
static __attribute__((noinline)) void ir_reset(ctx *c, size_t mark)
{
    c->used = mark;
    for (int j = 0; j < SMALL; j++)
        if (c->small[j] >= mark / 8u) c->small[j] = 0;
    if (c->pi >= mark / 8u) c->pi = 0;
}

/* the room the rational path needs to start at arena: its slot, partfrac's block and work area */
static size_t ir_need(const void *arena)
{
    return SLOT + (size_t)(-(uintptr_t)arena & 7u) + sizeof(pfkeep) + sizeof(pfwork) + 64;
}

/* integrate's table refused eqn: ∫ of it as a rational function, through partfrac (run whole, its arena fresh), a
   term at a time, each term's antiderivative checked against the term by integrate's own check (closes) */
static __attribute__((noinline)) casim_status do_irational(const char *eqn, int var, int angle, char *out, size_t cap,
                                                           void *arena, size_t arena_cap, bool rtl)
{
    size_t room = arena_cap > SLOT ? arena_cap - SLOT : 0, skip, room2, mark, ocap = cap < SLOT ? cap : SLOT;
    char *ans = (char *)arena + room;
    casim_status st;
    ctx c;
    ref wr, tr;
    unsigned char *base;
    irkeep *W;
    rat *T;
    out_t w = {out, ocap, 0, false};
    skip = (size_t)(-(uintptr_t)arena & 7u);
    if (arena_cap < ir_need(arena))
        return CASIM_NOT_INTEGRABLE;            /* partfrac can't start: the table's refusal stands (rule 2) */
    base = (unsigned char *)arena + skip;
    room2 = (room - skip - sizeof(pfkeep)) & ~(size_t)7;
    /* where partfrac keeps its block: pf_work clears its ftext first, so a mark left there says the reader refused
       (bounds, letters, the form) and integrate keeps its NOT_INTEGRABLE (rule 2, #6686); a NO_ROOM from the working
       itself (the arena, or int64) stays NO_ROOM */
    ((pfkeep *)(void *)(base + room2))->ftext[0] = '\x01';     /* no factor text starts with it */
    st = do_partfrac(eqn, var, angle, ans, SLOT, arena, room, rtl);
    if (st == CASIM_NO_ROOM && ((pfkeep *)(void *)(base + room2))->ftext[0] != '\x01') return CASIM_NO_ROOM;
    if (st != CASIM_OK && st != CASIM_TOO_LONG) return CASIM_NOT_INTEGRABLE;
    start(&c, "1", angle, base, room2);
    if (text_marked(eqn)) c.nm |= NM_PW;        /* CAS 019 rule 3: partfrac mixes the whole list */
    c.var = var;
    {
        /* partfrac's work area, compacted to what is needed: each part moved down (to below where it was) */
        size_t m0 = c.used;
        pfwork *P;
        int nf;
        wr = held(&c, sizeof(pfwork));
        if (c.st != CASIM_OK) return CASIM_NO_ROOM;
        P = (pfwork *)(void *)nd(&c, wr);
        W = (irkeep *)(void *)P;
        nf = P->nf;
        memmove(W->poly, P->poly, sizeof W->poly);
        memmove(W->fac, P->fac, sizeof W->fac);
        memmove(W->pool, P->pool, sizeof W->pool);
        W->nf = nf;
        ir_reset(&c, m0 + ((sizeof(irkeep) + 7u) & ~(size_t)7u));
    }
    /* rule 8 (#6708): a common factor cancelled means the reduced function's antiderivative would be defined where
       the integrand isn't (CAS 006's guarantee: X^2÷X stays refused), so the path refuses */
    for (int i = 0; i < W->nf; i++)
        if (W->fac[i].gone) return CASIM_NOT_INTEGRABLE;
    tr = grab(&c, 3 * PF_N * sizeof(rat));
    if (c.st != CASIM_OK) return CASIM_NO_ROOM;
    T = (rat *)(void *)nd(&c, tr);
    mark = c.used;
    if (cap) out[0] = '\0';
    /* two passes: each term checked against its own term by closes(), the arena back after each; then the checked
       terms built again as one sum, printed in integrate's canonical form (rule 7: one answer style, the whole
       sum's order) */
    for (int pass = 0; pass < 2; pass++) {
        ref acc = SPARE, F, f;
        if (rdeg(W->poly) >= 0) {
            /* the polynomial part: Σ q_k X^(k+1)÷(k+1) */
            pzero(T);
            for (int k = rdeg(W->poly); k >= 0; k--) {
                rat t;
                if (k + 1 > SOLVE_DEG) return CASIM_NOT_INTEGRABLE;     /* an X^13 term: past the bound, as before (rule 2) */
                if (!pf_rmake(&t, 1, k + 1) || !pf_rmul(&T[k + 1], &W->poly[k], &t)) return CASIM_NO_ROOM;
            }
            F = poly_tree(&c, T, var);
            if (pass == 0) {
                F = CASIM_IR_PLANT(&c, F);
                f = poly_tree(&c, W->poly, var);
                if (c.st != CASIM_OK || !CASIM_IR_CLOSES(&c, F, f)) return c.st == CASIM_OK || c.st == CASIM_NOT_INTEGRABLE ? CASIM_NOT_INTEGRABLE : c.st;
                ir_reset(&c, mark);
            } else acc = F;
        }
        for (int i = 0; i < W->nf; i++)
            for (int j = 1; j <= W->fac[i].k; j++) {
                pzero(T);
                for (int x = 0; x < W->fac[i].deg; x++) T[x] = W->pool[W->fac[i].off + (j - 1) * W->fac[i].deg + x];
                if (rdeg(T) < 0) continue;
                F = ir_term(&c, &W->fac[i], j, T, T + PF_N, var);
                if (pass == 0) {
                    F = CASIM_IR_PLANT(&c, F);
                    f = mul2(&c, poly_tree(&c, T, var), power(&c, poly_tree(&c, pf_f(&W->fac[i], T + PF_N), var), ir_rat(&c, -j, 1)));
                    if (c.st != CASIM_OK || !CASIM_IR_CLOSES(&c, F, f))
                        return c.st == CASIM_OK || c.st == CASIM_NOT_INTEGRABLE ? CASIM_NOT_INTEGRABLE : c.st;
                    ir_reset(&c, mark);
                } else acc = acc == SPARE ? F : add2(&c, acc, F);
            }
        if (pass == 1) {
            if (c.st != CASIM_OK) return c.st == CASIM_NOT_INTEGRABLE ? CASIM_NOT_INTEGRABLE : c.st;
            if (acc == SPARE) pf_puts(&w, "0");
            else print(&c, &w, canon(&c, acc));
            if (c.st != CASIM_OK) return out[0] = '\0', c.st;
        }
    }
    if (w.full) return out[0] = '\0', CASIM_TOO_LONG;
    return CASIM_OK;
}

/* ---- show steps for integrals of rational functions (CAS 013's second build, rule 10) ----
   work/013-rational-integrals.md §Steps. When integrate's table refuses and the rational path answers: PARTIAL
   FRACTIONS (the integrand as partfrac writes it, partfrac's own pages a level down), each term's integral, then
   integrate's answer. The polynomial part and each 1÷(aX+b)^j are the table's own walks run on their texts (the
   multiple c÷m taken out first, so each piece is the answer's own); a quadratic's parts are this walk's, each CHECK
   proved by closes() before it prints. Nothing is kept between calls: every call counts every page. */

/* this section's own helpers, so integrate's walk and printers keep their inlining (frames unmoved) */
/* pf_term's twin: partfrac's printers keep pf_term inlined */
static __attribute__((noinline)) bool irs_pterm(out_t *w, const rat *num, const rat *f, int j, int var, bool first, rat *ip)
{
    int64_t l = 1, g = 0;
    int dn = rdeg(num), terms = 0;
    rat k;
    for (int i = 0; i <= dn; i++)
        if (num[i].p != 0 && !mul64(&l, l, num[i].q / gcd64(l, num[i].q))) return false;
    pzero(ip);
    for (int i = 0; i <= dn; i++) {
        if (num[i].p != 0 && !mul64(&ip[i].p, num[i].p, l / num[i].q)) return false;
        g = gcd64(g, ip[i].p);
    }
    if (ip[dn].p < 0) g = -g;
    for (int i = 0; i <= dn; i++) ip[i].p /= g, terms += ip[i].p != 0;
    if (!pf_rmake(&k, g, l)) return false;                       /* num = k N */
    if (k.p < 0) pf_puts(w, "-"), k.p = -k.p;
    else if (!first) pf_puts(w, "+");
    if (dn == 0) pf_int(w, k.p);
    else {
        if (k.p != 1) pf_int(w, k.p), pf_puts(w, TIMES);
        if (terms > 1) pf_puts(w, "(");
        pf_ipoly(w, ip, var);
        if (terms > 1) pf_puts(w, ")");
    }
    pf_puts(w, DIVIDE);
    if (k.q != 1) pf_puts(w, "("), pf_int(w, k.q), pf_puts(w, TIMES);
    if (rdeg(f) == 1 && f[0].p == 0 && f[1].p == 1) pf_ipoly(w, f, var);         /* X alone */
    else pf_puts(w, "("), pf_ipoly(w, f, var), pf_puts(w, ")");
    if (j > 1) pf_puts(w, "^"), pf_int(w, j);
    if (k.q != 1) pf_puts(w, ")");
    return true;
}

static __attribute__((noinline)) void irs_show(ctx *c, out_t *w, ref r)
{
    print(c, w, canon(c, r));
}

static __attribute__((noinline)) void irs_zero(rat *p)
{
    for (int k = 0; k < PF_N; k++) p[k].p = 0, p[k].q = 1;
}

static __attribute__((noinline)) void irs_reset(ctx *c, size_t mark)
{
    c->used = mark;
    for (int j = 0; j < SMALL; j++)
        if (c->small[j] >= mark / 8u) c->small[j] = 0;
    if (c->pi >= mark / 8u) c->pi = 0;
}

/* numerator j of factor i, from the compacted pool (irkeep's layout, not pfwork's: pf_get would read the wrong place) */
static void irs_num(const irkeep *W, int i, int j, rat *o)
{
    irs_zero(o);
    for (int x = 0; x < W->fac[i].deg; x++) o[x] = W->pool[W->fac[i].off + (j - 1) * W->fac[i].deg + x];
}

typedef struct {
    int k, at, flags;
    int want;                   /* the page asked for is an answer line, printed last: 1 SUM's, 2 the root's */
    bool skip;                  /* partfrac changed nothing (S2.2): the one term's walk is the root */
    casim_step_info *info;
    out_t *w;
} irs_t;

/* the next page: true when it is the one asked for (w cleared for it) */
static __attribute__((noinline)) bool irs_hit(irs_t *S, int depth, int line, int rule)
{
    if (line == CASIM_STEP_TEMPLATE && (S->flags & CASIM_STEPS_ONE_LINE)) return false;
    if (S->at++ != S->k) return false;
    S->info->depth = depth, S->info->line = line, S->info->rule = rule;
    S->w->n = 0, S->w->full = false;
    if (S->w->cap) S->w->o[0] = '\0';
    return true;
}

/* a term's last line: when the term is the root (S2.2) it is integrate's answer, printed at the end */
static bool irs_last(irs_t *S, int depth, int rule)
{
    if (!S->skip) return irs_hit(S, depth, CASIM_STEP_RESULT, rule);
    if (irs_hit(S, 0, CASIM_STEP_RESULT, rule)) S->want = 2;
    return false;
}

/* another walk's pages as this walk's, down levels lower: the table's on a term's text, or partfrac's */
static __attribute__((noinline)) casim_status irs_sub(irs_t *S, const casim_req *rq, int down, void *arena, size_t cap)
{
    casim_step_info si;
    casim_status st = casim_step(rq, -1, S->flags, &si, NULL, 0, arena, cap);
    if (st != CASIM_OK) return st;
    if (S->k >= S->at && S->k < S->at + si.count) {
        st = casim_step(rq, S->k - S->at, S->flags, S->info, S->w->o, S->w->cap, arena, cap);
        S->info->depth += down;
        if (st != CASIM_OK) return st;
    }
    S->at += si.count;
    return CASIM_OK;
}

/* ")dX" */
static void irs_dx(out_t *w, int var)
{
    char d[4] = {')', 'd', (char)('A' + var), '\0'};
    pf_puts(w, d);
}

/* ∫(text)dX */
static __attribute__((noinline)) void irs_int(out_t *w, const char *text, int var)
{
    pf_puts(w, "\xe2\x88\xab("), pf_puts(w, text), irs_dx(w, var);
}

/* (F), or X alone */
static void irs_f(out_t *w, const rat *f, int var)
{
    if (rdeg(f) == 1 && f[0].p == 0 && f[1].p == 1) pf_ipoly(w, f, var);
    else pf_puts(w, "("), pf_ipoly(w, f, var), pf_puts(w, ")");
}

/* f' = 2a X + b, in parentheses when b is not 0 (a > 0: f's lead is positive) */
static void irs_fprime(out_t *w, int64_t a, int64_t b, int var)
{
    char v[2] = {(char)('A' + var), '\0'};
    if (b) pf_puts(w, "(");
    pf_int(w, 2 * a), pf_puts(w, TIMES), pf_puts(w, v);
    if (b) pf_puts(w, b > 0 ? "+" : "-"), pf_int(w, b > 0 ? b : -b), pf_puts(w, ")");
}

/* +|x| or -|x| */
static __attribute__((noinline)) void irs_signed(out_t *w, const rat *x)
{
    rat a = *x;
    if (a.p < 0) a.p = -a.p, pf_puts(w, "-");
    else pf_puts(w, "+");
    ps_rat(w, &a);
}

/* the term's ∫(term)dX: as partfrac prints the term, or the root's when the term is the root */
static void irs_lhs(irs_t *S, const char *root, const rat *nm, const rat *f, int j, int var, rat *ip)
{
    if (S->skip) irs_int(S->w, root, var);
    else pf_puts(S->w, "\xe2\x88\xab("), irs_pterm(S->w, nm, f, j, var, true, ip), irs_dx(S->w, var);
}

/* each term's integral, with its sign, as partfrac's sum has them (SUM's template) */
static __attribute__((noinline)) bool irs_terms(out_t *w, const irkeep *W, rat *T, int var)
{
    bool first = true;
    if (rdeg(W->poly) >= 0) {
        pf_puts(w, "\xe2\x88\xab("), pf_rpoly(w, W->poly, var), irs_dx(w, var);
        first = false;
    }
    for (int i = 0; i < W->nf; i++)
        for (int j = 1; j <= W->fac[i].k; j++) {
            irs_num(W, i, j, T);
            if (rdeg(T) < 0) continue;
            if (T[rdeg(T)].p < 0) {
                for (int x = 0; x <= rdeg(T); x++) T[x].p = -T[x].p;
                pf_puts(w, "-");
            } else if (!first) pf_puts(w, "+");
            pf_puts(w, "\xe2\x88\xab(");
            if (!irs_pterm(w, T, pf_f(&W->fac[i], T + PF_N), j, var, true, T + 2 * PF_N)) return false;
            irs_dx(w, var);
            first = false;
        }
    return true;
}

/* a linear term c ÷ (m (aX+b)^j) at depth D: CONSTANT MULTIPLE takes c÷m out (none when it is 1), the table's own walk
   on 1÷(aX+b)^j a level down, then canon(c÷m × piece), the answer's own piece. sa, scap: the sub-walk's arena */
static __attribute__((noinline)) casim_status irs_lin(irs_t *S, ctx *c, const pffac *F, int j, const rat *nm, rat *T,
                                                      int D, casim_req *sub, unsigned char *sa, size_t scap,
                                                      const char *root)
{
    rat *f = pf_f(F, T + PF_N);
    bool one = nm[0].p == 1 && nm[0].q == 1;
    out_t tw = {(char *)sub->eqn, SLOT, 0, false};
    casim_status st;
    pf_puts(&tw, "1" DIVIDE), irs_f(&tw, f, c->var);
    if (j > 1) pf_puts(&tw, "^"), pf_int(&tw, j);
    if (tw.full) return CASIM_NO_ROOM;
    if (!one && irs_hit(S, D, CASIM_STEP_TEMPLATE, CASIM_RULE_CONSTANT_MULTIPLE)) {
        irs_lhs(S, root, nm, f, j, c->var, T + 2 * PF_N), pf_puts(S->w, " = ");
        ps_times(S->w, &nm[0]), irs_int(S->w, sub->eqn, c->var);
    }
    if ((st = irs_sub(S, sub, one ? D : D + 1, sa, scap)) != CASIM_OK) return st;
    if (!one && irs_last(S, D, CASIM_RULE_CONSTANT_MULTIPLE)) {
        irs_lhs(S, root, nm, f, j, c->var, T + 2 * PF_N), pf_puts(S->w, " = ");
        irs_show(c, S->w, ir_term(c, F, j, nm, T + 2 * PF_N, c->var));
    }
    return c->st;
}

/* A test build (tests/ircheck_check.c) defines these to spoil a quadratic part's antiderivative before its proof, or
   to take the proof away; otherwise the part as built, and closes() */
#ifndef CASIM_IRS_PLANT
#define CASIM_IRS_PLANT(c, F) (F)
#endif
#ifndef CASIM_IRS_CLOSES
#define CASIM_IRS_CLOSES(c, F, f) closes(c, F, f)
#endif

/* a quadratic term (B X + C) ÷ (m f), f = aX^2 + bX + c with no real root, at depth D: SPLIT into k1 (2aX+b) ÷ f and
   k2 1 ÷ f (with one part, CONSTANT MULTIPLE, or nothing when its multiple is 1), LOG DERIVATIVE, COMPLETE THE SQUARE
   (but for X^2 + k, S2.3), ARCTANGENT. Each part's antiderivative is proved by closes() on every call, before any of
   its lines prints: one that doesn't close refuses the walk (NO_ROOM, softly: integrate's answer stands). */
static __attribute__((noinline, cold)) casim_status irs_quad(irs_t *S, ctx *c, const pffac *F, const rat *nm, rat *T, int D,
                                                       const char *root)
{
    int var = c->var, rs, dn;
    int64_t a = F->f[2], b = F->f[1], bb, ac, Dq, a4;
    rat *f = pf_f(F, T + PF_N), k1, k2, h, kk, t, z[2] = {{1, 1}, {0, 1}};
    char u[2] = {(char)(var == 'U' - 'A' ? 'V' : 'U'), '\0'};
    bool two, unit, square = !(b == 0 && a == 1);
    size_t mark = c->used;
    ref Fp, fp;
    if (!mul64(&bb, b, b) || !mul64(&ac, 4 * a, F->f[0]) || !add64(&Dq, bb, -ac) || !mul64(&a4, 4 * a, a) ||
        !pf_rmake(&t, 1, 2 * a) || !pf_rmul(&k1, &nm[1], &t) || !pf_rmake(&t, -b, 1) || !pf_rmul(&t, &t, &k1) ||
        !pf_radd(&k2, &nm[0], &t) || !pf_rmake(&h, b, 2 * a) || !pf_rmake(&kk, -Dq, a4))
        return CASIM_NO_ROOM;
    two = k1.p && k2.p;
    unit = !two && (k1.p ? k1.p == k1.q : k2.p == k2.q);
    rs = two ? CASIM_RULE_SPLIT : CASIM_RULE_CONSTANT_MULTIPLE;
    dn = unit ? D : D + 1;
    if (!unit && irs_hit(S, D, CASIM_STEP_TEMPLATE, rs)) {
        irs_lhs(S, root, nm, f, 1, var, T + 2 * PF_N), pf_puts(S->w, " = ");
        if (k1.p) {
            ps_times(S->w, &k1), pf_puts(S->w, "\xe2\x88\xab("), irs_fprime(S->w, a, b, var);
            pf_puts(S->w, DIVIDE), irs_f(S->w, f, var), irs_dx(S->w, var);
        }
        if (k2.p) {
            if (k1.p && k2.p > 0) pf_puts(S->w, "+");
            ps_times(S->w, &k2), pf_puts(S->w, "\xe2\x88\xab(1" DIVIDE), irs_f(S->w, f, var), irs_dx(S->w, var);
        }
    }
    if (k1.p) {
        /* ∫ (2aX+b) ÷ f = LN(f), f > 0 everywhere */
        rat *d = T + 2 * PF_N;
        irs_zero(d), d[1].p = 2 * a, d[0].p = b;
        Fp = fn(c, F_LN, poly_tree(c, f, var));
        fp = mul2(c, poly_tree(c, d, var), power(c, poly_tree(c, f, var), small(c, C_M1)));
        Fp = CASIM_IRS_PLANT(c, Fp);
        if (c->st != CASIM_OK) return c->st;
        if (!CASIM_IRS_CLOSES(c, Fp, fp)) return c->st == CASIM_OK || c->st == CASIM_NOT_INTEGRABLE ? CASIM_NO_ROOM : c->st;
        if (irs_hit(S, dn, CASIM_STEP_TEMPLATE, CASIM_RULE_LOG_DERIVATIVE)) {
            pf_puts(S->w, "\xe2\x88\xab("), irs_fprime(S->w, a, b, var), pf_puts(S->w, DIVIDE), irs_f(S->w, f, var);
            irs_dx(S->w, var), pf_puts(S->w, " = \xe2\x88\xab(1" DIVIDE), pf_puts(S->w, u), pf_puts(S->w, ")d");
            pf_puts(S->w, u), pf_puts(S->w, ", "), pf_puts(S->w, u), pf_puts(S->w, "="), pf_ipoly(S->w, f, var);
        }
        if (irs_hit(S, dn, CASIM_STEP_RESULT, CASIM_RULE_CHECK)) {
            pf_puts(S->w, "d/d"), ps_letter(S->w, var), pf_puts(S->w, "("), irs_show(c, S->w, Fp);
            pf_puts(S->w, ") = "), irs_fprime(S->w, a, b, var), pf_puts(S->w, DIVIDE), irs_f(S->w, f, var);
        }
        if (unit ? irs_last(S, dn, CASIM_RULE_LOG_DERIVATIVE) : irs_hit(S, dn, CASIM_STEP_RESULT, CASIM_RULE_LOG_DERIVATIVE)) {
            pf_puts(S->w, "\xe2\x88\xab("), irs_fprime(S->w, a, b, var), pf_puts(S->w, DIVIDE), irs_f(S->w, f, var);
            irs_dx(S->w, var), pf_puts(S->w, " = "), irs_show(c, S->w, Fp);
        }
        irs_reset(c, mark);
    }
    if (k2.p) {
        /* ∫ 1 ÷ f, as ir_term builds it (the angle factor in DEG and GRAD) */
        Fp = ir_term(c, F, 1, z, T + 2 * PF_N, var);
        fp = power(c, poly_tree(c, f, var), small(c, C_M1));
        Fp = CASIM_IRS_PLANT(c, Fp);
        if (c->st != CASIM_OK) return c->st == CASIM_NOT_INTEGRABLE ? CASIM_NO_ROOM : c->st;
        if (!CASIM_IRS_CLOSES(c, Fp, fp)) return c->st == CASIM_OK || c->st == CASIM_NOT_INTEGRABLE ? CASIM_NO_ROOM : c->st;
        if (square && irs_hit(S, dn, CASIM_STEP_RESULT, CASIM_RULE_COMPLETE_SQUARE)) {
            pf_ipoly(S->w, f, var), pf_puts(S->w, "=");
            if (a != 1) pf_int(S->w, a), pf_puts(S->w, TIMES "(");
            if (h.p) pf_puts(S->w, "(");
            ps_letter(S->w, var);
            if (h.p) irs_signed(S->w, &h), pf_puts(S->w, ")");
            pf_puts(S->w, "^2+"), ps_rat(S->w, &kk);
            if (a != 1) pf_puts(S->w, ")");
        }
        if (square && irs_hit(S, dn, CASIM_STEP_TEMPLATE, CASIM_RULE_ARCTANGENT)) {
            pf_puts(S->w, "\xe2\x88\xab(1" DIVIDE), irs_f(S->w, f, var), irs_dx(S->w, var);
            pf_puts(S->w, " = \xe2\x88\xab(1" DIVIDE "("), pf_puts(S->w, u), pf_puts(S->w, "^2+"), ps_rat(S->w, &kk);
            pf_puts(S->w, "))d"), pf_puts(S->w, u);
            if (a != 1) pf_puts(S->w, DIVIDE), pf_int(S->w, a);
            pf_puts(S->w, ", "), pf_puts(S->w, u), pf_puts(S->w, "="), ps_letter(S->w, var);
            if (h.p) irs_signed(S->w, &h);
        }
        if (irs_hit(S, dn, CASIM_STEP_RESULT, CASIM_RULE_CHECK)) {
            pf_puts(S->w, "d/d"), ps_letter(S->w, var), pf_puts(S->w, "("), irs_show(c, S->w, Fp);
            pf_puts(S->w, ") = 1" DIVIDE), irs_f(S->w, f, var);
        }
        if (unit ? irs_last(S, dn, CASIM_RULE_ARCTANGENT) : irs_hit(S, dn, CASIM_STEP_RESULT, CASIM_RULE_ARCTANGENT)) {
            pf_puts(S->w, "\xe2\x88\xab(1" DIVIDE), irs_f(S->w, f, var), irs_dx(S->w, var), pf_puts(S->w, " = ");
            irs_show(c, S->w, Fp);
        }
        irs_reset(c, mark);
    }
    if (!unit && irs_last(S, D, rs)) {
        irs_lhs(S, root, nm, f, 1, var, T + 2 * PF_N), pf_puts(S->w, " = ");
        irs_show(c, S->w, ir_term(c, F, 1, nm, T + 2 * PF_N, var));
    }
    return c->st;
}

/* an answer line, ∫(text)dX = integrate's answer: the answer into out with the whole arena, then moved right for its
   left side (SUM's: partfrac's text, into the arena's top slot; the root's: the integrand as typed, which is rq's repl
   in a reduced walk, want 3) */
static __attribute__((noinline)) casim_status irs_answer(const casim_req *rq, int want, char *out, size_t cap,
                                                         void *arena, size_t arena_cap, char *txt, size_t room)
{
    bool rtl = rq->model == CASIM_MODEL_STU;
    const char *mid = rq->eqn;
    size_t n, m, p;
    casim_status st = do_irational(rq->eqn, rq->var, rq->angle, out, cap, arena, arena_cap, rtl);
    if (st != CASIM_OK) return st;
    if (want == 3) mid = rq->repl;
    if (want == 1) {
        if (do_partfrac(rq->eqn, rq->var, rq->angle, txt, SLOT, arena, room, rtl) != CASIM_OK) return out[0] = '\0', CASIM_NO_ROOM;
        mid = txt;
    }
    n = strlen(out), m = strlen(mid), p = 4 + m + 3 + 3;    /* "∫(" text ")dX" " = " */
    if (p + n + 1 > cap) return out[0] = '\0', CASIM_TOO_LONG;
    memmove(out + p, out, n + 1);
    memcpy(out, "\xe2\x88\xab(", 4);
    memcpy(out + 4, mid, m);
    out[4 + m] = ')', out[5 + m] = 'd', out[6 + m] = (char)('A' + rq->var);
    memcpy(out + 7 + m, " = ", 3);
    return CASIM_OK;
}

#define IRS_REDUCED (1 << 30)   /* flags, inside the walk only: rq's eqn is cancel's reduced form of its repl (rule 8) */

/* tc: integrate's walk's context, which refused (do_isteps): its arena is this walk's (aligned, as start() took it); o:
   its out and cap. Six arguments, so casim_step passes none on the stack (its frame unmoved). With IRS_REDUCED (rule 8
   amended, irs_refused), the walk of the reduced form, its first page ∫(typed)dX = ∫(reduced)dX and its root line the
   typed integrand's; where the reduced form's rational path refuses (integrate answers it by that path only), the
   typed integrand's search walk */
static __attribute__((noinline)) casim_status do_irsteps(const casim_req *rq, int k, int flags, casim_step_info *info,
                                                         const out_t *o, const ctx *tc)
{
    char *out = o->o;
    bool red = (flags & IRS_REDUCED) != 0;      /* the request and its text above the walk's arena */
    size_t cap = o->cap, arena_cap = red ? (size_t)((const unsigned char *)rq - tc->mem) : tc->cap;
    void *arena = tc->mem;
    irs_t S;
    out_t w = {out, cap, 0, false};
    casim_req sub = *rq;
    casim_status st;
    size_t room = arena_cap > SLOT ? arena_cap - SLOT : 0, skip, room2;
    char *txt = (char *)arena + room;           /* partfrac's text, then each term's: the arena's top slot */
    bool rtl = rq->model == CASIM_MODEL_STU;
    int var = rq->var, nt, D;
    ctx c;
    irkeep *W;
    rat *T;
    memset(info, 0, sizeof *info);
    if (cap) out[0] = '\0';
    flags &= ~IRS_REDUCED;
    /* integrate's answer, or its refusal, with the whole arena (a slot kept at the top cost 94 DEG answers' walks in
       the prototype); a small out borrows the slot */
    st = cap >= SLOT ? do_irational(rq->eqn, var, rq->angle, out, cap, arena, arena_cap, rtl)
                     : do_irational(rq->eqn, var, rq->angle, txt, SLOT, arena, room, rtl);
    if (red && st != CASIM_OK) {
        /* the reduced form's rational path refused: the typed integrand's own walk, the search's (ir_parts' order) */
        sub.eqn = rq->repl, sub.repl = NULL;
        if (cap) out[0] = '\0';
        return info->line = flags, ib_walk(&sub, k, info, out, cap, arena, tc->cap);
    }
    /* CAS 017 rule 8: when the rational path refuses too, substitution and parts' walk */
    if (st == CASIM_NOT_INTEGRABLE && ir_cancels(rq->eqn, var, rq->angle, arena, arena_cap, rtl)) return st;    /* rule 8 */
    if (st != CASIM_OK) return st == CASIM_NOT_INTEGRABLE ? (info->line = flags, ib_walk(rq, k, info, out, cap, arena, arena_cap)) : st;
    if (do_partfrac(rq->eqn, var, rq->angle, txt, SLOT, arena, room, rtl) != CASIM_OK) return CASIM_NO_ROOM;
    S.k = k, S.at = 0, S.flags = flags, S.info = info, S.w = &w, S.want = 0;
    /* S2.2: partfrac changed nothing when its answer and the integrand have one canonical form */
    start(&c, rq->eqn, rq->angle, arena, room);
    c.var = var, c.rtl = rtl, c.opaque = true;
    {
        ref x = canon(&c, parse(&c)), y;
        c.s = txt;
        y = canon(&c, parse(&c));
        if (c.st != CASIM_OK) return CASIM_NO_ROOM;
        S.skip = cmp(&c, x, y) == 0;
    }
    if (red && irs_hit(&S, 0, CASIM_STEP_TEMPLATE, CASIM_RULE_COMMON_FACTOR))
        irs_int(&w, rq->repl, var), pf_puts(&w, " = "), irs_int(&w, rq->eqn, var);
    if (!S.skip) {
        if (irs_hit(&S, 0, CASIM_STEP_TEMPLATE, CASIM_RULE_PARTIAL_FRACTIONS))
            irs_int(&w, rq->eqn, var), pf_puts(&w, " = "), irs_int(&w, txt, var);
        sub.op = CASIM_PARTFRAC;
        if ((st = irs_sub(&S, &sub, 1, arena, arena_cap)) != CASIM_OK) return st;
    }
    /* the terms: partfrac whole again (its pages used the arena), its work area compacted as do_irational's */
    if (do_partfrac(rq->eqn, var, rq->angle, txt, SLOT, arena, room, rtl) != CASIM_OK) return CASIM_NO_ROOM;
    skip = (size_t)(-(uintptr_t)arena & 7u);
    room2 = (room - skip - sizeof(pfkeep)) & ~(size_t)7;
    start(&c, "1", rq->angle, (unsigned char *)arena + skip, room2);
    c.var = var, c.rtl = rtl, c.opaque = true;
    {
        size_t m0 = c.used;
        ref wr = held(&c, sizeof(pfwork));
        pfwork *P;
        int nf;
        if (c.st != CASIM_OK) return CASIM_NO_ROOM;
        P = (pfwork *)(void *)nd(&c, wr);
        W = (irkeep *)(void *)P;
        nf = P->nf;
        memmove(W->poly, P->poly, sizeof W->poly);
        memmove(W->fac, P->fac, sizeof W->fac);
        memmove(W->pool, P->pool, sizeof W->pool);
        W->nf = nf;
        irs_reset(&c, m0 + ((sizeof(irkeep) + 7u) & ~(size_t)7u));
        wr = grab(&c, 3 * PF_N * sizeof(rat));
        if (c.st != CASIM_OK) return CASIM_NO_ROOM;
        T = (rat *)(void *)nd(&c, wr);
    }
    nt = rdeg(W->poly) >= 0;
    for (int i = 0; i < W->nf; i++)
        for (int j = 1; j <= W->fac[i].k; j++) {
            irs_num(W, i, j, T);
            nt += rdeg(T) >= 0;
        }
    D = S.skip ? 0 : nt > 1 ? 2 : 1;
    if (!S.skip && nt > 1 && irs_hit(&S, 1, CASIM_STEP_TEMPLATE, CASIM_RULE_SUM))
        irs_int(&w, txt, var), pf_puts(&w, " = "), irs_terms(&w, W, T, var);
    sub.op = CASIM_INTEGRATE, sub.eqn = txt;
    if (rdeg(W->poly) >= 0) {
        out_t tw = {txt, SLOT, 0, false};
        pf_rpoly(&tw, W->poly, var);
        if ((st = irs_sub(&S, &sub, D, c.mem + c.used, c.top - c.used)) != CASIM_OK) return st;
    }
    for (int i = 0; i < W->nf; i++)
        for (int j = 1; j <= W->fac[i].k; j++) {
            size_t mark = c.used;
            irs_num(W, i, j, T);
            if (rdeg(T) < 0) continue;
            if (W->fac[i].deg == 1) st = irs_lin(&S, &c, &W->fac[i], j, T, T, D, &sub, c.mem + c.used, c.top - c.used, rq->eqn);
            else st = irs_quad(&S, &c, &W->fac[i], T, T, D, rq->eqn);
            if (st != CASIM_OK) return st == CASIM_NOT_INTEGRABLE ? CASIM_NO_ROOM : st;
            irs_reset(&c, mark);
        }
    if (!S.skip) {
        if (nt > 1 && irs_hit(&S, 1, CASIM_STEP_RESULT, CASIM_RULE_SUM)) S.want = 1;
        if (irs_hit(&S, 0, CASIM_STEP_RESULT, CASIM_RULE_PARTIAL_FRACTIONS)) S.want = 2;
    } else if (red && rdeg(W->poly) >= 0 && irs_hit(&S, 0, CASIM_STEP_RESULT, CASIM_RULE_COMMON_FACTOR)) {
        S.want = 2;     /* the one term is the polynomial, its walk the table's, whose root line names the reduced form */
    }
    info->count = S.at;
    if (k < 0) return CASIM_OK;
    if (k >= S.at) return CASIM_BAD_ARG;
    if (S.want) return irs_answer(rq, red && S.want == 2 ? 3 : S.want, out, cap, arena, arena_cap, txt, room);
    if (w.full) return out[0] = '\0', CASIM_TOO_LONG;
    return CASIM_OK;
}

/* integrate's table refused (do_isteps, inlined in casim_step): this walk. Five arguments, flags riding in info's line
   (do_isteps cleared info and set nothing since), from one expression with finish: measured on the S3, the other
   placements moved casim_step's frame from 240 (six or more arguments 256; a separate line, or this call in finish's
   place, 224) */
/* rule 8 amended (abacus #8494, #8510), as ir_parts answers first: where a factor cancelled and no removed value is a
   hole, the request for the reduced form's walk, it and its text at the arena's top (the walk below them); else NULL.
   Out of line, so its work isn't on the stack under the walk */
static __attribute__((noinline)) casim_req *irs_reduce(const casim_req *rq, const ctx *tc)
{
    size_t cap = tc->cap, keep = SLOT + ((sizeof(casim_req) + 7u) & ~(size_t)7u), room;
    bool rtl = rq->model == CASIM_MODEL_STU;
    casim_req *g;
    char *txt, *rows;
    if (cap <= keep + 5 * SLOT) return NULL;
    room = (cap - keep) & ~(size_t)7u;
    g = (casim_req *)(void *)(tc->mem + room);
    txt = (char *)(g + 1);
    if (do_poly(CASIM_CANCEL, rq->eqn, rq->var, NULL, rq->angle, txt, SLOT, tc->mem, room, rtl, false) != CASIM_OK ||
        !(rows = strchr(txt, ';')) || ir_cancels(rq->eqn, rq->var, rq->angle, tc->mem, room, rtl))
        return NULL;
    *rows = '\0';
    *g = *rq, g->eqn = txt, g->repl = rq->eqn;
    return g;
}

/* the reduced form's walk where there is one (irs_reduce), else the typed integrand's */
static __attribute__((noinline)) casim_status irs_refused(const casim_req *rq, int k, casim_step_info *info,
                                                          const out_t *o, ctx *tc)
{
    const casim_req *g = irs_reduce(rq, tc);
    return do_irsteps(g ? g : rq, k, info->line | (g ? IRS_REDUCED : 0), info, o, tc);
}

/* ---- Taylor polynomials (unit CAS 014) ----
   For k = 0..n: f^(k) valued exactly at a as a definite integral's bound is (check_rewrite, CAS 008's exact values),
   divided by k!; then the next derivative, derive's own (so DEG and GRAD carry their factor by the chain rule). Each
   step compacts the arena down to the derivative and the coefficients so far, so it holds one step at a time. The
   answer is printed in the Taylor spelling (rule 6), not as one canonical sum. */

#define TAYLOR_MAX 12
#define TAYLOR_TEXT 384      /* a derivative's text, twice at the arena's top: past it, NO_ROOM */
#define TAYLOR_TEXT_BIG 1024 /* CAS 016 rule 4: in an arena of TAYLOR_BIG_ARENA or more (the host's and the web's, not
                                the calculator's 8 KB, where a bigger buffer answers fewer: docs/language.md) */
#define TAYLOR_BIG_ARENA 16384

/* ---- CAS 023: conditions shown under limit and taylor answers (work/023-conditions.md; Michael's ruling, #9428) ----
   An answer that holds only where a letter expression e isn't 0 is given with that condition as a row after "; ", as CAS
   018 rule 4b's sums are; where e is LN's, LOG's or SQRT's argument or a fractional power's base, the condition is e > 0
   (rule 4). The conditions are kept as expressions while the answer is made, each once (e > 0 says e ≠ 0 too), and are
   written as rows at the end, solved for their letter where that is plain (rule 3) */

#define SM_GROUPS 4                     /* the sums' ratios */
#define SM_ROWS (2 * SM_GROUPS)

/* rule 4b: a condition row, l ≠ r ('!'), l < r or l > r */
typedef struct {
    ref l, r;
    char op;
    char gw;                            /* CAS 036: 1, a row that gives way at the cap (td_gw; 2 and 4 its marks) */
    int letter;                         /* its order: the letter solved for, or 26 for B itself */
} smrow;

static void sm_row(ctx *c, smrow *rows, int *n, ref l, char op, ref r, int letter);
static bool sm_mono(ctx *c, ref B, rat *k, int *L, int *m);
static ref ib_canon(ctx *c, ref r);
static ref ib_neg(ctx *c, ref r);

#define CD_MAX 6                        /* conditions kept; past it NO_ROOM, as past the sums' SM_ROWS rows */

typedef struct {
    ref e[CD_MAX];
    char op[CD_MAX];                    /* '!': e ≠ 0; '>': e > 0; 'g': e ≥ 0 (CAS 038's solve) */
    char eq57;                          /* CAS 057's line: a row that always holds is left out (ls_note, abacus #25194);
                                           in the padding before n, so cdset keeps its size */
    int n;
} cdset;

/* e ≠ 0 ('!'), e > 0 ('>') or e ≥ 0 ('g'), e free of var and holding a letter, kept once (two of them say e > 0) */
static __attribute__((noinline)) void cd_note(ctx *c, cdset *S, ref e, char op, int var)
{
    if (c->st != CASIM_OK || !e) return;
    e = canon(c, e);
    if (c->st != CASIM_OK || contains(c, e, var) || !any_letter(c, e)) return;
    for (int i = 0; i < S->n; i++)
        if (cmp(c, S->e[i], e) == 0) {
            if (op != S->op[i]) S->op[i] = '>';
            return;
        }
    if (S->n == CD_MAX) {
        c->st = CASIM_NO_ROOM;
        return;
    }
    S->e[S->n] = e, S->op[S->n++] = op;
}

/* e as k × L^m + c0 of one letter L (m > 0) */
static bool cd_mono(ctx *c, ref e, rat *k, int *L, int *m, rat *c0)
{
    ref t = e;
    *c0 = (rat){0, 1};
    if (nd(c, e)->kind == K_ADD && nd(c, e)->n == 2) {
        ref t0 = list(c, nd(c, e)->a)[0], t1 = list(c, nd(c, e)->a)[1];
        if (is_num(c, t0)) *c0 = *val(c, t0), t = t1;
        else if (is_num(c, t1)) *c0 = *val(c, t1), t = t0;
        else return false;
    }
    return sm_mono(c, t, k, L, m) && *m > 0;
}

/* |t|^(1/m) as canon prints it (m may be negative: the sums' X^(-K)) */
static ref cd_root(ctx *c, rat t, int m)
{
    rat e = {1, m};
    if (t.p < 0) t.p = -t.p;
    if (e.q < 0) e.p = -e.p, e.q = -e.q;
    return ib_canon(c, power(c, num(c, &t), num(c, &e)));
}

/* L^m = t's real roots as rows L≠root (CAS 018 rule 4b's): m odd, one; m even, two when t > 0, none when t < 0 */
static void cd_roots(ctx *c, smrow *rows, int *n, int L, int m, rat t)
{
    ref u = cd_root(c, t, m);
    if (m % 2) sm_row(c, rows, n, leaf(c, K_VAR, L), '!', t.p < 0 ? ib_canon(c, ib_neg(c, u)) : u, L);
    else if (t.p > 0) {
        sm_row(c, rows, n, leaf(c, K_VAR, L), '!', ib_canon(c, ib_neg(c, u)), L);
        sm_row(c, rows, n, leaf(c, K_VAR, L), '!', u, L);
    }
}

/* e ≠ 0 as rows (rule 3): a product's letter factors each, a power's base, k L^m + c0 solved for L (CAS 018 rule 4b's
   roots of L^m = -c0÷k: one for m odd, two or none for m even), else e≠0 */
static void cd_ne(ctx *c, smrow *rows, int *n, ref e)
{
    rat k, c0, t;
    int L, m;
    if (c->st != CASIM_OK || !any_letter(c, e)) return;     /* a constant factor: not 0 (CAS 022) */
    if (nd(c, e)->kind == K_MUL) {
        for (int i = 0; i < nd(c, e)->n; i++) cd_ne(c, rows, n, list(c, nd(c, e)->a)[i]);
        return;
    }
    if (nd(c, e)->kind == K_POW && is_num(c, nd(c, e)->b)) {
        cd_ne(c, rows, n, nd(c, e)->a);
        return;
    }
    if (!cd_mono(c, e, &k, &L, &m, &c0)) {
        sm_row(c, rows, n, e, '!', small(c, C_0), 26);
        return;
    }
    if (c0.p == 0) {
        sm_row(c, rows, n, leaf(c, K_VAR, L), '!', small(c, C_0), L);
        return;
    }
    if (!rat_mul(&t, &(rat){-c0.p, c0.q}, &(rat){k.p < 0 ? -k.q : k.q, k.p < 0 ? -k.p : k.p})) {
        sm_row(c, rows, n, e, '!', small(c, C_0), 26);
        return;
    }
    cd_roots(c, rows, n, L, m, t);
}

/* e > 0 as rows (rule 4, solved as rule 3 solves): k L^m + c0 > 0 is L^m > t (k > 0) or < t (k < 0), t = -c0÷k: m odd,
   L > or < t's root; m even, ABS(L) > or < it, L≠0 when t is 0 and k > 0, none when it always holds; else e>0 */
static void cd_gt(ctx *c, smrow *rows, int *n, ref e)
{
    rat k, c0, t;
    int L, m;
    if (c->st != CASIM_OK) return;
    if (cd_mono(c, e, &k, &L, &m, &c0) &&
        rat_mul(&t, &(rat){-c0.p, c0.q}, &(rat){k.p < 0 ? -k.q : k.q, k.p < 0 ? -k.p : k.p})) {
        ref x = leaf(c, K_VAR, L);
        if (m % 2) {
            ref u = cd_root(c, t, m);
            sm_row(c, rows, n, x, k.p > 0 ? '>' : '<', t.p < 0 ? ib_canon(c, ib_neg(c, u)) : u, L);
            return;
        }
        if (k.p > 0 && t.p < 0) return;                      /* K^2+1 > 0 always */
        if (k.p > 0 && t.p == 0) {
            sm_row(c, rows, n, x, '!', small(c, C_0), L);     /* K^2 > 0: K≠0 (abacus #9493) */
            return;
        }
        if (t.p > 0) {
            sm_row(c, rows, n, fn(c, F_ABS, x), k.p > 0 ? '>' : '<', cd_root(c, t, m), L);
            return;
        }
    }
    sm_row(c, rows, n, e, '>', small(c, C_0), 26);
}

/* rows into w ("; " before each; lead: before the first too); a ≠ row that a > or < row with its l and r says is left
   out (rule 4: K>0 says K≠0). The sums' rows (CAS 018 rule 4b) and these */
static __attribute__((noinline)) void rows_put(ctx *c, out_t *w, const smrow *rows, int n, bool lead)
{
    for (int i = 0, first = 1; i < n && c->st == CASIM_OK; i++) {
        bool said = false;                                    /* L > r, or L < r, says L ≠ r (rule 4) */
        for (int j = 0; j < n && rows[i].op == '!'; j++)
            said = said || ((rows[j].op == '<' || rows[j].op == '>') && cmp(c, rows[j].l, rows[i].l) == 0 &&
                            cmp(c, rows[j].r, rows[i].r) == 0);
        if (said) continue;
        if (!first || lead) puts_(w, "; ");
        first = 0;
        print(c, w, rows[i].l);
        puts_(w, rows[i].op == '!' ? "\xe2\x89\xa0" : rows[i].op == '<' ? "<" : rows[i].op == 'g' ? "\xe2\x89\xa5"
                 : rows[i].op == 'l' ? "\xe2\x89\xa4" : ">");
        print(c, w, rows[i].r);
    }
}

/* the conditions as rows into w, after the answer */
static __attribute__((noinline)) void cd_print(ctx *c, out_t *w, const cdset *S, bool lead)
{
    smrow rows[SM_ROWS];
    int n = 0;
    for (int i = 0; i < S->n && c->st == CASIM_OK; i++)
        if (S->op[i] == '>') cd_gt(c, rows, &n, S->e[i]);
        else cd_ne(c, rows, &n, S->e[i]);
    rows_put(c, w, rows, n, lead);
}

/* ls_solve's answer, or its refusal, as do_solve ends (out of line: do_solve's frame stays) */
static __attribute__((noinline)) casim_status ls_end(ctx *c, out_t *w)
{
    if (w->full && c->st == CASIM_OK) c->st = CASIM_TOO_LONG;
    return c->st == CASIM_OK ? CASIM_OK : finish(c, SPARE, w->o, w->cap);
}

static void td_rows(ctx *c, smrow *rows, int *n, ref u, char k);

/* D's conditions at var = x (x 0: as they are) into S, each once (u≠0 and u≥0 say u>0): u≠0 by its factors once x is
   in (td_canon's, again), u≠1, u>0, u≥0, u≥1 and COS(u)≠0. One without var or a letter that fails is UNDEFINED (c->st),
   as in sum, limit and defint; false where one holding var fails at x (the text has no value at the one answer, and a
   value elsewhere), where one can't be written (ABS(u)≤1, ABS(u)<1) or its sign isn't known */
static __attribute__((noinline)) bool ls_note(ctx *c, cdset *S, const tdc *D, int var, ref x)
{
    for (int j = 0; j < D->n && c->st == CASIM_OK; j++) {
        char kd = D->k[j];
        ref u = x ? ib_at(c, D->u[j], var, x) : D->u[j];
        if (c->st != CASIM_OK || kd == 'a' || kd == 'h') return c->st != CASIM_OK;
        if (S->eq57 && (kd == '>' || kd == 'g') && (td_pos(c, u) || (kd == 'g' && nd(c, u)->kind == K_POW &&
            is_num(c, nd(c, u)->b) && val(c, nd(c, u)->b)->q == 1 && !(val(c, nd(c, u)->b)->p & 1))))
            continue;                                                   /* EXP(A)>0, (B-1)^2≥0 */
        if (!any_letter(c, u)) {
            int s = td_const(c, u, kd);
            if (s == 1 && x && !contains(c, D->u[j], var)) c->st = td_fail(c, kd);
            else if (s) return false;
            continue;
        }
        if (x && kd == '!') {
            tdset T = {&u, &u, &kd, 1, 1, -1, {0}, {0}, {0}};
            tdc E;
            if (!td_entry(c, &T, 0, &E, -1) || !ls_note(c, S, &E, var, 0)) return c->st != CASIM_OK;
            continue;
        }
        if (kd == 'n' || kd == '1') u = add2(c, u, small(c, C_M1));
        cd_note(c, S, kd == 't' ? fn(c, F_COS, u) : u, kd == '>' || kd == 'g' ? kd : kd == '1' ? 'g' : '!', var);
    }
    return true;
}

/* S as rows after the answer, solved for their letter as CAS 035's are (td_rows): a ≥ or ≤ row with a ≠ row of the same
   sides is > or < (A≠0 and A≤0 are A<0; rows_put leaves out the ≠) */
/* CAS 041 ruling 6: e's constant factors that a row can drop, a number above 0 and π's powers (any number but 0 for a
   ≠ row), so 3×V÷4÷π≥0 is V≥0; e itself where it has none, or nothing else */
static __attribute__((noinline)) ref ls_unit(ctx *c, ref e, char op)
{
    ref keep;
    int n, k = 0;
    if (nd(c, e)->kind != K_MUL) return e;
    n = nd(c, e)->n;
    if (!(keep = grab(c, (size_t)n * sizeof(ref)))) return e;
    for (int i = 0; i < n; i++) {
        ref u = list(c, nd(c, e)->a)[i];
        const node *x = nd(c, u);
        bool pi = x->kind == K_PI || (x->kind == K_POW && nd(c, x->a)->kind == K_PI && is_num(c, x->b));
        if (pi || (is_num(c, u) && (op == '!' ? val(c, u)->p != 0 : val(c, u)->p > 0))) continue;
        list(c, keep)[k++] = u;
    }
    return k == n || k == 0 ? e : k == 1 ? list(c, keep)[0] : mul(c, list(c, keep), k);
}

static __attribute__((noinline)) void ls_print(ctx *c, out_t *w, const cdset *S)
{
    smrow rows[SM_ROWS];
    int n = 0;
    for (int i = 0; i < S->n && c->st == CASIM_OK; i++) td_rows(c, rows, &n, ls_unit(c, S->e[i], S->op[i]), S->op[i]);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n && (rows[i].op == 'g' || rows[i].op == 'l'); j++)
            if (rows[j].op == '!' && cmp(c, rows[i].l, rows[j].l) == 0 && cmp(c, rows[i].r, rows[j].r) == 0)
                rows[i].op = rows[i].op == 'g' ? '>' : '<';
    rows_put(c, w, rows, n, true);
}

/* ---- CAS 040 (work/cas040.md): a coefficient that is 0 where canon can't see it ----
   a (free of var) at six fixed points, letter l (n = l+1) at point j being ±(R n + K)÷(n + D), each read by rule 8's
   bound as lm_sgn reads a sign. True, with c->st NOT_NUMERIC, where a reads 0 at one point or more and is shown not 0
   at none: solve refuses (CAS 022 rule 1: a value is never taken as 0 from its digits). A point with no value
   (UNDEFINED, not real) or one s_eval can't read (IP, a function in an exponent) counts neither way */
static __attribute__((noinline)) bool ls_zero(ctx *c, ref a)
{
    static const uint8_t PT[6][3] = {{1, 1, 9}, {1, 3, 5}, {2, 7, 3}, {6, 13, 2}, {47, 100, 3}, {53, 22, 1}};
    size_t mark = c->used;
    int z = 0;
    for (int j = 0; j < 6; j++) {
        ref u = a;
        abn x, b;
        for (int l = 0; l < 26 && c->st == CASIM_OK; l++)
            if (contains(c, u, l)) {
                int n = l + 1;                                  /* ir_rat: pw's mark, if any, prints nothing here */
                u = ib_at(c, u, l, ir_rat(c, (((l ^ j ^ (j >> 1)) & 1) ? -1 : 1) * (PT[j][0] * n + PT[j][1]),
                                         n + PT[j][2]));
            }
        if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK;                 /* no value here */
        else if (c->st != CASIM_OK) return false;                         /* NO_ROOM: ls_solve's to print */
        else if (const_val(c, u, &x) == CV_OK && (is_num(c, u) || s_eval(c, u, &x, &b, S_DEEP) == CV_OK)) {
            if (is_num(c, u) ? !abn_is_zero(&x) : s_lt(&b, &x, 8)) {
                td_drop(c, mark);
                return false;                                               /* not 0 here */
            }
            z++;
        }
        td_drop(c, mark);
    }
    if (z) c->st = CASIM_NOT_NUMERIC;
    return z > 0;
}

/* ---- CAS 041 prototype p1 (throwaway): a quadratic in var, letters as coefficients ---- */
static int64_t lq_isqrt(int64_t n)
{
    int64_t r = 0, b = (int64_t)1 << 62;
    if (n < 0) return -1;
    while (b > n) b >>= 2;
    while (b) {
        if (n >= r + b) n -= r + b, r = (r >> 1) + b;
        else r >>= 1;
        b >>= 2;
    }
    return r;
}

/* t as co × Π L^ex[L], co a number, every ex ≥ 0: false where t isn't such a monomial */
static bool lq_mono(ctx *c, ref t, long ex[26], ref *co)
{
    for (int l = 0; l < 26; l++) {
        long k;
        ref r;
        ex[l] = 0;
        if (!contains(c, t, l)) continue;
        if (!as_power(c, t, l, &k, &r) || k < 0) return false;
        ex[l] = k, t = r;
    }
    *co = t;
    return is_num(c, t);
}

/* the exact square root of D, an expanded polynomial in letters with rational coefficients, or 0 where D isn't the
   square of one: the long-division method, leading terms by lex over A..Z */
static __attribute__((noinline)) ref lq_sqrt(ctx *c, ref D)
{
    ref S = small(c, C_0), R = D, lt = 0;
    long lex[26] = {0};
    if (is_num(c, D)) {
        const rat *v = val(c, D);
        int64_t p = lq_isqrt(v->p), q = lq_isqrt(v->q);
        return p >= 0 && p * p == v->p && q * q == v->q ? ir_rat(c, p, q) : 0;
    }
    for (int it = 0; it < 24 && c->st == CASIM_OK; it++) {
        ref one = R, *t, co, best = 0, bco = 0;
        long ex[26], bex[26];
        int n;
        if (is_k(c, R, 0, 1)) return lt ? S : 0;
        t = nd(c, R)->kind == K_ADD ? list(c, nd(c, R)->a) : &one;
        n = nd(c, R)->kind == K_ADD ? nd(c, R)->n : 1;
        for (int i = 0; i < n; i++) {
            int d = 0;
            if (!lq_mono(c, t[i], ex, &co)) return 0;
            for (int l = 0; l < 26 && !d && best; l++) d = ex[l] > bex[l] ? 1 : ex[l] < bex[l] ? -1 : 0;
            if (!best || d > 0) {
                best = t[i], bco = co;
                memcpy(bex, ex, sizeof ex);
            }
        }
        if (!lt) {
            const rat *v = val(c, bco);
            int64_t p = lq_isqrt(v->p), q = lq_isqrt(v->q);
            ref m;
            if (p < 0 || p * p != v->p || q * q != v->q) return 0;
            m = ir_rat(c, p, q);
            for (int l = 0; l < 26; l++) {
                if (bex[l] & 1) return 0;
                if (bex[l]) m = mul2(c, m, power(c, leaf(c, K_VAR, l), ir_rat(c, bex[l] / 2, 1)));
            }
            lt = ib_canon(c, m);
            if (!lq_mono(c, lt, lex, &co)) return 0;
            S = lt;
        } else {
            ref q = ib_canon(c, mul2(c, best, power(c, mul2(c, small(c, C_2), lt), small(c, C_M1))));
            if (c->st != CASIM_OK || !lq_mono(c, q, ex, &co)) return 0;
            S = ib_canon(c, add2(c, S, q));
        }
        R = expand_fully(c, ib_canon(c, add2(c, D, ib_neg(c, power(c, S, small(c, C_2))))));
    }
    return 0;
}

/* u at witness point j (c->st UNDEFINED where it has none): 0 to 5 are CAS 040's (ls_zero's values), where letters
   of unlike parity always differ in sign; 6 to 21 take the same magnitudes with letter l's sign bit l mod 4 of j - 6,
   so A, B, C and D meet every sign pattern */
#define LQ_POINTS 22
static ref lq_at(ctx *c, ref u, int j)
{
    static const uint8_t PT[6][3] = {{1, 1, 9}, {1, 3, 5}, {2, 7, 3}, {6, 13, 2}, {47, 100, 3}, {53, 22, 1}};
    int m = j < 6 ? j : (j - 6) % 6;
    for (int l = 0; l < 26 && c->st == CASIM_OK; l++)
        if (contains(c, u, l)) {
            int n = l + 1, neg = j < 6 ? (l ^ j ^ (j >> 1)) & 1 : ((j - 6) >> (l & 3)) & 1;
            u = ib_at(c, u, l, ir_rat(c, (neg ? -1 : 1) * (PT[m][0] * n + PT[m][1]), n + PT[m][2]));
        }
    return u;
}

/* ruling 3: one witness point (lq_at) where every row of S holds surely (rule 8's bound: ≠ and > read not 0 with
   the sign, ≥ that or an exact 0). True where there is one; false where none (solve refuses: no answer whose rows
   never hold together), or c->st set by NO_ROOM */
static __attribute__((noinline)) bool lq_witness(ctx *c, const cdset *S)
{
    size_t mark = c->used;
    for (int j = 0; j < LQ_POINTS; j++) {
        bool ok = true;
        for (int i = 0; i < S->n && ok; i++) {
            ref u = lq_at(c, S->e[i], j);
            abn x, b;
            int cv;
            if (c->st == CASIM_UNDEFINED) {
                c->st = CASIM_OK, ok = false;
                break;
            }
            if (c->st != CASIM_OK) return false;
            cv = const_val(c, u, &x);
            if (cv != CV_OK) {
                ok = false;
                break;
            }
            if (is_num(c, u)) ok = S->op[i] == 'g' ? !abn_is_negative(&x) : !abn_is_zero(&x) && (S->op[i] == '!' || !abn_is_negative(&x));
            else ok = s_eval(c, u, &x, &b, S_DEEP) == CV_OK && s_lt(&b, &x, 8) && (S->op[i] == '!' || !abn_is_negative(&x));
        }
        td_drop(c, mark);
        if (ok) return true;
    }
    return false;
}

/* n ≥ 1 and k ≥ 2: the integer whose k-th power is n, else -1 */
static int64_t lq_iroot(int64_t n, int k)
{
    int64_t lo = 0, hi = n < 2 ? n : (k == 2 ? lq_isqrt(n) + 1 : 3037000500);
    if (n < 0) return -1;
    if (k == 2) return lq_isqrt(n) * lq_isqrt(n) == n ? lq_isqrt(n) : -1;
    while (lo < hi) {
        int64_t m = lo + (hi - lo + 1) / 2, v = 1;
        bool over = false;
        for (int i = 0; i < k && !over; i++) over = __builtin_mul_overflow(v, m, &v) || v > n;
        if (over) hi = m - 1;
        else lo = m;
    }
    {
        int64_t v = 1;
        for (int i = 0; i < k; i++)
            if (__builtin_mul_overflow(v, lo, &v)) return -1;
        return v == n ? lo : -1;
    }
}

static ref lq_froot(ctx *c, ref r, long n);         /* CAS 057 */

/* ruling 5: r a monomial (a number × letters) that is an exact n-th power, n odd: its real n-th root, else 0. CAS 070:
   so is -(-r)^(1÷n) where r holds no letter and is shown below 0: X^3=-π is -π^(1÷3) */
static ref lq_nroot(ctx *c, ref r, long n)
{
    long ex[26];
    ref co, m;
    const rat *v;
    int64_t p, q;
    if (!(n & 1)) return 0;
    if (!lq_mono(c, r, ex, &co))
        return lm_sgn(c, r) >= 0 ? 0 : ib_canon(c, ib_neg(c, power(c, ib_neg(c, r), ir_rat(c, 1, n))));
    v = val(c, co);
    p = lq_iroot(v->p < 0 ? -v->p : v->p, (int)n), q = lq_iroot(v->q, (int)n);
    if (p < 0 || q < 0) return 0;
    m = ir_rat(c, v->p < 0 ? -p : p, q);
    for (int l = 0; l < 26; l++) {
        if (ex[l] % n) return 0;
        if (ex[l]) m = mul2(c, m, power(c, leaf(c, K_VAR, l), ir_rat(c, ex[l] / n, 1)));
    }
    return ib_canon(c, m);
}

/* ruling 1: D, an expanded sum, as h^2 × D1, h holding D's numeric square content (each term's number) and, where every
   term is a monomial in letters, each letter's even power common to all: false where h is 1 */
static __attribute__((noinline, cold)) bool lq_out(ctx *c, ref D, ref *h, ref *D1)
{
    ref one = D, *t, co;
    long ex[26], lo[26];
    int64_t G = 0, L = 1, N, s = 1;
    int n;
    t = nd(c, D)->kind == K_ADD ? list(c, nd(c, D)->a) : &one;
    n = nd(c, D)->kind == K_ADD ? nd(c, D)->n : 1;
    bool mono = true;
    for (int i = 0; i < n; i++) {                       /* each term's number: itself, or a product's first factor */
        const rat *v;
        const node *x = nd(c, t[i]);
        co = is_num(c, t[i]) ? t[i] : x->kind == K_MUL && is_num(c, list(c, x->a)[0]) ? list(c, x->a)[0] : small(c, C_1);
        v = val(c, co);
        G = gcd64(G, v->p < 0 ? -v->p : v->p);
        if (__builtin_mul_overflow(L / gcd64(L, v->q), v->q, &L)) return false;
        mono = mono && lq_mono(c, t[i], ex, &co);        /* the letters' even powers only where every term is a monomial */
        for (int l = 0; l < 26; l++) lo[l] = !mono ? 0 : i ? (ex[l] < lo[l] ? ex[l] : lo[l]) : ex[l];
    }
    if (G == 0 || __builtin_mul_overflow(G, L, &N)) return false;
    for (int64_t d = 2; d <= 10000 && d * d <= N; d++)
        while (N % (d * d) == 0) N /= d * d, s *= d;
    if (lq_isqrt(N) * lq_isqrt(N) == N) s *= lq_isqrt(N);
    *h = ir_rat(c, s, L);
    for (int l = 0; l < 26; l++)
        if (lo[l] >= 2) *h = mul2(c, *h, power(c, leaf(c, K_VAR, l), ir_rat(c, lo[l] / 2, 1)));
    *h = ib_canon(c, *h);
    *D1 = expand_fully(c, ib_canon(c, mul2(c, D, power(c, *h, ir_rat(c, -2, 1)))));
    return c->st == CASIM_OK && !is_k(c, *h, 1, 1);
}

/* the answer's line: SOLVED (with cx complex roots left out, as a pure power's), var=x0; var=x1 (MULT mk for one
   root of that multiplicity), then S's rows (CAS 038's) */
static __attribute__((noinline)) void lq_put(ctx *c, out_t *w, int var, ref *x, int nx, int mk, int cx, const cdset *S)
{
    char name[2] = {(char)('A' + var), '\0'};
    ((rat *)(void *)nd(c, 2))->q = 0;                  /* do_solve's cr: its first grab, after start's 2 units */
    puts_(w, "SOLVED");
    if (cx) puts_(w, ", "), put_int(w, cx), puts_(w, " CPLX");
    puts_(w, ": ");
    for (int i = 0; i < nx; i++) {
        if (i) puts_(w, "; ");
        puts_(w, name);
        puts_(w, "=");
        print(c, w, x[i]);
    }
    if (mk > 1 && S->eq57 != 2) puts_(w, " (MULT "), put_int(w, mk), puts_(w, ")");
    ls_print(c, w, S);
}

static int eq_lsgn(ctx *c, ref m);
/* CAS 072: entry q of T is u^v with var in it, v not known to be whole or not and u not shown > 0 (nor < 0 under the
   bit, where (-2)^X has a value): no row can say where it has one */
static __attribute__((noinline)) bool td_open(ctx *c, const tdset *T, int q, int var)
{
    size_t mark = c->used;
    ref u;
    int s;
    bool r = false;
    if (T->k[q] == 'p' && (raw_has_var(c, T->u[q], var) || raw_has_var(c, T->e[q], var)) && eq_whole(c, ib_canon(c, T->e[q])) == 2) {
        u = ib_canon(c, T->u[q]), s = lm_sgn(c, u);
        r = eq_lsgn(c, u) != 2 && s != 1 && !(s == -1 && c->nm & NM_CX);
    }
    if (c->st == CASIM_OK) td_drop(c, mark);
    return r;
}

/* each typed condition (CAS 035, each side of the =) read at each root into S: false where one can't be (ls_note) */
static __attribute__((noinline)) bool lq_typed(ctx *c, cdset *S, int var, const ref *x, int nx)
{
    tdset T;
    tdc Dc;
    ref side[2];
    int ns = 1;
    side[0] = parse(c);
    if (c->st == CASIM_OK && nd(c, side[0])->kind == K_REQ)
        side[1] = nd(c, side[0])->b, side[0] = nd(c, side[0])->a, ns = 2;
    for (int h = 0; h < ns && c->st == CASIM_OK; h++)
        if (td_raw(c, side[h], &T, -1))
            for (int q = 0; q < T.n && c->st == CASIM_OK; q++)
                for (int i = 0; i < nx; i++)
                    if (td_open(c, &T, q, var) || !td_entry(c, &T, q, &Dc, -1) || !ls_note(c, S, &Dc, var, x[i])) return false;
    return true;
}

/* CAS 075: the typed conditions that hold no letter, where solve finds no root to read them at: one that fails is td_fail's status */
static __attribute__((noinline)) bool lq_consts(ctx *c, int var)
{
    ref side = parse(c), two = 0;
    if (c->st == CASIM_OK && nd(c, side)->kind == K_REQ) two = nd(c, side)->b, side = nd(c, side)->a;
    for (; side && c->st == CASIM_OK; side = two, two = 0) {
        tdset T;
        tdc D;
        if (!td_raw(c, side, &T, -1)) continue;
        for (int q = 0; q < T.n && c->st == CASIM_OK && td_entry(c, &T, q, &D, -1); q++)
            for (int j = 0; j < D.n && c->st == CASIM_OK; j++)
                if (!any_letter(c, D.u[j]) && !contains(c, D.u[j], var) && td_const(c, D.u[j], D.k[j]) == 1)
                    c->st = td_fail(c, D.k[j]);
    }
    return c->st == CASIM_OK;
}

/* CAS 070: a×(..)^n = r where r holds no letter, so no row would say its sign: 1 NO REAL ROOTS printed with a's rows
   (r < 0, n even), 2 refused (its sign isn't shown), else 0. Under the bit a number's sign alone counts */
static __attribute__((noinline)) int lq_none(ctx *c, out_t *w, int var, ref a, ref r, long n, cdset *S)
{
    tdc Dc;
    char ne = '!';
    int s = any_letter(c, r) || (c->nm & NM_CX && !is_num(c, r)) ? 1 : lm_sgn(c, r);
    if (s == 2) return 2;
    if (s >= 0 || n & 1) return 0;
    Dc.u = &a, Dc.k = &ne, Dc.n = 1;
    if (!ls_note(c, S, &Dc, var, 0) || !lq_consts(c, var) || !lq_witness(c, S)) return 2;
    if (c->st == CASIM_OK) ((rat *)(void *)nd(c, 2))->q = 0, puts_(w, "NO REAL ROOTS"), ls_print(c, w, S);
    return 1;
}

/* ---- CAS 041 (work/041-quadratics-with-letters.md): a×var^n + k = 0, n ≥ 3, letters as coefficients ----
   r = -k÷a: an odd n's exact root of a monomial r with no row (X^5=32×A^5 is X=2×A); else r^(1÷n), ± for an even n,
   with r≥0 (an odd n with r < 0 has a real root this gives only where r holds no letter, CAS 070). Each root put back;
   false: decline */
static __attribute__((noinline)) bool lq_pow(ctx *c, out_t *w, int var, ref a, long n, ref k, const cdset *S0)
{
    cdset S = *S0;
    tdc Dc;
    ref r, x[2], q;
    int nx = 1;
    char ne = '!';
    if (ls_zero(c, a)) return false;
    r = ib_canon(c, mul2(c, ib_neg(c, k), power(c, a, small(c, C_M1))));
    if (c->st != CASIM_OK) return false;
    {
        int no = lq_none(c, w, var, a, r, n, &S);
        if (no) return no == 1;
    }
    if (is_num(c, r)) {                     /* the letters cancel (B×X^3=8×B): ruling 7's roots, with a's rows */
        int want = pp_roots(c, n, val(c, r)->p, val(c, r)->q, x);
        Dc.u = &a, Dc.k = &ne, Dc.n = 1;
        if (want < 1 || !ls_note(c, &S, &Dc, var, 0) || !lq_typed(c, &S, var, x + 2 - want, want) || !lq_witness(c, &S))
            return false;
        if (c->st == CASIM_OK) lq_put(c, w, var, x + 2 - want, want, val(c, r)->p == 0 ? (int)n : 1, val(c, r)->p == 0 ? 0 : (int)n - want, &S);
        return true;
    }
    if (!(q = lq_froot(c, r, n))) q = lq_nroot(c, r, n);   /* CAS 057: EXP(B)^2's root first */
    x[0] = q ? q : ib_canon(c, power(c, r, ir_rat(c, 1, n)));
    if (!(n & 1)) x[1] = x[0], x[0] = ib_canon(c, ib_neg(c, x[1])), nx = 2;
    if (nx == 2 && cmp(c, x[0], x[1]) > 0) q = x[0], x[0] = x[1], x[1] = q;
    for (int i = 0; i < nx; i++) {
        ref z = expand_fully(c, ib_canon(c, add2(c, mul2(c, a, power(c, x[i], ir_rat(c, n, 1))), k)));
        if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;
    }
    Dc.u = &a, Dc.k = &ne, Dc.n = 1;
    if (!ls_note(c, &S, &Dc, var, x[0])) return false;
    if (!lq_froot(c, r, n) && !lq_nroot(c, r, n)) cd_note(c, &S, r, 'g', var);
    if (!lq_typed(c, &S, var, x, nx) || !lq_witness(c, &S)) return false;
    if (c->st == CASIM_OK) lq_put(c, w, var, x, nx, 1, 0, &S);
    return true;
}

/* ---- CAS 041: a×var^2 + b×var + k = 0, letters as coefficients ----
   D = b^2 - 4×a×k. Its exact root s where D is a perfect square (no row; s = 0 is one root, MULT 2); else h×SQRT(D1)
   with D = h^2×D1 (ruling 1) and the row D1≥0 on the radicand printed. D below 0 (lq_none): NO REAL ROOTS. -D a perfect
   square, or no point where every row holds (ruling 3): refused. The roots in canon's order (ruling 2), each put
   back; false: decline */
static __attribute__((noinline)) bool lq_quad(ctx *c, out_t *w, int var, ref a, ref b, ref k, const cdset *S0)
{
    cdset S = *S0;
    tdc Dc;
    ref D, s, r, x[2], h, D1 = 0;
    int nx;
    char ne = '!';
    if (ls_zero(c, a)) return false;
    D = expand_fully(c, ib_canon(c, add2(c, power(c, b, small(c, C_2)), mul2(c, ir_rat(c, -4, 1), mul2(c, a, k)))));
    if (c->st != CASIM_OK) return false;
    Dc.u = &a, Dc.k = &ne, Dc.n = 1;
    if ((nx = lq_none(c, w, var, a, D, 2, &S)) != 0) return nx == 1;   /* ruling 4: A×X^2+1÷A=0; CAS 070: X^2+π=0 */
    s = lq_sqrt(c, D);
    if (!s && c->st == CASIM_OK) s = lq_froot(c, D, 2);               /* CAS 057: 4×EXP(B)^2 */
    if (c->st != CASIM_OK) return false;
    if (!s) {
        ref nD = expand_fully(c, ib_neg(c, D)), m = lq_sqrt(c, nD);
        if (!m && c->st == CASIM_OK) m = lq_froot(c, nD, 2);
        if (c->st != CASIM_OK || m) return false;                      /* D = -m^2: real only where m is 0 */
        if (lq_out(c, D, &h, &D1)) r = mul2(c, h, power(c, D1, small(c, C_HALF)));
        else D1 = D, r = power(c, D, small(c, C_HALF));
        if (is_num(c, D1) && val(c, D1)->p < 0) return false;
    } else r = s;
    nx = s && is_k(c, s, 0, 1) ? 1 : 2;
    for (int i = 0; i < nx; i++)
        x[i] = ib_canon(c, mul2(c, add2(c, ib_neg(c, b), i ? r : ib_neg(c, r)),
                                power(c, mul2(c, small(c, C_2), a), small(c, C_M1))));
    if (nx == 2 && cmp(c, x[0], x[1]) > 0) h = x[0], x[0] = x[1], x[1] = h;
    /* checked as identities, as CAS 038's (a sum a cancels as one factor): r^2 = D, and 2×a×x + b = ∓r for each root,
       so a×x^2 + b×x + k = ((2×a×x + b)^2 - D)÷(4×a) = 0 */
    {
        ref z = expand_fully(c, ib_canon(c, add2(c, power(c, r, small(c, C_2)), ib_neg(c, D))));
        if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;
    }
    for (int i = 0; i < nx; i++) {
        ref u = ib_canon(c, add2(c, mul2(c, mul2(c, small(c, C_2), a), x[i]), b)), z;
        z = expand_fully(c, ib_canon(c, mul2(c, add2(c, u, r), add2(c, u, ib_neg(c, r)))));
        if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;
    }
    if (!ls_note(c, &S, &Dc, var, x[0])) return false;
    if (D1 && !(is_num(c, D1))) cd_note(c, &S, D1, 'g', var);
    if (!lq_typed(c, &S, var, x, nx) || !lq_witness(c, &S)) return false;
    if (c->st == CASIM_OK) lq_put(c, w, var, x, nx, nx == 1 ? 2 : 1, 0, &S);
    return true;
}

/* e (L - R, expanded) as a polynomial in var, letters as coefficients, S the rows it came with: linear, a quadratic or a
   pure power, its line printed; false: not one, or refused */
static __attribute__((noinline)) bool ls_poly(ctx *c, out_t *w, int var, ref e, cdset *S)
{
    tdc D;
    ref a, b, x, z, *t, one;
    int nt, S0n = S->n;
    long k;
    char ne = '!';
    one = e;
    t = nd(c, e)->kind == K_ADD ? list(c, nd(c, e)->a) : &one;
    nt = nd(c, e)->kind == K_ADD ? nd(c, e)->n : 1;
    a = small(c, C_0), b = small(c, C_0);
    {
        ref a2 = small(c, C_0), an = small(c, C_0);
        long hi = 0;
        for (int i = 0; i < nt && c->st == CASIM_OK; i++) {
            ref co;
            if (!as_power(c, t[i], var, &k, &co) || k < 0 || k > 12) return false;
            if (k > 2) {
                if (hi && hi != k) return false;
                hi = k, an = add2(c, an, co);
            } else if (k == 2) a2 = add2(c, a2, co);
            else if (k) a = add2(c, a, co);
            else b = add2(c, b, co);
        }
        if (hi) {
            if (c->st != CASIM_OK || !is_k(c, a2, 0, 1) || !is_k(c, a, 0, 1)) return false;
            if (lq_pow(c, w, var, ib_canon(c, an), hi, ib_canon(c, b), S)) return true;
            return false;
        }
        if (c->st == CASIM_OK && !is_k(c, a2, 0, 1)) {
            if (lq_quad(c, w, var, ib_canon(c, a2), ib_canon(c, a), ib_canon(c, b), S)) return true;
            return false;
        }
    }
    if (c->st != CASIM_OK || is_k(c, a, 0, 1)) return false;
    /* CAS 040: a that reads 0 sets NOT_NUMERIC, which the check below takes to no (pw's refusal), x unread. A test of
       its own here moves ls_solve's frame, and one after the rows costs their arena */
    x = ls_zero(c, a) ? a : ib_canon(c, mul2(c, ib_neg(c, b), power(c, a, small(c, C_M1))));
    /* checked as two identities, L - R = a×var + b and a×x + b = 0, so a sum a cancels as one factor (put back whole,
       A×X+B-X at X = -B÷(A-1) expands to terms over A-1 that never meet: abacus #13700) */
    z = expand_fully(c, add2(c, e, ib_neg(c, add2(c, mul2(c, a, leaf(c, K_VAR, var)), b))));
    if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;
    z = expand_fully(c, ib_canon(c, add2(c, mul2(c, a, x), b)));
    if (c->st != CASIM_OK || !is_k(c, z, 0, 1)) return false;
    /* a≠0 as the typed conditions read a divisor (td_canon: each factor, a power's base, LN(u)'s u≠1, none for one
       never 0), then the typed text's at var = x, each side of an equation (td_walk stops at K_REQ) */
    D.u = &a, D.k = &ne, D.n = 1;
    if (!ls_note(c, S, &D, var, x)) return false;
    if (!lq_typed(c, S, var, &x, 1) || (S0n && !lq_witness(c, S))) return false;
    if (c->st == CASIM_OK) lq_put(c, w, var, &x, 1, 1, 0, S);
    return true;
}

/* ---- CAS 038 (work/038-letters-in-solve.md): solve for var in an equation linear in it, letters as coefficients ----
   L - R as a×var + b, a and b free of var: var = -b÷a, with a≠0 and each typed condition read at that value as a row.
   Checked by putting the answer back. False: not this shape, or a coefficient that reads 0 (CAS 040), c->st back to
   pw's refusal. Its answer marks do_solve's first coefficient (q 0, which pw never leaves): show steps has no page for
   it (do_ssteps) */
static __attribute__((noinline)) bool ls_solve(ctx *c, out_t *w, int var)
{
    casim_status was = c->st;
    size_t mark = c->used;
    cdset S = {{0}, {0}, false, 0};
    ref e;
    c->st = CASIM_OK;
    e = parse(c);                               /* only a text with another letter or π, as typed: else pw's (X÷0=1) */
    if (c->st != CASIM_OK || !(strstr(c->s, PI_UTF8) || (nd(c, e)->kind == K_REQ
                                                           ? raw_letter(c, nd(c, e)->a, var) || raw_letter(c, nd(c, e)->b, var)
                                                           : raw_letter(c, e, var))))
        goto no;
    e = canon(c, e);
    if (c->st != CASIM_OK) goto no;
    if (nd(c, e)->kind == K_EQ) e = add2(c, nd(c, e)->a, ib_neg(c, nd(c, e)->b));
    if (c->st != CASIM_OK || !contains(c, e, var) || contains(c, e, 26)) goto no;      /* model 33's i, as sm_letter */
    c->sub_var = var;                                   /* expand only where var is (collect's) */
    e = expand_fully(c, e);
    c->sub_var = -1;
    if (c->st != CASIM_OK) goto no;
    if (ls_poly(c, w, var, e, &S)) return true;
no:
    if (c->st == CASIM_OK || c->st == CASIM_NOT_POLYNOMIAL || c->st == CASIM_NOT_NUMERIC) {
        c->sub_var = -1;
        td_drop(c, mark);
        c->st = was;
        return false;
    }
    return true;
}

/* ---- CAS 039 (work/039-letter-steps.md): show steps for a letter solve (CAS 038) ----
   Solve's reading again: L - R canonical and expanded where var is, printed as collect prints it (BOTH SIDES, or
   POLYNOMIAL for an expression; left out when that is the text as typed); it = 0 at depth 1 (LINEAR), with the
   answer's value and the coefficient's rows; then ANSWER, solve's own (every row) */
static __attribute__((noinline)) casim_status ls_steps(const casim_req *rq, walk_t *P, out_t *o, const char *ans,
                                                        void *arena, size_t room)
{
    ctx c;
    sstep_t S = {P->k, 0, (P->flags & CASIM_STEPS_ONE_LINE) != 0, o->cap, P->info};
    out_t w = {o->o, o->cap, 0, false}, t;
    cdset R = {{0}, {0}, false, 0};
    tdc D;
    ref e, tb, a, co, one, *u;
    long k;
    int nu;
    char ne = '!';
    char *T;
    const char *x = ans + 10, *end = strstr(ans, "; ");
    size_t n = strlen(rq->eqn);
    bool eq = strchr(rq->eqn, '=') != NULL;
    char name[2] = {(char)('A' + rq->var), '\0'};
    start(&c, rq->eqn, rq->angle, arena, room);
    c.rtl = rq->model == CASIM_MODEL_STU;
    c.opaque = true;
    e = parse(&c);
    if (c.st == CASIM_OK) e = canon(&c, e);
    if (c.st == CASIM_OK && nd(&c, e)->kind == K_EQ) e = add2(&c, nd(&c, e)->a, ib_neg(&c, nd(&c, e)->b));
    c.sub_var = rq->var;
    if (c.st == CASIM_OK) e = expand_fully(&c, e);
    c.sub_var = -1;
    tb = grab(&c, SLOT);
    if (c.st != CASIM_OK) return c.st;
    T = (char *)(void *)nd(&c, tb);
    t = (out_t){T, SLOT, 0, false};
    put_collected(&c, &t, e, rq->var), puts_(&t, "=0");
    if (t.full) return CASIM_TOO_LONG;
    /* the coefficient's rows, on the line that divides by it (abacus #13758): a≠0 as ls_solve reads it, a holding no
       var, so a at "x = a" is a itself and its ≠ is split by factor */
    one = e, u = nd(&c, e)->kind == K_ADD ? list(&c, nd(&c, e)->a) : &one, nu = nd(&c, e)->kind == K_ADD ? nd(&c, e)->n : 1;
    a = small(&c, C_0);
    for (int i = 0; i < nu && c.st == CASIM_OK; i++)
        if (as_power(&c, u[i], rq->var, &k, &co)) {
            if (k > 1) return CASIM_BAD_ARG;                /* CAS 041: a quadratic or a power has no page */
            if (k == 1) a = add2(&c, a, co);
        }
    D.u = &a, D.k = &ne, D.n = 1;
    if (c.st == CASIM_OK) ls_note(&c, &R, &D, rq->var, a);
    if (c.st != CASIM_OK) return c.st;
    if (strcmp(T, rq->eqn) != 0 && (eq || strncmp(T, rq->eqn, n) != 0 || strcmp(T + n, "=0") != 0) &&
        ss_hit(&S, &w, 0, CASIM_STEP_RESULT, eq ? CASIM_RULE_BOTH_SIDES : CASIM_RULE_POLYNOMIAL))
        puts_(&w, T);
    if (ss_hit(&S, &w, 1, CASIM_STEP_RESULT, CASIM_RULE_LINEAR)) {
        puts_(&w, T), puts_(&w, ": "), puts_(&w, name), puts_(&w, "=");
        for (const char *p = x; *p && p != end; p++) {
            char ch[2] = {*p, '\0'};
            puts_(&w, ch);
        }
        ls_print(&c, &w, &R);
    }
    if (ss_hit(&S, &w, 0, CASIM_STEP_RESULT, CASIM_RULE_ANSWER)) w.cap = o->cap, w.n = 0, w.full = false, puts_(&w, ans);
    P->info->count = S.at;
    if (c.st != CASIM_OK) return c.st;
    if (P->k < 0) return CASIM_OK;
    if (P->k >= S.at) return CASIM_BAD_ARG;
    if (w.full) return o->o[0] = '\0', CASIM_TOO_LONG;
    return CASIM_OK;
}

/* the arena back to mark, the constants cached since dropped (they would point into reused room: ir_reset's rule) */
static __attribute__((noinline)) void taylor_drop(ctx *c, size_t mark)
{
    c->used = mark;
    for (int j = 0; j < SMALL; j++)
        if (c->small[j] >= mark / 8u) c->small[j] = 0;
    if (c->pi >= mark / 8u) c->pi = 0;
}

/* one term c×(X-a)^k, canonical, printed after the terms before it ("+" unless it starts with a minus): a 0 term is
   left out. For k = 1 with a != 0, canon would multiply c into (X-a) (2×(X-1) is 2×X-2), so it is printed as
   c×(X-a)^2 with that ^2 taken out of the text */
static __attribute__((noinline)) void taylor_term(ctx *c, out_t *w, ref ck, ref xa, int k, bool at0)
{
    size_t at = w->n;
    ref t;
    if (is_k(c, ck, 0, 1)) return;
    if (k == 0) t = ck;
    else if (k == 1)                    /* num, not small: a new caller of small inlined it into chain (frame) */
        t = canon(c, mul2(c, ck, at0 ? xa : power(c, xa, num(c, &(rat){2, 1}))));
    else t = canon(c, mul2(c, ck, power(c, xa, num(c, &(rat){k, 1}))));
    if (at) puts_(w, "+");
    print(c, w, t);
    if (w->full) return;
    if (k == 1 && !at0) {
        /* the "^2" of the bracketed (X-a): the bracket that opens on the variable, "(X-" or "(X+" (c holds no X, and
           a name's X, as EXP's, follows a letter), to its matching ")" */
        char *s = w->o + at, *e = w->o + w->n;
        for (char *p = s; p + 3 <= e; p++)
            if (p[0] == '(' && p[1] == 'A' + c->var && (p[2] == '-' || p[2] == '+')) {
                int d = 0;
                char *q = p;
                for (; q < e; q++)
                    if (*q == '(') d++;
                    else if (*q == ')' && --d == 0) break;
                if (q + 3 <= e && q[1] == '^' && q[2] == '2' &&
                    (q + 3 == e || ((q[3] < '0' || q[3] > '9') && q[3] != '.'))) {
                    memmove(q + 1, q + 3, (size_t)(e - (q + 3)) + 1);
                    w->n -= 2;
                }
                break;
            }
    }
    if (at && w->o[at + 1] == '-') {                /* "+-c": the term's own minus */
        memmove(w->o + at, w->o + at + 1, w->n - at);
        w->n--;
    }
}

/* a hole in r at a: a function, power or quotient with a put in whose value doesn't exist, though the whole may fold
   it away (0×LN(0) and LN(0)-LN(0) are 0 to canon): a 0 divided, LN, SQRT and the inverse functions outside their
   domains, a fractional power of a negative number, TAN where COS is 0, and SGN of 0, where ABS has its corner
   (derive's ABS' = SGN(u)×u' is right except at u = 0). r is the typed tree as parsed or a canonical f^(k); each node's
   work is dropped after its check, so the arena stays flat */
static int lm_sgn(ctx *c, ref v);
/* u is exactly 0 at a (CAS 016 rule 2's zero factor); a hole in u is left for taylor_hole to find */
static __attribute__((noinline)) bool taylor_zero(ctx *c, ref u, int var, ref a)
{
    size_t mark = c->used;
    bool z;
    u = ib_at(c, u, var, a);
    z = c->st == CASIM_OK && is_k(c, u, 0, 1);
    if (!z && c->st == CASIM_OK && !any_letter(c, u) && !const_sign(c, u))
        c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;    /* CAS 022: not 0 by form, not decided either */
    if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK;
    taylor_drop(c, mark);
    return z;
}

/* the i-th term or factor of r, for taylor_hole. CAS 016 rule 2: SGN is bounded, so in a product with a factor that is
   0 at a, SGN(u) at u = 0 is 0 there (X×SGN(X): ABS's corner in X×ABS(X)'s derivative), and only u is checked */
static __attribute__((noinline)) ref taylor_part(ctx *c, ref r, int i, int var, ref a)
{
    ref g = list(c, nd(c, r)->a)[i];
    if (nd(c, r)->kind != K_MUL || nd(c, g)->kind != K_FN || nd(c, g)->id != F_SGN) return g;
    for (int j = 0; j < nd(c, r)->n; j++) {
        ref y = list(c, nd(c, r)->a)[j];
        if (!(nd(c, y)->kind == K_FN && nd(c, y)->id == F_SGN) && taylor_zero(c, y, var, a)) return nd(c, g)->a;
    }
    return g;
}

/* CAS 075: the base of the power r at a: 1 it is 0, 2 a constant that may be 0, or one below 0 under an exponent with var
   ((-2)^X has a real value only at single X), else 0 */
static __attribute__((noinline)) int taylor_base0(ctx *c, ref r, int var, ref a)
{
    ref w = ib_at(c, nd(c, r)->a, var, a);
    int s = is_k(c, w, 0, 1) || any_letter(c, w) ? 1 : lm_sgn(c, w);
    return is_k(c, w, 0, 1) ? 1 : s == 2 || (s == -1 && contains(c, nd(c, r)->b, var)) ? 2 : 0;
}

/* CAS 073: u^e, u 0 at a: canon's 0^0 = 1 and 0×0^K = 0 are no values of f near a, unless e > 0 there, or e = 0 with
   var in both (X^X). Undecided for a letter's e; a hole for 0^X at 0 (limit's lm_powx then goes by the side) */
static __attribute__((noinline)) void taylor_pow0(ctx *c, ref r, int var, ref a)
{
    int s, z = is_num(c, nd(c, r)->b) ? 0 : taylor_base0(c, r, var, a);
    if (!z) return;
    s = lm_sgn(c, ib_at(c, nd(c, r)->b, var, a));
    if (c->st != CASIM_OK) return;
    if (c->val0 && z == 1 && s == 0) return;
    if (s == 2 || (z == 2 && (s != 1 || contains(c, nd(c, r)->b, var)))) c->st = CASIM_UNDECIDED;
    else if (s == 0 && !contains(c, nd(c, r)->a, var)) c->st = CASIM_UNDEFINED;
}

static bool eq_nreal(ctx *c, ref v);
/* the constant u at a: 0 a value, 1 shown to have no real one, 2 neither (a part of the text may still show it, CAS 075), or
   c->st set. CAS 022: a value counts only past its bound (rule 1; 8 levels here, rule 4), and none computed (past the range)
   decides nothing (rule 2) */
static __attribute__((noinline)) int taylor_const(ctx *c, ref u)
{
    abn x, b;
    if (const_val(c, u, &x) != CV_OK) return eq_nreal(c, u) ? 1 : 2;
    if (s_eval(c, u, &x, &b, 0) != CV_OK || (!abn_is_zero(&x) && !s_lt(&b, &x, 8)))
        c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;
    return 0;
}

static bool taylor_hole(ctx *c, ref r, int var, ref a)
{
    bool h = false, unk = false, raw;
    int kind, id;
    if (c->st != CASIM_OK || !enter(c)) return false;
    kind = nd(c, r)->kind, id = nd(c, r)->id, raw = kind >= K_NEG;
    if (((kind == K_FN || kind == K_RFN) && id != F_EXP && id != F_ALOG && id != F_SIN && id != F_COS && id != F_ATAN &&
         id != F_SINH && id != F_COSH && id != F_TANH && id != F_ASINH && id != F_ABS && id != F_SQ) ||
        kind == K_POW || kind == K_BPOW || kind == K_BDIV) {
        size_t mark = c->used;
        bool tan = (kind == K_FN || kind == K_RFN) && id == F_TAN, sgn = (kind == K_FN || kind == K_RFN) && id == F_SGN;
        ref u = tan || sgn ? nd(c, r)->a : r;
        int cv;
        c->sub_var = var, c->sub_val = a;           /* a put in: the canonical walk substitutes, canon reads the raw */
        u = canon(c, raw ? u : check_rewrite(c, u));
        if (kind == K_POW && c->st == CASIM_OK) taylor_pow0(c, r, var, a);
        if (tan) u = canon(c, fn(c, F_COS, u));                     /* a pole: COS is 0 there */
        c->sub_val = 0, c->sub_var = -1;
        if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK, h = true;
        else if (c->st == CASIM_OK && (tan || sgn)) {
            h = is_k(c, u, 0, 1);                       /* CAS 022: not 0 by form, and not decided: UNDECIDED */
            if (!h && !any_letter(c, u) && !const_sign(c, u)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;
        } else if (c->st == CASIM_OK && !any_letter(c, u)) {     /* no letters left: its value, by the core's arithmetic */
            cv = taylor_const(c, u), h = cv == 1, unk = cv == 2;
        }
        taylor_drop(c, mark);
    }
    if (!h && (kind == K_FN || kind == K_RFN || kind == K_NEG || kind == K_GROUP)) h = taylor_hole(c, nd(c, r)->a, var, a);
    else if (!h && (kind == K_POW || kind == K_BPOW || kind == K_BDIV || kind == K_BMUL || kind == K_BADD || kind == K_BSUB))
        h = taylor_hole(c, nd(c, r)->a, var, a) || taylor_hole(c, nd(c, r)->b, var, a);
    else if (!h && (kind == K_ADD || kind == K_MUL))
        for (int i = 0; i < nd(c, r)->n && !h; i++) h = taylor_hole(c, taylor_part(c, r, i, var, a), var, a);
    if (unk && !h && c->st == CASIM_OK) c->st = CASIM_UNDECIDED;
    c->depth--;
    return h;
}

/* r is SGN(u) with u 0 at a: a corner */
static bool sgn_at0(ctx *c, ref r, int var, ref a)
{
    return nd(c, r)->kind == K_FN && nd(c, r)->id == F_SGN && taylor_zero(c, nd(c, r)->a, var, a);
}

/* the corners in a canonical r (a guarded walk) */
static int sgn_count(ctx *c, ref r, int var, ref a)
{
    const node *x = nd(c, r);
    int k = 0;
    if (r == 0 || r == SPARE || !enter(c)) return 0;
    if (x->kind == K_FN) k = sgn_at0(c, r, var, a) + sgn_count(c, nd(c, r)->a, var, a);
    else if (x->kind == K_POW) k = sgn_count(c, x->a, var, a) + sgn_count(c, nd(c, r)->b, var, a);
    else if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < x->n; i++) k += sgn_count(c, list(c, nd(c, r)->a)[i], var, a);
    c->depth--;
    return k;
}

/* u changes sign at a: its first derivative that isn't 0 there has an odd order (1), an even one (0), or it can't
   tell within four (-1) */
static __attribute__((noinline)) int taylor_turns(ctx *c, ref u, int var, ref a)
{
    for (int m = 1; m <= 4 && c->st == CASIM_OK; m++) {
        ref v;
        u = canon(c, deriv(c, u));
        v = ib_at(c, u, var, a);
        if (c->st != CASIM_OK) break;
        if (!is_k(c, v, 0, 1)) return const_sign(c, v) ? m % 2 : -1;
    }
    return -1;
}

/* rule 7: f (the typed tree as parsed, or a canonical f^(k)) has a value at a, else UNDEFINED */
static __attribute__((noinline)) void taylor_check(ctx *c, ref f, int var, ref a)
{
    size_t mark = c->used;
    if (c->st == CASIM_OK && taylor_hole(c, f, var, a)) c->st = CASIM_UNDEFINED;
    if (c->st == CASIM_OK) taylor_drop(c, mark);
}

/* r has a hole at a, through taylor_check (so taylor_hole keeps one caller shape and its frame) */
static __attribute__((noinline)) bool taylor_has_hole(ctx *c, ref r, int var, ref a)
{
    taylor_check(c, r, var, a);
    if (c->st != CASIM_UNDEFINED) return false;
    c->st = CASIM_OK;
    return true;
}

/* a hole in f at a outside the corner g (in its term t): another term, another factor of t, or g's argument */
static __attribute__((noinline)) bool taylor_rest_hole(ctx *c, ref f, ref t, ref g, int var, ref a)
{
    if (taylor_has_hole(c, nd(c, g)->a, var, a)) return true;
    if (nd(c, f)->kind == K_ADD)
        for (int i = 0; i < nd(c, f)->n; i++)
            if (list(c, nd(c, f)->a)[i] != t && taylor_has_hole(c, list(c, nd(c, f)->a)[i], var, a)) return true;
    if (nd(c, t)->kind == K_MUL)
        for (int i = 0; i < nd(c, t)->n; i++)
            if (list(c, nd(c, t)->a)[i] != g && taylor_has_hole(c, list(c, nd(c, t)->a)[i], var, a)) return true;
    return false;
}

/* CAS 075: y, or a term or factor of it, is a pole at a: u^e with e < 0, also an irrational e, and u is 0 there (a guarded
   walk). A derivative brings LN(u) in only from a power u^v, with v×u'÷u beside it: that pole is enough */
static __attribute__((noinline)) bool taylor_pole(ctx *c, ref y, int var, ref a)
{
    const node *x = nd(c, y);
    bool z = false;
    if (y == 0 || y == SPARE || !enter(c)) return false;
    if (x->kind == K_ADD || x->kind == K_MUL) for (int i = 0; i < nd(c, y)->n && !z; i++) z = taylor_pole(c, list(c, nd(c, y)->a)[i], var, a);
    else z = x->kind == K_POW && lm_sgn(c, x->b) == -1 && taylor_zero(c, nd(c, y)->a, var, a);
    c->depth--;
    return z;
}

/* r at a holds a product of 0 and a pole, or a sum of two poles (CAS 075; a guarded walk). In a derivative's formula it says
   only that the formula can't tell (X×SQRT(X^2)'s derivative holds X^2×(X^2)^(-1÷2)): abacus #7951 */
static int taylor_00(ctx *c, ref r, int var, ref a)
{
    const node *x = nd(c, r);
    int z = 0;
    if (r == 0 || r == SPARE || !enter(c)) return 0;
    if (x->kind == K_FN) z = taylor_00(c, x->a, var, a);
    else if (x->kind == K_POW) z = taylor_00(c, x->a, var, a) || taylor_00(c, nd(c, r)->b, var, a);
    else if (x->kind == K_ADD || x->kind == K_MUL) {
        int pole = 0, zero = 0;
        for (int i = 0; i < nd(c, r)->n && !z; i++) {
            ref y = list(c, nd(c, r)->a)[i];
            if (taylor_pole(c, y, var, a)) pole++;
            else if (nd(c, r)->kind == K_MUL && !zero) zero = taylor_zero(c, y, var, a);
            z = taylor_00(c, y, var, a);
        }
        z = z || (nd(c, r)->kind == K_ADD ? pole > 1 : pole && zero);
    }
    c->depth--;
    return z;
}

/* a hole in f at a (CAS 016 rule 2): UNDEFINED, but UNDECIDED for an SGN(0) that is not a lone corner. A lone corner is
   f's one SGN, to the first power, a term of f or a factor of one beside factors whose value at a is decided and not
   0, its argument changing sign at a: there f has a jump, so the derivative before it has no value (ABS(X) to order 1,
   X×ABS(X) to order 2) */
static __attribute__((noinline)) casim_status taylor_corner(ctx *c, ref f, int var, ref a, int k)
{
    size_t mark = c->used;
    int n = sgn_count(c, f, var, a), lone = 0;
    ref t = f, g = 0;
    if (n == 0) {
        /* no corner: UNDEFINED, but a 0÷0 in a derivative's formula (not the typed input's: rule 7) is UNDECIDED */
        lone = k > 0 && taylor_00(c, f, var, a);
        if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK;
        if (c->st != CASIM_OK) return c->st;
        taylor_drop(c, mark);
        return lone ? CASIM_UNDECIDED : CASIM_UNDEFINED;
    }
    if (n == 1 && nd(c, f)->kind == K_ADD)
        for (int i = 0; i < nd(c, f)->n; i++)
            if (sgn_count(c, list(c, nd(c, f)->a)[i], var, a)) t = list(c, nd(c, f)->a)[i];
    if (n == 1 && sgn_at0(c, t, var, a)) g = t, lone = 1;
    else if (n == 1 && nd(c, t)->kind == K_MUL) {
        lone = 1;
        for (int i = 0; i < nd(c, t)->n && lone; i++) {
            ref y = list(c, nd(c, t)->a)[i];
            if (sgn_at0(c, y, var, a)) g = y;
            else {
                y = ib_at(c, y, var, a);
                lone = c->st == CASIM_OK && !is_k(c, y, 0, 1) && const_sign(c, y) != 0;
            }
        }
    }
    /* and nothing else in f has a hole, which could cancel the jump (ABS(X)-SQRT(X^2) is 0: review) */
    if (lone && g) lone = !taylor_rest_hole(c, f, t, g, var, a) && taylor_turns(c, nd(c, g)->a, var, a) == 1;
    if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK;
    if (c->st != CASIM_OK) return c->st;
    taylor_drop(c, mark);
    return lone && g ? CASIM_UNDEFINED : CASIM_UNDECIDED;
}

/* ---- series (unit CAS 021, work/021-series.md) ----
   Where taylor's derivatives or limit's walk refuse (NO_ROOM, UNDECIDED), f as a truncated power series at a, in t > 0
   with X = a + side·t: t^v × Σ_{i<n} c_i t^i, known to the order v + n - 1 (rule 2). Each c_i is a canonical constant.
   A series is a K_ADD-shaped node canon never sees, so compact() copies it whole: id is v + 128 (S_ZERO: exactly 0),
   n the count, a the list, and b = 1 marks it exact (a polynomial: nothing past the n known). */
#ifndef CASIM_SER
#define CASIM_SER 1             /* the tests build 0 (compiled out: the boundary) and 2 (the route alone: its oracle) */
#endif
#define S_ZERO 255
#define S_PH 27                 /* the placeholder letter: an inverse function's derivative is walked in it */

typedef struct {
    ctx *c;
    ref a, phs;                 /* the point; the placeholder's series */
    int side, P;                /* X = a + side·t; the relative precision */
    bool sided, fail, shrt;     /* a sign was read (the other side is needed); the series can't be made; with shrt,
                                   only because too few terms are known (more precision may do) */
} sw;

static int s_v(const ctx *c, ref r) { return (int)nd(c, r)->id - 128; }
static int s_n(const ctx *c, ref r) { return nd(c, r)->n; }
static ref *s_cs(const ctx *c, ref r) { return list(c, nd(c, r)->a); }
static bool s_zero(const ctx *c, ref r) { return nd(c, r)->id == S_ZERO; }
static bool s_exact(const ctx *c, ref r) { return s_zero(c, r) || nd(c, r)->b == 1; }
static int s_prec(const ctx *c, ref r) { return s_exact(c, r) ? 127 : s_v(c, r) + s_n(c, r); }

/* canon through CAS 017's out-of-line caller, so canon stays inlined in every other (rule 7: a copy of its own would be
   a frame on every level of its recursion) */
static ref ib_canon(ctx *c, ref r);

/* one coefficient's work given back: v kept, everything made since mark freed */
static __attribute__((noinline)) ref s_keep(ctx *c, size_t mark, ref v)
{
    return c->used - mark > 128 ? compact(c, mark, v) : v;
}

/* the i-th coefficient (relative): 0 past an exact series' end */
static ref s_ci(const ctx *c, ref r, int i)
{
    return i >= 0 && i < s_n(c, r) ? s_cs(c, r)[i] : c->small[C_0];
}

/* the coefficient of t^k (absolute): 0 outside the known ones */
static ref s_at(sw *s, ref x, int k)
{
    int i = k - s_v(s->c, x);
    return !s_zero(s->c, x) && i >= 0 && i < s_n(s->c, x) ? s_cs(s->c, x)[i] : small(s->c, C_0);
}

static __attribute__((noinline)) ref s_new(sw *s, int v, int n)
{
    ctx *c = s->c;
    ref r, l;
    small(c, C_0);
    r = mk(c, K_ADD, 0, 0), l = n > 0 ? grab(c, (size_t)n * sizeof(ref)) : 0;
    if (c->st != CASIM_OK) return 0;
    if (v < -100 || v > 100 || n > 200) return s->fail = true, 0;
    nd(c, r)->id = (uint8_t)(v + 128);
    nd(c, r)->n = (uint16_t)n;
    nd(c, r)->a = l;
    for (int i = 0; i < n; i++) s_cs(c, r)[i] = small(c, C_0);
    return r;
}

/* the leading literal zeros taken off (rule 8: the only way v rises): all of an exact series zero is S_ZERO */
static __attribute__((noinline)) ref s_norm(sw *s, ref r)
{
    ctx *c = s->c;
    int k = 0, n;
    if (!r || s_zero(c, r)) return r;
    n = s_n(c, r);
    while (k < n && is_k(c, s_cs(c, r)[k], 0, 1)) k++;
    if (k == n && nd(c, r)->b == 1) {
        nd(c, r)->id = S_ZERO, nd(c, r)->n = 0;
        return r;
    }
    if (k) {
        memmove(s_cs(c, r), s_cs(c, r) + k, (size_t)(n - k) * sizeof(ref));
        nd(c, r)->n = (uint16_t)(n - k);
        nd(c, r)->id = (uint8_t)(nd(c, r)->id + k);
    }
    return r;
}

static __attribute__((noinline)) ref s_const(sw *s, ref k)
{
    ref r = s_new(s, 0, 1);
    if (!r) return 0;
    s_cs(s->c, r)[0] = k;
    nd(s->c, r)->b = 1;
    return s_norm(s, r);
}

static __attribute__((noinline)) ref s_scale(sw *s, ref x, ref k)
{
    ctx *c = s->c;
    ref r;
    if (!x || s_zero(c, x)) return x;
    r = s_new(s, s_v(c, x), s_n(c, x));
    if (r) nd(c, r)->b = nd(c, x)->b;
    for (int i = 0; r && i < s_n(c, x); i++) {
        size_t m = c->used;
        s_cs(c, r)[i] = s_keep(c, m, ib_canon(c, mul2(c, k, s_cs(c, x)[i])));
    }
    return s_norm(s, r);
}

static __attribute__((noinline)) ref s_add(sw *s, ref x, ref y)
{
    ctx *c = s->c;
    int p, v, n;
    bool ex;
    ref r;
    if (!x || !y) return 0;
    if (s_zero(c, x)) return y;
    if (s_zero(c, y)) return x;
    ex = s_exact(c, x) && s_exact(c, y);
    v = s_v(c, x) < s_v(c, y) ? s_v(c, x) : s_v(c, y);
    if (ex) p = s_v(c, x) + s_n(c, x) > s_v(c, y) + s_n(c, y) ? s_v(c, x) + s_n(c, x) : s_v(c, y) + s_n(c, y);
    else p = s_prec(c, x) < s_prec(c, y) ? s_prec(c, x) : s_prec(c, y);
    n = p - v;
    if (n <= 0) return s_new(s, p, 0);
    r = s_new(s, v, n);
    if (r) nd(c, r)->b = ex;
    for (int i = 0; r && i < n; i++) {
        size_t m = c->used;
        ref a = ib_canon(c, add2(c, s_ci(c, x, v + i - s_v(c, x)), s_ci(c, y, v + i - s_v(c, y))));
        s_cs(c, r)[i] = s_keep(c, m, a);
    }
    return s_norm(s, r);
}

static __attribute__((noinline)) ref s_mul(sw *s, ref x, ref y)
{
    ctx *c = s->c;
    int n;
    bool ex;
    ref r;
    if (!x || !y) return 0;
    if (s_zero(c, x)) return x;
    if (s_zero(c, y)) return y;
    ex = s_exact(c, x) && s_exact(c, y);
    if (ex) n = s_n(c, x) + s_n(c, y) - 1;
    else if (s_exact(c, x)) n = s_n(c, y);
    else if (s_exact(c, y)) n = s_n(c, x);
    else n = s_n(c, x) < s_n(c, y) ? s_n(c, x) : s_n(c, y);
    r = s_new(s, s_v(c, x) + s_v(c, y), n);
    if (r) nd(c, r)->b = ex;
    for (int k = 0; r && k < n; k++) {
        size_t m = c->used;
        ref acc = small(c, C_0);
        for (int i = 0; i <= k; i++) acc = add2(c, acc, mul2(c, s_ci(c, x, i), s_ci(c, y, k - i)));
        s_cs(c, r)[k] = s_keep(c, m, ib_canon(c, acc));
    }
    return s_norm(s, r);
}

/* rule 8: a constant's value v with a bound b on |v's error|. v is const_val's (the value used everywhere); b carries
   every rounding (S_U: 1E-32 of the magnitude rounded, 20 times decimal128's half unit) and the inputs' bounds through
   each operation: a sum adds them, a product scales each by the other factor, a function by its derivative's size
   (doubled, and refused near a singularity, so the derivative's size holds across the interval) */
#define S_U (-32)
static bool s_b(abn *b, const abn *x, int e10)          /* b += |x| × 10^e10 */
{
    abn t = abn_abs(x), p;
    return abn_pow10(&p, e10) == ABN_OK && abn_mul(&t, &t, &p) == ABN_OK && abn_add(b, b, &t) == ABN_OK;
}

static bool s_m(abn *o, const abn *x, const abn *y)     /* o = |x| × |y| */
{
    abn a = abn_abs(x), d = abn_abs(y);
    return abn_mul(o, &a, &d) == ABN_OK;
}

static bool s_lt(const abn *x, const abn *y, int k)    /* |x| × k < |y| */
{
    abn a = abn_abs(x), d = abn_abs(y), m = abn_from_int(k);
    return abn_mul(&a, &a, &m) == ABN_OK && abn_cmp(&a, &d) < 0;
}

/* the derivative's size D for function f at its argument t (bound tb, value v), or false near a singularity */
static __attribute__((noinline)) bool s_dsize(ctx *c, int f, const abn *t, const abn *tb, const abn *v, abn *D)
{
    abn one = abn_from_int(1), w, q;
    switch (f) {
    case F_SIN: case F_COS: case F_TANH: case F_ASINH: case F_ABS: *D = one; break;
    case F_ATAN: *D = mode_scale(c->angle, false); *D = abn_abs(D); break;
    case F_TAN:                                         /* 1 + TAN^2 */
        if (!s_m(&w, v, v) || abn_add(D, &w, &one) != ABN_OK || !s_lt(tb, &one, 0) || !s_m(&q, D, tb) ||
            !s_lt(&q, &one, 10))
            return false;
        break;
    case F_EXP: case F_ALOG: case F_SINH: case F_COSH:
        if (!s_lt(tb, &one, 2)) return false;           /* e^tb within 1 + 2 tb */
        w = abn_abs(v);
        if (abn_add(D, &w, &one) != ABN_OK) return false;
        if (f == F_ALOG && (q = abn_from_int(3), abn_mul(D, D, &q)) != ABN_OK) return false;
        break;
    case F_LN: case F_LOG:                              /* 1 ÷ t, t well away from 0 */
        if (!s_lt(tb, t, 4) || abn_div(D, &one, t) != ABN_OK) return false;
        *D = abn_abs(D);
        break;
    case F_ASIN: case F_ACOS: case F_ACOSH: case F_ATANH:
        if (!s_m(&w, t, t)) return false;               /* the distance: |1 - t^2| */
        if (abn_sub(&w, &one, &w) != ABN_OK) return false;
        w = abn_abs(&w);
        if (!s_lt(tb, &w, 8)) return false;
        if (f != F_ATANH && abn_sqrt(&w, &w) != ABN_OK) return false;
        if (abn_div(D, &one, &w) != ABN_OK) return false;
        if (f == F_ASIN || f == F_ACOS) q = mode_scale(c->angle, false), q = abn_abs(&q), abn_mul(D, D, &q);
        break;
    default: return false;
    }
    return true;
}

#define S_EVAL_DEPTH 8          /* the bound's walk: a constant nested deeper is undecided (192 B a level on the S3) */
#ifndef CASIM_VCHECK
#define CASIM_VCHECK 0          /* the tests' build (CAS 022 rule 5): each value the walk forms is const_val's, bit for bit */
#endif
/* a^e for a constant e that isn't a number, a > 0 shown (past 8 times its error): |e ln a| is off by at most
   q = 2 rel (|e| + δe) + δe |ln a|, and with q < 1/2 the value by |v| × (2 q + U × (130 + |e ln a|)).
   A level of its own (enter), so that a tower of powers takes no more stack than a nest of functions; too deep is no value */
static __attribute__((noinline)) int s_powx(ctx *c, ref a, ref e, abn *v, abn *b, int d)
{
    abn tb, ev, eb, L, w = abn_from_int(1), q, z;
    casim_status was = c->st;
    int st;
    if (!enter(c)) return c->st = was, CV_NO;
    if ((st = s_eval(c, a, v, &tb, d + 1)) == CV_OK) st = s_eval(c, e, &ev, &eb, d + 1);
    c->depth--;
    if (c->st == CASIM_NO_ROOM) c->st = was;
    if (st != CV_OK) return st;
    if (!s_lt(&tb, v, 8) || abn_ln(&L, v) != ABN_OK || abn_div(&tb, &tb, v) != ABN_OK ||     /* no ln below 0 */
        abn_mul(&z, &L, &ev) != ABN_OK || abn_exp(v, &z) != ABN_OK)                          /* const_pow's own value */
        return CV_NO;
    z = abn_abs(&z), ev = abn_abs(&ev);
    if (abn_add(&q, &ev, &eb) != ABN_OK || !s_m(&q, &q, &tb) || abn_add(&q, &q, &q) != ABN_OK || !s_m(&eb, &eb, &L) ||
        abn_add(&q, &q, &eb) != ABN_OK || !s_lt(&q, &w, 2))
        return CV_NO;
    w = abn_from_int(130), *b = abn_from_int(0);
    return abn_add(&w, &w, &z) == ABN_OK && s_b(b, &w, S_U) && abn_add(&q, &q, &q) == ABN_OK && abn_add(b, b, &q) == ABN_OK &&
           s_m(b, b, v) ? CV_OK : CV_NO;
}

static __attribute__((noinline)) int s_eval(ctx *c, ref r, abn *v, abn *b, int d)
{
    const node *x = nd(c, r);
    abn tv, tb, w, q;
    int st = CV_OK;
    *b = abn_from_int(0);
    if (d >= S_EVAL_DEPTH) return CV_NO;
    if (!enter(c)) return CV_NO;
    switch (x->kind) {                                  /* v as const_val forms it, from the parts' values (CAS 022) */
    case K_NUM: case K_PI:
        if ((st = const_val(c, r, v)) == CV_OK && !s_b(b, v, S_U)) st = CV_NO;
        break;
    case K_ADD: case K_MUL:
        w = abn_from_int(x->kind == K_MUL);
        for (int i = 0; i < x->n && st == CV_OK; i++) {
            if ((st = s_eval(c, list(c, x->a)[i], &tv, &tb, d + 1)) != CV_OK) break;
            if (x->kind == K_ADD) {
                if (abn_add(b, b, &tb) != ABN_OK || abn_add(&w, &w, &tv) != ABN_OK) st = CV_NO;
            } else {                                    /* |w|·tb + |tv|·b + b·tb */
                abn p1, p2, p3;
                if (!s_m(&p1, &w, &tb) || !s_m(&p2, &tv, b) || !s_m(&p3, b, &tb) || abn_add(b, &p1, &p2) != ABN_OK ||
                    abn_add(b, b, &p3) != ABN_OK || abn_mul(&w, &w, &tv) != ABN_OK)
                    st = CV_NO;
            }
            if (st == CV_OK && !s_b(b, &w, S_U)) st = CV_NO;
        }
        *v = w;                                         /* const_val's sum or product, in its order */
        break;
    case K_POW: {               /* |v| × (2 |e| rel + U × L), |e| rel < 1/2; L by const_pow's own path (CAS 022) */
        abn e, rel, L;
        const rat *ev = val(c, x->b);
        long k, m;
        int bits = 0;
        if (!is_num(c, x->b)) { st = s_powx(c, x->a, x->b, v, b, d); break; }
        if ((st = s_eval(c, x->a, &tv, &tb, d + 1)) != CV_OK) break;
        *v = tv;
        if ((st = const_pow(c, x->b, v)) != CV_OK) break;
        if (abn_is_zero(&tv) || !rat_abn(ev, &e) || abn_div(&rel, &tb, &tv) != ABN_OK) { st = CV_NO; break; }
        e = abn_abs(&e), rel = abn_abs(&rel), w = abn_abs(&tv);
        if (!s_m(&q, &e, &rel)) { st = CV_NO; break; }
        if (rat_whole(ev, &k) || ev->q == 2) {         /* by squaring (and one SQRT for p/2): 2 bits(p) + 6 roundings */
            for (m = ev->p < 0 ? -(long)ev->p : (long)ev->p; m; m >>= 1) bits++;
            L = abn_from_int(2 * bits + 6);
        } else {                                        /* exp(e ln a): U (130 + |e ln|a||) */
            if (abn_ln(&L, &w) != ABN_OK || !s_m(&L, &L, &e)) { st = CV_NO; break; }
            w = abn_from_int(130);
            if (abn_add(&L, &L, &w) != ABN_OK) { st = CV_NO; break; }
        }
        w = abn_from_int(1);
        if (!s_lt(&q, &w, 2) || !s_lt(&tb, &tv, 8)) { st = CV_NO; break; }    /* |e| rel < 1/2, and a base shown not 0 */
        *b = abn_from_int(0);
        if (!s_b(b, &L, S_U) || abn_add(&q, &q, &q) != ABN_OK || abn_add(b, b, &q) != ABN_OK || !s_m(b, b, v))
            st = CV_NO;
        break;
    }
    case K_FN: {
        abn D;
        if ((st = s_eval(c, x->a, &tv, &tb, d + 1)) != CV_OK || (st = cv_fn(c, x->id, tv, v)) != CV_OK) break;
        if (x->id == F_SIN || x->id == F_COS || x->id == F_TAN) {          /* the argument in radians */
            abn k = mode_scale(c->angle, true);
            if (!s_m(&tb, &tb, &k) || abn_mul(&tv, &tv, &k) != ABN_OK || !s_b(&tb, &tv, S_U)) { st = CV_NO; break; }
        }
        if (!s_dsize(c, x->id, &tv, &tb, v, &D) || !s_m(b, &D, &tb) || abn_add(b, b, b) != ABN_OK) {
            st = CV_NO;
            break;
        }
        w = abn_abs(v), q = abn_abs(&tv);               /* its own rounding: U (1 + |v| + |t|) */
        if (abn_add(&w, &w, &q) != ABN_OK || (q = abn_from_int(1), abn_add(&w, &w, &q)) != ABN_OK || !s_b(b, &w, S_U))
            st = CV_NO;
        break;
    }
    default: st = CV_NO;
    }
    c->depth--;
    if (CASIM_VCHECK && st == CV_OK) {  /* a value const_val wouldn't give, or gives otherwise: BAD_ARG, which fails the
                                           line in every golden check; const_val out of depth (NO_ROOM) compares nothing */
        casim_status was = c->st;
        abn t;
        int cs = const_val(c, r, &t);
        if (cs == CV_NO && c->st == CASIM_NO_ROOM && was != CASIM_NO_ROOM) c->st = was;
        else if (cs != CV_OK || memcmp(&t, v, sizeof t) != 0) c->st = CASIM_BAD_ARG;
    }
    return st;
}

/* a constant's sign: 1 or -1 when decided, 0 when not. A number decides itself; any other constant only when its
   value is past 8 times its error bound (s_eval) */
static __attribute__((noinline)) int s_sign(sw *s, ref k)
{
    ctx *c = s->c;
    abn v, b;
    if (is_num(c, k)) return val(c, k)->p > 0 ? 1 : val(c, k)->p < 0 ? -1 : 0;
    if (s_eval(c, k, &v, &b, 0) != CV_OK || !s_lt(&b, &v, 8)) return 0;
    return abn_is_negative(&v) ? -1 : 1;
}

/* x^e for a rational e: J. C. P. Miller's recurrence, P_k = Σ_{j=1..k} ((e+1)j - k) c_j P_{k-j} ÷ (k c_0) */
static __attribute__((noinline)) ref s_pow(sw *s, ref x, ref e)
{
    ctx *c = s->c;
    const rat *al = val(c, e);
    int v, n, sg;
    ref r, inv;
    if (!x) return 0;
    if (s_zero(c, x)) return al->p > 0 ? x : (s->fail = true, (ref)0);
    if (s_n(c, x) == 0) return s->shrt = s->fail = true, 0;
    n = s_exact(c, x) ? s->P : s_n(c, x);
    sg = s_sign(s, s_cs(c, x)[0]);
    if (al->q != 1) {                                   /* a fractional power: a positive base on this side */
        s->sided = true;
        if (sg <= 0) return s->fail = true, 0;
    } else if (al->p < 0 && sg == 0 && !is_num(c, s_cs(c, x)[0])) return s->fail = true, 0;
    if (((long long)s_v(c, x) * al->p) % al->q) return s->fail = true, 0;    /* t^(v·e): not a whole power */
    v = (int)((long long)s_v(c, x) * al->p / al->q);
    if (al->q == 1 && al->p > 0 && al->p <= 16) {       /* a whole power: products, no division ((K×X)^2) */
        r = x;
        for (long i = 1; i < al->p && r; i++) r = s_mul(s, r, x);
        return r;
    }
    r = s_new(s, v, n);
    if (!r) return 0;
    s_cs(c, r)[0] = ib_canon(c, power(c, s_cs(c, x)[0], e));
    inv = ib_canon(c, power(c, s_cs(c, x)[0], small(c, C_M1)));
    for (int k = 1; k < n && c->st == CASIM_OK; k++) {
        size_t m = c->used;
        ref acc = small(c, C_0);
        for (int j = 1; j <= k; j++) {
            rat f, t1;
            if (!rat_add(&t1, al, &(rat){1, 1}) || !rat_mul(&f, &t1, &(rat){j, 1}) || !rat_add(&f, &f, &(rat){-k, 1}))
                return s->fail = true, 0;
            acc = add2(c, acc, mul3(c, num(c, &f), s_ci(c, x, j), s_cs(c, r)[k - j]));
        }
        s_cs(c, r)[k] = s_keep(c, m, ib_canon(c, mul3(c, acc, inv, num(c, &(rat){1, k}))));
    }
    return s_norm(s, r);
}

/* S, C for w(0) = 0: S' = w'·C, C' = g·w'·S (g = -1: SIN and COS; 1: SINH and COSH), by the coefficients */
static __attribute__((noinline)) bool s_pair(sw *s, ref w, int g, ref *S, ref *C)
{
    ctx *c = s->c;
    int N = s_prec(c, w);
    if (s_zero(c, w)) {
        *S = s_const(s, small(c, C_0));
        *C = s_const(s, small(c, C_1));
        return *S && *C;
    }
    if (s_v(c, w) < 1) return s->fail = true, false;
    if (N > s_v(c, w) + s->P + 2) N = s_v(c, w) + s->P + 2;
    *S = s_new(s, 0, N);
    *C = s_new(s, 0, N);
    if (!*S || !*C) return false;
    s_cs(c, *C)[0] = small(c, C_1);
    for (int k = 1; k < N && c->st == CASIM_OK; k++)
        for (int half = 0; half < 2; half++) {          /* S_k from C's coefficients, then C_k from S's */
            size_t m = c->used;
            ref acc = small(c, C_0), *from = s_cs(c, half ? *S : *C);
            for (int j = 1; j <= k; j++)
                acc = add2(c, acc, mul3(c, num(c, &(rat){j, k}), s_at(s, w, j), from[k - j]));
            if (half && g < 0) acc = neg(c, acc);
            s_cs(c, half ? *C : *S)[k] = s_keep(c, m, ib_canon(c, acc));
        }
    *S = s_norm(s, *S);
    *C = s_norm(s, *C);
    return true;
}

/* x' (by t) when up, ∫x when not: v below 0 can't (a t^-1 integrand is a logarithm: rule 3) */
static __attribute__((noinline)) ref s_dint(sw *s, ref x, bool up)
{
    ctx *c = s->c;
    int v, n, d;
    ref r;
    if (s_zero(c, x)) return x;
    v = s_v(c, x), n = s_n(c, x);
    if (v < 0) return s->fail = true, 0;
    d = up && v == 0;                   /* the constant goes */
    r = s_new(s, up ? v - !d : v + 1, n - d > 0 ? n - d : 0);
    if (r) nd(c, r)->b = nd(c, x)->b;
    for (int i = d; r && i < n; i++)
        s_cs(c, r)[i - d] = ib_canon(c, mul2(c, num(c, &(rat){up ? v + i : 1, up ? 1 : v + i + 1}), s_cs(c, x)[i]));
    return s_norm(s, r);
}

/* f(u0), a function at a constant: 0 when it has no value (LN(0)) or, with domain, no sure one */
static __attribute__((noinline)) ref s_fval(sw *s, int id, ref u0, bool domain)
{
    ctx *c = s->c;
    abn t;
    ref r = ib_canon(c, fn(c, id, u0));
    if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK, s->fail = true;
    if (s->fail || c->st != CASIM_OK) return 0;
    if (domain && const_val(c, r, &t) != CV_OK) return s->fail = true, 0;
    return r;
}

static ref ser(sw *s, ref r);

/* f(u) from u's series: the pairs' recurrences for SIN, COS, TAN, EXP, ALOG and the hyperbolic ones; the rest (LN,
   LOG, the inverse functions) as f(u0) + ∫ f'(u)·u', f'(u) derive's own, walked with u's series in the placeholder */
static __attribute__((noinline)) ref s_fn(sw *s, int id, ref U)
{
    ctx *c = s->c;
    ref u0, w, S, C, k0, k1, y, g, G;
    if (!U) return 0;
    if (s_zero(c, U)) u0 = small(c, C_0), w = U;
    else if (s_n(c, U) == 0) return s->shrt = s->fail = true, 0;
    else if (s_v(c, U) < 0) return s->fail = true, 0;
    else if (s_v(c, U) > 0) u0 = small(c, C_0), w = U;
    else {
        u0 = s_cs(c, U)[0];
        w = s_add(s, U, s_const(s, ib_canon(c, neg(c, u0))));
    }
    if (!w) return 0;
    switch (id) {
    case F_ABS: {                       /* (SGN is refused in taylor's and limit's text, as derive refuses it) */
        int sg;
        if (s_zero(c, U)) return U;
        if (!(sg = s_sign(s, s_cs(c, U)[0]))) return s->fail = true, 0;
        s->sided = true;
        return sg > 0 ? U : s_scale(s, U, small(c, C_M1));
    }
    case F_SIN:
    case F_COS:
    case F_TAN:
        if (!s_pair(s, s_scale(s, w, ib_canon(c, angle_factor(c, false))), -1, &S, &C)) return 0;
        k0 = s_fval(s, F_SIN, u0, false), k1 = s_fval(s, F_COS, u0, false);
        if (!k0 || !k1) return 0;
        y = s_add(s, s_scale(s, C, k0), s_scale(s, S, k1));                     /* SIN(u0 + w) */
        if (id == F_SIN) return y;
        g = s_add(s, s_scale(s, C, k1), s_scale(s, S, ib_canon(c, neg(c, k0))));  /* COS(u0 + w) */
        return id == F_COS ? g : s_mul(s, y, s_pow(s, g, small(c, C_M1)));
    case F_SINH:
    case F_COSH:
    case F_TANH:
        if (!s_pair(s, w, 1, &S, &C)) return 0;
        k0 = s_fval(s, F_SINH, u0, false), k1 = s_fval(s, F_COSH, u0, false);
        if (!k0 || !k1) return 0;
        y = s_add(s, s_scale(s, C, k0), s_scale(s, S, k1));
        if (id == F_SINH) return y;
        g = s_add(s, s_scale(s, C, k1), s_scale(s, S, k0));
        return id == F_COSH ? g : s_mul(s, y, s_pow(s, g, small(c, C_M1)));
    case F_EXP:
    case F_ALOG:
        if (id == F_ALOG) w = s_scale(s, w, ib_canon(c, fn(c, F_LN, small(c, C_10))));
        if (!s_pair(s, w, 1, &S, &C)) return 0;
        k0 = s_fval(s, id, u0, false);
        return k0 ? s_scale(s, s_add(s, C, S), k0) : 0;
    case F_LN: case F_LOG: case F_ASIN: case F_ACOS: case F_ATAN: case F_ASINH: case F_ACOSH: case F_ATANH: {
        int var = c->var;
        k0 = s_fval(s, id, u0, true);
        if (!k0) return 0;
        c->var = S_PH;                  /* f'(u), derive's own, with u the placeholder */
        g = ib_canon(c, deriv(c, fn(c, id, leaf(c, K_VAR, S_PH))));
        c->var = var;
        s->phs = U;
        G = ser(s, g);
        s->phs = 0;
        return s_add(s, s_const(s, k0), s_dint(s, s_mul(s, G, s_dint(s, U, true)), false));
    }
    }
    return s->fail = true, 0;
}

static ref ser_(sw *s, ref r)
{
    ctx *c = s->c;
    const node *x = nd(c, r);
    ref acc;
    if (x->kind == K_VAR && x->id == S_PH) return s->phs;
    if (!contains(c, r, c->var) && !contains(c, r, S_PH)) return s_const(s, r);
    switch (x->kind) {
    case K_VAR: {
        ref v = s_new(s, 0, 2);
        if (!v) return 0;
        nd(c, v)->b = 1;
        s_cs(c, v)[0] = s->a;
        s_cs(c, v)[1] = small(c, s->side > 0 ? C_1 : C_M1);
        return s_norm(s, v);
    }
    case K_ADD:
    case K_MUL:
        acc = ser(s, list(c, x->a)[0]);
        for (int i = 1; i < nd(c, r)->n && acc; i++) {
            ref y = ser(s, list(c, nd(c, r)->a)[i]);
            acc = nd(c, r)->kind == K_ADD ? s_add(s, acc, y) : s_mul(s, acc, y);
        }
        return acc;
    case K_POW:
        if (contains(c, x->b, c->var) || !is_num(c, x->b)) return s->fail = true, 0;
        return s_pow(s, ser(s, x->a), x->b);
    case K_FN: return s_fn(s, x->id, ser(s, x->a));
    }
    return s->fail = true, 0;
}

/* r's series, its work compacted when it returns (rule 2); 0 when the route can't make it */
static ref ser(sw *s, ref r)
{
    ctx *c = s->c;
    size_t mark = c->used;
    ref v;
    if (s->fail || c->st != CASIM_OK || !enter(c)) return 0;
    v = ser_(s, r);
    if (v && !s->fail && c->st == CASIM_OK && v >= (ref)(mark / 8u)) v = compact(c, mark, v);
    c->depth--;
    return s->fail || c->st != CASIM_OK ? 0 : v;
}

/* a side's series for taylor: 1 when it is known past order n, 0 when more precision may do, -1 when the route can't
   (rule 1: a result of order below 0 is a pole at a) */
static int s_use(sw *s, ref R, int n)
{
    if (s->c->st != CASIM_OK) return -1;
    if (!R) return s->shrt ? 0 : -1;
    if (!s_zero(s->c, R) && s_v(s->c, R) < 0) return -1;
    return s_prec(s->c, R) > n;
}

/* taylor's series route (rules 2, 4 and 6), after the derivatives' refusal (c->st, NO_ROOM or UNDECIDED): the text's
   terms to order n into w as the derivatives print them, OK; UNDEFINED where the two sides differ at an order to n by a
   decided amount; the refusal when it can't tell */
static __attribute__((noinline)) casim_status taylor_ser(ctx *c, ref a, ref xa, int n, out_t *w)
{
    casim_status was = c->st;
    bool at0 = is_k(c, a, 0, 1);
    size_t base;
    ref f;
    c->st = CASIM_OK;
    f = ib_canon(c, parse(c));          /* the text again (rule 7 has checked it): the derivatives took f's place */
    base = c->used;
    for (int P = n + 3; P <= n + 11; P += 4) {
        sw s = {c, a, 0, 1, P, false, false, false};
        ref R = ser(&s, f), L = 0;
        int u = s_use(&s, R, n);
        if (u > 0 && s.sided) {         /* rule 4: f(a - t) = Σ (-1)^k c_k t^k where f has its Taylor terms */
            s.side = -1, s.fail = s.shrt = false;
            L = ser(&s, f);
            u = s_use(&s, L, n);
        }
        if (u < 0) break;
        if (u == 0) {
            taylor_drop(c, base);
            continue;
        }
        for (int k = 0; L && k <= n; k++) {
            ref d = ib_canon(c, add2(c, s_at(&s, R, k), k % 2 ? s_at(&s, L, k) : neg(c, s_at(&s, L, k))));
            if (c->st != CASIM_OK) return was;
            if (!is_k(c, d, 0, 1)) return s_sign(&s, d) ? CASIM_UNDEFINED : was;
        }
        for (int k = 0; k <= n && c->st == CASIM_OK && !w->full; k++) taylor_term(c, w, s_at(&s, R, k), xa, k, at0);
        return c->st == CASIM_OK ? CASIM_OK : was;
    }
    return was;
}

/* CAS 023 rule 2: a letter besides var in the typed tree r (contains() reads only canonical trees) */
static bool raw_letter(ctx *c, ref r, int var)
{
    int kind;
    bool h = false;
    if (!r || !enter(c)) return false;
    kind = nd(c, r)->kind;
    if (kind == K_VAR) h = nd(c, r)->id != var && nd(c, r)->id < 26;
    else if (kind == K_FN || kind == K_RFN || kind == K_NEG || kind == K_GROUP) h = raw_letter(c, nd(c, r)->a, var);
    else if (kind == K_POW || kind == K_BPOW || kind == K_BDIV || kind == K_BMUL || kind == K_BADD || kind == K_BSUB)
        h = raw_letter(c, nd(c, r)->a, var) || raw_letter(c, nd(c, r)->b, var);
    else if (kind == K_ADD || kind == K_MUL)
        for (int i = 0; i < nd(c, r)->n && !h; i++) h = raw_letter(c, list(c, nd(c, r)->a)[i], var);
    c->depth--;
    return h;
}

typedef struct {
    cdset *S;
    int var;
    ref a;                              /* the point the parts are valued at, or 0: taken as they are */
    signed char corner;                 /* 1 taylor: ABS's and SGN's corner and the inverse functions; -1 its order 0:
                                           no corner; 2 limit: SGN's alone; 0 an answer's own parts: neither */
} cdwalk;

static ref td_g023(ctx *c, ref u, char k);

/* CAS 073: the value a function's condition is about: TAN's COS(u) (≠ 0), ACOSH's u-1 (> 0), and 1-u^2 (> 0) for ASIN,
   ACOS and ATANH, which cd_gt writes ABS(u)<1 */
static __attribute__((noinline)) ref cd_arg(ctx *c, ref u, int id)
{
    if (id == F_TAN) return fn(c, F_COS, u);
    if (id == F_ACOSH) return ib_canon(c, add2(c, u, small(c, C_M1)));
    return id == F_ASIN || id == F_ACOS || id == F_ATANH ? td_g023(c, u, 'a') : u;
}

/* what u^e needs of u: > 0 ('>': e not whole, or holding var), ≠ 0 ('!') or nothing (0) */
static __attribute__((noinline)) char cd_pow(ctx *c, ref r, int var)
{
    ref e = nd(c, r)->b;
    int s;
    if (!is_num(c, e)) e = ib_canon(c, e);
    if (c->st != CASIM_OK) return 0;
    if (contains(c, e, var)) return '>';
    s = lm_sgn(c, e);
    return !eq_whole(c, e) ? '>' : s < 0 ? '!' : 0;
}

/* the condition itself: u at the point, as its function needs it */
static __attribute__((noinline)) void cd_put(ctx *c, ref r, const cdwalk *W, ref u, char op)
{
    if (W->a) {
        c->sub_var = W->var, c->sub_val = W->a;
        u = canon(c, nd(c, r)->kind >= K_NEG ? u : check_rewrite(c, u));
        c->sub_val = 0, c->sub_var = -1;
        if (c->st == CASIM_UNDEFINED) {
            c->st = CASIM_OK;
            return;
        }
    }
    if (nd(c, r)->kind == K_FN || nd(c, r)->kind == K_RFN) u = cd_arg(c, u, nd(c, r)->id);
    cd_note(c, W->S, u, op, W->var);
}

/* CAS 023 rules 2 and 4: what node r needs, noted when it holds a letter: a divisor's value (÷, INV, a negative power)
   ≠ 0, TAN's COS ≠ 0, LN's, LOG's and SQRT's argument and a fractional power's base > 0, and for taylor ABS's and
   SGN's argument ≠ 0 (the corner) when it holds var as canon reads it (ABS(K) is no corner: abacus #9525, h023's L053);
   valued at the point when there is one. r is a typed tree (taylor's rule 7) or a canonical one (limit). Out of
   cd_walk's recursion, as taylor_hole's valuing is out of its own */
static __attribute__((noinline)) void cd_at(ctx *c, ref r, const cdwalk *W)
{
    int kind = nd(c, r)->kind, id = nd(c, r)->id;
    bool f_ = kind == K_FN || kind == K_RFN;
    char op = '!';
    ref u = 0;
    if (kind == K_BDIV) u = nd(c, r)->b;
    else if (f_ && (id == F_INV || id == F_TAN ||
                    (W->corner > 0 && (id == F_SGN || (id == F_ABS && W->corner == 1)) && contains(c, canon(c, nd(c, r)->a), W->var))))
        u = nd(c, r)->a;
    else if (f_ && (id == F_LN || id == F_LOG || id == F_SQRT ||
                    (W->corner && (id == F_ASIN || id == F_ACOS || id == F_ATANH || id == F_ACOSH))))
        u = nd(c, r)->a, op = '>';
    else if (kind == K_BPOW || kind == K_POW) {
        if ((op = cd_pow(c, r, W->var)) != 0) u = nd(c, r)->a;
    }
    if (u && c->st == CASIM_OK) cd_put(c, r, W, u, op);
}

static void cd_walk(ctx *c, ref r, const cdwalk *W)
{
    int kind;
    if (c->st != CASIM_OK || !enter(c)) return;
    cd_at(c, r, W);
    kind = nd(c, r)->kind;
    if (kind == K_FN || kind == K_RFN || kind == K_NEG || kind == K_GROUP) cd_walk(c, nd(c, r)->a, W);
    else if (kind == K_POW || kind == K_BPOW || kind == K_BDIV || kind == K_BMUL || kind == K_BADD || kind == K_BSUB)
        cd_walk(c, nd(c, r)->a, W), cd_walk(c, nd(c, r)->b, W);
    else if (kind == K_ADD || kind == K_MUL)
        for (int i = 0; i < nd(c, r)->n; i++) cd_walk(c, list(c, nd(c, r)->a)[i], W);
    c->depth--;
}

/* CAS 075: no series for a corner at a (an SGN(0) in the derivative f, or f 0: the two sides' series differ), but the typed
   text raw is real on one side of a only, as a root's or a LN's argument, or its kin's, changes sign there: ABS and SGN have
   no corner on that side (abacus #33008) */
static __attribute__((noinline)) bool taylor_edge(ctx *c, ref f, ref raw, int var, ref a)
{
    bool one = false;
    tdset T;
    tdc D;
    c->st = CASIM_OK;
    if (f && !sgn_count(c, f, var, a)) return false;
    if (!td_raw(c, raw, &T, -1)) return c->st != CASIM_OK;
    for (int q = 0; q < T.n && !one && c->st == CASIM_OK && td_entry(c, &T, q, &D, -1); q++)
        for (int j = 0; j < D.n && !one && c->st == CASIM_OK; j++) {
            char k = D.k[j];
            ref g = k == '!' || k == 'n' || k == 't' || !contains(c, D.u[j], var) ? 0 : td_g(c, D.u[j], k);
            one = g && taylor_zero(c, g, var, a) && taylor_turns(c, g, var, a) != 0;
        }
    return one || c->st != CASIM_OK;
}

static bool taylor_alone(ctx *c, int var, ref a);
static void taylor_rows(ctx *c, cdset *C, int var, ref a);

static __attribute__((noinline)) casim_status do_taylor(const char *eqn, int var, const char *point, int n, int angle,
                                                        char *out, size_t cap, void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref f = SPARE, a, xa, raw = SPARE;
    char *tb;
    abn av;
    rat kf = {1, 1};
    size_t ocap = cap < SLOT ? cap : SLOT, base, tt;
    int chars = 0;
    bool at0;
    out_t w = {out, ocap, 0, false};
    if (cap) out[0] = '\0';
    if (!eqn || !point || n < 0 || n > TAYLOR_MAX) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.var = var;                        /* the names derive refuses are refused here too (not opaque): it derives */
    c.val0 = n == 0;
    c.sub_var = -1;
    if (c.st == CASIM_OK) f = parse(&c);
    if (c.st == CASIM_OK && nd(&c, f)->kind == K_REQ) return CASIM_BAD_ARG;        /* an equation */
    for (const char *p = eqn; *p; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    {
        raw = f;
        a = c.st == CASIM_OK ? read_bound(&c, point, chars + 1, &av) : SPARE;    /* rule 3 */
        c.s = eqn;
        if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
        /* rule 7: the typed f decides. Each part of the tree as typed is valued at a before canon could cancel or fold
           it (X÷X at 0 is 0÷0, 0×LN(X) has LN(0)); the derivatives come from the canonical f */
        taylor_check(&c, raw, var, a);
        if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
        f = canon(&c, raw);
        if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    }
    at0 = is_k(&c, a, 0, 1);
    xa = at0 ? leaf(&c, K_VAR, var) : canon(&c, add2(&c, leaf(&c, K_VAR, var), neg(&c, a)));
    /* two text buffers at the arena's top, out of the nodes' reach: each derivative is printed into one, the arena goes
       back to base, and it is read again (a canonical form prints exactly), so a step holds one derivative and its
       work; c.s is the buffer the current tree was read from (a K_LIT keeps its text there), so they alternate */
    tt = arena_cap >= TAYLOR_BIG_ARENA ? TAYLOR_TEXT_BIG : TAYLOR_TEXT;
    base = c.used;
    if (c.top < c.used + 2 * tt + 64) {         /* no room for the buffers: NO_ROOM, which CAS 021's route may answer */
        if (!ocap) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
        c.st = CASIM_NO_ROOM, tt = 0;
    }
    c.top -= 2 * tt;
    tb = (char *)c.mem + c.top;
    c.opaque = c.own_text = true;               /* from here the parser reads only the derivatives casim printed */
    if (CASIM_SER == 2 && c.st == CASIM_OK) c.st = CASIM_UNDECIDED;     /* the tests' build: the series route alone */
    for (int k = 0; k <= n && c.st == CASIM_OK; k++) {
        ref v;
        rat inv;
        if (k > 0 && !rat_mul(&kf, &kf, &(rat){k, 1})) return c.st = CASIM_NO_ROOM, finish(&c, SPARE, out, ocap);
        c.sub_var = var, c.sub_val = a;
        v = check_rewrite(&c, f);                           /* f^(k)(a), exact */
        c.sub_val = 0, c.sub_var = -1;
        taylor_check(&c, f, var, a);                        /* rule 7: it has a value there */
        if (c.st == CASIM_UNDEFINED) c.st = CASIM_OK, c.st = taylor_corner(&c, f, var, a, k);   /* CAS 016 rule 2 */
        if (c.st != CASIM_OK) break;
        rat_make(&inv, kf.q, kf.p);
        taylor_term(&c, &w, canon(&c, mul2(&c, v, num(&c, &inv))), xa, k, at0);    /* c_k's term, into out */
        if (w.full || k == n || c.st != CASIM_OK) break;
        {
            char *buf = tb + (k % 2) * tt;
            out_t tw = {buf, tt, 0, false};
            print(&c, &tw, canon(&c, deriv(&c, f)));
            if (c.st != CASIM_OK) break;
            if (tw.full) {
                c.st = CASIM_NO_ROOM;
                break;
            }
            taylor_drop(&c, base);
            c.s = buf;
            f = canon(&c, parse(&c));
        }
    }
    c.s = eqn;
    if (CASIM_SER && ocap && (c.st == CASIM_NO_ROOM || c.st == CASIM_UNDECIDED)) {
        c.top += 2 * tt, c.opaque = c.own_text = false;     /* CAS 021 rule 1: the series route, only where this */
        taylor_drop(&c, base);                               /* one refused */
        w.n = 0, w.full = false;
        c.st = taylor_ser(&c, a, xa, n, &w), f = 0;
    }
    if (n > 0 && (c.st == CASIM_OK || c.st == CASIM_UNDECIDED) && !w.full) {
        c.opaque = c.own_text = false;
        taylor_drop(&c, base);
        if (taylor_alone(&c, var, a)) return c.st = CASIM_UNDEFINED, finish(&c, SPARE, out, ocap);
    }
    if (c.st == CASIM_UNDEFINED) c.st = taylor_edge(&c, f, raw, var, a) ? CASIM_UNDECIDED : CASIM_UNDEFINED;
    if (c.st == CASIM_OK && !w.full && w.n == 0) puts_(&w, "0");
    if (c.st == CASIM_OK && !w.full && raw_letter(&c, raw, var)) {
        cdset C = {{0}, {0}, false, 0};
        cdwalk W = {&C, var, a, n > 0 ? 1 : -1};            /* CAS 023: the typed f's conditions at a, as rows; order 0
                                                               is f's value, where a corner is no hole (#9525) */
        c.opaque = c.own_text = false;
        cd_walk(&c, raw, &W);
        if (n > 0 && c.st == CASIM_OK) taylor_rows(&c, &C, var, a);
        cd_print(&c, &w, &C, true);
    }
    if ((c.st != CASIM_OK || w.full) && ocap) out[0] = '\0';
    if (c.st != CASIM_OK) return c.st;
    return w.full ? CASIM_TOO_LONG : CASIM_OK;
}

static __attribute__((noinline)) casim_status taylor_(const char *eqn, int var, const char *point, int n, int model, int angle,
                            char *out, size_t cap, void *arena, size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model)) return CASIM_BAD_ARG;
    return do_taylor(eqn, var, point, n, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
}

casim_status casim_taylor(const char *eqn, int var, const char *point, int n, int model, int angle, char *out,
                          size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(taylor_(eqn, var, point, n, model, angle, out, cap, arena, arena_cap), out, cap);
}

/* ---- integration by substitution and by parts (unit CAS 017) ----
   When the table and the rational path refuse (work/017-substitution-and-parts.md). The canonical integrand, term by
   term: the table and the rational path on each term's printed form, read back as typed; then substitution (rule 3)
   and parts (rule 4), whose pieces are integrated by this whole procedure, at most IB_DEPTH deep and IB_TRIES tries an
   integrand. Every answer is proven from checked pieces before it is kept: the table's and the rational path's their
   own way, a substitution's by G checked in U and G(u)×u' against the term, a part's by (uv)' = term + v×u' with
   ∫v×u' checked where it was made, the loop's and the cycle's whole. */

#define IB_DEPTH 4
#define IB_TRIES 160
#define IB_TEXT 384                     /* a term's printed form, read back by the table or the rational path */
#define IB_CANDS 12
#define IB_WHOLE 1000000                /* S2.6: the whole form's largest scale */

/* the integrand's own choice, for its steps (rule 8): the plan (ib_choose) replays ib's order at depth 0, and r holds
   u, g (substitution); u, v, w, and u2, v2, k (parts, the cycle); k (a constant factor). Only substitution's u and g
   are noted during the search (ib_inner), as a note in ib_parts moved ib's frame (240 -> 256 on the host, measured) */
enum { IBH_NONE, IBH_SUB, IBH_PARTS, IBH_CYCLE, IBH_CONST };

typedef struct {
    int tries;
    bool ranout;                        /* a try anywhere ran out (the rational path at any depth, the arena, the depth
                                           guard): NO_ROOM when nothing answers, never NOT_INTEGRABLE (abacus #8359) */
    int how;                            /* the choice at depth 0 */
    ref r[6];
} ib_t;

static ref ib(ctx *c, ib_t *B, ref t, int var, int d);

/* the choice at depth 0, for the steps: out of line, so that ib's frame stays as it was */
static __attribute__((noinline)) void ib_rec(ib_t *B, int how, int at, ref a, ref b, ref c)
{
    B->how = how, B->r[at] = a, B->r[at + 1] = b, B->r[at + 2] = c;
}

/* canon, called once: the section's calls through this one (and CAS 021's series route's) leave gcc's inlining of canon
   elsewhere as it was (an out-of-line canon appeared when they called it directly) */
static __attribute__((noinline)) ref ib_canon(ctx *c, ref r)
{
    return canon(c, r);
}

/* neg, called once, for the same reason: chain's frame moved 64 -> 48 on the S3 when the section called neg itself
   (measured: wrapping canon alone left it at 48, neg alone gave 64) */
static __attribute__((noinline)) ref ib_neg(ctx *c, ref r)
{
    return neg(c, r);
}

/* 1÷r, canonical; out of line so that ib_keeps's frame stays as it was (80 -> 112 on the host with power inline) */
static __attribute__((noinline)) ref ib_inv(ctx *c, ref r)
{
    return ib_canon(c, power(c, r, small(c, C_M1)));
}

/* the arena back to mark after a try that refused or ran out: room run out deep in the search (the arena, or the
   depth guard) is a refusal there, as rule 6 keeps NO_ROOM for a term of the input's own sum (ib_rational's) */
static __attribute__((noinline)) bool ib_fail(ctx *c, size_t mark)
{
    c->st = CASIM_OK;
    c->starved = false;
    taylor_drop(c, mark);
    return true;
}

/* t printed into a buffer under the arena's top; NOT_INTEGRABLE when it doesn't fit */
static char *ib_print(ctx *c, ref t, size_t len)
{
    char *buf;
    out_t tw;
    if (c->top < c->used + len + 256) return c->st = CASIM_NO_ROOM, NULL;
    c->top -= len;
    buf = (char *)c->mem + c->top;
    tw = (out_t){buf, IB_TEXT, 0, false};
    print(c, &tw, t);
    if (c->st == CASIM_OK && tw.full) c->st = CASIM_NOT_INTEGRABLE;
    return c->st == CASIM_OK ? buf : NULL;
}

/* the table (CAS 006), as typed, on t's printed form */
static ref ib_table(ctx *c, ref t, int var)
{
    size_t top = c->top;
    const char *s = c->s;
    int v0 = c->var;
    char *buf = ib_print(c, t, IB_TEXT);
    ref F = SPARE;
    c->var = var;
    if (buf) {
        c->s = buf;
        F = integ(c, parse(c), var);
        if (c->st == CASIM_OK) F = ib_canon(c, F);
    }
    c->var = v0, c->s = s, c->top = top;
    return c->st == CASIM_OK ? F : SPARE;
}

/* the product of t's factors free of var that aren't numbers (π, LN(2), A, 180÷π from DEG's ATAN), or 0 when none:
   the rational path takes only rational coefficients */
static ref ib_const(ctx *c, ref t, int var)
{
    ref k = 0;
    if (nd(c, t)->kind != K_MUL) return 0;
    for (int i = 0; i < nd(c, t)->n; i++) {
        ref f = list(c, nd(c, t)->a)[i];
        if (!is_num(c, f) && !contains(c, f, var)) k = k ? mul2(c, k, f) : f;
    }
    return k;
}

/* t as partfrac reads a rational function of var: numbers, var, sums, products and whole powers (no other letter,
   no function, no π) */
static __attribute__((noinline)) bool ib_ratfn(ctx *c, ref t, int var)
{
    const node *x = nd(c, t);
    if (x->kind == K_NUM) return true;
    if (x->kind == K_VAR) return x->id == var;
    if (x->kind == K_POW) return is_num(c, x->b) && val(c, x->b)->q == 1 && ib_ratfn(c, x->a, var);
    if (x->kind != K_ADD && x->kind != K_MUL) return false;
    for (int i = 0; i < x->n; i++)
        if (!ib_ratfn(c, list(c, x->a)[i], var)) return false;
    return true;
}

/* the rational path (CAS 013) on t's printed form, in the arena's free part, its answer read back; a constant factor
   ib_const finds comes out first and goes back on the answer. Its NO_ROOM is a refusal here: other rules may still
   answer, and at any depth it is noted, so that when nothing answers the whole is NO_ROOM (abacus #8359) */
static ref ib_rational(ctx *c, ib_t *B, ref t, int var)
{
    size_t top = c->top;
    const char *s = c->s;
    ref k = ib_const(c, t, var), u = k ? ib_canon(c, mul2(c, t, ib_inv(c, k))) : t;
    char *buf = ib_print(c, u, 2 * IB_TEXT), *ob = buf + IB_TEXT;
    casim_status st;
    ref F = SPARE;
    if (buf && c->st == CASIM_OK) {
        /* where partfrac can't start in the room left, the rational path's refusal is the room's for a rational u
           (abacus #8413: SIN(X)+1÷(3×X^2+2×X+8) at 8 KB), and only the form's for any other */
        if (c->top - c->used < ir_need(c->mem + c->used) && ib_ratfn(c, u, var)) st = CASIM_NO_ROOM;
        else st = do_irational(buf, var, c->angle | ((c->nm & NM_DEC) ? ANGLE_DEC : 0), ob, IB_TEXT, c->mem + c->used, c->top - c->used, c->rtl);
        if (st == CASIM_OK) {
            c->s = ob;
            F = ib_canon(c, parse(c));
            if (k && nd(c, F)->kind == K_ADD) {        /* term by term: -90×LN(…)÷π+ATAN(X+1), not -90×(LN(…)-…)÷π */
                ref acc = small(c, C_0);
                for (int i = 0; i < nd(c, F)->n; i++) acc = add2(c, acc, mul2(c, k, list(c, nd(c, F)->a)[i]));
                F = ib_canon(c, acc);
            } else if (k) F = ib_canon(c, mul2(c, k, F));
        } else {
            if (st == CASIM_NO_ROOM) B->ranout = true;
            c->st = CASIM_NOT_INTEGRABLE;
        }
    }
    c->s = s, c->top = top;
    return c->st == CASIM_OK ? F : SPARE;
}

/* r with every subtree equal to u replaced by the letter U, canonical */
static ref ib_replace(ctx *c, ref r, ref u, int U)
{
    const node *x = nd(c, r);
    ref v = r;
    if (c->st != CASIM_OK || !enter(c)) return SPARE;
    if (cmp(c, r, u) == 0) v = leaf(c, K_VAR, U);
    else if (x->kind == K_FN) v = fn(c, x->id, ib_replace(c, x->a, u, U));
    else if (x->kind == K_POW) {
        ref b = ib_replace(c, x->a, u, U), e = ib_replace(c, nd(c, r)->b, u, U);
        v = power(c, b, e);
    } else if (x->kind == K_ADD || x->kind == K_MUL) {
        int n = x->n, kind = x->kind;
        ref l = grab(c, (size_t)n * sizeof(ref));
        if (l) {
            for (int i = 0; i < n; i++) {
                ref y = ib_replace(c, list(c, nd(c, r)->a)[i], u, U);
                list(c, l)[i] = y;
            }
            v = kind == K_ADD ? add(c, list(c, l), n) : mul(c, list(c, l), n);
        }
    }
    c->depth--;
    return v;
}

/* rule 3's candidates for u: each function holding var, its argument and each power's base, in tree order */
static void ib_cands(ctx *c, ref r, int var, ref *cs, int *n)
{
    const node *x = nd(c, r);
    if (*n >= IB_CANDS || !contains(c, r, var) || x->kind == K_VAR || !enter(c)) return;
    if (x->kind == K_FN) {
        cs[(*n)++] = r;
        ib_cands(c, x->a, var, cs, n);
        if (*n < IB_CANDS && nd(c, x->a)->kind != K_VAR) cs[(*n)++] = x->a;
    } else if (x->kind == K_POW) {
        ib_cands(c, x->a, var, cs, n);
        if (*n < IB_CANDS && nd(c, x->a)->kind != K_VAR) cs[(*n)++] = x->a;
    } else if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < nd(c, r)->n && *n < IB_CANDS; i++) ib_cands(c, list(c, nd(c, r)->a)[i], var, cs, n);
    c->depth--;
}

static bool ib_den(ctx *c, ref t, ref b);

/* r is never 0 or negative for real letters: a positive constant, π, an even whole power, a product of these, and a sum
   of such terms with a positive constant among them (EXP(X)×SIN(A×X)'s A^2+1, in DEG A^2×π^2+32400) */
static bool ib_semi(ctx *c, ref r)
{
    const node *x = nd(c, r);
    if (x->kind == K_NUM) return val(c, r)->p > 0;
    if (x->kind == K_PI) return true;
    if (x->kind == K_POW) return is_num(c, x->b) && val(c, x->b)->q == 1 && val(c, x->b)->p % 2 == 0;
    if (x->kind == K_MUL) {
        for (int i = 0; i < x->n; i++)
            if (!ib_semi(c, list(c, nd(c, r)->a)[i])) return false;
        return true;
    }
    return false;
}

static bool ib_positive(ctx *c, ref r)
{
    const node *x = nd(c, r);
    bool k = false;
    if (x->kind != K_ADD) return x->kind == K_NUM ? val(c, r)->p > 0 : x->kind == K_PI;
    for (int i = 0; i < x->n; i++) {
        ref y = list(c, nd(c, r)->a)[i];
        if (!ib_semi(c, y)) return false;
        k = k || nd(c, y)->kind == K_NUM || nd(c, y)->kind == K_PI;
    }
    return k;
}

/* rule 2: every expression of another letter that r divides by (one without r's var) is one t divides by already:
   a parameter may be 0, and the answer must have a value wherever the integrand has one (SIN(A×X)×COS(X)'s cycle
   divides by A^2-1, X×EXP(A×X^2)'s substitution by A) */
static bool ib_letters_kept(ctx *c, ref r, int var, ref t)
{
    const node *x = nd(c, r);
    bool ok = true;
    if (!enter(c)) return false;
    if (x->kind == K_POW && nd(c, x->b)->kind == K_NUM && val(c, x->b)->p < 0 && !contains(c, x->a, var)) {
        bool letter = false;
        for (int l = 0; l < 26 && !letter; l++) letter = contains(c, x->a, l);
        if (letter && !ib_positive(c, x->a)) ok = ib_den(c, t, x->a);
    }
    if (ok && (x->kind == K_POW || x->kind == K_FN))
        ok = ib_letters_kept(c, x->a, var, t) && (x->kind != K_POW || ib_letters_kept(c, nd(c, r)->b, var, t));
    else if (ok && (x->kind == K_ADD || x->kind == K_MUL))
        for (int i = 0; i < x->n && ok; i++) ok = ib_letters_kept(c, list(c, nd(c, r)->a)[i], var, t);
    c->depth--;
    return ok;
}

/* r with each SGN(u)×ABS(u)^-1 written u^-1, as the check writes it (both have no value at u = 0): LN(ABS(u))'s
   derivative, so a typed LN(ABS(X)) and the table's own answers can be integrated again (the review) */
static ref ib_sgnabs(ctx *c, ref r)
{
    const node *x = nd(c, r);
    ref v = r;
    if (c->st != CASIM_OK || !enter(c)) return SPARE;
    if (x->kind == K_FN) v = fn(c, x->id, ib_sgnabs(c, x->a));
    else if (x->kind == K_POW) {
        ref b = ib_sgnabs(c, x->a), e = ib_sgnabs(c, nd(c, r)->b);
        v = power(c, b, e);
    } else if (x->kind == K_ADD || x->kind == K_MUL) {
        int n = x->n, kind = x->kind;
        ref l = grab(c, (size_t)n * sizeof(ref));
        if (l) {
            for (int i = 0; i < n; i++) {
                ref y = ib_sgnabs(c, list(c, nd(c, r)->a)[i]);
                list(c, l)[i] = y;
            }
            for (int i = 0; kind == K_MUL && i < n; i++) {
                const node *g = nd(c, list(c, l)[i]);
                if (g->kind != K_FN || g->id != F_SGN) continue;
                for (int j = 0; j < n; j++) {
                    const node *h = nd(c, list(c, l)[j]);
                    if (j == i || h->kind != K_POW || !is_k(c, h->b, -1, 1) || nd(c, h->a)->kind != K_FN ||
                        nd(c, h->a)->id != F_ABS || cmp(c, nd(c, h->a)->a, g->a) != 0)
                        continue;
                    list(c, l)[i] = power(c, g->a, small(c, C_M1));
                    list(c, l)[j] = small(c, C_1);
                    break;
                }
            }
            v = kind == K_ADD ? add(c, list(c, l), n) : mul(c, list(c, l), n);
        }
    }
    c->depth--;
    return v;
}

/* u' (in c->var, set by the caller), canonical, with ib_sgnabs's rewrite */
static __attribute__((noinline)) ref ib_deriv(ctx *c, ref u)
{
    return ib_canon(c, ib_sgnabs(c, ib_canon(c, deriv(c, u))));
}

/* rule 2: what the procedure can't take. A literal canon kept as typed (1.2.0, past 2^62): its text is the input's,
   and a printed copy read back would point into a buffer that goes. And, holding var, the functions derive gives no
   true derivative where it matters: SGN, ABS but in LN(ABS(...)) (the table's own form, smooth where it has a value),
   and the opaque names (IP, FP), whose derivative derive takes as 0: a part or a check would treat them as constants */
static bool ib_bad(ctx *c, ref r, int var)
{
    const node *x = nd(c, r);
    bool b = false;
    if (!enter(c)) return true;
    if (x->kind == K_LIT) b = true;
    else if ((x->kind == K_OFN || (x->kind == K_FN && (x->id == F_SGN || x->id == F_ABS))) && contains(c, r, var)) b = true;
    else if (x->kind == K_POW && is_num(c, x->a) && val(c, x->a)->p <= 0 && contains(c, x->b, var)) b = true;   /* 0^X */
    else if (x->kind == K_FN && x->id == F_LN && nd(c, x->a)->kind == K_FN && nd(c, x->a)->id == F_ABS)
        b = ib_bad(c, nd(c, x->a)->a, var);
    else if (x->kind == K_FN || x->kind == K_POW || x->kind == K_OFN)
        b = ib_bad(c, x->a, var) || ((x->kind == K_POW || (x->kind == K_OFN && nd(c, r)->b)) && ib_bad(c, nd(c, r)->b, var));
    else if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < x->n && !b; i++) b = ib_bad(c, list(c, nd(c, r)->a)[i], var);
    c->depth--;
    return b;
}

/* a - b expands to 0 */
static bool ib_same(ctx *c, ref a, ref b)
{
    ref t = add2(c, a, ib_neg(c, b));
    c->sub_var = -1;
    t = expand_fully(c, check_rewrite(c, t));
    return c->st == CASIM_OK && is_k(c, t, 0, 1);
}

/* r with var replaced by v, canonical. The substitution ends before canon: v may hold var (limit's -X), and canon would
   replace a var it lays bare again (-(-X) gave -X, CAS 072) */
static ref ib_at(ctx *c, ref r, int var, ref v)
{
    c->sub_var = var, c->sub_val = v;
    r = check_rewrite(c, r);
    c->sub_val = 0, c->sub_var = -1;
    return ib_canon(c, r);
}

/* G(U×k)×k, for a page of integrate's steps */
static __attribute__((noinline)) ref ib_sub_at(ctx *c, ref g, int U, ref k)
{
    g = ib_at(c, g, U, ib_canon(c, mul2(c, leaf(c, K_VAR, U), k)));
    return ib_canon(c, mul2(c, g, k));
}

/* rule 3's back-substitution: u = a×X^k + b, so X is ((U - b)÷a)^(1÷k) in g; the caller refuses when X is left */
static ref ib_back(ctx *c, ref g, ref u, int var, int U)
{
    const node *x = nd(c, u);
    ref a = small(c, C_1), b = small(c, C_0), xk = SPARE;
    if (x->kind != K_ADD) return SPARE;
    for (int i = 0; i < x->n; i++) {
        ref o = list(c, nd(c, u)->a)[i];
        if (!contains(c, o, var)) b = add2(c, b, o);
        else if (xk == SPARE) xk = o;
        else return SPARE;
    }
    if (xk != SPARE && nd(c, xk)->kind == K_MUL) {      /* a × X^k: canon puts the constant first */
        ref k0 = list(c, nd(c, xk)->a)[0];
        if (nd(c, xk)->n != 2 || contains(c, k0, var)) return SPARE;
        a = k0, xk = list(c, nd(c, xk)->a)[1];
    }
    if (xk == SPARE || nd(c, xk)->kind != K_POW || nd(c, nd(c, xk)->a)->kind != K_VAR || nd(c, nd(c, xk)->a)->id != var)
        return SPARE;
    return ib_at(c, g, var, power(c, mul2(c, add2(c, leaf(c, K_VAR, U), ib_neg(c, b)), power(c, a, small(c, C_M1))),
                                  power(c, nd(c, xk)->b, small(c, C_M1))));
}

/* S2.6: whether a×X^2+b×X+c (whole) has no real root, b^2 < 4ac; false when either side overflows (the cold review:
   a wrapped product dropped an ABS) */
static bool ib_noroot(int64_t a, int64_t b, int64_t c)
{
    int64_t b2, ac, ac4;
    return !__builtin_mul_overflow(b, b, &b2) && !__builtin_mul_overflow(a, c, &ac) &&
           !__builtin_mul_overflow(ac, (int64_t)4, &ac4) && b2 < ac4;
}

/* S2.6: u (a sum) with whole coefficients, none in common, its highest power's positive (5×X^3+2, not X^3+0.4), or
   SPARE when u isn't a polynomial in var; *none when it is a quadratic with no real root, *scale the w÷u. u is read as
   printed, as pw reads typed trees */
static __attribute__((noinline)) ref ib_whole(ctx *c, ref u, int var, bool *none, rat *scale)
{
    size_t top = c->top;
    const char *s0 = c->s;
    char *buf;
    rat *p, r;
    int64_t l = 1, g = 0;
    int d;
    ref w = SPARE, raw;
    *none = false;
    if (nd(c, u)->kind != K_ADD || (buf = ib_print(c, u, IB_TEXT)) == NULL) return c->st = CASIM_OK, c->top = top, SPARE;
    c->s = buf;
    raw = parse(c);
    if (c->st == CASIM_OK && poly_of(c, raw, var, &p) && (d = pdeg(p)) >= 1) {
        for (int k = 0; k <= d && l; k++)                   /* |p|, q and l up to IB_WHOLE: no product overflows */
            if (p[k].p) l = p[k].p > IB_WHOLE || p[k].p < -IB_WHOLE ? 0 : l / gcd64(l, p[k].q) * p[k].q,
                        l = l > IB_WHOLE ? 0 : l;
        for (int k = 0; k <= d && l; k++)
            if (p[k].p) g = gcd64(g, p[k].p * (l / p[k].q));
        if (l && g) {                       /* the scale l÷g, made here: rat_make's callers stay as they were (lm_sum's frame) */
            int64_t h = gcd64(l, g);
            r.p = (p[d].p < 0 ? -l : l) / h, r.q = g / h;
            bool ok = true;
            for (int k = 0; k <= d && ok; k++) ok = rat_mul(&p[k], &p[k], &r) && p[k].q == 1;
            *scale = r;
            if (ok && d == 2) *none = ib_noroot(p[2].p, p[1].p, p[0].p);
            if (ok) w = ib_canon(c, poly_tree(c, p, var));
        }
    }
    if (c->st != CASIM_OK) c->st = CASIM_OK, w = SPARE;
    c->s = s0, c->top = top;
    return w;
}

/* S2.6: a sum with no real root, each term >= 0 (an even power, EXP or COSH, a product of those) and one > 0 */
static bool ib_rootless(ctx *c, ref u)
{
    const node *x = nd(c, u);
    bool pos = false;
    if (x->kind != K_ADD) return false;
    for (int i = 0; i < x->n; i++) {
        ref y = list(c, nd(c, u)->a)[i];
        const node *z = nd(c, y);
        if (z->kind == K_FN && (z->id == F_EXP || z->id == F_COSH)) pos = true;
        else if (!ib_semi(c, y)) return false;
        else pos = pos || z->kind == K_NUM || z->kind == K_PI;
    }
    return pos;
}

/* S2.6: each LN(ABS(a)) in F, a a sum, as LN(ABS(w)), w a's whole form (the two differ by a constant), or LN(w) where w
   has no real root, as CAS 013 writes its answers. in: beside a factor that is no number, or in a power or function, the
   constant would count (CAS 072), so a stays unless w is a or -a */
static __attribute__((noinline)) ref ib_lnform(ctx *c, ref r, int var, bool in)
{
    const node *x = nd(c, r);
    ref v = r;
    if (c->st != CASIM_OK || !enter(c)) return SPARE;
    if (x->kind == K_FN && x->id == F_LN && nd(c, x->a)->kind == K_FN && nd(c, x->a)->id == F_ABS &&
        nd(c, nd(c, x->a)->a)->kind == K_ADD) {
        ref a = nd(c, nd(c, r)->a)->a, w;
        bool none = false;
        rat sc = {1, 1};
        w = ib_whole(c, a, var, &none, &sc);
        if (w == SPARE || (in && (sc.q != 1 || sc.p * sc.p != 1))) w = a, none = none && sc.p > 0;    /* -4×X^2-4 < 0 */
        none = none || ib_rootless(c, a);
        v = fn(c, F_LN, none ? w : fn(c, F_ABS, w));
    } else if (x->kind == K_FN) v = fn(c, x->id, ib_lnform(c, x->a, var, true));
    else if (x->kind == K_POW) {
        ref b = ib_lnform(c, x->a, var, true), e = ib_lnform(c, nd(c, r)->b, var, true);
        v = power(c, b, e);
    } else if (x->kind == K_ADD || x->kind == K_MUL) {
        int n = x->n, kind = x->kind;
        ref l = grab(c, (size_t)n * sizeof(ref));
        if (l) {
            in = in || (kind == K_MUL && (n > 2 || !is_num(c, list(c, nd(c, r)->a)[0])));      /* not alone, nor times a number */
            for (int i = 0; i < n; i++) {
                ref y = ib_lnform(c, list(c, nd(c, r)->a)[i], var, in);
                list(c, l)[i] = y;
            }
            v = kind == K_ADD ? add(c, list(c, l), n) : mul(c, list(c, l), n);
        }
    }
    c->depth--;
    return v;
}

/* A test build (tests/ibcheck_check.c) defines this to spoil G before it is integrated, so that substitution's check
   (G(u)×u' against the term), which no input reaches as built, is seen to refuse */
#ifndef CASIM_IB_PLANT
#define CASIM_IB_PLANT(c, g) (g)
#endif

/* rule 3: ∫ t by substitution, t = G(u)×u' with G integrated in a new letter U */
static const char ib_pick[] = "UVWTSRQ";              /* substitution's letters, in order */

/* ib_fail in the search: a try that ran out is noted (abacus #8359) */
static __attribute__((noinline)) bool ib_failr(ctx *c, ib_t *B, size_t mark)
{
    if (c->st == CASIM_NO_ROOM) B->ranout = true;
    return ib_fail(c, mark);
}

/* ib_fail after a refused substitution, its note at depth 0 dropped too: the note points into what the arena gives back
   (out of line, as a store in ib moved its frame 240 -> 256) */
static __attribute__((noinline)) bool ib_unnote(ctx *c, ib_t *B, size_t mark, int d)
{
    if (d == 0) B->how = IBH_NONE;
    return ib_failr(c, B, mark);
}

/* substitution's G integrated a level down, its choice noted first at depth 0 (the last one noted is the one kept):
   out of line, so that the note leaves ib's frame as it was */
static __attribute__((noinline)) ref ib_inner(ctx *c, ib_t *B, ref g, int U, int d, ref u)
{
    if (d == 1) ib_rec(B, IBH_SUB, 0, u, g, SPARE);
    return ib(c, B, g, U, d);
}

static ref ib_sub(ctx *c, ib_t *B, ref t, int var, int d)
{
    const char *pick = ib_pick;
    ref cs[IB_CANDS];
    int n = 0, U = -1, v0 = c->var;
    size_t mark;
    for (int i = 0; pick[i] && U < 0; i++)
        if (pick[i] - 'A' != var && !contains(c, t, pick[i] - 'A')) U = pick[i] - 'A';
    if (U < 0) return c->st = CASIM_NOT_INTEGRABLE, SPARE;
    ib_cands(c, t, var, cs, &n);
    mark = c->used;
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        ref u = cs[i], du, q, g, H, F;
        c->var = var;
        du = ib_deriv(c, u);
        if (c->st == CASIM_OK && contains(c, du, var)) {             /* a u' without var is the table's linear case */
            q = ib_canon(c, mul2(c, t, power(c, du, small(c, C_M1))));
            g = ib_canon(c, ib_replace(c, q, u, U));
            if (c->st == CASIM_OK && contains(c, g, var)) g = ib_back(c, g, u, var, U);
            if (c->st == CASIM_OK && g != SPARE && !contains(c, g, var) &&
                ib_letters_kept(c, g, U, t)) {
                g = CASIM_IB_PLANT(c, g);
                H = ib_inner(c, B, g, U, d + 1, u);
                if (c->st == CASIM_OK) {
                    F = ib_at(c, H, U, u);
                    q = ib_at(c, g, U, u);
                    c->var = var;
                    if (c->st == CASIM_OK && ib_same(c, mul2(c, q, du), t)) {
                        if (c->st == CASIM_OK) return c->var = v0, F;
                    }
                }
            }
        }
        c->var = v0;
        if (!ib_failr(c, B, mark)) return SPARE;
    }
    c->var = v0;
    if (c->st == CASIM_OK) c->st = CASIM_NOT_INTEGRABLE;
    return SPARE;
}

/* rule 4's LIATE: 5 a log or a power of one, 4 an inverse function, 3 algebraic, 2 trigonometric, 1 exponential, 0 no
   var */
static int ib_class(ctx *c, ref f, int var)
{
    const node *x = nd(c, f);
    if (!contains(c, f, var)) return 0;
    if (x->kind == K_POW && nd(c, x->a)->kind == K_FN && (nd(c, x->a)->id == F_LN || nd(c, x->a)->id == F_LOG)) return 5;
    if (x->kind != K_FN) return 3;
    switch (x->id) {
    case F_LN: case F_LOG: return 5;
    case F_ATAN: case F_ASIN: case F_ACOS: case F_ASINH: case F_ACOSH: case F_ATANH: return 4;
    case F_SIN: case F_COS: return 2;
    case F_EXP: case F_ALOG: case F_SINH: case F_COSH: return 1;
    default: return 0;
    }
}

/* rule 4: ∫ t by parts */
static ref ib_parts(ctx *c, ib_t *B, ref t, int var, int d)
{
    const node *x = nd(c, t);
    ref u = SPARE, v, du, uv, w, W, F;
    int best = 0, other = 0;
    size_t mark = c->used;
    if (x->kind == K_MUL) {
        for (int i = 0; i < x->n; i++) {
            int k = ib_class(c, list(c, nd(c, t)->a)[i], var);
            if (k > best) best = k, u = list(c, nd(c, t)->a)[i];
        }
        for (int i = 0; i < nd(c, t)->n; i++) {
            int k = ib_class(c, list(c, nd(c, t)->a)[i], var);
            if (list(c, nd(c, t)->a)[i] != u && k) other = other ? -1 : k;
        }
        if (other == 0 && best < 4) goto no;                    /* one factor holds var: nothing to part */
    } else if ((best = ib_class(c, t, var)) >= 4) u = t;
    if (u == SPARE || best == 0) goto no;
    v = ib(c, B, ib_canon(c, mul2(c, t, power(c, u, small(c, C_M1)))), var, d + 1);
    if (c->st != CASIM_OK) goto no;
    c->var = var;
    if (best == 3 && (other == 1 || other == 2)) {
        /* a polynomial against EXP, SIN, COS, SINH or COSH: round until u^(j) is 0, the whole answer checked */
        ref acc = small(c, C_0), uj = u, V = v;
        for (int j = 0; j <= SOLVE_DEG && c->st == CASIM_OK; j++) {
            acc = add2(c, acc, j % 2 ? ib_neg(c, mul2(c, uj, V)) : mul2(c, uj, V));
            uj = ib_deriv(c, uj);
            if (is_k(c, uj, 0, 1)) {
                F = ib_canon(c, acc);
                if (c->st == CASIM_OK && closes(c, F, t)) return F;
                goto no;
            }
            V = ib(c, B, V, var, d + 1);
            c->var = var;
        }
        goto no;
    }
    du = ib_deriv(c, u);
    uv = ib_canon(c, mul2(c, u, v));
    w = ib_canon(c, mul2(c, v, du));
    if (best <= 2 && other >= 1 && other <= 2) {
        /* EXP × SIN: a second part, u2 of u's class; back to k × t, ∫ t = (uv - u2v2) ÷ (1 - k), checked before the
           division as (uv - u2v2)' = (1 - k) t (expand doesn't clear a constant denominator: DEG's 1 + π^2÷32400) */
        ref u2 = SPARE, v2, k, a, omk;
        const node *y = nd(c, w);
        if (y->kind == K_MUL)
            for (int i = 0; i < y->n; i++)
                if (ib_class(c, list(c, nd(c, w)->a)[i], var) == best) u2 = list(c, nd(c, w)->a)[i];
        if (u2 == SPARE) goto no;
        v2 = ib(c, B, ib_canon(c, mul2(c, w, power(c, u2, small(c, C_M1)))), var, d + 1);
        if (c->st != CASIM_OK) goto no;
        c->var = var;
        k = ib_canon(c, mul2(c, ib_canon(c, mul2(c, v2, ib_deriv(c, u2))), power(c, t, small(c, C_M1))));
        if (c->st != CASIM_OK || contains(c, k, var) || is_k(c, k, 1, 1)) goto no;
        a = ib_canon(c, add2(c, uv, ib_neg(c, ib_canon(c, mul2(c, u2, v2)))));
        omk = ib_canon(c, add2(c, small(c, C_1), ib_neg(c, k)));
        if (c->st != CASIM_OK || !closes(c, a, ib_canon(c, mul2(c, omk, t)))) goto no;
        F = ib_canon(c, mul2(c, a, power(c, omk, small(c, C_M1))));
        if (c->st == CASIM_OK) return F;
        goto no;
    }
    W = ib(c, B, w, var, d + 1);
    if (c->st != CASIM_OK) goto no;
    c->var = var;
    if (!closes(c, uv, add2(c, t, w))) goto no;                 /* (uv)' = t + v u', and ∫ v u' was checked */
    F = ib_canon(c, add2(c, uv, ib_neg(c, W)));
    if (c->st == CASIM_OK) return F;
no:
    if (ib_failr(c, B, mark)) c->st = CASIM_NOT_INTEGRABLE;
    return SPARE;
}

/* ∫ t dvar: a constant, a sum term by term, the table, the rational path, then substitution and parts a level down.
   d is -1 for the integrand itself, whose table and rational path the wrapper ran already (a canonical form may suit
   the table where the typed text didn't, so it runs again; the rational path doesn't) */
static ref ib(ctx *c, ib_t *B, ref t, int var, int d)
{
    size_t mark = c->used;
    ref F;
    if (c->st != CASIM_OK) return SPARE;
    if (!contains(c, t, var)) return ib_canon(c, mul2(c, t, leaf(c, K_VAR, var)));
    if (++B->tries > IB_TRIES || ib_bad(c, t, var)) return c->st == CASIM_OK ? c->st = CASIM_NOT_INTEGRABLE, SPARE : SPARE;
    if (nd(c, t)->kind == K_ADD) {
        ref acc = small(c, C_0);
        for (int i = 0; i < nd(c, t)->n && c->st == CASIM_OK; i++)
            acc = add2(c, acc, ib(c, B, list(c, nd(c, t)->a)[i], var, d < 0 ? 0 : d));
        return c->st == CASIM_OK ? ib_canon(c, acc) : SPARE;
    }
    F = ib_table(c, t, var);
    if (c->st == CASIM_OK || !ib_failr(c, B, mark)) return F;
    if (d >= 0 || ib_const(c, t, var)) {             /* the wrapper's rational path refused a constant factor */
        F = ib_rational(c, B, t, var);
        if (c->st == CASIM_OK || !ib_failr(c, B, mark)) return F;
    }
    if (d >= IB_DEPTH) return c->st = CASIM_NOT_INTEGRABLE, SPARE;
    /* a level of substitution or parts counts twice against the depth guard: its frames are about two walks' */
    if (!enter(c)) return SPARE;
    if (!enter(c)) return c->depth--, SPARE;
    if (d < 0) d = 0;
    F = ib_sub(c, B, t, var, d);
    if (c->st != CASIM_OK && ib_unnote(c, B, mark, d)) F = ib_parts(c, B, t, var, d);
    c->depth -= 2;
    if (c->st == CASIM_OK || !ib_failr(c, B, mark)) return F;
    return c->st = CASIM_NOT_INTEGRABLE, SPARE;
}

/* rule 2: whether b (canonical) is a denominator's base anywhere in t */
static bool ib_den(ctx *c, ref t, ref b)
{
    const node *x = nd(c, t);
    bool h = false;
    if (!enter(c)) return false;
    if (x->kind == K_POW && cmp(c, x->a, b) == 0 && nd(c, x->b)->kind == K_NUM && val(c, x->b)->p < 0) h = true;
    else if (x->kind == K_POW || x->kind == K_FN) h = ib_den(c, x->a, b) || (x->kind == K_POW && ib_den(c, nd(c, t)->b, b));
    else if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < x->n && !h; i++) h = ib_den(c, list(c, nd(c, t)->a)[i], b);
    c->depth--;
    return h;
}

/* rule 2: d, a divisor as typed: each factor of its canonical form holding var (a zero of d, or of a divisor inside
   it) must still be a denominator in t, or canon cancelled a hole (X^2÷X). EXP and ALOG are never 0. The bases come
   from 1÷d's canonical form, whose sums carry no constant factor, as t's don't (3×X^2+3 is 3×(X^2+1) there) */
static bool ib_keeps(ctx *c, ref d, ref t, int var)
{
    ref dc = ib_inv(c, ib_canon(c, d));
    const node *x = nd(c, dc);
    int n = x->kind == K_MUL ? x->n : 1;
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        ref f = x->kind == K_MUL ? list(c, nd(c, dc)->a)[i] : dc, b = f;
        if (!contains(c, f, var)) continue;
        if (nd(c, f)->kind == K_POW) b = nd(c, f)->a;
        if (nd(c, b)->kind == K_FN && (nd(c, b)->id == F_EXP || nd(c, b)->id == F_ALOG)) continue;
        if (!ib_den(c, t, b)) return false;
    }
    return c->st == CASIM_OK;
}

/* whether t holds s (canonical) as a subtree, or (pow) s as a base to a power that isn't a whole number */
static bool ib_holds(ctx *c, ref t, ref s, bool pow)
{
    const node *x = nd(c, t);
    bool h = false;
    if (!enter(c)) return false;
    if (!pow && cmp(c, t, s) == 0) h = true;
    else if (pow && x->kind == K_POW && cmp(c, x->a, s) == 0) {
        const node *e = nd(c, x->b);
        h = e->kind != K_NUM || val(c, x->b)->q != 1;
    }
    if (!h && (x->kind == K_POW || x->kind == K_FN)) h = ib_holds(c, x->a, s, pow) || (x->kind == K_POW && ib_holds(c, nd(c, t)->b, s, pow));
    else if (!h && (x->kind == K_ADD || x->kind == K_MUL))
        for (int i = 0; i < x->n && !h; i++) h = ib_holds(c, list(c, nd(c, t)->a)[i], s, pow);
    c->depth--;
    return h;
}

/* CAS 047: an argument typed EXP(v) or ALOG(v) is above 0 wherever it has a value, and v's own items are
   ib_typed_ok's to check (it walks into the argument) */
static bool ib_expo(ctx *c, ref a)
{
    const node *y = nd(c, a);
    return y->kind == K_RFN && (y->id == F_EXP || y->id == F_ALOG);
}

/* rule 2: a typed function that limits var's domain (LN, LOG, ASIN, ACOS, ATANH, ACOSH; TAN's poles), or SQRT or a power
   that isn't a whole number, must still be in t: canon drops LN(X)-LN(X), 0×LN(X), EXP(LN(X)), TAN(X)^0 and
   X^(-A)×X^A, and the answer would have a value where the integrand has none */
static bool ib_domain_kept(ctx *c, ref r, ref t, int var)
{
    const node *x = nd(c, r);
    /* only where the argument or base still holds var once canon has it: (X-X)^4.5 is 0^4.5, defined everywhere */
    if (x->kind == K_RFN && raw_has_var(c, x->a, var) && contains(c, ib_canon(c, x->a), var)) {
        x = nd(c, r);
        switch (x->id) {
        case F_LN: case F_LOG:
            if (ib_expo(c, x->a)) return true;                  /* CAS 047 */
            /* fall through */
        case F_ASIN: case F_ACOS: case F_ATANH: case F_ACOSH: case F_TAN:
            return ib_holds(c, t, ib_canon(c, r), false);
        case F_SQRT: return ib_holds(c, t, ib_canon(c, x->a), true) || ib_holds(c, t, ib_canon(c, r), false);
        default: return true;
        }
    }
    if (x->kind == K_BPOW && !raw_has_var(c, x->a, var) && raw_has_var(c, x->b, var)) {
        ref b = ib_canon(c, nd(c, r)->a);               /* 0^X, (-2)^X as typed: canon may fold 0^X×0^(-X) to 1 */
        return c->st == CASIM_OK && !(is_num(c, b) && val(c, b)->p <= 0);
    }
    x = nd(c, r);
    if (x->kind == K_BPOW && raw_has_var(c, x->a, var) && !raw_has_var(c, x->b, var) &&
        contains(c, ib_canon(c, nd(c, r)->a), var)) {
        ref e = ib_canon(c, nd(c, r)->b);
        if (nd(c, e)->kind != K_NUM || val(c, e)->q != 1) return ib_holds(c, t, ib_canon(c, nd(c, r)->a), true);
    }
    return c->st == CASIM_OK;
}

/* rule 2: every divisor in the typed tree r (÷'s right side, INV's argument, a base to a constant negative power),
   the ones nested in them too, kept in t */
static bool ib_typed_ok(ctx *c, ref r, ref t, int var)
{
    const node *x = nd(c, r);
    bool ok = true;
    if (r == 0 || r == SPARE || !raw_has_var(c, r, var) || !enter(c)) return true;
    if (x->kind == K_BDIV) ok = ib_keeps(c, x->b, t, var);
    else if (x->kind == K_RFN && x->id == F_INV) ok = ib_keeps(c, x->a, t, var);
    else if (x->kind == K_BPOW && !raw_has_var(c, x->b, var)) {
        ref e = ib_canon(c, nd(c, r)->b);
        if (nd(c, e)->kind == K_NUM && val(c, e)->p < 0) ok = ib_keeps(c, nd(c, r)->a, t, var);
    }
    if (ok) ok = ib_domain_kept(c, r, t, var);
    x = nd(c, r);
    if (ok && (x->kind == K_RFN || x->kind == K_NEG || x->kind == K_GROUP)) ok = ib_typed_ok(c, x->a, t, var);
    else if (ok && x->kind >= K_BADD && x->kind <= K_BPOW)
        ok = ib_typed_ok(c, x->a, t, var) && ib_typed_ok(c, nd(c, r)->b, t, var);
    c->depth--;
    return ok;
}

/* S2.6's LN form on the answer, once (not inside the search, whose arena it would take: CAS 017's cold review); the
   answer as it was when the form doesn't fit */
static __attribute__((noinline)) ref ib_lnfinal(ctx *c, ref F, int var)
{
    size_t mark = c->used;
    ref G = ib_canon(c, ib_lnform(c, F, var, false));
    if (c->st == CASIM_OK) return G;
    c->st = CASIM_OK, c->starved = false;
    taylor_drop(c, mark);
    return F;
}

/* rule 6: the sum's terms free of var dropped (an antiderivative is one up to a constant) */
static ref ib_drop(ctx *c, ref F, int var)
{
    ref acc = small(c, C_0);
    if (nd(c, F)->kind != K_ADD) return F;
    for (int i = 0; i < nd(c, F)->n; i++)
        if (contains(c, list(c, nd(c, F)->a)[i], var)) acc = add2(c, acc, list(c, nd(c, F)->a)[i]);
    return ib_canon(c, acc);
}

static __attribute__((noinline)) casim_status do_iparts(const char *eqn, int var, int angle, char *out, size_t cap,
                                                         void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ib_t B = {0, false, IBH_NONE, {0}};
    ref n = SPARE, t, F = SPARE;
    if (cap) out[0] = '\0';
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    c.var = var;
    c.sub_var = -1;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_REQ) return CASIM_BAD_ARG;
    t = c.st == CASIM_OK ? ib_canon(&c, n) : SPARE;
    if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;
    if (c.st == CASIM_OK) {
        c.own_text = true;                      /* from here the parser reads only what casim printed */
        F = ib(&c, &B, t, var, -1);
        /* rule 6 as amended (abacus #8359): when nothing answers, NO_ROOM where a try ran out, else NOT_INTEGRABLE */
        if (c.st == CASIM_NO_ROOM || c.st == CASIM_NOT_INTEGRABLE) c.st = B.ranout ? CASIM_NO_ROOM : CASIM_NOT_INTEGRABLE;
        if (c.st == CASIM_OK) F = ib_lnfinal(&c, ib_drop(&c, F, var), var);
        if (c.st == CASIM_OK && !ib_letters_kept(&c, F, var, t)) c.st = CASIM_NOT_INTEGRABLE;
        c.s = eqn;
    }
    return finish(&c, F, out, cap < SLOT ? cap : SLOT);
}

/* ---- the working pages (rule 8's second build, work/017 §Steps) ----
   The search's own choice for the integrand, its pieces walked by integrate's steps on their printed text (CAS 013's
   composition): a sum by its terms, SUBSTITUTION, BY PARTS, the CYCLE, or a constant factor out. A walk nests at
   most IB_WALKS deep (each piece's walk is a fresh call, with its own depth guard), and below that a piece is rule 8's
   one page; a walk that doesn't fit is that one page too, so the steps never refuse what integrate answers. */

#define IB_SLAB 1536                    /* the texts a walk prints, before they are moved to the arena's top */
#define IB_NS 12
#define IB_LEVEL 16                     /* flags: a walk's level, in casim_step's bits above CASIM_STEPS_ONE_LINE */
#define IB_WALKS 3
#define IB_LIM 256                      /* flags: the page cap a piece's lines must fit, in the bits above the level */
#define IB_LIMMAX 65536

typedef struct {
    int how, U, n;                      /* n: the texts in s */
    bool sum;                           /* s holds a sum's terms */
    size_t used;                        /* their bytes */
    const char *s[IB_NS];               /* a sum's terms; else f, F, then the choice's pieces (ib_plan_make) */
} ib_plan;

/* the search's choice for t at depth 0 (ib's order: the table, the rational path with a constant factor, substitution,
   parts), into B; IBH_NONE when it is the table on t's canonical form. Substitution from its note (ib_inner), taken
   when its G integrates again and G(u)×u' is t (a try that failed leaves its note; tests/ibcheck_check.c spoils G);
   parts' pieces made as ib_parts makes them. Only functions ib's section already has out of line are called here:
   another call to ib_table, ib_rational or ib_same moved ib's frame (240 -> 224, measured) */
#ifndef CASIM_IB_REPLAY_PLANT
#define CASIM_IB_REPLAY_PLANT(c, g) (g)
#endif

static __attribute__((noinline)) void ib_choose(ctx *c, ib_t *B, ref t, int var)
{
    ib_t B2 = {0, false, IBH_NONE, {0}};
    size_t mark = c->used, top = c->top;
    const char *s0 = c->s;
    ref u = B->r[0], g = B->r[1], k, v;
    int how = B->how, best = 0, other = 0, U = -1;
    char *buf;
    const node *x;
    B->how = IBH_NONE;
    if ((buf = ib_print(c, t, IB_TEXT)) != NULL) {       /* the table, as ib_table */
        c->s = buf;
        integ(c, parse(c), var);
    }
    c->s = s0, c->top = top;
    if (c->st == CASIM_OK || !ib_fail(c, mark)) return;
    if ((k = ib_const(c, t, var)) != 0 &&                /* the rational path, as ib_rational */
        (buf = ib_print(c, ib_canon(c, mul2(c, t, ib_inv(c, k))), 2 * IB_TEXT)) != NULL &&
        do_irational(buf, var, c->angle | ((c->nm & NM_DEC) ? ANGLE_DEC : 0), buf + IB_TEXT, IB_TEXT, c->mem + c->used, c->top - c->used, c->rtl) == CASIM_OK) {
        c->top = top;
        B->how = IBH_CONST, B->r[0] = k;
        return;
    }
    c->top = top;
    ib_fail(c, mark);
    for (int i = 0; ib_pick[i] && U < 0; i++)
        if (ib_pick[i] - 'A' != var && !contains(c, t, ib_pick[i] - 'A')) U = ib_pick[i] - 'A';
    if (how == IBH_SUB && U >= 0) {
        ref q, z;
        g = CASIM_IB_REPLAY_PLANT(c, g);
        ib(c, &B2, g, U, 1);
        c->var = var;
        q = ib_at(c, g, U, u);                          /* G(u)×u' = t, as ib_sub checks it (ib_at, ib_same) */
        z = expand_fully(c, check_rewrite(c, add2(c, mul2(c, q, ib_deriv(c, u)), ib_neg(c, t))));
        if (c->st == CASIM_OK && is_k(c, z, 0, 1)) {
            B->how = IBH_SUB, B->r[0] = u, B->r[1] = g, B->r[2] = (ref)U;
            return;
        }
        ib_fail(c, mark);                       /* the search's substitution, not replayed here (the arena): one page, */
        return;                                 /* not parts the search never made (the cold review's round 2) */
    }
    u = SPARE;                                          /* parts: u by LIATE, as ib_parts chooses it */
    x = nd(c, t);
    if (x->kind == K_MUL) {
        for (int i = 0; i < x->n; i++) {
            int cl = ib_class(c, list(c, nd(c, t)->a)[i], var);
            if (cl > best) best = cl, u = list(c, nd(c, t)->a)[i];
        }
        for (int i = 0; i < nd(c, t)->n; i++) {
            int cl = ib_class(c, list(c, nd(c, t)->a)[i], var);
            if (list(c, nd(c, t)->a)[i] != u && cl) other = other ? -1 : cl;
        }
        if (other == 0 && best < 4) return;            /* as ib_parts: one factor holds var */
    } else if ((best = ib_class(c, t, var)) >= 4) u = t;
    if (u == SPARE || best == 0) return;
    v = ib(c, &B2, ib_canon(c, mul2(c, t, power(c, u, small(c, C_M1)))), var, 1);
    c->var = var;
    if (c->st != CASIM_OK) {
        ib_fail(c, mark);
        return;
    }
    B->how = IBH_PARTS, B->r[0] = u, B->r[1] = v, B->r[2] = ib_canon(c, mul2(c, v, ib_deriv(c, u)));
    if (best <= 2 && other >= 1 && other <= 2) {       /* the cycle: u2, v2 = ∫ w÷u2, k = v2×u2' ÷ t */
        const node *y = nd(c, B->r[2]);
        B->how = IBH_CYCLE, B->r[3] = SPARE;
        for (int i = 0; y->kind == K_MUL && i < y->n; i++)
            if (ib_class(c, list(c, nd(c, B->r[2])->a)[i], var) == best) B->r[3] = list(c, nd(c, B->r[2])->a)[i];
        if (B->r[3] != SPARE) {
            B->r[4] = ib(c, &B2, ib_canon(c, mul2(c, B->r[2], power(c, B->r[3], small(c, C_M1)))), var, 1);
            c->var = var;
            B->r[5] = ib_canon(c, mul2(c, ib_canon(c, mul2(c, B->r[4], ib_deriv(c, B->r[3]))),
                                       power(c, t, small(c, C_M1))));
        }
        if (B->r[3] == SPARE || c->st != CASIM_OK) {
            ib_fail(c, mark);
            B->how = IBH_NONE;
        }
    }
}

/* the walk's texts from integrate's own search on rq, NUL-separated in slab: a sum's terms (sum), or
   f and F and the choice's pieces: substitution u, g; parts u, v, w, f÷u; the cycle u2, v2, -k, w÷u2, 1-k, then
   parts'; a constant factor k, f÷k */
static __attribute__((noinline)) casim_status ib_plan_make(const casim_req *rq, ib_plan *P, char *slab, void *arena,
                                                            size_t arena_cap)
{
    ctx c;
    ib_t B = {0, false, IBH_NONE, {0}};
    ref n = SPARE, t, F = SPARE, x[IB_NS];
    int var = rq->var, nx = 0;
    out_t w = {slab, IB_SLAB, 0, false};
    memset(P, 0, sizeof *P);
    start(&c, rq->eqn, rq->angle, arena, arena_cap);
    c.rtl = rq->model == CASIM_MODEL_STU;
    c.opaque = true;
    c.var = var;
    c.sub_var = -1;
    if (c.st == CASIM_OK) n = parse(&c);
    t = c.st == CASIM_OK ? ib_canon(&c, n) : SPARE;
    if (c.st == CASIM_OK && !ib_typed_ok(&c, n, t, var) && c.st == CASIM_OK) c.st = CASIM_NOT_INTEGRABLE;
    if (c.st == CASIM_OK) {
        c.own_text = true;
        F = ib(&c, &B, t, var, -1);
        if (c.st == CASIM_OK) F = ib_lnfinal(&c, ib_drop(&c, F, var), var);
    }
    if (c.st != CASIM_OK) return c.st;
    c.var = var;
    if (nd(&c, t)->kind == K_ADD) {
        if (nd(&c, t)->n > IB_NS - 1) return CASIM_NO_ROOM;
        P->sum = true;
        for (int i = 0; i < nd(&c, t)->n; i++) x[nx++] = list(&c, nd(&c, t)->a)[i];
        x[nx++] = F;                                    /* F last: the answer line's measure (abacus #8227) */
    } else {
        ref k;
        ib_choose(&c, &B, t, var);
        if (c.st != CASIM_OK) return c.st;
        k = B.r[5];
        P->how = B.how, P->U = B.how == IBH_SUB ? (int)B.r[2] : 0;
        if (B.how == IBH_SUB) {             /* U as the answer's LN has it (S2.6): w = s×u, G(U÷s)÷s */
            bool none;
            rat sc = {1, 1};
            ref wf = ib_whole(&c, B.r[0], var, &none, &sc), is;
            if (wf != SPARE && !(sc.p == 1 && sc.q == 1)) {
                rat inv = {sc.p < 0 ? -sc.q : sc.q, sc.p < 0 ? -sc.p : sc.p};        /* 1÷s, by hand: not rat_make */
                is = num(&c, &inv);
                B.r[1] = ib_sub_at(&c, B.r[1], P->U, is);
                B.r[0] = wf;
                if (c.st != CASIM_OK) return c.st;
            }
        }
        x[nx++] = t, x[nx++] = F;
        if (B.how == IBH_SUB) x[nx++] = B.r[0], x[nx++] = B.r[1];
        if (B.how == IBH_CYCLE) {
            x[nx++] = B.r[3], x[nx++] = B.r[4], x[nx++] = ib_neg(&c, k);
            x[nx++] = ib_canon(&c, mul2(&c, B.r[2], power(&c, B.r[3], small(&c, C_M1))));
            x[nx++] = ib_canon(&c, add2(&c, small(&c, C_1), ib_neg(&c, k)));
        }
        if (B.how == IBH_PARTS || B.how == IBH_CYCLE) {
            x[nx++] = B.r[0], x[nx++] = B.r[1], x[nx++] = B.r[2];
            x[nx++] = ib_canon(&c, mul2(&c, t, power(&c, B.r[0], small(&c, C_M1))));
        }
        if (B.how == IBH_CONST)
            x[nx++] = B.r[0], x[nx++] = ib_canon(&c, mul2(&c, t, power(&c, B.r[0], small(&c, C_M1))));
    }
    for (int i = 0; i < nx && c.st == CASIM_OK; i++) {
        P->s[i] = slab + w.n;
        print(&c, &w, x[i]);
        if (w.full || w.n + 1 >= w.cap) return CASIM_NO_ROOM;
        slab[w.n++] = '\0';
    }
    P->n = nx, P->used = w.n;
    return c.st;
}

/* whether a printed text is a sum at its top (a + or - outside brackets, not a sign) */
static bool ib_sum_text(const char *s)
{
    int depth = 0;
    for (int i = 0; s[i]; i++) {
        unsigned char b = (unsigned char)s[i], a = i ? (unsigned char)s[i - 1] : 0;
        if (s[i] == '(') depth++;
        else if (s[i] == ')') depth--;
        else if (depth == 0 && i > 0 && (s[i] == '+' || s[i] == '-') && a != '(' && a != '^' && a != 0x97 && a != 0xb7 &&
                 !(a == 'E' && i > 1 && s[i - 2] >= '0' && s[i - 2] <= '9'))
            return true;
        (void)b;
    }
    return false;
}

/* a factor of a product line: bracketed when it is a sum, or a signed factor after the first */
static void ib_wfac(out_t *w, const char *s, bool first)
{
    bool b = ib_sum_text(s) || (!first && s[0] == '-');
    if (b) pf_puts(w, "(");
    pf_puts(w, s);
    if (b) pf_puts(w, ")");
}

/* a divisor: bracketed unless it is a number or a name alone (÷(10÷9), ÷(π^2÷32400+1)) */
static void ib_wdiv(out_t *w, const char *s)
{
    bool b = s[0] == '-' || strpbrk(s, "+-^(") != NULL || strstr(s, TIMES) != NULL || strstr(s, "\xc3\xb7") != NULL;
    if (b) pf_puts(w, "(");
    pf_puts(w, s);
    if (b) pf_puts(w, ")");
}

/* "a×b", each a factor */
static __attribute__((noinline)) void ib_wprod(out_t *w, const char *a, const char *b)
{
    ib_wfac(w, a, true), pf_puts(w, TIMES), ib_wfac(w, b, false);
}

/* ", L=text" */
static void ib_wlet(out_t *w, int letter, const char *text, int var)
{
    char d[5] = {',', ' ', (char)('A' + letter), '=', '\0'};
    pf_puts(w, d);
    if (var >= 0) irs_int(w, text, var);
    else pf_puts(w, text);
}

/* a label's letter for BY PARTS's line: the first of U, V, W, T, S, R, Q that isn't var, isn't skip, and isn't a
   letter of text (one standing alone: not in a function's name) */
static int ib_label(const char *text, int var, int skip)
{
    static const char pick[] = "UVWTSRQ";
    for (int i = 0; pick[i]; i++) {
        int l = pick[i] - 'A';
        bool used = l == var || l == skip;
        for (int j = 0; text[j] && !used; j++)
            used = text[j] == pick[i] && !(j && text[j - 1] >= 'A' && text[j - 1] <= 'Z') &&
                   !(text[j + 1] >= 'A' && text[j + 1] <= 'Z') && text[j + 1] != '(';
        if (!used) return l;
    }
    for (int l = 25; l >= 0; l--) {                    /* the list taken: any letter free in text */
        bool used = l == var || l == skip;
        for (int j = 0; text[j] && !used; j++)
            used = text[j] == 'A' + l && !(j && text[j - 1] >= 'A' && text[j - 1] <= 'Z') &&
                   !(text[j + 1] >= 'A' && text[j + 1] <= 'Z') && text[j + 1] != '(';
        if (!used) return l;
    }
    return 'U' - 'A';
}

/* irs_sub for a piece: a page too long for out is noted (*tl) and the walk counted on, so that TOO_LONG comes back with
   the whole count, as casim_step's contract has it (the cold review: BAD_ARG for a k below the count) */
static __attribute__((noinline)) casim_status ib_piece(irs_t *S, const casim_req *rq, int down, void *arena, size_t cap,
                                                        bool *tl)
{
    casim_step_info si;
    casim_status st = casim_step(rq, -1, S->flags, &si, NULL, 0, arena, cap);
    if (st != CASIM_OK) return st;
    if (S->k >= S->at && S->k < S->at + si.count) {
        st = casim_step(rq, S->k - S->at, S->flags, S->info, S->w->o, S->w->cap, arena, cap);
        S->info->depth += down;
        if (st == CASIM_TOO_LONG) *tl = true;
        else if (st != CASIM_OK) return st;
    }
    S->at += si.count;
    return CASIM_OK;
}

/* rule 8's one page, also when counted with no out (a piece's walk): integrate's answer into the arena's top */
static casim_status ib_one(const casim_req *rq, int k, casim_step_info *info, char *out, size_t cap, void *arena,
                           size_t arena_cap)
{
    if (cap < IB_TEXT && k < 0 && arena_cap > 2 * IB_TEXT) {
        casim_status st = ib_steps(rq, k, info, (char *)arena + arena_cap - IB_TEXT, IB_TEXT, arena, arena_cap - IB_TEXT);
        /* the bytes the text took may be the ones integrate lacked: LN(X+1) at 8,192 bytes and cap 192 (abacus #8227) */
        if ((st != CASIM_NOT_INTEGRABLE && st != CASIM_NO_ROOM) || !cap) return st;
    }
    return ib_steps(rq, k, info, out, cap, arena, arena_cap);
}

/* a walk under way: ib_body's one argument */
typedef struct {
    irs_t S;
    const casim_req *rq;
    const ib_plan *P;
    void *arena;
    size_t room;                        /* the pieces' arena */
    int x, lu, lv, rule;
    bool tl;                            /* a piece's page was past cap */
    bool measure;                       /* the walk's own lines only, the pieces left out */
} ib_wk;

/* a piece's walk, left out when the walk only measures its own lines */
static __attribute__((noinline)) casim_status ib_part(ib_wk *K, const casim_req *sub, int down)
{
    return K->measure ? CASIM_OK : ib_piece(&K->S, sub, down, K->arena, K->room, &K->tl);
}

/* the walk's lines and its pieces, page S.k into S.w; measuring, page S.k counts this walk's own lines only, and the
   answer line is written out (F is the plan's) */
static __attribute__((noinline)) casim_status ib_body(ib_wk *K)
{
    irs_t *S = &K->S;
    out_t *w = S->w;
    const ib_plan *P = K->P;
    const casim_req *rq = K->rq;
    casim_req sub = *rq;
    casim_status st = CASIM_OK;
    int var = rq->var, x = K->x, lu = K->lu, lv = K->lv, nt = P->n - 1;
    K->rule = CASIM_RULE_SUM;
    if (P->sum) {
        if (irs_hit(S, 0, CASIM_STEP_TEMPLATE, K->rule)) {
            irs_int(w, rq->eqn, var), pf_puts(w, " = ");
            for (int i = 0; i < nt; i++) {
                if (i) pf_puts(w, "+");
                irs_int(w, P->s[i], var);
            }
        }
        for (int i = 0; i < nt && st == CASIM_OK; i++) sub.eqn = P->s[i], st = ib_part(K, &sub, 1);
    } else if (P->how == IBH_SUB) {
        K->rule = CASIM_RULE_SUBSTITUTION;
        if (irs_hit(S, 0, CASIM_STEP_TEMPLATE, K->rule))
            irs_int(w, rq->eqn, var), pf_puts(w, " = "), irs_int(w, P->s[3], P->U), ib_wlet(w, P->U, P->s[2], -1);
        sub.eqn = P->s[3], sub.var = P->U;
        st = ib_part(K, &sub, 1);
    } else if (P->how == IBH_CONST) {
        K->rule = CASIM_RULE_CONSTANT_MULTIPLE;
        if (irs_hit(S, 0, CASIM_STEP_TEMPLATE, K->rule))
            irs_int(w, rq->eqn, var), pf_puts(w, " = "), ib_wfac(w, P->s[2], true), pf_puts(w, TIMES),
                irs_int(w, P->s[3], var);
        sub.eqn = P->s[3];
        st = ib_part(K, &sub, 1);
    } else {
        K->rule = CASIM_RULE_BY_PARTS;
        if (irs_hit(S, 0, CASIM_STEP_TEMPLATE, K->rule)) {
            irs_int(w, rq->eqn, var), pf_puts(w, " = "), ib_wprod(w, P->s[x + 2], P->s[x + 3]), pf_puts(w, "-");
            irs_int(w, P->s[x + 4], var), ib_wlet(w, lu, P->s[x + 2], -1), ib_wlet(w, lv, P->s[x + 5], var);
        }
        sub.eqn = P->s[x + 5];
        st = ib_part(K, &sub, 1);
        if (P->how == IBH_PARTS && st == CASIM_OK) sub.eqn = P->s[x + 4], st = ib_part(K, &sub, 1);
        if (P->how == IBH_CYCLE) {
            /* ∫(w)dX = u2×v2 + (-k)×∫(f)dX, its v2's walk, then ∫(f)dX = (u×v - u2×v2)÷(1-k) */
            if (irs_hit(S, 1, CASIM_STEP_TEMPLATE, CASIM_RULE_BY_PARTS)) {
                irs_int(w, P->s[x + 4], var), pf_puts(w, " = "), ib_wprod(w, P->s[2], P->s[3]);
                if (strcmp(P->s[4], "1") == 0) pf_puts(w, "+");
                else if (strcmp(P->s[4], "-1") == 0) pf_puts(w, "-");
                else pf_puts(w, P->s[4][0] == '-' ? "" : "+"), ib_wfac(w, P->s[4], true), pf_puts(w, TIMES);
                irs_int(w, rq->eqn, var), ib_wlet(w, lu, P->s[2], -1), ib_wlet(w, lv, P->s[5], var);
            }
            sub.eqn = P->s[5];
            if (st == CASIM_OK) st = ib_part(K, &sub, 2);
            if (irs_hit(S, 1, CASIM_STEP_RESULT, CASIM_RULE_CYCLE)) {
                irs_int(w, rq->eqn, var), pf_puts(w, " = ("), ib_wprod(w, P->s[x + 2], P->s[x + 3]), pf_puts(w, "-");
                ib_wprod(w, P->s[2], P->s[3]), pf_puts(w, ")\xc3\xb7");
                ib_wdiv(w, P->s[6]);
            }
        }
    }
    if (st != CASIM_OK) return st;
    if (!P->sum && irs_hit(S, 1, CASIM_STEP_RESULT, CASIM_RULE_CHECK)) {
        char d[7] = {'d', '/', 'd', (char)('A' + var), '(', '\0'};
        pf_puts(w, d), pf_puts(w, P->s[1]), pf_puts(w, ") = "), pf_puts(w, rq->eqn);
    }
    if (irs_hit(S, 0, CASIM_STEP_RESULT, K->rule)) {
        if (K->measure) irs_int(w, rq->eqn, var), pf_puts(w, " = "), pf_puts(w, P->s[P->sum ? nt : 1]);
        else S->want = 2;
    }
    return CASIM_OK;
}

/* the walk (do_irsteps, when the rational path refuses too), with ib_steps's arguments, the flags riding in info's line
   (do_irsteps's frame and irs_refused's stay as they were). Its own lines must each fit the page cap, or it is rule 8's
   one page (abacus #8227: a walk is never refused where integrate answers); a piece's walk has the cap in its flags */
static __attribute__((noinline)) casim_status ib_walk(const casim_req *rq, int k, casim_step_info *info, char *out,
                                                       size_t cap0, void *arena, size_t cap)
{
    ib_plan P;
    ib_wk K;
    out_t w = {out, cap0, 0, false}, m;
    casim_status st;
    size_t room = cap > 2 * IB_SLAB ? (cap - IB_SLAB) & ~(size_t)7 : 0, keep, lim;
    char *slab = (char *)arena + room, *to;
    int flags = info->line;
    memset(info, 0, sizeof *info);
    if (cap0) out[0] = '\0';
    if (flags % IB_LIM / IB_LEVEL >= IB_WALKS || !room) return ib_one(rq, k, info, out, cap0, arena, cap);
    /* integrate's own answer first: the walk is shown only where it answers (the plan doesn't repeat each of its
       checks: the letter rule refuses SIN(A×X)×COS(X), whose parts the plan would make) */
    if ((st = ib_one(rq, -1, info, out, cap0, arena, cap)) != CASIM_OK) return st;
    memset(info, 0, sizeof *info);
    st = ib_plan_make(rq, &P, slab, arena, room);
    if (st != CASIM_OK || (P.how == IBH_NONE && !P.sum)) return ib_one(rq, k, info, out, cap0, arena, cap);
    keep = (P.used + 7) & ~(size_t)7;                   /* the texts to the arena's top, the rest for the pieces */
    to = (char *)arena + cap - keep;
    memmove(to, slab, P.used);
    for (int i = 0; i < P.n; i++) P.s[i] = to + (P.s[i] - slab);
    room = (cap - keep) & ~(size_t)7;
    lim = cap0 ? cap0 : (size_t)(flags / IB_LIM);
    if (lim > IB_LIMMAX) lim = IB_LIMMAX;
    K.rq = rq, K.P = &P, K.arena = arena, K.room = room, K.tl = false;
    K.S.flags = flags % IB_LIM + IB_LEVEL + (int)lim * IB_LIM, K.S.info = info, K.S.want = 0, K.S.skip = false;
    K.x = P.how == IBH_CYCLE ? 5 : 0;                   /* parts' u, v, w, f÷u at x + 2 */
    K.lu = ib_label(rq->eqn, rq->var, -1), K.lv = ib_label(rq->eqn, rq->var, K.lu);
    if (lim) {                                          /* each own line, measured in the arena (free till the pieces) */
        m = (out_t){(char *)arena, lim < room ? lim : room, 0, false};
        K.measure = true, K.S.w = &m;
        for (int j = 0;; j++) {
            K.S.k = j, K.S.at = 0;
            ib_body(&K);
            if (K.S.at <= j) break;
            if (m.full) return ib_one(rq, k, info, out, cap0, arena, cap);
        }
        memset(info, 0, sizeof *info);
    }
    K.measure = false, K.S.w = &w, K.S.k = k, K.S.at = 0;
    if (ib_body(&K) != CASIM_OK) return ib_one(rq, k, info, out, cap0, arena, cap);
    info->count = K.S.at;
    if (k < 0) return CASIM_OK;
    if (k >= K.S.at) return CASIM_BAD_ARG;
    if (K.tl) return out[0] = '\0', CASIM_TOO_LONG;
    if (K.S.want) {                                     /* the last page: integrate's answer, byte for byte */
        st = ib_steps(rq, 0, info, out, cap0, arena, cap);
        info->count = K.S.at, info->rule = K.rule;
        return st;
    }
    if (w.full) return out[0] = '\0', CASIM_TOO_LONG;
    return CASIM_OK;
}

/* rule 8: integrate's one page for an integrand only this path answers, ∫(f)dX = F under ANSWER (the working pages are
   the unit's second build) */
static casim_status do_itrig(const char *eqn, int var, int angle, char *out, size_t cap, void *arena, size_t arena_cap,
                             bool rtl);

/* CAS 042 rule 5: where substitution and parts refuse and the SIN and COS path answers, the steps are BAD_ARG (a page
   for it is a follow-on unit, as CAS 038's letter solves were) */
static __attribute__((noinline)) casim_status ib_parts_steps(const char *eqn, int var, int angle, char *out, size_t cap,
                                                              void *arena, size_t arena_cap, bool rtl)
{
    casim_status st = do_iparts(eqn, var, angle, out, cap, arena, arena_cap, rtl);
    if ((st == CASIM_NOT_INTEGRABLE || st == CASIM_NO_ROOM) && do_itrig(eqn, var, angle, out, cap, arena, arena_cap, rtl) == CASIM_OK)
        st = CASIM_BAD_ARG;
    if (st != CASIM_OK && cap) out[0] = '\0';
    return st;
}

static __attribute__((noinline)) casim_status ib_steps(const casim_req *rq, int k, casim_step_info *info, char *out,
                                                        size_t cap, void *arena, size_t arena_cap)
{
    size_t n, m = strlen(rq->eqn), p = 4 + m + 3 + 3;          /* "∫(" text ")dX" " = " */
    casim_status st;
    memset(info, 0, sizeof *info);
    if (cap) out[0] = '\0';
    if (cap == 0 && k >= 0) return CASIM_TOO_LONG;
    st = ib_parts_steps(rq->eqn, rq->var, rq->angle, out, cap, arena, arena_cap, rq->model == CASIM_MODEL_STU);
    if (st == CASIM_OK) info->count = 1, info->line = CASIM_STEP_RESULT, info->rule = CASIM_RULE_ANSWER;
    if (st != CASIM_OK || k < 0 || k >= 1) {
        if (cap) out[0] = '\0';
        return st != CASIM_OK ? st : k < 0 ? CASIM_OK : CASIM_BAD_ARG;
    }
    n = strlen(out);
    if (p + n + 1 > cap) return out[0] = '\0', CASIM_TOO_LONG;
    memmove(out + p, out, n + 1);
    memcpy(out, "\xe2\x88\xab(", 4);
    memcpy(out + 4, rq->eqn, m);
    out[4 + m] = ')', out[5 + m] = 'd', out[6 + m] = (char)('A' + rq->var);
    memcpy(out + 7 + m, " = ", 3);
    return CASIM_OK;
}

/* ---- limits (unit CAS 015) ----
   lim f as var -> a, from a side, or as var -> ±∞ (work/015-limits.md). An extended-real walk over the canonical tree:
   a constant; f's exact value where it has one at a (continuity); sums, products and powers by their parts; functions
   by continuity and by their ends; 0÷0 and ∞÷∞ by L'Hôpital on derive, at most 12 steps a call; 0×∞ as a quotient;
   b^e with var in e as EXP(e×LN(b)); ∞-∞ by the leading terms or a conjugate; the sign near a from the first derivative
   that isn't 0 there, or at ∞ from the leading term. At ∞ the values are native (X, EXP, LN, powers, a polynomial's
   leading term); -∞ is +∞ of f(-X). A two-sided limit at a is both one-sided ones. */

enum { L_FIN, L_PINF, L_NINF, L_OSC, L_NONE, L_UND };    /* L_OSC: SIN/COS/TAN of an argument going to ∞ */

typedef struct {
    int k;
    ref v;
} lv;

typedef struct {
    int var, side;              /* side: 1 from above, -1 from below (one-sided at a finite point) */
    ref a;                      /* the finite point, or 0 at +∞ */
    int steps;                  /* L'Hôpital steps taken this call */
    bool lt;                    /* CAS 023: the text holds a letter besides var */
    cdset C;                    /* CAS 023: what the walk took as not 0 (or > 0) */
} lwalk;

/* CAS 023: a condition the walk takes, when the text holds a letter (out of line: lm_walk's frame stays 80 on the S3) */
static __attribute__((noinline)) void lm_note(ctx *c, lwalk *L, ref e, char op)
{
    if (L->lt) cd_note(c, &L->C, e, op, L->var);
}

/* CAS 023 site 5: f was taken as continuous at the point, so its parts' values there are what the value needs */
static __attribute__((noinline)) void lm_at_cd(ctx *c, ref f, lwalk *L)
{
    cdwalk W = {&L->C, L->var, L->a, 2};
    cd_walk(c, f, &W);
}

#define LIM_STEPS 12

static lv lm(int k, ref v) { lv r = {k, v}; return r; }

/* a power of an exact 0 left in a value (0^K: canon folds those whose exponent's sign it knows), which no limit is */
static bool lm_zpow(ctx *c, ref v)
{
    bool z = false;
    if (!enter(c)) return false;
    if (nd(c, v)->kind == K_POW) z = is_k(c, nd(c, v)->a, 0, 1) || lm_zpow(c, nd(c, v)->a) || lm_zpow(c, nd(c, v)->b);
    else if (nd(c, v)->kind == K_FN) z = lm_zpow(c, nd(c, v)->a);
    else if (nd(c, v)->kind == K_ADD || nd(c, v)->kind == K_MUL)
        for (int i = 0; i < nd(c, v)->n && !z; i++) z = lm_zpow(c, list(c, nd(c, v)->a)[i]);
    c->depth--;
    return z;
}

/* f's exact value at the finite point, or false where it has none (the arena's status kept): every part valued, as
   taylor's rule 7 does it, so a hole the whole folds away ((X-π÷2)×TAN(X) at π÷2 is 0×TAN(π÷2)) is not continuity */
static __attribute__((noinline)) bool lm_at(ctx *c, ref f, lwalk *L, ref *v)
{
    abn x;
    int l = 0;
    bool ok;
    taylor_check(c, f, L->var, L->a);                   /* a hole: UNDEFINED, which here is only "not continuous" */
    if (c->st == CASIM_UNDEFINED) return c->st = CASIM_OK, false;
    if (c->st != CASIM_OK) return false;
    c->sub_var = L->var, c->sub_val = L->a;
    *v = check_rewrite(c, f);
    c->sub_val = 0, c->sub_var = -1;
    if (c->st == CASIM_UNDEFINED) return c->st = CASIM_OK, false;
    if (c->st != CASIM_OK) return false;
    while (l < 26 && !contains(c, *v, l)) l++;
    ok = l < 26 ? !lm_zpow(c, *v) : const_val(c, *v, &x) == CV_OK;     /* other letters: a value, kept, but not 0^K */
    if (ok && L->lt) lm_at_cd(c, f, L);                 /* CAS 023 site 5 */
    return ok;
}

/* a constant's sign: 1, -1, 0, or 2 when it has none here. CAS 022 rule 1: 0 by form or as a number; any other
   constant's sign only past 8 times rule 8's bound (a value that rounds to exactly 0 is a residue like any other) */
static __attribute__((noinline)) int lm_sgn(ctx *c, ref v)
{
    abn x, b;
    if (any_letter(c, v) || const_val(c, v, &x) != CV_OK) return 2;
    if (is_num(c, v) || is_k(c, v, 0, 1)) return abn_is_zero(&x) ? 0 : abn_is_negative(&x) ? -1 : 1;
    if (s_eval(c, v, &x, &b, S_DEEP) != CV_OK || !s_lt(&b, &x, 8)) return 2;
    return abn_is_negative(&x) ? -1 : 1;
}

/* the leading term of f at +∞ for an algebraic f: f ~ coef × var^deg (coef a constant, not 0); false when it isn't
   algebraic there, or the leading terms of a sum cancel */
static bool lm_lead(ctx *c, ref f, int var, ref *coef, rat *deg);

static __attribute__((noinline)) bool lm_lead_in(ctx *c, ref f, int var, ref *coef, rat *deg)
{
    const node *x = nd(c, f);
    if (!contains(c, f, var)) return *coef = f, rat_int(deg, 0), true;
    if (x->kind == K_VAR && x->id == var) return *coef = small(c, C_1), rat_int(deg, 1), true;
    if (x->kind == K_POW && is_num(c, x->b)) {
        rat e = *val(c, x->b), d;
        ref k;
        if (!lm_lead(c, nd(c, f)->a, var, &k, &d) || !rat_mul(deg, &d, &e)) return false;
        if (e.q != 1 && lm_sgn(c, k) != 1) return false;          /* a root of a negative leading term */
        *coef = canon(c, power(c, k, nd(c, f)->b));
        return c->st == CASIM_OK;
    }
    if (x->kind == K_FN && x->id == F_SQRT) {
        rat d, h = {1, 2};
        ref k;
        if (!lm_lead(c, nd(c, f)->a, var, &k, &d) || lm_sgn(c, k) != 1 || !rat_mul(deg, &d, &h)) return false;
        *coef = canon(c, fn(c, F_SQRT, k));
        return c->st == CASIM_OK;
    }
    if (x->kind == K_MUL) {
        ref k = small(c, C_1);
        rat d = {0, 1};
        for (int i = 0; i < nd(c, f)->n; i++) {
            ref ki;
            rat di;
            if (!lm_lead(c, list(c, nd(c, f)->a)[i], var, &ki, &di) || !rat_add(&d, &d, &di)) return false;
            k = mul2(c, k, ki);
        }
        *coef = canon(c, k), *deg = d;
        return c->st == CASIM_OK;
    }
    if (x->kind == K_ADD) {
        ref k = 0;
        rat d = {0, 1};
        bool any = false;
        for (int i = 0; i < nd(c, f)->n; i++) {
            ref ki;
            rat di;
            if (!lm_lead(c, list(c, nd(c, f)->a)[i], var, &ki, &di)) return false;
            if (!any || rat_cmp(&di, &d) > 0) k = ki, d = di, any = true;
            else if (rat_cmp(&di, &d) == 0) k = add2(c, k, ki);
        }
        if (!any) return false;
        k = canon(c, k);
        if (c->st != CASIM_OK || lm_sgn(c, k) == 0) return false;   /* the leading terms cancel */
        *coef = k, *deg = d;
        return true;
    }
    return false;
}

static __attribute__((noinline)) bool lm_lead(ctx *c, ref f, int var, ref *coef, rat *deg)
{
    bool r;
    if (!enter(c)) return false;
    r = lm_lead_in(c, f, var, coef, deg);
    c->depth--;
    return r;
}

/* the sign of d near the point on L's side, where d's limit there is 0 (2: not decided): at a finite point, the first
   derivative that isn't 0 there; at ∞, the leading term */
static __attribute__((noinline)) int lm_sign_near(ctx *c, ref d, lwalk *L)
{
    ref v;
    if (!L->a) {
        rat deg;
        return lm_lead(c, d, L->var, &v, &deg) ? lm_sgn(c, v) : 2;
    }
    for (int m = 1; m <= LIM_STEPS && c->st == CASIM_OK; m++) {
        int s;
        d = canon(c, deriv(c, d));
        if (!lm_at(c, d, L, &v)) return 2;
        s = lm_sgn(c, v);
        if (s == 2) return 2;
        if (s == 0) continue;
        return L->side > 0 || m % 2 == 0 ? s : -s;
    }
    return 2;
}

static lv lm_walk(ctx *c, ref f, lwalk *L);

/* f's factors over and under the line (under: a power with a negative number for its exponent), as n and d */
static __attribute__((noinline)) bool lm_split(ctx *c, ref f, ref *n, ref *d)
{
    const node *x = nd(c, f);
    int cnt = x->kind == K_MUL ? x->n : 1;
    ref nn = small(c, C_1), dd = small(c, C_1);
    bool under = false;
    for (int i = 0; i < cnt; i++) {
        ref g = nd(c, f)->kind == K_MUL ? list(c, nd(c, f)->a)[i] : f;
        const node *y = nd(c, g);
        if (y->kind == K_POW && is_num(c, y->b) && val(c, y->b)->p < 0) {
            rat e = *val(c, y->b);
            e.p = -e.p;
            dd = mul2(c, dd, power(c, y->a, num(c, &e)));
            under = true;
        } else nn = mul2(c, nn, g);
    }
    *n = canon(c, nn), *d = canon(c, dd);
    return under;
}

/* n ÷ d by the limits of each; 0÷0 and ∞÷∞ by L'Hôpital (the quotient of the derivatives put in canonical form and
   split again, so it simplifies between steps), or at ∞ by the leading terms */
static __attribute__((noinline)) lv lm_quot(ctx *c, ref n, ref d, lwalk *L)
{
    for (;;) {
        lv ln = lm_walk(c, n, L), ld = lm_walk(c, d, L);
        ref q;
        if (c->st != CASIM_OK) return lm(L_UND, 0);
        if (ln.k >= L_OSC || ld.k >= L_OSC) return lm(L_UND, 0);
        if (ld.k == L_FIN) {
            int sd = lm_sgn(c, ld.v);
            if (sd == 2 && !any_letter(c, ld.v)) return lm(L_UND, 0);  /* CAS 022: a residue isn't a divisor */
            if (sd != 0) {
                if (ln.k == L_FIN) {
                    if (sd == 2) lm_note(c, L, ld.v, '!');           /* CAS 023 site 1 */
                    return lm(L_FIN, canon(c, mul2(c, ln.v, power(c, ld.v, small(c, C_M1)))));
                }
                if (sd == 2) return lm(L_UND, 0);
                return lm(ln.k == L_PINF ? (sd > 0 ? L_PINF : L_NINF) : (sd > 0 ? L_NINF : L_PINF), 0);
            }
            if (ln.k != L_FIN || lm_sgn(c, ln.v) != 0) {        /* nonzero ÷ 0 */
                int sn = ln.k == L_FIN ? lm_sgn(c, ln.v) : ln.k == L_PINF ? 1 : -1, s = lm_sign_near(c, d, L);
                if (sn == 2 || s == 2) return lm(L_UND, 0);
                return lm(sn * s > 0 ? L_PINF : L_NINF, 0);
            }
        } else if (ln.k == L_FIN) {
            return lm(L_FIN, small(c, C_0));                    /* finite ÷ ∞ */
        }
        if (!L->a) {
            /* 0÷0 or ∞÷∞ at ∞: the leading terms, when both are algebraic (negative degrees too) */
            ref kn, kd;
            rat dn, dg;
            if (lm_lead(c, n, L->var, &kn, &dn) && lm_lead(c, d, L->var, &kd, &dg)) {
                int cmp = rat_cmp(&dn, &dg), s = lm_sgn(c, kn) * lm_sgn(c, kd);
                if (cmp < 0) return lm(L_FIN, small(c, C_0));
                if (cmp == 0) {
                    lm_note(c, L, kd, '!');         /* CAS 023 site 3 (not reached: the walk refuses ∞ × a letter) */
                    return lm(L_FIN, canon(c, mul2(c, kn, power(c, kd, small(c, C_M1)))));
                }
                if (s != 1 && s != -1) return lm(L_UND, 0);
                return lm(s > 0 ? L_PINF : L_NINF, 0);
            }
            if (c->st != CASIM_OK) return lm(L_UND, 0);
        }
        /* 0÷0 or ∞÷∞: L'Hôpital */
        if (++L->steps > LIM_STEPS || c->st != CASIM_OK) return lm(L_UND, 0);
        {
            ref dn = canon(c, deriv(c, n)), dd = canon(c, deriv(c, d));
            if (c->st == CASIM_OK && L->lt) {                 /* CAS 023 site 2: d' over the line */
                if (nd(c, dd)->kind != K_MUL) lm_note(c, L, dd, '!');
                else
                    for (int i = 0; i < nd(c, dd)->n; i++) lm_note(c, L, list(c, nd(c, dd)->a)[i], '!');
            }
            q = canon(c, mul2(c, dn, power(c, dd, small(c, C_M1))));
        }
        if (c->st != CASIM_OK) return lm(L_UND, 0);
        if (!lm_split(c, q, &n, &d)) return lm_walk(c, q, L);
    }
}

/* a square root, alone or as a factor (-SQRT(u) is -1 × SQRT(u)) */
static bool lm_root(ctx *c, ref r)
{
    const node *x = nd(c, r);
    if ((x->kind == K_FN && x->id == F_SQRT) || (x->kind == K_POW && is_k(c, x->b, 1, 2))) return true;
    if (x->kind == K_MUL)
        for (int i = 0; i < x->n; i++) {
            const node *y = nd(c, list(c, x->a)[i]);
            if ((y->kind == K_FN && y->id == F_SQRT) || (y->kind == K_POW && is_k(c, y->b, 1, 2))) return true;
        }
    return false;
}

/* CAS 016 rule 3: p + m (going to +∞ and -∞) over one denominator, n_1÷d_1 + n_2÷d_2 + ... as (n_1×d_2×... + d_1×n_2×...)
   ÷ (d_1×d_2×...), walked as a quotient (1÷X-1÷SIN(X) is (SIN(X)-X)÷(X×SIN(X))); the sum's finite terms added back.
   Undecided when no term has a denominator (the quotient would be the sum again). It comes after the test of which
   term dominates, whose work (arena from mark, L'Hôpital steps past steps) it gives back first */
static __attribute__((noinline)) lv lm_combine(ctx *c, ref p, ref m, ref fin, lwalk *L, size_t mark, int steps)
{
    ref s, num_, den;
    bool under = false;
    int cnt;
    lv r;
    if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK;
    if (c->st != CASIM_OK) return lm(L_UND, 0);
    taylor_drop(c, mark), L->steps = steps;
    while (L->C.n && (size_t)L->C.e[L->C.n - 1] * 8u >= mark) L->C.n--;     /* CAS 023: an abandoned attempt's */
    s = canon(c, add2(c, p, m)), num_ = small(c, C_0), den = small(c, C_1);
    cnt = nd(c, s)->kind == K_ADD ? nd(c, s)->n : 1;
    for (int i = 0; i < cnt && c->st == CASIM_OK; i++) {
        ref t = nd(c, s)->kind == K_ADD ? list(c, nd(c, s)->a)[i] : s, n, d;
        under |= lm_split(c, t, &n, &d);
        num_ = add2(c, mul2(c, num_, d), mul2(c, n, den));         /* a÷b + n÷d = (a×d + n×b)÷(b×d) */
        den = mul2(c, den, d);
    }
    if (!under || c->st != CASIM_OK) return lm(L_UND, 0);
    r = lm_quot(c, canon(c, num_), canon(c, den), L);
    if (r.k == L_FIN) r.v = canon(c, add2(c, r.v, fin));
    return r;
}

/* p (1 + m÷p): which term dominates; at a finite point, when neither does, one denominator (rule 3) */
static __attribute__((noinline)) lv lm_dominant(ctx *c, ref p, ref m, ref fin, lwalk *L)
{
    size_t mark = c->used;
    int steps = L->steps;
    lv r = lm_quot(c, m, p, L);
    if (r.k == L_PINF || r.k == L_NINF) return lm_walk(c, m, L);
    if (r.k == L_FIN) {
        int s = lm_sgn(c, canon(c, add2(c, small(c, C_1), r.v)));
        if (s == 1) return lm_walk(c, p, L);
        if (s == -1) return lm_walk(c, m, L);
    }
    return L->a ? lm_combine(c, p, m, fin, L, mark, steps) : lm(L_UND, 0);
}

/* the ∞-∞ of a sum: the leading terms at ∞, then a conjugate (a square root in a two-term sum), then which term
   dominates, then (at a finite point) one denominator */
static __attribute__((noinline)) lv lm_inf_minus_inf(ctx *c, ref f, ref p, ref m, ref fin, lwalk *L)
{
    ref k;
    rat deg;
    if (!L->a && lm_lead(c, f, L->var, &k, &deg)) {
        int s = lm_sgn(c, k);
        if (s == 2) return lm(L_UND, 0);
        if (rat_cmp(&deg, &(rat){0, 1}) > 0) return lm(s > 0 ? L_PINF : L_NINF, 0);
        if (deg.p == 0) return lm(L_FIN, k);
        return lm(L_FIN, small(c, C_0));
    }
    {
        /* p + m with a root: (p^2 - m^2) ÷ (p - m) */
        if (lm_root(c, p) || lm_root(c, m)) {
            ref num_ = canon(c, add2(c, power(c, p, small(c, C_2)), neg(c, power(c, m, small(c, C_2)))));
            ref den = canon(c, add2(c, p, neg(c, m)));
            lv r = lm_quot(c, num_, den, L);
            if (r.k == L_FIN) r.v = canon(c, add2(c, r.v, fin));      /* the sum's finite terms beside p + m */
            return r;
        }
    }
    return lm_dominant(c, p, m, fin, L);
}

static __attribute__((noinline)) lv lm_sum(ctx *c, ref f, lwalk *L)
{
    ref s = small(c, C_0), pos = small(c, C_0), negs = small(c, C_0);
    int pinf = 0, ninf = 0, osc = 0, none = 0;
    for (int i = 0; i < nd(c, f)->n; i++) {
        ref g = list(c, nd(c, f)->a)[i];
        lv e = lm_walk(c, g, L);
        if (e.k == L_UND) return e;
        if (e.k == L_FIN) s = add2(c, s, e.v);
        else if (e.k == L_PINF) pinf++, pos = add2(c, pos, g);
        else if (e.k == L_NINF) ninf++, negs = add2(c, negs, g);
        else if (e.k == L_OSC) osc++;
        else none++;
    }
    /* rule 5: one oscillating term beside terms with finite limits has none (SIN(X)+1); two may cancel
       (SIN(X)+SIN(X+π) is 0), and one beside an ∞ is undecided (SIN(X)+X) */
    if (none || osc) return osc + none == 1 && !pinf && !ninf ? lm(L_NONE, 0) : lm(L_UND, 0);
    if (pinf && ninf) return lm_inf_minus_inf(c, f, canon(c, pos), canon(c, negs), canon(c, s), L);
    if (pinf) return lm(L_PINF, 0);
    if (ninf) return lm(L_NINF, 0);
    return lm(L_FIN, canon(c, s));
}

static __attribute__((noinline)) lv lm_prod(ctx *c, ref f, lwalk *L)
{
    ref fin = small(c, C_1), inf = small(c, C_1), zero = small(c, C_1), v = small(c, C_1);
    int sgn = 1, infs = 0, zeros = 0, osc = 0;
    for (int i = 0; i < nd(c, f)->n; i++) {
        ref g = list(c, nd(c, f)->a)[i];
        lv e = lm_walk(c, g, L);
        if (e.k == L_UND || e.k == L_NONE) return lm(L_UND, 0);
        if (e.k == L_OSC) { osc++; fin = mul2(c, fin, g); continue; }
        if (e.k == L_FIN) {
            int s = lm_sgn(c, e.v);
            if (s == 0) zeros++, zero = mul2(c, zero, g);
            else v = mul2(c, v, e.v), fin = mul2(c, fin, g), sgn *= s == 2 ? 1 : s;
        } else infs++, inf = mul2(c, inf, g), sgn *= e.k == L_PINF ? 1 : -1;
    }
    if (osc) return osc == 1 && !infs && !zeros && lm_sgn(c, canon(c, v)) != 2 ? lm(L_NONE, 0) : lm(L_UND, 0);
    if (zeros && infs) {
        /* 0 × ∞ as a quotient, inverting the factor whose reciprocal stays simple under L'Hôpital: an EXP going to 0
           (X×EXP(-X) is X÷EXP(X)), else an algebraic ∞ (X×LN(1+1÷X) is LN(1+1÷X)÷X^-1), else the zeros (X×LN(X) is
           LN(X)÷X^-1, (X-a)×TAN(X) is TAN(X)÷(X-a)^-1) */
        ref z = canon(c, zero), i = canon(c, inf), k;
        rat d;
        if (c->st != CASIM_OK) return lm(L_UND, 0);
        if (!(nd(c, z)->kind == K_FN && nd(c, z)->id == F_EXP) && lm_lead(c, i, L->var, &k, &d))
            return lm_quot(c, canon(c, mul2(c, z, fin)), canon(c, power(c, i, small(c, C_M1))), L);
        if (c->st != CASIM_OK) return lm(L_UND, 0);
        k = nd(c, z)->kind == K_FN && nd(c, z)->id == F_EXP ? fn(c, F_EXP, neg(c, nd(c, z)->a))   /* EXP(-u) */
                                                            : power(c, z, small(c, C_M1));
        return lm_quot(c, canon(c, mul2(c, i, fin)), canon(c, k), L);
    }
    if (zeros) return lm(L_FIN, small(c, C_0));
    if (infs) return lm_sgn(c, canon(c, v)) == 2 ? lm(L_UND, 0) : lm(sgn > 0 ? L_PINF : L_NINF, 0);
    return lm(L_FIN, canon(c, v));
}

static __attribute__((noinline)) lv lm_func(ctx *c, ref f, lwalk *L)
{
    int id = nd(c, f)->id;
    ref u = nd(c, f)->a;
    lv lu;
    if (id == F_INV) return lm_quot(c, small(c, C_1), u, L);
    lu = lm_walk(c, u, L);
    if (id == F_TAN) {                                  /* rule 5: TAN of an argument going to ±∞ has no limit */
        if (lu.k == L_PINF || lu.k == L_NINF) return lm(L_OSC, 0);
        if (lu.k != L_FIN) return lm(L_UND, 0);
        return lm_quot(c, canon(c, fn(c, F_SIN, u)), canon(c, fn(c, F_COS, u)), L);   /* its poles are a quotient's */
    }
    if (lu.k == L_UND || lu.k == L_NONE || lu.k == L_OSC) return lm(L_UND, 0);
    if (id == F_SGN) {                                  /* ABS's derivative: u's sign near the point, also where u -> 0 */
        int sg = lu.k == L_PINF ? 1 : lu.k == L_NINF ? -1 : lm_sgn(c, lu.v);
        if (sg == 0) sg = lm_sign_near(c, u, L);
        return sg == 1 || sg == -1 ? lm(L_FIN, small(c, sg == 1 ? C_1 : C_M1)) : lm(L_UND, 0);
    }
    if (lu.k == L_FIN) {
        ref w;
        if (id == F_LN || id == F_LOG || id == F_SQRT) lm_note(c, L, lu.v, '>');      /* CAS 023 rule 4 */
        w = canon(c, fn(c, id, lu.v));
        if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK;
        else if (c->st == CASIM_OK) {
            abn x;
            int cv = const_val(c, w, &x);
            if (cv == CV_OK) return lm(L_FIN, w);
            for (int l = 0; l < 26; l++)
                if (contains(c, w, l)) return lm(L_FIN, w);
        }
        if ((id == F_LN || id == F_LOG) && lm_sgn(c, lu.v) == 0)     /* LN(u), u -> 0 from above */
            return lm_sign_near(c, u, L) == 1 ? lm(L_NINF, 0) : lm(L_UND, 0);
        return lm(L_UND, 0);
    }
    switch (id) {
    case F_EXP: case F_ALOG: return lu.k == L_PINF ? lm(L_PINF, 0) : lm(L_FIN, small(c, C_0));
    case F_LN: case F_LOG: case F_SQRT: case F_ACOSH: return lu.k == L_PINF ? lm(L_PINF, 0) : lm(L_UND, 0);
    case F_ATAN:
        return lm(L_FIN, canon(c, mul2(c, mul2(c, small(c, lu.k == L_PINF ? C_HALF : C_MHALF), leaf(c, K_PI, 0)),
                                         angle_factor(c, true))));
    case F_SINH: case F_ASINH: return lu;
    case F_COSH: case F_ABS: return lm(L_PINF, 0);
    case F_TANH: return lm(L_FIN, small(c, lu.k == L_PINF ? C_1 : C_M1));
    case F_SIN: case F_COS: return lm(L_OSC, 0);
    default: return lm(L_UND, 0);
    }
}

/* b^e with var in e, as EXP(e LN(b)); CAS 073: 0^e by e's sign near the point: 0 where e > 0, no value where e < 0 */
static __attribute__((noinline)) lv lm_powx(ctx *c, ref b, ref e, lwalk *L)
{
    lv r;
    int s;
    if (!is_k(c, b, 0, 1)) return lm_walk(c, canon(c, fn(c, F_EXP, mul2(c, e, fn(c, F_LN, b)))), L);
    r = lm_walk(c, e, L);
    s = r.k == L_PINF ? 1 : r.k == L_NINF ? -1 : r.k == L_FIN ? lm_sgn(c, r.v) : 2;
    if (s == 0) s = lm_sign_near(c, e, L);
    return s == 1 ? lm(L_FIN, small(c, C_0)) : lm(s == -1 ? L_NONE : L_UND, 0);
}

static lv lm_walk(ctx *c, ref f, lwalk *L)
{
    const node *x;
    ref v, n, d;
    lv r;
    if (c->st != CASIM_OK) return lm(L_UND, 0);
    if (!contains(c, f, L->var)) return lm(L_FIN, f);
    if (L->a && lm_at(c, f, L, &v)) return lm(L_FIN, v);          /* continuity */
    if (c->st != CASIM_OK || !enter(c)) return lm(L_UND, 0);
    x = nd(c, f);
    if (x->kind == K_VAR) r = L->a ? lm(L_FIN, L->a) : lm(L_PINF, 0);
    else if ((x->kind == K_MUL || x->kind == K_POW) && lm_split(c, f, &n, &d)) r = lm_quot(c, n, d, L);
    else if (x->kind == K_ADD) r = lm_sum(c, f, L);
    else if (x->kind == K_MUL) r = lm_prod(c, f, L);
    else if (x->kind == K_POW && contains(c, x->b, L->var)) r = lm_powx(c, x->a, x->b, L);
    else if (x->kind == K_POW) {
        ref e = x->b;
        lv lb = lm_walk(c, x->a, L);
        int se = lm_sgn(c, e);
        if (lb.k == L_FIN && lm_sgn(c, lb.v) == 0 && se != 1) r = lm(L_UND, 0);   /* 0^K: K's sign decides */
        else if (lb.k == L_FIN) {
            ref w = canon(c, power(c, lb.v, e));
            r = c->st == CASIM_OK ? lm(L_FIN, w) : lm(L_UND, 0);
            if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK;
        } else if (lb.k == L_PINF) r = se == 1 ? lm(L_PINF, 0) : se == -1 ? lm(L_FIN, small(c, C_0)) : lm(L_UND, 0);
        else if (lb.k == L_NINF && is_num(c, e) && val(c, e)->q == 1 && se > 0)
            r = lm(val(c, e)->p % 2 ? L_NINF : L_PINF, 0);
        else r = lm(L_UND, 0);
    } else if (x->kind == K_FN) r = lm_func(c, f, L);
    else r = lm(L_UND, 0);
    c->depth--;
    return r;
}

/* CAS 021 rule 4: f's limit at a on one side (X = a + side·t) from its series: v > 0 is 0, v = 0 is c_0, v < 0 is
   ±∞ by c_0's decided sign; L_UND when the series can't tell */
static __attribute__((noinline)) lv limit_side(ctx *c, ref f, ref a, int side)
{
    size_t base = c->used;
    for (int P = 4; P <= 16 && c->st == CASIM_OK; P += 6) {
        sw s = {c, a, 0, side, P, false, false, false};
        ref R = ser(&s, f);
        int sg;
        if (R && (s_zero(c, R) || (s_n(c, R) > 0 && s_v(c, R) > 0))) return lm(L_FIN, small(c, C_0));
        if (R && s_n(c, R) > 0) {
            if (s_v(c, R) == 0) return lm(L_FIN, s_cs(c, R)[0]);
            if ((sg = s_sign(&s, s_cs(c, R)[0])) != 0) return lm(sg > 0 ? L_PINF : L_NINF, 0);
            break;
        }
        if (c->st != CASIM_OK || (s.fail && !s.shrt)) break;
        taylor_drop(c, base);           /* too few terms known: more */
    }
    if (c->st == CASIM_UNDEFINED) c->st = CASIM_OK;
    return lm(L_UND, 0);
}

/* CAS 021: limit's series route, at a from the side asked (both when 0), or at ±∞ as f(1÷X) at 0 from above (rule 5;
   do_limit has made f(-X) for -∞). Both sides must agree, as the walk's must; L_UND when the series can't tell */
static __attribute__((noinline)) lv limit_ser(ctx *c, ref f, ref a, int side, bool inf)
{
    lv up, dn;
    if (inf) {
        f = ib_at(c, f, c->var, power(c, leaf(c, K_VAR, c->var), small(c, C_M1)));
        a = small(c, C_0), side = 1;
    }
    up = side >= 0 ? limit_side(c, f, a, 1) : lm(L_UND, 0);
    dn = side <= 0 ? limit_side(c, f, a, -1) : up;
    if (side) return side > 0 ? up : dn;
    if (up.k == L_UND || dn.k == L_UND) return lm(L_UND, 0);
    if (up.k != dn.k) return lm(L_NONE, 0);
    if (up.k == L_FIN && cmp(c, ib_canon(c, up.v), ib_canon(c, dn.v)) != 0) {
        sw z = {c, a, 0, 1, 4, false, false, false};
        return s_sign(&z, ib_canon(c, add2(c, up.v, neg(c, dn.v)))) ? lm(L_NONE, 0) : lm(L_UND, 0);
    }
    return up;
}

/* a condition as CAS 023's set holds one (e ≠ 0 or e > 0), for limit: u ≥ 0 as u > 0 and ABS(u) ≤ 1 as 1-u^2 > 0 (which
   cd_gt writes ABS(u)<1 for a letter): stricter at the edge, as CAS 023 writes SQRT(Y)'s Y>0, so cd_note's merge and
   cd_print stay as they are (an op of CAS 035's own moved cd_print's frame on the S3) */
static ref td_g023(ctx *c, ref u, char k)
{
    if (k == 'a' || k == 'h') return ib_canon(c, add2(c, small(c, C_1), ib_neg(c, power(c, u, small(c, C_2)))));
    return k == '!' || k == '>' || k == 'g' ? u : td_g(c, u, k);
}

/* CAS 035: a condition in another letter only into limit's conditions (CAS 023's set), by its kind */
static __attribute__((noinline)) void td_note(ctx *c, lwalk *L, ref u, char k)
{
    ref e = td_g023(c, u, k);
    cd_note(c, &L->C, e, k == '!' || k == 'n' || k == 't' ? '!' : '>', L->var);
}

/* CAS 035: a condition g (> 0, or ≥ 0 for k's that allow 0) holding var and another letter, near the point:
   0 it holds (rows noted for the letters), 1 a side asked has no value for any letter's value, 2 not decided. At ∞,
   g's limit; at a finite point, g there, and where that is 0 for every letter, the first derivative not 0 there: its
   sign on each side is the condition's (an odd one gives the two sides opposite signs, so one side has none) */
static __attribute__((noinline)) int td_mixed(ctx *c, ref g, lwalk *L, int side, char k)
{
    ref e;
    if (!L->a) {
        size_t mark = c->used;
        lwalk M = *L;
        lv r;
        M.steps = 0, M.lt = false, M.C.n = 0;
        r = lm_walk(c, g, &M);
        if (c->st != CASIM_OK || (r.k != L_PINF && r.k != L_NINF && r.k != L_FIN)) return c->st = CASIM_OK, 2;
        if (r.k != L_FIN) return td_drop(c, mark), r.k == L_NINF;
        if (any_letter(c, r.v)) {
            cd_note(c, &L->C, r.v, '>', L->var);
            return 0;
        }
        int s = lm_sgn(c, r.v);
        if (s == 0) s = lm_sign_near(c, g, &M);
        c->st = c->st == CASIM_NO_ROOM ? c->st : CASIM_OK;
        return s == 1 ? 0 : 2;
    }
    e = ib_at(c, g, L->var, L->a);
    if (c->st == CASIM_UNDEFINED) {
        /* no value at the point itself (K+SIN(X)÷X at 0): its limit there, from each side asked, decides */
        lwalk M = *L;
        lv r;
        ref v = 0;
        c->st = CASIM_OK;
        for (int j = 0; j < (side ? 1 : 2) && c->st == CASIM_OK; j++) {
            M.side = side ? side : j ? -1 : 1, M.steps = 0, M.lt = false, M.C.n = 0;
            r = lm_walk(c, g, &M);
            if (c->st != CASIM_OK || r.k != L_FIN || (v && cmp(c, ib_canon(c, v), ib_canon(c, r.v)) != 0))
                return c->st = CASIM_OK, 2;
            v = r.v;
        }
        e = ib_canon(c, v);
    }
    if (c->st != CASIM_OK) return 2;
    if (any_letter(c, e)) {
        cd_note(c, &L->C, e, '>', L->var);
        return 0;
    }
    if (!is_k(c, e, 0, 1)) {
        int s = lm_sgn(c, e);
        return s == 2 ? 2 : !td_ok(k, s);
    }
    for (int m = 1; m <= LIM_STEPS && c->st == CASIM_OK; m++) {
        g = ib_deriv(c, g);                            /* out of line: deriv is always_inline */
        if (c->st == CASIM_OK && sgn_count(c, g, L->var, L->a)) return 2;     /* CAS 076: SGN(0) is no slope */
        e = ib_at(c, g, L->var, L->a);
        if (c->st == CASIM_UNDEFINED) c->st = CASIM_UNDECIDED;
        if (c->st != CASIM_OK) return 2;
        if (is_k(c, e, 0, 1)) continue;
        if (!any_letter(c, e)) {
            int s = lm_sgn(c, e);
            if (s == 2) return 2;
            if (!side) return m % 2 ? 1 : s < 0;
            return (side > 0 || m % 2 == 0 ? s : -s) < 0;
        }
        if (!side && m % 2) return 1;
        cd_note(c, &L->C, side < 0 && m % 2 ? ib_canon(c, ib_neg(c, e)) : e, '>', L->var);
        return 0;
    }
    return 2;
}

#define TD_ORDERS 3

/* how many of e's factors are left past nonzero numbers (and, k given, k, its powers and parts never 0): 0, 1 (*t), or
   2 for more; 0 is e never 0 where k isn't */
static int td_core(ctx *c, ref e, ref k, ref *t)
{
    const node *x = nd(c, e);
    int n = 0, s;
    for (int i = 0; i < (x->kind == K_MUL ? x->n : 1) && n < 2; i++) {
        ref f = x->kind == K_MUL ? list(c, x->a)[i] : e, b = f;
        if (nd(c, b)->kind == K_POW && is_num(c, nd(c, b)->b) && val(c, nd(c, b)->b)->p > 0) b = nd(c, b)->a;
        if (!any_letter(c, f) ? (s = lm_sgn(c, f)) == 1 || s == -1 : k && (cmp(c, b, k) == 0 || td_never0(c, b)))
            continue;
        *t = f, n++;
    }
    return n;
}

/* SIN(u) and COS(u) of one u (past td_core), which are never 0 together */
static bool td_pair(ctx *c, ref p, ref e, ref k)
{
    ref a, b;
    if (!p || td_core(c, p, k, &a) != 1 || td_core(c, e, k, &b) != 1 || nd(c, a)->kind != K_FN ||
        nd(c, b)->kind != K_FN)
        return false;
    return ((nd(c, a)->id == F_SIN && nd(c, b)->id == F_COS) || (nd(c, a)->id == F_COS && nd(c, b)->id == F_SIN)) &&
           cmp(c, nd(c, a)->a, nd(c, b)->a) == 0;
}

/* whether g (holding var) is 0 for every var near the point for no value of the letters (k given: none with k ≠ 0):
   g or one of its first derivatives there never 0 by td_core, or two in a row by td_pair; at ∞, g's limit ±∞ or a
   nonzero number, with no row */
static __attribute__((noinline)) bool td_nz(ctx *c, ref g, lwalk *L, ref a, ref k)
{
    size_t mark = c->used;
    ref t;
    bool nz = false;
    if (!a) {
        lwalk M = *L;
        lv r;
        M.steps = 0, M.C.n = 0;
        r = lm_walk(c, g, &M);
        if (c->st != CASIM_OK || M.C.n) nz = false;                 /* a row: some letter's value differs */
        else if (r.k == L_FIN && !any_letter(c, r.v)) {
            int s = lm_sgn(c, r.v);
            nz = s == 1 || s == -1;
        } else nz = r.k == L_PINF || r.k == L_NINF;
    } else
        for (int m = 0, p = 0; m <= TD_ORDERS && !nz && c->st == CASIM_OK; m++) {
            ref e;
            if (m) g = ib_deriv(c, g);
            e = ib_at(c, g, L->var, a);
            if (c->st != CASIM_OK) break;
            nz = td_core(c, e, k, &t) == 0 || td_pair(c, p, e, k);
            p = e;
        }
    if (c->st != CASIM_NO_ROOM) c->st = CASIM_OK;
    td_drop(c, mark);
    return nz;
}

/* the letters' k whose 0 leaves r without var: a product's factor in letters, the one k of every term or factor
   holding var, a function's argument's, a power's base's or its exponent in letters. 0 r has no var, 1 *k, 2 none */
static int td_kill(ctx *c, ref r, int var, ref *k)
{
    const node *x = nd(c, r);
    ref t = 0, u;
    int s = 2;
    if (!contains(c, r, var)) return 0;
    if (!enter(c)) return 2;
    if (x->kind == K_FN) s = td_kill(c, x->a, var, k);
    else if (x->kind == K_POW && !contains(c, x->b, var)) {
        s = td_kill(c, x->a, var, k);
        if (s != 1 && any_letter(c, x->b)) *k = x->b, s = 1;           /* a^0 is 1 */
    } else if (x->kind == K_POW) s = contains(c, x->a, var) ? 2 : td_kill(c, x->b, var, k);
    else if (x->kind == K_MUL || x->kind == K_ADD) {
        for (int i = 0; x->kind == K_MUL && i < x->n && s == 2; i++)
            if (!contains(c, list(c, x->a)[i], var) && any_letter(c, list(c, x->a)[i])) *k = list(c, x->a)[i], s = 1;
        for (int i = 0; i < x->n && s == 2; i++) {
            int si = td_kill(c, list(c, x->a)[i], var, &u);
            if (si == 2 || (si == 1 && t && cmp(c, t, u) != 0)) break;
            if (si == 1) t = u;
            if (i == x->n - 1 && t) *k = t, s = 1;
        }
    }
    c->depth--;
    return s;
}

static inline __attribute__((always_inline)) bool td_lin(ctx *c, ref e, int *L, rat *a, rat *b, int *m);

/* g with k = 0 (k a letter, its power, or linear in one letter), canonical; 0 where that isn't made. Its own frame,
   so td_degen's doesn't move */
static __attribute__((noinline)) ref td_at0(ctx *c, ref g, ref k)
{
    int L, m = 1;
    rat a, b, t;
    if (nd(c, k)->kind == K_POW && is_num(c, nd(c, k)->b) && val(c, nd(c, k)->b)->p > 0) k = nd(c, k)->a;
    if (nd(c, k)->kind == K_VAR && nd(c, k)->id < 26) return ib_at(c, g, nd(c, k)->id, small(c, C_0));
    if (!td_lin(c, k, &L, &a, &b, &m) || m != 1 || !rat_mul(&t, &(rat){-b.p, b.q}, &(rat){a.p < 0 ? -a.q : a.q,
                                                                                       a.p < 0 ? -a.p : a.p}))
        return 0;
    return ib_at(c, g, L, num(c, &t));
}

/* whether r is var times parts without it */
static bool td_linear(ctx *c, ref r, int var)
{
    const node *x = nd(c, r);
    int n = 0;
    if (x->kind == K_VAR) return x->id == var;
    for (int i = 0; x->kind == K_MUL && i < x->n; i++) {
        ref f = list(c, x->a)[i];
        if (contains(c, f, var) && (nd(c, f)->kind != K_VAR || ++n > 1)) return false;
    }
    return x->kind == K_MUL && n == 1;
}

/* whether a÷b is a nonzero number */
static bool td_prop(ctx *c, ref a, ref b)
{
    ref t;
    return cmp(c, a, b) == 0 || td_core(c, ib_canon(c, mul2(c, a, power(c, b, small(c, C_M1)))), 0, &t) == 0;
}

/* the one form a×var+b (a and b without var; another a nonzero number times it) that every var in r sits in: 0 r has
   no var, 1 *f, 2 none */
static int td_form(ctx *c, ref r, int var, ref *f)
{
    const node *x = nd(c, r);
    ref t = 0, u;
    int s = 1, lin = 1;
    if (!contains(c, r, var)) return 0;
    if (td_linear(c, r, var)) return *f = r, 1;
    if (!enter(c)) return 2;
    for (int i = 0; x->kind == K_ADD && i < x->n; i++)
        if (contains(c, list(c, x->a)[i], var) && !td_linear(c, list(c, x->a)[i], var)) lin = 0;
    if (x->kind == K_ADD && lin) *f = r, t = r;
    else if (x->kind == K_FN) s = td_form(c, x->a, var, &t);
    else if (x->kind == K_POW || x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < (x->kind == K_POW ? 2 : x->n) && s != 2; i++) {
            ref o = x->kind == K_POW ? (i ? x->b : x->a) : list(c, x->a)[i];
            int si = td_form(c, o, var, &u);
            if (si == 2 || (si == 1 && t && !td_prop(c, t, u))) s = 2;
            else if (si == 1) t = u;
        }
    else s = 2;
    c->depth--;
    if (s == 1 && t) *f = t;
    return s == 1 && t ? 1 : 2;
}

/* CAS 035: a ≠ condition, g ≠ 0, holding var and another letter. No limit needs a point hole, but where g is 0 for
   every var near the point the text has no value there (SIN(K×X)÷SIN(K×X) at K = 0). 0 decided, with the row k≠0
   where k = 0 leaves g 0 (or isn't decided); 2 not decided. The walks come before td_nz's derivatives, which cost a
   nest the arena (SIN(SIN(Y×X)) took 4,016 B) */
static __attribute__((noinline)) int td_degen(ctx *c, ref g, lwalk *L)
{
    ref k = 0, f = 0, a = 0, b = 0, g0, t;
    size_t mark;
    bool ok = false;
    int s = td_kill(c, g, L->var, &k);
    if (c->st == CASIM_OK && td_form(c, g, L->var, &f) == 1) {
        b = ib_at(c, f, L->var, small(c, C_0)), a = ib_deriv(c, f);
        if (c->st == CASIM_OK && s != 1 && any_letter(c, a)) k = a, s = 1;     /* X×Y+X×Z: Y+Z = 0 leaves b */
    }
    if (c->st != CASIM_OK) return 2;
    if (s == 1) {
        bool row;
        mark = c->used;
        g0 = td_at0(c, g, k);
        row = c->st != CASIM_OK || !g0 || any_letter(c, g0) || lm_sgn(c, g0) == 0 || lm_sgn(c, g0) == 2;
        if (c->st == CASIM_NO_ROOM) return 2;
        c->st = CASIM_OK;
        td_drop(c, mark);
        if (row) td_note(c, L, k, '!');
    } else k = 0;
    /* k ≠ 0: g with var as (var-b)÷a, its form's inverse (a a nonzero number, or one times k), holding no other letter
       (and not 0), or never 0 by td_nz where the point goes; or g never 0 at the point by td_nz with k */
    mark = c->used;
    if (f && (td_core(c, a, 0, &t) == 0 || (k && td_prop(c, a, k)))) {
        g0 = ib_at(c, g, L->var, mul2(c, add2(c, leaf(c, K_VAR, L->var), ib_neg(c, b)), power(c, a, small(c, C_M1))));
        ok = c->st == CASIM_OK && !td_other(c, g0, L->var) && !is_k(c, g0, 0, 1);
        if (!ok && c->st == CASIM_OK && L->a) ok = td_nz(c, g0, L, ib_at(c, f, L->var, L->a), 0);
    }
    if (c->st != CASIM_NO_ROOM) c->st = CASIM_OK;
    if (!ok && c->st == CASIM_OK) ok = td_nz(c, g, L, L->a, k);
    if (c->st == CASIM_NO_ROOM) return 2;
    c->st = CASIM_OK;
    td_drop(c, mark);
    return ok ? 0 : 2;
}

static void td_limit_one(ctx *c, const tdc *Dp, lwalk *L, int inf, int *sidep, bool *failp, bool *unkp);
static bool lm_dead(ctx *c, const lwalk *L, int side);

/* every part of e without a letter has a sign casim knows (K×(SIN(1)^2+COS(1)^2-1) hasn't) */
static __attribute__((noinline)) bool lm_known(ctx *c, ref e)
{
    const node *x = nd(c, e);
    bool y = true;
    if (!any_letter(c, e)) return lm_sgn(c, e) != 2;
    if (!enter(c)) return false;
    if (x->kind == K_FN) y = lm_known(c, x->a);
    else if (x->kind == K_POW) y = lm_known(c, x->a) && lm_known(c, nd(c, e)->b);
    else if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < nd(c, e)->n && y; i++) y = lm_known(c, list(c, nd(c, e)->a)[i]);
    c->depth--;
    return y;
}

#define NEAR_NZ 3
#define NEAR_FULL 4                     /* lm_absnear only */

/* CAS 076: a canonical u beside L's point (at ±∞, L->a 0: on the way there, -∞ for a side of -1): its sign 1 or -1 on L's
   side, or on both; NEAR_NZ it isn't 0 there, its sign is a letter's or not one on both sides; 2 not known, as for a 0 that
   canon doesn't see. By u's value, or the first derivative that isn't 0, or its limit */
static __attribute__((noinline)) int lm_near(ctx *c, ref u, const lwalk *L)
{
    lwalk M = *L;
    ref v;
    lv r;
    int s = 0;
    M.lt = false, M.C.n = 0;
    if (!L->a) {
        if (L->side < 0) u = ib_at(c, u, L->var, neg(c, leaf(c, K_VAR, L->var)));
        M.side = 0;
    } else
        for (int m = 0; m <= LIM_STEPS && c->st == CASIM_OK; m++) {
            if (m) u = ib_deriv(c, u);
            if (c->st != CASIM_OK) return 2;
            if (!lm_at(c, u, &M, &v)) {
                if (m) return 2;
                break;
            }
            v = ib_canon(c, v);
            if (is_k(c, v, 0, 1)) {
                if (m == LIM_STEPS) return 2;
                continue;
            }
            if (any_letter(c, v)) return lm_known(c, v) ? NEAR_NZ : 2;
            s = lm_sgn(c, v);
            if (s == 0) return 2;
            return s == 2 || m % 2 == 0 || L->side > 0 ? s : L->side ? -s : NEAR_NZ;
        }
    for (int side = L->a && !L->side ? -1 : L->side, k = 0; k < (L->a && !L->side ? 2 : 1); k++, side = 1) {
        int t;
        M.steps = 0, M.side = L->a ? side : 0;
        if (c->st != CASIM_OK) return 2;
        r = lm_walk(c, u, &M);
        if (c->st != CASIM_OK || M.C.n) return 2;
        if (r.k == L_FIN && any_letter(c, r.v)) t = lm_known(c, r.v) ? NEAR_NZ : 2;
        else t = r.k == L_PINF ? 1 : r.k == L_NINF ? -1 : r.k == L_FIN ? lm_sgn(c, r.v) : 2;
        if (t == 0) t = L->a ? 2 : lm_sign_near(c, u, &M);
        if (t == 0 || t == 2) return 2;
        s = k && s != t ? NEAR_NZ : t;
    }
    return s;
}

/* a canonical u isn't 0 beside L's point: no factor, no power's base and no root's or ABS's argument is, or by lm_near */
static __attribute__((noinline)) bool lm_nonzero(ctx *c, ref u, const lwalk *L)
{
    const node *x = nd(c, u);
    size_t mark;
    bool y = false;
    if (!contains(c, u, L->var)) return any_letter(c, u) ? lm_known(c, u) : lm_sgn(c, u) == 1 || lm_sgn(c, u) == -1;
    if (!enter(c)) return false;
    if (x->kind == K_POW) y = lm_nonzero(c, x->a, L);
    else if (x->kind == K_FN && (x->id == F_ABS || x->id == F_SQRT)) y = lm_nonzero(c, x->a, L);
    else if (x->kind == K_MUL) {
        y = true;
        for (int i = 0; i < nd(c, u)->n && y; i++) y = lm_nonzero(c, list(c, nd(c, u)->a)[i], L);
    }
    y = y || td_never0(c, u);
    c->depth--;
    if (y || c->st != CASIM_OK) return y && c->st == CASIM_OK;
    mark = c->used;
    y = lm_near(c, u, L) != 2 && c->st == CASIM_OK;
    if (c->st != CASIM_OK) c->st = CASIM_OK, c->starved = false;
    td_drop(c, mark);
    return y;
}

/* CAS 076: the sign of ABS's typed argument u beside L's point: 1 or -1, 0 not known, NEAR_FULL no room to read it */
static __attribute__((noinline)) int lm_absnear(ctx *c, ref u, const lwalk *L)
{
    size_t mark = c->used;
    int s = 0;
    if (!raw_has_var(c, u, L->var)) return 0;
    u = ib_canon(c, u);
    if (c->st == CASIM_OK && !td_other(c, u, L->var)) s = lm_near(c, u, L);
    if (c->st != CASIM_OK) s = c->st == CASIM_NO_ROOM ? NEAR_FULL : 0, c->st = CASIM_OK, c->starved = false;
    td_drop(c, mark);
    return s == 1 || s == -1 || s == NEAR_FULL ? s : 0;
}

/* an ABS left in the typed tree r, var in it */
static __attribute__((noinline)) bool raw_abs(ctx *c, ref r, int var)
{
    bool y = false;
    if (!enter(c)) return true;
    while (!y && r && r != SPARE && nd(c, r)->kind >= K_NEG) {
        const node *x = nd(c, r);
        if (x->kind == K_RFN && x->id == F_ABS && raw_has_var(c, x->a, var)) y = true;
        else if (x->kind != K_NEG && x->kind != K_GROUP && x->kind != K_RFN) y = raw_abs(c, x->b, var);
        r = nd(c, r)->a;
    }
    c->depth--;
    return y;
}

/* CAS 076: 0^u with limit's var in u is 0 where u > 0 and has no value where u < 0 (td_canon's row). So each one whose u is
   shown not to be 0 beside L's point (lm_nonzero; 0^0 is 1, abacus #37502) reads as that 0 in the typed tree r: a divisor
   0^X is 0 and not a hole at single points, and (-2)^(0^X) is (-2)^0. And ABS(u) is u or -u beside the point (lm_absnear):
   X-ABS(X) is 0 near 1. The inner ones are read first, as (0^X)^X has one in its base, so one pass is enough. An
   ABS around one there was no room to read isn't tried: it would run out again, each time at the full cost. Bit 1: one was
   found; bit 2: no room for an ABS */
static __attribute__((noinline)) int lm_zpass(ctx *c, ref r, const lwalk *L)
{
    int var = L->var, n = 0, f = 0;
    if (!enter(c)) return f;
    for (ref q = r; q && q != SPARE && nd(c, q)->kind >= K_NEG; q = nd(c, q)->a) n++;
    while (n-- > 0 && c->st == CASIM_OK) {                /* from the lowest up, and no recursion the depth guard misses */
        ref q = r, b;
        for (int i = 0; i < n; i++) q = nd(c, q)->a;
        b = nd(c, q)->kind == K_NEG || nd(c, q)->kind == K_GROUP || nd(c, q)->kind == K_RFN ? 0 : nd(c, q)->b;
        if (b) f |= lm_zpass(c, b, L);
        if (c->st == CASIM_OK && !(f & 2) && nd(c, q)->kind == K_RFN && nd(c, q)->id == F_ABS) {
            int s = lm_absnear(c, nd(c, q)->a, L);
            if (s == NEAR_FULL) f |= 2;
            else if (s) nd(c, q)->kind = s > 0 ? K_GROUP : K_NEG, f |= 1;
        }
        if (c->st == CASIM_OK && nd(c, q)->kind == K_BPOW && raw_has_var(c, b, var)) {
            size_t mark = c->used;
            bool z = is_k(c, ib_canon(c, nd(c, q)->a), 0, 1);
            if (z && c->st == CASIM_OK) b = ib_canon(c, b), z = c->st == CASIM_OK && contains(c, b, var) && lm_nonzero(c, b, L);
            if (c->st == CASIM_OK) td_drop(c, mark);
            if (z && c->st == CASIM_OK) {
                ref k = small(c, C_0);
                nd(c, q)->kind = K_GROUP, nd(c, q)->a = k, f |= 1;
            }
        }
    }
    c->depth--;
    return c->st == CASIM_OK ? f : 0;
}

static __attribute__((noinline)) void lm_zside(ctx *c, ref r, const lwalk *L, int side)
{
    lwalk M = *L;
    M.side = side;
    (void)lm_zpass(c, r, &M);
}

/* f, the typed tree raw's canon, again where the point tells an ABS's sign or a power of 0 */
static __attribute__((noinline)) ref lm_abspt(ctx *c, ref raw, ref f, const lwalk *L)
{
    return c->st == CASIM_OK && L->a && (lm_zpass(c, raw, L) & 1) ? canon(c, raw) : f;
}

/* an ABS with var is left in the typed tree raw: it may be u on one side of the point and -u on the other */
static bool lm_sided(ctx *c, ref raw, const lwalk *L)
{
    return c->st == CASIM_OK && strstr(c->s, "ABS(") && raw_abs(c, raw, L->var);
}

/* f for a two-sided limit's walk on side: where lm_sided, the text is read again for each */
static __attribute__((noinline)) ref lm_fside(ctx *c, ref raw, ref f, const lwalk *L, int side)
{
    if (!lm_sided(c, raw, L)) return f;
    raw = parse(c);
    lm_zside(c, raw, L, side);
    return c->st == CASIM_OK ? canon(c, raw) : f;
}

/* f's canon before the point is read: for a finite one ABS and the powers of 0 wait for lm_abspt */
static __attribute__((noinline)) ref lm_first(ctx *c, ref raw, const lwalk *L, int inf)
{
    if (inf) lm_zside(c, raw, L, inf);
    return canon(c, raw);
}

/* a power of 0 with var in its exponent left in the typed tree r: 0 or 1, not told (lm_zpass) */
static __attribute__((noinline)) bool raw_zpow(ctx *c, ref r, int var)
{
    bool y = false;
    if (!enter(c)) return true;
    while (!y && r && r != SPARE && nd(c, r)->kind >= K_NEG) {
        const node *x = nd(c, r);
        if (x->kind != K_NEG && x->kind != K_GROUP && x->kind != K_RFN) y = raw_zpow(c, x->b, var);
        if (!y && nd(c, r)->kind == K_BPOW && raw_has_var(c, nd(c, r)->b, var)) {
            size_t mark = c->used;
            y = is_k(c, ib_canon(c, nd(c, r)->a), 0, 1) && contains(c, ib_canon(c, nd(c, r)->b), var);
            if (c->st != CASIM_OK) y = true;
            else td_drop(c, mark);
        }
        r = nd(c, r)->a;
    }
    c->depth--;
    return y;
}

/* a canonical e is one formula in var on the whole line, so a slope at 1 tells of ∞ too: no root, no ABS, no inverse function
   (SQRT((X-3)^2)-X is 3-2×X and then -3), and LN and LOG only of a+b×var, as EXP(LN((X-3)^2)÷2) is that root again */
static __attribute__((noinline)) bool lm_onepiece(ctx *c, ref e, int var)
{
    const node *x = nd(c, e);
    bool y = false;
    if (!contains(c, e, var)) return true;
    if (!enter(c)) return false;
    if (x->kind == K_VAR) y = true;
    else if (x->kind == K_FN && (x->id == F_LN || x->id == F_LOG)) y = !contains(c, ib_deriv(c, x->a), var);
    else if (x->kind == K_FN)
        y = (1u << x->id) & (1u << F_EXP | 1u << F_ALOG | 1u << F_SIN | 1u << F_COS | 1u << F_TAN | 1u << F_SINH | 1u << F_COSH |
                             1u << F_TANH) && lm_onepiece(c, x->a, var);
    else if (x->kind == K_POW)
        y = contains(c, x->a, var) ? is_num(c, x->b) && val(c, x->b)->q == 1 && lm_onepiece(c, x->a, var) : lm_onepiece(c, x->b, var);
    else if (x->kind == K_MUL || x->kind == K_ADD) {
        y = true;
        for (int i = 0; i < nd(c, e)->n && y; i++) y = lm_onepiece(c, list(c, nd(c, e)->a)[i], var);
    }
    c->depth--;
    return y && c->st == CASIM_OK;
}

/* CAS 076: the typed exponent e is shown to change beside L's point, or on the way to ±∞ (at 1 or 2, where lm_onepiece), so
   u^e with u < 0 has no real value on a whole side: (-2)^(SIN(X)^2+COS(X)^2) is -2 */
static __attribute__((noinline)) bool lm_varies(ctx *c, ref e, const lwalk *L, int inf)
{
    size_t mark = c->used;
    lwalk M = *L;
    bool y = false, one;
    M.side = inf ? inf : L->side;
    e = ib_canon(c, e);
    if (c->st == CASIM_OK && !contains(c, e, L->var)) return true;      /* td_pow has read it */
    one = c->st == CASIM_OK && inf && lm_onepiece(c, e, L->var);
    if (c->st == CASIM_OK) e = ib_deriv(c, e);
    if (c->st == CASIM_OK) y = lm_nonzero(c, e, &M);
    for (int k = C_1; !y && one && k <= C_2 && c->st == CASIM_OK; k++) M.a = small(c, k), y = lm_nonzero(c, e, &M);
    if (c->st != CASIM_OK) c->st = CASIM_OK, c->starved = false, y = false;
    td_drop(c, mark);
    return y;
}

/* the power of raw entry r has its base (D's condition, > 0) below 0 on a side, and its exponent isn't shown to change: not
   decided */
static __attribute__((noinline)) bool td_unsure(ctx *c, ref e, const tdc *D, const lwalk *L, int inf)
{
    lwalk M = *L;
    size_t mark = c->used;
    int s;
    if (!D->n || D->k[0] != '>' || td_other(c, D->u[0], L->var) || !raw_has_var(c, e, L->var)) return false;
    if (inf) M.side = inf;
    s = lm_near(c, D->u[0], &M);
    if (c->st != CASIM_OK) c->st = CASIM_OK, c->starved = false, s = 2;
    td_drop(c, mark);
    return (s == -1 || s == NEAR_NZ) && !lm_varies(c, e, L, inf);
}

/* CAS 035: limit's typed check, before the walk: c->st UNDEFINED where a side asked has no real value,
   UNDECIDED where that isn't decided, a letter's condition noted; the side to take (the domain convention) */
static __attribute__((noinline)) int td_limit(ctx *c, lwalk *L, int inf, int side)
{
    ref raw = parse(c);                                 /* the text again, as typed: canon took its place */
    tdset T;
    tdc D;
    bool fail = false, unk = false;
    if (!td_raw(c, raw, &T, -1)) return side;
    lm_zside(c, raw, L, inf ? inf : side);
    for (int r = 0; r < T.n && c->st == CASIM_OK; r++) {
        size_t mark = c->used;
        int notes = L->C.n;
        if (!td_entry(c, &T, r, &D, L->var)) return side;
        if (T.k[r] == 'p' && td_unsure(c, T.e[r], &D, L, inf)) unk = true;
        else td_limit_one(c, &D, L, inf, &side, &fail, &unk);
        if (c->st == CASIM_OK && L->C.n == notes) td_drop(c, mark);   /* nothing points into it */
    }
    if (c->st == CASIM_OK && !fail && !unk) unk = raw_zpow(c, raw, L->var);
    if (c->st == CASIM_OK && (fail || unk)) c->st = fail ? CASIM_UNDEFINED : CASIM_UNDECIDED;
    return side;
}

/* CAS 076: no value on side (-1 or 1) of a, as canon sees it: a divisor that is 0 there (1÷(X-ABS(X)) above 0) */
static __attribute__((noinline)) bool lm_dead(ctx *c, const lwalk *L, int side)
{
    size_t mark = c->used;
    ref raw;
    bool dead;
    if (c->st != CASIM_OK) return false;
    raw = parse(c);
    lm_zside(c, raw, L, side);
    if (c->st == CASIM_OK) (void)canon(c, raw);
    dead = c->st == CASIM_UNDEFINED;
    if (c->st != CASIM_OK) c->st = CASIM_OK, c->starved = false;
    td_drop(c, mark);
    return dead;
}

/* CAS 076: td_limit, a two-sided one of a text with ABS side by side, as ABS(u) is u on one and may be -u on the other */
static __attribute__((noinline)) void td_sides(ctx *c, lwalk *L, int inf, int side)
{
    casim_status up;
    if (side || !L->a || !strstr(c->s, "ABS(")) {
        (void)td_limit(c, L, inf, side);
        return;
    }
    (void)td_limit(c, L, inf, 1);
    up = c->st;
    if (up == CASIM_UNDECIDED) c->st = CASIM_OK;
    if (c->st == CASIM_OK) (void)td_limit(c, L, inf, -1);
    if (c->st == CASIM_OK) c->st = up;
}

/* CAS 076: the typed text has a value at a, but none on either side of it ((-X^2)^(5÷2) at 0; 0^(X^2)÷0^(X^2), 1÷1 at 0 alone):
   no series. A side that isn't decided, or out of room, shows nothing; c->st stays */
static __attribute__((noinline)) bool taylor_alone(ctx *c, int var, ref a)
{
    casim_status was = c->st;
    bool none = true;
    for (int side = -1; side < 2 && none; side += 2) {
        size_t mark = c->used;
        lwalk L = {var, side, a, 0, false, {{0}, {0}, false, 0}};
        c->st = CASIM_OK;
        none = lm_dead(c, &L, side);
        if (!none) (void)td_limit(c, &L, 0, side), none = c->st == CASIM_UNDEFINED;
        c->st = CASIM_OK;
        taylor_drop(c, mark);
    }
    c->st = was;
    return none;
}

/* CAS 076: the letters' conditions for a value beside a ((K×X^2)^(5÷2) at 0: K > 0), into C. One side is enough for a series,
   so only what both sides need, or the one side that has values */
static __attribute__((noinline)) void taylor_rows(ctx *c, cdset *C, int var, ref a)
{
    cdset S[2];
    int ok[2];
    for (int j = 0; j < 2; j++) {
        lwalk L = {var, j ? 1 : -1, a, 0, true, {{0}, {0}, false, 0}};
        (void)td_limit(c, &L, 0, L.side);
        ok[j] = c->st == CASIM_OK ? 1 : c->st == CASIM_UNDEFINED ? 0 : -1;
        c->st = CASIM_OK, S[j] = L.C;
        if (ok[j] < 0) return;                          /* a side not decided shows nothing */
    }
    for (int i = 0, j = !ok[0]; i < S[j].n; i++) {
        bool both = !ok[!j];
        for (int k = 0; k < S[!j].n && !both; k++) both = S[!j].op[k] == S[j].op[i] && cmp(c, S[!j].e[k], S[j].e[i]) == 0;
        if (both) cd_note(c, C, S[j].e[i], S[j].op[i], var);
    }
}

/* one raw entry's conditions (D), for td_limit */
static __attribute__((noinline)) void td_limit_one(ctx *c, const tdc *Dp, lwalk *L, int inf, int *sidep, bool *failp,
                                                   bool *unkp)
{
    tdc D = *Dp;
    int side = *sidep;
    bool fail = false, unk = false;
    for (int i = 0; i < D.n && c->st == CASIM_OK; i++) {
        ref u = D.u[i], g;
        char k = D.k[i];
        bool v = contains(c, u, L->var), o = td_other(c, u, L->var);
        int bad = 0, sides = L->a && !side ? 2 : 1;
        if (!v && !o) {
            int s = td_const(c, u, k);
            if (s == 1) fail = true;
            else if (s == 2) unk = true;
            continue;
        }
        if (!v) {
            td_note(c, L, u, k);
            continue;
        }
        if ((k == '!' || k == 'n' || k == 't') && !o) continue;     /* a point hole: no limit needs the point */
        g = o ? td_g023(c, u, k) : td_g(c, u, k);           /* its row is ABS(K)<1, not -ABS(K)+1>0 */
        if (inf < 0 && c->st == CASIM_OK) g = ib_at(c, g, L->var, ib_neg(c, leaf(c, K_VAR, L->var)));
        if (c->st != CASIM_OK) { *sidep = side; return; }
        if (k == '!' || k == 'n' || k == 't') {
            if (td_degen(c, g, L) == 2 && c->st == CASIM_OK) unk = true;
            continue;
        }
        if (o) {
            int s = td_mixed(c, g, L, side, k);
            if (s == 1) fail = true;
            else if (s == 2) unk = true;
            continue;
        }
        for (int j = 0; j < sides && c->st == CASIM_OK; j++) {
            size_t mark = c->used;
            lwalk M = *L;
            lv r;
            int s;
            M.side = sides == 2 ? (j ? -1 : 1) : side, M.steps = 0, M.lt = false, M.C.n = 0;
            r = lm_walk(c, g, &M);
            s = c->st != CASIM_OK ? 2 : r.k == L_PINF ? 1 : r.k == L_NINF ? -1 : r.k == L_FIN ? lm_sgn(c, r.v) : 2;
            if (s == 0 && c->st == CASIM_OK) s = lm_sign_near(c, g, &M);
            if (c->st == CASIM_NO_ROOM) { *sidep = side; return; }
            c->st = CASIM_OK;
            td_drop(c, mark);
            if (s == 2) {
                unk = true;
                break;
            }
            if (!td_ok(k, s)) bad |= 1 << j;
        }
        if (!bad) continue;
        if (sides == 1 || bad == 3 || TD_EDGE_STRICT) {
            c->st = CASIM_UNDEFINED;
            { *sidep = side; return; }
        }
        side = bad == 1 ? -1 : 1;                           /* the side with values */
    }
    *sidep = side, *failp = *failp || fail, *unkp = *unkp || unk;
}

static __attribute__((noinline)) casim_status do_limit(const char *eqn, int var, const char *point, int side, int angle,
                                                       char *out, size_t cap, void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref f = SPARE, raw = SPARE;
    abn av;
    lv r;
    lwalk L = {var, side, 0, 0, false, {{0}, {0}, false, 0}};
    size_t ocap = cap < SLOT ? cap : SLOT, base;
    int chars = 0, inf = 0;
    out_t w = {out, ocap, 0, false};
    if (cap) out[0] = '\0';
    if (!eqn || !point || side < -1 || side > 1) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    if (!strcmp(point, "\xe2\x88\x9e")) inf = 1;
    if (!strcmp(point, "-\xe2\x88\x9e")) inf = -1;
    if (inf && side) return CASIM_BAD_ARG;              /* rule 2: the side of ∞ is implied */
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.var = var;                        /* the names derive refuses are refused (not opaque): L'Hôpital derives */
    c.sub_var = -1;
    if (c.st == CASIM_OK) f = parse(&c);
    if (c.st == CASIM_OK && nd(&c, f)->kind == K_REQ) return CASIM_BAD_ARG;      /* an equation */
    if (c.st == CASIM_OK) L.lt = raw_letter(&c, f, var), raw = f, f = lm_first(&c, f, &L, inf);      /* CAS 023: rows only with a letter */
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    if (inf < 0) {                                      /* -∞: +∞ of f(-X) */
        f = ib_at(&c, f, var, neg(&c, leaf(&c, K_VAR, var)));
    }
    if (!inf) {
        for (const char *p = eqn; *p; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
        L.a = read_bound(&c, point, chars + 1, &av);
        c.s = eqn;
        if (c.st == CASIM_UNDEFINED) c.st = CASIM_BAD_ARG;     /* a point with no value (1÷0): UNDEFINED is "no limit" */
        f = lm_abspt(&c, raw, f, &L);
    }
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    base = c.used;
#if TD_EDGE_STRICT
    if (c.st == CASIM_OK) td_sides(&c, &L, inf, side);                        /* CAS 035: the typed text's domain */
#else
    if (c.st == CASIM_OK) L.side = side = td_limit(&c, &L, inf, side);        /* the domain convention: a side */
#endif
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    if (L.a && !side) {
        /* both sides: f's value where it has one, else each one-sided limit, which must agree */
        ref v;
        if (!lm_sided(&c, raw, &L) && lm_at(&c, f, &L, &v)) r = lm(L_FIN, v);
        else {
            lv up, dn;
            size_t mark = c.used;
            L.side = 1, up = lm_walk(&c, lm_fside(&c, raw, f, &L, 1), &L);
            if (L.C.n) (void)0;                     /* CAS 023: the + side's conditions keep its arena (they point into it) */
            else if (up.k == L_FIN) up.v = compact(&c, mark, up.v);     /* CAS 016: the - side gets the arena back */
            else if (c.st == CASIM_OK) taylor_drop(&c, mark);
            L.side = -1, L.steps = 0, dn = lm_walk(&c, lm_fside(&c, raw, f, &L, -1), &L);
            if (up.k == L_UND || dn.k == L_UND) r = lm(L_UND, 0);
            else if (up.k == L_NONE || dn.k == L_NONE || up.k == L_OSC || dn.k == L_OSC) r = lm(L_NONE, 0);
            else if (up.k != dn.k) r = lm(L_NONE, 0);
            else if (up.k == L_FIN && cmp(&c, canon(&c, up.v), canon(&c, dn.v)) != 0) {
                /* CAS 022 rule 3: letter-free sides whose forms differ are one value when their difference is 0 by
                   form or as numbers, undecided when its sign is; with a letter, no limit as before (#9413) */
                int sd = any_letter(&c, up.v) || any_letter(&c, dn.v) ? 1
                       : lm_sgn(&c, canon(&c, add2(&c, up.v, ib_neg(&c, dn.v))));
                if (sd == 1 && (any_letter(&c, up.v) || any_letter(&c, dn.v)))
                    lm_note(&c, &L, add2(&c, up.v, ib_neg(&c, dn.v)), '!');   /* CAS 023 site 4: the sides apart */
                r = sd == 0 ? up : sd == 2 ? lm(L_UND, 0) : lm(L_NONE, 0);
            } else r = up;
        }
    } else r = lm_walk(&c, f, &L);
    if (CASIM_SER == 2 && c.st == CASIM_OK) r = lm(L_UND, 0);       /* the tests' build: the series route alone */
    if (CASIM_SER && ocap && (c.st == CASIM_NO_ROOM || (c.st == CASIM_OK && r.k == L_UND))) {
        casim_status was = c.st;        /* CAS 021 rule 1: the series route, only where the walk refused */
        c.st = CASIM_OK;
        taylor_drop(&c, base);
        L.C.n = 0;                      /* CAS 023: the walk's conditions went with it */
        r = limit_ser(&c, f, L.a, side, inf);
        if (c.st != CASIM_OK || r.k == L_UND) c.st = was, r = lm(L_UND, 0);
        else td_sides(&c, &L, inf, side);               /* CAS 035: the typed text's rows went with the walk's arena */
    }
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    if (L.lt && r.k != L_UND) {
        /* CAS 023 site 6, the answer's own conditions, and site 7, f's constant factors' (1÷K in SIN(K×X)÷(K×X)):
           the series route divides by them without a note (the walk's went with its arena), and its answer may
           cancel them (2÷3 for 1÷X^2-1÷SIN(X)^2+SIN(K×X)÷(K×X) in the calculator's arena) */
        cdwalk W = {&L.C, var, 0, false};
        if (r.k == L_FIN) cd_walk(&c, canon(&c, r.v), &W);
        cd_walk(&c, f, &W);
    }
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
    if (L.C.n && r.k != L_UND) {
        /* CAS 023: the answer and its rows (rule 1); no limit is UNDEFINED with the rows in out (ruled #9493, Q1) */
        if (ocap == 0) return CASIM_TOO_LONG;
        bool val_ = r.k == L_FIN || r.k == L_PINF || r.k == L_NINF;
        if (r.k == L_FIN) print(&c, &w, canon(&c, r.v));
        else if (val_) puts_(&w, r.k == L_PINF ? "\xe2\x88\x9e" : "-\xe2\x88\x9e");
        cd_print(&c, &w, &L.C, val_);
        if (c.st == CASIM_OK && w.full) c.st = CASIM_TOO_LONG;
        if (c.st != CASIM_OK) return out[0] = '\0', c.st;
        out[w.n] = '\0';
        return val_ ? CASIM_OK : CASIM_UNDEFINED;
    }
    if (r.k == L_FIN) return finish(&c, canon(&c, r.v), out, ocap);
    if (r.k == L_PINF || r.k == L_NINF) {
        puts_(&w, r.k == L_PINF ? "\xe2\x88\x9e" : "-\xe2\x88\x9e");
        if (!w.full) return CASIM_OK;
        if (ocap) out[0] = '\0';
        return CASIM_TOO_LONG;
    }
    return r.k == L_UND ? CASIM_UNDECIDED : CASIM_UNDEFINED;
}

static casim_status limit_(const char *eqn, int var, const char *point, const char *side, int model, int angle, char *out,
                           size_t cap, void *arena, size_t arena_cap)
{
    int s;
    if (cap) out[0] = '\0';
    if (!model_ok(model) || !side) return CASIM_BAD_ARG;
    s = !strcmp(side, "+") ? 1 : !strcmp(side, "-") ? -1 : !*side ? 0 : 2;
    if (s == 2) return CASIM_BAD_ARG;
    return do_limit(eqn, var, point, s, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
}

casim_status casim_limit(const char *eqn, int var, const char *point, const char *side, int model, int angle, char *out,
                         size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(limit_(eqn, var, point, side, model, angle, out, cap, arena, arena_cap), out, cap);
}

/* ---- sums (unit CAS 018, work/018-sums.md) ----
   Σ f for var = lo..hi. Integer bounds at most 64 terms apart are summed term by term (rule 7). Otherwise, terms
   coef × var^j × B^var by an antidifference, checked exactly (rule 4), and the rest through partfrac, as text, then
   telescoped (rule 5); to ∞, group by group (rule 8). Each term of the closed form then loses the monomial it shares
   with its denominator, before the rows (CAS 031, sm_cancel). */

#define SM_DEG 12                       /* var's highest power in a group */
#define SM_TERMS 6                      /* rational terms, each through partfrac */
#define SM_SHIFT 12                     /* fractions in one telescoping class, and their widest shift */
#define SM_DIRECT 64                    /* rule 7's most terms */

/* tests/smcheck_check.c spoils F before its check (no input reaches the check as built: the antidifference is exact) */
#ifndef CASIM_SM_PLANT
#define CASIM_SM_PLANT(c, F) (F)
#endif

typedef struct {
    ref B;                              /* the ratio; 0 for a polynomial */
    ref q[SM_DEG + 1];                  /* q(var)'s coefficients, free of var */
    int d;
    unsigned rowl;                      /* CAS 024: B's letters a term from lo divides by, whose L≠0 rows stand;
                                           CAS 027: bits 26-30 the shift (two's complement), bit 31 a factor of
                                           sm_atom's */
} smgroup;

typedef struct {
    const char *eqn;
    int var;
    bool inf, ilo, ihi;                 /* hi is ∞; a bound is an integer */
    int64_t a, b;                       /* ... its value */
    ref raw, f, e, lo, hi;              /* the typed summand, its canonical form, expanded (q(k)×B^k: the terms
                                           split), the bounds (hi 0 at ∞) */
} smsum;

static ref sm_int(ctx *c, int64_t k)
{
    rat r = {k, 1};
    return num(c, &r);
}

/* whether r holds a literal (a number past 2^62, kept as its text: an offset into the text it was read from) */
static bool sm_lit(ctx *c, ref r)
{
    const node *x = nd(c, r);
    bool h = x->kind == K_LIT;
    if (h || !enter(c)) return true;
    if (x->kind == K_FN || x->kind == K_POW || x->kind == K_OFN)
        h = sm_lit(c, x->a) || ((x->kind == K_POW || (x->kind == K_OFN && nd(c, r)->b)) && sm_lit(c, nd(c, r)->b));
    else if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < x->n && !h; i++) h = sm_lit(c, list(c, nd(c, r)->a)[i]);
    c->depth--;
    return h;
}

/* rule 2: a bound, read as defint reads its bounds but free only of var; a constant one a whole number */
static ref sm_bound(ctx *c, const char *t, int at, int var, bool *whole, int64_t *v)
{
    ref r;
    bool letter = false;
    c->s2 = t, c->s = t, c->no_eq = true;
    r = parse(c);
    if (c->st == CASIM_SYNTAX) c->errpos += at;
    if (c->st == CASIM_OK) r = ib_canon(c, r);
    if (c->st == CASIM_UNDEFINED) c->st = CASIM_BAD_ARG;               /* a bound with no value (1÷0) */
    if (c->st != CASIM_OK) return SPARE;
    for (int l = 0; l < 26; l++) letter = letter || contains(c, r, l);
    *whole = is_num(c, r) && val(c, r)->q == 1;
    if (*whole) *v = val(c, r)->p;
    /* var, 1.5, π; a number past 2^62, whose text the next bound's would replace */
    if (contains(c, r, var) || (!letter && !*whole) || sm_lit(c, r)) c->st = CASIM_BAD_ARG;
    return c->st == CASIM_OK ? r : SPARE;
}

/* the request read: the summand typed and canonical, then the bounds (a SYNTAX offset as if the call were eqn|lo|hi) */
static void sm_read(ctx *c, smsum *S, const char *eqn, const char *lo, const char *hi)
{
    int chars = 0;
    c->opaque = true, c->var = S->var, c->sub_var = -1;
    if (c->st == CASIM_OK) S->raw = parse(c);
    if (c->st == CASIM_OK && nd(c, S->raw)->kind == K_REQ) c->st = CASIM_BAD_ARG;   /* an equation */
    if (c->st == CASIM_OK) S->f = ib_canon(c, S->raw);
    if (c->st != CASIM_OK) return;
    for (const char *p = eqn; *p; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    S->lo = sm_bound(c, lo, chars + 1, S->var, &S->ilo, &S->a);
    for (const char *p = lo; *p && c->st == CASIM_OK; p++) chars += ((unsigned char)*p & 0xC0) != 0x80;
    if (!S->inf && c->st == CASIM_OK) S->hi = sm_bound(c, hi, chars + 2, S->var, &S->ihi, &S->b);
    c->s = eqn;
    if (c->st == CASIM_OK) S->e = expand_fully(c, S->f);
}

static bool sm_poly(ctx *c, ref t, int var, rat **lin);

/* CAS 029: whether b is the base of a power falling in var anywhere in t (canon's Y^(-K) for a typed ÷Y^K): the ratio
   then holds b at a negative power, so where b = 0 the answer has no value or its row b≠0 excludes it (abacus #10313) */
static __attribute__((noinline)) bool sm_fall(ctx *c, ref t, ref b, int var)
{
    const node *x = nd(c, t);
    bool h = false;
    rat *lin;
    if (!enter(c)) return false;
    if (x->kind == K_POW && cmp(c, x->a, b) == 0 && contains(c, x->b, var))
        h = sm_poly(c, nd(c, t)->b, var, &lin) && pdeg(lin) == 1 && lin[1].p < 0;
    else if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < nd(c, t)->n && !h; i++) h = sm_fall(c, list(c, nd(c, t)->a)[i], b, var);
    c->depth--;
    return h;
}

/* rule 3, CAS 029: ib_den, or b's power in t falls in var. A cancel to a rising power (X^(2×K)÷X^K, X^K in canon) and a
   divisor falling in var (X^K÷Y^(-K)) still refuse. Out of line: sm_keeps's frame (a call in its loop took it 80 -> 96) */
static __attribute__((noinline)) bool sm_held(ctx *c, ref t, ref b, int var)
{
    return ib_den(c, t, b) || (!contains(c, b, var) && sm_fall(c, t, b, var));
}

/* rule 3: ib_keeps, but a positive constant to a power is never 0 either (2^K, as EXP(K)) */
static bool sm_keeps(ctx *c, ref d, ref t, int var)
{
    ref dc = ib_inv(c, ib_canon(c, d));
    int n = nd(c, dc)->kind == K_MUL ? nd(c, dc)->n : 1;
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        ref f = nd(c, dc)->kind == K_MUL ? list(c, nd(c, dc)->a)[i] : dc, b = f;
        if (!contains(c, f, var)) continue;
        if (nd(c, f)->kind == K_POW) b = nd(c, f)->a;
        if (nd(c, b)->kind == K_FN && (nd(c, b)->id == F_EXP || nd(c, b)->id == F_ALOG)) continue;
        if (!contains(c, b, var) && const_sign(c, b) > 0) continue;
        if (!sm_held(c, t, b, var)) return false;
    }
    return c->st == CASIM_OK;
}

/* rule 3: ib_domain_kept without its constant-base rule ((-1)^K has a value at every whole K); its own copy, since a
   second call made gcc stop inlining ib_domain_kept (ib_typed_ok's frame moved 80 -> 64) */
static bool sm_domain(ctx *c, ref r, ref t, int var)
{
    const node *x = nd(c, r);
    if (x->kind == K_RFN && raw_has_var(c, x->a, var) && contains(c, ib_canon(c, x->a), var)) {
        x = nd(c, r);
        switch (x->id) {
        case F_LN: case F_LOG: case F_ASIN: case F_ACOS: case F_ATANH: case F_ACOSH: case F_TAN:
            return ib_holds(c, t, ib_canon(c, r), false);
        case F_SQRT: return ib_holds(c, t, ib_canon(c, x->a), true) || ib_holds(c, t, ib_canon(c, r), false);
        default: return true;
        }
    }
    x = nd(c, r);
    if (x->kind == K_BPOW && raw_has_var(c, x->a, var) && !raw_has_var(c, x->b, var) &&
        contains(c, ib_canon(c, nd(c, r)->a), var)) {
        ref e = ib_canon(c, nd(c, r)->b);
        if (nd(c, e)->kind != K_NUM || val(c, e)->q != 1) return ib_holds(c, t, ib_canon(c, nd(c, r)->a), true);
    }
    return c->st == CASIM_OK;
}

/* rule 3: CAS 017 rule 2 on the typed text (a hole canon lost), except that a constant base of 0 or less to a power of
   var keeps its value at a whole var: (-1)^K */
static bool sm_typed_ok(ctx *c, ref r, ref t, int var)
{
    const node *x = nd(c, r);
    bool ok = true;
    if (r == 0 || r == SPARE || !raw_has_var(c, r, var) || !enter(c)) return true;
    if (x->kind == K_BDIV) ok = sm_keeps(c, x->b, t, var);
    else if (x->kind == K_RFN && x->id == F_INV) ok = sm_keeps(c, x->a, t, var);
    else if (x->kind == K_BPOW && !raw_has_var(c, x->b, var)) {
        ref e = ib_canon(c, nd(c, r)->b);
        if (nd(c, e)->kind == K_NUM && val(c, e)->p < 0) ok = sm_keeps(c, nd(c, r)->a, t, var);
    }
    x = nd(c, r);
    if (ok) ok = sm_domain(c, r, t, var);
    x = nd(c, r);
    if (ok && (x->kind == K_RFN || x->kind == K_NEG || x->kind == K_GROUP)) ok = sm_typed_ok(c, x->a, t, var);
    else if (ok && x->kind >= K_BADD && x->kind <= K_BPOW)
        ok = sm_typed_ok(c, x->a, t, var) && sm_typed_ok(c, nd(c, r)->b, t, var);
    c->depth--;
    return ok && c->st == CASIM_OK;
}

/* t's polynomial in var (pw reads raw trees: printed and read back, as ib_whole does) */
static bool sm_poly(ctx *c, ref t, int var, rat **lin)
{
    const char *s0 = c->s;
    size_t top = c->top;
    char *buf = ib_print(c, t, IB_TEXT);
    bool ok;
    ref r;
    if (!buf && c->st == CASIM_NOT_INTEGRABLE) c->st = CASIM_NO_ROOM;     /* past IB_TEXT: integrate's word */
    if (!buf) return false;
    c->s = buf;
    r = parse(c);
    ok = c->st == CASIM_OK && poly_of(c, r, var, lin);
    c->s = s0, c->top = top;
    return ok;
}

/* whether B holds a letter A-Z (rule 4b: answered with its condition); i is not one, and is refused with it */
static bool sm_letter(ctx *c, ref B)
{
    bool h = false;
    for (int l = 0; l < 26; l++) h = h || contains(c, B, l);
    return h && !contains(c, B, 26);
}

/* rule 3: t as coef × var^j × B^var (*B 0 for none); false when it isn't that shape */
static bool sm_term(ctx *c, ref t, int var, ref *coef, int *j, ref *B)
{
    int n = nd(c, t)->kind == K_MUL ? nd(c, t)->n : 1;
    *coef = small(c, C_1), *j = 0, *B = 0;
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        ref f = nd(c, t)->kind == K_MUL ? list(c, nd(c, t)->a)[i] : t, base = 0, e, a, b, Bn;
        const node *y = nd(c, f);
        rat *lin;
        if (!contains(c, f, var)) {
            *coef = mul2(c, *coef, f);
            continue;
        }
        if (y->kind == K_VAR) {
            (*j)++;
            continue;
        }
        if (y->kind == K_POW && nd(c, y->a)->kind == K_VAR && is_num(c, y->b) && val(c, y->b)->q == 1 &&
            val(c, y->b)->p > 0 && val(c, y->b)->p <= SM_DEG) {
            *j += (int)val(c, y->b)->p;
            continue;
        }
        if (y->kind == K_POW && !contains(c, y->a, var)) base = y->a, e = y->b;
        else if (y->kind == K_FN && y->id == F_EXP) e = y->a;
        else if (y->kind == K_FN && y->id == F_ALOG) base = small(c, C_10), e = y->a;
        else if (y->kind == K_POW && is_num(c, y->b) && nd(c, y->a)->kind == K_FN &&
                 (nd(c, y->a)->id == F_EXP || nd(c, y->a)->id == F_ALOG)) {
            /* EXP(u)^n, ALOG(u)^n (1÷EXP(K)): EXP(n×u), 10^(n×u) */
            if (nd(c, y->a)->id == F_ALOG) base = small(c, C_10);
            e = mul2(c, nd(c, f)->b, nd(c, nd(c, f)->a)->a);
        } else return false;
        if (!sm_poly(c, e, var, &lin) || pdeg(lin) != 1) return false;
        /* a base that isn't a positive constant: a and b whole ((-2)^(K÷2) has no value at an odd K) */
        if (base && const_sign(c, base) <= 0 && (lin[1].q != 1 || lin[0].q != 1)) return false;
        /* 0^(K+1) isn't 0^1 × (0^1)^K at K = -1; a letter's rows (rule 4b) say where its formula holds */
        if (base && const_sign(c, base) == 0 && !sm_letter(c, base)) {
            /* CAS 023 rule 6 (abacus #9480): a real constant base whose sign isn't decided refuses here, not as partfrac's
               NO_ROOM; a number (0^(K+1)) and i^K are the shapes this rule names */
            if (!is_num(c, base) && !any_letter(c, base) && !contains(c, base, 26)) c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED;
            return false;
        }
        a = num(c, &lin[1]), b = num(c, &lin[0]);
        Bn = ib_canon(c, base ? power(c, base, a) : fn(c, F_EXP, a));
        *coef = mul2(c, *coef, base ? power(c, base, b) : fn(c, F_EXP, b));
        *B = *B ? ib_canon(c, mul2(c, *B, Bn)) : Bn;
    }
    *coef = ib_canon(c, *coef);
    if (*B && is_k(c, *B, 1, 1)) *B = 0;
    return *j <= SM_DEG && c->st == CASIM_OK;
}

static void sm_add(ctx *c, smgroup *G, int *ng, ref coef, int j, ref B)
{
    int gi;
    for (gi = 0; gi < *ng; gi++)
        if ((!G[gi].B && !B) || (G[gi].B && B && cmp(c, G[gi].B, B) == 0)) break;
    if (gi == *ng) {
        if (*ng == SM_GROUPS) {
            c->st = CASIM_NO_CLOSED_FORM;
            return;
        }
        G[gi].B = B, G[gi].d = 0, G[gi].rowl = 0;
        for (int q = 0; q <= SM_DEG; q++) G[gi].q[q] = small(c, C_0);
        (*ng)++;
    }
    G[gi].q[j] = add2(c, G[gi].q[j], coef);
    if (j > G[gi].d) G[gi].d = j;
}

static ref sm_den(ctx *c, ref t, int var);

/* a rational term into R: terms over one divisor are one term, through partfrac once (a typed n÷d is several terms once
   canon expands it: abacus #8460, 7 over one divisor were past SM_TERMS). Out of line: sm_split's frame */
static __attribute__((noinline)) void sm_put(ctx *c, ref *R, int *nr, ref t, int var)
{
    size_t mark = c->used;
    int k = 0;
    for (; k < *nr; k++) {                  /* both divisors' room given back once compared (abacus #8494: each */
        bool eq = cmp(c, sm_den(c, R[k], var), sm_den(c, t, var)) == 0;    /* left, 5 sums lost to NO_ROOM) */
        taylor_drop(c, mark);
        if (eq) break;
    }
    if (k < *nr) R[k] = ib_canon(c, add2(c, R[k], t));
    else if (*nr == SM_TERMS) c->st = CASIM_NO_CLOSED_FORM;
    else R[(*nr)++] = t;
}

/* the canonical summand's terms: polynomial-times-geometric ones into G, the rest into R (by tree) */
static void sm_split(ctx *c, ref f, int var, smgroup *G, int *ng, ref *R, int *nr)
{
    int n = nd(c, f)->kind == K_ADD ? nd(c, f)->n : 1;
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        ref t = nd(c, f)->kind == K_ADD ? list(c, nd(c, f)->a)[i] : f, coef, B;
        int j;
        if (sm_term(c, t, var, &coef, &j, &B)) sm_add(c, G, ng, coef, j, B);
        else if (c->st == CASIM_OK) sm_put(c, R, nr, t, var);
    }
}

/* rule 4: F with B×F(k+1) - F(k) = q(k) (B 1 when none), top down; SPARE when B - 1 is 0 */
static __attribute__((cold)) ref sm_anti(ctx *c, const smgroup *g, ref B, int var)
{
    ref F[SM_DEG + 2], x = leaf(c, K_VAR, var), acc = small(c, C_0);
    for (int i = 0; i <= SM_DEG + 1; i++) F[i] = small(c, C_0);
    if (!B) {
        for (int i = g->d; i >= 0; i--) {
            ref s = g->q[i];
            int64_t bin = i + 1;                                        /* C(i+1, i) */
            for (int j = i + 2; j <= g->d + 1; j++) {
                bin = bin * j / (j - i);                                /* C(j, i), each step whole */
                s = add2(c, s, ib_neg(c, mul2(c, sm_int(c, bin), F[j])));
            }
            F[i + 1] = ib_canon(c, mul2(c, s, power(c, sm_int(c, i + 1), small(c, C_M1))));
        }
    } else {
        ref den = ib_canon(c, add2(c, B, small(c, C_M1)));
        if (is_k(c, den, 0, 1)) return SPARE;
        for (int i = g->d; i >= 0; i--) {
            ref s = small(c, C_0);
            int64_t bin = 1;
            for (int j = i + 1; j <= g->d; j++) {
                bin = bin * j / (j - i);
                s = add2(c, s, mul2(c, sm_int(c, bin), F[j]));
            }
            s = add2(c, g->q[i], ib_neg(c, mul2(c, B, s)));
            F[i] = ib_canon(c, mul2(c, s, power(c, den, small(c, C_M1))));
        }
    }
    for (int i = 0; i <= SM_DEG + 1; i++)
        if (!is_k(c, F[i], 0, 1)) acc = add2(c, acc, mul2(c, F[i], power(c, x, sm_int(c, i))));
    return ib_canon(c, acc);
}

/* a rational term's divisor: its factors in var with a negative whole power, each as the positive power, canonical; a
   sum (sm_split's terms over one divisor, abacus #8460) by its first term */
static ref sm_den(ctx *c, ref t, int var)
{
    int n;
    ref de = small(c, C_1);
    if (nd(c, t)->kind == K_ADD) t = list(c, nd(c, t)->a)[0];
    n = nd(c, t)->kind == K_MUL ? nd(c, t)->n : 1;
    for (int i = 0; i < n; i++) {
        ref f = nd(c, t)->kind == K_MUL ? list(c, nd(c, t)->a)[i] : t;
        const node *y = nd(c, f);
        if (contains(c, f, var) && y->kind == K_POW && is_num(c, y->b) && val(c, y->b)->p < 0 && val(c, y->b)->q == 1) {
            rat e = *val(c, y->b);
            e.p = -e.p;
            de = mul2(c, de, power(c, y->a, num(c, &e)));
        }
    }
    return ib_canon(c, de);
}

/* rule 5: a rational term as one n÷d text for partfrac, its factors free of var left out (they multiply its answer:
   CAS 017 rule 1's constant factor); a sum of terms over one divisor as (Σ term×d)÷d; false when it doesn't fit */
static bool sm_frac(ctx *c, ref t, int var, char *buf, size_t cap)
{
    int n = nd(c, t)->kind == K_MUL ? nd(c, t)->n : 1;
    ref nu = small(c, C_1), de = sm_den(c, t, var);
    out_t w = {buf, cap, 0, false};
    if (nd(c, t)->kind == K_ADD) {
        nu = small(c, C_0);                                         /* each term × d: its d^-1 and d one base */
        for (int i = 0; i < nd(c, t)->n; i++) nu = add2(c, nu, ib_canon(c, mul2(c, list(c, nd(c, t)->a)[i], de)));
    } else
        for (int i = 0; i < n; i++) {
            ref f = nd(c, t)->kind == K_MUL ? list(c, nd(c, t)->a)[i] : t;
            const node *y = nd(c, f);
            if (!contains(c, f, var)) continue;
            if (!(y->kind == K_POW && is_num(c, y->b) && val(c, y->b)->p < 0 && val(c, y->b)->q == 1)) nu = mul2(c, nu, f);
        }
    puts_(&w, "(");
    print(c, &w, ib_canon(c, nu));
    puts_(&w, ")" DIVIDE "(");
    print(c, &w, de);
    puts_(&w, ")");
    if (!w.full) buf[w.n] = '\0';
    return c->st == CASIM_OK && !w.full;
}

/* the product of t's factors free of var */
static ref sm_const(ctx *c, ref t, int var)
{
    int n = nd(c, t)->kind == K_MUL ? nd(c, t)->n : 1;
    ref k = small(c, C_1);
    for (int i = 0; i < n; i++) {
        ref f = nd(c, t)->kind == K_MUL ? list(c, nd(c, t)->a)[i] : t;
        if (!contains(c, f, var)) k = mul2(c, k, f);
    }
    return ib_canon(c, k);
}

/* rule 5: whether a pole at var = k0 is in the sum's range (lo is an integer here) */
static bool sm_in(const smsum *S, int64_t k0)
{
    return k0 >= S->a && (S->inf || !S->ihi || k0 <= S->b);
}

/* rule 5: partfrac's answers pf[0..nr) telescoped: the sum of the fractions (polynomial parts join G), or SPARE */
static __attribute__((noinline, cold)) ref sm_rational(ctx *c, const smsum *S, ref *R, int nr, char **pf, smgroup *G, int *ng)
{
    struct {
        rat s;
        ref cf;
        int m;
    } tm[SM_SHIFT];
    int nt = 0, var = S->var;
    ref T = small(c, C_0);
    for (int r = 0; r < nr && c->st == CASIM_OK; r++) {
        ref P, k = sm_const(c, R[r], var);
        char *rows = strchr(pf[r], ';');
        bool rtl = c->rtl;
        if (rows) *rows = '\0';
        c->s = pf[r], c->rtl = false;
        P = parse(c);
        c->rtl = rtl;
        if (rows) *rows = ';';
        P = ib_canon(c, P);
        if (c->st == CASIM_OK && sm_lit(c, P)) c->st = CASIM_NO_ROOM;     /* its text is partfrac's, not eqn */
        c->s = S->eqn;
        /* the rows: a value the cancelling removed ("K=a") is a hole of the summand */
        for (char *p = rows; p && c->st == CASIM_OK; p = strchr(p + 1, ';')) {
            ref v;
            const char *q = p + 1;
            while (*q == ' ') q++;
            if (q[0] != 'A' + var || q[1] != '=') continue;           /* "p=0": no rational root */
            {
                char *e = strchr(q, ';');
                if (e) *e = '\0';
                c->s = q + 2;
                v = parse(c);
                v = ib_canon(c, v);                             /* a raw number reads its digits from c->s */
                c->s = S->eqn;
                if (e) *e = ';';
            }
            if (c->st == CASIM_OK && is_num(c, v) && val(c, v)->q == 1 && sm_in(S, val(c, v)->p))
                c->st = CASIM_UNDEFINED;
        }
        for (int i = 0, n = nd(c, P)->kind == K_ADD ? nd(c, P)->n : 1; i < n && c->st == CASIM_OK; i++) {
            ref t = nd(c, P)->kind == K_ADD ? list(c, nd(c, P)->a)[i] : P, coef, B, f = 0, cf = k;
            int j, m = nd(c, t)->kind == K_MUL ? nd(c, t)->n : 1;
            rat *lin, ia, s, iam;
            if (sm_term(c, t, var, &coef, &j, &B)) {
                sm_add(c, G, ng, ib_canon(c, mul2(c, k, coef)), j, B);  /* the polynomial part */
                continue;
            }
            for (int q = 0; q < m; q++) {
                ref h = nd(c, t)->kind == K_MUL ? list(c, nd(c, t)->a)[q] : t;
                if (!contains(c, h, var)) cf = mul2(c, cf, h);
                else if (!f) f = h;
                else return c->st = CASIM_NO_CLOSED_FORM, SPARE;
            }
            /* c÷(a×var+b)^m, as (c÷a^m)÷(var+s)^m */
            if (c->st != CASIM_OK || nd(c, f)->kind != K_POW || !is_num(c, nd(c, f)->b) || val(c, nd(c, f)->b)->q != 1 ||
                val(c, nd(c, f)->b)->p >= 0 || !sm_poly(c, nd(c, f)->a, var, &lin) || pdeg(lin) != 1)
                return c->st = c->st == CASIM_OK ? CASIM_NO_CLOSED_FORM : c->st, SPARE;
            m = (int)-val(c, nd(c, f)->b)->p;
            if (!rat_make(&ia, lin[1].q, lin[1].p) || !rat_mul(&s, &lin[0], &ia) || !rat_pow(&iam, &ia, m))
                return c->st = CASIM_NO_ROOM, SPARE;
            if (s.q == 1 && sm_in(S, -s.p)) return c->st = CASIM_UNDEFINED, SPARE;     /* a pole in the range */
            {
                /* one entry per (s, m): a typed n÷d is several terms over one divisor once canon expands it, each
                   through partfrac, and each gives the same fractions (abacus #8460: 4 terms of 3 reached 12) */
                ref cm = ib_canon(c, mul2(c, cf, num(c, &iam)));
                int at = 0;
                while (at < nt && !(tm[at].m == m && tm[at].s.p == s.p && tm[at].s.q == s.q)) at++;
                if (at < nt) tm[at].cf = ib_canon(c, add2(c, tm[at].cf, cm));
                else if (nt == SM_SHIFT) return c->st = CASIM_NO_CLOSED_FORM, SPARE;
                else tm[nt].s = s, tm[nt].m = m, tm[nt].cf = cm, nt++;
            }
        }
    }
    /* classes by (s mod 1, m), each summing to 0: Σ_{k=lo}^{hi} = Σ_i c_i Σ_{j<d_i} [1÷(hi+1+s0+j)^m - 1÷(lo+s0+j)^m] */
    for (int i = 0; i < nt && c->st == CASIM_OK; i++) {
        rat s0 = tm[i].s;
        int m = tm[i].m;
        ref tot = small(c, C_0), me = sm_int(c, -m);
        if (!tm[i].cf) continue;
        for (int j = 0; j < nt; j++) {
            rat d, ns = {-tm[j].s.p, tm[j].s.q};
            if (tm[j].cf && tm[j].m == m && rat_add(&d, &s0, &ns) && d.q == 1 && d.p > 0) s0 = tm[j].s;
        }
        for (int j = 0; j < nt && c->st == CASIM_OK; j++) {
            rat d, ns = {-s0.p, s0.q};
            if (!tm[j].cf || tm[j].m != m || !rat_add(&d, &tm[j].s, &ns) || d.q != 1) continue;
            if (d.p > SM_SHIFT) return c->st = CASIM_NO_CLOSED_FORM, SPARE;
            tot = add2(c, tot, tm[j].cf);
            for (int q = 0; q < d.p; q++) {
                rat sq = {q, 1}, w;
                ref at;
                if (!rat_add(&w, &s0, &sq)) return c->st = CASIM_NO_ROOM, SPARE;
                if (!S->inf) {
                    at = add2(c, add2(c, S->hi, small(c, C_1)), num(c, &w));
                    T = add2(c, T, mul2(c, tm[j].cf, power(c, at, me)));
                }
                at = add2(c, S->lo, num(c, &w));
                T = add2(c, T, ib_neg(c, mul2(c, tm[j].cf, power(c, at, me))));
            }
            tm[j].cf = 0;
        }
        if (c->st == CASIM_OK && !is_k(c, ib_canon(c, tot), 0, 1)) return c->st = CASIM_NO_CLOSED_FORM, SPARE;
    }
    return ib_canon(c, T);
}

/* q(var) of a group */
static ref sm_q(ctx *c, const smgroup *g, ref x)
{
    ref q = small(c, C_0);
    for (int j = 0; j <= g->d; j++) q = add2(c, q, mul2(c, g->q[j], power(c, x, sm_int(c, j))));
    return q;
}

static bool sm_mono(ctx *c, ref B, rat *k, int *L, int *m);

/* the letter L's whole power among t's factors (a canonical product holds L once), 0 when L isn't one: negative where t
   divides by L, positive where it holds L (CAS 024: X^(K+2)'s q is X^2) */
static int sm_powof(ctx *c, ref t, int L)
{
    const node *x = nd(c, t);
    const ref *f = x->kind == K_MUL ? list(c, x->a) : &t;
    int n = x->kind == K_MUL ? x->n : 1;
    for (int i = 0; i < n; i++) {
        const node *y = nd(c, f[i]);
        if (y->kind == K_VAR && y->id == L) return 1;
        if (y->kind == K_POW && nd(c, y->a)->kind == K_VAR && nd(c, y->a)->id == L && is_num(c, y->b) &&
            val(c, y->b)->q == 1 && val(c, y->b)->p >= -SM_DEG * SM_DEG && val(c, y->b)->p <= SM_DEG * SM_DEG)
            return (int)val(c, y->b)->p;
    }
    return 0;
}

/* CAS 026: g's power among t's factors, 0 when g isn't one (sm_powof for a factor that isn't a letter at a whole power:
   SIN(Z), and a letter's fraction powers). g is b^r (SQRT(Z) is Z^(1÷2)) or b itself, and a factor b^s is g^(s÷r),
   rounded down */
static inline __attribute__((always_inline)) int sm_powf(ctx *c, ref t, ref g)
{
    const node *x = nd(c, t);
    const ref *f = x->kind == K_MUL ? list(c, x->a) : &t;
    int n = x->kind == K_MUL ? x->n : 1, rp = 1, rq = 1;
    ref b = g;
    if (nd(c, g)->kind == K_POW && is_num(c, nd(c, g)->b))
        b = nd(c, g)->a, rp = (int)val(c, nd(c, g)->b)->p, rq = (int)val(c, nd(c, g)->b)->q;
    for (int i = 0; i < n; i++) {
        ref y = f[i];
        int sp = 1, sq = 1;
        if (nd(c, y)->kind == K_POW && is_num(c, nd(c, y)->b) && val(c, nd(c, y)->b)->p >= -SM_DEG * SM_DEG &&
            val(c, nd(c, y)->b)->p <= SM_DEG * SM_DEG && val(c, nd(c, y)->b)->q <= SM_DEG)
            sp = (int)val(c, nd(c, y)->b)->p, sq = (int)val(c, nd(c, y)->b)->q, y = nd(c, y)->a;
        if (cmp(c, y, b) == 0 && rp > 0) {                      /* the floor: e + m×lo < 0 exactly when it is */
            int t = sp * rq, u = sq * rp;
            return t >= 0 ? t / u : -((-t + u - 1) / u);
        }
    }
    return 0;
}

/* CAS 027: a factor f of B that holds a letter and isn't a letter at a whole power, as h^m (m whole, 0 < m <= SM_DEG):
   the least s that clears q's negative powers of h (q(var+s)×B^s); -1 when f isn't such a factor, or is never 0 (EXP,
   ALOG, COSH, a positive number to a power). Out of line: sm_shift's frame */
static __attribute__((noinline)) int sm_atom(ctx *c, const smgroup *g, ref f)
{
    const node *x = nd(c, f);
    ref h = f;
    int m = 1, sl = 0;
    if (x->kind == K_POW && is_num(c, x->b) && val(c, x->b)->q == 1) h = x->a, m = (int)val(c, x->b)->p;
    if (m <= 0 || m > SM_DEG || !any_letter(c, h)) return -1;
    x = nd(c, h);
    if (x->kind == K_FN && (1u << x->id) & (1u << F_EXP | 1u << F_ALOG | 1u << F_COSH)) return -1;
    if (x->kind == K_POW && is_num(c, x->a) && val(c, x->a)->p > 0) return -1;
    for (int j = 0; j <= g->d; j++) {
        int e = sm_powf(c, g->q[j], h);
        if (e < 0 && (-e + m - 1) / m > sl) sl = (-e + m - 1) / m;
    }
    return sl;
}

/* rule 4b, abacus #8349: a letter group q(var)×B^var whose q holds a negative power of B's letter L (K×X^(K-1): q is
   K÷X) is summed shifted, as q(var+s)×B^s×B^var over lo-s .. hi-s, with s the least that clears them; the answer then
   divides by no power of L, and needs no row for L = 0 that the sum doesn't. g->q becomes q(var+s)×B^s; returns s, 0
   when there is none to clear (or past SM_DEG, or a binomial that overflows) */
static __attribute__((noinline, cold)) int sm_shift(ctx *c, smgroup *g, ref lo, bool inf)
{
    bool whole = is_num(c, lo) && val(c, lo)->q == 1 && val(c, lo)->p >= -SM_DEG && val(c, lo)->p <= SM_DEG;
    int s = 0, cap = 0, n, nl = 0, low = whole ? (int)val(c, lo)->p : 0;
    unsigned rl = 0;
    bool other = false;
    ref Bs;
    int sl;
    if (!g->B) return 0;
    n = nd(c, g->B)->kind == K_MUL ? nd(c, g->B)->n : 1;
    /* CAS 024: each letter of B at a whole power m > 0 (Y^K×X^(K-1)'s X×Y too); any other factor than a number: no
       shift. With two letters or more B is 0 where any one letter is, so s lies between the largest s_L of the letters
       left without a row and lo (abacus #9572): then P = B^s×q's power of each such letter is >= 0, and so are B's
       powers in the answer at N = lo-1. For lo >= 0 that is the largest s_L <= lo (0 when none clears a power: today's
       forms); for lo < 0 and a finite hi, s = lo (X^(K+2)×Y^(K+1) from -1 is 0 at N = -2, X = 0). To ∞ there is no N
       power, so no shift. A letter whose s_L passes lo has a term that divides by it, and keeps its row. CAS 025
       (abacus #9687): the rows are read past any other factor (SQRT(2), SIN(Z), Y^(-1)), which still stops the shift.
       CAS 027: a factor sm_atom reads (SIN(Z), SQRT(Z), LN(Z)) is one more letter, h, where the shift clears it (a
       whole lo, s <= lo); any other (SQRT(2), EXP(Z), Y^(-1)) still stops it */
    for (int i = 0; i < n; i++) {
        ref f = nd(c, g->B)->kind == K_MUL ? list(c, nd(c, g->B)->a)[i] : g->B;
        const node *x = nd(c, f);
        int L, m;
        if (x->kind == K_NUM) continue;
        if (x->kind == K_VAR && x->id < 26) L = x->id, m = 1;
        else if (x->kind == K_POW && nd(c, x->a)->kind == K_VAR && nd(c, x->a)->id < 26 && is_num(c, x->b) &&
                 val(c, x->b)->q == 1 && val(c, x->b)->p > 0 && val(c, x->b)->p <= SM_DEG)
            L = nd(c, x->a)->id, m = (int)val(c, x->b)->p;
        else if ((sl = sm_atom(c, g, f)) >= 0) {
            nl++, rl |= 1u << 31;                  /* bit 31: B holds such a factor */
            if (sl > s) s = sl;
            if (sl <= low && sl > cap) cap = sl;
            continue;
        } else {
            /* L^m, m < 0: term K holds L^(e+m×K), so from some K on the terms from lo divide by L (to N, for N past
               it). Its row stands: B's own row (ABS(X÷Y)<1) has no value at L = 0, so it can't exclude it (abacus
               #9687 (2)) */
            if (whole && x->kind == K_POW && nd(c, x->a)->kind == K_VAR && nd(c, x->a)->id < 26 && is_num(c, x->b) &&
                val(c, x->b)->q == 1 && val(c, x->b)->p < 0)
                rl |= 1u << nd(c, x->a)->id;
            other = true;
            continue;
        }
        int lp = SM_DEG * SM_DEG;
        sl = 0, nl++;
        for (int j = 0; j <= g->d; j++) {
            int e = sm_powof(c, g->q[j], L);
            if (e < 0 && (-e + m - 1) / m > sl) sl = (-e + m - 1) / m;
            if (!is_k(c, g->q[j], 0, 1) && e < lp) lp = e;
        }
        if (sl > s) s = sl;
        if (sl <= low && sl > cap) cap = sl;
        /* the least K whose term has no negative power of L is the true s_L (negative where q holds L): when it passes
           a whole lo, the terms from lo divide by L, a zero coefficient's too (#9563), and the row stands (#9594) */
        if (whole && (lp < 0 ? (-lp + m - 1) / m : -(lp / m)) > low) rl |= 1u << L;
    }
    g->rowl = rl;
    if (other) return 0;
    if (nl > 1) s = !whole ? 0 : low < 0 && !inf ? low : cap;
    if (rl >> 31 && (!whole || s > low)) return 0;          /* past a factor only where the shift clears it */
    if (s == 0 || s > SM_DEG || s < -SM_DEG) return 0;
    Bs = power(c, g->B, sm_int(c, s));
    for (int i = 0; i <= g->d; i++) {
        /* q'(i) = B^s × Σ_{j >= i} q(j) × C(j, i) × s^(j-i) */
        ref t = small(c, C_0);
        for (int j = i; j <= g->d; j++) {
            int64_t w = 1;
            for (int r = 0; r < j - i; r++)
                if (!mul64(&w, w, (int64_t)(j - r)) || !mul64(&w, w, s)) return 0;
            for (int r = 1; r <= j - i; r++) w /= r;                   /* C(j, i) s^(j-i): j!/(i!) / (j-i)! s^(j-i) */
            t = add2(c, t, mul2(c, sm_int(c, w), g->q[j]));
        }
        g->q[i] = ib_canon(c, expand_fully(c, ib_canon(c, mul2(c, Bs, t))));
    }
    g->rowl |= (unsigned)(s & 31) << 26;                /* the shift, for sm_rowf (bits 26-30) */
    return c->st == CASIM_OK ? s : 0;
}

/* rule 8: |B| (1 for a polynomial) against |B2|: the sign of B^2 - B2^2; 2 when exactly equal, 0 when undecided */
static int sm_cmpabs(ctx *c, ref B, ref B2)
{
    ref one = small(c, C_1), two = small(c, C_2);
    ref d = ib_canon(c, add2(c, power(c, B ? B : one, two), ib_neg(c, power(c, B2 ? B2 : one, two))));
    if (c->st != CASIM_OK) return 0;
    return is_k(c, d, 0, 1) ? 2 : const_sign(c, d);
}

/* rules 4 and 8: each group's part of the sum into *S (lo's part alone at ∞); at ∞ a divergent sum's status, or ∞
   (*dir 1 or -1) */
static __attribute__((noinline, cold)) ref sm_groups(ctx *c, const smsum *S, smgroup *G, int ng, int *dir)
{
    int var = S->var, best = -1, W = -1;
    bool tie = false;
    ref sum = small(c, C_0), x = leaf(c, K_VAR, var);
    for (int l = 22; l >= 0 && W < 0; l--)                          /* W, V, U, ... : a letter in nothing here */
        if (l != var && !contains(c, S->f, l) && !contains(c, S->lo, l) && !(S->hi && contains(c, S->hi, l))) W = l;
    for (int gi = 0; gi < ng; gi++)
        for (int j = 0; j <= G[gi].d; j++) G[gi].q[j] = ib_canon(c, G[gi].q[j]);
    for (int gi = 0; gi < ng && c->st == CASIM_OK; gi++) {
        smgroup *g = &G[gi];
        ref F, q, z, B = g->B, top, lo;
        size_t mark;
        bool zero = true;
        int sh;
        for (int j = 0; j <= g->d; j++) zero = zero && is_k(c, g->q[j], 0, 1);
        if (zero) continue;
        sh = sm_shift(c, g, S->lo, S->inf);                         /* rule 4b: lo-sh .. hi-sh, q shifted */
        mark = c->used;                                             /* each group's work is given back (not q's) */
        if (B) {
            /* rule 4: a rational B is solved as it is; another with B = W+1, so the check's
               divisions are powers of W, which expand merges (by B-1 they don't: EXP(1)-1), and W is B-1 after */
            ref Bw = B;
            bool w = !is_num(c, B);
            if (w && W < 0) return c->st = CASIM_NO_CLOSED_FORM, SPARE;
            /* B - 1 must be decidably nonzero, or B hold a letter (rule 4b: its rows say where it is 1): i^K, or a B
               that is 1 but not written so (SQRT(2)^K×SQRT(0.5)^K), would divide by 0 */
            if (w && !sm_letter(c, B) && const_sign(c, ib_canon(c, add2(c, B, small(c, C_M1)))) == 0)
                return c->st = CASIM_NO_CLOSED_FORM, SPARE;
            if (w) Bw = ib_canon(c, add2(c, leaf(c, K_VAR, W), small(c, C_1)));
            F = compact(c, mark, CASIM_SM_PLANT(c, sm_anti(c, g, Bw, var)));
            if (w) Bw = ib_canon(c, add2(c, leaf(c, K_VAR, W), small(c, C_1)));      /* the compact took it */
            q = sm_q(c, g, x);
            z = add2(c, add2(c, mul2(c, Bw, ib_at(c, F, var, add2(c, x, small(c, C_1)))), ib_neg(c, F)), ib_neg(c, q));
            if (c->st == CASIM_OK && (F == SPARE || !ib_same(c, z, small(c, C_0))))
                return c->st = c->st == CASIM_OK ? CASIM_NO_CLOSED_FORM : c->st, SPARE;
            if (w) F = ib_at(c, F, W, add2(c, B, small(c, C_M1)));
        } else {
            F = compact(c, mark, CASIM_SM_PLANT(c, sm_anti(c, g, 0, var)));
            q = sm_q(c, g, x);
            z = add2(c, add2(c, ib_at(c, F, var, add2(c, x, small(c, C_1))), ib_neg(c, F)), ib_neg(c, q));
            if (c->st == CASIM_OK && !ib_same(c, z, small(c, C_0)))
                return c->st = c->st == CASIM_OK ? CASIM_NO_CLOSED_FORM : c->st, SPARE;
        }
        if (c->st != CASIM_OK || F == SPARE) return c->st = c->st == CASIM_OK ? CASIM_NO_CLOSED_FORM : c->st, SPARE;
        F = compact(c, mark, F);
        lo = sh ? add2(c, S->lo, sm_int(c, -sh)) : S->lo;
        sum = add2(c, sum, ib_neg(c, mul2(c, ib_at(c, F, var, lo), B ? power(c, B, lo) : small(c, C_1))));
        if (!S->inf) {
            top = add2(c, S->hi, sm_int(c, 1 - sh));
            sum = add2(c, sum, mul2(c, ib_at(c, F, var, top), B ? power(c, B, top) : small(c, C_1)));
        }
        sum = compact(c, mark, ib_canon(c, sum));
        if (!S->inf || (B && sm_letter(c, B))) continue;           /* rule 4b: a letter group's own row at ∞ */
        /* rule 8: converges when |B| < 1; the dominant divergent group by |B|, then degree */
        {
            int s = sm_cmpabs(c, B, 0);
            if (s == 0) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, SPARE;
            if (s < 0) continue;
            if (best < 0) {
                best = gi;
                continue;
            }
            s = sm_cmpabs(c, B, G[best].B);
            if (s == 0) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, SPARE;
            if (s == 2) {
                /* |B| = 1 both: a polynomial's partial sums grow a degree faster than its terms, a swing's don't */
                int e = g->d + !B, eb = G[best].d + !G[best].B;
                if (e == eb) tie = true;
                else if (e > eb) best = gi, tie = false;
            } else if (s > 0) best = gi, tie = false;
        }
    }
    if (c->st != CASIM_OK || best < 0) return c->st == CASIM_OK ? sum : SPARE;
    {
        smgroup *g = &G[best];
        int sg;
        if (tie) return c->st = CASIM_UNDECIDED, SPARE;
        sg = const_sign(c, g->q[g->d]);                        /* a leading coefficient that may be 0: undecided */
        if (g->B && const_sign(c, g->B) == 0) sg = 0;
        if (sg == 0) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, SPARE;
        if (g->B && const_sign(c, g->B) < 0) return c->st = CASIM_UNDEFINED, SPARE;      /* it swings: no limit */
        *dir = sg;
    }
    return sum;
}

/* rule 7: term by term, each from the typed text with var replaced by its value */
static ref sm_direct(ctx *c, const smsum *S)
{
    ref acc = small(c, C_0);
    size_t mark = c->used;
    for (int64_t k = S->a; k <= S->b && c->st == CASIM_OK; k++) {
        ref v;
        c->sub_var = S->var, c->sub_val = sm_int(c, k);
        v = ib_canon(c, S->raw);
        c->sub_val = 0, c->sub_var = -1;
        acc = compact(c, mark, ib_canon(c, add2(c, acc, v)));
    }
    return acc;
}


/* B as k × L^m: a rational k, one letter L, a whole m != 0 (|m| <= 12) */
static bool sm_mono(ctx *c, ref B, rat *k, int *L, int *m)
{
    int n = nd(c, B)->kind == K_MUL ? nd(c, B)->n : 1;
    *k = (rat){1, 1}, *L = -1, *m = 0;
    for (int i = 0; i < n; i++) {
        ref f = nd(c, B)->kind == K_MUL ? list(c, nd(c, B)->a)[i] : B;
        const node *x = nd(c, f);
        if (x->kind == K_NUM) *k = *val(c, f);
        else if (*L >= 0) return false;
        else if (x->kind == K_VAR && x->id < 26) *L = x->id, *m = 1;
        else if (x->kind == K_POW && nd(c, x->a)->kind == K_VAR && nd(c, x->a)->id < 26 && is_num(c, x->b) &&
                 val(c, x->b)->q == 1 && val(c, x->b)->p != 0 && val(c, x->b)->p >= -SM_DEG && val(c, x->b)->p <= SM_DEG)
            *L = nd(c, x->a)->id, *m = (int)val(c, x->b)->p;
        else return false;
    }
    return *L >= 0 && k->p != 0;
}

static void sm_row(ctx *c, smrow *rows, int *n, ref l, char op, ref r, int letter)
{
    int at;
    if (c->st != CASIM_OK) return;
    for (int i = 0; i < *n; i++)
        if (rows[i].op == op && cmp(c, rows[i].l, l) == 0 && cmp(c, rows[i].r, r) == 0) return;      /* once */
    if (*n == SM_ROWS) {
        c->st = CASIM_NO_ROOM;
        return;
    }
    /* by letter, then by value ascending (X≠-1 before X≠1) */
    for (at = *n; at > 0; at--) {
        const smrow *p = &rows[at - 1];
        if (p->letter < letter) break;
        if (p->letter == letter && const_sign(c, ib_canon(c, add2(c, p->r, ib_neg(c, r)))) <= 0) break;
    }
    memmove(&rows[at + 1], &rows[at], (size_t)(*n - at) * sizeof rows[0]);
    rows[at] = (smrow){l, r, op, 0, letter};
    (*n)++;
}

/* CAS 026 (decision 90): a factor of a group's B that holds a letter and isn't a letter at a whole power (SIN(Z),
   SQRT(Z), ABS(Z), LN(Z)). Where a term from a whole lo divides by it, the sum has no value where it is 0 (every Z with
   SIN(Z) = 0), and the row is on the factor, unless the answer itself has no value there (the factor's own probe, as
   the letters'; to N, CAS 030 keeps it there too for SIN, COS, TAN, LN, LOG, ACOS and ACOSH of a letter, below).
   EXP, ALOG, COSH and a positive number to a power are never 0. Its own frame, called per group in a
   loop of its own, so do_sum_'s doesn't move */
static __attribute__((noinline, cold)) void sm_rowf(ctx *c, const smsum *S, const smgroup *g, ref sum, smrow *rows, int *n)
{
    ref B = g->B;
    int nf, j = 0;
    if (!B || !S->ilo || S->a < -SM_DEG || S->a > SM_DEG) return;
    while (j <= g->d && is_k(c, g->q[j], 0, 1)) j++;
    if (j > g->d) return;                                           /* q is 0: no term */
    nf = nd(c, B)->kind == K_MUL ? nd(c, B)->n : 1;
    for (int i = 0; i < nf && c->st == CASIM_OK; i++) {
        ref f = nd(c, B)->kind == K_MUL ? list(c, nd(c, B)->a)[i] : B, h = f;
        const node *x;
        int mf = 1, e = SM_DEG * SM_DEG, hl = -1;
        char op = '!';
        size_t mark;
        if (nd(c, f)->kind == K_POW && is_num(c, nd(c, f)->b) && val(c, nd(c, f)->b)->q == 1)
            h = nd(c, f)->a, mf = (int)val(c, nd(c, f)->b)->p;
        else if (nd(c, f)->kind == K_POW && is_num(c, nd(c, f)->b) && val(c, nd(c, f)->b)->p < 0) {
            rat r = {-val(c, nd(c, f)->b)->p, val(c, nd(c, f)->b)->q};          /* Z^(-1÷2): SQRT(Z) to the -1 */
            h = ib_canon(c, power(c, nd(c, f)->a, num(c, &r))), mf = -1;
        }
        x = nd(c, h);
        /* a letter at a whole power is CAS 024's and 025's, but for q's fraction powers of it (SQRT(Z)^(2×K-1)×Y^K is
           Z^K×Y^K over SQRT(Z)): 025 keeps a negative power, and from lo >= 0 a shift by 024 only raises q's powers,
           so a row read from a shifted q is one a term from lo needs (from lo < 0 the shift can lower them) */
        if (x->kind == K_VAR && (mf < 0 || S->a < 0)) continue;
        if (!any_letter(c, h)) continue;
        /* never 0, so a row would exclude nothing: EXP, ALOG, COSH, and a positive number to a power (2^Z) */
        if (x->kind == K_FN && (1u << x->id) & (1u << F_EXP | 1u << F_ALOG | 1u << F_COSH)) continue;
        if (x->kind == K_POW && is_num(c, x->a) && val(c, x->a)->p > 0) continue;
        for (j = 0; j <= g->d; j++) {
            int p = is_k(c, g->q[j], 0, 1) ? e : sm_powf(c, g->q[j], h);
            if (p < e) e = p;
        }
        if (mf > 0 && e + mf * ((int)S->a - (((int)(g->rowl >> 26 & 31u) ^ 16) - 16)) >= 0) continue;
        /* the probe: a root or ABS of a letter is 0 where the letter is, so that letter is put to 0 (the answer may hold
           Z beside SQRT(Z)); any other factor is replaced by K, the sum's own letter, which is in no answer, put to 0 */
        if (x->kind == K_VAR) hl = x->id;
        else if (nd(c, x->a)->kind == K_VAR && ((x->kind == K_POW && is_num(c, x->b) && val(c, x->b)->p > 0) ||
                                                (x->kind == K_FN && x->id == F_ABS)))
            hl = nd(c, x->a)->id;
        mark = c->used;
        ib_at(c, hl >= 0 ? sum : ib_replace(c, sum, h, S->var), hl >= 0 ? hl : S->var, small(c, C_0));
        if (c->st == CASIM_UNDEFINED) {
            c->st = CASIM_OK;
            /* the answer has no value there already, but to N the sum has one at an N before the first term that
               divides (the empty sum; a whole hi has none). Where the factor is 0 away from its letter's 0, the row is
               kept, as the letters' (CAS 030), one that gives way at the cap ('?', sm_rput): SIN, COS and TAN of a
               letter (π, π÷2), LN, LOG, ACOS and ACOSH (1). Of anything else the real zeros aren't known here (Z^2+1
               has none) */
            if (S->inf || S->ihi || x->kind != K_FN || nd(c, x->a)->kind != K_VAR ||
                !((1u << x->id) & (1u << F_SIN | 1u << F_COS | 1u << F_TAN | 1u << F_LN | 1u << F_LOG |
                                   1u << F_ACOS | 1u << F_ACOSH))) {
                compact(c, mark, sum);
                continue;
            }
            op = '?';
        }
        if (c->st == CASIM_OK) compact(c, mark, sum);
        sm_row(c, rows, n, h, op, small(c, C_0), x->kind == K_VAR ? x->id : 26);
    }
}

/* ---- CAS 033: a divisor inside the ratio, to ∞ (work/033-divisor-rows.md; Michael's card cas-wrong-033) ----
   Σ (Z÷Y+1)^K from 0 to ∞ was -Y÷Z: the closed form cancels the divisor, so the answer had a value (0) at Y = 0, where
   every term from K = 1 has none and so has the sum (abacus #10829). To ∞, for each divisor d inside B that holds a
   letter and isn't a letter (a letter's is sm_rows' probe of B), the row d≠0, d as canon reads the summand, before the
   closed form and its cancel. Never 0, no row: EXP, ALOG, COSH and a positive number to a power */
static void sm_rowd_(ctx *c, int var, ref sum, ref r, smrow *rows, int *n)
{
    const node *x = nd(c, r);
    if (c->st != CASIM_OK || !any_letter(c, r) || !enter(c)) return;
    if (x->kind == K_POW && is_num(c, x->b) && val(c, x->b)->p < 0 && any_letter(c, x->a) && nd(c, x->a)->kind != K_VAR) {
        const node *h = nd(c, x->a);
        bool never = (h->kind == K_FN && (1u << h->id) & (1u << F_EXP | 1u << F_ALOG | 1u << F_COSH)) ||
                     (h->kind == K_POW && is_num(c, h->a) && val(c, h->a)->p > 0);
        /* as CAS 026's factor probe: the row only where the answer has a value with d at 0 (d put to K, the sum's own
           letter, at 0); where it has none, its own hole shows it and the row would cost bytes (4 lines went TOO_LONG
           without it) */
        if (!never) {
            size_t mark = c->used;
            bool none;
            ib_at(c, ib_replace(c, sum, x->a, var), var, small(c, C_0));
            none = c->st == CASIM_UNDEFINED;
            if (none) c->st = CASIM_OK;
            if (c->st == CASIM_OK) compact(c, mark, sum);
            if (!none) sm_row(c, rows, n, x->a, '!', small(c, C_0), 26);
        }
    }
    if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < x->n && c->st == CASIM_OK; i++) sm_rowd_(c, var, sum, list(c, x->a)[i], rows, n);
    else if (x->kind == K_POW) {
        sm_rowd_(c, var, sum, x->a, rows, n);
        sm_rowd_(c, var, sum, x->b, rows, n);
    } else if (x->kind == K_FN) sm_rowd_(c, var, sum, x->a, rows, n);
    c->depth--;
}

/* CAS 033: whether B itself has no value at letter l's 0 (to ∞ the closed form can cancel the divisor, abacus #10829),
   the probe given back to mark. Out of line, so do_sum_'s frame doesn't move: inline in sm_rows it took 16 B more on
   the S3 (656 to 672) */
static __attribute__((noinline)) bool sm_holeb(ctx *c, ref B, int l, size_t mark, ref sum)
{
    bool hole;
    ib_at(c, B, l, small(c, C_0));
    hole = c->st == CASIM_UNDEFINED;
    if (hole) c->st = CASIM_OK;
    if (c->st == CASIM_OK) compact(c, mark, sum);
    return hole;
}

static __attribute__((noinline)) void sm_rowd(ctx *c, const smsum *S, const smgroup *g, ref sum, smrow *rows, int *n)
{
    if (S->inf && g->B && nd(c, g->B)->kind != K_MUL && nd(c, g->B)->kind != K_POW) sm_rowd_(c, S->var, sum, g->B, rows, n);
}

/* a group's factor rows (CAS 026), then its divisor rows (CAS 033): one call in sm_rows' loop, so do_sum_'s frame doesn't
   move (a second loop of calls took 16 B more on the S3, 656 to 672) */
static __attribute__((noinline)) void sm_rowfd(ctx *c, const smsum *S, const smgroup *g, ref sum, smrow *rows, int *n)
{
    sm_rowf(c, S, g, sum, rows, n);
    if (c->st == CASIM_OK) sm_rowd(c, S, g, sum, rows, n);
}

/* CAS 031: b's whole power in the product t (a factor b^k, k a whole number; b itself, 1), else 0 */
static long sm_pw(ctx *c, ref t, ref b)
{
    const node *x = nd(c, t);
    int n = x->kind == K_MUL ? x->n : 1;
    for (int i = 0; i < n; i++) {
        ref f = x->kind == K_MUL ? list(c, x->a)[i] : t;
        const node *y = nd(c, f);
        if (y->kind == K_POW && is_num(c, y->b) && val(c, y->b)->q == 1 && cmp(c, y->a, b) == 0)
            return val(c, y->b)->p;
        if (cmp(c, f, b) == 0) return 1;
    }
    return 0;
}

/* CAS 031: a term n×P^(-1) of the closed form, P a sum, loses the monomial n and P share. For each base b that n holds
   at a positive whole power, b^k comes out, k the least of n's power and b's least whole power over P's terms (0 where
   a term lacks it), and P÷b^k is expanded. n×P^(-1) is (n÷b^k)×(P÷b^k)^(-1) wherever b ≠ 0; at b = 0 the first is
   0÷0 and the second may have a value, the sum's (the 12 of 1.1.2's Not yet: the term at lo is 0, and the answer had
   no value at the factor's zero). Where the sum has none there, a term divides by b, and the rows exclude it */
static ref sm_cancel1(ctx *c, ref t)
{
    const node *x = nd(c, t);
    ref P = 0, numr = small(c, C_1), cut = small(c, C_1);
    bool any = false;
    if (x->kind != K_MUL) return t;
    for (int i = 0; i < x->n; i++) {
        ref f = list(c, nd(c, t)->a)[i];
        const node *y = nd(c, f);
        if (!P && y->kind == K_POW && nd(c, y->a)->kind == K_ADD && is_num(c, y->b) && val(c, y->b)->q == 1 &&
            val(c, y->b)->p == -1)
            P = y->a;
        else
            numr = mul2(c, numr, f);
    }
    if (!P || c->st != CASIM_OK) return t;
    /* the candidate bases: the numerator's factors at a positive whole power */
    {
        const node *z = nd(c, numr);
        int nn = z->kind == K_MUL ? z->n : 1;
        for (int i = 0; i < nn && c->st == CASIM_OK; i++) {
            ref f = z->kind == K_MUL ? list(c, nd(c, numr)->a)[i] : numr, b = f;
            long pn, pc = 1L << 30;
            if (is_num(c, f)) continue;
            if (nd(c, f)->kind == K_POW && is_num(c, nd(c, f)->b) && val(c, nd(c, f)->b)->q == 1) b = nd(c, f)->a;
            if (is_num(c, b)) continue;
            pn = sm_pw(c, numr, b);
            for (int j = 0; j < nd(c, P)->n && pc > 0; j++) {
                long q = sm_pw(c, list(c, nd(c, P)->a)[j], b);
                if (q < pc) pc = q;
            }
            if (pn > 0 && pc > 0) {
                rat r = {-(pn < pc ? pn : pc), 1};
                cut = mul2(c, cut, power(c, b, num(c, &r)));
                any = true;
            }
        }
    }
    if (!any || c->st != CASIM_OK) return t;
    {
        rat m1 = {-1, 1};
        ref Q = expand_fully(c, ib_canon(c, mul2(c, P, cut)));
        return ib_canon(c, mul2(c, mul2(c, numr, cut), power(c, Q, num(c, &m1))));
    }
}

/* CAS 031: each term of the answer through sm_cancel1, the sum made once and compacted, so the rows get the cancel's
   room back (without it, three sums to ∞ that are TOO_LONG went NO_ROOM at 16,384 B). Where the cancel runs out of
   room, the answer as it was and the arena as it was: taylor_drop's rewind, which drops the constants cached since.
   So too where the cancelled line, with its rows, would pass out (sm_fits): canon's spelling of the cancelled form can
   be the longer, and an answer that fit isn't lost to TOO_LONG (abacus #10595). The terms are kept in the arena, not
   on the stack (a 64-term array made the frame 288 B on the S3) */
static __attribute__((noinline)) bool sm_fits(ctx *c, const smsum *S, const smgroup *G, int ng, ref r, size_t ocap);
static __attribute__((noinline)) void td_gw(ctx *c, smrow *rows, int *n, ref u, char k);

static __attribute__((noinline, cold)) ref sm_cancel(ctx *c, const smsum *S, const smgroup *G, int ng, ref sum, size_t ocap)
{
    size_t mark = c->used;
    int n = nd(c, sum)->kind == K_ADD ? nd(c, sum)->n : 1;
    ref room = grab(c, (size_t)n * sizeof(ref)), r;
    bool moved = false;
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        ref u = nd(c, sum)->kind == K_ADD ? list(c, nd(c, sum)->a)[i] : sum, v = sm_cancel1(c, u);
        if (c->st == CASIM_OK) ((ref *)(void *)nd(c, room))[i] = v;
        moved = moved || v != u;
    }
    r = sum;
    if (c->st == CASIM_OK && moved) {
        ref *t = (ref *)(void *)nd(c, room);
        r = compact(c, mark, n == 1 ? t[0] : add(c, t, n));
    }
    if (c->st == CASIM_OK && r != sum && !sm_fits(c, S, G, ng, r, ocap)) r = sum;   /* abacus #10595 */
    if (c->st == CASIM_NO_ROOM) {
        c->st = CASIM_OK;
        r = sum;
    }
    if (r == sum) taylor_drop(c, mark);
    return r;
}

/* rule 4b: each letter group's rows. Finite: where B is 1 (k×L^m = 1 solved for L, else B ≠ 1). At ∞: where it
   converges, |B| < 1 (|L| < or > |k|^(-1/m), else ABS(B) < 1) */
static inline __attribute__((always_inline)) void sm_rows(ctx *c, const smsum *S, const smgroup *G, int ng, ref sum,
                                                          smrow *rows, int *n)
{
    for (int gi = 0; gi < ng && c->st == CASIM_OK; gi++) sm_rowfd(c, S, &G[gi], sum, rows, n);   /* CAS 026, 033 */
    for (int gi = 0; gi < ng && c->st == CASIM_OK; gi++) {
        ref B = G[gi].B, one = small(c, C_1);
        rat k, t;
        int L, m;
        bool zero = true;
        for (int j = 0; j <= G[gi].d; j++) zero = zero && is_k(c, G[gi].q[j], 0, 1);
        if (zero || !B || !sm_letter(c, B)) continue;
        /* L ≠ 0, for each letter L of B, where the answer itself has no value at 0, though the sum may (the cold
           review: K×X^(K-1)'s X÷(X-X^2), X^(-K) from 0). Asked of the answer: X^(K-1)'s merges to X^N and needs none.
           X^(-K) from a lo of 1 or more has no value at 0 anyway (abacus #8320 (b)). The probe's nodes are given back
           before the row is made */
        for (int l = 0; l < 26 && c->st == CASIM_OK; l++) {
            size_t mark = c->used;
            bool hole, neg;
            if (!contains(c, B, l)) continue;
            neg = sm_mono(c, B, &k, &L, &m) && m < 0;
            if (neg && S->ilo && S->a >= 1) {
                if (!S->inf && !S->ihi) td_gw(c, rows, n, leaf(c, K_VAR, l), '!');    /* CAS 036: the empty sum */
                continue;
            }
            /* CAS 024, abacus #9594: a term from lo divides by l (0×Y^(-1) too). A monomial at a negative power keeps
               the probe: its own row, ABS(X)>v, is false at X = 0 (CAS 025's rows are for a B whose row has no value
               there) */
            if (!neg && G[gi].rowl >> l & 1u) {
                sm_row(c, rows, n, leaf(c, K_VAR, l), '!', small(c, C_0), l);
                continue;
            }
            ib_at(c, sum, l, small(c, C_0));
            hole = c->st == CASIM_UNDEFINED;
            if (hole) c->st = CASIM_OK;
            if (c->st == CASIM_OK) compact(c, mark, sum);
            if (!hole && S->inf && c->st == CASIM_OK) hole = sm_holeb(c, B, l, mark, sum);   /* CAS 033 */
            if (hole) sm_row(c, rows, n, leaf(c, K_VAR, l), '!', small(c, C_0), l);
        }
        if (!sm_mono(c, B, &k, &L, &m)) {
            if (S->inf) sm_row(c, rows, n, fn(c, F_ABS, B), '<', one, 26);
            else sm_row(c, rows, n, B, '!', one, 26);
            continue;
        }
        if (S->inf) {
            /* |k| |L|^m < 1: |L| < |k|^(-1/m) for m > 0, > for m < 0 */
            rat ak = k, e = {-1, m};
            if (ak.p < 0) ak.p = -ak.p;
            if (e.q < 0) e.p = -e.p, e.q = -e.q;
            sm_row(c, rows, n, fn(c, F_ABS, leaf(c, K_VAR, L)), m > 0 ? '<' : '>',
                   ib_canon(c, power(c, num(c, &ak), num(c, &e))), L);
            continue;
        }
        /* L^m = 1/k: m odd, one root; m even, two when 1/k > 0, none when < 0. k is in lowest terms with q > 0, so 1/k
           is too (no rat_make: a new call to it moves lm_sum's frame, CAS 017's lesson) */
        t = k.p < 0 ? (rat){-k.q, -k.p} : (rat){k.q, k.p};
        cd_roots(c, rows, n, L, m, t);
    }
}

/* ---- CAS 032: a letter's row that another row says (work/032-redundant-row.md; Michael's (b), abacus #10706) ----
   A letter's row L≠0 is left out of a sum's line where a kept row is false at every point with L = 0 (COS(Z)≠1 at
   Z = 0, ABS(X)>1 at X = 0): it excludes nothing the other doesn't. A '?' row (CAS 030's) says it only where the line
   keeps that row. The kept rows keep their order and text */

/* whether every letter of r but L is in a polynomial place (a sum, a product, a whole power not below 0, or CAS 034's
   functions of those), so that r at L = 0 is one constant whatever their values (abacus #10635 (1): canon reads 0÷Y as
   0, which has no value at Y = 0). CAS 034 (work/034-total-functions.md; abacus #11253): a function with a value at
   every real input, in every angle mode, keeps that, so canon's 0×u = 0 holds at every point. ABS, SIN, COS, EXP,
   ALOG, SINH, COSH, TANH (its divisor above 0), ATAN and ASINH (x+√(x²+1) > 0); not TAN, LN, LOG, SQRT, ASIN, ACOS,
   ACOSH or ATANH, each without a value somewhere */
#define SM_TOTAL (1u << F_ABS | 1u << F_SIN | 1u << F_COS | 1u << F_EXP | 1u << F_ALOG | 1u << F_SINH | 1u << F_COSH | \
                  1u << F_TANH | 1u << F_ATAN | 1u << F_ASINH)
static bool sm_whole(ctx *c, ref r, int L)
{
    const node *x = nd(c, r);
    bool other = false, ok = true;
    for (int l = 0; l < 26 && !other; l++) other = l != L && contains(c, r, l);
    if (!other || x->kind == K_VAR) return true;
    if (!enter(c)) return false;
    if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < x->n && ok; i++) ok = sm_whole(c, list(c, x->a)[i], L);
    else if (x->kind == K_FN)
        ok = (SM_TOTAL >> x->id & 1u) && sm_whole(c, x->a, L);     /* CAS 034 */
    else
        ok = x->kind == K_POW && is_num(c, x->b) && val(c, x->b)->q == 1 && val(c, x->b)->p >= 0 && sm_whole(c, x->a, L);
    c->depth--;
    return ok;
}

/* whether row r is false wherever L is 0: its l there a constant with a value, equal to r's r for a ≠ row, not below it
   for <, not above it for >. A row with no value at L = 0 says nothing (CAS 025's ruling). The probe is given back,
   and its status too (no room for it, or no value, is no say), as sm_fits' is */
static __attribute__((noinline)) bool sm_false0(ctx *c, const smrow *r, int L)
{
    size_t mark = c->used;
    bool free = true, said = false;
    ref v, d;
    if (!contains(c, r->l, L) || !sm_whole(c, r->l, L)) return false;
    v = ib_at(c, r->l, L, small(c, C_0));
    for (int l = 0; l < 26 && c->st == CASIM_OK && free; l++) free = !contains(c, v, l);
    if (c->st == CASIM_OK && free) {
        d = ib_canon(c, add2(c, v, ib_neg(c, r->r)));
        if (c->st == CASIM_OK) {
            bool zero = is_k(c, d, 0, 1);
            int s = zero ? 0 : const_sign(c, d);
            said = r->op == '<' ? zero || s > 0 : r->op == '>' ? zero || s < 0 : r->op == 'g' ? !zero && s < 0
                 : r->op == 'l' ? !zero && s > 0 : zero;
        }
    }
    said = said && c->st == CASIM_OK;
    c->st = CASIM_OK;
    taylor_drop(c, mark);
    return said;
}

/* rows less the letters' rows a kept row says (hard: a row that stays; soft: only a '?' row). For soft, the line with
   the '?' rows and without the rows they say is put into w and rewound: where it fits they go, and where it passes the
   cap they stay, so sm_rput's give-way puts CAS 030's line as it was. Its own frame, so sm_rput's doesn't move */
static __attribute__((noinline)) int sm_said(ctx *c, out_t *w, smrow *rows, int n)
{
    unsigned hard = 0, soft = 0;
    int k = 0;
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        const node *x = nd(c, rows[i].l);
        if ((rows[i].op != '!' && rows[i].op != '?') || x->kind != K_VAR || x->id >= 26 || !is_k(c, rows[i].r, 0, 1))
            continue;
        for (int j = 0; j < n && !(hard >> i & 1u) && c->st == CASIM_OK; j++)
            if (j != i && sm_false0(c, &rows[j], x->id)) {
                if (rows[j].op == '?' || rows[j].gw) soft |= 1u << i;
                else hard |= 1u << i;
            }
    }
    soft &= ~hard;
    if (soft && !w->full && c->st == CASIM_OK) {
        size_t at = w->n, mark = c->used;
        ref room = grab(c, (size_t)n * sizeof *rows);
        if (room) {
            smrow *t = (smrow *)(void *)nd(c, room);
            int m = 0;
            for (int i = 0; i < n; i++)
                if (!((hard | soft) >> i & 1u)) {
                    t[m] = rows[i];
                    if (t[m].op == '?') t[m].op = '!';
                    m++;
                }
            rows_put(c, w, t, m, true);
            if (w->full) soft = 0;
            w->n = at, w->full = false, w->o[at] = '\0';
        }
        if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK, soft = 0;
        taylor_drop(c, mark);
    } else soft = 0;
    for (int i = 0; i < n; i++)
        if (!((hard | soft) >> i & 1u)) rows[k++] = rows[i];
    return k;
}

/* rows_put for a sum's rows, each '?' row a ≠ row that gives way (CAS 030): where the line with them passes the cap,
   the rows are put again without them, as CAS 028's note gives way. Out of line, so do_sum_'s frame doesn't move */
static __attribute__((noinline)) void sm_rput(ctx *c, out_t *w, smrow *rows, int n)
{
    size_t at = w->n;
    bool full = w->full;
    unsigned opt = 0;
    int k = 0;
    n = sm_said(c, w, rows, n);                                 /* CAS 032 */
    for (int i = 0; i < n; i++)
        if (rows[i].op == '?') rows[i].op = '!', opt |= 1u << i;
    rows_put(c, w, rows, n, true);
    if (full || !w->full || !opt || c->st != CASIM_OK) return;
    for (int i = 0; i < n; i++)
        if (!(opt >> i & 1u)) rows[k++] = rows[i];
    w->n = at, w->full = false, w->o[at] = '\0';
    rows_put(c, w, rows, k, true);
}

/* CAS 036: the line with every row, td_gw's too, where it fits; else sm_rput's without td_gw's, as before */
static __attribute__((noinline)) void sm_rgw(ctx *c, out_t *w, smrow *rows, int n)
{
    size_t at = w->n, mark = c->used;
    unsigned g = 0;
    int k = 0;
    for (int i = 0; i < n; i++) g |= (unsigned)rows[i].gw << i;
    if (g && !w->full) {
        ref room = grab(c, (size_t)n * sizeof *rows);
        if (room) {
            smrow *t = (smrow *)(void *)nd(c, room);
            memcpy(t, rows, (size_t)n * sizeof *rows);
            for (int i = 0; i < n; i++)
                if (t[i].op == '?') t[i].op = '!';
            rows_put(c, w, t, sm_said(c, w, t, n), true);
            if (!w->full && c->st == CASIM_OK) {
                taylor_drop(c, mark);
                return;
            }
            w->n = at, w->full = false, w->o[at] = '\0';
        }
        if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK;
        taylor_drop(c, mark);
    }
    for (int i = 0; i < n; i++)
        if (!(g >> i & 1u)) rows[k++] = rows[i];
    sm_rput(c, w, rows, k);
}

/* the answer (∞ or -∞ when dir), then its rows after "; " (CANCEL's) */
static inline __attribute__((always_inline)) casim_status sm_print(ctx *c, ref sum, int dir, smrow *rows, int n,
                                                                   char *out, size_t ocap)
{
    out_t w = {out, ocap, 0, false};
    if (c->st != CASIM_OK || (!dir && !n)) return finish(c, dir ? SPARE : sum, out, ocap);
    if (ocap == 0) return CASIM_TOO_LONG;
    if (dir) puts_(&w, dir > 0 ? "\xe2\x88\x9e" : "-\xe2\x88\x9e");
    else print(c, &w, sum);
    sm_rgw(c, &w, rows, n);
    if (c->st == CASIM_OK && w.full) c->st = CASIM_TOO_LONG;
    if (c->st != CASIM_OK) {
        out[0] = '\0';
        return c->st;
    }
    out[w.n] = '\0';
    return CASIM_OK;
}

static void td_sum(ctx *c, const smsum *S, ref sum, bool gate, smrow *rows, int *n, bool direct);

/* CAS 031: whether r's line, with its rows, fits ocap, as sm_print would put it (abacus #10595). Put into the arena and
   dropped; no room for it is no fit, so the cancel gives way. sm_rows and sm_print are always inline, so do_sum_ holds
   them as it did before this second caller */
static __attribute__((noinline, cold)) bool sm_fits(ctx *c, const smsum *S, const smgroup *G, int ng, ref r, size_t ocap)
{
    size_t mark = c->used;
    ref room = grab(c, SM_ROWS * sizeof(smrow) + ocap + 1);
    int n = 0;
    casim_status st = CASIM_NO_ROOM;
    if (room) {
        smrow *rows = (smrow *)(void *)nd(c, room);
        sm_rows(c, S, G, ng, r, rows, &n);
        if (c->st == CASIM_OK) td_sum(c, S, r, true, rows, &n, false);      /* CAS 035's rows count (abacus #11436) */
        st = sm_print(c, r, 0, rows, n, (char *)(rows + SM_ROWS), ocap);
    }
    c->st = CASIM_OK;
    taylor_drop(c, mark);
    return st != CASIM_TOO_LONG && st != CASIM_NO_ROOM;
}

/* e as a×L^m + b, L one letter, a ≠ 0, m 1 or an even whole number */
static inline __attribute__((always_inline)) bool td_lin(ctx *c, ref e, int *L, rat *a, rat *b, int *m)
{
    ref t = e;
    *b = (rat){0, 1};
    if (nd(c, e)->kind == K_ADD && nd(c, e)->n == 2) {
        ref t0 = list(c, nd(c, e)->a)[0], t1 = list(c, nd(c, e)->a)[1];
        if (is_num(c, t0)) *b = *val(c, t0), t = t1;
        else if (is_num(c, t1)) *b = *val(c, t1), t = t0;
        else return false;
    }
    *a = (rat){1, 1};
    if (nd(c, t)->kind == K_MUL && nd(c, t)->n == 2 && is_num(c, list(c, nd(c, t)->a)[0]))
        *a = *val(c, list(c, nd(c, t)->a)[0]), t = list(c, nd(c, t)->a)[1];
    if (nd(c, t)->kind == K_POW && is_num(c, nd(c, t)->b) && val(c, nd(c, t)->b)->q == 1 && val(c, nd(c, t)->b)->p > 1 &&
        val(c, nd(c, t)->b)->p % 2 == 0 && val(c, nd(c, t)->b)->p <= 64)
        *m = (int)val(c, nd(c, t)->b)->p, t = nd(c, t)->a;
    if (nd(c, t)->kind != K_VAR || nd(c, t)->id >= 26 || a->p == 0) return false;
    *L = nd(c, t)->id;
    return true;
}

/* the row e op 0, solved for its letter where e is linear in one (L op -b÷a, the op turned where a < 0); its own
   solver, so CAS 023's (cd_ne, cd_gt) keep their one caller and stay inlined in cd_print */
static __attribute__((noinline)) void td_row1(ctx *c, smrow *rows, int *n, ref e, char op)
{
    int L;
    rat a, b, t;
    if (c->st != CASIM_OK) return;
    int m = 1;
    if (td_lin(c, e, &L, &a, &b, &m) &&
        rat_mul(&t, &(rat){-b.p, b.q}, &(rat){a.p < 0 ? -a.q : a.q, a.p < 0 ? -a.p : a.p})) {
        char o = a.p > 0 ? op : op == '>' ? '<' : op == '<' ? '>' : op == 'g' ? 'l' : op == 'l' ? 'g' : op;
        ref x = leaf(c, K_VAR, L), r;
        if (m == 1) {
            sm_row(c, rows, n, x, o, num(c, &t), L);
            return;
        }
        /* L^m (m even) against t: none where it always holds, L≠0 at t = 0 for >, ABS(L) against t's root */
        if (t.p < 0 || (t.p == 0 && (o == 'g' || o == 'l' || o == '<'))) {
            if (o == '>' || o == 'g' || o == '!') return;      /* L^m > a negative: always */
            sm_row(c, rows, n, e, op, small(c, C_0), 26);       /* never: the row as it is says so */
            return;
        }
        if (t.p == 0) {
            sm_row(c, rows, n, x, '!', small(c, C_0), L);
            return;
        }
        r = ib_canon(c, power(c, num(c, &t), num(c, &(rat){1, m})));
        if (o == '!') {
            sm_row(c, rows, n, x, '!', ib_canon(c, ib_neg(c, r)), L);
            sm_row(c, rows, n, x, '!', r, L);
            return;
        }
        sm_row(c, rows, n, fn(c, F_ABS, x), o, r, L);
        return;
    }
    sm_row(c, rows, n, e, op, small(c, C_0), nd(c, e)->kind == K_VAR ? nd(c, e)->id : 26);
}

/* whether a row already there says the condition (and its probe needn't run): u≠0 for u≠0 (CAS 033's Y-1≠0, the
   letters' Y≠0), LN(u)≠0 or LOG(u)≠0 for u≠1. A '?' row (CAS 030) is made only where the answer has no value with
   its factor 0, which is what the probe would find (abacus #11517: its copy of the answer, at 4,096 B) */
static bool td_said(ctx *c, const smrow *rows, int n, ref u, char k)
{
    for (int i = 0; i < n && (k == '!' || k == 'n'); i++) {
        const node *x = nd(c, rows[i].l);
        if ((rows[i].op != '!' && rows[i].op != '?') || !is_k(c, rows[i].r, 0, 1)) continue;
        if (k == '!' ? cmp(c, rows[i].l, u) == 0
                     : x->kind == K_FN && (x->id == F_LN || x->id == F_LOG) && cmp(c, x->a, u) == 0)
            return true;
    }
    return false;
}

/* a condition's rows */
static __attribute__((noinline)) void td_rows(ctx *c, smrow *rows, int *n, ref u, char k)
{
    int L = nd(c, u)->kind == K_VAR ? nd(c, u)->id : 26;
    if (k == '!' || k == '>' || k == 'g') td_row1(c, rows, n, u, k);
    else if (k == 'n' || k == '1') td_row1(c, rows, n, ib_canon(c, add2(c, u, small(c, C_M1))), k == 'n' ? '!' : 'g');
    else if (k == 'a') sm_row(c, rows, n, fn(c, F_ABS, u), 'l', small(c, C_1), L);
    else if (k == 'h') sm_row(c, rows, n, fn(c, F_ABS, u), '<', small(c, C_1), L);
    else if (k == 't') sm_row(c, rows, n, ib_canon(c, fn(c, F_COS, u)), '!', small(c, C_0), L);
}

/* CAS 036 (cas-missing-scope): a sum to N whose answer shows a condition's hole has no value at the empty sum, where
   the sum is 0, unless a row excludes it. The row gives way at the cap (sm_rgw), and where it doesn't fit in the rows
   or the arena it is left out */
static __attribute__((noinline)) void td_gw(ctx *c, smrow *rows, int *n, ref u, char k)
{
    size_t mark = c->used;
    int m = 0;
    bool out;
    for (int i = 0; i < *n; i++) {                       /* a '?' row (CAS 030) shown to sm_row as '!', so it's once */
        rows[i].gw |= 2;
        if (rows[i].op == '?') rows[i].op = '!', rows[i].gw |= 4;
    }
    td_rows(c, rows, n, u, k);
    out = c->st == CASIM_NO_ROOM;
    if (out) c->st = CASIM_OK;
    for (int i = 0; i < *n; i++) {
        if (rows[i].gw & 4) rows[i].op = '?';
        if (rows[i].gw & 2) rows[i].gw &= 1, rows[m++] = rows[i];
        else if (!out) rows[i].gw = 1, rows[m++] = rows[i];
    }
    if (out) td_drop(c, mark);
    *n = m;
}

/* CAS 037: a sum over its content, else itself: 2×Z-1 and 1-2×Z are both Z-1÷2 (the content's sign is the first
   term's), so a row compares whatever multiple of u it spells */
static ref td_prim(ctx *c, ref u)
{
    rat q;
    ref p;
    if (nd(c, u)->kind != K_ADD || (q = content(c, u), rat_is(&q, 1, 1))) return u;
    p = sum_div(c, u, &q, content_mark(c, u, &q));
    return p && p != SPARE ? p : u;
}

/* CAS 037: whether a row already says base u ≠ 0 whole, expanded and over its content (the ratio's rows spell
   (Z-1)×Y as -Y+Y×Z, 1-Z as Z-1 and 2×Z-1 as Z-1÷2) */
static __attribute__((noinline)) bool td_zsaid(ctx *c, const smrow *rows, int n, ref u)
{
    size_t mark = c->used;
    ref U = td_prim(c, expand_fully(c, ib_canon(c, u)));
    bool said = false;
    for (int i = 0; i < n && !said && c->st == CASIM_OK; i++)
        said = (rows[i].op == '!' || rows[i].op == '?') && is_k(c, rows[i].r, 0, 1) &&
               cmp(c, td_prim(c, expand_fully(c, rows[i].l)), U) == 0;
    if (c->st != CASIM_OK) c->st = CASIM_OK, said = false;
    td_drop(c, mark);
    return said;
}

/* CAS 037: whether the divisor u, linear in K alone, is 0 at a whole K in the sum's range (pf_rmake: a new call to
   rat_make moves lm_sum's host frame) */
static __attribute__((noinline)) bool td_kzero(ctx *c, const smsum *S, ref u)
{
    size_t mark = c->used;
    rat *lin, r;
    bool z = sm_poly(c, u, S->var, &lin) && pdeg(lin) == 1 && pf_rmake(&r, -lin[0].p * lin[1].q, lin[0].q * lin[1].p) &&
             r.q == 1 && sm_in(S, r.p);
    if (c->st != CASIM_OK) c->st = CASIM_OK, z = false;
    td_drop(c, mark);
    return z;
}

/* CAS 037: a typed divisor in K alone that the expanded summand lost (canon cancelled it), 0 at a whole K in range:
   the sum has no value from there (the partfrac route finds the ones it keeps). Read before the closed form, while
   the arena is low */
static __attribute__((noinline)) bool td_kq(ctx *c, const smsum *S)
{
    tdset T;
    tdc D;
    size_t mark = c->used;
    bool hit = false;
    if (!S->ilo || !td_raw(c, S->raw, &T, S->var)) {
        if (c->st != CASIM_OK) c->st = CASIM_OK;
        td_drop(c, mark);
        return false;
    }
    for (int r = 0; r < T.n && !hit && c->st == CASIM_OK; r++)
        if (T.k[r] == 'q' && td_entry(c, &T, r, &D, -1))
            for (int i = 0; i < D.n && !hit && c->st == CASIM_OK; i++)
                hit = !ib_den(c, S->e, D.u[i]) && td_kzero(c, S, D.u[i]);
    if (c->st != CASIM_OK) c->st = CASIM_OK, hit = false;
    td_drop(c, mark);
    return hit;
}

/* CAS 037: whether exponent e (raw; 0 under ÷, always) is negative for some whole K from lo: at lo, lo+1 or lo+2,
   or falling linearly from lo */
static __attribute__((noinline)) bool td_eneg(ctx *c, const smsum *S, ref e)
{
    size_t mark = c->used;
    ref v[3];
    bool neg = false;
    if (!e) return true;
    if (!S->ilo) return false;
    e = ib_canon(c, e);
    for (int i = 0; i < 3 && c->st == CASIM_OK; i++) {
        v[i] = ib_at(c, e, S->var, sm_int(c, S->a + i));
        neg = neg || (c->st == CASIM_OK && const_sign(c, v[i]) < 0);
    }
    if (!neg && c->st == CASIM_OK) {
        ref d = ib_canon(c, add2(c, v[1], ib_neg(c, v[0])));
        neg = c->st == CASIM_OK && const_sign(c, d) < 0 && cmp(c, d, ib_canon(c, add2(c, v[2], ib_neg(c, v[1])))) == 0;
    }
    if (c->st != CASIM_OK) c->st = CASIM_OK, neg = false;
    td_drop(c, mark);
    return neg;
}

/* CAS 035: the typed summand's conditions as rows (gate: the answer's first part, none when it diverges);
   direct: summed term by term, a condition in K decided at each K, as each term is */
static __attribute__((noinline, cold)) void td_sum(ctx *c, const smsum *S, ref sum, bool gate, smrow *rows, int *n,
                                             bool direct)
{
    tdset T;
    tdc D;
    bool fail = false, unk = false;
    size_t mark0 = c->used;
    int was0 = *n;
    if (!td_raw(c, S->raw, &T, direct ? -1 : S->var)) {
        if (c->st == CASIM_OK) td_drop(c, mark0);
        return;
    }
    for (int r = 0; r < T.n && c->st == CASIM_OK; r++) {
    /* direct, an entry in K: canon reads it with each K put in, so td_canon splits each value as a typed one, and an
       exponent in K is read too (abacus #11517: 1÷COS(Z)^K, 1÷(-EXP(-20000))^K, Y^K×Y^(-K)) */
    bool hk = direct && (raw_has_var(c, T.u[r], S->var) || (T.e[r] && raw_has_var(c, T.e[r], S->var)));
    bool z = T.k[r] == 'z';
    if (T.k[r] == 'q' || (z && (!td_eneg(c, S, T.e[r]) || td_zsaid(c, rows, *n, T.u[r])))) continue;
    for (int64_t kk = S->a; kk <= (hk ? S->b : S->a) && c->st == CASIM_OK; kk++) {
    size_t mark = c->used;
    int was = *n;
    bool ok;
    if (hk) c->sub_var = S->var, c->sub_val = sm_int(c, kk);
    ok = td_entry(c, &T, r, &D, -1);
    c->sub_val = 0, c->sub_var = -1;
    if (!ok) return;
    for (int i = 0; i < D.n && c->st == CASIM_OK; i++) {
        ref u = D.u[i];
        char k = D.k[i];
        int st;
        if (k == 'q') continue;                                     /* td_kq's */
        if (any_letter(c, u)) {
            if (td_said(c, rows, *n, u, k)) continue;
            if (!gate || !td_gated(c, sum, u, k, S->var)) td_rows(c, rows, n, u, k);    /* CAS 037: a 'z' too */
            else if (!S->inf && !S->ihi && (!z || !T.e[r] || (nd(c, T.e[r])->kind == K_VAR && S->a < 0)))
                td_gw(c, rows, n, u, k);        /* CAS 036; a 'z' gives way only as 036's u^K or divisor */
            continue;
        }
        if (z) continue;
        st = td_const(c, u, k);
        if (st == 1) fail = true;
        else if (st == 2 && !(gate && td_gated(c, sum, u, k, S->var))) unk = true;
    }
    if (c->st == CASIM_OK && *n == was) td_drop(c, mark);         /* no row: nothing points into it (each K's too) */
    }
    }
    if (c->st == CASIM_OK && (fail || unk)) c->st = fail ? CASIM_UNDEFINED : CASIM_UNDECIDED;
    if (c->st == CASIM_OK && *n == was0) td_drop(c, mark0);
}

/* closed: rule 7's sum was past out, so a closed form instead (rule 4b), its rows saying where it holds; *direct when
   rule 7's sum was the answer */
static __attribute__((noinline)) casim_status do_sum_(const char *eqn, int var, const char *lo, const char *hi, int angle,
                                                      char *out, size_t cap, void *arena, size_t arena_cap, bool rtl,
                                                      bool closed, bool *direct)
{
    ctx c;
    smsum S;
    smgroup G[SM_GROUPS];
    ref R[SM_TERMS], sum, T = 0;
    char *pf[SM_TERMS];
    size_t ocap = cap < SLOT ? cap : SLOT, top = arena_cap;
    int ng = 0, nr = 0, dir = 0, nrows = 0;
    smrow rows[SM_ROWS];
    bool swung;
    if (cap) out[0] = '\0';
    if (!eqn || !lo || !hi) return CASIM_BAD_ARG;
    if (var < 0 || var > 25 || angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    memset(&S, 0, sizeof S);
    S.var = var, S.eqn = eqn;
    S.inf = !strcmp(hi, "\xe2\x88\x9e");
    if (!strcmp(lo, "\xe2\x88\x9e") || !strcmp(lo, "-\xe2\x88\x9e") || !strcmp(hi, "-\xe2\x88\x9e")) return CASIM_BAD_ARG;
    /* rule 5 first: each rational term's n÷d through partfrac, on the whole arena but the texts kept at its top */
    for (int r = 0;; r++) {
        size_t len, at;
        char *buf;
        casim_status st;
        start(&c, eqn, angle, arena, top > IB_TEXT ? top - IB_TEXT : 0);
        c.rtl = rtl;
        sm_read(&c, &S, eqn, lo, hi);
        if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
        if (S.ilo && S.ihi && S.b < S.a) return finish(&c, small(&c, C_0), out, ocap);   /* rule 2: none */
        if (!S.inf && !(S.ilo && S.ihi)) {
            /* symbolic bounds a known whole number apart: hi < lo is the empty sum too (N+2 to N) */
            ref span = ib_canon(&c, add2(&c, S.hi, ib_neg(&c, S.lo)));
            if (c.st == CASIM_OK && is_num(&c, span) && val(&c, span)->q == 1 && val(&c, span)->p < 0)
                return finish(&c, small(&c, C_0), out, ocap);
        }
        if (S.ilo && S.ihi && (uint64_t)S.b - (uint64_t)S.a < SM_DIRECT && !closed)
            return *direct = true, sum = sm_direct(&c, &S), td_sum(&c, &S, sum, true, rows, &nrows, true),
                   sm_print(&c, sum, 0, rows, nrows, out, ocap);                    /* CAS 035 */
        if (r == 0 && !sm_typed_ok(&c, S.raw, S.f, var) && c.st == CASIM_OK) c.st = CASIM_NO_CLOSED_FORM;
        if (r == 0 && c.st == CASIM_OK && td_kq(&c, &S)) c.st = CASIM_UNDEFINED;          /* CAS 037 */
        ng = nr = 0;
        if (c.st == CASIM_OK) sm_split(&c, S.e, var, G, &ng, R, &nr);
        if (c.st == CASIM_OK && nr && !S.ilo) c.st = CASIM_NO_CLOSED_FORM;        /* rule 2: it would divide by lo */
        /* a telescoped form over fewer terms than its shifts can name a pole outside the range (rule 7) */
        if (c.st == CASIM_OK && nr && closed && (uint64_t)S.b - (uint64_t)S.a < SM_SHIFT) c.st = CASIM_TOO_LONG;
        if (c.st != CASIM_OK) return finish(&c, SPARE, out, ocap);
        if (r == nr) break;
        buf = (char *)arena + top - IB_TEXT;
        if (top < 2 * IB_TEXT + SLOT || !sm_frac(&c, R[r], var, buf, IB_TEXT))
            return c.st = c.st == CASIM_OK ? CASIM_NO_ROOM : c.st, finish(&c, SPARE, out, ocap);
        len = strlen(buf) + 1;
        memmove((char *)arena + top - len, buf, len);
        at = top - len - SLOT;
        st = do_partfrac((char *)arena + top - len, var, angle, (char *)arena + at, SLOT, arena, at, false);
        if (st == CASIM_TOO_LONG) st = CASIM_NO_ROOM;
        else if (st == CASIM_PARTIAL) st = CASIM_OK;
        else if (st != CASIM_OK && st != CASIM_NO_ROOM && st != CASIM_UNDEFINED) st = CASIM_NO_CLOSED_FORM;
        if (st != CASIM_OK) return st;
        len = strlen((char *)arena + at) + 1;
        memmove((char *)arena + top - len, (char *)arena + at, len);
        top -= len;
        pf[r] = (char *)arena + top;
    }
    /* the sum, in what's left */
    start(&c, eqn, angle, arena, top);
    c.rtl = rtl;
    sm_read(&c, &S, eqn, lo, hi);
    ng = nr = 0;
    if (c.st == CASIM_OK) sm_split(&c, S.e, var, G, &ng, R, &nr);
    if (c.st == CASIM_OK && nr) T = sm_rational(&c, &S, R, nr, pf, G, &ng);
    swung = c.st == CASIM_OK;                   /* an UNDEFINED from here on is rule 8's swing, not a pole */
    sum = c.st == CASIM_OK ? sm_groups(&c, &S, G, ng, &dir) : SPARE;
    if (c.st == CASIM_UNDEFINED && S.inf && swung) {
        /* a swing beside a letter group: the letter can outgrow it (X^K+(-2)^K at X = 2), so not proven */
        bool letter = false;
        for (int gi = 0; gi < ng; gi++) letter = letter || (G[gi].B && sm_letter(&c, G[gi].B));
        if (letter) c.st = CASIM_UNDECIDED;
    }
    if (c.st == CASIM_OK && !dir) sum = expand_fully(&c, ib_canon(&c, sum));
    if (c.st == CASIM_OK && !dir && T) sum = ib_canon(&c, add2(&c, sum, T));
    if (c.st == CASIM_OK && !dir) sum = sm_cancel(&c, &S, G, ng, sum, ocap);   /* CAS 031: the common factor */
    if (c.st == CASIM_OK) sm_rows(&c, &S, G, ng, dir ? small(&c, C_0) : sum, rows, &nrows);
    if (c.st == CASIM_OK) td_sum(&c, &S, sum, !dir, rows, &nrows, false);           /* CAS 035 */
    return sm_print(&c, sum, dir, rows, nrows, out, ocap);
}

/* rule 7 first: whole bounds at most 64 apart are summed term by term; when that sum doesn't fit out, the closed
   form and its rows (rule 4b: X+X^2+X^3 needs no row), and TOO_LONG when there's none. A closed form that ran out of
   room is NO_ROOM (abacus #8506: S1848, 3 to 33, answers at 9,500 B) */
static __attribute__((noinline)) casim_status do_sum(const char *eqn, int var, const char *lo, const char *hi, int angle,
                                                     char *out, size_t cap, void *arena, size_t arena_cap, bool rtl)
{
    bool direct = false;
    casim_status st = do_sum_(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, rtl, false, &direct);
    if (st != CASIM_TOO_LONG || !direct) return st;
    st = do_sum_(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, rtl, true, &direct);
    if (st != CASIM_OK && cap) out[0] = '\0';
    return st == CASIM_OK || st == CASIM_NO_ROOM ? st : CASIM_TOO_LONG;
}

static __attribute__((noinline)) casim_status sum_(const char *eqn, int var, const char *lo, const char *hi, int model, int angle,
                         char *out, size_t cap, void *arena, size_t arena_cap)
{
    if (cap) out[0] = '\0';
    if (!model_ok(model)) return CASIM_BAD_ARG;
    return do_sum(eqn, var, lo, hi, angle, out, cap, arena, arena_cap, model == CASIM_MODEL_STU);
}

casim_status casim_sum(const char *eqn, int var, const char *lo, const char *hi, int model, int angle, char *out,
                       size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(sum_(eqn, var, lo, hi, model, angle, out, cap, arena, arena_cap), out, cap);
}

/* ---- the equations pw refuses (unit CAS 057, work/057-equations.md) ----
   After pw refuses a text (NOT_POLYNOMIAL, NOT_NUMERIC), eq_run reads it again: var in a divisor, under a square root,
   in ABS, or in one EXP, ALOG, LN, LOG or base power (§1's shapes). Up to two square roots are read exactly in a tower
   over Q(var) (tw): the norm's real roots are candidates, each kept only where the element is 0 exactly and dropped
   only where it is shown not 0 (tw_sgn), UNDECIDED otherwise. One function of var (a kernel) is solved as a polynomial
   in it and inverted (eq_kern, kn_back). Every answer is read against the typed text's conditions (eq_dom, eq_conds).
   Letters as coefficients go through CAS 038 and 041's solve (ls_poly), with rows. It all runs only after solve has
   refused, so it is compiled for size (cold). */
#define EQF __attribute__((noinline, cold))
#define EQC __attribute__((cold))
typedef struct { ipoly p[5]; } tw;              /* (p0 + p1 s1 + p2 s2 + p3 s1 s2) ÷ p4, s_i = √U_i ≥ 0 */
typedef struct {
    int var, ns, n, left;
    int8_t depth;
    uint8_t cxs;                                /* CAS 067: bit d: cx as eq_tree's caller had it, at depth d */
    ref typed;                                  /* CAS 067: the line as typed */
    tw U[2];
    bool letters, done, ident;
    uint8_t abd;                                /* CAS 065: bit d: ab where eq_tree began at depth d */
    uint8_t lvl;                                /* the most surds a solved tower held */
    uint8_t free;                               /* CAS 059: the degree left that is shown to have no real root */
    uint8_t split;                              /* CAS 059: factors solved apart (a product's, A(X)×P(t) as 2) */
    uint8_t cx;                                 /* CAS 062: the factor's complex roots too; off inside an EXP or ABS */
    uint8_t cxb;                                /* CAS 062: bit 0: the complex bit, on; CAS 065: bit d: cx at depth d */
    uint8_t ab;                                 /* CAS 062: the tower read an ABS, surd i as bit i: the line stays real */
    uint8_t n0;                                 /* CAS 062: the answers a LN line's own reduction starts at */
    uint8_t bu;                                 /* CAS 064: 1 the kernel read in base u, 2 the arena had run out before;
                                                   4 read in base u in this solve, 8 base u off, 16 starved at its start */
    out_t *w;
    cdset S;
    ref rs;                                     /* iroot[SOLVE_DEG]: irr 3 is a tree, x[i] */
    ref x[SOLVE_DEG];
    ipoly m4;                       /* m4: a biquadratic's quartic (its roots' minimal polynomial) */
} eqw;

static EQC bool ipz(const ipoly *p) { return p->n <= 0 && p->a[0] == 0; }
static EQC void ip_int(ipoly *p, int64_t v) { memset(p, 0, sizeof *p), p->a[0] = v; }
static EQC void ip_trim(ipoly *p) { while (p->n > 0 && p->a[p->n] == 0) p->n--; }
static EQF bool ip_mul(ctx *c, ipoly *a, const ipoly *b)
{
    if (ipz(a) || ipz(b)) return ip_int(a, 0), true;
    if (!ipmul(a, b)) return c->st = CASIM_NO_ROOM, false;
    return true;
}
static EQF bool ip_add(ctx *c, ipoly *a, const ipoly *b, int s)
{
    int n = a->n > b->n ? a->n : b->n;
    for (int i = 0; i <= n; i++) {
        int64_t x = i <= a->n ? a->a[i] : 0, y = i <= b->n ? b->a[i] : 0;
        if (s < 0 ? __builtin_sub_overflow(x, y, &a->a[i]) : __builtin_add_overflow(x, y, &a->a[i])) return c->st = CASIM_NO_ROOM, false;
    }
    a->n = n, ip_trim(a);
    return true;
}
static EQF tw *tw_new(ctx *c)
{
    ref r = grab(c, sizeof(tw));
    tw *t;
    if (!r) return NULL;
    t = (tw *)(void *)nd(c, r);
    memset(t, 0, sizeof *t), t->p[4].a[0] = 1;
    return t;
}
static EQF void tw_norm(tw *t)
{
    int64_t g = 0;
    for (int i = 0; i < 5; i++)
        for (int k = 0; k <= t->p[i].n; k++) g = gcd64(g, t->p[i].a[k]);
    if (g == 0) return;
    if (g < 0) g = -g;
    if (t->p[4].a[t->p[4].n] < 0) g = -g;
    for (int i = 0; i < 5; i++)
        for (int k = 0; k <= t->p[i].n; k++) t->p[i].a[k] /= g;
}
static EQC bool tw_is0(const tw *t) { return ipz(&t->p[0]) && ipz(&t->p[1]) && ipz(&t->p[2]) && ipz(&t->p[3]); }

static EQF bool tw_mul(ctx *c, eqw *W, tw *o, const tw *a, const tw *b)
{
    typedef struct { ipoly r[4][3], t, d; } sc;
    size_t mark = c->used;
    ref g;
    sc *z;
    bool h2 = false, h1 = false;
    if (!W->ns) {                                       /* no surd yet: two quotients of polynomials */
        ipoly p = a->p[0], d = a->p[4];
        if (!ip_mul(c, &p, &b->p[0]) || !ip_mul(c, &d, &b->p[4])) return false;
        memset(o, 0, sizeof *o), o->p[0] = p, o->p[4] = d;
        tw_norm(o);
        return true;
    }
    if (!(g = grab(c, sizeof(sc)))) return false;
    z = (sc *)(void *)nd(c, g), memset(z, 0, sizeof *z);
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            if (ipz(&a->p[i]) || ipz(&b->p[j])) continue;
            z->t = a->p[i];
            if (!ip_mul(c, &z->t, &b->p[j]) || !ip_add(c, &z->r[(i & 1) + (j & 1)][(i >> 1) + (j >> 1)], &z->t, 1)) return false;
        }
    z->d = a->p[4];
    if (!ip_mul(c, &z->d, &b->p[4])) return false;
    for (int i = 0; i < 3; i++) h2 = h2 || !ipz(&z->r[i][2]);
    if (h2) {
        const tw *u = &W->U[1];
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 2; j++) if (!ip_mul(c, &z->r[i][j], &u->p[4])) return false;
        if (!ip_mul(c, &z->d, &u->p[4])) return false;
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 2; j++) {
                z->t = z->r[i][2];
                if (!ip_mul(c, &z->t, &u->p[j]) || !ip_add(c, &z->r[i + j][0], &z->t, 1)) return false;
            }
    }
    for (int i = 2; i < 4; i++) h1 = h1 || !ipz(&z->r[i][0]) || !ipz(&z->r[i][1]);
    if (h1) {
        const tw *u = &W->U[0];
        if (!ip_mul(c, &z->d, &u->p[4])) return false;
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++)
                if (!ip_mul(c, &z->r[i][j], &u->p[4]) || !ip_mul(c, &z->r[i + 2][j], &u->p[0]) ||
                    !ip_add(c, &z->r[i][j], &z->r[i + 2][j], 1)) return false;
    }
    o->p[0] = z->r[0][0], o->p[1] = z->r[1][0], o->p[2] = z->r[0][1], o->p[3] = z->r[1][1], o->p[4] = z->d;
    tw_norm(o);
    c->used = mark;
    return true;
}

static EQF bool tw_add(ctx *c, tw *a, const tw *b)
{
    size_t mark = c->used;
    ref g;
    ipoly *ma, *mb, *t;
    if (tw_is0(b)) return true;
    if (tw_is0(a)) return *a = *b, true;
    if (!(g = grab(c, 3 * sizeof(ipoly)))) return false;
    ma = (ipoly *)(void *)nd(c, g), mb = ma + 1, t = ma + 2;
    ip_int(ma, 1), ip_int(mb, 1);
    if (memcmp(&a->p[4], &b->p[4], sizeof(ipoly)) != 0) {
        if (b->p[4].n >= 1 && div_poly(&a->p[4], &b->p[4], t)) *mb = *t;
        else if (a->p[4].n >= 1 && div_poly(&b->p[4], &a->p[4], t)) *ma = *t;
        else *ma = b->p[4], *mb = a->p[4];
    }
    if (!ip_mul(c, &a->p[4], ma)) return false;
    for (int i = 0; i < 4; i++) {
        *t = b->p[i];
        if (!ip_mul(c, &a->p[i], ma) || !ip_mul(c, t, mb) || !ip_add(c, &a->p[i], t, 1)) return false;
    }
    tw_norm(a);
    c->used = mark;
    return true;
}

static void tw_conj(tw *o, const tw *a, int lev)            /* s_lev -> -s_lev */
{
    *o = *a;
    for (int i = 0; i < 4; i++)
        if (i >> (lev - 1) & 1) for (int k = 0; k <= o->p[i].n; k++) o->p[i].a[k] = -o->p[i].a[k];
}
/* the norm of a down to Q(X), and (inv) its cofactor; false: refused (zero norm leaves it 0) */
static EQF bool tw_normal(ctx *c, eqw *W, const tw *a, tw *nm, tw *cof)
{
    tw *t = tw_new(c), *u = tw_new(c);
    if (!t || !u) return false;
    *nm = *a;
    if (cof) memset(cof, 0, sizeof *cof), cof->p[0].a[0] = cof->p[4].a[0] = 1;
    for (int l = 2; l >= 1; l--) {
        if (l == 2 ? ipz(&nm->p[2]) && ipz(&nm->p[3]) : ipz(&nm->p[1])) continue;
        tw_conj(t, nm, l);
        if (!tw_mul(c, W, u, nm, t)) return false;
        *nm = *u;
        if (cof) { if (!tw_mul(c, W, u, cof, t)) return false; *cof = *u; }
    }
    return true;
}
static EQF bool tw_inv(ctx *c, eqw *W, tw *a)
{
    size_t mark = c->used;
    tw *nm, *cof, *r;
    if (ipz(&a->p[1]) && ipz(&a->p[2]) && ipz(&a->p[3])) {
        ipoly t = a->p[0];
        if (ipz(&t)) return false;
        a->p[0] = a->p[4], a->p[4] = t;
        tw_norm(a);
        return true;
    }
    nm = tw_new(c), cof = tw_new(c), r = tw_new(c);
    if (!r || !tw_normal(c, W, a, nm, cof)) return false;
    if (ipz(&nm->p[0])) return false;
    {
        ipoly t = nm->p[0];
        nm->p[0] = nm->p[4], nm->p[4] = t;
    }
    tw_norm(nm);
    if (!tw_mul(c, W, r, cof, nm)) return false;
    *a = *r;
    c->used = mark;
    return true;
}

static EQF bool tw_read(ctx *c, eqw *W, ref r, tw *o);

/* u holds a root, LN or LOG of var, so it isn't real at every real X. The answers read off an EXP or ABS of it by the rules
   of real numbers leave out real X then, and under the bit they are refused: EXP(SQRT(X))=1 holds at X=-4π^2 too (CAS
   066), ABS(SQRT(X))=2 at X=-4 (abacus #28103). |u| = 0 is u = 0 and stays */
static EQF bool eq_irr(ctx *c, ref u, int var)
{
    const node *x = nd(c, u);
    if (!contains(c, u, var) || x->kind == K_VAR) return false;
    if (x->kind == K_ADD || x->kind == K_MUL) {
        for (int i = 0; i < x->n; i++) if (eq_irr(c, list(c, x->a)[i], var)) return true;
        return false;
    }
    if (x->kind == K_POW ? eq_irr(c, x->b, var) || (is_num(c, x->b) && val(c, x->b)->q > 1) : x->id == F_LN || x->id == F_LOG) return true;
    return eq_irr(c, x->a, var);
}
static EQF bool eq_realu(ctx *c, const eqw *W, ref u)
{
    if (!(W->cxb & 1) || !eq_irr(c, u, W->var)) return true;
    return c->st = CASIM_NOT_POLYNOMIAL, false;
}
/* the surd √u (ab: ABS(u)) as s_i; its index, or -1 */
static EQF int tw_surd(ctx *c, eqw *W, ref u, bool ab)
{
    tw *t, *q;
    if (!(t = tw_new(c)) || !tw_read(c, W, u, t)) return -1;
    if (ab) {
        if (!(q = tw_new(c)) || !tw_mul(c, W, q, t, t)) return -1;
        *t = *q;
    }
    for (int i = 0; i < W->ns; i++) if (memcmp(&W->U[i], t, sizeof *t) == 0) return i;      /* one radicand, one root */
    if (W->ns == 2) return -1;
    if (W->ns == 0 && !ipz(&t->p[1])) return -1;
    W->U[W->ns] = *t;
    return W->ns++;
}

static EQF bool tw_read(ctx *c, eqw *W, ref r, tw *o)
{
    const node *x = nd(c, r);
    bool ok = false;
    tw *t, *q;
    size_t mark = c->used;
    memset(o, 0, sizeof *o), o->p[4].a[0] = 1;
    if (c->st != CASIM_OK || !enter(c)) return false;
    switch (x->kind) {
    case K_NUM: o->p[0].a[0] = val(c, r)->p, o->p[4].a[0] = val(c, r)->q, ok = true; break;
    case K_VAR: if (x->id == W->var) o->p[0].n = 1, o->p[0].a[1] = 1, ok = true; break;
    case K_ADD:
    case K_MUL:
        if (!(t = tw_new(c))) break;
        if (x->kind == K_MUL) o->p[0].a[0] = 1;
        ok = true;
        for (int i = 0; i < x->n && ok; i++) {
            size_t m2 = c->used;
            ok = tw_read(c, W, list(c, x->a)[i], t);
            if (!ok) break;
            if (x->kind == K_ADD) ok = tw_add(c, o, t);
            else if ((q = tw_new(c)) && (ok = tw_mul(c, W, q, o, t))) *o = *q;
            else ok = false;
            if (c->st == CASIM_OK) c->used = m2;
        }
        break;
    case K_POW: {
        rat e;
        long m;
        if (!is_num(c, x->b)) break;
        e = *val(c, x->b), m = (long)(e.p < 0 ? -e.p : e.p);
        if (e.q > 2 || m > SOLVE_DEG) break;
        if (e.q == 1) ok = tw_read(c, W, x->a, o), m--;     /* the base in place: its powers only past the first */
        else {
            int i = tw_surd(c, W, x->a, false);
            if (i < 0) break;
            ip_int(&o->p[1 << i], 1), m = (m - 1) / 2, ok = true;
        }
        if (ok && m > 0) {
            if (!(t = tw_new(c)) || !(q = tw_new(c))) break;
            *t = e.q == 1 ? *o : W->U[W->ns - 1];
            if (e.q != 1) for (int i = 0; i < W->ns; i++) if (!ipz(&o->p[1 << i])) *t = W->U[i];
            for (long k = 0; k < m && ok; k++) if ((ok = tw_mul(c, W, q, o, t))) *o = *q;
        }
        if (ok && e.p < 0) ok = tw_inv(c, W, o);
        break;
    }
    case K_FN:
        if (x->id == F_ABS && (!(W->cxb & 1) || !eq_irr(c, x->a, W->var))) {
            int i = tw_surd(c, W, x->a, true);
            if (i >= 0) ip_int(&o->p[1 << i], 1), ok = true, W->ab |= (uint8_t)(1 << i);   /* CAS 062: the line has an ABS */
        }
        break;
    default: break;
    }
    c->depth--;
    if (c->st == CASIM_OK) c->used = mark;
    return ok && c->st == CASIM_OK;
}

/* CAS 062 (work/062-status.md), defined after the wide integers */
#define CXB(c) (((c)->nm & NM_CX) && REL(c) < 4)
static EQF int eq_twat(ctx *c, eqw *W, const tw *E, int was, const iroot *x, const ipoly *m);
static EQF int eq_twlf(ctx *c, eqw *W, const tw *E, int was, const iroot *x, const ipoly *m);
static EQF int eq_twmn(ctx *c, eqw *W, const tw *E, int was, const iroot *x);
static EQF int eq_typed(ctx *c, eqw *W, ref e, const iroot *x);
static EQF int eq_val(ctx *c, const eqw *W, ref g, const iroot *x);
static EQF int eq_cxnz(ctx *c, eqw *W, ref g, char k, const iroot *x, tw *t);
static EQF int eq_twim(ctx *c, eqw *W, const tw *E, int lev, const iroot *x, const ipoly *m);

/* root x's minimal polynomial over Q, primitive; false where it isn't known */
static EQF bool eq_min(const eqw *W, const iroot *x, ipoly *m)
{
    int64_t g;
    ip_int(m, 0);
    if (x->irr == 0) m->n = 1, m->a[1] = x->q, m->a[0] = -x->p;
    else if (x->irr == 1) m->n = 2, m->a[2] = x->D * x->D, m->a[1] = -2 * x->A * x->D, m->a[0] = x->A * x->A - x->B * x->B * x->r;
    else if (x->irr >= BQ_C) return *m = W->m4, true;
    else return false;
    g = gcd64(gcd64(m->a[0], m->a[1]), m->a[2]);
    if (g < 0) g = -g;
    for (int i = 0; i <= m->n; i++) m->a[i] /= g;
    return true;
}
/* f's sign at x: 0 exactly (x's minimal polynomial divides f), else by value past 8 times its bound; 2 undecided */
static EQF int ip_sgn(const ipoly *f, const iroot *x, const ipoly *m)
{
    ipoly q;
    abn s, M, dM, at = abn_abs(&x->v), e = in_err(x), k, g;
    if (f->n <= 0) return f->a[0] > 0 ? 1 : f->a[0] < 0 ? -1 : 0;
    if (div_poly(f, m, &q)) return 0;
    s = abn_of(f->a[f->n]), M = abn_abs(&s), dM = abn_zero();
    for (int i = f->n - 1; i >= 0; i--) {
        k = abn_of(f->a[i]);
        if (abn_mul(&s, &s, &x->v) != ABN_OK || abn_add(&s, &s, &k) != ABN_OK) return 2;
        k = abn_abs(&k);
        if (abn_mul(&dM, &dM, &at) != ABN_OK || abn_add(&dM, &dM, &M) != ABN_OK || abn_mul(&M, &M, &at) != ABN_OK ||
            abn_add(&M, &M, &k) != ABN_OK) return 2;
    }
    g = in_u(8 * 4 * (f->n + 1)), k = abn_of(16);
    if (abn_mul(&M, &M, &g) != ABN_OK || abn_mul(&dM, &dM, &e) != ABN_OK || abn_mul(&dM, &dM, &k) != ABN_OK ||
        abn_add(&M, &M, &dM) != ABN_OK) return 2;
    k = abn_abs(&s);
    if (abn_cmp(&k, &M) <= 0) return 2;
    return abn_is_negative(&s) ? -1 : 1;
}
/* a's sign at x (its surds up to lev): 2 undecided, 3 no real value there. CAS 069: tw_inv's conjugate can make p4 0 where
   the typed text has a value. The part above, N, is that value times p4 at every x: where N isn't 0 the text has no value
   either (3), and where it is 0 too, 5: the text itself is read (eq_typed) */
static EQF int tw_sgn(ctx *c, eqw *W, const tw *a, int lev, const iroot *x, const ipoly *m)
{
    size_t mark = c->used;
    int sd = ip_sgn(&a->p[4], x, m), sa, sb, su, s;
    tw *A, *B, *t;
    if (sd == 2) return 2;
    while (lev && ipz(&a->p[lev]) && (lev == 1 || ipz(&a->p[3]))) lev--;     /* no surd of this level: no room for one */
    if (sd && lev == 0) return s = ip_sgn(&a->p[0], x, m), s == 2 ? 2 : s * sd;
    if (!(t = tw_new(c))) return 2;
    if (sd == 0) {
        bool was = c->starved;
        *t = *a, ip_int(&t->p[4], 1);
        s = tw_sgn(c, W, t, lev, x, m);
        if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK, c->starved = was, s = 2;       /* N too large: the text */
        c->used = mark;
        return s == 5 || s % 2 == 0 ? 5 : 3;
    }
    if (!(A = tw_new(c)) || !(B = tw_new(c))) return 2;
    if (lev == 2) A->p[0] = a->p[0], A->p[1] = a->p[1], B->p[0] = a->p[2], B->p[1] = a->p[3];
    else A->p[0] = a->p[0], B->p[0] = a->p[1];
    sa = tw_sgn(c, W, A, lev - 1, x, m);
    if (sa > 1) goto end;
    if (!tw_is0(B)) {
        sb = tw_sgn(c, W, B, lev - 1, x, m);
        if (sb > 1) { sa = sb; goto end; }
        su = tw_sgn(c, W, &W->U[lev - 1], lev - 1, x, m);
        if (su > 1 || su < 0) { sa = su < 0 ? 3 : su; goto end; }
        if (su == 0) sb = 0;
        if (sa == 0) sa = sb;
        else if (sb != 0 && sb != sa) {                 /* A and B√U of unlike sign: |A|^2 against B^2 U */
            for (int i = 0; i < 4; i++) t->p[i] = A->p[i];
            ip_int(&t->p[4], 1);
            for (int i = 0; i < 2; i++) t->p[i + (lev == 2 ? 2 : 1)] = i && lev == 1 ? t->p[3] : B->p[i];
            tw_conj(A, t, lev);
            if (!tw_mul(c, W, B, t, A)) return 2;
            s = tw_sgn(c, W, B, lev - 1, x, m);
            sa = s > 1 ? s : sa * s;
        }
    }
end:
    c->used = mark;
    return sa > 1 ? sa : sa * sd;
}

static EQC iroot *eq_rs(ctx *c, const eqw *W) { return (iroot *)(void *)nd(c, W->rs); }
static EQF void eq_put(ctx *c, eqw *W, iroot z, ref x)
{
    iroot *rs = eq_rs(c, W);
    z.mult = 1;
    for (int i = 0; i < W->n; i++)
        if (z.irr == 3 ? rs[i].irr == 3 && cmp(c, W->x[i], x) == 0
                       : rs[i].irr == z.irr && rs[i].p == z.p && rs[i].q == z.q && rs[i].A == z.A && rs[i].B == z.B && rs[i].r == z.r && rs[i].D == z.D)
            return;
    if (W->n == SOLVE_DEG) { c->st = CASIM_NO_ROOM; return; }
    W->x[W->n] = x, rs[W->n++] = z;
}
static EQF void eq_puttree(ctx *c, eqw *W, ref x)
{
    iroot z = {3, 0, 1, 0, 0, 0, 1, 1, {{0}}};
    abn b;
    if (c->st != CASIM_OK) return;
    if (is_num(c, x) && val(c, x)->p < SOLVE_COEF && val(c, x)->p > -SOLVE_COEF && val(c, x)->q < SOLVE_COEF) {
        iroot one[1];
        int n = 0;
        rational_root(one, &n, val(c, x)->p, val(c, x)->q, 1);
        eq_put(c, W, one[0], 0);
        return;
    }
    {
        ref v = expand_fully(c, x);
        if (c->st != CASIM_OK) return;
        if (is_num(c, v) && !is_num(c, x)) { eq_puttree(c, W, v); return; }
        x = v;
    }
    if (s_eval(c, x, &z.v, &b, S_DEEP) != CV_OK) z.B = 0;       /* no value: B marks it (ordering refuses) */
    else z.B = 1;
    eq_put(c, W, z, x);
}
static EQF ref iroot_tree(ctx *c, const iroot *x)
{
    ref t;
    if (x->irr == 0) return ir_rat(c, x->p, x->q);
    t = add2(c, ir_rat(c, x->A, x->D), mul2(c, ir_rat(c, x->B, x->D), power(c, ir_rat(c, x->r, 1), small(c, C_HALF))));
    return ib_canon(c, t);
}
/* f's real roots (linear and quadratic factors, a biquadratic, a pure power) into out; the degree left */
static EQF int eq_roots(ctx *c, eqw *W, ipoly *f, iroot *out, int *nr, ref pw_[2], int *npw)
{
    ref ws, dq;
    solve_ws *s;
    ipoly *orig;
    int zero = 0, ncx = 0, terms = 0;
    size_t mark = c->used;
    ref og = grab(c, sizeof(ipoly));
    *nr = 0, *npw = 0;
    if (!og) return 0;
    orig = (ipoly *)(void *)nd(c, og), *orig = *f;
    ws = grab(c, sizeof(solve_ws)), dq = grab(c, SOLVE_DIVS * sizeof(int32_t));
    if (c->st != CASIM_OK) return 0;
    s = (solve_ws *)(void *)nd(c, ws);
    for (int i = 0; i <= f->n; i++) terms += f->a[i] != 0;
    while (f->n >= 1 && f->a[0] == 0) memmove(f->a, f->a + 1, (size_t)f->n * sizeof f->a[0]), f->n--, zero++;
    s->nfac = 0;
    factors(c, f, s, (int32_t *)(void *)nd(c, dq));
    if (f->n == 4 && !f->a[1] && !f->a[3] && terms > 2) {
        *orig = *f;
        if (bq_roots(out, nr, f, false, &ncx)) f->n = W->cx ? ncx : 0, W->m4 = *orig;   /* CAS 062: its pairs left */
    }
    if (zero) rational_root(out, nr, 0, 1, 1);
    f->n += fac_roots(s, out, nr, W->cx);
    if (f->n >= 3 && terms == 2 && !zero && *nr == 0) {
        int64_t p = -orig->a[0], q = orig->a[orig->n], g = gcd64(p, q);
        int want;
        if (g < 0) g = -g;
        td_drop(c, mark);
        want = pp_roots(c, terms = orig->n, p / g, q / g, pw_);      /* orig read before its room is reused */
        if (want >= 0) {
            f->n = 0, *npw = want;
            return W->cx ? terms - want : 0;                /* CAS 062: a pure power's other roots, left */
        }
        return f->n;
    }
    c->used = mark;
    return f->n;
}
/* CAS 059: f's distinct real roots, exactly; -1 where the count can't finish (after the wide integers, CAS 052) */
static EQF int ip_nreal(ctx *c, const ipoly *f, bool pos);   /* CAS 061: pos, the roots in (0, ∞) */

static bool eq_clear(ctx *c, ipoly *f)                  /* primitive, positive lead, within solve's bound */
{
    int64_t g = 0;
    for (int i = 0; i <= f->n; i++) g = gcd64(g, f->a[i]);
    if (g < 0) g = -g;
    if (g && f->a[f->n] < 0) g = -g;
    for (int i = 0; i <= f->n && g; i++) {
        f->a[i] /= g;
        if (f->a[i] > SOLVE_COEF || f->a[i] < -SOLVE_COEF) return c->st = CASIM_NO_ROOM, false;
    }
    return true;
}

/* E (a tower element, e read) = 0: its norm's real roots, each kept where E's sign there is 0 exactly */
static EQF bool eq_tower(ctx *c, eqw *W, tw *E, ref e)
{
    size_t mark = c->used;
    tw *nm = tw_new(c);
    ref out, pw_[2];
    iroot *o;
    ipoly f;
    int nr, npw, left, real, was = W->ns;
    if (!nm || !tw_normal(c, W, E, nm, NULL)) return false;
    f = nm->p[0], c->used = mark;                       /* the norm's work given back before the search */
    if (W->n) {
        if (!(out = grab(c, SOLVE_DEG * sizeof(iroot)))) return false;
        o = (iroot *)(void *)nd(c, out);
    } else o = eq_rs(c, W);                             /* the first answers: found in place */
    if (ipz(&f)) return tw_is0(E) ? (W->ident = true) : false;
    if (!eq_clear(c, &f)) return false;
    if (was > W->lvl) W->lvl = (uint8_t)was;
    if (was) W->cx = (W->cxb & 1) && !W->ab;            /* CAS 062: SQRT towers; one with an ABS stays real */
    real = (!(c->nm & NM_CX) || (was && !W->cx)) && f.n >= 4 && !(f.n & 1) ? ip_nreal(c, &f, false) : -1;
    /* CAS 059, and 060 with no surd; not under the bit on a SQRT tower (062) */
    left = eq_roots(c, W, &f, o, &nr, pw_, &npw);
    if (c->st != CASIM_OK) return false;
    if (npw && was) return false;                       /* a pure power's root in a surd: not read exactly here */
    if (f.n < 3 && !W->cx) left = left >= 3 ? left : 0;
    W->left += left;
    if (!real) W->free = (uint8_t)(W->free + left);
    for (int i = 0; i < nr && c->st == CASIM_OK; i++) {
        int s = was ? eq_twmn(c, W, E, was, &o[i]) : 0;
        if (s == 5 && (s = eq_typed(c, W, e, &o[i])) == 4) W->left += o[i].mult;
        if (s == 2) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
        if (s == 0) {
            if (o == eq_rs(c, W)) W->x[W->n] = 0, o[W->n++] = o[i], o[W->n - 1].mult = 1;
            else eq_put(c, W, o[i], 0);
        }
    }
    for (int i = 0; i < npw; i++) eq_puttree(c, W, pw_[2 - npw + i]);
    if (c->st == CASIM_OK && !npw) td_drop(c, mark);
    return c->st == CASIM_OK;
}

/* p, not 0, into f: primitive with a positive lead, as int_gcd takes them; then g = gcd(g, f), a g of 0 being f */
typedef struct { ipoly k, g, h, f, n; } twgw;
static EQF bool eq_shgcd(ctx *c, twgw *G, const ipoly *p)
{
    size_t mark = c->used;
    ipoly *f = &G->f;
    int64_t d = 0;
    ref gw;
    if (ipz(p)) return true;
    *f = *p;
    for (int j = 0; j <= f->n; j++) d = gcd64(d, f->a[j]);
    if ((d < 0) != (f->a[f->n] < 0)) d = -d;
    for (int j = 0; j <= f->n; j++) f->a[j] /= d;
    if (ipz(&G->g)) return G->g = *f, true;
    if (G->g.n < 1 || f->n < 1) return ip_int(&G->g, 1), true;
    if (!(gw = grab(c, sizeof(gcdwork)))) return false;
    if (!int_gcd(&G->g, f, (gcdwork *)(void *)nd(c, gw), &G->h)) return c->st = CASIM_NO_ROOM, false;
    return G->g = G->h, c->used = mark, true;
}
/* CAS 065: E = a + b |u| with a and b in one SQRT s = √U: a factor they share in s, like (s-2)×ABS(X), can have complex
   roots, which aren't read beside an ABS. They are among the common roots of a's and b's norms: those not real are
   counted left */
static EQF bool eq_twsq(ctx *c, eqw *W, const tw *E)
{
    size_t mark = c->used;
    int i = W->ab == 1 ? 1 : 2, j = 3 - i, nr;
    const tw *U = &W->U[j - 1];
    ref gw;
    twgw *G;
    if (W->ns != 2 || W->ab > 2 || (ipz(&E->p[j]) && ipz(&E->p[3])) || !ipz(&U->p[1])) return true;
    if (!(gw = grab(c, sizeof(twgw)))) return false;
    G = (twgw *)(void *)nd(c, gw), ip_int(&G->g, 0);
    for (int k = 0; k <= i; k += i) {
        ipoly *n = &G->n, *h = &G->h;
        *n = E->p[k], *h = E->p[k + j];
        if (!ip_mul(c, n, n) || !ip_mul(c, n, &U->p[4]) || !ip_mul(c, h, h) || !ip_mul(c, h, &U->p[0])) return false;
        for (int q = 0; q <= h->n; q++) h->a[q] = -h->a[q];
        if (!ip_add(c, n, h, 1) || !eq_shgcd(c, G, n)) return false;
    }
    if (G->g.n > 1) nr = ip_nreal(c, &G->g, false), W->left += G->g.n - (nr > 0 ? nr : 0);
    return c->used = mark, c->st == CASIM_OK;
}

static EQF bool ip_diff(const ipoly *f, ipoly *d)       /* f' */
{
    ip_int(d, 0), d->n = f->n > 0 ? f->n - 1 : 0;
    for (int i = 1; i <= f->n; i++) if (__builtin_mul_overflow(f->a[i], i, &d->a[i - 1])) return false;
    return true;
}
/* CAS 065: eq_tower under the bit for a tower with an ABS, which stays real. The polynomial its parts share is solved
   apart, with its complex roots: X^2×ABS(X)+ABS(X) is (X^2+1)×ABS(X). CAS 067: so are the common roots of its
   terms, p_i times its surds, each surd 0 where its own polynomial is: X=±i in ABS(X^2+1)+ABS(X^4-1). The tower reads ABS(X)^2
   as X^2, true for a real X only, so each complex root is a candidate, kept where e itself is 0 there (eq_cx0) and
   counted left where that isn't decided */
static EQF int eq_cx0(ctx *c, const eqw *W, ref g, char k, const iroot *x);
/* k: the common roots of E's terms, and g, if k has two or more: the polynomial its parts share */
static EQF bool eq_twk(ctx *c, eqw *W, const tw *E, twgw *G)
{
    for (int j = 0; j < W->ns; j++) {                   /* where surd j is 0: U, and for an ABS its u, gcd(U, U'). It is */
        const ipoly *U = &W->U[j].p[0];                 /* kept in U's own p[3], which is 0, so it takes no room */
        ipoly *u = &W->U[j].p[3];
        *u = *U;
        if (!ipz(&W->U[j].p[1])) ip_int(u, 1);          /* one in another isn't looked into */
        else if ((W->ab >> j & 1) && U->n > 0) {
            ip_int(&G->g, 0);
            if (!ip_diff(U, &G->n) || !eq_shgcd(c, G, U) || !eq_shgcd(c, G, &G->n)) return false;
            *u = G->g;
        }
    }
    ip_int(&G->g, 0);
    for (int i = 0; i < 4; i++) {
        G->n = E->p[i];
        for (int j = 0; j < W->ns; j++) if ((i >> j & 1) && !ip_mul(c, &G->n, &W->U[j].p[3])) return false;
        if (!eq_shgcd(c, G, &G->n)) return false;
    }
    for (int j = 0; j < W->ns; j++) ip_int(&W->U[j].p[3], 0);
    G->k = G->g, ip_int(&G->g, 0);
    for (int i = 0; i < 4 && G->k.n > 1; i++) if (!eq_shgcd(c, G, &E->p[i])) return false;
    return true;
}
static EQF bool eq_twab(ctx *c, eqw *W, tw *E, ref e)
{
    size_t mark = c->used;
    ref gw;
    twgw *G;
    bool was;
    int m;
    if (E->p[0].n < 1 && !ipz(&E->p[0])) return eq_twsq(c, W, E) && eq_tower(c, W, E, e);     /* a number: none */
    if (!(gw = grab(c, sizeof(twgw)))) return false;
    G = (twgw *)(void *)nd(c, gw), memset(G, 0, sizeof *G);
    if (!eq_twk(c, W, E, G)) return false;
    if (G->k.n < 2) return c->used = mark, eq_twsq(c, W, E) && eq_tower(c, W, E, e);
    for (int i = 0; i < 4 && G->g.n > 0; i++) {
        ipoly *p = &E->p[i];
        G->h = *p;
        if (!ipz(p) && !div_poly(&G->h, &G->g, p)) return false;
    }
    c->used = (size_t)((char *)(void *)&G->g - (char *)(void *)c->mem);     /* k kept, the rest given back */
    if (!eq_twsq(c, W, E)) return false;
    W->split++;
    if (!eq_tower(c, W, E, e)) return false;
    memset(E, 0, 4 * sizeof(ipoly)), E->p[0] = G->k;     /* CAS 069: p4 stays, for the loop's eq_twmn */
    W->ns = 0, W->cx = W->cxb >> W->depth & 1, m = W->n;
    was = c->starved;
    if (!eq_tower(c, W, E, e)) {
        if (c->st != CASIM_NO_ROOM) return false;
        return c->st = CASIM_OK, c->starved = was, W->n = m, W->left += G->k.n, true;     /* no room for them: left */
    }
    for (int i = m; i < W->n; i++) {
        const iroot *x = eq_rs(c, W) + i;                /* CAS 069: a root a cleared p4 can hold; one with no minimal polynomial: the text */
        int s = x->irr == 2 ? eq_cx0(c, W, e, '!', x) : E->p[4].n < 1 ? 0 : x->irr == 3 ? 5 : eq_twmn(c, W, E, 0, x);
        if (s == 5) s = eq_typed(c, W, e, x);           /* fractions added can share a factor of p4 */
        if (s == 2 || s == 4) W->left += x->mult;
        if (s == 0) W->x[m] = W->x[i], eq_rs(c, W)[m++] = *x;
    }
    W->n = m;
    return c->st == CASIM_OK;
}

static EQF bool eq_tree(ctx *c, eqw *W, ref e);

/* e expanded as Σ a_k var^k, k whole ≥ 0, into a[0..12] (0: none); its degree, or -1 */
static EQF int eq_coefs(ctx *c, ref e, int var, ref *a)
{
    ref one = e, *t = nd(c, e)->kind == K_ADD ? list(c, nd(c, e)->a) : &one;
    int nt = nd(c, e)->kind == K_ADD ? nd(c, e)->n : 1, d = 0;
    for (int i = 0; i <= SOLVE_DEG; i++) a[i] = 0;
    for (int i = 0; i < nt && c->st == CASIM_OK; i++) {
        long k;
        ref co;
        t = nd(c, e)->kind == K_ADD ? list(c, nd(c, e)->a) : &one;
        if (!as_power(c, t[i], var, &k, &co) || k < 0 || k > SOLVE_DEG) return -1;
        a[k] = a[k] ? add2(c, a[k], co) : co;
        if (k > d) d = (int)k;
    }
    for (int i = 0; i <= SOLVE_DEG && c->st == CASIM_OK; i++) if (a[i]) a[i] = ib_canon(c, a[i]);
    while (d > 0 && (!a[d] || is_k(c, a[d], 0, 1))) d--;
    return c->st == CASIM_OK ? d : -1;
}
/* numbers: the a's as an integer polynomial */
static EQF bool eq_ipoly(ctx *c, const ref *a, int d, ipoly *f)
{
    rat co[SOLVE_DEG + 1];
    pzero(co);
    for (int i = 0; i <= d; i++) if (a[i]) { if (!is_num(c, a[i])) return false; co[i] = *val(c, a[i]); }
    return clear(c, co, f);
}
static int eq_sgn(ctx *c, ref k)                       /* 2: not known */
{
    return lm_sgn(c, k);
}

static EQF bool eq_poly(ctx *c, eqw *W, const ref *a, int d)
{
    ref x[2], r, D;
    int s, nx = 0;
    ipoly f;
    if (d == 0) {
        s = a[0] ? eq_sgn(c, a[0]) : 0;
        if (s == 2) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
        if (s == 0) W->ident = true;
        return true;
    }
    if (d > 1 && eq_ipoly(c, a, d, &f)) {
        ref out, pw_[2];
        iroot *o;
        int nr, npw, left;
        if (!(out = grab(c, SOLVE_DEG * sizeof(iroot)))) return false;
        o = (iroot *)(void *)nd(c, out);
        left = eq_roots(c, W, &f, o, &nr, pw_, &npw);
        W->left += left >= 3 || W->cx ? left : 0;
        for (int i = 0; i < npw; i++) eq_puttree(c, W, pw_[2 - npw + i]);
        for (int i = 0; i < nr; i++) eq_put(c, W, o[i], 0);
        return c->st == CASIM_OK;
    }
    if (c->st != CASIM_OK) return false;
    {
        ref zero = small(c, C_0), b = a[0] ? a[0] : zero;
        int mid = 0;
        for (int i = 1; i < d; i++) mid += a[i] && !is_k(c, a[i], 0, 1);
        s = eq_sgn(c, a[d]);
        if (s == 2 || s == 0) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
        if (d == 1) x[nx++] = ib_canon(c, mul2(c, ib_neg(c, b), power(c, a[1], small(c, C_M1))));
        else if (!mid) {
            r = ib_canon(c, mul2(c, ib_neg(c, b), power(c, a[d], small(c, C_M1))));
            s = eq_sgn(c, r);
            if (s == 2) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
            if (s == 0) x[nx++] = zero;
            else if (s > 0 || d % 2) {
                ref q = ib_canon(c, power(c, s < 0 ? ib_neg(c, r) : r, ir_rat(c, 1, d)));
                x[nx++] = s < 0 ? ib_neg(c, q) : q;
                if (d % 2 == 0) x[nx++] = ib_neg(c, q);
            }
            if (W->cx && s) W->left += d - nx;              /* CAS 062: the roots not real, not written: PARTIAL */
        } else if (d == 2) {
            D = expand_fully(c, ib_canon(c, add2(c, power(c, a[1], small(c, C_2)), mul2(c, ir_rat(c, -4, 1), mul2(c, a[2], b)))));
            s = eq_sgn(c, D);
            if (s == 2) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
            if (W->cx && s < 0) W->left += 2;               /* CAS 062: a pair not real, not written: PARTIAL */
            for (int i = 0; i < (s < 0 ? 0 : s ? 2 : 1); i++) {
                ref q = power(c, D, small(c, C_HALF));
                x[nx++] = ib_canon(c, mul2(c, add2(c, ib_neg(c, a[1]), i ? ib_neg(c, q) : q), power(c, mul2(c, small(c, C_2), a[2]), small(c, C_M1))));
            }
        } else return false;
        for (int i = 0; i < nx; i++) eq_puttree(c, W, ib_canon(c, x[i]));
        return c->st == CASIM_OK;
    }
}

/* var only through + × and whole powers */
static EQF bool eq_rational(ctx *c, ref r, int var)
{
    const node *x = nd(c, r);
    long k;
    if (!contains(c, r, var) || x->kind == K_VAR) return true;
    if (x->kind == K_POW) return is_num(c, x->b) && rat_whole(val(c, x->b), &k) && eq_rational(c, x->a, var);
    if (x->kind != K_ADD && x->kind != K_MUL) return false;
    for (int i = 0; i < x->n; i++) if (!eq_rational(c, list(c, x->a)[i], var)) return false;
    return true;
}
/* letters: e × each base under its line to its largest power there, expanded, until none is left */
static EQF ref eq_over(ctx *c, ref e, int var)
{
    for (int it = 0; it < 5 && c->st == CASIM_OK; it++) {
        ref b[6], acc = small(c, C_0), D = small(c, C_1);
        rat k[6];
        int nb = 0, n = nd(c, e)->kind == K_ADD ? nd(c, e)->n : 1;
        for (int i = 0; i < n; i++) {
            ref t = nd(c, e)->kind == K_ADD ? list(c, nd(c, e)->a)[i] : e;
            int cnt = nd(c, t)->kind == K_MUL ? nd(c, t)->n : 1, h;
            for (int j = 0; j < cnt; j++) {
                const node *y = nd(c, nd(c, t)->kind == K_MUL ? list(c, nd(c, t)->a)[j] : t);
                if (y->kind != K_POW || !is_num(c, y->b) || val(c, y->b)->p >= 0 || !any_letter(c, y->a)) continue;
                for (h = 0; h < nb && cmp(c, b[h], y->a) != 0; h++) {}
                if (h == 6) return 0;
                if (h == nb) b[nb] = y->a, k[nb++] = *val(c, y->b);
                else if (rat_cmp(val(c, y->b), &k[h]) < 0) k[h] = *val(c, y->b);
            }
        }
        if (!nb) return e;
        for (int h = 0; h < nb; h++) k[h].p = -k[h].p, D = mul2(c, D, power(c, b[h], num(c, &k[h])));
        for (int i = 0; i < n && c->st == CASIM_OK; i++)
            acc = add2(c, acc, ib_canon(c, mul2(c, nd(c, e)->kind == K_ADD ? list(c, nd(c, e)->a)[i] : e, D)));
        c->sub_var = var, e = expand_fully(c, ib_canon(c, acc)), c->sub_var = -1;
    }
    return 0;
}

/* ---- kernels: one function t of var ---- */
enum { KN_NONE, KN_LN, KN_LOG, KN_ABS, KN_EXPO, KN_ROOT };
typedef struct { int cls; ref b, u; rat k; } kern;      /* EXPO: b 0 for e, else a number; u the exponent. else u, ^k */
static EQF bool kn_of(ctx *c, ref f, kern *K)
{
    const node *x = nd(c, f);
    K->b = 0, K->k = (rat){1, 1}, K->u = 0, K->cls = KN_NONE;
    if (x->kind == K_POW && is_num(c, x->b)) K->k = *val(c, x->b), f = x->a, x = nd(c, f);
    else if (x->kind == K_POW) {
        if (!is_num(c, x->a) || val(c, x->a)->p <= 0) return false;
        return K->cls = KN_EXPO, K->b = x->a, K->u = x->b, true;
    }
    if (x->kind == K_FN) {
        if (K->k.q != 1 && x->id != F_EXP && x->id != F_ALOG) return K->cls = KN_ROOT, K->u = f, true;    /* SQRT(LN(X)) */
        K->u = x->a;
        switch (x->id) {
        case F_LN: K->cls = KN_LN; return true;
        case F_LOG: K->cls = KN_LOG; return true;
        case F_ABS: K->cls = KN_ABS; return true;
        case F_EXP:
        case F_ALOG:
            K->cls = KN_EXPO, K->b = x->id == F_EXP ? 0 : small(c, C_10);
            return true;
        default: return false;
        }
    }
    if (x->kind == K_POW && is_num(c, x->a) && val(c, x->a)->p > 0) {           /* (b^u)^k */
        K->cls = KN_EXPO, K->b = x->a, K->u = x->b;
        return true;
    }
    return K->cls = KN_ROOT, K->u = f, true;
}
/* a positive number b ≠ 1 as β^j, β > 1 no whole power of a rational: β and j */
static EQF bool kn_prim(const rat *b, rat *be, int *j)
{
    int64_t p = b->p, q = b->q;
    int s = 1;
    if (p == q || p <= 0) return false;
    if (p < q) { int64_t t = p; p = q, q = t, s = -1; }
    for (int k = 62; k >= 2; k--) {
        int64_t a = lq_iroot(p, k), d = lq_iroot(q, k);
        if (a > 0 && d > 0) { p = a, q = d, s *= k; break; }
    }
    return *be = (rat){p, q}, *j = s, true;
}
static EQF void kn_gcd(rat *g, const rat *k)
{
    int64_t a = k->p < 0 ? -k->p : k->p, n, d;
    if (g->p == 0) { *g = (rat){a, k->q}; return; }
    d = g->q / gcd64(g->q, k->q) * k->q;
    n = gcd64(g->p * (d / g->q), a * (d / k->q));
    rat_make(g, n, d);
}
static ref eq_free(ctx *c, ref e, int var)              /* the terms of e (expanded) free of var */
{
    ref acc = small(c, C_0);
    if (!contains(c, e, var)) return e;
    if (nd(c, e)->kind != K_ADD) return acc;
    for (int i = 0; i < nd(c, e)->n; i++)
        if (!contains(c, list(c, nd(c, e)->a)[i], var)) acc = add2(c, acc, list(c, nd(c, e)->a)[i]);
    return ib_canon(c, acc);
}
/* log_b(t), t > 0: exact where t is a rational power of b */
static EQF ref kn_log(ctx *c, ref b, ref t)
{
    rat bb, tb, e = {1, 1}, q;
    int jb, jt;
    ref v = t;
    if (!b) return ib_canon(c, fn(c, F_LN, t));
    if (nd(c, t)->kind == K_POW && is_num(c, nd(c, t)->a) && is_num(c, nd(c, t)->b)) e = *val(c, nd(c, t)->b), v = nd(c, t)->a;
    if (is_k(c, t, 1, 1)) return small(c, C_0);
    if (is_num(c, v) && kn_prim(val(c, b), &bb, &jb) && kn_prim(val(c, v), &tb, &jt) && bb.p == tb.p && bb.q == tb.q &&
        rat_make(&q, jt, jb) && rat_mul(&q, &q, &e))
        return num(c, &q);
    if (is_k(c, b, 10, 1)) return ib_canon(c, fn(c, F_LOG, t));
    return ib_canon(c, mul2(c, fn(c, F_LN, t), power(c, fn(c, F_LN, b), small(c, C_M1))));
}

/* 10^K, K a number, LOG(a) or k×LOG(a) folded */
static EQF ref kn_alog(ctx *c, ref K)
{
    const node *x = nd(c, K);
    ref k = 0, f = K;
    if (x->kind == K_MUL && x->n == 2 && is_num(c, list(c, x->a)[0])) k = list(c, x->a)[0], f = list(c, x->a)[1];
    if (nd(c, f)->kind == K_FN && nd(c, f)->id == F_LOG) return ib_canon(c, k ? power(c, nd(c, f)->a, k) : nd(c, f)->a);
    return ib_canon(c, is_num(c, K) ? power(c, small(c, C_10), K) : fn(c, F_ALOG, K));
}

/* r a product of a number and powers u^k of anything else, each k a multiple of n and the number an exact n-th
   power: an n-th root of it, its sign free for n even (every caller takes both signs) */
static EQC ref lq_froot(ctx *c, ref r, long n)
{
    const node *x = nd(c, r);
    int cnt = x->kind == K_MUL ? x->n : 1;
    ref m = 0;
    bool any = false;
    for (int pass = 0; pass < 2; pass++) {              /* the first only reads: a text that isn't one takes no room */
        for (int i = 0; i < cnt; i++) {
            ref f = x->kind == K_MUL ? list(c, x->a)[i] : r;
            const node *y = nd(c, f);
            if (is_num(c, f)) {
                const rat *v = val(c, f);
                int64_t p = lq_iroot(v->p < 0 ? -v->p : v->p, (int)n), q = lq_iroot(v->q, (int)n);
                if (p < 0 || q < 0 || (v->p < 0 && !(n & 1))) return 0;
                if (pass) m = mul2(c, m, ir_rat(c, v->p < 0 ? -p : p, q));
            } else if (y->kind == K_POW && is_num(c, y->b) && val(c, y->b)->q == 1 && val(c, y->b)->p % n == 0) {
                if (nd(c, y->a)->kind != K_VAR) any = true;
                if (pass) m = mul2(c, m, power(c, y->a, ir_rat(c, (long)(val(c, y->b)->p / n), 1)));
            } else return 0;
        }
        if (!any) return 0;
        if (!pass) m = small(c, C_1);
    }
    return ib_canon(c, m);
}

/* m with letters: 2 where it is > 0 for every value of them (EXP(B), B^2+1), 1 where >= 0 (B^2), else 0 */
static EQC int eq_lsgn(ctx *c, ref m)
{
    const node *x = nd(c, m);
    int s = 1;
    if (td_pos(c, m)) return 2;
    if (x->kind == K_POW && is_num(c, x->b) && (val(c, x->b)->q & 1) == 0) return 1;  /* SQRT(B), B^(3÷2): where it has a value */
    if (x->kind == K_POW && is_num(c, x->b) && val(c, x->b)->q == 1 && !(val(c, x->b)->p & 1)) return 1;
    if (x->kind == K_FN && (x->id == F_SQRT || x->id == F_ABS)) return 1;
    if (x->kind != K_ADD && x->kind != K_MUL) return 0;
    if (x->kind == K_MUL) s = 2;                                        /* a product: > 0 where every factor is */
    for (int i = 0; i < x->n; i++) {
        ref f = list(c, x->a)[i];
        int k = is_num(c, f) ? (val(c, f)->p > 0 ? 2 : val(c, f)->p == 0) : eq_lsgn(c, f);
        if (!k) return 0;
        if (x->kind == K_ADD ? k == 2 : k < 2) s = k;
    }
    return s;
}

/* CAS 064: under the bit, a root kernel's t = s^n, s = u^(1/q) (or u^(-1/q), g = -n/q) principal, t real of sign sg
   (s over a larger denominator k q, t = s^(k n), counts the same: |m| k q < k n): each root of s^n = t that isn't real,
   s_j = |t|^(1/n) e^(iπ m/n) with m in (-n, n], is counted left where its angle is a principal root's, inside
   (-π/q, π/q); true where one is on the range's closed end (m q = n, or -n for a negative power), where u = s^(±q) is
   a negative real. kn_back finds the real s, and puts no complex X back */
static EQF bool kn_cxleft(eqw *W, const rat *g, int sg)
{
    int n = (int)(g->p < 0 ? -g->p : g->p), q = (int)g->q;
    bool edge = false;
    for (int j = 0; j < n && sg; j++) {
        int m = (2 * j + (sg < 0)) % (2 * n);
        if (m > n) m -= 2 * n;
        if (m != 0 && -n < m * q && m * q < n) W->left++;
        else if (m * q == (g->p > 0 ? n : -n)) edge = true;
    }
    return edge;
}
/* CAS 064: under the bit, after the real s: the roots left (kn_cxleft), and the one on the range's closed end, if any:
   u = -|t|^(1/g), a real u, solved for var. Called at kn_back's exits, so kn_back's frame stays */
static EQF bool kn_cx(ctx *c, eqw *W, ref u, const rat *g, ref t)
{
    int sg = eq_sgn(c, t);
    ref v;
    if (!kn_cxleft(W, g, sg)) return true;
    v = power(c, sg < 0 ? ib_neg(c, t) : t, ir_rat(c, g->p < 0 ? -g->q : g->q, g->p < 0 ? -g->p : g->p));
    return c->st == CASIM_OK && eq_tree(c, W, add2(c, u, ib_canon(c, v)));
}

/* |u| = t: u is t or -t. CAS 067: under the bit |u| = 0 itself, for eq_strip: at u's complex roots too */
static EQF bool kn_abs(ctx *c, eqw *W, ref u, ref t)
{
    if (is_k(c, t, 0, 1)) return eq_tree(c, W, W->cxb & 1 ? fn(c, F_ABS, u) : u);
    if (!eq_realu(c, W, u)) return false;
    return eq_tree(c, W, add2(c, u, ib_neg(c, t))) && eq_tree(c, W, add2(c, u, t));
}

/* one value t of the kernel: what var's inside must be */
typedef struct { ref key; int in; } eqid;               /* the u; inside an exponent */
static EQF bool eq_cid(ctx *c, eqw *W, ref r, eqid *f);
static EQF int eq_coefs(ctx *c, ref e, int var, ref *a);

/* CAS 066: a family's index: K, or N where K is solved for */
static int fam_k(int var)
{
    return var == 10 ? 13 : 10;
}

/* CAS 066: b^(g u) = t with the bit, u = a1 X + a0: X = re + (im + 2Kπ÷|m|) i, m = g a1 LN(b), kept as the pair re = im.
   t is a number, or where its kind is KN_Z the complex root z, (A + B√r i)÷D. z's angle is a clean part of π where its
   cos² is 0, 1÷4, 1÷2 or 3÷4; else the root keeps z, and in p and q the trees to print, with Z for LN(z): ATAN's text would
   depend on the angle mode */
enum { KN_Z = 99 };
static EQF ref kn_lin(ctx *c, ref x, ref k0, ref w)     /* (x + k0) w */
{
    return expand_fully(c, ib_canon(c, mul2(c, add2(c, x, k0), w)));
}

static EQF bool kn_fam(ctx *c, eqw *W, ref b, ref u, const rat *g, ref t)
{
    static const signed char Q[4] = {2, 3, 4, 6};
    ref a[SOLVE_DEG + 1], pi = leaf(c, K_PI, 0), th = small(c, C_0), m, k0 = th, re, w;
    iroot f = {3, 0, 1, 0, 1, 0, 1, 1, {{0}}};
    abn e;
    int s;
    if (eq_coefs(c, u, W->var, a) != 1) return false;
    if (nd(c, t)->kind == KN_Z) {
        const iroot *z = (const iroot *)(const void *)nd(c, t);
        int64_t A = z->A < 0 ? -z->A : z->A, n = A * A + z->B * z->B * z->r, h = 4 * A * A;
        if (n > SOLVE_COEF) return W->left += z->mult, true;
        f = *z, f.irr = 3, f.p = h % n != 0;
        if (!f.p) th = mul2(c, ir_rat(c, 1, Q[h / n]), pi);
        else th = mul2(c, fn(c, F_ATAN, ib_canon(c, mul2(c, ir_rat(c, z->B < 0 ? -z->B : z->B, A), power(c, ir_rat(c, z->r, 1), small(c, C_HALF))))),
                       angle_factor(c, false));
        if (z->A < 0) th = add2(c, pi, ib_neg(c, th));
        if (z->B < 0) th = ib_neg(c, th);
        t = ib_canon(c, mul2(c, power(c, ir_rat(c, n, 1), small(c, C_HALF)), ir_rat(c, 1, z->D)));
    } else if ((s = lm_sgn(c, t)) == 2) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
    else if (!s) return true;
    else if (s < 0) th = pi, t = ib_canon(c, ib_neg(c, t));
    w = b ? fn(c, F_LN, b) : small(c, C_1), m = mul2(c, num(c, g), w);              /* then g LN(b) u = LN(t) + (th + 2Kπ) i */
    if (a[0]) k0 = ib_neg(c, mul2(c, m, a[0]));
    s = lm_sgn(c, m = ib_canon(c, mul2(c, m, a[1])));
    re = mul2(c, kn_log(c, b, t), w), w = power(c, m, small(c, C_M1));
    re = kn_lin(c, re, k0, w);
    if (f.p) f.p = kn_lin(c, leaf(c, K_VAR, 25), k0, w);
    if (s < 0) w = ib_neg(c, w), th = th == pi ? th : ib_neg(c, th);
    m = mul2(c, mul2(c, small(c, C_2), leaf(c, K_VAR, fam_k(W->var))), pi);
    t = kn_lin(c, m, th, w);
    if (f.p) f.q = kn_lin(c, m, small(c, C_0), w);
    if (c->st != CASIM_OK || !(s % 2) || s_eval(c, re, &f.v, &e, S_DEEP) != CV_OK) return false;
    eq_put(c, W, f, mk(c, K_EQ, re, t));
    return c->st == CASIM_OK;
}

/* CAS 072: with the bit EXP(u) = t and u^(3÷2) = t have complex u where t < 0 (u^(1÷2) has none) */
static EQF bool kn_neg(ctx *c, int cls, const rat *g)
{
    return c->nm & NM_CX && (cls == KN_EXPO || (cls == KN_ROOT && (g->p < 0 ? -g->p : g->p) > g->q));
}

/* CAS 072: with the bit a constant part of t such as (-2)^π isn't real, and LN(X) = t has a root only where t's imaginary
   part is within -π and π: false where t may hold one */
static EQF bool kn_real(ctx *c, ref t)
{
    const node *x = nd(c, t);
    bool ok = true;
    if (x->kind == K_POW)
        return (is_num(c, x->b) || any_letter(c, x->a) || lm_sgn(c, x->a) == 1) && kn_real(c, x->a) && kn_real(c, x->b);
    if (x->kind == K_FN) return kn_real(c, x->a);
    if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < x->n && ok; i++) ok = kn_real(c, list(c, x->a)[i]);
    return ok;
}

static EQF bool kn_back(ctx *c, eqw *W, int cls, ref b, ref u, const rat *g, ref t)
{
    bool lt, strict = cls == KN_EXPO || (cls == KN_ROOT && g->p < 0);
    ref v;
    if (cls == KN_EXPO && W->bu & 64) return kn_fam(c, W, b, u, g, t);
    lt = any_letter(c, t);
    if (c->nm & NM_CX && (cls == KN_LN || cls == KN_LOG) && !kn_real(c, t)) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
    if (cls == KN_LN) v = ib_canon(c, fn(c, F_EXP, t));
    else if (cls == KN_LOG) v = kn_alog(c, t);
    else {
        if (lt) {
            int sg = eq_lsgn(c, ib_canon(c, ib_neg(c, t)));     /* t < 0 always, or t <= 0 where it must be > 0: no value */
            if (sg == 2 || (strict && sg == 1)) return !kn_neg(c, cls, g);
            if (eq_lsgn(c, t) < (strict ? 2 : 1)) cd_note(c, &W->S, t, strict ? '>' : 'g', W->var);   /* EXP(Y) > 0 always */
        }
        else {
            int s = eq_sgn(c, t);
            if (s == 2) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
            if (s < 0 || (s == 0 && strict)) return W->letters ? !kn_neg(c, cls, g) : !(cls == KN_ROOT && W->cx) || kn_cx(c, W, u, g, t);
        }
        if (cls == KN_EXPO) v = kn_log(c, b, t);
        else if (cls == KN_ABS) {
            if (W->letters && is_k(c, t, 0, 1)) return eq_tree(c, W, u);
            if (W->letters)
                return eq_tree(c, W, add2(c, power(c, u, small(c, C_2)), ib_neg(c, power(c, t, small(c, C_2)))));
            return kn_abs(c, W, u, t);
        } else v = ib_canon(c, power(c, t, ir_rat(c, g->p < 0 ? -g->q : g->q, g->p < 0 ? -g->p : g->p)));
    }
    return c->st == CASIM_OK && eq_tree(c, W, add2(c, cls == KN_EXPO ? mul2(c, num(c, g), u) : u, ib_neg(c, v)))
        && (lt || !(cls == KN_ROOT && W->cx) || kn_cx(c, W, u, g, t));
}

#define KT 12
typedef struct { ref co[KT], d[SOLVE_DEG + 1], m0; rat k[KT]; kern K[KT]; } kwork;   /* m0: CAS 064's mark ÷ 8 */
typedef struct { rat U[PF_N], A[PF_N]; bool done[KT]; } bwork;
/* CAS 064: co with its factor u^m, m whole and not 0, taken out (expand leaves u^-1, no polynomial); m 0: none */
static EQF ref kn_ustrip(ctx *c, ref co, ref u, long *m)
{
    int nf = nd(c, co)->kind == K_MUL ? nd(c, co)->n : 1;
    *m = 0;
    for (int i = 0; i < nf; i++) {
        ref f = nd(c, co)->kind == K_MUL ? list(c, nd(c, co)->a)[i] : co;
        if (nd(c, f)->kind == K_POW && cmp(c, nd(c, f)->a, u) == 0 && is_num(c, nd(c, f)->b) &&
            rat_whole(val(c, nd(c, f)->b), m) && *m)
            return ib_canon(c, mul2(c, co, power(c, u, ir_rat(c, -*m, 1))));
    }
    return co;
}
/* CAS 064: e, a polynomial in var over Q, added into A; false when it is not one */
static EQF bool kn_qadd(ctx *c, ref e, int var, rat *A)
{
    ref one = e;
    int nt = nd(c, e)->kind == K_ADD ? nd(c, e)->n : 1;
    for (int i = 0; i < nt && c->st == CASIM_OK; i++) {
        long k;
        ref co, t = nd(c, e)->kind == K_ADD ? list(c, nd(c, e)->a)[i] : one;
        if (!as_power(c, t, var, &k, &co) || k < 0 || k > SOLVE_DEG || !is_num(c, (co = ib_canon(c, co))) ||
            !rat_add(&A[k], &A[k], val(c, co)))
            return false;
    }
    return c->st == CASIM_OK;
}
/* CAS 064: a root or ABS kernel of u ≠ var, or ABS(var), beside u's whole powers. The coefficients that hold var, each
   a polynomial over Q, are summed for each power k of the kernel and written in base u by division over Q (Σ c_j u^j,
   deg c_j < deg u: unique), and read only where every c_j is a number: the terms are then Σ c_j u^(k+j). An ABS kernel
   is |u|, so j must be even, and only without the complex bit. After it no coefficient holds var, so it runs once a
   line. Its work is numbers only and is given back before the new terms are made. The new count of terms, or -1:
   refused, the terms as they were. */
static EQF int kn_based(ctx *c, kwork *Z, int n, int cls, ref u, int var, size_t mark)
{
    rat nk[KT], nv[KT], inv;
    int du, m = 0, kept = 0;
    bool held = false;
    ref g0;
    bwork *B;
    for (int i = 0; i < n; i++) held = held || contains(c, Z->co[i], var);
    if (!held || !((cls == KN_ABS && !(c->nm & NM_CX)) || (cls == KN_ROOT && nd(c, u)->kind != K_VAR)) ||
        !(g0 = grab(c, sizeof(bwork))))
        return -1;                                                      /* u^2 = |u|^2 for a real u only */
    B = (bwork *)(void *)nd(c, g0);
    pzero(B->U);
    if (!kn_qadd(c, u, var, B->U) || (du = rdeg(B->U)) < 1) return -1;
    if (!rat_make(&inv, B->U[du].q, B->U[du].p)) return -1;
    for (int i = 0; i < n; i++) {                                       /* u^m beside the kernel: its power k + m */
        long mm;
        rat q;
        if (!contains(c, Z->co[i], var)) continue;
        Z->co[i] = kn_ustrip(c, Z->co[i], u, &mm);
        if (!mm) continue;
        if ((cls == KN_ABS && (mm & 1)) || !rat_add(&Z->k[i], &Z->k[i], (q = (rat){mm, 1}, &q))) return -1;
    }
    for (int i = 0; i < n; i++) {
        if (B->done[i] || !contains(c, Z->co[i], var)) continue;
        pzero(B->A);
        for (int j = i; j < n; j++) {                                   /* the coefficients of u^k_i, summed */
            if (B->done[j] || !contains(c, Z->co[j], var) || rat_cmp(&Z->k[j], &Z->k[i]) != 0) continue;
            B->done[j] = true;
            if (!kn_qadd(c, Z->co[j], var, B->A)) return -1;
        }
        for (int j = 0; rdeg(B->A) >= 0; j++) {                          /* its digits in base u, the lowest first */
            rat q, r0;
            int x;
            for (x = rdeg(B->A); x >= du; x--) {                      /* in place: the quotient above, the rest below */
                if (!B->A[x].p) continue;
                if (!rat_mul(&q, &B->A[x], &inv)) return -1;
                for (int y = 0; y < du; y++) {
                    rat t;
                    if (!rat_mul(&t, &q, &B->U[y])) return -1;
                    t.p = -t.p;
                    if (!rat_add(&B->A[x - du + y], &B->A[x - du + y], &t)) return -1;
                }
                B->A[x] = q;
            }
            for (x = 1; x < du; x++) if (B->A[x].p) return -1;          /* a digit that holds var */
            r0 = B->A[0];
            memmove(B->A, B->A + du, (size_t)(PF_N - du) * sizeof(rat));
            for (x = PF_N - du; x < PF_N; x++) rat_int(&B->A[x], 0);
            if (!r0.p) continue;
            if (cls == KN_ABS && (j & 1)) return -1;
            q = (rat){j, 1};
            if (!rat_add(&q, &q, &Z->k[i])) return -1;
            for (x = 0; x < m && rat_cmp(&nk[x], &q) != 0; x++) {}
            if (x == m) {
                if (m >= KT) return -1;
                nk[m] = q, rat_int(&nv[m++], 0);
            }
            if (!rat_add(&nv[x], &nv[x], &r0)) return -1;
        }
    }
    for (int i = 0; i < n; i++)
        if (!contains(c, Z->co[i], var)) Z->co[kept] = Z->co[i], Z->k[kept++] = Z->k[i];
    if (c->st != CASIM_OK || kept + m > KT) return -1;
    td_drop(c, mark);                                                   /* numbers only: no tree points into it */
    for (int x = 0; x < m; x++)
        if (nv[x].p) Z->co[kept] = num(c, &nv[x]), Z->k[kept++] = nk[x];
    return c->st == CASIM_OK ? kept : -1;
}
static EQF int kn_baseu(ctx *c, kwork *Z, int n, int cls, ref u, int var)
{
    size_t mark = c->used;
    int m = kn_based(c, Z, n, cls, u, var, mark);
    if (m < 0 && c->st == CASIM_OK) td_drop(c, mark);                /* refused: its work given back */
    return m;
}
static EQF bool eq_cxlog(ctx *c, eqw *W, const kwork *Z, int n, int64_t L);     /* CAS 062 */
/* CAS 065: a kernel's coefficient A(X) = 0, a factor of its own: with cx as it was before the kernel */
static EQF bool eq_held(ctx *c, eqw *W, ref A)
{
    uint8_t cx = W->cx;
    bool ok;
    W->cx |= W->cxb >> W->depth & 1;
    ok = eq_tree(c, W, A);
    W->cx = cx;
    return ok;
}

/* CAS 066: whether an EXP kernel in u gives families: u of degree 1, and a typed line eq_cid shows to hold as a formula */
static EQF bool eq_isfam(ctx *c, eqw *W, ref u, bool like)
{
    ref a[SOLVE_DEG + 1];
    eqid f = {0, 0};
    bool ok = !(W->bu & 128) && like && eq_coefs(c, u, W->var, a) == 1 && eq_cid(c, W, W->typed, &f);
    W->bu = (uint8_t)((W->bu & ~64) | (ok ? 64 : 0));
    return ok;
}

/* CAS 066: EXP(q LN(v)) and ALOG(q LOG(v)), q a number: v^q at every complex v but 0, on principal values. 0 if not one.
   Raised to a k that isn't whole, the inside is read first, (v^q)^k: it is v^(q k) only for q in (-1, 1] (abacus #28350,
   SQRT(EXP(2 LN(X)))=3 holds at X=-3). Any other EXP or b^u with a root, LN or LOG in u is refused under such a k */
static EQF ref kn_exln(ctx *c, const eqw *W, ref f, kern *K)
{
    const node *x = nd(c, K->u);
    rat q = {1, 1};
    ref v;
    if (x->kind == K_MUL && x->n == 2 && is_num(c, list(c, x->a)[0])) q = *val(c, list(c, x->a)[0]), x = nd(c, list(c, x->a)[1]);
    if (W->cxb & 1 && x->kind == K_FN && x->id == (K->b ? F_LOG : F_LN) && (!K->b || is_k(c, K->b, 10, 1))) {
        v = x->a;
        if (q.p > q.q || -q.p >= q.q) v = power(c, v, num(c, &q));
        else if (!rat_mul(&K->k, &K->k, &q)) return c->st = CASIM_NOT_POLYNOMIAL, 0;
        return power(c, v, num(c, &K->k));
    }
    if (K->k.q != 1 && !eq_realu(c, W, K->u)) return 0;
    x = nd(c, f);
    if (x->kind == K_FN || is_num(c, x->b)) K->u = ib_canon(c, mul2(c, K->u, num(c, &K->k)));    /* then k goes into u */
    return 0;
}
static EQF bool eq_kern(ctx *c, eqw *W, ref e)
{
    int n = nd(c, e)->kind == K_ADD ? nd(c, e)->n : 1, cls = 0, kinds = 0, top = 0, first = -1, two = -1;
    ref g0 = grab(c, sizeof(kwork)), b = 0, u = 0, bb = 0;
    kwork *Z;
    rat g = {0, 1}, kmin = {0, 1}, be;
    bool frac = false, like = true, held = false, cut = false;
    int jb = 1;
    if (!g0 || n > KT) return false;
    Z = (kwork *)(void *)nd(c, g0);
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {                  /* each term: coefficient × kernel */
        ref t = nd(c, e)->kind == K_ADD ? list(c, nd(c, e)->a)[i] : e;
        int cnt = nd(c, t)->kind == K_MUL ? nd(c, t)->n : 1;
        Z->co[i] = small(c, C_1), Z->k[i] = (rat){0, 1}, Z->K[i].cls = KN_NONE, Z->K[i].k = (rat){0, 1};
        for (int j = 0; j < cnt; j++) {
            ref f = nd(c, t)->kind == K_MUL ? list(c, nd(c, t)->a)[j] : t;
            kern K;
            if (!contains(c, f, W->var) || (eq_rational(c, f, W->var) && !(nd(c, f)->kind == K_VAR || nd(c, f)->kind == K_POW))) {
                Z->co[i] = mul2(c, Z->co[i], f);
                continue;
            }
            if (!kn_of(c, f, &K)) return false;
            if (K.cls == KN_ROOT && K.k.q == 1) {       /* a whole power of something: a coefficient unless the kernel is its root */
                Z->co[i] = mul2(c, Z->co[i], f);
                continue;
            }
            if (K.cls == KN_EXPO) {
                ref v = kn_exln(c, W, f, &K);
                if (c->st != CASIM_OK) return false;
                if (v) return eq_tree(c, W, add2(c, add2(c, e, ib_neg(c, t)), mul3(c, t, power(c, f, small(c, C_M1)), v)));
                if (K.b) {
                    if (!kn_prim(val(c, K.b), &be, &jb)) return false;
                    if (!bb) bb = K.b;
                    else if (cmp(c, bb, K.b) != 0) bb = SPARE;
                    K.u = ib_canon(c, mul2(c, K.u, ir_rat(c, jb, 1))), K.b = num(c, &be);
                }
                c->sub_var = W->var, K.u = expand_fully(c, K.u), c->sub_var = -1;
            }
            if (Z->K[i].cls == KN_NONE) Z->K[i] = K;
            else if (Z->K[i].cls == KN_EXPO && K.cls == KN_EXPO && (Z->K[i].b ? K.b && cmp(c, Z->K[i].b, K.b) == 0 : !K.b))
                Z->K[i].u = ib_canon(c, add2(c, Z->K[i].u, K.u));
            else return false;
        }
        Z->co[i] = ib_canon(c, Z->co[i]);
        if (Z->K[i].cls == KN_EXPO && !contains(c, Z->K[i].u, W->var)) {     /* EXP(X)×EXP(-X): a number */
            Z->co[i] = ib_canon(c, mul2(c, Z->co[i], Z->K[i].b ? power(c, Z->K[i].b, Z->K[i].u) : fn(c, F_EXP, Z->K[i].u)));
            Z->K[i].cls = KN_NONE, cut = true;
        }
        if (Z->K[i].cls == KN_NONE) continue;
        if (Z->K[i].cls == KN_ROOT) frac = true;
        kinds++;
        if (first < 0) first = i, cls = Z->K[i].cls, b = Z->K[i].b, u = Z->K[i].u;
        else if (Z->K[i].cls != cls) return false;
        else if (cls == KN_EXPO ? !(b ? Z->K[i].b && cmp(c, b, Z->K[i].b) == 0 : !Z->K[i].b) : cmp(c, u, Z->K[i].u) != 0)
            like = false, two = i;
    }
    if (c->st != CASIM_OK || (first < 0 && !cut)) return false;
    if (first < 0) {                                                    /* every kernel cancelled: L−R is a number */
        ref S = small(c, C_0);
        int s;
        for (int i = 0; i < n; i++) S = add2(c, S, Z->co[i]);
        S = ib_canon(c, S);
        if (c->st != CASIM_OK || contains(c, S, W->var) || any_letter(c, S)) return false;
        s = eq_sgn(c, S);
        if (s == 2) return c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM : CASIM_UNDECIDED, false;
        return s || (!W->letters && (W->ident = true));
    }
    if (cls == KN_ROOT && !frac) return false;
    W->cx = (W->cxb & 1) && (cls == KN_EXPO ? eq_isfam(c, W, u, like) : cls != KN_ABS);     /* CAS 062: ABS stays real */
    if (!like && (cls == KN_LN || cls == KN_LOG)) {                     /* Σ m_i LN(u_i) + K = 0: Π u_i^m_i = EXP(-K) */
        ref prod = small(c, C_1), K = small(c, C_0);
        int64_t L = 1;
        for (int i = 0; i < n; i++) {
            if (Z->K[i].cls == KN_NONE) {
                if (contains(c, Z->co[i], W->var)) return false;
                K = add2(c, K, Z->co[i]);
                continue;
            }
            if (!is_num(c, Z->co[i]) || !rat_is(&Z->K[i].k, 1, 1)) return false;
            L = L / gcd64(L, val(c, Z->co[i])->q) * val(c, Z->co[i])->q;
            if (L > 60) return false;
        }
        for (int i = 0; i < n; i++)
            if (Z->K[i].cls != KN_NONE) {
                const rat *m = val(c, Z->co[i]);
                prod = mul2(c, prod, power(c, Z->K[i].u, ir_rat(c, m->p * (L / m->q), 1)));
            }
        K = ib_canon(c, mul2(c, K, ir_rat(c, -L, 1)));
        K = cls == KN_LN ? ib_canon(c, fn(c, F_EXP, K)) : kn_alog(c, K);
        W->n0 = (uint8_t)W->n;                          /* CAS 062: then the typed line on the principal branch */
        return c->st == CASIM_OK && eq_tree(c, W, add2(c, prod, ib_neg(c, K))) && eq_cxlog(c, W, Z, n, L);
    }
    if (!like && cls == KN_EXPO && n == 2 && kinds == 2) {              /* A b1^u1 + B b2^u2 = 0: logs */
        W->bu |= 32;
        if (!eq_realu(c, W, u) || !eq_realu(c, W, Z->K[two].u)) return false;
        ref q = ib_canon(c, mul2(c, ib_neg(c, Z->co[first]), power(c, Z->co[two], small(c, C_M1))));
        ref l1 = Z->K[first].b ? fn(c, F_LN, Z->K[first].b) : small(c, C_1), l2 = Z->K[two].b ? fn(c, F_LN, Z->K[two].b) : small(c, C_1);
        int s;
        if (contains(c, q, W->var) || any_letter(c, q)) return false;
        s = eq_sgn(c, q);
        if (s == 2) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
        if (s <= 0) return true;
        return eq_tree(c, W, add2(c, add2(c, mul2(c, Z->K[first].u, l1), ib_neg(c, mul2(c, Z->K[two].u, l2))), fn(c, F_LN, q)));
    }
    if (!like) return false;
    if (cls == KN_EXPO) {                                               /* u_i = r_i × u + c: β^c goes to the coefficient */
        ref c1 = eq_free(c, u, W->var), w1 = power(c, add2(c, u, ib_neg(c, c1)), small(c, C_M1));
        for (int i = 0; i < n; i++) {
            ref ci, q;
            if (!Z->K[i].cls) continue;
            ci = eq_free(c, Z->K[i].u, W->var);
            q = ib_canon(c, mul2(c, add2(c, Z->K[i].u, ib_neg(c, ci)), w1));
            if (!is_num(c, q)) return false;
            Z->k[i] = *val(c, q), ci = ib_canon(c, add2(c, ci, ib_neg(c, mul2(c, q, c1))));
            Z->co[i] = ib_canon(c, mul2(c, Z->co[i], b ? power(c, b, ci) : fn(c, F_EXP, ci)));
        }
    } else
        for (int i = 0; i < n; i++) if (Z->K[i].cls) Z->k[i] = Z->K[i].k;
    if (cls == KN_ROOT)                                                 /* whole powers of the root's own base */
        for (int i = 0; i < n; i++) {
            long k;
            ref co;
            if (Z->K[i].cls || nd(c, u)->kind != K_VAR) continue;
            if (as_power(c, Z->co[i], W->var, &k, &co) && k) Z->k[i] = (rat){k, 1}, Z->co[i] = co;
        }
    Z->m0 = (ref)(c->used / 8u);
again:                                                                  /* CAS 064: once more, in base u */
    for (int i = 0; i < n; i++) {
        if (cls == KN_EXPO && i == 0) kmin = Z->k[i];
        if (rat_cmp(&Z->k[i], &kmin) < 0) kmin = Z->k[i];
    }
    for (int i = 0; i < n; i++) {                                       /* an exponential is never 0: only the steps matter */
        rat q = {-kmin.p, kmin.q};
        if (!rat_add(&q, &q, &Z->k[i])) return false;
        if (q.p) kn_gcd(&g, &q);
    }
    if (!g.p || (cls != KN_EXPO && cls != KN_ROOT)) g = (rat){1, 1};
    for (int i = 0; i <= SOLVE_DEG; i++) Z->d[i] = 0;
    for (int i = 0; i < n; i++) {
        rat q = {-kmin.p, kmin.q}, gi = {g.q, g.p};
        long k;
        if (!rat_add(&q, &q, &Z->k[i]) || !rat_mul(&q, &q, &gi) || !rat_whole(&q, &k) || k > SOLVE_DEG) return false;
        Z->d[k] = Z->d[k] ? add2(c, Z->d[k], Z->co[i]) : Z->co[i];
        if (k > top) top = (int)k;
    }
    {                                                                   /* coefficients that hold var: A(X) × P(t) */
        int f0 = -1, cnt = 0, hi = 0;
        for (int i = 0; i <= top; i++) {
            if (!Z->d[i]) continue;
            Z->d[i] = ib_canon(c, Z->d[i]);
            if (is_k(c, Z->d[i], 0, 1)) {                               /* EXP(A)×EXP(B)-EXP(A+B): it cancels */
                Z->d[i] = 0;
                continue;
            }
            held = held || contains(c, Z->d[i], W->var), f0 = f0 < 0 ? i : f0, cnt++, hi = i;
        }
        if (c->st != CASIM_OK) return false;
        if (!cnt) return !W->letters && (W->ident = true);           /* 0 for every t: an identity, EVERY */
        top = hi;
        if (held) {
            ref A = Z->d[f0];
            if (W->letters) return false;
            for (int i = f0; i <= top; i++)
                if (Z->d[i]) {
                    Z->d[i] = ib_canon(c, mul2(c, Z->d[i], power(c, A, small(c, C_M1))));
                    if (!is_num(c, Z->d[i])) {
                        if (W->bu & 8) return false;                    /* base u off: as at 1.27.0 */
                        td_drop(c, (size_t)Z->m0 * 8u);                 /* the reading that failed, given back */
                        if ((n = kn_baseu(c, Z, n, cls, u, W->var)) < 0) return false;
                        W->bu |= 5;
                        kmin = g = (rat){0, 1}, top = 0, held = false;
                        goto again;
                    }
                }
            W->split = (uint8_t)(W->split + 2);
            if (!eq_held(c, W, A)) return false;
        }
        if (cnt == 1) {                                                 /* A × t^k = 0, A shown not 0 first */
            ref A = Z->d[f0];
            int s = !any_letter(c, A) ? eq_sgn(c, A)
                  : eq_lsgn(c, A) == 2 || eq_lsgn(c, ib_canon(c, ib_neg(c, A))) == 2 ? 1 : 3;   /* EXP(B)×EXP(-B)-1 */
            if (s == 3) return false;
            if (s == 2) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
            if (s == 0) return !W->letters && (W->ident = true);       /* EXP(-1)×EXP(1)-1, shown 0 */
            if (cls == KN_EXPO || top == 0) return true;
            return kn_back(c, W, cls, b, u, &g, small(c, C_0));
        }
    }
    if (cls == KN_EXPO && !(W->bu & 64)) {                              /* its complex answers aren't searched */
        W->bu |= 32;
        if (!eq_realu(c, W, u)) return false;
    }
    {
        ipoly f;
        if (cls == KN_EXPO && bb && bb != SPARE && kn_prim(val(c, bb), &be, &jb) && (jb != 1))       /* log in the base typed */
            u = ib_canon(c, mul2(c, u, ir_rat(c, 1, jb))), b = bb;
        if (top == 1) {
            ref a1 = Z->d[1], t;
            if (W->letters) {
                tdc Dc;
                char ne = '!';
                if (any_letter(c, a1)) {
                    Dc.u = &a1, Dc.k = &ne, Dc.n = 1;
                    if (ls_zero(c, a1) || !ls_note(c, &W->S, &Dc, W->var, 0)) return false;
                }
            }
            if (!any_letter(c, a1)) {
                int s = eq_sgn(c, a1);
                if (s == 2 || s == 0) return c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, false;
            }
            t = ib_canon(c, mul2(c, ib_neg(c, Z->d[0]), power(c, a1, small(c, C_M1))));
            return c->st == CASIM_OK && kn_back(c, W, cls, b, u, &g, t);
        }
        if (W->letters || !eq_ipoly(c, Z->d, top, &f)) return false;
        {
            ref out = grab(c, SOLVE_DEG * sizeof(iroot)), pw_[2];
            iroot *o;
            int nr, npw, left, real;
            if (!out) return false;
            o = (iroot *)(void *)nd(c, out);
            real = ((cls == KN_ROOT && !W->cx) || cls == KN_ABS) && f.n >= 4 && !(f.n & 1) ? ip_nreal(c, &f, false) : -1;
            if ((cls == KN_EXPO || cls == KN_ROOT || cls == KN_ABS) && !(c->nm & NM_CX) && f.n >= 3)
                real = ip_nreal(c, &f, true);   /* CAS 061: b^X > 0; CAS 063: a root or ABS is >= 0, its t = 0 solved apart */
            left = eq_roots(c, W, &f, o, &nr, pw_, &npw);   /* CAS 062: complex t under the bit, counted left below */
            if (left && cls == KN_ABS && !eq_realu(c, W, u)) return false;
            W->left += left >= 3 || W->cx ? left : 0;
            if (!real) W->free = (uint8_t)(W->free + (left >= 3 ? left : 0));
            for (int i = 0; i < npw; i++) if (!kn_back(c, W, cls, b, u, &g, pw_[2 - npw + i])) return false;
            for (int i = 0; i < nr; i++) {
                ref t;
                if (o[i].irr == 2 && cls == KN_EXPO) o[i].irr = KN_Z, t = (ref)((size_t)((unsigned char *)&o[i] - c->mem) / 8u);
                else if (o[i].irr == 2) { W->left += o[i].mult; continue; }     /* CAS 062: a square of a complex t is new text */
                else if (o[i].irr > 1) return false;
                else t = iroot_tree(c, &o[i]);
                if (!kn_back(c, W, cls, b, u, &g, t)) return false;
            }
            return c->st == CASIM_OK;
        }
    }
}

/* CAS 067: |u| and u^k (k > 0) are 0 exactly where u is, so under the bit e = 0 is u = 0; past an ABS with u's complex
   roots, inside an EXP too (cxs keeps the caller's cx) */
static EQF ref eq_strip(ctx *c, eqw *W, ref e)
{
    int b = 1 << W->depth;
    W->cxs = (uint8_t)((W->cxs & ~b) | (W->cx ? b : 0));
    while (W->cxb & 1) {
        const node *x = nd(c, e);
        bool ab = x->kind == K_FN && x->id == F_ABS;
        if (!ab && !(x->kind == K_POW && is_num(c, x->b) && val(c, x->b)->p > 0)) break;
        if (ab || val(c, x->b)->q > 1) W->cx = 1;
        e = x->a;
    }
    return e;
}
static EQF void eq_keep(eqw *W)                         /* CAS 065: cx and ab where eq_tree begins */
{
    int b = 1 << W->depth;
    W->cxb = (uint8_t)((W->cxb & ~b) | (W->cx ? b : 0)), W->abd = (uint8_t)((W->abd & ~b) | (W->ab ? b : 0));
}
static EQF void eq_back(eqw *W)
{
    W->cx = W->cxs >> W->depth & 1, W->ab = W->abd >> W->depth & 1, W->depth--;
}
/* e = 0: its answers into W; false: refused (c->st set, or the shape). CAS 065: cx and ab leave as they came, so a
   factor's EXP or ABS doesn't turn the next factor's complex roots off */
static EQF bool eq_tree(ctx *c, eqw *W, ref e)
{
    ref a[SOLVE_DEG + 1];
    int d;
    bool ok = false;
    e = ib_canon(c, e);
    if (c->st != CASIM_OK || W->depth >= 6 || !enter(c)) return false;   /* the depth guard counts each level */
    W->depth++, e = eq_strip(c, W, e);
    eq_keep(W);
    if (nd(c, e)->kind == K_MUL && !W->letters) {                       /* a product is 0 where a factor is */
        ok = true;
        for (int i = 0; i < nd(c, e)->n && ok; i++) {                   /* each number factor shown not 0 first */
            int s = contains(c, list(c, nd(c, e)->a)[i], W->var) ? 1 : eq_sgn(c, list(c, nd(c, e)->a)[i]);
            if (s == 2) c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st, ok = false;
            if (s == 0) return eq_back(W), c->depth--, W->ident = true;    /* EXP(1)×EXP(-1)-1 times anything */
        }
        for (int i = 0; i < nd(c, e)->n && ok; i++) {
            ref f = list(c, nd(c, e)->a)[i];
            const node *x = nd(c, f);
            if (!contains(c, f, W->var)) continue;
            if (x->kind == K_POW && is_num(c, x->b)) {
                if (val(c, x->b)->p < 0) continue;
                f = x->a;
            }
            W->split++;                                                 /* CAS 059: factors solved apart */
            ok = eq_tree(c, W, f);
        }
        return eq_back(W), c->depth--, ok;
    }
    c->sub_var = W->var, e = expand_fully(c, e), c->sub_var = -1;
    if (W->letters) {
        if (c->st == CASIM_OK && eq_rational(c, e, W->var) && (e = eq_over(c, e, W->var)) != 0) {
            casim_status st;
            if (W->depth > 1) W->S.eq57 = 2;                /* inside a function: no MULT (CAS 072) */
            W->done = ls_poly(c, W->w, W->var, e, &W->S), st = c->st;
            return W->done && (st != CASIM_OK || true);
        }
        ok = c->st == CASIM_OK && e && eq_kern(c, W, e);
    } else if ((d = c->st == CASIM_OK ? eq_coefs(c, e, W->var, a) : -1) >= 0) ok = eq_poly(c, W, a, d);
    else if (c->st == CASIM_OK) {
        size_t mark = c->used;
        int n0 = W->n, l0 = W->left;
        for (int pass = 0; pass < 3 && !ok && c->st == CASIM_OK; pass++) {    /* the tower, the kernel, the tower again */
            tw *E = pass == 1 ? NULL : tw_new(c);
            W->ns = 0, W->bu = (uint8_t)((W->bu & 188) | (c->starved ? 2 : 0));
            ok = pass == 1 ? eq_kern(c, W, e) : E && tw_read(c, W, e, E) && (W->ns && W->ab && (W->cxb & 1) ? eq_twab(c, W, E, e) : eq_tower(c, W, E, e));
            if (c->st == CASIM_NO_ROOM && (W->bu & 1))      /* CAS 064: out of room in base u: the line as before */
                c->st = CASIM_OK, c->starved = W->bu & 2, ok = false;
            if (c->st == CASIM_NO_ROOM && !c->starved) c->st = CASIM_OK;
            if (ok && pass == 0 && W->left > l0) ok = false;                /* left over: the kernel may do better */
            if (!ok && c->st == CASIM_OK) td_drop(c, mark), W->n = n0, W->left = l0, W->free = 0;   /* CAS 059: free counts on one polynomial, so nothing came before */
        }
    }
    eq_back(W), c->depth--;
    return ok && c->st == CASIM_OK;
}

#define EQ_CONDS 10
typedef struct { ref u[EQ_CONDS]; char k[EQ_CONDS]; int n; } eqdom;
/* the typed text's conditions that hold var, each side's, once; one without var that fails is UNDEFINED.
   Under the bit solve reads LN(EXP(u)) and LOG(ALOG(u)) as u, and EXP(u)^k as EXP(k u). That holds where u's imaginary part is
   in (-π, π]. With a root, LN or LOG of var in u it can leave that at a real X (LN(EXP(2 LN(X)))=2 holds at X=-EXP(1), abacus
   #28350): such a LN or LOG is refused here, and such a power is kn_exln's, with no condition: an EXP is never 0. With any
   other u it can at a complex X only: the condition, a root's too, is kept as an 'e', and eq_cxz reads it (#28665) */
static EQF bool eq_dom(ctx *c, ref n, int var, eqdom *Q)
{
    ref side[2] = {n, 0};
    Q->n = 0;
    if (nd(c, n)->kind == K_REQ) side[1] = nd(c, n)->b, side[0] = nd(c, n)->a;
    for (int h = 0; h < 2 && side[h]; h++) {
        tdset T;
        tdc D;
        if (!td_raw(c, side[h], &T, -1)) continue;
        for (int q = 0; q < T.n && c->st == CASIM_OK; q++) {
            if (td_open(c, &T, q, var) || !td_entry(c, &T, q, &D, -1)) return false;
            for (int j = 0; j < D.n; j++) {
                int s;
                if (contains(c, D.u[j], var)) {
                    if (Q->n == EQ_CONDS) return c->st = CASIM_NO_ROOM, false;
                    if (c->nm & NM_CX && (D.k[j] == '>' || D.k[j] == 'g') && td_pos(c, D.u[j]) && nd(c, D.u[j])->id != F_COSH) {
                        if (eq_irr(c, D.u[j], var)) {
                            if (T.k[q] == '>' && nd(c, D.u[j])->kind == K_FN) return c->st = CASIM_NOT_POLYNOMIAL, false;
                            continue;
                        }
                        D.k[j] = 'e';
                    }
                    Q->u[Q->n] = D.u[j], Q->k[Q->n++] = D.k[j];
                } else if ((s = td_const(c, D.u[j], D.k[j])) != 0)
                    return c->st = c->st != CASIM_OK ? c->st : s == 1 ? td_fail(c, D.k[j]) : CASIM_UNDECIDED, false;
            }
        }
    }
    return c->st == CASIM_OK;
}

/* condition g (of kind k) at answer i: 1 holds, 0 fails, 2 not known. CAS 067: under the bit u ≠ 0 is read at a real x
   where u has no real value too (LN(-3)-2), as a complex number; one not read there fails and is counted left */
static bool is_fam(const ctx *c, const iroot *r, ref x)
{
    return r->irr == 3 && nd(c, x)->kind == K_EQ;
}

static EQF int eq_at_(ctx *c, eqw *W, ref g, char k, int i)
{
    const iroot *x = &eq_rs(c, W)[i];
    tw *t;
    int s = 2;
    bool cx = (W->cxb & 1) && (k == '!' || k == 'n');
    if (k == 'e') {                                                     /* eq_dom's: u is real at a real x */
        if (x->irr == 2 && eq_cx0(c, W, g, k, x) == 2) return W->left += x->mult, 0;
        return 1;
    }
    t = tw_new(c);
    W->ns = W->ab = 0;
    if (!t) return 2;
    if (x->irr == 2) return eq_cxnz(c, W, g, k, x, t);                 /* CAS 062, 065 */
    if (is_fam(c, x, W->x[i])) {                                        /* CAS 066: for every K, or the line is refused */
        if ((s = eq_cx0(c, W, g, '!', x)) == 2) c->st = c->st == CASIM_OK ? CASIM_NOT_POLYNOMIAL : c->st;
        return s;
    }
    if (x->irr != 3 && tw_read(c, W, g, t)) {
        ipoly m;
        eq_min(W, x, &m), s = tw_sgn(c, W, t, W->ns, x, &m);
        if (s != 5 && (s != 3 || !cx)) return s == 2 ? 2 : s != 3 && td_ok(k, s);
        if (s == 3 && (s = eq_twim(c, W, t, W->ns, x, &m)) < 4) return s == 1;
        if (s == 5 && (k == '!' || k == 'n')) s = eq_typed(c, W, g, x);         /* CAS 069 */
        if (s < 3) return s;
        if (s == 4 && x->irr >= BQ_C) return W->left += x->mult, 0;
    }
    if (c->st == CASIM_NO_ROOM && !c->starved) c->st = CASIM_OK;
    s = eq_val(c, W, g, x);
    if (s < 3) return s == 2 ? 2 : td_ok(k, s);
    if (!cx) return 0;
    s = eq_cx0(c, W, g, '!', x);
    if (s == 2) W->left += x->mult;
    return s == 1;
}
/* CAS 075: with the bit ASIN, ACOS, ACOSH and ATANH have a complex value outside their domain, which isn't read: not known */
static EQF int eq_at(ctx *c, eqw *W, ref g, char k, int i)
{
    int s = eq_at_(c, W, g, k, i);
    return s == 0 && (W->cxb & 1) && (k == 'a' || k == '1' || k == 'h') ? 2 : s;
}
/* eq_at for Q's condition j (g). CAS 067: an answer it counts left isn't left where a later condition fails there */
static EQF int eq_atl(ctx *c, eqw *W, const eqdom *Q, ref g, int j, int i)
{
    int l = W->left, s = eq_at(c, W, g, Q->k[j], i), n = W->left;
    size_t mark = c->used;
    bool was = c->starved;
    if (c->st != CASIM_OK || n == l) return s;
    while (++j < Q->n) {
        W->left = l;
        if (eq_at(c, W, td_g(c, Q->u[j], Q->k[j]), Q->k[j], i) == 0 && c->st == CASIM_OK && W->left == l) return td_drop(c, mark), 0;
        c->st = CASIM_OK, c->starved = was, td_drop(c, mark);
    }
    return W->left = n, 0;
}
static EQF bool eq_conds(ctx *c, eqw *W, const eqdom *Q)
{
    for (int j = 0; j < Q->n; j++) {
        size_t mark = c->used;
        ref g = td_g(c, Q->u[j], Q->k[j]);
        int m = 0;
        for (int i = 0; i < W->n; i++) {
            int s = eq_atl(c, W, Q, g, j, i);
            if (c->st == CASIM_OK && s == 2) c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st;
            if (c->st != CASIM_OK) return false;
            if (s) W->x[m] = W->x[i], eq_rs(c, W)[m++] = eq_rs(c, W)[i];
        }
        W->n = m;
        td_drop(c, mark);
    }
    return true;
}

/* only var's denominators are in the way and every condition is u ≠ 0 on one: the cleared polynomial, the factors a
   divisor shares taken out, goes to solve's own path. false: not this shape, or c->st */
static EQF bool eq_plain(ctx *c, eqw *W, const eqdom *Q, ref e, size_t base)
{
    tw *E = tw_new(c), *t = tw_new(c);
    ref gw = grab(c, sizeof(gcdwork)), tx, ws, dq;
    ipoly f, g, q;
    out_t o, *w = W->w;
    int var = W->var;
    if (!gw || !tw_read(c, W, e, E) || W->ns) return false;
    f = E->p[0];
    if (!eq_clear(c, &f) || ipz(&f)) return false;      /* 0 cleared: an identity, eq_tree's EVERY */
    for (int j = 0; j < Q->n; j++) {
        if (Q->k[j] != '!' || !tw_read(c, W, Q->u[j], t) || W->ns || !eq_clear(c, &t->p[0])) return false;
        while (f.n >= 1 && t->p[0].n >= 1) {
            if (!int_gcd(&f, &t->p[0], (gcdwork *)(void *)nd(c, gw), &g)) return c->st = CASIM_NO_ROOM, false;
            if (g.n < 1) break;
            if (g.n == f.n) ip_int(&f, 1);
            else if (div_poly(&f, &g, &q)) f = q;
            else return false;
        }
    }
    td_drop(c, base);
    tx = grab(c, 256), ws = grab(c, sizeof(solve_ws)), dq = grab(c, SOLVE_DIVS * sizeof(int32_t));
    if (c->st != CASIM_OK) return false;
    o = (out_t){(char *)(void *)nd(c, tx), 256, 0, false}, o.o[0] = 0;
    ss_ipoly(&o, &f, var, false);
    if (o.full) return c->st = CASIM_NO_ROOM, false;
    c->s = o.o;
    put_solution(c, w, &f, var, (solve_ws *)(void *)nd(c, ws), (int32_t *)(void *)nd(c, dq));
    if (c->st == CASIM_OK && !w->full) pp_pass(c, w, var);
    return true;
}

static bool raw_np(ctx *c, ref r, int var)              /* the typed text holds var other than in a polynomial */
{
    const node *x = nd(c, r);
    if (!raw_has_var(c, r, var)) return false;
    if (x->kind == K_VAR) return false;
    if (x->kind == K_NEG || x->kind == K_GROUP) return raw_np(c, x->a, var);
    if (x->kind == K_BDIV && raw_has_var(c, x->b, var)) return true;
    if (x->kind == K_BPOW) {
        rat v;
        ref b = x->b;
        while (nd(c, b)->kind == K_GROUP) b = nd(c, b)->a;
        return nd(c, b)->kind != K_LIT || !literal(&v, lit_text(c, nd(c, b)), nd(c, b)->n) || v.q != 1 || raw_np(c, x->a, var);
    }
    if (x->kind == K_BADD || x->kind == K_BSUB || x->kind == K_BMUL || x->kind == K_BDIV || x->kind == K_REQ)
        return raw_np(c, x->a, var) || raw_np(c, nd(c, r)->b, var);
    return true;
}

/* CAS 062: the typed text's conditions under the bit: LN(u) and LOG(u) need u ≠ 0, √u nothing (each answer's own
   check, eq_cxlog and eq_twat, reads the principal branch) */
static EQF void eq_cxk(const eqw *W, eqdom *Q)
{
    int m = 0;
    for (int j = 0; j < Q->n && (W->cxb & 1); j++)
        if (Q->k[j] != 'g') Q->u[m] = Q->u[j], Q->k[m++] = Q->k[j] == '>' ? '!' : Q->k[j];
    if (W->cxb & 1) Q->n = m;
}

/* the answers, ordered past their bounds, each tree put back first */
/* a root as z0 + z1 i, x its tree */
static EQF void eq_reim(ctx *c, const iroot *r, ref x, ref *z)
{
    z[0] = x, z[1] = small(c, C_0);
    if (r->irr == 2) z[0] = ir_rat(c, r->A, r->D), z[1] = ib_canon(c, mul2(c, ir_rat(c, r->B, r->D), power(c, ir_rat(c, r->r, 1), small(c, C_HALF))));
    else if (r->irr != 3) z[0] = iroot_tree(c, r);
    else if (nd(c, x)->kind == K_EQ) z[0] = nd(c, x)->a, z[1] = nd(c, x)->b;
}

/* a root as o0 + (o1 + K o2) i, o2 0 where it isn't a family */
static EQF bool eq_ri(ctx *c, const iroot *r, ref x, int var, ref *o)
{
    ref a[SOLVE_DEG + 1];
    if (r->irr >= BQ_C) return false;                       /* a real one: beside a kernel the complex ones are counted left */
    eq_reim(c, r, x, o);
    if (!eq_coefs(c, o[1], fam_k(var), a)) return o[2] = 0, true;
    return o[2] = a[1], o[1] = a[0] ? a[0] : small(c, C_0), true;
}

/* whether q is a whole number: 2 where it isn't known */
static EQF int eq_whole(ctx *c, ref q)
{
    abn v, b, t, one = abn_of(1);
    if (is_num(c, q)) return val(c, q)->q == 1;
    if (s_eval(c, q, &v, &b, S_DEEP) != CV_OK || abn_trunc(&t, &v) != ABN_OK || abn_sub(&t, &v, &t) != ABN_OK) return 2;
    v = abn_abs(&t);
    return abn_sub(&t, &one, &v) == ABN_OK && s_lt(&b, &v, 8) && s_lt(&b, &t, 8) ? 0 : 2;
}

/* two roots, one a family at least: 3 where the first is shown to lie in the second, 4 the second in the first; else their
   order, -1 or 1: by the real part, then the imaginary part at K = 0, then the step. Two rows may share an X */
static EQF int eq_fcmp(ctx *c, const iroot *r, const ref *x, int i, int j, int var)
{
    size_t mark = c->used;
    ref a[3], b[3], d, h;
    int s, k = 0;
    rat q = {1, 1};
    if (!eq_ri(c, &r[i], x[i], var, a) || !eq_ri(c, &r[j], x[j], var, b)) return abn_cmp(&r[i].v, &r[j].v) < 0 ? -1 : 1;
    s = lm_sgn(c, expand_fully(c, ib_canon(c, add2(c, a[0], ib_neg(c, b[0])))));
    if (s % 2 == 0) {
        d = expand_fully(c, ib_canon(c, add2(c, a[1], ib_neg(c, b[1]))));
        h = a[2] ? a[2] : b[2];
        if (a[2] && b[2]) {                                             /* the steps p h and q h */
            ref t = ib_canon(c, mul2(c, h, power(c, b[2], small(c, C_M1))));
            if (is_num(c, t)) q = *val(c, t), h = mul2(c, h, ir_rat(c, 1, q.p));
            else s = 2;
        } else q.p = a[2] != 0, q.q = b[2] != 0;
        if (s == 0 && (q.p == 1 || q.q == 1) && eq_whole(c, ib_canon(c, mul2(c, d, power(c, h, small(c, C_M1))))) == 1) k = q.p == 1 ? 4 : 3;
        s = lm_sgn(c, d);
        if (s % 2 == 0) s = !a[2] ? -1 : !b[2] ? 1 : lm_sgn(c, ib_canon(c, add2(c, a[2], ib_neg(c, b[2])))) < 0 ? -1 : 1;
    }
    if (c->st == CASIM_OK) td_drop(c, mark);
    return k ? k : is_cplx(&r[i]) ? 1 : is_cplx(&r[j]) ? -1 : s;
}

/* the roots that lie inside a family dropped; whether there is a family */
static EQF bool eq_fams(ctx *c, eqw *W, bool drop)
{
    iroot *r = eq_rs(c, W);
    bool any = false;
    for (int i = 0; i < W->n && drop; i++)
        for (int j = i + 1; j < W->n && c->st == CASIM_OK; j++) {
            int k;
            if (!is_fam(c, &r[i], W->x[i]) && !is_fam(c, &r[j], W->x[j])) continue;
            if ((k = eq_fcmp(c, r, W->x, i, j, W->var)) < 3) continue;
            k = k == 3 ? i : j;
            for (int l = k + 1; l < W->n; l++) r[l - 1] = r[l], W->x[l - 1] = W->x[l];
            W->n--, i = -1;
            break;
        }
    for (int i = 0; i < W->n; i++) any |= is_fam(c, &r[i], W->x[i]);
    return any;
}

/* re + im i */
static EQF void eq_fput(ctx *c, out_t *w, ineq_ws *V, int i)
{
    const iroot *r = &V->r[i];
    ref re = nd(c, V->x[i])->a, im = nd(c, V->x[i])->b;
    bool sum;
    if (!is_fam(c, r, V->x[i])) { in_put(c, w, V, i); return; }
    if (r->p) {                                         /* the text of LN(z) for Z, and the index's part alone */
        char t[SLOT], *p;
        out_t o = {t, sizeof t, 0, false};
        iroot z = *r;
        z.irr = 2, z.mult = 1;
        print(c, &o, (ref)r->p);
        if (!(p = strchr(t, 'Z'))) { c->st = CASIM_TOO_LONG; return; }
        *p = '\0', puts_(w, t), puts_(w, "LN("), put_root(w, &z), puts_(w, ")"), puts_(w, p + 1), puts_(w, "+"), im = (ref)r->q;
    } else if (!is_k(c, re, 0, 1)) print(c, w, re), puts_(w, "+");
    sum = nd(c, im)->kind == K_ADD;
    if (sum) puts_(w, "(");
    print(c, w, im), puts_(w, sum ? ")×0i1" : "×0i1");
}

/* roots j - 1 and j in V's order: -1, 0 not known, 1; the complex ones in CAS 028's */
static EQF int eq_ord(ctx *c, const ineq_ws *V, int j, int var)
{
    const iroot *r = &V->r[j - 1];
    if (is_fam(c, r, V->x[j - 1]) || is_fam(c, r + 1, V->x[j])) return eq_fcmp(c, V->r, V->x, j - 1, j, var);
    return is_cplx(r) || is_cplx(r + 1) ? (root_after(r, r + 1) ? 1 : -1) : in_cmp(V, j - 1, j);
}

static EQF void eq_line(ctx *c, eqw *W, ref e)
{
    bool fam = eq_fams(c, W, true);
    ref room = grab(c, sizeof(ineq_ws));
    ineq_ws *V;
    out_t *w = W->w;
    char name[2] = {(char)('A' + W->var), '\0'};
    if (!room) return;
    V = (ineq_ws *)(void *)nd(c, room), V->r = eq_rs(c, W);
    for (int i = 0; i < W->n; i++) {
        abn v, b;
        V->x[i] = W->x[i];
        if (is_fam(c, &V->r[i], W->x[i])) ;
        else if (V->r[i].irr != 3) V->e[i] = in_err(&V->r[i]);
        else if ((s_eval(c, W->x[i], &v, &V->e[i], S_DEEP) != CV_OK && W->n > 1) ||
                 (s_eval(c, ib_at(c, e, W->var, W->x[i]), &v, &b, S_DEEP) == CV_OK && s_lt(&b, &v, 8)))
            c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st;    /* no place in the order, or surely not 0 */
        for (int j = i; j > 0 && c->st == CASIM_OK; j--) {
            int k = eq_ord(c, V, j, W->var);
            iroot t = V->r[j];
            abn te = V->e[j];
            ref tx = V->x[j];
            if (k < 0) break;
            if (k == 0) c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st;
            V->r[j] = V->r[j - 1], V->r[j - 1] = t, V->e[j] = V->e[j - 1], V->e[j - 1] = te, V->x[j] = V->x[j - 1], V->x[j - 1] = tx;
        }
    }
    if (W->bu & 32 && !W->n && !W->left && W->cxb & 1 && c->st == CASIM_OK) c->st = CASIM_NOT_POLYNOMIAL;   /* CAS 066 */
    if (c->st != CASIM_OK) return;
    if (W->left && (W->n || W->split > 1 || W->free != W->left))     /* CAS 059: all of it rootless, one polynomial */
        puts_(w, "PARTIAL, DEGREE "), put_int(w, W->left), puts_(w, " LEFT");
    else puts_(w, W->n ? "SOLVED" : "NO SOLUTION");
    for (int i = 0; i < W->n; i++) puts_(w, i ? "; " : ": "), puts_(w, name), puts_(w, "="), eq_fput(c, w, V, i);
    if (fam) name[0] = (char)('A' + fam_k(W->var)), puts_(w, "; "), puts_(w, name), puts_(w, " INTEGER");
}

/* CAS 067: whether EVERY X, found by the rules of real numbers, holds at complex X too. Either a row a var + b, a shown
   not 0, makes X real, or the typed text has no ABS and its functions of var are (work/067-status.md has the proof):
   - EXP, ALOG and b^v (b > 0), of v with no LN, LOG or root in it;
   - LN, LOG and square roots of one rational u only, u without a repeated factor where a root is (√(w²) is w or -w) */
static EQF bool eq_real(ctx *c, const eqdom *Q, int var)
{
    ref a[SOLVE_DEG + 1];
    for (int j = 0; j < Q->n; j++)
        if ((Q->k[j] == '>' || Q->k[j] == 'g') && eq_coefs(c, Q->u[j], var, a) == 1 && lm_sgn(c, a[1]) % 2) return true;
    return false;
}
static EQF bool eq_sqfree(ctx *c, eqw *W, ref u)        /* u = p÷q, p q without a repeated factor */
{
    ref gw = grab(c, sizeof(twgw));
    tw *t = tw_new(c);
    twgw *G;
    ipoly *f;
    W->ns = 0;
    if (!gw || !t || !tw_read(c, W, u, t) || W->ns) return false;
    f = &t->p[0], G = (twgw *)(void *)nd(c, gw), ip_int(&G->g, 0);
    if (!ip_mul(c, f, &t->p[4])) return false;
    return f->n > 0 && ip_diff(f, &G->k) && eq_shgcd(c, G, f) && eq_shgcd(c, G, &G->k) && G->g.n < 1;
}
static EQF bool eq_cid(ctx *c, eqw *W, ref r, eqid *f)
{
    node n = *nd(c, r);
    int var = W->var;
    bool sq, ok;
    ref k;
    if (!raw_has_var(c, r, var) || n.kind == K_VAR) return true;
    if (n.kind == K_NEG || n.kind == K_GROUP) return eq_cid(c, W, n.a, f);
    if (n.kind == K_BADD || n.kind == K_BSUB || n.kind == K_REQ || n.kind == K_BMUL || n.kind == K_BDIV)
        return eq_cid(c, W, n.a, f) && eq_cid(c, W, n.b, f);
    if (n.kind != K_RFN && n.kind != K_BPOW) return false;
    if (n.kind == K_RFN ? n.id == F_EXP || n.id == F_ALOG : raw_has_var(c, n.b, var)) {
        if (n.kind == K_BPOW && (raw_has_var(c, n.a, var) || lm_sgn(c, canon(c, n.a)) != 1)) return false;
        f->in++, ok = eq_cid(c, W, n.kind == K_RFN ? n.a : n.b, f), f->in--;
        return ok;
    }
    sq = n.kind == K_BPOW || n.id == F_SQRT;
    if (n.kind == K_BPOW) {
        k = canon(c, n.b);
        if (c->st != CASIM_OK || !is_num(c, k) || val(c, k)->q > 2) return false;
        if (val(c, k)->q == 1) return eq_cid(c, W, n.a, f);
    } else if (!sq && n.id != F_LN && n.id != F_LOG) return false;
    k = canon(c, n.a);
    if (c->st != CASIM_OK || f->in || !eq_rational(c, k, var) || (sq && !eq_sqfree(c, W, k))) return false;
    return f->key ? cmp(c, f->key, k) == 0 : (f->key = k, true);
}
/* whether the rows ls_print gives u ≠ 0 or u > 0 (k) leave out a complex zero of u: X^2+1 has none, X^4-1's are X≠-1;
   X≠1. Any other u is its own row */
static EQF bool eq_miss(ctx *c, ref u, char k, int var)
{
    smrow rows[SM_ROWS];
    ref a[SOLVE_DEG + 1];
    int n = 0;
    td_rows(c, rows, &n, u, k);
    return n == 0 || (n == 2 && eq_coefs(c, u, var, a) != 2);
}
/* under the bit: whether EVERY X holds (above), and, where X isn't real, the conditions whose zeros the rows would leave
   out, put last in Q from D->n on: each is a row u≠0 of its own (abacus #27946) */
static EQF bool eq_every(ctx *c, eqw *W, eqdom *Q, cdset *S, tdc *D)
{
    eqid f = {0, 0};
    int m = 0;
    for (int j = 0; j < Q->n; j++)
        if (Q->k[j] == 'e') Q->k[j] = '>';                              /* a row's kind (D->k is Q's) */
    if (!(W->cxb & 1) || eq_real(c, Q, W->var)) return ls_note(c, S, D, 27, 0);
    if (!eq_cid(c, W, W->typed, &f)) return false;
    for (int j = 0; j < Q->n; j++) {
        ref u = Q->u[j], g = canon(c, u);
        char k = Q->k[j];
        g = ls_unit(c, k == 'n' ? td_g(c, g, 'n') : g, k == '>' ? '>' : '!');
        if (c->st == CASIM_OK && k != 'g' && eq_miss(c, g, k == '>' ? '>' : '!', W->var)) {
            Q->u[j] = g;
            continue;
        }
        Q->u[j] = Q->u[m], Q->k[j] = Q->k[m], Q->u[m] = u, Q->k[m++] = k;
    }
    D->n = m;
    return c->st == CASIM_OK && ls_note(c, S, D, 27, 0);
}
static EQF void eq_rows(ctx *c, out_t *w, const eqdom *Q, cdset *S, const tdc *D)
{
    smrow rows[EQ_CONDS];
    int n = 0;
    ls_print(c, w, S);
    for (int i = D->n; i < Q->n; i++) sm_row(c, rows, &n, Q->u[i], '!', small(c, C_0), 26);
    rows_put(c, w, rows, n, true);
}

/* pw refused the text (c->st): true when it is answered here, or refused with a status of its own */
static EQF bool eq_run(ctx *c, out_t *w, int var, size_t base)
{
    casim_status was = c->st;
    ref wr, n, e;
    eqw *W;
    eqdom *Q;
again:
    c->st = CASIM_OK;
    td_drop(c, base);
    n = parse(c);                                       /* whether the text is this path's before it takes room */
    if (c->st != CASIM_OK || !raw_np(c, n, var)) goto no;
    e = canon(c, n);                                    /* its refusal (TAN(π÷2)) before the work space is taken */
    if (c->st == CASIM_OK && nd(c, e)->kind == K_EQ) e = ib_canon(c, add2(c, nd(c, e)->a, ib_neg(c, nd(c, e)->b)));
    if (c->st != CASIM_OK || contains(c, e, 26)) goto no;
    wr = grab(c, (sizeof(eqw) + sizeof(eqdom) + 7) / 8u * 8u + SOLVE_DEG * sizeof(iroot));   /* CAS 062: rs's rounding,
       not 8 more: eqw's 8 new bytes (host) took that slack, so the solve's arena is what 1.25.0's was */
    if (c->st != CASIM_OK) goto no;
    W = (eqw *)(void *)nd(c, wr), memset(W, 0, sizeof *W), W->var = var, W->w = w, W->typed = n, W->S.eq57 = true, Q = (eqdom *)(W + 1);
    W->bu = (uint8_t)((base & 1) << 3 | (base & 2) << 6 | (c->starved ? 16 : 0));
    W->rs = wr + (ref)((sizeof(eqw) + sizeof(eqdom) + 7) / 8u);
    W->letters = (nd(c, n)->kind == K_REQ ? raw_letter(c, nd(c, n)->a, var) || raw_letter(c, nd(c, n)->b, var) : raw_letter(c, n, var));
    if (W->letters) {
        if (eq_tree(c, W, e) || W->done) {
            if (!W->done && c->st == CASIM_OK) puts_(w, "NO SOLUTION"), ls_print(c, w, &W->S);    /* each value of the kernel had none */
            return true;
        }
    } else if (eq_dom(c, n, var, Q)) {
        W->cx = W->cxb = CXB(c);                        /* CAS 062; CAS 065: whatever the line holds */
        if (!is_k(c, e, 0, 1) && eq_rational(c, e, var) && eq_plain(c, W, Q, e, base)) return true;
        if (c->st == CASIM_OK && eq_tree(c, W, e)) {
            if (W->ident) {                                             /* EVERY X, where the typed text has a value */
                cdset S = {{0}, {0}, true, 0};
                tdc D;
                char name[2] = {(char)('A' + var), '\0'};
                D.u = Q->u, D.k = Q->k, D.n = Q->n;
                if (W->n || W->left || !eq_every(c, W, Q, &S, &D)) goto no;
                puts_(w, "EVERY "), puts_(w, name), eq_rows(c, w, Q, &S, &D);
            } else if (W->bu & 32 && eq_fams(c, W, false)) { base |= 2; goto again; }   /* CAS 066: a family only beside all others */
            else if (eq_cxk(W, Q), eq_conds(c, W, Q)) eq_line(c, W, e);
            return true;
        }
    }
    if (c->st == CASIM_NO_ROOM && (W->bu & 12) == 4) {    /* CAS 064: out of room after a reading in base u, maybe in
                                                             another factor: the whole line once more without it */
        c->starved = W->bu & 16, base |= 1;              /* base's low bit: base u off (td_drop ignores it) */
        goto again;
    }
    if (c->st != CASIM_OK && c->st != CASIM_NOT_POLYNOMIAL && c->st != CASIM_NOT_NUMERIC) return true;
no:
    if (c->starved) return c->st = CASIM_NO_ROOM, true;
    c->sub_var = -1;
    td_drop(c, base);
    c->st = CASIM_OK, parse(c);                          /* the typed tree again, where it was: pw_refused reads it */
    c->st = was;
    return false;
}

/* ---- matrices with numbers (unit CAS 052, work/052-matrices.md) ---- */

/* Wide integers for the exact work, sign and magnitude in 32-bit limbs, in the arena. Each is made with the bits its
   operation's result can reach, from the operands' bit lengths (§7): a product bitlen(a)+bitlen(b), a sum the larger
   plus 1, an exact quotient bitlen(a)-bitlen(b)+1. Every operation checks that need against the room the value was
   made with before it writes a limb, so a short size refuses and never writes past (abacus #22228). */
typedef struct {
    uint16_t n;                 /* limbs in use, the top one nonzero; 0 is the number 0 */
    uint16_t lim;               /* limbs held */
    uint16_t cap;               /* bits held */
    uint8_t neg;
    uint32_t d[];
} wz;

static wz *wzp(const ctx *c, ref r)
{
    return (wz *)(void *)(c->mem + (size_t)r * 8u);
}

static unsigned wz_bits(const wz *a)
{
    return a->n ? (unsigned)a->n * 32u - (unsigned)__builtin_clz(a->d[a->n - 1]) : 0;
}

static void wz_norm(wz *a)
{
    while (a->n && !a->d[a->n - 1]) a->n--;
    if (!a->n) a->neg = 0;
}

static ref wz_new(ctx *c, unsigned bits)
{
    unsigned lim = (bits + 31u) / 32u;
    ref r;
    if (bits > 65535u) {
        if (c->st == CASIM_OK) c->st = CASIM_NO_ROOM;
        return 0;
    }
    r = grab(c, sizeof(wz) + (size_t)lim * 4u + WZ_RZ);
    if (r) {
        wzp(c, r)->lim = (uint16_t)lim;
        wzp(c, r)->cap = (uint16_t)bits;
        RZ_SHUT(wzp(c, r)->d + lim, WZ_RZ);
    }
    return r;
}

/* Whether r holds need bits; a size the operations make always does, so a refusal here is a fault (TOO_LONG, which the
   rule counts wrong: §5) */
static bool wz_room(ctx *c, const wz *r, unsigned need)
{
    if (need <= r->cap && (need + 31u) / 32u <= r->lim) return true;
    if (c->st == CASIM_OK) c->st = CASIM_TOO_LONG;
    return false;
}

static ref wz_int(ctx *c, int64_t v)
{
    uint64_t m = v < 0 ? 0u - (uint64_t)v : (uint64_t)v;
    unsigned hi = (uint32_t)(m >> 32), lo = (uint32_t)m;
    unsigned need = hi ? 64u - (unsigned)__builtin_clz(hi) : lo ? 32u - (unsigned)__builtin_clz(lo) : 0;
    ref r = wz_new(c, need);
    wz *w;
    if (!r || !wz_room(c, wzp(c, r), need)) return 0;
    w = wzp(c, r);
    w->neg = v < 0;
    if (lo || hi) w->d[0] = lo, w->n = 1;
    if (hi) w->d[1] = hi, w->n = 2;
    return r;
}

static int wz_cmpm(const wz *a, const wz *b)
{
    if (a->n != b->n) return a->n < b->n ? -1 : 1;
    for (int i = a->n - 1; i >= 0; i--)
        if (a->d[i] != b->d[i]) return a->d[i] < b->d[i] ? -1 : 1;
    return 0;
}

/* |a| -= |b|, |a| >= |b| */
static void wz_subm(wz *a, const wz *b)
{
    int64_t k = 0;
    for (int i = 0; i < a->n; i++) {
        k += (int64_t)a->d[i] - (i < b->n ? (int64_t)b->d[i] : 0);
        a->d[i] = (uint32_t)k;
        k = k < 0 ? -1 : 0;
    }
    wz_norm(a);
}

/* a × 2 + bit, in place, within the room the caller checked */
static void wz_shl1(wz *a, unsigned bit)
{
    uint32_t k = bit;
    for (int i = 0; i < a->n; i++) {
        uint32_t t = a->d[i] >> 31;
        a->d[i] = a->d[i] << 1 | k;
        k = t;
    }
    if (k) a->d[a->n++] = k;
}

static ref wz_mul(ctx *c, ref ra, ref rb)
{
    unsigned need;
    ref r;
    const wz *a, *b;
    wz *w;
    if (!ra || !rb) return 0;
    need = wz_bits(wzp(c, ra)) + wz_bits(wzp(c, rb));
    if (!(r = wz_new(c, need)) || !wz_room(c, wzp(c, r), need)) return 0;
    a = wzp(c, ra), b = wzp(c, rb), w = wzp(c, r);
    /* a's and b's limbs below need's: every index written is below w->lim, the top carry when it isn't 0 */
    for (int i = 0; i < a->n; i++) {
        uint64_t k = 0;
        for (int j = 0; j < b->n; j++) {
            k += (uint64_t)a->d[i] * b->d[j] + w->d[i + j];
            w->d[i + j] = (uint32_t)k;
            k >>= 32;
        }
        if (k) w->d[i + b->n] = (uint32_t)k;
    }
    w->n = w->lim;
    w->neg = a->neg ^ b->neg;
    wz_norm(w);
    return r;
}

/* a + b, or a - b with sub */
static ref wz_add(ctx *c, ref ra, ref rb, bool sub)
{
    unsigned ba, bb, need;
    ref r;
    const wz *a, *b;
    wz *w;
    bool bn;
    if (!ra || !rb) return 0;
    ba = wz_bits(wzp(c, ra)), bb = wz_bits(wzp(c, rb)), need = (ba > bb ? ba : bb) + 1;
    if (!(r = wz_new(c, need)) || !wz_room(c, wzp(c, r), need)) return 0;
    a = wzp(c, ra), b = wzp(c, rb), w = wzp(c, r);
    bn = b->neg ^ sub;
    if (a->neg == bn) {
        uint64_t k = 0;
        int n = a->n > b->n ? a->n : b->n;
        for (int i = 0; i < n; i++) {
            k += (uint64_t)(i < a->n ? a->d[i] : 0) + (i < b->n ? b->d[i] : 0);
            w->d[i] = (uint32_t)k;
            k >>= 32;
        }
        w->n = (uint16_t)n;
        if (k) w->d[w->n++] = (uint32_t)k;
        w->neg = a->neg;
    } else {
        const wz *x = wz_cmpm(a, b) >= 0 ? a : b, *y = x == a ? b : a;
        memcpy(w->d, x->d, (size_t)x->n * 4u);
        w->n = x->n;
        wz_subm(w, y);
        w->neg = x == a ? a->neg : bn;
    }
    wz_norm(w);
    return r;
}

/* a ÷ b, exact (b divides a), bit by bit */
static ref wz_div(ctx *c, ref ra, ref rb)
{
    unsigned ba, bb, need;
    ref q, rm;
    size_t mark;
    const wz *a, *b;
    wz *w, *m;
    if (!ra || !rb) return 0;
    ba = wz_bits(wzp(c, ra)), bb = wz_bits(wzp(c, rb)), need = ba >= bb ? ba - bb + 1 : 1;
    if (!(q = wz_new(c, need)) || !wz_room(c, wzp(c, q), need)) return 0;
    mark = c->used;
    if (!(rm = wz_new(c, bb + 1)) || !wz_room(c, wzp(c, rm), bb + 1)) return 0;     /* the remainder, below 2|b| */
    a = wzp(c, ra), b = wzp(c, rb), w = wzp(c, q), m = wzp(c, rm);
    for (int i = (int)ba - 1; i >= 0; i--) {
        wz_shl1(m, a->d[i / 32] >> (i % 32) & 1u);
        if (wz_cmpm(m, b) >= 0) {
            if ((unsigned)i >= w->cap) {
                if (c->st == CASIM_OK) c->st = CASIM_TOO_LONG;      /* a quotient past its bound: a fault */
                return 0;
            }
            wz_subm(m, b);
            w->d[i / 32] |= 1u << (i % 32);
        }
    }
    w->n = w->lim;
    w->neg = a->neg ^ b->neg;
    wz_norm(w);
    c->used = mark;
    return q;
}

/* gcd(|a|, |b|), binary; gcd(a, 0) is |a| */
static ref wz_gcd(ctx *c, ref ra, ref rb)
{
    unsigned ba, bb, need, k = 0;
    ref g, ru, rv;
    size_t mark;
    wz *u, *v;
    if (!ra || !rb) return 0;
    ba = wz_bits(wzp(c, ra)), bb = wz_bits(wzp(c, rb));
    need = !ba ? bb : !bb ? ba : ba < bb ? ba : bb;
    if (!(g = wz_new(c, need)) || !wz_room(c, wzp(c, g), need)) return 0;
    mark = c->used;
    if (!(ru = wz_new(c, ba)) || !(rv = wz_new(c, bb)) || !wz_room(c, wzp(c, ru), ba) ||
        !wz_room(c, wzp(c, rv), bb)) return 0;
    u = wzp(c, ru), v = wzp(c, rv);
    memcpy(u->d, wzp(c, ra)->d, (size_t)wzp(c, ra)->n * 4u), u->n = wzp(c, ra)->n;
    memcpy(v->d, wzp(c, rb)->d, (size_t)wzp(c, rb)->n * 4u), v->n = wzp(c, rb)->n;
    if (u->n && v->n) {
        while (!((u->d[0] | v->d[0]) & 1u)) {
            /* the common 2s, counted and shifted out of both */
            for (wz *x = u;; x = v) {
                for (int i = 0; i < x->n; i++) x->d[i] = x->d[i] >> 1 | (i + 1 < x->n ? x->d[i + 1] << 31 : 0);
                wz_norm(x);
                if (x == v) break;
            }
            k++;
        }
        while (v->n) {
            wz *t;
            while (!(v->d[0] & 1u)) {
                for (int i = 0; i < v->n; i++) v->d[i] = v->d[i] >> 1 | (i + 1 < v->n ? v->d[i + 1] << 31 : 0);
                wz_norm(v);
            }
            while (u->n && !(u->d[0] & 1u)) {
                for (int i = 0; i < u->n; i++) u->d[i] = u->d[i] >> 1 | (i + 1 < u->n ? u->d[i + 1] << 31 : 0);
                wz_norm(u);
            }
            if (wz_cmpm(u, v) > 0) t = u, u = v, v = t;
            wz_subm(v, u);
        }
    } else if (!u->n) u = v;
    {
        wz *w = wzp(c, g);
        memcpy(w->d, u->d, (size_t)u->n * 4u);
        w->n = u->n;
        while (k--) wz_shl1(w, 0);       /* within need: the gcd divides both */
    }
    c->used = mark;
    return g;
}

/* CAS 059: f's distinct real roots, counted exactly by Sturm's chain: f, f', then each pseudo-remainder negated, in
   the wide integers above, each member divided by the gcd of its coefficients (a positive factor keeps every sign).
   The count is the signs' changes at −∞ less those at +∞. -1 where it can't finish: the arena, or a wide integer past
   its bound; then the status, the starved mark and the arena are as they were, so the line prints as it would without
   the count.
   CAS 061: with pos, f's distinct roots in (0, ∞) instead (-1 the same way): the signs' changes at 0 (each member's
   constant term, a 0 skipped) less those at +∞. Sturm's count over (a, b] needs f(a) ≠ 0, so f is taken without its
   factor t^m first. A member's signs at ±∞ are read again from a, the member before it, and the status put back is
   CASIM_OK, which it was on the way in; both keep the frame as it was (tests/frames, and the S3's). */
static void wz_pack(ctx *c, size_t base, ref *v, int n);
static EQF int ip_nreal(ctx *c, const ipoly *f, bool pos)
{
    enum { W_ = SOLVE_DEG + 1 };
    bool starved = c->starved;
    size_t mark = c->used, base;
    ref vr, *v, *a, *b, *r, g;
    int m = 0, na, nb, nr, dn = 0, dz = 0, s0 = 0, n = -1;
    if (c->st != CASIM_OK) return -1;                                   /* so the status to put back is CASIM_OK */
    if (pos) while (m < f->n && !f->a[m]) m++;
    na = f->n - m, nb = na - 1;
    vr = grab(c, 3 * W_ * sizeof(ref));
    if (!vr || na < 1) goto out;
    v = (ref *)(void *)nd(c, vr), a = v, b = v + W_, r = v + 2 * W_, base = c->used;
    for (int i = 0; i <= na; i++) a[i] = wz_int(c, f->a[i + m]);
    for (int i = 1; i <= na; i++) b[i - 1] = wz_int(c, (int64_t)i * f->a[i + m]);
    for (int k = 0; c->st == CASIM_OK; k++) {
        ref *p = k == 0 ? a : b;
        int np = k == 0 ? na : nb, s, t;
        if (k > 0) {                                                    /* p ÷ the gcd of its coefficients */
            g = wz_gcd(c, p[0], p[np]);                                 /* |gcd|, a constant's too */
            for (int i = 1; i < np; i++) g = wz_gcd(c, g, p[i]);
            if (!g) break;
            if (wz_bits(wzp(c, g)) > 1) for (int i = 0; i <= np; i++) p[i] = wz_div(c, p[i], g);
            wz_pack(c, base, v, 3 * W_);
            if (c->st != CASIM_OK) break;
        }
        s = wzp(c, p[np])->neg ? -1 : 1, t = np & 1 ? -s : s;           /* its sign at +∞ and at −∞ */
        if (k > 0) {                                                    /* against a's, the member before it */
            int q = wzp(c, a[na])->neg ? -1 : 1, u = na & 1 ? -q : q;
            dn += (t != u) - (s != q), dz -= s != q;
        }
        if (wzp(c, p[0])->n) {                                          /* its sign at 0 */
            int z = wzp(c, p[0])->neg ? -1 : 1;
            dz += s0 && z != s0, s0 = z;
        }
        if (k == 0) continue;
        if (nb == 0) {
            n = dn;
            break;
        }
        {
            int steps = 0;
            for (int i = 0; i <= na; i++) r[i] = a[i];                  /* r = lc(b)^steps a − q b */
            nr = na;
            while (nr >= nb && c->st == CASIM_OK) {
                ref lr = r[nr];
                int d = nr - nb;
                for (int i = 0; i < nr; i++) r[i] = wz_mul(c, r[i], b[nb]);
                for (int i = 0; i < nb; i++) r[i + d] = wz_add(c, r[i + d], wz_mul(c, lr, b[i]), true);
                r[nr--] = 0, steps++;
                while (nr > 0 && r[nr] && !wzp(c, r[nr])->n) r[nr--] = 0;
                wz_pack(c, base, v, 3 * W_);
                if (c->st != CASIM_OK || !r[0] || (nr == 0 && !wzp(c, r[0])->n)) break;
            }
            if (c->st != CASIM_OK) break;
            if (nr == 0 && !wzp(c, r[0])->n) {                          /* the last is the gcd: repeated roots */
                n = dn;
                break;
            }
            if (!(wzp(c, b[nb])->neg && steps & 1))
                for (int i = 0; i <= nr; i++) if (wzp(c, r[i])->n) wzp(c, r[i])->neg ^= 1;
            for (int i = 0; i < W_; i++) a[i] = i <= nb ? b[i] : 0, b[i] = i <= nr ? r[i] : 0, r[i] = 0;
            na = nb, nb = nr;
        }
    }
out:
    if (pos && n >= 0) n = dz;
    c->st = CASIM_OK, c->starved = starved, c->used = mark;
    return n;
}

/* ---- CAS 062 (work/062-status.md): complex answers on LN, LOG and SQRT lines under the bit ----
   A complex answer x = (A + B√r i)/D (irr 2) is read exactly: a polynomial's value there, times D^n, is re + im√r i
   in the wide integers, and every check is on the signs of such values (a positive factor never changes one). */
typedef struct { ref re, im; } cxv;

static int wz_sg(ctx *c, ref a)                         /* 2: not made (no room) */
{
    return !a ? 2 : !wzp(c, a)->n ? 0 : wzp(c, a)->neg ? -1 : 1;
}

static cxv cx_mul(ctx *c, cxv a, cxv b, int64_t r)
{
    cxv p;
    p.re = wz_add(c, wz_mul(c, a.re, b.re), wz_mul(c, wz_mul(c, a.im, b.im), wz_int(c, r)), true);
    p.im = wz_add(c, wz_mul(c, a.re, b.im), wz_mul(c, a.im, b.re), false);
    return p;
}

static cxv cx_conj(ctx *c, cxv a)
{
    a.im = wz_add(c, wz_int(c, 0), a.im, true);
    return a;
}

/* f(x) × D^N (N ≥ f's degree), Horner's way: values made at one N compare */
static EQF cxv cx_ev(ctx *c, const ipoly *f, const iroot *x, int N)
{
    cxv s = {wz_int(c, f->a[f->n]), wz_int(c, 0)}, t = {wz_int(c, x->A), wz_int(c, x->B)};
    ref dp = wz_int(c, 1), d = wz_int(c, x->D);
    for (int k = f->n - 1; k >= 0; k--) {
        dp = wz_mul(c, dp, d), s = cx_mul(c, s, t, x->r);
        s.re = wz_add(c, s.re, wz_mul(c, wz_int(c, f->a[k]), dp), false);
    }
    for (int k = f->n; k < N; k++) s.re = wz_mul(c, s.re, d), s.im = wz_mul(c, s.im, d);
    return s;
}

/* a tower element with no surd, p0 ÷ p4, at x: p0 conj(p4), which has its Arg; false where it can't be read */
static EQF bool cx_el(ctx *c, const tw *t, const iroot *x, cxv *v)
{
    *v = cx_mul(c, cx_ev(c, &t->p[0], x, t->p[0].n), cx_conj(c, cx_ev(c, &t->p[4], x, t->p[4].n)), x->r);
    return wz_sg(c, v->re) < 2 && wz_sg(c, v->im) < 2;
}

/* j with Arg a + Arg b = Arg(ab) + 2πj, Arg in (−π, π] (abacus #26312 (3)), *p = ab; 2 where it can't be read */
static EQF int cx_j(ctx *c, cxv a, cxv b, int64_t r, cxv *p)
{
    int sa = wz_sg(c, a.im), sb = wz_sg(c, b.im), ip, rp, pa, pb;
    *p = cx_mul(c, a, b, r), ip = wz_sg(c, p->im), rp = wz_sg(c, p->re);
    if (sa > 1 || sb > 1 || ip > 1 || rp > 1) return 2;
    if (sa > 0 && sb > 0) return ip < 0;                                /* (0, 2π): π itself is in */
    if (sa < 0 && sb < 0) return -(ip > 0 || (ip == 0 && rp < 0));      /* (−2π, 0): −π is out */
    if (sa * sb < 0) return 0;
    pa = !sa && wz_sg(c, a.re) < 0, pb = !sb && wz_sg(c, b.re) < 0;     /* an Arg of π */
    if (pa && pb) return 1;
    if (pa) return sb > 0;
    if (pb) return sa > 0;
    return 0;
}

/* a^n (n ≥ 1) into *p, with *k: n Arg a = Arg(a^n) + 2π k, by squaring; false where it can't be read */
static EQF bool cx_pow(ctx *c, cxv a, int64_t n, int64_t r, cxv *p, int64_t *k)
{
    cxv t;
    int64_t kb = 0;
    bool first = true;
    int j;
    *k = 0;
    while (n) {
        if (n & 1) {
            if (first) *p = a, *k = kb, first = false;
            else if ((j = cx_j(c, *p, a, r, &t)) > 1) return false;
            else *k += kb + j, *p = t;
        }
        if ((n >>= 1) != 0) {
            if ((j = cx_j(c, a, a, r, &t)) > 1) return false;
            kb = 2 * kb + j, a = t;
        }
    }
    return true;
}

/* g's sign at real answer i: 1, −1, 0; 2 not known (eq_at's reading) */
static EQF int eq_sg1(ctx *c, eqw *W, ref g, int i)
{
    const iroot *x = &eq_rs(c, W)[i];
    tw *t = tw_new(c);
    int s;
    W->ns = 0;
    if (!t) return 2;
    if (x->irr != 3 && tw_read(c, W, g, t)) {
        ipoly m;
        if (!eq_min(W, x, &m)) return 2;
        s = tw_sgn(c, W, t, W->ns, x, &m);
        if (s != 5) return s > 1 ? 2 : s;
    }
    if (c->st == CASIM_NO_ROOM && !c->starved) c->st = CASIM_OK;
    s = eq_val(c, W, g, x);
    return s > 1 ? 2 : s;
}

/* eq_sg1, with its work given back: one argument's tower at a time, so a line's checks fit where its answers do */
static EQF int eq_sg(ctx *c, eqw *W, ref g, int i)
{
    size_t mark = c->used;
    int s = eq_sg1(c, W, g, i);
    if (c->st == CASIM_OK) c->used = mark;
    return s;
}

/* The answers from n0 on of a LN or LOG line Σ m_i LN(u_i) + K = 0, read as Π u_i^n_i = EXP(−L K), n_i = L m_i: kept
   only where the typed line holds on the principal branch. Each u_i ≠ 0, and Σ n_i Arg u_i = 0: the product is
   positive there, so that is the winding k = 0 (cx_j). A real answer's Args are 0 or π, so the n_i of the u_i below 0
   must add to 0. An answer not read is dropped and counted left (PARTIAL). */
static EQF bool eq_cxlog(ctx *c, eqw *W, const kwork *Z, int n, int64_t L)
{
    int m = W->n0;
    if (!(W->cxb & 1)) return true;
    for (int i = W->n0; i < W->n && c->st == CASIM_OK; i++) {
        size_t mark = c->used;
        iroot x = eq_rs(c, W)[i];
        cxv tot = {0, 0}, v, p;
        int64_t k = 0, neg = 0, kp;
        int ok = 1;                                     /* 1 holds, 0 fails, 2 not read */
        tw *e = x.irr == 2 ? tw_new(c) : NULL;
        for (int t = 0; t < n && ok == 1; t++) {
            int64_t w;
            const rat *mi;
            if (Z->K[t].cls == KN_NONE) continue;
            mi = val(c, Z->co[t]), w = mi->p * (L / mi->q);
            if (x.irr != 2) {
                int s = eq_sg(c, W, Z->K[t].u, i);
                ok = s == 2 ? 2 : s != 0;
                if (s < 0) neg += w;
                continue;
            }
            {
                W->ns = 0;
                if (!e || !tw_read(c, W, Z->K[t].u, e) || W->ns || !cx_el(c, e, &x, &v)) {
                    if (c->st == CASIM_NO_ROOM && !c->starved) c->st = CASIM_OK;
                    ok = 2;
                    break;
                }
            }
            if (!wz_sg(c, v.re) && !wz_sg(c, v.im)) ok = 0;
            else {
                if (w < 0) {                            /* −Arg u = Arg conj(u), but −π for u < 0 is π − 2π */
                    if (!wz_sg(c, v.im) && wz_sg(c, v.re) < 0) k += w;
                    v = cx_conj(c, v), w = -w;
                }
                if (!cx_pow(c, v, w, x.r, &p, &kp)) ok = 2;
                else if (k += kp, !tot.re) tot = p;
                else if ((kp = cx_j(c, tot, p, x.r, &v)) > 1) ok = 2;
                else k += kp, tot = v;
            }
        }
        if (ok == 1 && (x.irr == 2 ? k : neg) != 0) ok = 0;
        if (c->st != CASIM_OK) break;
        c->used = mark;
        if (ok == 2) W->left += x.mult;
        if (ok == 1) W->x[m] = W->x[i], eq_rs(c, W)[m++] = x;
    }
    if (c->st == CASIM_OK) W->n = m;
    return c->st == CASIM_OK;
}

/* E at a real x where tw_sgn found no value (3): a zero denominator fails; a radicand below 0 (√U = i√(−U) there)
   makes E = Re + i Im, each a real element over the |U|, and E is 0 where both are. 0 holds, 1 fails, 4 not read */
static EQF int eq_twneg(ctx *c, eqw *W, const tw *E, int lev, const iroot *x, const ipoly *m)
{
    size_t mark = c->used;
    tw *P = tw_new(c), *I = tw_new(c);
    int neg = 0, sr = 4, si;
    if (!P || !I) return 4;
    for (int j = 0; j < lev; j++) {
        int su = tw_sgn(c, W, &W->U[j], j, x, m);
        if (su > 1) goto end;
        if (su < 0 && (W->ab >> j & 1)) goto end;       /* CAS 067: |t| with t not real, not √(t²): |√X| at X < 0 */
        if (su < 0) neg |= 1 << j;
    }
    if (!neg) sr = 1;                                   /* only where p4 is 0 and tw_sgn's N isn't */
    if (!neg || (lev == 2 && (neg & 1) && !(ipz(&W->U[1].p[1]) && ipz(&W->U[1].p[3])))) goto end;  /* a nested i */
    memset(P, 0, sizeof *P), memset(I, 0, sizeof *I), P->p[4].a[0] = I->p[4].a[0] = 1;
    for (int q = 0; q < 1 << lev; q++) {                /* the term p_q s^q: an i for each imaginary surd in it */
        int ic = __builtin_popcount((unsigned)(q & neg));
        tw *T = ic & 1 ? I : P;
        T->p[q] = E->p[q];
        if (ic == 2) for (int i = 0; i <= T->p[q].n; i++) T->p[q].a[i] = -T->p[q].a[i];
    }
    for (int j = 0; j < lev; j++)
        if (neg >> j & 1) for (int q = 0; q < 4; q++) for (int i = 0; i <= W->U[j].p[q].n; i++) W->U[j].p[q].a[i] = -W->U[j].p[q].a[i];
    sr = tw_sgn(c, W, P, lev, x, m), si = tw_sgn(c, W, I, lev, x, m);
    for (int j = 0; j < lev; j++)
        if (neg >> j & 1) for (int q = 0; q < 4; q++) for (int i = 0; i <= W->U[j].p[q].n; i++) W->U[j].p[q].a[i] = -W->U[j].p[q].a[i];
    c->used = mark;
    sr = sr > 1 || si > 1 ? 4 : sr || si;
end:
    return ip_sgn(&E->p[4], x, m) ? sr : sr == 1 ? 3 : 5;         /* CAS 069: p4 is 0: sr is N's, as in tw_sgn */
}

static bool cx_eq(ctx *c, cxv a, cxv b)                 /* a = b exactly */
{
    return !wz_sg(c, wz_add(c, a.re, b.re, true)) && !wz_sg(c, wz_add(c, a.im, b.im, true));
}

/* E at a complex x. One surd: E = (p0 + p1√U)/p4 is 0 on the principal branch where p0 = p1 = 0, or where
   B = −p0/p1 has B² = U and is the principal root: B = 0, Re B > 0, or Re B = 0 and Im B > 0 (abacus #26312 (4)).
   Two surds: only √U1 − √U2 times a number, where U1 = U2 there. 0 holds, 1 fails, 4 not read */
static EQF int eq_twcx(ctx *c, eqw *W, const tw *E, int lev, const iroot *x)
{
    size_t mark = c->used;
    int N = 0, s = 4, i = ipz(&E->p[1]) && ipz(&E->p[3]) ? lev : 1;                           /* the surd it holds (CAS 069) */
    cxv a, b, u, w, q;
    for (int k = 0; k < 5; k++) N = E->p[k].n > N ? E->p[k].n : N;
    for (int j = 0; j < lev; j++) for (int k = 0; k < 5; k++) N = W->U[j].p[k].n > N ? W->U[j].p[k].n : N;
    if ((lev == 1 || i == 2 || (ipz(&E->p[2]) && ipz(&E->p[3]))) && ipz(&W->U[i - 1].p[1])) {
        a = cx_ev(c, &E->p[0], x, N), b = cx_ev(c, &E->p[i], x, N), u = cx_ev(c, &W->U[i - 1].p[0], x, N), w = cx_ev(c, &W->U[i - 1].p[4], x, N);
        if (!wz_sg(c, b.re) && !wz_sg(c, b.im)) s = wz_sg(c, a.re) || wz_sg(c, a.im);
        else if (!cx_eq(c, cx_mul(c, cx_mul(c, a, a, x->r), w, x->r), cx_mul(c, cx_mul(c, b, b, x->r), u, x->r))) s = 1;
        else {
            int re, im;
            q = cx_mul(c, a, cx_conj(c, b), x->r), re = -wz_sg(c, q.re), im = -wz_sg(c, q.im);     /* B's direction */
            s = (re == 0 && im == 0) || re > 0 || (re == 0 && im > 0) ? 0 : 1;
        }
    } else if (lev == 2 && ipz(&E->p[0]) && ipz(&E->p[3]) && ipz(&W->U[1].p[1]) && ipz(&W->U[1].p[3])) {
        a = cx_ev(c, &E->p[1], x, N), b = cx_ev(c, &E->p[2], x, N);
        u = cx_mul(c, cx_ev(c, &W->U[0].p[0], x, N), cx_ev(c, &W->U[1].p[4], x, N), x->r);
        w = cx_mul(c, cx_ev(c, &W->U[1].p[0], x, N), cx_ev(c, &W->U[0].p[4], x, N), x->r);
        if (cx_eq(c, a, cx_conj(c, cx_conj(c, b))) || !cx_eq(c, u, w)) s = 4;
        else s = cx_eq(c, a, (cxv){wz_add(c, wz_int(c, 0), b.re, true), wz_add(c, wz_int(c, 0), b.im, true)}) ? 0 : 4;
    }
    c->used = mark;
    return s;
}
/* eq_twcx; where E's p4 is 0 at x, 5 for a 0 or 4 (CAS 069, as in tw_sgn); 4 where that isn't read */
static EQF int eq_cxp4(ctx *c, eqw *W, const tw *E, int lev, const iroot *x)
{
    size_t mark = c->used;
    int s = eq_twcx(c, W, E, lev, x), r, i;
    if (s != 1) {
        cxv d = cx_ev(c, &E->p[4], x, E->p[4].n);
        r = wz_sg(c, d.re), i = wz_sg(c, d.im), s = r > 1 || i > 1 ? 4 : r || i ? s : 5;
    }
    if (c->st == CASIM_TOO_LONG || c->st == CASIM_NO_ROOM) c->st = c->starved ? c->st : CASIM_OK, s = 4;
    c->used = mark;
    return s;
}

/* eq_twneg, or 4 where the arena has no room for it: that X is counted left and the line is still answered */
static EQF int eq_twim(ctx *c, eqw *W, const tw *E, int lev, const iroot *x, const ipoly *m)
{
    size_t mark = c->used;
    bool was = c->starved;
    int s = eq_twneg(c, W, E, lev, x, m);
    if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK, c->starved = was, c->used = mark, s = 4;
    return s;
}

/* E (a tower element with surds) at answer x: 0 it is 0 there; 2 not decided (UNDECIDED, as before); under the bit
   (W->cx) also a complex x, and a real x where a radicand is below 0; 4 not read (PARTIAL), 5 as tw_sgn's */
static EQF int eq_twat(ctx *c, eqw *W, const tw *E, int was, const iroot *x, const ipoly *m)
{
    int s;
    if (x->irr == 2) return W->cx ? eq_cxp4(c, W, E, was, x) : 2;
    if (x->irr > 1 && x->irr < BQ_C) return 4;                          /* no minimal polynomial (eq_min) */
    s = tw_sgn(c, W, E, was, x, m);
    if (s == 3 && (W->cxb & 1)) s = eq_twim(c, W, E, was, x, m);
    return s == 2 && W->cx ? 4 : s;
}

/* eq_twat, with an answer not read counted left and dropped */
static EQF int eq_twlf(ctx *c, eqw *W, const tw *E, int was, const iroot *x, const ipoly *m)
{
    int s = eq_twat(c, W, E, was, x, m);
    return s == 4 ? (W->left += x->mult, 1) : s;
}
/* eq_twlf at x, whose minimal polynomial m is found here; 2 where it isn't, for a real tower */
static EQF int eq_twmn(ctx *c, eqw *W, const tw *E, int was, const iroot *x)
{
    ipoly m;
    return !eq_min(W, x, &m) && !W->cx ? 2 : eq_twlf(c, W, E, was, x, &m);
}

/* the constant v is shown to have no real value: a root's radicand or a LN's argument in it is below 0 past its bound. CAS 069:
   const_val's own word isn't enough: at X = LN(3)÷LN(2) 3-2^X is 0, but its value can round to below 0. A number below 0
   times a power or an EXP is below 0 as well: lm_sgn has no bound for 2^LN(3) */
static EQF bool eq_neg(ctx *c, ref v)
{
    const node *x = nd(c, v);
    ref *k = x->kind == K_MUL && x->n == 2 ? list(c, x->a) : 0;
    return (k && is_num(c, k[0]) && val(c, k[0])->p < 0 && td_pos(c, k[1])) || lm_sgn(c, v) == -1;
}
static EQF bool eq_nreal(ctx *c, ref v)
{
    const node *x = nd(c, v);
    bool r = false;
    if (!enter(c)) return false;
    if (x->kind == K_ADD || x->kind == K_MUL) for (int i = 0; i < x->n && !r; i++) r = eq_nreal(c, list(c, nd(c, v)->a)[i]);
    else if (x->kind == K_POW || x->kind == K_FN) {
        char k = x->kind != K_FN ? 0 : x->id == F_ASIN || x->id == F_ACOS ? 'a' : x->id == F_ACOSH ? '1' : x->id == F_ATANH ? 'h' : 0;
        if (k) r = td_const(c, x->a, k) == 1;                   /* CAS 075: also outside ASIN's domain and its kin's */
        else r = (x->kind == K_FN ? x->id == F_LN || x->id == F_LOG : !eq_whole(c, x->b)) && eq_neg(c, x->a);   /* (-2)^(LN(4)÷LN(2)) is 4 */
        r = r || eq_nreal(c, nd(c, v)->a) || (nd(c, v)->kind == K_POW && eq_nreal(c, nd(c, v)->b));
    }
    c->depth--;
    return r;
}
/* g's sign at the real answer x, put in as it stands: 2 not known, 3 not a real value, 4 no value */
static EQF int eq_val(ctx *c, const eqw *W, ref g, const iroot *x)
{
    ref v;
    int s;
    if (c->st != CASIM_OK || x->irr >= BQ_C) return 2;
    v = ib_at(c, g, W->var, x->irr == 3 ? W->x[x - eq_rs(c, W)] : iroot_tree(c, x));
    if (c->st == CASIM_UNDEFINED) return c->st = CASIM_OK, 4;
    s = td_pos(c, v) ? 1 : lm_sgn(c, v);
    return s == 2 && eq_nreal(c, v) ? 3 : s;
}
/* CAS 069: r = n ÷ d, two tower elements with no conjugate brought in. Each typed divisor is tested at x where it stands:
   0 read, all of them not 0 there; 1 one is 0, so r has no value; 2 read, one not decided; 5 not read */
static EQF int tw_pair(ctx *c, eqw *W, ref r, tw *n, tw *d, const iroot *x)
{
    const node *o = nd(c, r);
    size_t mark = c->used;
    bool ok = true, nu = o->kind == K_POW && is_num(c, o->b), pw = nu && val(c, o->b)->q == 1, in = o->kind == K_ADD || o->kind == K_MUL;
    int s = 0, k, j = 0;
    long m = nu ? (long)val(c, o->b)->p : 1;
    tw *t = 0, *q = 0;
    if (!enter(c)) return 5;
    while (in && j < o->n - 1 && is_num(c, list(c, o->a)[j])) j++;            /* the part read first needs no room here */
    if (m < 0) t = n, n = d, d = t;
    if (in || o->kind == K_POW || o->kind == K_FN) s = tw_pair(c, W, in ? list(c, o->a)[j] : o->a, n, d, x);
    if (!in && !pw && s != 1) {                          /* a leaf; of a root or an ABS, only the divisors inside were asked */
        s = s ? 2 : 0;
        memset(d, 0, sizeof *d), ip_int(&d->p[0], 1), ip_int(&d->p[4], 1);
        if (m < 0) {                                     /* u^(-1÷2) is 1 over a root: a divisor too */
            rat e = *val(c, o->b);
            e.p = -m, r = power(c, o->a, num(c, &e));
        }
        ok = c->st == CASIM_OK && tw_read(c, W, r, n);
    }
    if (m < 0 && ok && s != 1 && s != 5) k = eq_twmn(c, W, n, W->ns, x), s = k == 0 ? 1 : k > 1 ? 2 : s;
    if ((in || (pw && m * m > 1)) && s != 1 && s != 5) {
        if (m < 0) t = n, n = d, d = t;
        ok = (t = tw_new(c)) && (q = tw_new(c));
        if (pw && ok) for (*t = *n, *q = *d, m = m < 0 ? -m : m; m > 1 && ok; m--) ok = tw_mul(c, W, n, n, t) && tw_mul(c, W, d, d, q);
        for (int i = 0; in && i < o->n && ok && s != 1; i++) {
            if (i == j) continue;
            k = tw_pair(c, W, list(c, o->a)[i], t, q, x), s = k ? k : s, ok = s != 5;
            if (!ok || s == 1) break;
            if (o->kind == K_MUL) ok = tw_mul(c, W, n, n, t) && tw_mul(c, W, d, d, q);
            else ok = tw_mul(c, W, n, n, q) && tw_mul(c, W, t, t, d) && tw_add(c, n, t) && tw_mul(c, W, d, d, q);
        }
    }
    c->depth--;
    if (c->st == CASIM_OK) c->used = mark;
    return ok ? s : 5;
}
/* CAS 069: whether e, a typed text, is 0 at x: 0 it is, 1 not, or no value there (its divisors have conditions of their own),
   2 not decided, 4 not read, under the bit */
static EQF int eq_typed(ctx *c, eqw *W, ref e, const iroot *x)
{
    size_t mark = c->used;
    int s = 5, k, l = W->left;
    bool was = c->starved;
    tw *n = tw_new(c), *d = tw_new(c);
    if (n && d && (s = tw_pair(c, W, e, n, d, x)) != 1 && s != 5) {
        k = eq_twmn(c, W, n, W->ns, x), s = k == 0 && s ? 5 : k;           /* a 0 counts only over divisors shown not 0 */
        if (W->left != l) s = 5;
    }
    W->left = l;
    if (c->st == CASIM_NO_ROOM) c->st = CASIM_OK, c->starved = was, s = 5;
    c->used = mark;
    if (s != 2 && s != 5) return s != 0;
    s = x->irr == 2 ? 3 : eq_val(c, W, e, x);
    if (c->st != CASIM_OK) return 2;
    td_drop(c, mark);
    if (s < 3) return s < 0 ? 1 : s;
    if (s == 4 || !(W->cxb & 1)) return 1;               /* e's functions are roots and ABS: no value is a divisor of 0 */
    return s = eq_cx0(c, W, e, '!', x), s == 2 ? 4 : s;
}
/* CAS 067: v = v × a, each re + im i */
static EQF void eq_cmul(ctx *c, ref *v, const ref *a)
{
    ref p = add2(c, mul2(c, v[0], a[0]), ib_neg(c, mul2(c, v[1], a[1]))), q = add2(c, mul2(c, v[0], a[1]), mul2(c, v[1], a[0]));
    v[0] = expand_fully(c, ib_canon(c, p)), v[1] = expand_fully(c, ib_canon(c, q));
}
static EQF ref eq_cn2(ctx *c, const ref *a)             /* re² + im² */
{
    return ib_canon(c, add2(c, power(c, a[0], small(c, C_2)), power(c, a[1], small(c, C_2))));
}
/* CAS 067, for CAS 065's reading of ABS(u): g at var = x[0] + x[1] i, as v[0] + v[1] i on the principal branch, each a
   real number's tree. 1 read; 0 not read; -1 no value there (LN(0), a divisor 0). LN(-a) = LN(a) + πi and
   (-a)^(k÷2) = a^(k÷2) i^k for a > 0; LN, a root or EXP of a number that isn't real isn't read (EXP: CAS 066) */
/* b^(a0 + a1 i), b > 0 (0: e), as v0 + v1 i. a1 may hold a family's K, where every K gives one value: 1, else 0. EQ_RNG: only
   whether a1 LN(b) is shown between -π and π (-1; else 0), where LN(b^a) = a LN(b) and (b^a)^k = b^(k a) */
enum { EQ_RNG = 128 };                                                  /* beside var */
static EQF int eq_cexp(ctx *c, int var, ref b, const ref *a, ref *v)
{
    ref k[SOLVE_DEG + 1], y = a[1], m;
    int d;
    if (b) y = ib_canon(c, mul2(c, y, fn(c, F_LN, b)));
    if (var & EQ_RNG) return -(lm_sgn(c, ib_canon(c, add2(c, leaf(c, K_PI, 0), ib_neg(c, fn(c, F_ABS, y))))) == 1);
    v[0] = m = ib_canon(c, b ? power(c, b, a[0]) : fn(c, F_EXP, a[0]));
    if (is_k(c, y, 0, 1)) return 1;
    if ((d = eq_coefs(c, y, fam_k(var), k)) < 0 || d > 1) return 0;
    if (d) {
        ref q = ib_canon(c, mul2(c, k[1], power(c, mul2(c, small(c, C_2), leaf(c, K_PI, 0)), small(c, C_M1))));
        if (!is_num(c, q) || val(c, q)->q != 1) return 0;
        y = k[0] ? k[0] : small(c, C_0);
    }
    y = ib_canon(c, mul2(c, y, angle_factor(c, true)));                 /* the core's COS reads the angle mode */
    v[0] = ib_canon(c, mul2(c, m, fn(c, F_COS, y))), v[1] = ib_canon(c, mul2(c, m, fn(c, F_SIN, y)));
    return 1;
}

static EQF int eq_cv(ctx *c, ref g, int var, const ref *x, ref *v)
{
    node n = *nd(c, g);
    ref a[2], r;
    int s, ok = 0, rng = var;                                           /* EQ_RNG is g's own, not its parts' */
    var &= EQ_RNG - 1;
    v[0] = g, v[1] = small(c, C_0);
    if (!contains(c, g, var)) return 1;
    if (n.kind == K_VAR) return v[0] = x[0], v[1] = x[1], 1;
    if (!enter(c)) return 0;
    if (n.kind == K_ADD || n.kind == K_MUL) {
        v[0] = small(c, n.kind == K_ADD ? C_0 : C_1), ok = 1;
        for (int i = 0; i < n.n && ok == 1; i++) {
            if ((ok = eq_cv(c, list(c, n.a)[i], var, x, a)) != 1) break;
            if (n.kind == K_MUL) eq_cmul(c, v, a);
            else v[0] = ib_canon(c, add2(c, v[0], a[0])), v[1] = ib_canon(c, add2(c, v[1], a[1]));
        }
    } else if (n.kind == K_POW && !is_num(c, n.b)) {                    /* b^u, b > 0 */
        if (!contains(c, n.a, var) && (ok = eq_cv(c, n.b, var, x, a)) == 1 && (ok = lm_sgn(c, n.a) == 1))
            ok = eq_cexp(c, rng, n.a, a, v);
    } else if ((n.kind != K_POW && n.kind != K_FN) || (ok = eq_cv(c, n.a, var, x, a)) != 1) {
    } else if (n.kind == K_FN && n.id == F_ABS) {
        r = is_k(c, a[1], 0, 1) ? a[0] : is_k(c, a[0], 0, 1) ? a[1] : 0;    /* a real or an imaginary number: its size */
        s = r ? lm_sgn(c, r) : 2;
        v[0] = ib_canon(c, s == 2 ? power(c, eq_cn2(c, a), small(c, C_HALF)) : s < 0 ? ib_neg(c, r) : r);
    }
    else if (n.kind == K_POW && val(c, n.b)->q == 1) {
        int64_t e = val(c, n.b)->p;
        v[0] = small(c, C_1);
        if (e < 0) {                                                    /* 1÷a = conj a ÷ |a|² */
            r = eq_cn2(c, a), s = lm_sgn(c, r), ok = s == 1 ? 1 : s == 0 ? -1 : 0, r = power(c, r, small(c, C_M1));
            a[0] = mul2(c, a[0], r), a[1] = ib_neg(c, mul2(c, a[1], r)), e = -e;
        }
        if (e > SOLVE_DEG) ok = 0;
        for (; ok == 1 && e > 0; e--) eq_cmul(c, v, a);
    } else if (n.kind == K_FN && (n.id == F_EXP || n.id == F_ALOG)) ok = eq_cexp(c, rng, n.id == F_EXP ? 0 : ir_rat(c, 10, 1), a, v);
    else if (!is_k(c, a[1], 0, 1)) ok = 0;
    else if ((s = lm_sgn(c, a[0])) == 2 || (n.kind == K_FN && n.id != F_LN && n.id != F_LOG && n.id != F_SQRT)) ok = 0;
    else {
        bool lg = n.kind == K_FN && n.id != F_SQRT;
        int k = n.kind == K_FN ? 1 : (int)(val(c, n.b)->p & 3);         /* i^k, k odd */
        if (s < 0) a[0] = ib_canon(c, ib_neg(c, a[0])), ok = lg || n.kind == K_FN || val(c, n.b)->q == 2;
        else if (s == 0 && (lg || (n.kind == K_POW && val(c, n.b)->p < 0))) ok = -1;
        if (ok == 1) {
            r = ib_canon(c, n.kind == K_FN ? fn(c, n.id, a[0]) : power(c, a[0], n.b));
            if (s >= 0 || lg) v[0] = r;
            else v[0] = small(c, C_0), v[1] = k == 3 ? ib_canon(c, ib_neg(c, r)) : r;
            if (lg && s < 0) {                                          /* πi, over LN(10) for LOG */
                v[1] = leaf(c, K_PI, 0);
                if (n.id == F_LOG) v[1] = ib_canon(c, mul2(c, v[1], power(c, fn(c, F_LN, ir_rat(c, 10, 1)), small(c, C_M1))));
            }
        }
    }
    c->depth--;
    return c->st == CASIM_OK ? ok : 0;
}
/* condition g (kind k) at a complex answer: 1 holds, 0 fails; one not read fails and is counted left (PARTIAL). Under
   the bit the kinds are u ≠ 0 and u ≠ 1 (eq_cxk) */
static EQF int eq_cxat(ctx *c, eqw *W, ref g, char k, const iroot *x, tw *t)
{
    size_t mark = c->used;
    cxv v;
    int s;
    if ((k != '!' && k != 'n') || !tw_read(c, W, g, t) || W->ns || !cx_el(c, t, x, &v)) {
        if (c->st == CASIM_NO_ROOM && !c->starved) c->st = CASIM_OK;
        return W->left += x->mult, 0;                                  /* not read: dropped, PARTIAL */
    }
    s = wz_sg(c, v.re) || wz_sg(c, v.im);
    c->used = mark;
    return s;
}

/* g's value at answer x, a complex one or one of W's own: eq_cv's. But for an 'e' (eq_dom), the condition g = EXP(u), ALOG(u) or
   b^u of a LN, LOG, root or power at a complex x: solve merges the two, and eq_cexp shows that this holds there (-1, as g isn't
   0) or doesn't (0, not read; abacus #28665). A typed divisor EXP(u) has no condition (td_never0) */
static EQF int eq_cxz(ctx *c, const eqw *W, ref g, char k, const iroot *x, ref *v)
{
    ref z[2];
    eq_reim(c, x, x->irr == 3 ? W->x[x - (const iroot *)(void *)nd(c, W->rs)] : 0, z);
    return c->st == CASIM_OK ? eq_cv(c, g, k == 'e' ? W->var | EQ_RNG : W->var, z, v) : 0;
}
/* CAS 066: whether v0 + v1 i, a part of it holding K, is shown not 0 for every K: a part b1 K + b0, b1 shown not 0,
   is 0 at one K at most, and there the other part is read */
static EQF int eq_knz(ctx *c, const ref *v, int var)
{
    ref a[SOLVE_DEG + 1], q;
    int s = lm_sgn(c, v[0]), i = c->st == CASIM_OK ? lm_sgn(c, v[1]) : 2;
    if (s % 2 || i % 2) return 1;                                       /* one part not 0 is enough */
    for (int t = 1; t >= 0; t--) {
        int k;
        if (!contains(c, v[t], var) || eq_coefs(c, v[t], var, a) != 1 || lm_sgn(c, a[1]) % 2 == 0) continue;
        q = a[0] ? ib_canon(c, ib_neg(c, mul2(c, a[0], power(c, a[1], small(c, C_M1))))) : small(c, C_0);
        k = eq_whole(c, q);
        if (k == 0 || (k == 1 && lm_sgn(c, ib_at(c, v[1 - t], var, q)) % 2)) return 1;
    }
    return s || i ? 2 : 0;
}

/* CAS 065, and 067 for a real x: 0 where g is 0 at x, 1 where it isn't, or has no value there (a typed divisor or LN has
   a condition of its own), 2 where that isn't decided, or not in the room there is */
static EQF int eq_cx0(ctx *c, const eqw *W, ref g, char k, const iroot *x)
{
    size_t mark = c->used;
    ref v[2];
    bool was = c->starved;
    int r = eq_cxz(c, W, g, k, x, v);
    r = r < 0 ? 1 : r == 0 ? 2 : eq_knz(c, v, fam_k(W->var));
    if (c->st != CASIM_OK) c->st = CASIM_OK, c->starved = was, r = 2;
    td_drop(c, mark);
    return r;
}
/* CAS 065: eq_cxat, then the conditions its tower can't read, an ABS's or one with a constant like π (eq_cv): 1 where
   g isn't 0, 0 where it is, or where it isn't decided, or not in the room there is, counted left (PARTIAL) */
static EQF int eq_cxnz(ctx *c, eqw *W, ref g, char k, const iroot *x, tw *t)
{
    size_t mark = c->used;
    bool was = c->starved;
    int l = W->left, s = eq_cxat(c, W, g, k, x, t);
    if (W->left == l && c->st == CASIM_OK) return s;
    if (W->left == l) W->left += x->mult;
    c->st = CASIM_OK, c->starved = was, td_drop(c, mark);
    s = k == '!' || k == 'n' ? eq_cx0(c, W, g, '!', x) : 2;
    if (s < 2) W->left = l;
    return s == 1;
}

/* A value: a matrix, r rows of cc entries, or (r 0) a number in e[0]. mk: CAS 019's mark, a bit for each entry. */
typedef struct {
    uint8_t r, cc;
    uint16_t mk;
    uint32_t one;               /* CAS 053: print as integers over one positive number (INVERSE, LINSOLVE) */
    int64_t rad;                /* CAS 054: every entry times SQRT(rad), rad square-free and > 1; 0 for none */
    rat e[];
} mt;

static mt *mtp(const ctx *c, ref r)
{
    return (mt *)(void *)(c->mem + (size_t)r * 8u);
}

static ref mt_new(ctx *c, int r, int cc)
{
    ref v = grab(c, sizeof(mt) + (size_t)(r ? r * cc : 1) * sizeof(rat));
    if (v) mtp(c, v)->r = (uint8_t)r, mtp(c, v)->cc = (uint8_t)cc;
    return v;
}

static ref mat_fail(ctx *c, casim_status st, const char *bad)
{
    if (c->st == CASIM_OK) {
        c->st = st;
        if (bad) c->bad = bad, c->badlen = (int)strlen(bad);
    }
    return 0;
}

static bool wz_rat(ctx *c, ref p, ref q, rat *out);
static void wz_pack(ctx *c, size_t base, ref *v, int n);

/* Σ x[k×xs] × y[k×ys] over k < n, exactly, as the rule prints it: below 2^62 in each part, else TOO_LONG (§5). The
   arena it used is given back. */
static __attribute__((noinline)) bool mat_dot(ctx *c, const rat *x, int xs, const rat *y, int ys, int n, rat *out)
{
    size_t mark = c->used;
    ref v[2] = {0, 0};          /* the sum so far, its numerator and denominator */
    bool ok = true;
    for (int k = 0; k < n && ok; k++) {
        const rat *a = &x[k * xs], *b = &y[k * ys];
        ref tn = wz_mul(c, wz_int(c, a->p), wz_int(c, b->p)), td = wz_mul(c, wz_int(c, a->q), wz_int(c, b->q));
        if (!v[0]) v[0] = tn, v[1] = td;
        else v[0] = wz_add(c, wz_mul(c, v[0], td), wz_mul(c, tn, v[1]), false), v[1] = wz_mul(c, v[1], td);
        if ((ok = v[0] && v[1])) wz_pack(c, mark, v, 2);
    }
    ok = ok && wz_rat(c, v[0], v[1], out);
    c->used = mark;
    return ok && c->st == CASIM_OK;
}

/* CAS 019 rule 3 as simplify applies it to the expansion written out (§8): a product of numbers is marked when any
   factor is and it isn't 0 or 1; a sum when any term is and it isn't 0 */
static bool mk_prod(const rat *v, bool m)
{
    return m && v->p != 0 && !(v->p == 1 && v->q == 1);
}

static bool mk_sum(const rat *v, bool m)
{
    return m && v->p != 0;
}

/* The n values v (0 for none) moved down to base in address order, and the arena after them given back: the work's
   live values, so a step's garbage doesn't stay (§7). Each was made at base or after. */
static void wz_pack(ctx *c, size_t base, ref *v, int n)
{
    size_t at = base;
    for (;;) {
        ref lo = 0, nv;
        size_t size;
        for (int i = 0; i < n; i++)
            if (v[i] && (size_t)v[i] * 8u >= at && (!lo || v[i] < lo)) lo = v[i];
        if (!lo) break;
        size = sizeof(wz) + (size_t)wzp(c, lo)->lim * 4u;
        RZ_OPEN(c->mem + at, size);
        memmove(c->mem + at, c->mem + (size_t)lo * 8u, size);
        RZ_SHUT(c->mem + at + size, WZ_RZ);
        size = (size + WZ_RZ + 7u) & ~(size_t)7u;
        nv = (ref)(at / 8u);
        for (int i = 0; i < n; i++)
            if (v[i] == lo) v[i] = nv;
        at += size;
    }
    c->used = at;
}

/* p÷q reduced, each part below 2^62 (the rule, §5), into out */
static bool wz_rat(ctx *c, ref p, ref q, rat *out)
{
    ref g = wz_gcd(c, p, q), a = wz_div(c, p, g), b = wz_div(c, q, g);
    const wz *A, *B;
    int64_t pv;
    if (!a || !b) return false;
    A = wzp(c, a), B = wzp(c, b);
    if (wz_bits(A) > 62 || wz_bits(B) > 62) return mat_fail(c, CASIM_TOO_LONG, NULL);
    pv = (int64_t)(A->n > 1 ? (uint64_t)A->d[1] << 32 : 0) | (A->n ? A->d[0] : 0);
    out->p = A->neg ^ B->neg ? -pv : pv;
    out->q = (int64_t)(B->n > 1 ? (uint64_t)B->d[1] << 32 : 0) | (B->n ? B->d[0] : 0);
    return true;
}

/* The determinant: Bareiss on the rows scaled to integers (§3, §6). v holds the live values: the entries (n×n), the
   rows' scales (n), their product and the last pivot. */
static __attribute__((noinline)) bool mat_det(ctx *c, const mt *m, rat *out, bool *mk)
{
    int n = m->r, nn = n * n, nv = nn + n + 2;
    size_t mark = c->used, base;
    ref lv = grab(c, (size_t)nv * sizeof(ref)), *v, *e;
    bool neg = false, tm = false, ok;
    if (n == 1) {
        *out = m->e[0], *mk = m->mk & 1u;
        c->used = mark;
        return true;
    }
    if (!lv) return false;
    v = list(c, lv), e = v;
    base = c->used;
    v[nn + n] = wz_int(c, 1), v[nn + n + 1] = wz_int(c, 1);
    for (int i = 0; i < n && c->st == CASIM_OK; i++) {
        ref *l = &v[nn + i];
        *l = wz_int(c, 1);
        for (int j = 0; j < n; j++) {
            ref q = wz_int(c, m->e[i * n + j].q);
            *l = wz_mul(c, *l, wz_div(c, q, wz_gcd(c, *l, q)));
        }
        for (int j = 0; j < n; j++)
            e[i * n + j] = wz_mul(c, wz_int(c, m->e[i * n + j].p), wz_div(c, *l, wz_int(c, m->e[i * n + j].q)));
        v[nn + n] = wz_mul(c, v[nn + n], *l);
        *l = 0;
        wz_pack(c, base, v, nv);
    }
    for (int k = 0; k < n - 1 && c->st == CASIM_OK; k++) {
        if (!wzp(c, e[k * n + k])->n) {
            int i = k + 1;
            while (i < n && !wzp(c, e[i * n + k])->n) i++;
            if (i == n) {
                out->p = 0, out->q = 1, *mk = false;
                c->used = mark;
                return true;
            }
            for (int j = 0; j < n; j++) {
                ref t = e[k * n + j];
                e[k * n + j] = e[i * n + j], e[i * n + j] = t;
            }
            neg = !neg;
        }
        for (int i = k + 1; i < n; i++)
            for (int j = k + 1; j < n; j++)
                e[i * n + j] = wz_div(c, wz_add(c, wz_mul(c, e[k * n + k], e[i * n + j]),
                                                 wz_mul(c, e[i * n + k], e[k * n + j]), true), v[nn + n + 1]);
        v[nn + n + 1] = e[k * n + k];
        for (int i = k; i < n; i++) e[i * n + k] = e[k * n + i] = i == k ? e[k * n + k] : 0;     /* done with */
        wz_pack(c, base, v, nv);
    }
    if (c->st != CASIM_OK) return false;
    if (neg) wzp(c, e[nn - 1])->neg ^= wzp(c, e[nn - 1])->n != 0;
    ok = wz_rat(c, e[nn - 1], v[nn + n], out);
    /* the mark of the expansion, Σ ± the products of n entries, one from each row and column (§8) */
    for (int s = 0; ok && !tm && s < (n == 2 ? 2 : n == 3 ? 6 : 24); s++) {
        int col[4] = {0, 1, 2, 3}, k = s;
        rat pr = {1, 1};
        bool pm = false, okp = true;
        for (int i = 0; i < n; i++) {           /* permutation s, by its factorial digits */
            int f = 1, t;
            for (int j = 2; j < n - i; j++) f *= j;
            t = i + k / f, k %= f;
            for (int j = t; j > i; j--) {
                int x = col[j];
                col[j] = col[j - 1], col[j - 1] = x;
            }
        }
        for (int i = 0; i < n && okp; i++) {
            rat r;
            pm |= (m->mk >> (i * n + col[i])) & 1u;
            if ((okp = rat_mul(&r, &pr, &m->e[i * n + col[i]]))) pr = r;
        }
        tm = okp ? mk_prod(&pr, pm) : pm;
    }
    *mk = ok && mk_sum(out, tm);
    c->used = mark;
    return ok && c->st == CASIM_OK;
}

/* A×B (§3); the marks by §8's expansion, Σ a_ik × b_kj */
static __attribute__((noinline)) ref mat_prod(ctx *c, ref xa, ref xb)
{
    const mt *a = mtp(c, xa), *b = mtp(c, xb);
    ref v;
    mt *w;
    if (a->cc != b->r) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
    if (!(v = mt_new(c, a->r, b->cc))) return 0;
    w = mtp(c, v), a = mtp(c, xa), b = mtp(c, xb);
    for (int i = 0; i < a->r; i++)
        for (int j = 0; j < b->cc; j++) {
            rat *o = &w->e[i * b->cc + j];
            bool tm = false;
            if (!mat_dot(c, &a->e[i * a->cc], 1, &b->e[j], b->cc, a->cc, o)) return 0;
            for (int k = 0; k < a->cc && !tm; k++) {
                /* a term's mark by its product; one past 62 bits isn't folded by simplify, so its factors' */
                rat t;
                bool fm = ((a->mk >> (i * a->cc + k)) | (b->mk >> (k * b->cc + j))) & 1u;
                tm = rat_mul(&t, &a->e[i * a->cc + k], &b->e[k * b->cc + j]) ? mk_prod(&t, fm) : fm;
            }
            if (a->cc > 1 ? mk_sum(o, tm) : tm) w->mk |= (uint16_t)(1u << (i * b->cc + j));
        }
    return v;
}

/* A + B, A - B (the same size), and a number with a matrix or a number: k × A, A × k, A ÷ k (§3) */
static __attribute__((noinline)) ref mat_bin(ctx *c, int kind, ref xa, ref xb)
{
    const mt *a = mtp(c, xa), *b = mtp(c, xb), *s, *k;
    static const rat ONES[2] = {{1, 1}, {1, 1}};
    ref v;
    mt *w;
    int n;
    if (kind == K_BMUL && a->r && b->r) return mat_prod(c, xa, xb);
    if (kind == K_BDIV && b->r) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, DIVIDE);
    if ((kind == K_BADD || kind == K_BSUB) && (a->r != b->r || a->cc != b->cc))
        return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
    s = a->r || !b->r ? a : b;                  /* the matrix (a, when both are numbers) */
    n = s->r ? s->r * s->cc : 1;
    if (!(v = mt_new(c, s->r, s->cc))) return 0;
    w = mtp(c, v), a = mtp(c, xa), b = mtp(c, xb);
    s = a->r || !b->r ? a : b, k = s == a ? b : a;
    for (int i = 0; i < n; i++) {
        rat x[2];
        if (kind == K_BADD || kind == K_BSUB) {
            x[0] = a->e[i], x[1] = b->e[i];
            if (kind == K_BSUB) x[1].p = -x[1].p;
            if (!mat_dot(c, x, 1, ONES, 1, 2, &w->e[i])) return 0;
            if (mk_sum(&w->e[i], ((a->mk | b->mk) >> i) & 1u)) w->mk |= (uint16_t)(1u << i);
            continue;
        }
        x[0] = s->e[i], x[1] = k->e[0];
        if (kind == K_BDIV) {
            if (x[1].p == 0) return mat_fail(c, CASIM_UNDEFINED, NULL);
            x[1] = (rat){x[1].p < 0 ? -x[1].q : x[1].q, x[1].p < 0 ? -x[1].p : x[1].p};
        }
        if (!mat_dot(c, x, 1, x + 1, 1, 1, &w->e[i])) return 0;
        if (mk_prod(&w->e[i], ((s->mk >> i) | k->mk) & 1u)) w->mk |= (uint16_t)(1u << i);
    }
    return v;
}

/* CAS 053: [A|B] (B r×k, or none) by fraction-free Gauss-Jordan, in integers: each row scaled to integers first.
   After it, row i below the rank has v[r*w] (D) in its pivot column pc[i] and 0 in the other pivot columns, and the
   reduced row is the row ÷ D; the rows past the rank are 0. Every division is exact. Returns the rank, -1 on a fault. */
static __attribute__((noinline)) int mat_gj(ctx *c, ref xa, ref xb, ref *v, int *pc)
{
    const mt *a = mtp(c, xa), *b = xb ? mtp(c, xb) : NULL;
    int r = a->r, n = a->cc, w = n + (b ? b->cc : 0), nv = r * w + 2, rank = 0;
    size_t base = c->used;
    ref *e = v, *pv = &v[r * w];
    pv[0] = wz_int(c, 1);
    for (int i = 0; i < r && c->st == CASIM_OK; i++) {
        pv[1] = wz_int(c, 1);
        for (int j = 0; j < w; j++) {
            ref q = wz_int(c, (j < n ? &a->e[i * n + j] : &b->e[i * b->cc + j - n])->q);
            pv[1] = wz_mul(c, pv[1], wz_div(c, q, wz_gcd(c, pv[1], q)));
        }
        for (int j = 0; j < w; j++) {
            const rat *x = j < n ? &a->e[i * n + j] : &b->e[i * b->cc + j - n];
            e[i * w + j] = wz_mul(c, wz_int(c, x->p), wz_div(c, pv[1], wz_int(c, x->q)));
        }
        pv[1] = 0;
        wz_pack(c, base, v, nv);
    }
    for (int col = 0; col < w && rank < r && c->st == CASIM_OK; col++) {
        int i = rank;
        while (i < r && !wzp(c, e[i * w + col])->n) i++;
        if (i == r) continue;
        for (int j = 0; j < w; j++) {
            ref t = e[rank * w + j];
            e[rank * w + j] = e[i * w + j], e[i * w + j] = t;
        }
        for (i = 0; i < r && c->st == CASIM_OK; i++) {
            if (i == rank) continue;
            pv[1] = e[i * w + col];
            for (int j = 0; j < w; j++)
                e[i * w + j] = wz_div(c, wz_add(c, wz_mul(c, e[rank * w + col], e[i * w + j]),
                                                 wz_mul(c, pv[1], e[rank * w + j]), true), pv[0]);
            pv[1] = 0;
            wz_pack(c, base, v, nv);
        }
        pv[0] = e[rank * w + col];
        pc[rank++] = col;
    }
    return c->st == CASIM_OK ? rank : -1;
}

/* CAS 053: INVERSE(A), RANK(A), RREF(A) and LINSOLVE(A,B), from one reduction of A, [A|I] or [A|B] */
static __attribute__((noinline)) ref mat_red(ctx *c, int fn, ref xa, ref xb)
{
    const mt *a = mtp(c, xa), *b;
    int r = a->r, n = a->cc, k, w, rank, pc[4], or_, oc, off;
    size_t mark = c->used;
    ref lv, *v, o;
    mt *m;
    if (!a->r) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
    if (fn == F_MINV) {
        if (r != n) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
        if (!(xb = mt_new(c, n, n))) return 0;
        for (int i = 0; i < n; i++) mtp(c, xb)->e[i * n + i] = (rat){1, 1};
        for (int i = 0; i < n * n; i++) mtp(c, xb)->e[i].q = 1;
    } else if (fn == F_MLSOLVE && (!mtp(c, xb)->r || mtp(c, xb)->r != r))
        return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
    b = xb ? mtp(c, xb) : NULL, a = mtp(c, xa);
    k = b ? b->cc : 0, w = n + k;
    if (!(lv = grab(c, (size_t)(r * w + 2) * sizeof(ref)))) return 0;
    v = list(c, lv);
    if ((rank = mat_gj(c, xa, xb, v, pc)) < 0) return 0;
    if (fn == F_MRANK) {
        rat x = {rank, 1};
        c->used = mark;
        if ((o = mt_new(c, 0, 0))) mtp(c, o)->e[0] = x;
        return o;
    }
    if (fn == F_MINV && pc[n - 1] != n - 1) return mat_fail(c, CASIM_SINGULAR, NULL);
    if (fn == F_MLSOLVE) {
        if (rank && pc[rank - 1] >= n) return mat_fail(c, CASIM_INCONSISTENT, NULL);
        if (rank < n) return mat_fail(c, CASIM_MANY_SOLUTIONS, NULL);
    }
    or_ = fn == F_MRREF ? r : n, oc = fn == F_MRREF ? n : k, off = fn == F_MRREF ? 0 : n;
    if (!(o = mt_new(c, or_, oc))) return 0;
    m = mtp(c, o);
    for (int i = 0; i < or_; i++)
        for (int j = 0; j < oc; j++) {
            rat *x = &mtp(c, o)->e[i * oc + j];
            if (i >= rank) *x = (rat){0, 1};
            else if (!wz_rat(c, v[i * w + off + j], v[r * w], x)) return 0;
        }
    if (fn != F_MRREF) {                    /* read back: A×X is B, A×A^-1 is I, exactly, before it prints */
        size_t at = c->used;
        ref p = mat_prod(c, xa, o);
        const mt *pm = p ? mtp(c, p) : NULL, *bm = mtp(c, xb);
        if (!pm) return 0;
        for (int i = 0; i < r * k; i++)
            if (pm->e[i].p != bm->e[i].p || pm->e[i].q != bm->e[i].q) return mat_fail(c, CASIM_UNDECIDED, NULL);
        c->used = at;
    }
    m = mtp(c, o);
    m->one = fn != F_MRREF;
    a = mtp(c, xa);
    if (a->mk || (b && fn == F_MLSOLVE && b->mk))       /* CAS 019's mark: any typed decimal in, on each entry not 0 or 1 */
        for (int i = 0; i < or_ * oc; i++)
            if (mk_prod(&m->e[i], true)) m->mk |= (uint16_t)(1u << i);
    return o;
}

/* -A, TRANSPOSE(A) and DET(A) (§3) */
static __attribute__((noinline)) ref mat_un(ctx *c, int fn, ref xa)
{
    const mt *a = mtp(c, xa);
    ref v;
    mt *w;
    if (fn != F_MNEG && !a->r) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);     /* DET or TRANSPOSE of a number */
    if (fn == F_MDET) {
        rat d;
        bool mk;
        if (a->r != a->cc) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
        if (!mat_det(c, a, &d, &mk) || !(v = mt_new(c, 0, 0))) return 0;
        mtp(c, v)->e[0] = d, mtp(c, v)->mk = mk;
        return v;
    }
    if (!(v = mt_new(c, fn == F_MTP ? a->cc : a->r, fn == F_MTP ? a->r : a->cc))) return 0;
    w = mtp(c, v), a = mtp(c, xa);
    for (int i = 0; i < (a->r ? a->r : 1); i++)
        for (int j = 0; j < (a->r ? a->cc : 1); j++) {
            int f = i * a->cc + j, t = fn == F_MTP ? j * a->r + i : f;
            w->e[t] = a->e[f];
            if (fn != F_MTP) w->e[t].p = -w->e[t].p;
            w->mk |= (uint16_t)(((a->mk >> f) & 1u) << t);
        }
    return v;
}

/* Whether r holds a matrix, or a matrix name (a guarded walk) */
static bool mat_has(const ctx *c, ref r);

static bool mat_has_(const ctx *c, ref r)
{
    for (;;) {                  /* down the a side by the loop, the other side a level: a flat chain is one level */
        const node *x = nd(c, r);
        switch (x->kind) {
        case K_RVEC: return true;
        case K_RFN:
            if (x->id >= F_MDET) return true;
            break;
        case K_NEG: case K_GROUP: break;
        case K_BADD: case K_BSUB: case K_BMUL: case K_BDIV: case K_BPOW: case K_REQ: case K_ROFN:
            if (x->b && mat_has(c, x->b)) return true;
            break;
        default: return false;
        }
        if ((r = x->a) == 0 || r == SPARE) return false;
    }
}

static bool mat_has(const ctx *c, ref r)
{
    bool v;
    if (r == 0 || r == SPARE || !enter((ctx *)c)) return false;
    v = mat_has_(c, r);
    ((ctx *)c)->depth--;
    return v;
}

/* Whether r is a number simplify left unfolded past 2^62: numbers as typed (more than 18 digits), whole powers, sums
   and products of them (a guarded walk) */
static bool mat_big(const ctx *c, ref r)
{
    const node *x = nd(c, r);
    bool v = true;
    if (r == 0 || r == SPARE || !enter((ctx *)c)) return false;
    if (x->kind == K_POW) v = mat_big(c, x->a) && is_num(c, x->b) && val(c, x->b)->q == 1;
    else if (x->kind == K_ADD || x->kind == K_MUL)
        for (int i = 0; i < x->n && v; i++) v = mat_big(c, list(c, x->a)[i]);
    else v = x->kind == K_NUM || x->kind == K_LIT;
    ((ctx *)c)->depth--;
    return v;
}

/* the arena back to mark and the constants cached since dropped, as td_drop does (its own copy, for the same reason) */
static __attribute__((noinline)) void mat_drop(ctx *c, size_t mark)
{
    if (c->pi >= mark / 8u) c->pi = 0;
    for (int j = SMALL - 1; j >= 0; j--)
        if (c->small[j] >= mark / 8u) c->small[j] = 0;
    c->used = mark & ~(size_t)7;        /* as td_drop, so the two stay one function where the compiler folds them */
}

/* A text without a matrix: its number, with CAS 019's mark; past 2^62 TOO_LONG, else not a number. The arena canon
   used is given back. */
static __attribute__((noinline)) bool mat_num(ctx *c, ref r, rat *v, bool *mk)
{
    size_t mark = c->used;
    ref n;
    c->apart = false;
    n = canon(c, r);
    if (c->st != CASIM_OK) return false;
    if (!is_num(c, n)) {
        mat_fail(c, c->apart || mat_big(c, n) ? CASIM_TOO_LONG : CASIM_NOT_NUMERIC, NULL);
        return false;
    }
    *v = *val(c, n), *mk = marked(c, n);
    mat_drop(c, mark);
    return true;
}

/* [[..],..] as a value: rows of numbers, 1 to 4 of 1 to 4, each row as long */
static __attribute__((noinline)) ref mat_lit(ctx *c, ref r)
{
    const node *x = nd(c, r);
    int nr = x->n, nc = 0;
    ref v;
    for (int i = 0; i < nr; i++) {
        const node *row = nd(c, list(c, x->a)[i]);
        if (row->kind != K_RVEC) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, "[");    /* a bare row (A225) */
        if (i && row->n != nc) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
        nc = row->n;
    }
    if (nr > 4 || nc > 4) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
    if (!(v = mt_new(c, nr, nc))) return 0;
    for (int i = 0; i < nr; i++)
        for (int j = 0; j < nc; j++) {
            ref t = list(c, nd(c, list(c, nd(c, r)->a)[i])->a)[j];
            bool mk;
            if (mat_has(c, t)) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, "[");
            if (!mat_num(c, t, &mtp(c, v)->e[i * nc + j], &mk)) return 0;
            mtp(c, v)->mk |= (uint16_t)((unsigned)mk << (i * nc + j));
        }
    return v;
}

/* The value of r, a matrix or a number: only the dispatch is on the recursion; the work is in the calls out of line,
   so their frames are on the stack once, at the deepest point (§10) */
static ref mat_ev(ctx *c, ref r);

/* v moved down to mark, over what was made above it there (its operands, used once: §7) */
static ref mat_keep(ctx *c, size_t mark, ref v)
{
    if (v && (size_t)v * 8u > mark) {
        const mt *m = mtp(c, v);
        size_t size = (sizeof(mt) + (size_t)(m->r ? m->r * m->cc : 1) * sizeof(rat) + 7u) & ~(size_t)7u;
        RZ_OPEN(c->mem + mark, size);
        memmove(c->mem + mark, m, size);
        mat_drop(c, mark);
        c->used = mark + size;
        v = (ref)(mark / 8u);
    }
    return v;
}

/* A link of r's chain: a minus sign or + - × ÷, holding a matrix */
static bool mat_link(const ctx *c, ref r)
{
    int k = nd(c, r)->kind;
    return (k == K_NEG || k == K_BADD || k == K_BSUB || k == K_BMUL || k == K_BDIV) && mat_has(c, r);
}

/* CAS 054 (work/054-vectors.md): a value is its entries times one square root, SQRT(rad) (§4). The routines above
   work on the entries alone; the four below carry the root around them: mat_rbin for + - × ÷, mat_run for DET,
   TRANSPOSE and a leading -, mat_rred for CAS 053's four. A value whose entries are all 0 has no root. */
static bool mat_zero(const ctx *c, ref v)
{
    const mt *m = mtp(c, v);
    for (int i = 0; i < (m->r ? m->r * m->cc : 1); i++)
        if (m->e[i].p) return false;
    return true;
}

static __attribute__((noinline)) void mat_zrad(ctx *c, ref v)
{
    if (mat_zero(c, v)) mtp(c, v)->rad = 0;
}

/* SQRT(a)×SQRT(b), a and b square-free (0 for none), as g×SQRT(k) */
static bool root_mul(ctx *c, int64_t a, int64_t b, int64_t *g, int64_t *k)
{
    a += !a, b += !b;
    *g = gcd64(a, b);
    if (mul64(k, a / *g, b / *g)) return true;
    mat_fail(c, CASIM_TOO_LONG, NULL);
    return false;
}

/* v's entries × x, each with CAS 019's product mark, and its root SQRT(k) (k 1 for none) */
static bool mat_root(ctx *c, ref v, rat x, int64_t k)
{
    mt *m = mtp(c, v);
    for (int i = 0; i < (m->r ? m->r * m->cc : 1); i++) {
        if (!rat_mul(&m->e[i], &m->e[i], &x)) return mat_fail(c, CASIM_TOO_LONG, NULL), false;
        if (!mk_prod(&m->e[i], (m->mk >> i) & 1u)) m->mk &= (uint16_t)~(1u << i);
    }
    m->rad = k > 1 ? k : 0;
    mat_zrad(c, v);
    return true;
}

/* a copy of x */
static ref mat_dup(ctx *c, ref x)
{
    const mt *m = mtp(c, x);
    ref v = mt_new(c, m->r, m->cc);
    if (v) memcpy(mtp(c, v), mtp(c, x), sizeof(mt) + (size_t)(m->r ? m->r * m->cc : 1) * sizeof(rat));
    return v;
}

/* x + - × ÷ y: like roots add, and a value of zeros takes the other's (unlike ones are UNLIKE_RADICALS); roots multiply, g×SQRT(ab÷g²); and x ÷ (y×SQRT(k))
   is x×SQRT(k) ÷ (y×k), so no root stays under a ÷ (CAS 048's rationalized form) */
static __attribute__((noinline)) ref mat_rbin(ctx *c, int kind, ref xa, ref xb)
{
    const mt *a = mtp(c, xa), *b = mtp(c, xb);
    int64_t ka = a->rad, kb = b->rad, g, k;
    ref v;
    if ((!ka && !kb) || (kind == K_BDIV && b->r)) return mat_bin(c, kind, xa, xb);
    if (kind == K_BADD || kind == K_BSUB) {
        if (a->r != b->r || a->cc != b->cc) return mat_bin(c, kind, xa, xb);
        if (ka != kb && mat_zero(c, xb)) kb = ka;
        if (ka != kb && mat_zero(c, xa)) ka = kb;
        if (ka != kb) return mat_fail(c, CASIM_UNLIKE_RADICALS, NULL);
        if ((v = mat_bin(c, kind, xa, xb))) mtp(c, v)->rad = ka, mat_zrad(c, v);
        return v;
    }
    if (kind == K_BDIV && kb) {
        rat r = {kb, 1};
        mt *m;
        if (!(xb = mat_dup(c, xb))) return 0;
        m = mtp(c, xb);
        if (!rat_mul(&m->e[0], &m->e[0], &r)) return mat_fail(c, CASIM_TOO_LONG, NULL);
    }
    if (!(v = mat_bin(c, kind, xa, xb)) || !root_mul(c, ka, kb, &g, &k) || !mat_root(c, v, (rat){g, 1}, k)) return 0;
    return v;
}

/* DET of E×SQRT(k), n×n, is DET(E)×SQRT(k)^n; TRANSPOSE and - keep the root */
static __attribute__((noinline)) ref mat_run(ctx *c, int fn, ref xa)
{
    int64_t k = mtp(c, xa)->rad, g = 1;
    int n = mtp(c, xa)->r;
    ref v = mat_un(c, fn, xa);
    if (!v || !k) return v;
    if (fn != F_MDET) return mtp(c, v)->rad = k, v;
    for (int i = 1; i < n; i += 2)
        if (!mul64(&g, g, k)) return mat_fail(c, CASIM_TOO_LONG, NULL);
    return mat_root(c, v, (rat){g, 1}, n & 1 ? k : 0) ? v : 0;
}

/* CAS 053's four on the entries (the read-back too), then the root: (E×SQRT(a))^-1 is E^-1×SQRT(a)÷a, and LINSOLVE's
   X for B×SQRT(b) is the entries' X×SQRT(ab)÷a by root_mul; RANK and RREF have none. Printed entry by entry (§7), the
   mark on each entry not 0 or 1 when any typed decimal went in, as mat_red marks */
static __attribute__((noinline)) ref mat_rred(ctx *c, int fn, ref xa, ref xb)
{
    int64_t ka = mtp(c, xa)->rad, kb = fn == F_MLSOLVE ? mtp(c, xb)->rad : 0, g, k;
    bool mk = mtp(c, xa)->mk || (fn == F_MLSOLVE && mtp(c, xb)->mk);
    ref v = mat_red(c, fn, xa, xb);
    mt *m;
    if (!v || fn == F_MRANK || fn == F_MRREF || (!ka && !kb)) return v;
    if (!root_mul(c, ka, kb, &g, &k) || !mat_root(c, v, (rat){g, ka + !ka}, k)) return 0;
    m = mtp(c, v);
    if (m->rad) m->one = 0;                 /* roots that cancel leave CAS 053's form (abacus #22920) */
    if (mk)
        for (int i = 0; i < m->r * m->cc; i++)
            if (mk_prod(&m->e[i], true)) m->mk |= (uint16_t)(1u << i);
    return v;
}

/* u·v, u as a row and v as a column of n (each changed to that shape), the product as a number */
static ref mat_vdot(ctx *c, ref xa, ref xb, int n)
{
    ref v;
    if (!xa || !xb) return 0;
    mtp(c, xa)->r = 1, mtp(c, xa)->cc = (uint8_t)n, mtp(c, xb)->r = (uint8_t)n, mtp(c, xb)->cc = 1;
    if ((v = mat_rbin(c, K_BMUL, xa, xb))) mtp(c, v)->r = 0, mtp(c, v)->cc = 0;
    return v;
}

/* DOT(u,v), CROSS(u,v), PROJ(u,v) and NORM(u) (§3, §4): u and v rows or columns of 1 to 4 numbers, as many in each,
   CROSS's 3; sizes are checked before any work. CROSS is u's shape, PROJ v's, DOT and NORM a number. */
static __attribute__((noinline)) ref mat_vec(ctx *c, int fn, ref xa, ref xb)
{
    const mt *a = mtp(c, xa), *b;
    int n = a->r * a->cc;
    ref v;
    if (!n || (a->r > 1 && a->cc > 1)) return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
    if (fn == F_MNORM && !(xb = mat_dup(c, xa))) return 0;
    b = mtp(c, xb);
    if (!b->r || (b->r > 1 && b->cc > 1) || b->r * b->cc != n || (fn == F_MCROSS && n != 3))
        return mat_fail(c, CASIM_SIZE_MISMATCH, NULL);
    if (fn == F_MPROJ) {        /* (DOT(u,v)÷DOT(v,v))×v: v = 0 is a ÷0, UNDEFINED */
        ref d1 = mat_vdot(c, mat_dup(c, xa), mat_dup(c, xb), n), d2 = d1 ? mat_vdot(c, mat_dup(c, xb), mat_dup(c, xb), n) : 0;
        return d2 && (v = mat_rbin(c, K_BDIV, d1, d2)) ? mat_rbin(c, K_BMUL, v, xb) : 0;
    }
    if (fn == F_MCROSS) {       /* [u]× v, [u]× = [[0,-u3,u2],[u3,0,-u1],[-u2,u1,0]] */
        static const int8_t AT[9] = {0, -3, 2, 3, 0, -1, -2, 1, 0};
        bool row = a->r == 1;
        mt *s;
        if (!(v = mt_new(c, 3, 3))) return 0;
        s = mtp(c, v), a = mtp(c, xa);
        s->rad = a->rad;
        for (int i = 0; i < 9; i++) {
            int t = AT[i] < 0 ? -AT[i] : AT[i];
            s->e[i] = t ? a->e[t - 1] : (rat){0, 1};
            if (AT[i] < 0) s->e[i].p = -s->e[i].p;
            if (t) s->mk |= (uint16_t)(((a->mk >> (t - 1)) & 1u) << i);
        }
        mtp(c, xb)->r = 3, mtp(c, xb)->cc = 1;
        if ((v = mat_rbin(c, K_BMUL, v, xb)) && row) mtp(c, v)->r = 1, mtp(c, v)->cc = 3;
        return v;
    }
    if (!(v = mat_vdot(c, xa, xb, n)) || fn == F_MDOT) return v;
    {                           /* NORM: SQRT(u·u) by canon's power(), simplify's form (CAS 048), kept as e×SQRT(k) */
        size_t mark = c->used;
        mt *m = mtp(c, v);
        ref r = power(c, numm(c, &m->e[0], m->mk & 1u), small(c, C_HALF)), f = r, k = 0;
        const node *x = nd(c, r);
        rat co = {1, 1};
        bool mk = false;
        if (c->st != CASIM_OK) return 0;
        if (x->kind == K_MUL && x->n == 2 && nd(c, list(c, x->a)[0])->kind == K_NUM)    /* the mark is the node's id */
            co = *val(c, list(c, x->a)[0]), mk = nd(c, list(c, x->a)[0])->id != 0, f = list(c, x->a)[1];
        if (x->kind == K_NUM) co = *val(c, r), mk = x->id != 0, f = 0;
        else if (nd(c, f)->kind != K_POW || nd(c, (k = nd(c, f)->a))->kind != K_NUM || val(c, k)->q != 1 ||
                 nd(c, nd(c, f)->b)->kind != K_NUM || val(c, nd(c, f)->b)->p != 1 || val(c, nd(c, f)->b)->q != 2)
            return mat_fail(c, CASIM_TOO_LONG, NULL);
        m = mtp(c, v);
        m->rad = f ? val(c, k)->p : 0;
        m->e[0] = co, m->mk = mk;
        mat_drop(c, mark);
        return v;
    }
}

/* r's chain down its left side (A+B+C+..., ---A), worked from the bottom up in the parser's grouping, each right
   operand a level and the chain itself one, as simplify's sums are: a flat chain passes no depth guard */
static ref mat_chain(ctx *c, ref r)
{
    size_t base = c->used;
    int m = 0;
    ref s = r, v;
    while (mat_link(c, s)) s = nd(c, s)->a, m++;
    v = mat_ev(c, s);
    while (v && m-- > 0) {
        const node *x;
        s = r;
        for (int k = 0; k < m; k++) s = nd(c, s)->a;
        x = nd(c, s);
        if (x->kind == K_NEG) v = mat_run(c, F_MNEG, v);
        else v = (s = mat_ev(c, x->b)) != 0 ? mat_rbin(c, x->kind, v, s) : 0;
        v = mat_keep(c, base, v);
    }
    return v;
}

static ref mat_ev_(ctx *c, ref r)
{
    const node *x = nd(c, r);
    ref a;
    if (x->kind == K_REQ) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, "=");
    if (!mat_has(c, r)) {
        rat v;
        bool mk;
        if (!mat_num(c, r, &v, &mk) || !(a = mt_new(c, 0, 0))) return 0;
        mtp(c, a)->e[0] = v, mtp(c, a)->mk = mk;
        return a;
    }
    switch (x->kind) {
    case K_RVEC: return mat_lit(c, r);
    case K_NEG: case K_BADD: case K_BSUB: case K_BMUL: case K_BDIV: return mat_chain(c, r);
    case K_RFN:
        if (x->id < F_MDET) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, FNAME[x->id]);
        if (x->id == F_MEIG) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, MAT_EIG);   /* the text's one operation (#23451) */
        if (x->id == F_MEVEC) return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, MAT_EVEC); /* as EIGENVALUES (A285, #24207) */
        if (!(a = mat_ev(c, x->a))) return 0;
        if (x->id >= F_MLSOLVE) {
            ref b = mat_ev(c, nd(c, r)->b);
            return !b ? 0 : x->id == F_MLSOLVE ? mat_rred(c, F_MLSOLVE, a, b) : mat_vec(c, x->id, a, b);
        }
        return x->id == F_MNORM ? mat_vec(c, F_MNORM, a, 0) : x->id >= F_MINV ? mat_rred(c, x->id, a, 0) : mat_run(c, x->id, a);
    case K_BPOW: return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, "^");
    case K_ROFN: return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, x->id == ID_FACT ? "!" : NAMES[x->id].name);
    default: return mat_fail(c, CASIM_NOT_DIFFERENTIABLE, "[");
    }
}

/* r's value, and nothing else its evaluation made: the value is moved down to where the arena stood, over its
   operands, which are used once (§7) */
static ref mat_ev(ctx *c, ref r)
{
    size_t mark = c->used;
    ref v;
    if (!enter(c)) return 0;
    v = mat_keep(c, mark, mat_ev_(c, r));
    c->depth--;
    return v;
}

/* The answer: [[a,b],[c,d]] or a number, each as numbers print (CAS 019), within 191 bytes (CAS 003) */
static __attribute__((noinline)) void mat_el(ctx *c, out_t *w, ref v, int f)
{
    const mt *m = mtp(c, v);
    print(c, w, numm(c, &m->e[f], (m->mk >> f) & 1u));
}

static __attribute__((noinline)) casim_status mat_print(ctx *c, ref v, char *out, size_t cap)
{
    const mt *m = mtp(c, v);
    out_t w = {out, cap < SLOT ? cap : SLOT, 0, false};
    size_t mark = c->used;
    if (!m->r) {
        mat_el(c, &w, v, 0);
    } else {
        put(&w, "[", 1);
        for (int i = 0; i < m->r; i++) {
            put(&w, i ? ",[" : "[", i ? 2 : 1);
            for (int j = 0; j < m->cc; j++) {
                int f = i * m->cc + j;
                if (j) put(&w, ",", 1);
                mat_el(c, &w, v, f);
                mat_drop(c, mark);
            }
            put(&w, "]", 1);
        }
        put(&w, "]", 1);
    }
    if (c->st == CASIM_OK && w.full) c->st = CASIM_TOO_LONG;
    if (c->st != CASIM_OK) out[0] = '\0';
    return c->st;
}

/* CAS 053 (§8): INVERSE's and LINSOLVE's answer, when theirs is the last operation, unmarked and not under →DEC, as
   integers over one positive number D, the lcm of the denominators (no ÷1): the integers printed by mat_print, then
   ÷D. D counts under the rule (§5): past 2^62 it is TOO_LONG. Every other value goes to mat_print as it is. */
static __attribute__((noinline)) casim_status mat_over(ctx *c, ref v, char *out, size_t cap)
{
    const mt *m = mtp(c, v);
    int n = m->r * m->cc;
    size_t mark = c->used;
    rat dv = {1, 1};
    out_t w;
    if (m->r && m->one && !m->mk && !(c->nm & NM_DEC)) {
        /* D grows with each denominator, so it is checked against 2^62 at each and the arena given back (the work
           stays as small as mat_print's, so an arena that prints the answer by →DEC prints it this way too) */
        for (int f = 0; f < n && c->st == CASIM_OK; f++) {
            ref d = wz_int(c, dv.p), q = wz_int(c, mtp(c, v)->e[f].q);
            wz_rat(c, wz_mul(c, d, wz_div(c, q, wz_gcd(c, d, q))), wz_int(c, 1), &dv);
            c->used = mark;
        }
        for (int f = 0; f < n && c->st == CASIM_OK; f++) {          /* each entry × D, in place: v is printed next */
            rat *x = &mtp(c, v)->e[f];
            wz_rat(c, wz_mul(c, wz_int(c, x->p), wz_int(c, dv.p / x->q)), wz_int(c, 1), x);
            c->used = mark;
        }
        if (c->st != CASIM_OK) {
            if (cap) out[0] = '\0';
            return c->st;
        }
    }
    if (mat_print(c, v, out, cap) != CASIM_OK || dv.p == 1) return c->st;
    w = (out_t){out, cap < SLOT ? cap : SLOT, strlen(out), false};
    {
        char b[22] = DIVIDE;            /* ÷ and D's digits: D is a whole number, 1 < D < 2^62 */
        int k = 21;
        uint64_t x = (uint64_t)dv.p;
        b[k] = '\0';
        do b[--k] = (char)('0' + x % 10u); while (x /= 10u);
        memmove(b + 2, b + k, (size_t)(22 - k));
        puts_(&w, b);
    }
    if (w.full) c->st = CASIM_TOO_LONG, out[0] = '\0';
    return c->st;
}

/* CAS 054: a value with a root, each entry printed as its number times SQRT(rad) (mul2 and power, so as simplify
   prints it); mat_print's rule otherwise. Every other value goes to mat_over. */
static ref mat_term(ctx *c, ref v, int f)
{
    const mt *m = mtp(c, v);
    rat k = {m->rad, 1};
    return mul2(c, numm(c, &m->e[f], (m->mk >> f) & 1u), power(c, num(c, &k), small(c, C_HALF)));
}

static __attribute__((noinline)) casim_status mat_out(ctx *c, ref v, char *out, size_t cap)
{
    const mt *m = mtp(c, v);
    out_t w = {out, cap < SLOT ? cap : SLOT, 0, false};
    size_t mark = c->used;
    if (!m->rad) return mat_over(c, v, out, cap);
    if (!m->r) print(c, &w, mat_term(c, v, 0));
    else {
        pf_puts(&w, "[");
        for (int i = 0; i < m->r; i++) {
            pf_puts(&w, i ? ",[" : "[");
            for (int j = 0; j < m->cc; j++) {
                if (j) pf_puts(&w, ",");
                print(c, &w, mat_term(c, v, i * m->cc + j));
                mat_drop(c, mark);
            }
            pf_puts(&w, "]");
        }
        pf_puts(&w, "]");
    }
    if (c->st == CASIM_OK && w.full) c->st = CASIM_TOO_LONG;
    if (c->st != CASIM_OK) out[0] = '\0';
    return c->st;
}



/* CAS 055: A's characteristic polynomial det(X·I-A), its coefficients co[1..d] after X^d's 1, by Faddeev-LeVerrier in
   rationals: M_k = A·M_(k-1) + co[k-1]·I, co[k] = -trace(A·M_k)÷k (M_0 = 0). M and A·M are the arena's (32 rationals). */
static __attribute__((noinline)) bool mat_charpoly(ctx *c, const mt *a, rat *co)
{
    ref r = grab(c, 32 * sizeof(rat));
    rat *M, *AM, s, x;
    int d = a->r;
    int64_t q;
    if (!r) return false;
    M = (rat *)(void *)(c->mem + (size_t)r * 8u), AM = M + 16;
    rat_int(&co[0], 1);
    for (int k = 1; k <= d; k++) {
        for (int l = 0; l < 2; l++) {
            for (int i = 0; i < d * d; i++) {
                rat_int(&s, 0);
                for (int t = 0; t < d; t++)
                    if (!rat_mul(&x, &a->e[i / d * d + t], &M[t * d + i % d]) || !rat_add(&s, &s, &x)) return false;
                AM[i] = s;
            }
            for (int i = 0; l == 0 && i < d * d; i++)
                if (M[i] = AM[i], i % (d + 1) == 0 && !rat_add(&M[i], &M[i], &co[k - 1])) return false;
        }
        rat_int(&s, 0);
        for (int i = 0; i < d * d; i += d + 1)
            if (!rat_add(&s, &s, &AM[i])) return false;
        if (!mul64(&q, s.q, k) || !rat_make(&co[k], -s.p, q)) return false;
    }
    return true;
}

/* CAS 055 (ask A236): EIGENVALUES(A), the text's one operation, is solve's line for det(X·I-A) in X; where solve leaves
   a factor of degree 3 or more (PARTIAL), the polynomial follows as an equation the calculator's numeric SOLVE can
   take, if the line with it fits in 191 bytes (as solve's own note gives way, CAS 005). */
static __attribute__((noinline)) casim_status mat_eig(ctx *c, ref n, char *out, size_t cap)
{
    char t[240];
    rat co[5];
    const mt *a;
    ref v = mat_ev(c, nd(c, n)->a);
    int d, len = 1, angle = c->mat_angle;
    casim_status st;
    size_t o;
    if (c->st == CASIM_OK && !v) c->st = CASIM_NO_ROOM;
    if (c->st != CASIM_OK) return finish(c, SPARE, out, cap);
    a = mtp(c, v);
    d = a->r;
    if (!d || d != a->cc) mat_fail(c, CASIM_SIZE_MISMATCH, NULL);     /* a number, or not square: as DET */
    else if (a->rad) mat_fail(c, CASIM_NOT_NUMERIC, NULL);             /* a root on every entry (abacus #23451) */
    else if (!mat_charpoly(c, a, co) && c->st == CASIM_OK) mat_fail(c, CASIM_TOO_LONG, NULL);
    if (c->st != CASIM_OK) return finish(c, SPARE, out, cap);
    t[0] = 'X';
    if (d > 1) t[len++] = '^', t[len++] = (char)('0' + d);
    for (int k = 1; k <= d; k++) {
        if (!co[k].p) continue;
        t[len++] = co[k].p < 0 ? '-' : '+';
        if (co[k].q != 1 || (co[k].p != 1 && co[k].p != -1) || k == d) {
            len += i64_text(t + len, co[k].p < 0 ? -co[k].p : co[k].p);
            if (co[k].q != 1) memcpy(t + len, DIVIDE, 2), len += 2, len += i64_text(t + len, co[k].q);
            if (k < d) memcpy(t + len, TIMES, 2), len += 2;
        }
        if (k < d) t[len++] = 'X';
        if (d - k > 1) t[len++] = '^', t[len++] = (char)('0' + d - k);
    }
    t[len] = '\0';
    st = do_solve(t, 'X' - 'A', angle, out, cap, c->mem, c->cap, (c->rtl ? SF_RTL : 0) | (angle & ANGLE_CX ? SF_CX : 0));
    o = st == CASIM_OK && strncmp(out, "PARTIAL", 7) == 0 ? strlen(out) : 0;
    if (o && o + (size_t)len + 4 <= 191 && o + (size_t)len + 4 < cap)
        memcpy(out + o, "; ", 2), memcpy(out + o + 2, t, (size_t)len), memcpy(out + o + 2 + len, "=0", 3);
    return st;
}

/* CAS 056 (work/056-eigenvectors.md, ask A285): EIGENVECTORS(A), as pages. Page 0 is EIGENVALUES(A)'s line; page k is
   the k-th root on it with its vectors: the null space of A-λ·I over Q(√s), where λ = (A+B√r)/D as solve prints it and
   s = r, or -r for a complex pair (i√r is √-r), or 0 for a rational λ. An entry is u + w√s, two rationals, in the
   basis it prints in; Q(√s) is Q[λ]/(m) for m solve's quadratic factor. */
typedef struct {
    rat u, w;
} qs;

static __attribute__((noinline)) bool qs_mul(qs *r, const qs *x, const qs *y, int64_t s)
{
    rat a, b, k;
    qs o;
    if (!rat_mul(&a, &x->u, &y->u) || !rat_mul(&b, &x->w, &y->w) || !rat_make(&k, s, 1) || !rat_mul(&b, &b, &k) ||
        !rat_add(&o.u, &a, &b) || !rat_mul(&a, &x->u, &y->w) || !rat_mul(&b, &x->w, &y->u) || !rat_add(&o.w, &a, &b))
        return false;
    *r = o;
    return true;
}

static __attribute__((noinline)) bool qs_sub(qs *r, const qs *x, const qs *y)
{
    rat a = y->u, b = y->w;
    a.p = -a.p, b.p = -b.p;
    return rat_add(&r->u, &x->u, &a) && rat_add(&r->w, &x->w, &b);
}

/* 1/x as its conjugate over its norm u² - s·w², which isn't 0 for x not 0 (s is 0 or not a square) */
static __attribute__((noinline)) bool qs_inv(qs *r, const qs *x, int64_t s)
{
    rat a, b, k, n;
    if (!rat_mul(&a, &x->u, &x->u) || !rat_mul(&b, &x->w, &x->w) || !rat_make(&k, -s, 1) || !rat_mul(&b, &b, &k) ||
        !rat_add(&n, &a, &b) || !n.p || !rat_make(&k, n.q, n.p))
        return false;
    if (!rat_mul(&r->u, &x->u, &k) || !rat_mul(&r->w, &x->w, &k)) return false;
    r->w.p = -r->w.p;
    return true;
}

static inline bool qs_zero(const qs *x)
{
    return !x->u.p && !x->w.p;
}

/* rows×cols of Q(√s) to reduced row echelon form in place, piv getting each pivot's column: the pivots' count, or -1
   past the rule (below 2^62 in each part, else TOO_LONG) */
static __attribute__((noinline)) int qs_rref(qs *M, int rows, int cols, int64_t sq, int *piv)
{
    int np = 0;
    for (int col = 0; col < cols && np < rows; col++) {
        int r = np;
        qs t, k;
        while (r < rows && qs_zero(&M[r * cols + col])) r++;
        if (r == rows) continue;
        for (int j = 0; j < cols; j++) t = M[r * cols + j], M[r * cols + j] = M[np * cols + j], M[np * cols + j] = t;
        if (!qs_inv(&k, &M[np * cols + col], sq)) return -1;
        for (int j = 0; j < cols; j++)
            if (!qs_mul(&M[np * cols + j], &M[np * cols + j], &k, sq)) return -1;
        for (int i = 0; i < rows; i++) {
            if (i == np || qs_zero(&M[i * cols + col])) continue;
            k = M[i * cols + col];
            for (int j = 0; j < cols; j++)
                if (!qs_mul(&t, &k, &M[np * cols + j], sq) || !qs_sub(&M[i * cols + j], &M[i * cols + j], &t)) return -1;
        }
        piv[np++] = col;
    }
    return np;
}

/* u + w√s as solve prints a root of λ's kind: (P±Q×SQRT(r))÷S, with ×0i1 on a pair's */
static __attribute__((noinline)) bool qs_put(out_t *w, const qs *x, const iroot *lam)
{
    int64_t S, P, Q, g;
    iroot y = *lam;
    y.mult = 0;
    if (!x->w.p) {
        y.irr = 0, y.p = x->u.p, y.q = x->u.q;
        put_root_(w, &y);
        return true;
    }
    g = gcd64(x->u.q, x->w.q);
    if (!mul64(&S, x->u.q / g, x->w.q) || !mul64(&P, x->u.p, S / x->u.q) || !mul64(&Q, x->w.p, S / x->w.q)) return false;
    g = gcd64(gcd64(P, Q), S);
    y.A = P / g, y.B = Q / g, y.D = S / g;
    put_root_(w, &y);
    return true;
}

/* Page k >= 1, for R, page 0's k-th root as printed, its (MULT m) included: "X=R, g VECTORS: v1, v2", the
   vectors the null space's reduced basis, each first nonzero entry 1 where the others are 0 (A285 item 5), each
   checked (A-λ·I)×v = 0 from A's own entries before it prints, as columns (item 2); or, for a root of the factor solve
   leaves (CAS 041's pure power, CAS 051's biquadratic), "X=R, NO VECTOR: DEGREE d" (item 6). */
static __attribute__((noinline)) casim_status mat_eigv(ctx *c, ref n, const char *R, char *out, size_t cap)
{
    rat co[5], *cc;
    const mt *a;
    ref v = mat_ev(c, nd(c, n)->a), ws, dq, room, mr;
    int d, nr = 0, zero = 0, e, piv[4], np, g = 0;
    int64_t sq;
    ipoly f;
    solve_ws *s;
    iroot *rs;
    qs *M, *V, lam;
    out_t w = {out, cap, 0, false};
    if (c->st == CASIM_OK && !v) c->st = CASIM_NO_ROOM;
    if (c->st != CASIM_OK) return c->st;
    a = mtp(c, v);
    d = a->r;
    if (!mat_charpoly(c, a, co)) return c->st = CASIM_TOO_LONG;
    ws = grab(c, sizeof(solve_ws)), dq = grab(c, SOLVE_DIVS * sizeof(int32_t)), room = grab(c, SOLVE_DEG * sizeof(iroot));
    mr = grab(c, 2 * 16 * sizeof(qs));
    if (!ws || !dq || !room || !mr) return c->st = CASIM_NO_ROOM;
    cc = (rat *)(void *)nd(c, dq);          /* the coefficients, ascending, in dq's room before it is wanted */
    for (int k = 0; k <= SOLVE_DEG; k++) rat_int(&cc[k], 0);
    for (int k = 0; k <= d; k++) cc[d - k] = co[k];
    if (!clear(c, cc, &f)) return c->st;
    s = (solve_ws *)(void *)nd(c, ws), rs = (iroot *)(void *)nd(c, room);
    M = (qs *)(void *)nd(c, mr), V = M + 16;
    while (f.n >= 1 && f.a[0] == 0) memmove(f.a, f.a + 1, (size_t)f.n * sizeof f.a[0]), f.n--, zero++;
    s->nfac = 0;
    factors(c, &f, s, (int32_t *)(void *)nd(c, dq));
    if (zero) rational_root(rs, &nr, 0, 1, zero);
    (void)fac_roots(s, rs, &nr, (c->mat_angle & ANGLE_CX) != 0);
    sort_roots(rs, nr);
    /* R is one of these roots, by its text, or a root of the factor left (f, of degree 3 or 4) */
    for (e = 0; e < nr; e++) {
        w.n = 0;
        puts_(&w, "X="), put_root_(&w, &rs[e]);
        if (w.full) return c->st = CASIM_TOO_LONG;
        if (strcmp(out + 2, R) == 0) break;
    }
    w.n = 0;
    puts_(&w, "X="), puts_(&w, R);
    if (e == nr) {
        if (f.n < 3) return c->st = CASIM_UNDECIDED;
        puts_(&w, ", NO VECTOR: DEGREE "), put_int(&w, f.n);
        return w.full ? (out[0] = '\0', c->st = CASIM_TOO_LONG) : CASIM_OK;
    }
    sq = rs[e].irr == 0 ? 0 : rs[e].irr == 1 ? rs[e].r : -rs[e].r;
    if (rs[e].irr == 0) {
        if (!rat_make(&lam.u, rs[e].p, rs[e].q)) goto big;
        rat_int(&lam.w, 0);
    } else if (!rat_make(&lam.u, rs[e].A, rs[e].D) || !rat_make(&lam.w, rs[e].B, rs[e].D)) goto big;
    for (int i = 0; i < d * d; i++) {
        M[i].u = a->e[i], rat_int(&M[i].w, 0);
        if (i % (d + 1) == 0 && !qs_sub(&M[i], &M[i], &lam)) goto big;
    }
    if ((np = qs_rref(M, d, d, sq, piv)) < 0) goto big;
    /* the null space: a vector for each free column, as rows of V, then V reduced in its turn */
    for (int j = 0; j < d; j++) {
        bool fr = true;
        for (int t = 0; t < np; t++) fr &= piv[t] != j;
        if (!fr) continue;
        for (int i = 0; i < d; i++) rat_int(&V[g * d + i].u, i == j), rat_int(&V[g * d + i].w, 0);
        for (int t = 0; t < np; t++) {
            qs *y = &V[g * d + piv[t]];
            *y = M[t * d + j], y->u.p = -y->u.p, y->w.p = -y->w.p;
        }
        g++;
    }
    if (!g) return c->st = CASIM_UNDECIDED;     /* λ a root, so A-λ·I is singular: never in a right build */
    if ((np = qs_rref(V, g, d, sq, piv)) < 0) goto big;
    if (np != g) return c->st = CASIM_UNDECIDED;
    puts_(&w, ", "), put_int(&w, g), puts_(&w, g > 1 ? " VECTORS: " : " VECTOR: ");
    for (int k = 0; k < g; k++) {
        const qs *y = V + k * d;
        for (int i = 0; i < d; i++) {
            qs sum = {{0, 1}, {0, 1}}, t, aij;
            for (int l = 0; l < d; l++) {
                aij.u = a->e[i * d + l], rat_int(&aij.w, 0);
                if (i == l && !qs_sub(&aij, &aij, &lam)) goto big;
                if (!qs_mul(&t, &aij, &y[l], sq) || !rat_add(&sum.u, &sum.u, &t.u) || !rat_add(&sum.w, &sum.w, &t.w)) goto big;
            }
            if (!qs_zero(&sum)) return out[0] = '\0', c->st = CASIM_UNDECIDED;
        }
        puts_(&w, k ? ", [" : "[");
        for (int i = 0; i < d; i++) {
            puts_(&w, i ? ",[" : "[");
            if (!qs_put(&w, &y[i], &rs[e])) goto big;
            puts_(&w, "]");
        }
        puts_(&w, "]");
    }
    if (!w.full) return CASIM_OK;
big:
    if (cap) out[0] = '\0';
    return c->st = CASIM_TOO_LONG;
}

/* EIGENVECTORS' page k: 0 is EIGENVALUES(A)'s line (mat_eig), k >= 1 the k-th root on it (mat_eigv); *count gets the
   pages, 1 + page 0's roots, and k < 0 only counts. Each call works the answer again, as each casim_step page does. A
   refusal is page 0's, with its text. BAD_ARG for a text whose top isn't EIGENVECTORS( or a k past the count. */
static __attribute__((noinline)) casim_status eigv_page(const char *eqn, int angle, int k, int *count, char *out,
                                                         size_t cap, void *arena, size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE;
    char t[SLOT], *r = NULL, *p;
    int m = 0;
    casim_status st;
    *count = 1;
    if (cap) out[0] = '\0';
    for (int pass = 0; pass < 2; pass++) {
        start(&c, eqn, angle, arena, arena_cap);
        c.rtl = rtl, c.opaque = true, c.mat = true, c.mat_angle = angle;
        if (c.st == CASIM_OK) n = parse(&c);
        if (c.st == CASIM_OK && (nd(&c, n)->kind != K_RFN || nd(&c, n)->id != F_MEVEC)) return CASIM_BAD_ARG;
        if (pass) return mat_eigv(&c, n, r, out, cap);
        /* page 0, and its roots: each "X=" after ": " or "; " (CAS 055's polynomial is "X^...") */
        st = c.st == CASIM_OK ? mat_eig(&c, n, t, sizeof t) : finish(&c, SPARE, t, sizeof t);
        for (p = t; st == CASIM_OK && (p = strstr(p, "X=")) != NULL; p += 2)
            if (p >= t + 2 && p[-1] == ' ' && (p[-2] == ':' || p[-2] == ';') && ++m == k) r = p + 2;
        *count = 1 + m;
        if (k < 0) return st;
        if (st != CASIM_OK || k == 0) {
            size_t l = strlen(t);
            if (l < cap) memcpy(out, t, l + 1);
            return st == CASIM_OK && l >= cap ? CASIM_TOO_LONG : st;
        }
        if (!r) return CASIM_BAD_ARG;
        r[strcspn(r, ";")] = '\0';           /* the root alone; t is done with */
    }
    return CASIM_BAD_ARG;
}

/* The plain call (A285 item 7): every page, " | " between, where the whole fits 191 bytes and cap, else TOO_LONG; a
   refusal is page 0's */
static __attribute__((noinline)) casim_status eigv_line(const char *eqn, int angle, char *out, size_t cap, void *arena,
                                                         size_t arena_cap, bool rtl)
{
    int cnt = 1, m;
    size_t o = 0, lim = cap < SLOT ? cap : SLOT;
    casim_status st = cap ? CASIM_OK : CASIM_TOO_LONG;
    for (int k = 0; k < cnt && st == CASIM_OK; k++) {
        if (k && o + 4 > lim) st = CASIM_TOO_LONG;
        else {
            if (k) memcpy(out + o, " | ", 3), o += 3;
            st = eigv_page(eqn, angle, k, k ? &m : &cnt, out + o, lim - o, arena, arena_cap, rtl);
            o += strlen(out + o);
        }
        if (st != CASIM_OK && k) out[0] = '\0';
    }
    return st;
}

/* casim_step for CASIM_MATRIX: EIGENVECTORS' pages (A285 item 3); page 0 ANSWER, the others EIGENVECTOR. model 33
   reads no complex bit, as at casim_run (CAS 055). */
static __attribute__((noinline)) casim_status eigv_steps(const casim_req *rq, int k, casim_step_info *info, char *out,
                                                          size_t cap, void *arena, size_t arena_cap)
{
    int cnt = 1;
    casim_status st;
    memset(info, 0, sizeof *info);
    if (cap) out[0] = '\0';
    if (!rq->eqn || !model_ok(rq->model) || rq->angle < CASIM_DEG || (rq->angle & ~ANGLE_BITS) > CASIM_GRAD)
        return CASIM_BAD_ARG;
    if (k >= 0 && cap == 0) return CASIM_TOO_LONG;
    st = eigv_page(rq->eqn, rq->model == CASIM_MODEL_33 ? rq->angle & ~ANGLE_CX : rq->angle, k < 0 ? -1 : k, &cnt, out,
                   cap, arena, arena_cap, rq->model == CASIM_MODEL_STU);
    info->count = cnt, info->line = CASIM_STEP_RESULT;
    info->rule = k > 0 ? CASIM_RULE_EIGENVECTOR : CASIM_RULE_ANSWER;
    return st;
}

static __attribute__((noinline)) casim_status do_matrix(const char *eqn, int angle, char *out, size_t cap, void *arena,
                                                         size_t arena_cap, bool rtl)
{
    ctx c;
    ref n = SPARE, v = 0;
    if (cap) out[0] = '\0';
    if (!eqn) return CASIM_BAD_ARG;
    if (angle < CASIM_DEG || (angle & ~ANGLE_BITS) > CASIM_GRAD) return CASIM_BAD_ARG;
    start(&c, eqn, angle, arena, arena_cap);
    c.rtl = rtl;
    c.opaque = true;
    c.mat = true;
    c.mat_angle = angle;
    if (c.st == CASIM_OK) n = parse(&c);
    if (c.st == CASIM_OK && nd(&c, n)->kind != K_REQ && !mat_has(&c, n)) {
        /* no matrix: simplify's answer for a number (abacus #22226 (3)) */
        c.apart = false;
        n = canon(&c, n);
        if (c.st == CASIM_OK && !is_num(&c, n))
            mat_fail(&c, c.apart || mat_big(&c, n) ? CASIM_TOO_LONG : CASIM_NOT_NUMERIC, NULL);
        return finish(&c, n, out, cap);
    }
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_RFN && nd(&c, n)->id == F_MEIG)
        return mat_eig(&c, n, out, cap);
    if (c.st == CASIM_OK && nd(&c, n)->kind == K_RFN && nd(&c, n)->id == F_MEVEC)
        return eigv_line(eqn, angle, out, cap, arena, arena_cap, rtl);
    if (c.st == CASIM_OK) v = mat_ev(&c, n);
    if (c.st == CASIM_OK && !v) c.st = CASIM_NO_ROOM;
    if (c.st != CASIM_OK) return finish(&c, SPARE, out, cap);
    return mat_out(&c, v, out, cap);
}

casim_status casim_matrix(const char *eqn, int angle, char *out, size_t cap, void *arena, size_t arena_cap)
{
    return unpoint(do_matrix(eqn, angle, out, cap, arena, arena_cap, false), out, cap);
}
