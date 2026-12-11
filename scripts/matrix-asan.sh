#!/usr/bin/env bash
# CAS 052's ASan run (abacus #22228): golden_check built with AddressSanitizer and 8 poisoned bytes after each wide
# integer (CASIM_WZ_REDZONE), then scripts/matrix-values.py through it at 16,384 B (the redzones move the arena's
# figures, so its other arenas aren't judged here). The real build must be clean and right. Its control first: the
# room check made a no-op and each value one limb short must be stopped by ASan, or ASan sees nothing.
#
#   scripts/matrix-asan.sh [extra CFLAGS for the library, e.g. a mutant's -D]
set -euo pipefail
cd "$(dirname "$0")/.."
D=build/asan
mkdir -p "$D"
make -s build/abn_intel.o build/intel/libbid.a
build() {
    gcc -std=c11 -O1 -g -fsanitize=address -fno-omit-frame-pointer -DCASIM_WZ_REDZONE "$@" -Isrc -Ithird_party/abn \
        -c -o "$D/casim.o" "$D/casim.c"
    gcc -std=c11 -O1 -g -fsanitize=address -Isrc -o "$D/golden_check" tests/golden_check.c "$D/casim.o" \
        build/abn_intel.o build/intel/libbid.a -lm
}
export ASAN_OPTIONS=detect_leaks=0 MATRIX_ARENAS=16384
# the control: no room check, one limb short
python3 - src/casim.c "$D/casim.c" <<'PY'
import sys
s = open(sys.argv[1], encoding="utf-8").read()
for o, n in (("    if (need <= r->cap && (need + 31u) / 32u <= r->lim) return true;", "    if (need || r) return true;"),
             ("    unsigned lim = (bits + 31u) / 32u;\n", "    unsigned lim = (bits + 31u) / 32u - (bits > 32u);\n")):
    assert s.count(o) == 1, o
    s = s.replace(o, n)
open(sys.argv[2], "w", encoding="utf-8").write(s)
PY
build
if python3 scripts/matrix-values.py "$D/golden_check" >"$D/control.log" 2>&1; then
    echo "matrix-asan: the control ran clean, so ASan sees nothing" >&2; exit 1
fi
grep -q "AddressSanitizer" "$D/control.log" || { echo "matrix-asan: the control failed without ASan" >&2; exit 1; }
echo "matrix-asan control: a write past a short value stopped by ASan"
cp src/casim.c "$D/casim.c"
build "$@"
python3 scripts/matrix-values.py "$D/golden_check"
