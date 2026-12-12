#!/usr/bin/env bash
# CAS 053's read-back (work/053-matrix-solve.md §3, §5; abacus #22521 (1), #22532 (1)): a copy of src/casim.c with
# +1 planted on the first entry of every answer INVERSE, RREF and LINSOLVE make, before the read-back. INVERSE and
# LINSOLVE must then say UNDECIDED (their read-back sees A×X differ from B); RREF, which has none, must print the
# planted value, so the plant is shown to have landed. A build with the read-back off for either fails here.
set -euo pipefail
cd "$(dirname "$0")/.."
D=build/readback
mkdir -p "$D"
make -s build/abn_intel.o build/intel/libbid.a
python3 - src/casim.c "$D/casim.c" <<'PY'
import sys
s = open(sys.argv[1], encoding="utf-8").read()
# the plant goes on the line before the read-back's comment, which a mutant of its condition leaves in place
lines = s.split("\n")
at = [k for k, ln in enumerate(lines) if "/* read back: A×X is B, A×A^-1 is I" in ln]
if len(at) != 1:
    print("FAIL scripts/readback-check.sh: the read-back's comment is not found once")
    sys.exit(1)
lines.insert(at[0], "    mtp(c, o)->e[0].p += 1;")
s = "\n".join(lines)
open(sys.argv[2], "w", encoding="utf-8").write(s)
PY
gcc -std=c11 -O1 -Isrc -Ithird_party/abn -c -o "$D/casim.o" "$D/casim.c"
gcc -std=c11 -O1 -Isrc -o "$D/casim" cli/casim_cli.c "$D/casim.o" build/abn_intel.o build/intel/libbid.a -lm
bad=0
check() {
    got=$("$D/casim" matrix "$1" RAD | head -1 || true)
    if [ "$got" != "$2" ]; then echo "FAIL scripts/readback-check.sh: $1 with +1 planted: $got, want $2"; bad=1; fi
}
check 'INVERSE([[1,2],[3,4]])' UNDECIDED
check 'INVERSE([[2,0,1],[1,3,0],[0,1,4]])' UNDECIDED
check 'LINSOLVE([[1,2],[3,4]],[[5],[6]])' UNDECIDED
check 'LINSOLVE([[1,2],[3,4],[5,6]],[[1,1],[1,1],[1,1]])' UNDECIDED
check 'RREF([[1,2],[3,4]])' '[[2,0],[0,1]]'
[ $bad = 0 ] && echo "read-back: a planted +1 refused by INVERSE and LINSOLVE (UNDECIDED), printed by RREF"
exit $bad
