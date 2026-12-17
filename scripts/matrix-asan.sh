#!/usr/bin/env bash
# CAS 052's ASan run (abacus #22228): golden_check built with AddressSanitizer and 8 poisoned bytes after each wide
# integer (CASIM_WZ_REDZONE), then scripts/matrix-values.py, CAS 053's scripts/matrix-solve.py, CAS 054's
# scripts/vector-check.py, CAS 055's scripts/eigen-check.py and CAS 056's scripts/eigvec-check.py (with the command line
# built the same way, for its pages) through it at 16,384 B, then CAS 057's scripts/eq-check.py and scripts/eq-letters.py
# through that command line (the redzones move the arena's figures, so its other arenas aren't judged here). The real
# build must be clean and right. Its control first: the room check made a no-op and each value one limb short must be
# stopped by ASan, or ASan sees nothing.
#
#   scripts/matrix-asan.sh [MUTANT ...]   mutants named in scripts/mutants.py, applied to the real build's copy only
#
# Run it on a clean tree: the control is made from src/casim.c as it stands, so a mutant edited into src first would
# meet the control's own edits (mat052-size-limb edits the line the control does; abacus's acceptance of CAS 052).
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
    gcc -std=c11 -O1 -g -fsanitize=address -Isrc -o "$D/casim" cli/casim_cli.c "$D/casim.o" \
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
python3 - src/casim.c "$D/casim.c" "$@" <<'PY'
import importlib.util, sys
spec = importlib.util.spec_from_file_location("mutants", "scripts/mutants.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
s = open(sys.argv[1], encoding="utf-8").read()
for name in sys.argv[3:]:
    for f, o, n in mod.MUTANTS[name]:
        assert f == "src/casim.c" and s.count(o) == 1, (name, o)
        s = s.replace(o, n)
open(sys.argv[2], "w", encoding="utf-8").write(s)
PY
build
python3 scripts/matrix-values.py "$D/golden_check"
python3 scripts/matrix-solve.py "$D/golden_check"
python3 scripts/vector-check.py "$D/golden_check"
python3 scripts/eigen-check.py "$D/golden_check"
python3 scripts/eigvec-check.py "$D/casim" "$D/golden_check"
CASIM_CLI="$D/casim" python3 scripts/eq-check.py
CASIM_CLI="$D/casim" python3 scripts/eq-letters.py
