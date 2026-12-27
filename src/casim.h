/* Casimir (casim): computer algebra in portable C11 for a calculator, and for anything else that can call C.
 *
 * Each operation reads an expression as text and writes its answer as text (docs/language.md: the input language,
 * the models, the angle modes and each operation's statuses, with examples). The answers are exact. The operations
 * that search for an answer check it before writing it, and refuse when the check cannot close: integrate
 * differentiates its answer back, solve divides out each root exactly, factor reads its product back as the input,
 * pdiv checks f = q g + r, pgcd and cancel accept a gcd only when it divides both exactly. The rewriting operations
 * (derive, simplify, expand, collect, subst) apply only rules that keep the value; the tests check them.
 *
 * The contract, for every call here:
 *  - The caller gives all the memory: out (cap bytes, its NUL included) and an arena (arena_cap bytes, any
 *    alignment; 8 KiB is the calculator's budget, and at most 524,280 bytes of it are used). Nothing is allocated.
 *  - out always holds a NUL-terminated text when cap >= 1. A status other than CASIM_OK says what out holds.
 *  - Text is UTF-8 with the calculator's symbols (× for times, ÷ for divide, π); var is 0-25 for A-Z.
 *  - No state outlives a call: casim keeps no globals that a call writes, so calls on separate arenas and outputs
 *    do not touch each other.
 *  - The numbers are IEEE 754 decimal128 (34 digits) through abn.h; no binary floating point reaches an answer.
 *
 * The work units (work/CAS NNN) say why each rule is what it is; docs/canonical-form.md defines the output form.
 */
#ifndef CASIM_H
#define CASIM_H

#include <stddef.h>

/* The release, as semver; casim_version() returns the same text from the compiled library. */
#define CASIM_VERSION "1.37.0"
#define CASIM_VERSION_MAJOR 1
#define CASIM_VERSION_MINOR 37
#define CASIM_VERSION_PATCH 0

const char *casim_version(void);

typedef enum {
    CASIM_OK = 0,
    CASIM_SYNTAX,               /* out: the character offset of the first error, in decimal */
    CASIM_NOT_DIFFERENTIABLE,   /* out: what was refused: a function's name, "!", "[", or the literal */
    CASIM_TOO_LONG,             /* the result does not fit: past 191 bytes (expand, collect, subst), past cap,
                                   or more terms than 191 bytes can hold; out is "" */
    CASIM_BAD_ARG,              /* var outside 0-25 or angle outside 0-2 (ours); out is "" */
    CASIM_NO_ROOM,              /* CAS 004: the arena ran out, or the depth guard stopped a walk (the stack's
                                   bound); out is "". TOO_LONG before CAS 004. CAS 005: past solve's bounds */
    CASIM_NOT_POLYNOMIAL,       /* CAS 005, solve: var inside a function, under a root, in a denominator, or to a
                                   power not a whole number >= 0, where CAS 057 doesn't answer: a denominator, at most
                                   two square roots or ABS, and one function of var (EXP, ALOG, a base power, LN,
                                   LOG, ABS, u^(p÷q)) are solved, each candidate kept only where the equation as typed
                                   is shown to be 0 there; out is "" */
    CASIM_NOT_NUMERIC,          /* CAS 005, solve: a coefficient not an exact rational number (another letter,
                                   π, SQRT(2), a draw), where CAS 038 doesn't answer: an equation linear in var with
                                   letters or π as typed is solved, with its rows, unless its coefficient reads 0
                                   at CAS 040's points; out is "" */
    CASIM_NOT_INTEGRABLE,       /* CAS 006, integrate: not one of the table's forms as typed, or an answer the
                                   derive-back check could not close; out is "" */
    CASIM_PARTIAL,              /* CAS 007, factor: out holds a correct factorization (it reads back as the
                                   input exactly), but a factor of degree >= 4 is not proven irreducible (rule 5a);
                                   the firmware shows MAY FACTOR FURTHER beside it */
    CASIM_UNDEFINED,            /* CAS 008: an exact 0 under a negative power (1÷COS(π÷2), 1÷0), or (CAS 016) a pole
                                   in any op (TAN(π÷2), LN(0), LOG(0), ATANH(±1)): the expression has no value; out is
                                   "" */
    CASIM_IMPROPER,             /* CAS 009, defint: a pole or domain edge of the integrand on the closed interval
                                   (or within 1E-20 of it), so the integral is improper there; out is "" */
    CASIM_UNDECIDED,            /* CAS 015, limit: the walk couldn't decide (past 12 L'Hôpital steps, an ∞-∞ the
                                   rewrites don't resolve, a damped oscillation, a form not covered). Never "no limit"
                                   (that is UNDEFINED). CAS 016, taylor: an SGN(0) it can't decide. solve: a sign, a
                                   condition or the order its bound can't decide (CAS 050, CAS 051, CAS 057); out is
                                   "" */
    CASIM_NO_CLOSED_FORM,       /* CAS 018, sum: no closed form this unit finds (a class that doesn't telescope, a
                                   function of var, a letter in a ratio), and the bounds aren't integers at most 64
                                   apart; out is "" */
    CASIM_DECIMAL_FORM,         /* CAS 019 rule 5: an answer, printed by CAS 002's rule (as →DEC), because its
                                   fractions passed cap or the arena, and holding a decimal (casim_run only; with
                                   none it is OK, and when that run fails too its status is the answer's); out
                                   holds it */
    CASIM_SIZE_MISMATCH,        /* CAS 052, matrix: sizes the operation can't take (A+B of two sizes, A×B with A's
                                   columns not B's rows, a number plus a matrix, DET of a matrix not square, DET or
                                   TRANSPOSE of a number), rows of two lengths, or past 4 rows or 4 entries; out is "" */
    CASIM_SINGULAR,             /* CAS 053: INVERSE of a singular matrix; out is "" */
    CASIM_INCONSISTENT,         /* CAS 053: LINSOLVE with no solution; out is "" */
    CASIM_MANY_SOLUTIONS,       /* CAS 053: LINSOLVE with more than one solution; out is "" */
    CASIM_UNLIKE_RADICALS       /* CAS 054 (ask A233): a sum or difference of two values with unlike square roots
                                   (SQRT(2)+1, NORM([[1,1]])+NORM([[1,2]])), which the matrix call can't hold: each
                                   value it holds carries one root; out is "" */
} casim_status;

/* The angle modes, numbered as the core's ab_angle (AB_ANGLE_DEG, _RAD, _GRAD). */
#define CASIM_DEG 0
#define CASIM_RAD 1
#define CASIM_GRAD 2
/* CAS 019 rule 6, OR'd into any call's angle: every number prints by CAS 002's rule (a decimal when it terminates),
   the decimal one key away (→DEC). Without it a number casim makes prints as a fraction, and one from a typed
   decimal by CAS 002's rule. A mode bit, not a casim_req field, so no initializer changes. */
#define CASIM_PRINT_DECIMAL 16
/* CAS 020, OR'd into any call's angle: solve prints the complex roots of its quadratic factors, a conjugate pair each,
   as (A±B×SQRT(r)×0i1)÷D, where it would say NO REAL ROOTS or leave them out (counted as ", n CPLX", CAS 028). Only
   solve (and its steps) reads it, and not in model 33, whose equations have no complex numbers; every other answer is
   the same with it. */
#define CASIM_COMPLEX 32

/* d/d(var) of eqn: an expression gives its derivative, L=R gives L'=R' (unit CAS 001). var is 0-25
   for A-Z. The text written to out (cap bytes, NUL included) is valid in the core's grammar. */
casim_status casim_derive(const char *eqn, int var, int angle, char *out, size_t cap, void *arena,
                          size_t arena_cap);

/* eqn in its canonical form (unit CAS 002): one text for each expression, the same value wherever eqn
   is defined; L=R simplifies each side. angle matters only to the derivative, which casim_derive also
   returns simplified. A construct casim_derive refuses is refused here too, by name. */
casim_status casim_simplify(const char *eqn, int angle, char *out, size_t cap, void *arena, size_t arena_cap);

/* Unit CAS 003. Each returns TOO_LONG for a result past 191 bytes, whatever cap is (an equation slot
   holds 192 with its NUL); L=R treats each side. */

/* eqn expanded: × distributed over +, sums raised to whole powers multiplied out, at every depth (function
   arguments too), in the canonical form. A sum under a ÷ or to a power not whole stays, expanded inside. */
casim_status casim_expand(const char *eqn, int angle, char *out, size_t cap, void *arena, size_t arena_cap);

/* eqn collected in var (0-25): Σ c_k × var^k, each k once, in descending k, each c_k simplified and free of
   var; terms where var is not a whole power follow, simplified (docs/canonical-form.md, "Collect"). */
casim_status casim_collect(const char *eqn, int var, int angle, char *out, size_t cap, void *arena,
                           size_t arena_cap);

/* eqn with every var (0-25) replaced by repl, as if in parentheses, then simplified. */
casim_status casim_subst(const char *eqn, int var, const char *repl, int angle, char *out, size_t cap, void *arena,
                         size_t arena_cap);

/* Unit CAS 004: the five operations through one call, each text read as the model it was typed in, as the
   core stamps an equation (unit 031): CASIM_MODEL_STU groups ^ right to left (2^3^2 is 2^(3^2)), and a
   minus that starts an exponent covers the chain after it (2^-3^2 is 2^-(3^2)); 33 and 35 group left to
   right; 0 reads as 35, as the core's eqn_eval. Implied products are not read: the core writes their ×
   into a stored STU equation (unit 031 rule 7). The output reads the same under every model: each chain
   of powers has its parentheses, each product its ×. The five calls above read 35. */
#define CASIM_MODEL_STU 1           /* = the core's AB_MODEL_STU */
#define CASIM_MODEL_33 33
#define CASIM_MODEL_35 35

typedef enum { CASIM_DERIVE, CASIM_SIMPLIFY, CASIM_EXPAND, CASIM_COLLECT, CASIM_SUBST, CASIM_SOLVE, CASIM_INTEGRATE,
               CASIM_FACTOR, CASIM_DEFINT, CASIM_PDIV, CASIM_PGCD, CASIM_CANCEL, CASIM_PARTFRAC,
               CASIM_TAYLOR, CASIM_LIMIT, CASIM_SUM, CASIM_MATRIX } casim_op;

typedef struct {
    casim_op op;
    const char *eqn;
    int model;                  /* eqn's: 33, 35, CASIM_MODEL_STU, or 0 (35) */
    int var;                    /* derive, collect, subst: 0-25 for A-Z */
    const char *repl;           /* subst: the replacement; defint: the lower bound; taylor, limit: the point */
    int repl_model;             /* subst: repl's model, as model (defint reads both bounds as model) */
    int angle;
    const char *repl2;          /* CAS 009, defint: the upper bound (last, so older initializers leave it NULL);
                                   CAS 014, taylor: the order n as text, "0" to "12" (point in repl); CAS 015, limit:
                                   the side, "+", "-" or "" for both; CAS 018, sum: the upper bound (lower in repl) */
} casim_req;

/* rq's operation, as the calls above; BAD_ARG for an op, model, var or angle outside its range. */
casim_status casim_run(const casim_req *rq, char *out, size_t cap, void *arena, size_t arena_cap);

/* Show steps (work/steps-derive.md, steps-integrate.md, steps-solve.md, steps-partfrac.md): the working of rq, one step
   a page, for derive, integrate, solve and partfrac (CASIM_DERIVE, CASIM_INTEGRATE, CASIM_SOLVE, CASIM_PARTFRAC;
   another op is BAD_ARG). casim_step runs rq
   with steps on and prints step k into out: "d/dX(before) = after" for derive, "∫(before)dX = after" for integrate,
   where after is the rule applied with its parts still to do (a template line) or the step's result; integrate's
   CHECK lines are "d/dX(F) = f". The walk is top-down: a template line, its parts' steps, then its result; the
   root's result is the last step and is the op's own answer (never a "+C"), with or without CASIM_STEPS_ONE_LINE,
   which leaves out the template lines (abacus #6252: one rule for the firmware). Solve's steps are the equation as
   it stands, "...=0", at depth 0 (moved, cleared, each factor divided out) and each factor set to 0, "F=0: X=...",
   at depth 1; its last step is solve's answer (ANSWER). One of CAS 057's equations has no pages (BAD_ARG). A solve
   answered with letters as coefficients (CAS 038) pages
   as BOTH SIDES (or POLYNOMIAL), L-R gathered as collect prints it, LINEAR at depth 1 with the answer and the rows of
   var's coefficient, and ANSWER (CAS 039). Partfrac's are the working a student writes: the common
   factor out, the polynomial part, d's factors, the form with unknown numerators, the form cleared of d, then at depth
   1 each linear factor's root (COVER-UP) and each power of X's coefficients (COEFFICIENTS), and partfrac's answer;
   each page returns PARTIAL when partfrac does. k < 0 only counts. Each call is complete in itself: page k
   again or k ± 1 with the same rq. info gets the count, and for step k its depth (0 for the root), its line and its
   rule. NO_ROOM when the steps don't fit the arena (the op may still); BAD_ARG for k >= count; TOO_LONG when the
   step's text passes cap (the count is the same whatever cap is, but for integrate by substitution and parts, CAS 017:
   a walk with a line past cap is its one page, so the count's call takes the cap its pages will use); the op's own
   refusal otherwise. An equation's
   derive lines are d/dX(a)=d/dX(b) and its derived equation.
   CAS 056 (work/056-eigenvectors.md): CASIM_MATRIX pages EIGENVECTORS(A), its only matrix text (any other is BAD_ARG):
   page 0 is EIGENVALUES(A)'s line (CASIM_RULE_ANSWER), then a page for each root on it, in its order
   (CASIM_RULE_EIGENVECTOR), "X=<root>, g VECTORS: [[a],[b]], ..." (the null space's reduced basis as columns, each
   vector checked before it prints) or "X=<root>, NO VECTOR: DEGREE d" for a root of degree 3 or 4; depth 0 each. */
#define CASIM_STEPS_ONE_LINE 1
#define CASIM_STEP_TEMPLATE 0
#define CASIM_STEP_RESULT 1
enum {
    CASIM_RULE_SUM, CASIM_RULE_CONSTANT, CASIM_RULE_VARIABLE, CASIM_RULE_CONSTANT_MULTIPLE, CASIM_RULE_PRODUCT,
    CASIM_RULE_POWER, CASIM_RULE_EXPONENTIAL, CASIM_RULE_GENERAL_POWER, CASIM_RULE_CHAIN, CASIM_RULE_BOTH_SIDES,
    CASIM_RULE_RECIPROCAL,      /* integrate: 1÷(aX+b), to LN(ABS(aX+b))÷a */
    CASIM_RULE_POLYNOMIAL,      /* integrate: a product multiplied out, then term by term */
    CASIM_RULE_CHECK,           /* integrate: the term's answer differentiated back to the term */
    CASIM_RULE_INTEGER_COEFFICIENTS,    /* solve: whole coefficients with no common factor, the leading one positive */
    CASIM_RULE_COMMON_FACTOR,   /* solve: the root 0's factor X^k taken out; partfrac: the gcd of n and d, with its rows;
                                   integrate (CAS 013 rule 8 amended): the integrand as cancel's reduced form (template) */
    CASIM_RULE_LINEAR_FACTOR,   /* solve: a linear factor divided out (template: the division) */
    CASIM_RULE_QUADRATIC_FACTOR,        /* solve: a quadratic factor divided out (template: the division) */
    CASIM_RULE_LINEAR,          /* solve: a linear factor = 0 */
    CASIM_RULE_QUADRATIC_FORMULA,       /* solve: a quadratic factor = 0 (template: the formula, or b^2-4ac < 0) */
    CASIM_RULE_LEFT,            /* solve: a factor of degree 3 or more left */
    CASIM_RULE_ANSWER,          /* solve: its answer, the last step */
    CASIM_RULE_FUNCTION,        /* + k for k < 256: a function of var itself (derive), or of aX+b (integrate's table),
                                   its name from casim_rule_name */
    /* From 0.9.0 the numbers above never move, and rules are added only from CASIM_RULE_EXT on, at the end (abacus
       #6612): FUNCTION + k stays below it. */
    CASIM_RULE_EXT = 256,
    CASIM_RULE_POLYNOMIAL_PART = CASIM_RULE_EXT,    /* partfrac: n÷d = q + r÷d */
    CASIM_RULE_FACTOR,          /* partfrac: d as its factors over Q */
    CASIM_RULE_FORM,            /* partfrac: r÷d as an unknown numerator over each factor power */
    CASIM_RULE_CLEARED,         /* partfrac: the form multiplied by d */
    CASIM_RULE_COVER_UP,        /* partfrac: a linear factor's root in the cleared form (template), its unknown */
    CASIM_RULE_COEFFICIENTS,    /* partfrac: one power of X's coefficients equated (template), the unknowns left */
    CASIM_RULE_PARTIAL_FRACTIONS,   /* integrate (CAS 013): the integrand as its partial fractions (template), and
                                       the answer (result) */
    CASIM_RULE_SPLIT,           /* integrate: (B X + C) ÷ f as k1 × (2aX+b) ÷ f + k2 × 1 ÷ f, f a quadratic */
    CASIM_RULE_LOG_DERIVATIVE,  /* integrate: ∫(f' ÷ f) dX = LN(f), U = f; no ABS, as f has no real root */
    CASIM_RULE_COMPLETE_SQUARE, /* integrate: f = a × ((X + b÷(2a))^2 + k), a result line */
    CASIM_RULE_ARCTANGENT,      /* integrate: ∫(1 ÷ f) dX by U = X + b÷(2a), to an ATAN */
    CASIM_RULE_SUBSTITUTION,    /* integrate (CAS 017): ∫(f)dX = ∫(G)dU, U = u, with f = G(u)×u' */
    CASIM_RULE_BY_PARTS,        /* integrate (CAS 017): ∫(f)dX = u×v - ∫(v×u')dX, v = ∫(f÷u)dX */
    CASIM_RULE_CYCLE,           /* integrate (CAS 017): two parts back to k×∫(f)dX, so ∫(f)dX = (u×v - u2×v2)÷(1 - k) */
    CASIM_RULE_PURE_POWER,      /* solve (CAS 041): x^n = c and every real root it has, or NO REAL ROOTS */
    CASIM_RULE_BIQUADRATIC,     /* solve (CAS 051): a x^4 + b x^2 + c = 0 and x^2's two values, or NO REAL ROOTS */
    CASIM_RULE_EIGENVECTOR      /* matrix (CAS 056): an eigenvalue's page of EIGENVECTORS(A), its vectors or none */
};
typedef struct {
    int count;                  /* the steps */
    int depth;                  /* step k's: 0 for the root, 1 for its parts, ... */
    int line;                   /* CASIM_STEP_TEMPLATE or CASIM_STEP_RESULT */
    int rule;                   /* CASIM_RULE_... */
} casim_step_info;
casim_status casim_step(const casim_req *rq, int k, int flags, casim_step_info *info, char *out, size_t cap,
                        void *arena, size_t arena_cap);
/* A rule's name, uppercase and short (SUM, PRODUCT, CHAIN, SIN, ...); "" for an id that is none. */
const char *casim_rule_name(int rule);

/* Unit CAS 052 (work/052-matrices.md): eqn as a matrix expression with numbers, up to 4×4: [[1,2],[3,4]] (rows of
   entries, each entry a text simplify folds to a number), with +, -, ×, ÷ a number, a leading -, parentheses, DET(m)
   and TRANSPOSE(m); out is the matrix, [[a,b],[c,d]], or a number (a DET, or a text with no matrix, as simplify prints
   it). The rule: an answer whose every number, and every number of each value made on the way to it as the text
   groups, is below 2^62 in numerator and denominator is printed; past it TOO_LONG, as an answer past 191 bytes or cap.
   SIZE_MISMATCH for sizes the operation can't take; UNDEFINED for ÷0; NOT_NUMERIC for an entry not a number;
   NOT_DIFFERENTIABLE, out the construct, for one this unit doesn't read (^ of a matrix, ÷ by a matrix, =, another
   function of a matrix, a bare row or a deeper nesting: "["); NO_ROOM when the arena can't hold the work (the README
   states the least arenas). The decimal mark is CAS 019's, entry by entry; CASIM_PRINT_DECIMAL prints every number by
   CAS 002's rule. Also through casim_run as CASIM_MATRIX, the text read as its model.
   CAS 053 (work/053-matrix-solve.md): INVERSE(m), RANK(m), RREF(m) and LINSOLVE(a,b) (the X with a×X=b) by one
   fraction-free Gauss-Jordan reduction; INVERSE and LINSOLVE are read back (a×X worked again, equal to b or I) before
   they print, and print as integers over one positive number, [[-4,2],[3,-1]]÷2, when theirs is the last operation,
   no entry is typed with a decimal and CASIM_PRINT_DECIMAL is off (that number counts under the rule). SINGULAR,
   INCONSISTENT, MANY_SOLUTIONS; UNDECIDED for a read-back that fails, which a right build never gives.
   CAS 054 (work/054-vectors.md): DOT(u,v), CROSS(u,v), NORM(u) and PROJ(u,v) (u onto v) on vectors, a row or a column
   of 1 to 4 numbers; DOT and NORM are numbers, CROSS (3 entries) is shaped as u, PROJ as v. A value is its entries
   times one square root, SQRT(k) as simplify prints it (CAS 048): NORM's, carried through ×, ÷ (rationalized), DET,
   INVERSE, LINSOLVE, TRANSPOSE and -, and printed entry by entry. UNLIKE_RADICALS for a sum of unlike roots; UNDEFINED
   for PROJ onto the zero vector.
   CAS 055 and 056 (work/055-eigenvalues.md, 056-eigenvectors.md): EIGENVALUES(A), solve's line for det(X·I-A), and
   EIGENVECTORS(A), whose pages are casim_step's (above): here, every page joined by " | " where the whole fits 191 bytes
   and cap, else TOO_LONG. Each is the whole text; inside anything else NOT_DIFFERENTIABLE, naming it. */
casim_status casim_matrix(const char *eqn, int angle, char *out, size_t cap, void *arena, size_t arena_cap);

/* Unit CAS 005: the real roots of eqn (L=R as L-R=0, an expression as expr=0), a polynomial in var (0-25)
   with exact rational coefficients, read as model. out is one line, its status first (abacus #4841):
     SOLVED: X=2; X=3            every irreducible factor over Q has degree <= 2 (a root's multiplicity
                                  above 1 follows it as " (MULT k)"; ascending; a÷b or (a±b×SQRT(r))÷d)
     PARTIAL, DEGREE n LEFT: ... a factor of degree >= 3 is left (n: the degree left in all)
     NO REAL ROOTS, NO SOLUTION (a nonzero constant), EVERY X (0)
     SOLVED, 2 CPLX: X=2         CAS 028: the roots CASIM_COMPLEX would print, left out without it (always in model
                                  33), n with their multiplicities after SOLVED's or PARTIAL's status, where the line
                                  with it fits; NO REAL ROOTS has none
   Degree <= 12 and, cleared to a primitive integer polynomial, coefficients <= 10^7, else NO_ROOM. Every
   root is verified by exact division. TOO_LONG past 191 bytes, whatever cap is. */
casim_status casim_solve(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                         size_t arena_cap);

/* Unit CAS 006: an antiderivative of the expression eqn in var (0-25), read as model, in the angle mode, in 002's
   canonical form and without "+C" (C is a register: the firmware shows "+C" beside the answer). The table's
   forms only, as typed: linearity (constants may hold other letters); x^n (n rational, not -1); 1÷X and
   1÷(aX+b) as LN(ABS(...)); EXP, SIN, COS, TAN, ALOG, SINH, COSH and (aX+b)^n of a linear argument with
   rational a and b; a polynomial times a polynomial, expanded. SIN, COS and TAN carry the angle's factor
   (180÷π, 200÷π). Every answer is differentiated back and must equal the integrand exactly (002, expanded)
   before it prints; anything else is NOT_INTEGRABLE. An equation is BAD_ARG. TOO_LONG past 191 bytes. */
casim_status casim_integrate(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                             size_t arena_cap);

/* Unit CAS 007: the polynomial eqn (in var, as typed, CAS 005's rule 2) factored over Q: the rational content first
   (when not 1), then each irreducible factor once, primitive with integer coefficients and a positive leading
   coefficient, in 002's canonical form, ^k for a multiplicity, in ascending degree (ties in 002's order). Every
   factor of degree >= 2 is proven irreducible (degree 2: its discriminant is not a square; degree >= 3: a complete
   search, docs and rule 5a); the text is read back and must be the input's polynomial exactly. PARTIAL when a
   factor could not be proven irreducible (out is still a correct factorization). An equation is BAD_ARG; TOO_LONG
   past 191 bytes. */
casim_status casim_factor(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                          size_t arena_cap);

/* Unit CAS 009: the definite integral of eqn in var from lo to hi, exact: F(hi) - F(lo) with CAS 006's verified F and
   CAS 008's exact values. The integrand is CAS 006's, as typed (its refusals pass through). The bounds are exact
   constants read as model (a letter is BAD_ARG; no value is UNDEFINED; one that isn't real, or that casim can't put
   a value to, such as EXP(EXP(12)), is BAD_ARG); lo > hi gives the sign reversed, lo = hi gives 0. IMPROPER when a pole or domain edge of the integrand is on the closed interval
   [min, max] or within 1E-20 of it: u = 0 under a negative power, u < 0 under a non-integer power, TAN's poles in
   the angle mode, for u linear in var; a pole placed by another letter is BAD_ARG. TOO_LONG past 191 bytes. */
casim_status casim_defint(const char *eqn, int var, const char *lo, const char *hi, int model, int angle, char *out,
                          size_t cap, void *arena, size_t arena_cap);

/* Unit CAS 010: polynomials in var with rational coefficients, read as typed by CAS 005's walk (degree <= 12,
   coefficients <= 10^7 once cleared); the second one in repl, read as repl_model.
   PDIV: the quotient and remainder over Q, out "q; r" (f = q g + r, deg r < deg g, checked exactly); g = 0 is
   UNDEFINED; an int64 overflow is NO_ROOM.
   PGCD: the greatest common divisor, the primitive integer polynomial with a positive leading coefficient (a constant
   gcd is 1; gcd(f, 0) is f's primitive part; gcd(0, 0) is 0), found modulo 31-bit primes and accepted only when it
   divides both exactly; NO_ROOM if no candidate passes within the primes tried. */
casim_status casim_pdiv(const char *eqn, int var, const char *repl, int model, int repl_model, int angle, char *out,
                        size_t cap, void *arena, size_t arena_cap);
casim_status casim_pgcd(const char *eqn, int var, const char *repl, int model, int repl_model, int angle, char *out,
                        size_t cap, void *arena, size_t arena_cap);
/* CANCEL: eqn typed as num÷den, reduced by gcd(num, den): out is the reduced quotient, then a row for each value the
   cancelling removed: "X=a" for each rational root of the gcd (ascending, once), then the rest of the gcd as "p=0"
   when it has no rational root. A gcd of 1 prints the quotient in canonical form with no rows. */
casim_status casim_cancel(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                          size_t arena_cap);

/* Unit CAS 012, PARTFRAC: eqn typed as num÷den (or a polynomial), as CANCEL reads it, in partial fractions over Q: the
   polynomial part, then for each factor F of den over Q (in rule 5's order: linear by root, quadratics by (a, b, c), the
   rest) and each power j of it, c×(N)÷(m×(F)^j) with deg N < deg F; then CANCEL's rows for what a common factor removed.
   Checked exactly before it prints. PARTIAL when a factor of den of degree >= 4 is not proven irreducible (the answer
   is still exact over the factors found). Statuses as CANCEL's, and TOO_LONG past 191 bytes. */
casim_status casim_partfrac(const char *eqn, int var, int model, int angle, char *out, size_t cap, void *arena,
                            size_t arena_cap);

/* Unit CAS 014, TAYLOR: the Taylor polynomial of eqn in var about point, to order n (0-12; order 0 is eqn at point):
   c_0 + c_1×(X-a) + ... + c_n×(X-a)^n, c_k = f^(k)(a)÷k! exactly (derive's derivatives, valued at a as a definite
   integral's bound is, CAS 008's exact values), in ascending powers of (X-a) (of X when a is 0), each term in canonical
   form, a zero term left out, 0 when every term is. point is a real constant read as defint's bounds (a letter in it
   is BAD_ARG); other letters in eqn are constants. UNDEFINED when eqn or a derivative up to n has no value at point (a
   removable singularity too, as SIN(X)÷X at 0; a function outside its domain, as LN(X) at 0; ABS's corner, a lone SGN
   whose argument changes sign there); UNDECIDED for another SGN(0) (CAS 016: SGN beside a factor that is 0 there is
   0, so X×ABS(X) at 0 answers to order 1) and for a 0÷0 only in a derivative's formula (X×SQRT(X^2) to order 1); NOT_DIFFERENTIABLE for a name derive refuses; NO_ROOM when a derivative
   outgrows the arena or its text 384 bytes (1,024 in an arena of 16,384 bytes or more);
   TOO_LONG past 191 bytes; BAD_ARG for an equation or an order outside 0-12. */
casim_status casim_taylor(const char *eqn, int var, const char *point, int n, int model, int angle, char *out,
                          size_t cap, void *arena, size_t arena_cap);

/* Unit CAS 015, LIMIT: the limit of eqn as var goes to point, from side: "+" above, "-" below, "" both (they must
   agree). point is a real constant read as defint's bounds, or "∞" or "-∞" (U+221E; there the side is implied, and "+"
   or "-" is BAD_ARG). The answer is exact in canonical form, or "∞" or "-∞". Continuity first (a typed f undefined at
   point doesn't block a limit: X÷X at 0 is 1); then sums, products and powers by their parts, functions by continuity
   and their ends, 0÷0 and ∞÷∞ by L'Hôpital (at most 12 steps), 0×∞ as a quotient, b^e with var in e as EXP(e×LN(b)).
   UNDEFINED only where no limit is proven: one-sided limits that differ, or SIN, COS or TAN of an argument going to ±∞
   (alone, scaled, or plus something with a limit); UNDECIDED where the walk can't decide; BAD_ARG for an equation, a
   letter in point, or another side. */
casim_status casim_limit(const char *eqn, int var, const char *point, const char *side, int model, int angle, char *out,
                         size_t cap, void *arena, size_t arena_cap);

/* Unit CAS 018, SUM (work/018-sums.md): Σ eqn for var = lo, lo+1, ..., hi. lo is a whole number or an expression free of
   var; hi the same, or "∞" (U+221E); a constant bound that isn't a whole number, -∞, or var in a bound is BAD_ARG. Both
   bounds whole: hi < lo is the empty sum, 0; at most 64 terms apart, the terms are added exactly, each the typed text
   at its value (rule 7); when that doesn't fit out, as below. A closed form: coef × var^j × B^var (j <= 12, at most 4
   ratios B) by an antidifference checked exactly, a ratio holding a letter answered with its conditions as CANCEL's
   rows after "; " (rule 4b: X≠1 where B = 1; at ∞ ABS(X)<1 where it converges); rational terms through partfrac, telescoping (a class whose
   coefficients sum to 0, shifts at most 12 apart; a pole from lo up is UNDEFINED). Polynomial and geometric parts
   expanded, telescoped fractions kept. To ∞: |B| < 1 converges; a divergent sum is "∞" or "-∞" by its dominant
   group's sign, UNDEFINED where its partial sums swing, UNDECIDED on a tie or a sign the evaluator can't decide.
   NO_CLOSED_FORM where none is found; TOO_LONG past 191 bytes. */
casim_status casim_sum(const char *eqn, int var, const char *lo, const char *hi, int model, int angle, char *out,
                       size_t cap, void *arena, size_t arena_cap);

#endif
