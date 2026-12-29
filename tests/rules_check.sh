#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The FM-1's chip has no FPU and no libgcc (docs/RULES.md): a float or a 64-bit division fails at the link, on the
# machine with JieLi's compiler. This catches both anywhere: the whole app is compiled for another 32-bit RISC
# (RISC-V rv32im, with any clang) and must come out calling nothing it did not bring.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/host
CLANG="${CLANG:-clang}"
if ! "$CLANG" --print-targets 2>/dev/null | grep -q riscv32; then echo "rules_check: this clang has no riscv32 target, skipped"; exit 0; fi
"$CLANG" --target=riscv32 -march=rv32im -mabi=ilp32 -Os -ffreestanding -fno-builtin -w -DDINGHY_HOST -DLILNESSY_WEB \
    -DPK_RULES_CHECK '-Dsection(x)=' '-DAPP_VER="rules"' -Ifirmware/hal -Ifirmware/src -Ifirmware/gen \
    -c -o build/host/rules.o firmware/src/lilnessy.c
NM=$(command -v llvm-nm || command -v nm)
U=$("$NM" -u build/host/rules.o | awk '{print $NF}' | tr '\n' ' ')
if [ -n "$U" ]; then echo "rules_check: the app would need: $U(a float or a 64-bit division: docs/RULES.md)"; exit 1; fi
echo "rules_check: ok (no float, no 64-bit division, nothing from a C library)"
