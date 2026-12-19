#!/usr/bin/env bash
# casim's own sources compiled for the ESP32-P4 (the firmware's panel) with ESP-IDF 5.4.2's riscv gcc, compile only:
# -Os, -Wall -Wextra -Werror, the P4's -march and -mabi. The firmware builds casim.c with that compiler and nothing
# else here does, so a warning only it gives (1.24.0's tw_read, fixed at 99a94c9) would otherwise reach the panel
# unseen (abacus's ruling, #25820). A planted control (tests/p4_control.c, an unset variable) must be refused as
# uninitialized, or the check checks nothing. Runs in the espressif/idf:v5.4.2 container.
set -euo pipefail
cd "$(dirname "$0")/.."
docker run --rm --init --name "casim-p4cc-$$" --memory 2g -v "$PWD":/w -w /w --user "$(id -u):$(id -g)" \
    espressif/idf:v5.4.2 bash -c '
    set -e
    F="-std=c11 -Os -Wall -Wextra -Werror -march=rv32imafc_zicsr_zifencei -mabi=ilp32f"
    riscv32-esp-elf-gcc --version | head -1
    for f in src/*.c; do
        riscv32-esp-elf-gcc $F -Ithird_party/abn -Isrc -c -o /dev/null "$f"
        echo "p4: $f compiles clean"
    done
    if riscv32-esp-elf-gcc $F -c -o /dev/null tests/p4_control.c 2> /tmp/p4-control.err; then
        echo "p4: the planted control compiled, so the check checks nothing" >&2; exit 1
    fi
    grep -q "uninitialized" /tmp/p4-control.err || {
        echo "p4: the planted control failed, but not as uninitialized:" >&2; cat /tmp/p4-control.err >&2; exit 1; }
    echo "p4: the planted control was refused as uninitialized"'
