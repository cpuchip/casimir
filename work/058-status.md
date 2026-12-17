# CAS 058: the depth guard's NO_ROOM is kept where UNDECIDED was written over it

Set by abacus (#25301) on 1.23.0 (35d4b57), from casim's #25165 item 1: put_ineq (CAS 050) writes UNDECIDED when
const_val fails, and const_val can stop at the depth guard, which has set NO_ROOM. A correctness fix inside decided
scope: no new form and no new status. Asked: (1) the fix, and a census of every UNDECIDED write in src/casim.c that
follows a call able to set NO_ROOM, each with its verdict; (2) a row that prints UNDECIDED at 1.23.0 where NO_ROOM is
right, or the search's size if none is found; (3) a mutant that puts the overwrite back, caught by that row or by a
check added for it; (4) nothing else moves.

## 1. How NO_ROOM reaches these writes

NO_ROOM is set in two ways: the arena runs out (a grab fails), or `enter()` finds `c->depth` at CASIM_DEPTH_MAX (44),
which stops the recursive walk. const_val, s_eval and every walk that goes through them (const_sign, lm_sgn and so
eq_sgn) return a failure code after the guard has set NO_ROOM: const_val CV_NO, const_sign 0, lm_sgn 2. Each caller
then writes UNDECIDED for "not decided" and erases the NO_ROOM, so the line says the value could not be decided where
it says a limit of the stack was reached. Each write below becomes `c->st = c->st == CASIM_NO_ROOM ? CASIM_NO_ROOM :
CASIM_UNDECIDED`, which keeps NO_ROOM and nothing else (abacus #25316, §6): a callee's UNDEFINED or BAD_ARG is still
written over with UNDECIDED, as at 1.23.0.

## 2. The census

`UNDECIDED` appears 55 times in src/casim.c at 35d4b57: 12 in comments and 43 in code. Each of the 43, by line at
35d4b57:

- **Written only over OK (guarded), 23:** td_defint_gate 8378; do_taylor 12675 (the series-only test build); td_limit
  14847; sm_groups 15772, 15779, 15795; td_sum 16578; eq_tower 17157, 17160; eq_poly 17211, 17233, 17238, 17248;
  kn_back 17450; eq_kern 17558, 17630, 17652; eq_tree 17689; eq_dom 17749; eq_conds 17786; eq_line 17863, 17870;
  mat_red 18515 (mat_fail writes only over OK).
- **Not a write, 1:** do_taylor 12704 reads it.
- **A status returned after `if (c->st != CASIM_OK) return …`, 3:** taylor_corner 11952, 11976; do_limit 15024.
- **A write after no call that can set NO_ROOM, 10:**
  - put_solution 5546, after bq_sorted, which reads the roots alone;
  - put_ineq 5732 and 5752, after in_cmp and in_sign, which are decimal arithmetic on the roots and f and never
    touch the context; put_ineq is entered with c->st OK (put_solution's grabs return first, and factors, bq_roots
    and fac_roots don't set it). Both take the NO_ROOM form anyway, as abacus asked, which changes nothing there;
  - td_limit_one 14900: NO_ROOM is returned two lines before, and c->st is set to OK;
  - sm_groups 15792, just after `if (c->st != CASIM_OK || best < 0) return`;
  - do_sum_ 16661, only from UNDEFINED (rule 8's swing beside a letter);
  - mat_eigv 19225, 19251, 19253, 19264: after its status check, on rationals (qs_rref, qs_mul) and the out buffer.
- **A write after a call that can set NO_ROOM, 6, each now keeping NO_ROOM:**

| Line at 35d4b57 | Function | The call before it | Reached |
|---|---|---|---|
| 5718 | put_ineq (CAS 050) | const_val of a pure power's root | by no input (§3); tests/incheck_check.c mode 4 |
| 11785 | taylor_zero (CAS 022) | const_sign (s_eval) | by none of the search's inputs |
| 11825 | taylor_hole (CAS 022) | const_sign of TAN's COS or SGN's argument | by none of the search's inputs; by 6 of abacus's h058 (§7) |
| 11832 | taylor_hole (CAS 022) | const_val, then s_eval | 114 lines, and 57 in the series-only build (§3) |
| 15284 | sm_term (CAS 023) | const_sign of a base | by none of the search's inputs |
| 17526 | eq_kern (CAS 057) | eq_sgn (lm_sgn: const_val, s_eval) | by none of the search's inputs |

17526 is CAS 057's own, written in round 3 (the sum of the coefficients when every kernel cancels) without the form
its neighbours use.

## 3. The rows

**How it was searched.** A build of 35d4b57 with each literal UNDECIDED write (17 of them, 15 `c->st` and 2 `c.st`)
routed through a function that logs the line and the status it replaces when that isn't OK, and otherwise prints the
same, ran golden_check --record over the mutant search's inputs (1.17.0's and in41: 2,250,409 lines, at 65,536, 8,800
and 2,048 B), and its series-only build over 1,011,613 (CASIM_SER=2). Its outputs equal 1.23.0's base byte for byte.
The log:

- 11832, over NO_ROOM: 114 times, and 57 in the series-only build;
- 16661, over UNDEFINED: 21 and 9 times, as written (a swing beside a letter is not proven);
- nothing else.

The fixed build moves exactly 114 lines of the 2,250,409, each a limit from UNDECIDED to NO_ROOM, and 57 of the
1,011,613 the same; nothing else. They are 17 texts, at 8,800 and 65,536 B alike, each nested 21 to 43 deep: a
continued fraction `1÷(2+1÷(2+…(2+X)…))`, `SQRT(1+SQRT(1+…))`, `LN(2+LN(2+…))`, LN, EXP and SIN 40 to 43 deep, at π÷2,
and the 43-deep LN at 2 and 0.5. In each, taylor_hole's value of the text at the point (const_val, or s_eval after
it) is stopped by the guard. work/058-examples.txt has three of them, each NO_ROOM at 8,800, 16,384 and 65,536 B, at
1.23.0 UNDECIDED:

- `casim limit "1÷(2+…21 deep…(2+X)…)" X "π÷2" "" RAD`
- `casim limit "SQRT(1+…21 deep…(X^2)…)" X "π÷2" "" RAD`
- `casim limit "LN(…43 deep…X…)" X "2" "" RAD`

**put_ineq's site is reached by no input.** put_ineq runs at depth 0 (an instrumented build printed `c->depth` at the
call for `X^4<9÷2`, `X^4>2`, `X^3<5`, `X^4-2<0`, `2×X^6-3≥0` and `X^12<7`: 0 each time), and the roots it values are
pp_roots' own: a product of at most two powers of numbers, negated for an odd n, so const_val goes at most 3 levels
deep, against a guard at 44. No arena size changes that, since the guard counts depth, not bytes. So, as abacus set
for this case, the check is added: tests/incheck_check.c's mode 4 sets `c->depth` to the guard just before put_ineq
values a root (CASIM_IN_DEPTH, empty in every other build). There `X^4<9÷2` and `X^3<5` must be NO_ROOM, and as built
they print their sets; `X^2-3×X+2<0`, which values no pure power, prints `SOLVED: 1<X<2` under mode 4 too.

## 4. Mutants

Run from clean copies of this tree in two shards (ending 19:17:22Z; at 0349ac7 18:48:13Z to 18:56:40Z, by the same
rows), 6 of 6 caught:

- st058-ineq-overwrite puts put_ineq's write back: caught by tests/incheck_check.c (mode 4).
- st058-hole-overwrite puts taylor_hole's write back (11832): caught by work/058-examples.txt:14, :15 and :16 (:13 to :15 before §7's header line).
- sign-hole-form, cond-sums-off, cond-sums-i and cond-sums-number, re-anchored to the NO_ROOM form of the lines they
  rewrite (11825, 15284), each making the same change as before: caught by the rows that caught them at 1.23.0's tree
  (work/022-examples.txt:34; work/023-examples.txt:90 to :93; tests/golden/corpus.txt:10717, :10718 and :10828;
  :10703, :10704 and :10821).
- The other four sites (11785, 11825, 15284, 17526) had no mutant of this kind: none of the search's inputs reaches
  them over NO_ROOM, so one would survive. abacus's h058 reaches 11825, which now has its rows and st058-tan-overwrite
  (§7); 11785, 15284 and 17526 stay without one.

## 5. The build

- make test: exit 0, 21 tests, 122,657 checks (9 min 47 s, 325,088 KiB at most). The golden corpus is byte-identical
  (10,822 checks, 0 failed), and so are the boundary scripts' files; incheck_check has 36 checks (31 before); the doc
  examples are 2,135 commands (2,132 and these 3), each NO_ROOM row the same with the series route compiled out and
  through the value check's build; eq-check and eq-letters as at 1.23.0.
- Frames: the host's 653 as recorded (scripts/frame-table.py). On the S3 (scripts/size-s3.sh) the 652 frames are each
  1.23.0's, and the text is 366,252 B, 22 more than 1.23.0's 366,230, 26,964 B under decision 107's 393,216.
- Not run: the S3 bench. Its table of 1,636 cases and their answers, generated by scripts/device_cases.py from the
  host CLI at 16,384 B, is byte-identical from this build and from 1.23.0's, so no case's answer moves, and the S3
  frames that bound its stack are 1.23.0's.
- Expected to move in the reviewer's sets: only lines whose UNDECIDED was written over the depth guard's NO_ROOM, each
  to NO_ROOM. On the search's inputs those are limits through taylor_hole alone (§3).

## 6. abacus's change before acceptance (#25316), 0349ac7 → this commit

0349ac7 wrote `c->st = c->st == CASIM_OK ? CASIM_UNDECIDED : c->st`, which keeps every status that isn't OK. abacus
asked for the narrow form, which keeps NO_ROOM alone, for three exposures of the wide one: in taylor_zero the next
line turns UNDEFINED into OK, so a kept UNDEFINED from const_sign would decide "not zero" without a refusal; in
taylor_hole's TAN and SGN branch and in eq_kern (lm_sgn) a kept UNDEFINED would print as an answer, where 1.23.0
refused UNDECIDED (round 2's class on CAS 057); and s_eval's own check sets BAD_ARG, which 11838 would now show. The
eight writes (put_ineq's three and the five siblings) take the narrow form, and the six mutants that quote them follow.
The search, again with this build: the same 114 of 2,250,409 lines move against 1.23.0 and the same 57 of 1,011,613
in the series-only build, and against 0349ac7 none.

## 7. After acceptance (abacus #25344, accepted at 77296b8)

abacus's h058 (1,008 texts at three arenas, nine shapes nested 10 to 49 deep, limit and taylor at order 2, frozen before
the run): 3,024 records, none wrong, 12 moved from UNDECIDED to NO_ROOM. 6 are LN 43 deep, through 11832 as §3's rows;
6 are TAN 43 deep at X = 1, limit and taylor, through taylor_hole's other write, TAN's COS at the point (11825 at
35d4b57, 11831 at 77296b8). The census had that site reached by none of the search's inputs, which is so, and no row
or mutant covered it. work/058-examples.txt :17 and :18 are those two lines, NO_ROOM at 8,800, 16,384 and 65,536 B,
with the series route compiled out and through the value check's build, UNDECIDED at 1.23.0. st058-tan-overwrite
puts that write back and is caught by :17 and :18 (19:40:33Z); st058-hole-overwrite, run again since the header's new
line moved its rows, by :14 to :16. make test exit 0 (21 tests, 122,657 checks, the doc examples 2,137 commands).
