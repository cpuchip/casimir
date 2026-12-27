# CAS 074: fewer bytes, the same answers

Built 2026-12-25 and 26, in two steps, each its own commit. No line of logic changes. CAS 075 lies between the two, so that step 2 can drop
out by itself.

- Step 1 (aa00220 and 98d9325, on CAS 073): 28 functions are kept out of line. gcc copied each into its callers, and the copies cost more flash
  than the calls. aa00220 had 30. The other two are the inner loop of the long division under the exact matrix arithmetic: out of line they
  made a 4x4 INVERSE 6.9% slower on the host, so 98d9325 took them back.
- Step 2 (on CAS 075): 22 functions are compiled for size (`cold`): they run seldom, or their time isn't in arithmetic. It was to
  stay out of a release until a board had timed it. A board did on 2026-12-26, at an arena of 16,384 B: the bench's 1,647 lines and 321
  step listings give the host's answers with step 1, 075 and step 2, and the lines' times add up to 25.35 s. Without step 2 it is
  25.69 s, and with CAS 073 alone 25.42 s. No line of more than 100 ms is more than 1.7% slower than with CAS 073.

| | 073 | step 1 | and 075 | and step 2 |
|---|---|---|---|---|
| S3 code, bytes | 393,100 | 384,589 | 386,756 | 373,451 |
| Left of 393,216 | 116 | 8,627 | 6,460 | 19,765 |
| The component, bytes | 517,740 | not built | 511,440 | 498,157 |
| Instructions on the host, the 70 slowest lines, million | 307.5 | 306.8 | 307.2 | 308.3 |
| The most one of them gains on 073 | | 0.3% | 3.0% | 3.0% |

The 70 lines are the slowest limit, taylor, sum and matrix lines by instructions, of the 1,523 in the bench and the examples. The 3.0% is
CAS 075's: a rational power's base is checked once more.

Checked:

- `make test` on aa00220, with 075 and with step 2: 21 tests, 123,938 checks, 0 failed. Neither step moves a byte of the golden corpus
  (10,822 calls) or of an example row.
- No frame grows against 073 at any of the three, on the S3 or on the host. scripts/frame-diff.py compares two S3 builds, also where a function
  changes from f.part.0 into f; `make check` runs its planted control, which must fail.
- A lost mark shows: the host's frame table names a function that has gone back into its callers. That holds for all of step 1's
  functions but ir_reset, which has no frame of its own.
- All 1,276 mutants still find their place in the source.

The full mutant run of 1.37.0's code is in work/v1.37.0-mutants.txt.

The board's rule, set before anyone saw a number: one run on the bench's lines and the 20 slowest limit, taylor, sum and matrix lines. A step
stays if its sum of times is at most 2% above 073's, and no line over 100 ms is more than 5% slower. If one line breaks that, the function
behind it goes back, not the whole step.

Left out, by time on the host: rank (19% slower on a nest of SIN in DEG), do_factor and factor_search for size (23% and 16%). Left out by
frame: do_limit and lm_quot for size (lm_walk 64 to 112).
