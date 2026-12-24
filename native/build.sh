#!/bin/sh
# Builds the Windows game, RidgelineArena.exe (64-bit), with the Zig compiler. No other tools needed.
#   ZIG=/path/to/zig OUT=/path/for/output ./build.sh
# The same file is the installer: publish a copy of it named RidgelineArenaSetup.exe.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ZIG=${ZIG:-zig}
OUT=${OUT:-$HERE/build}
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
export ZIG_GLOBAL_CACHE_DIR="${ZIG_GLOBAL_CACHE_DIR:-$OUT/cache}" ZIG_LOCAL_CACHE_DIR="${ZIG_LOCAL_CACHE_DIR:-$OUT/cache}"

cd "$HERE/res"
"$ZIG" rc app.rc "$OUT/app.res"

cd "$HERE/src"
"$ZIG" c++ -target x86_64-windows-gnu -municode -std=c++20 -O2 -s -static -fno-sanitize=undefined \
  -Wall -Wno-unused-function -Wno-unused-variable -Wno-missing-braces -Wno-unknown-pragmas \
  -Wl,--subsystem,windows $EXTRA main.cpp "$OUT/app.res" -o "$OUT/RidgelineArena.exe" \
  -ld3d11 -ld3dcompiler_47 -ldxgi -ldxguid -lwinhttp -lhid -lsetupapi -lwinmm -lbcrypt \
  -lole32 -lshell32 -lshlwapi -luuid -lgdi32 -luser32 -ladvapi32
echo "Built $OUT/RidgelineArena.exe"
