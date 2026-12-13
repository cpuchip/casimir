# The S3 matrix slowdown at 1.20.0, traced, and the bench's 32 KB instruction cache

abacus #22974 carried it, #23207 reported the trace, and #23208 closed it and moved the bench to 32 KB.

## What was seen

At 1.20.0 (bench at b317f5a, whose code is the tag's, 16,384 B), CAS 052's and 053's matrix lines ran slower on the S3
than at 1.19.0: over the 25 matrix lines above 2 ms the median ratio was 1.157, the most a 4×4 of fractions ÷ -9,
2,583 µs to 4,408 µs; the 907 other lines above 2 ms had a median of 0.997. On the host the same line runs 15,441,422
instructions over 100 calls against 1.19.0's 15,427,032 (callgrind, 0.1% more) in the same time. The release notes
(work/release-1.20.0.md) give it as not traced, which it was when they were published.

## The trace: four arms

The bench S3 (a XIAO ESP32-S3, DIO flash, 240 MHz, 16,384 B), with one list of cases in every arm: the 28 matrix lines
and four non-matrix controls (`D0012`, `SIN nest, DEG`, `(X+1)÷(X-1)×…` and `equation, mixed`). The trees were 1.19.0's
tag (e2ba73f) and 1.20.0's (9515b3a), each with the instruction cache at 16 KB and at 32 KB, through patches made for the
run and taken out after it (the list filter in scripts/device_cases.py, CONFIG_ESP32S3_INSTRUCTION_CACHE_32KB in
device/sdkconfig.defaults). Each arm's sdkconfig, read back after the build:

| arm | tree | CONFIG_ESP32S3_INSTRUCTION_CACHE_SIZE | run (2026-12-13) | result |
|---|---|---|---|---|
| 1.19.0, 16 KB | e2ba73f | 0x4000 | 14:48:45Z to 14:49:29Z | DEVICE PASS |
| 1.20.0, 16 KB | 9515b3a | 0x4000 | 14:49:29Z to 14:50:16Z | DEVICE PASS |
| 1.19.0, 32 KB | e2ba73f | 0x8000 | 14:50:16Z to 14:51:29Z | DEVICE PASS |
| 1.20.0, 32 KB | 9515b3a | 0x8000 | 14:51:29Z to 14:52:41Z | DEVICE PASS |

The logs are work/s3-icache/v1190-16.log, v1200-16.log, v1190-32.log and v1200-32.log. Each line's median time in µs:

| line | 1.19.0, 16 KB | 1.20.0, 16 KB | ratio | 1.19.0, 32 KB | 1.20.0, 32 KB | ratio |
|---|---:|---:|---:|---:|---:|---:|
| `D0012` | 2,771 | 2,779 | 1.003 | 1,125 | 1,116 | 0.992 |
| `SIN nest, DEG` | 8,295 | 7,721 | 0.931 | 6,658 | 6,667 | 1.001 |
| `(X+1)÷(X-1)×…` | 3,426 | 3,708 | 1.082 | 1,154 | 1,121 | 0.971 |
| `equation, mixed` | 3,502 | 3,432 | 0.980 | 1,360 | 1,387 | 1.020 |
| `mat nest 42` | 2,996 | 3,083 | 1.029 | 2,499 | 2,529 | 1.012 |
| `mat nest det2 41` | 3,098 | 3,179 | 1.026 | 2,277 | 2,289 | 1.005 |
| `mat nest det4 40` | 5,032 | 5,163 | 1.026 | 3,362 | 3,395 | 1.010 |
| `mat nest prod 41` | 11,849 | 9,367 | 0.791 | 8,357 | 8,490 | 1.016 |
| `mat 4x4 ×` | 8,848 | 12,886 | 1.456 | 5,073 | 5,193 | 1.024 |
| `mat 4x4 +` | 3,588 | 5,593 | 1.559 | 1,712 | 1,778 | 1.039 |
| `mat 4x4 -` | 3,599 | 5,612 | 1.559 | 1,722 | 1,791 | 1.040 |
| `mat 4x4 k×` | 2,699 | 4,604 | 1.706 | 1,280 | 1,296 | 1.012 |
| `mat 4x4 ÷k` | 2,585 | 4,394 | 1.700 | 1,233 | 1,244 | 1.009 |
| `mat 4x4 neg` | 1,844 | 3,596 | 1.950 | 854 | 841 | 0.985 |
| `mat 4x4 T` | 1,864 | 3,644 | 1.955 | 846 | 834 | 0.986 |
| `mat 4x4 det` | 3,512 | 5,225 | 1.488 | 2,124 | 2,157 | 1.016 |
| `mat 4x4 det int` | 2,736 | 2,766 | 1.011 | 1,149 | 1,188 | 1.034 |
| `mat line det` | 4,943 | 6,765 | 1.369 | 3,359 | 3,431 | 1.021 |
| `mat line det refused` | 2,877 | 3,119 | 1.084 | 2,317 | 2,300 | 0.993 |
| `mat line chain` | 2,159 | 2,966 | 1.374 | 1,414 | 1,436 | 1.016 |
| `mat line (AB)(CD)` | 6,614 | 7,440 | 1.125 | 4,403 | 4,526 | 1.028 |
| `mat53 nest inverse 42` | 3,359 | 4,506 | 1.341 | 2,634 | 2,679 | 1.017 |
| `mat53 nest linsolve 42` | 4,990 | 5,771 | 1.157 | 4,231 | 4,272 | 1.010 |
| `mat53 4x4 inverse` | 20,315 | 23,706 | 1.167 | 17,091 | 17,199 | 1.006 |
| `mat53 4x4 rank` | 1,247 | 1,313 | 1.053 | 793 | 781 | 0.985 |
| `mat53 4x4 rref` | 4,661 | 6,210 | 1.332 | 2,799 | 2,847 | 1.017 |
| `mat53 4x4 linsolve` | 23,829 | 27,548 | 1.156 | 19,599 | 19,908 | 1.016 |
| `mat53 line linsolve arena` | 10,665 | 13,757 | 1.290 | 8,554 | 8,616 | 1.007 |
| `mat53 line inverse wide` | 12,184 | 12,711 | 1.043 | 10,516 | 10,587 | 1.007 |
| `mat53 line rref wide` | 4,793 | 4,804 | 1.002 | 3,297 | 3,366 | 1.021 |
| `mat53 lawful too long` | 3,673 | 3,624 | 0.987 | 1,578 | 1,784 | 1.131 |
| `mat53 marked too long` | 11,866 | 11,921 | 1.005 | 10,230 | 10,237 | 1.001 |

Over the 29 lines above 2 ms in 1.19.0's 16 KB arm, the ratio 1.20.0 to 1.19.0 is a median of 1.125 at 16 KB (at most
1.706) and 1.016 at 32 KB (at most 1.131, `mat53 lawful too long`, which is 1,578 µs to 1,784 µs at 32 KB). The 16 KB
arms give each line within 0.02 of its ratio in the two full benches, so the shorter list moved nothing.

**The cause:** misses in the 16 KB instruction cache. With the cache at 32 KB the two builds run the matrix lines at the
same speed, so 1.20.0 doesn't do more work there. Which functions displace each other at 16 KB isn't traced (no count
by function was taken); the cache size is what tells the two apart.

**Where it applies:** the calculator's Rev A board already runs a 32 KB instruction cache (stu32-firmware's
device/reva/sdkconfig.defaults, unit 059, abacus #5989), so on Rev A 1.20.0's matrix lines should run as 1.19.0's do.
The stand-in board stays at 16 KB, as Casimir's bench was. Neither board was measured here.

## The bench at 32 KB, and the pair at the switch

From this commit the bench builds with a 32 KB instruction cache (device/sdkconfig.defaults), to time what Rev A runs.
A unit's bench is at 32 KB from here, with a 16 KB arm only where a unit's timing moves (abacus #23208).

So that no ratio mixes the two, one pair on the whole list, 1.20.0's code at 16,384 B: at 16 KB (b317f5a, 2026-12-13
08:23:15Z to 08:45:26Z, the release's bench) and at 32 KB (this commit's tree, 14:54:00Z to 15:11:01Z, sdkconfig read
back 0x8000). Both DEVICE PASS, every one of the 1,599 cases byte-identical to the host.

- Code and data are the same: 466,391 B of code, 1,765,603 B of read-only data and 32,512 B of data in both.
- Arena and stack: no case moved in either, over the 1,571 the two list by name. The worst stack is 11,360 B read with
  interrupts masked in both; the interrupt allowance was 400 B at 16 KB (measured over the masked reading) and is 384 B
  at 32 KB (two frames; the reading's excess was 0), so 11,760 and 11,744 of 12,288.
- Time over the 937 cases above 2 ms at 16 KB: at 32 KB a median of 0.562 of the 16 KB time (0.087 to 1.000), the 35
  matrix lines 0.513 (0.229 to 0.907) and the 902 others 0.563 (0.087 to 1.000). The slowest page of steps went from
  590,135 µs to 545,997 µs.
