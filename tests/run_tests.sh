#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Lil Nessy's tests (no hardware). From the repo root:
#   sh tests/run_tests.sh
# Always: the sound and the sequencer on the host (tests/lilnessy_test.py), the chip's rules checked on a stand-in
# 32-bit target (no float, no 64-bit division: tests/rules_check.sh), the MIDI clock lock, the backup protocol.
# With a built package (./build.sh made build/lilnessy.fwsc): Dinghy's tests of the update path, the loader and the
# installer on it (the SMK-37 parts of Dinghy's suite are not carried: Lil Nessy is an FM-1 firmware).
set -e
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
run() { echo "== $1"; shift; "$@" || fail=1; }

run "the app on the host: the tour plays, screens and sound" sh tests/run_host.sh tests/scripts/tour.txt
run "the string: in tune, the peg, every sound under stress, silence, arp and sequencer timing" python3 tests/lilnessy_test.py
run "the chip's rules: integers only, no 64-bit division" sh tests/rules_check.sh
run "MIDI clock sync: locked to a master for 5 minutes, no drift (kit_clock.h)" python3 tests/clock_sync_test.py
$CC -Ifirmware/hal -Ifirmware/src -o "$OUT/backup_test" tests/backup_test.c
run "backup over SysEx: HELLO, READ, ERASE, WRITE, DONE, the region guard (kit_backup.h)" "$OUT/backup_test"

if [ -f build/lilnessy.fwsc ]; then
    $CC -o "$OUT/ota_test" tests/ota_test.c
    run "M-UPGRADE entry (FM-1)" "$OUT/ota_test" build/lilnessy.fwsc
    head -c 60000 build/lilnessy.bin > "$OUT/old_app.bin"
    python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
    $CC -o "$OUT/ldr_screen_test" tests/ldr_screen_test.c
    run "update loader's screen: UPDATE MODE, WRITING and its bar, UPDATE FAILED" "$OUT/ldr_screen_test" "$OUT"
    $CC -o "$OUT/ldr_test" tests/ldr_test.c
    run "update loader (FM-1): other app -> this build" "$OUT/ldr_test" "$OUT/old.fwsc" build/lilnessy.fwsc
    run "installer (tools/fm1_install.py): install and the update-mode resume check the model" python3 tests/install_test.py
else
    echo "(no build/lilnessy.fwsc: the update-path tests need ./build.sh first)"
fi

[ "$fail" = 0 ] && echo "ALL TESTS PASSED" || echo "SOME TESTS FAILED"
exit "$fail"
