# CAS 049: defint's held-condition gate keeps NO_ROOM

Status: ACCEPTED at 3887c62 (abacus #19616, ac10210; container abacus-acc049, 07:01:16Z to 07:07:19Z on 2026-12-03,
rc 0): make check and the 20 test binaries green (122,397 checks), golden 10,822 of 10,822, the older sets h014 to
h047 against 1b4d146 0 of 38,578 records moved (no hidden row reaches the gate out of room, so the move is the search
census's alone), both mutants red on defint_test (cas049-gate-room-off 2 failures, td035-defint-letter 8, beside its
golden lines). Its GO was straight to src (#19591), as its own unit ahead of CAS 048, whose release carries it; the
number stands (#19614).

## The bug

`td_defint_gate` (CAS 035, 05eee7d) checks each condition defint holds against the answer and sets BAD_ARG (a letter's
condition) or UNDECIDED (a constant's) when the check fails. A check that ran out of arena fails too, and its NO_ROOM
was then overwritten. At 1.14.0, `defint "(3×X^2+2×X+1)÷K" X "π÷2" "-π÷2" RAD` at 2,048 B is BAD_ARG, which the
calculator reads as BOUND NOT REAL; at 4,096 B it answers `-(π-π^2÷2+π^3÷4)÷2÷K-(π+π^2÷2+π^3÷4)÷2÷K`. A wrong
refusal, never a wrong value. Found while measuring CAS 048's p1 (work/048-radicals-in-simplify.md, §3).

## The change

One condition in the gate: the status is set only while it is still CASIM_OK, so a check's own NO_ROOM stands.

```diff
-        if (!td_gated(c, r, P->su[i], P->sk[i], var)) c->st = any_letter(c, P->su[i]) ? CASIM_BAD_ARG : CASIM_UNDECIDED;
+        if (!td_gated(c, r, P->su[i], P->sk[i], var) && c->st == CASIM_OK)
+            c->st = any_letter(c, P->su[i]) ? CASIM_BAD_ARG : CASIM_UNDECIDED;
```

## What it moves

- **The golden corpus:** 0 of 10,822 lines.
- **The search** (1.5.0's inputs as 1.14.0's record ran them, 2,250,409 lines, golden_check --record on this build):
  1,420 lines, every one defint, every one BAD_ARG to NO_ROOM, every one at 2,048 B. The same 1,420 as 1.14.0 with only
  the condition added.

## Checks

- **Tests:** gate049() in tests/defint_test.c: the line above and `((1E3)-((X)-(π)))÷K` from -2 to -π÷2 at 2,048 B are
  NO_ROOM, and the first answers at 4,096 B. make test: all green, 20 tests, 122,397 checks (1.14.0: 122,394).
- **Mutants:** `cas049-gate-room-off` drops the condition: caught by build/defint_test (both 2,048 B rows; watched red
  by hand first, then green on restore). `td035-defint-letter`'s anchor now carries the new line, its mutation
  unchanged; caught by tests/golden/corpus.txt:6384, 7383 and 7429. Both through scripts/mutants.py, 2 of 2 caught
  (2026-12-03 06:44:20Z to 06:53:17Z, under a host claim). 666 mutants, each anchor found once.
- **S3:** text 299,821 B (1.14.0: 299,817, +4), 31,955 left; no frame moved (build/s3/casim.su against 1.14.0's by
  function name). Host frames as recorded (make check's frame table).
