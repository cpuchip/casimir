#!/usr/bin/env bash
# The pinned SHA-256 on Intel's tarball, controlled: a valid tarball with one byte of one source file changed, standing
# where a cache would put it, must be refused by scripts/fetch-intel-dfp.sh (no source unpacked, no libbid.a built)
# and by CMake's CASIM_INTEL_TARBALL check, each for its pin and nothing else. Under CASIM_INTEL_OFFLINE=true, so neither can fetch
# a good copy in its place. CI's cache of the tarball (.github/workflows/ci.yml) rests on these two checks.
set -euo pipefail
cd "$(dirname "$0")/.."
TGZ=build/intel-dfp/IntelRDFPMathLib20U5.tar.gz
[ -f "$TGZ" ] || { echo "intel-tgz control: $TGZ is missing (make build/intel/libbid.a)" >&2; exit 1; }
T=build/intel-tgz-control
rm -rf "$T" && mkdir -p "$T/scripts" "$T/build/intel-dfp"
cp scripts/fetch-intel-dfp.sh "$T/scripts/" && cp "$TGZ" "$T/$TGZ"
# The plant is a valid archive: one byte changed inside bid128_sin.c's data (tar keeps no checksum on file data), then
# compressed again, so gzip and tar accept it and only the pin can refuse it.
blk=$(tar -tzRf "$TGZ" | sed -n 's|^block \([0-9]*\): .*/LIBRARY/src/bid128_sin\.c$|\1|p')
[ -n "$blk" ] || { echo "intel-tgz control: bid128_sin.c not found in $TGZ" >&2; exit 1; }
off=$(( (blk + 1) * 512 + 100 ))
gzip -dc "$TGZ" > "$T/plant.tar"
b=$(od -An -tu1 -j "$off" -N 1 "$T/plant.tar" | tr -d ' ')
printf "\\$(printf '%03o' $(( (b + 1) % 256 )))" | dd of="$T/plant.tar" bs=1 seek="$off" conv=notrunc 2>/dev/null
gzip -n -c "$T/plant.tar" > "$T/$TGZ" && rm "$T/plant.tar"
cmp -s "$T/$TGZ" "$TGZ" && { echo "intel-tgz control: the byte was not planted" >&2; exit 1; }
tar -tzf "$T/$TGZ" > /dev/null || { echo "intel-tgz control: the plant is not a valid archive" >&2; exit 1; }
if CASIM_INTEL_OFFLINE=true "$T/scripts/fetch-intel-dfp.sh" > "$T/fetch.log" 2>&1; then
    echo "intel-tgz control: fetch-intel-dfp.sh built from a planted tarball" >&2; exit 1; fi
grep -q 'does not match the pin' "$T/fetch.log" || {
    echo "intel-tgz control: fetch-intel-dfp.sh failed, but not on the hash:" >&2; cat "$T/fetch.log" >&2; exit 1; }
[ ! -e "$T/build/intel-dfp/IntelRDFPMathLib20U5" ] && [ ! -e "$T/build/intel/libbid.a" ] || {
    echo "intel-tgz control: fetch-intel-dfp.sh unpacked or built from the planted tarball" >&2; exit 1; }
how="fetch-intel-dfp.sh"
if command -v cmake >/dev/null; then
    if CASIM_INTEL_OFFLINE=true cmake -S . -B "$T/cmake" -DCASIM_INTEL_TARBALL="$PWD/$T/$TGZ" > "$T/cmake.log" 2>&1; then
        echo "intel-tgz control: CMake configured from a planted tarball" >&2; exit 1; fi
    tr -s ' \n' '  ' < "$T/cmake.log" | grep -q 'not the pinned' || {
        echo "intel-tgz control: CMake failed, but not on the hash:" >&2; tail -20 "$T/cmake.log" >&2; exit 1; }
    how="$how and CMake"
fi
rm -rf "$T"
echo "intel-tgz control: a valid tarball with one source byte changed refused by: $how"
