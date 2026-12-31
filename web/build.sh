#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Lil Nessy in a browser: firmware/src/lilnessy.c compiled to WebAssembly (no C library: web/web_host.c is the fake FM-1)
# and baked into one page with the installer.
#   [VERSION=0.11] web/build.sh   ->  build/web/lilnessy.wasm, build/web/lil-nessy.html
# Needs clang with the wasm32 target and wasm-ld (LLVM 12 or later), and python3. If build/lilnessy*.fwsc exists
# (./build.sh made it), the page carries it and installs it with one press; without it the page asks for the file.
set -e
cd "$(dirname "$0")/.."
V="${VERSION:-0.11}"
mkdir -p build/web
clang --target=wasm32 -O2 -ffreestanding -nostdlib -fno-builtin -Wall -Wno-unused-function \
    -DDINGHY_HOST -DLILNESSY_WEB '-Dsection(x)=' "-DAPP_VER=\"$V\"" -Ifirmware/hal -Ifirmware/src -Ifirmware/gen \
    -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=262144 -o build/web/lilnessy.wasm firmware/src/lilnessy.c
python3 - "$V" <<'PY'
import base64, glob, sys
from pathlib import Path
page = Path("web/page.html").read_text()
wasm = base64.b64encode(Path("build/web/lilnessy.wasm").read_bytes()).decode()
pk = [p for p in glob.glob("build/lilnessy*.fwsc") if "smk37" not in p]
pk.sort(key=lambda p: (f"lilnessy-{sys.argv[1]}" in p, p))   # this version's release package if there is one, else the dev build
fw = base64.b64encode(Path(pk[-1]).read_bytes()).decode() if pk else ""
import json, re
art = Path("firmware/src/pk_art.h").read_text()
mark = [json.loads(l.strip().rstrip(",")) for l in re.search(r"PK_LOGO\[PK_LOGO_H\] = \{\n(.*?)\n\};", art, re.S).group(1).split("\n")]
page = page.replace("<!--MANUAL-->", Path("web/manual.html").read_text())
page = page.replace("/*WASM*/", wasm).replace("/*FWSC*/", fw).replace("/*VERSION*/", sys.argv[1]).replace("/*MARK*/[]", json.dumps(mark))
Path("build/web/lil-nessy.html").write_text(page)
print(f"web: build/web/lil-nessy.html ({len(page)} B), wasm {len(wasm) * 3 // 4} B, package: {pk[-1] if pk else 'none (the page will ask for a .fwsc)'}")
PY
