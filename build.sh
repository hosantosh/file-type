#!/usr/bin/env bash
# Builds filetype.elf, filetype-test.elf and filetype-icon.elf, and runs the tests on this PC (Git Bash).
#   ./build.sh <zig.exe> <ps5-payload-sdk folder>     zig 0.17.1, SDK v0.50 (see README.md)
# KEEP=<folder> keeps the PC test programs there.
set -e
cd "$(dirname "$0")"
ZIG=$1; SDK=$(cygpath -m "$2"); D=$(LC_ALL=C date "+%d %b %Y"); T=$(mktemp -d); W=$(cygpath -m "$T"); trap 'rm -rf "$T"' EXIT
CC="-fvisibility-nodllstorageclass=default -fno-stack-protector -fno-plt -femulated-tls -O2 -Wall -Werror"
pids=()
bg() { "$@" & pids+=($!); }
for f in main selftest icon detect inflate env advice log life res plat_ps5; do
  bg "$ZIG" clang -target x86_64-sie-ps5 $CC -isysroot "$SDK" -isystem "$SDK/target/include" -DBUILD_DATE="\"$D\"" -c src/$f.c -o "$W/$f.o"
  if [ ${#pids[@]} -ge 4 ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
done
for p in "${pids[@]}"; do wait "$p"; done; pids=()
link() { local o=$1 x=$2; shift 2
  "$ZIG" ld.lld -m elf_x86_64 -pie "-T$SDK/ldscripts/elf_x86_64.x" --eh-frame-hdr -z max-page-size=0x4000 -mllvm -emulated-tls --strip-all \
  "-L$SDK/target/lib" "$SDK/target/lib/crt1.o" "$@" -lc -lSceLibcInternal -lkernel_web $x --hash-style=gnu -o "$o"; }
link filetype.elf "" $W/{main,detect,inflate,env,advice,log,life,res,plat_ps5}.o
link filetype-test.elf "" $W/{selftest,env,log,life,res,plat_ps5}.o
link filetype-icon.elf -ldl $W/{icon,log,life,res,plat_ps5}.o
PC="-target x86_64-windows-gnu -D_FILE_OFFSET_BITS=64 -O0 -Wall -fsanitize=undefined -fno-sanitize-recover=undefined"; S="src/detect.c src/inflate.c src/res.c"; L="src/env.c src/log.c src/life.c src/plat_win.c"
bg "$ZIG" cc $PC tests/test_detect.c $S -o "$W/t.exe"
bg "$ZIG" cc $PC tests/test_env.c src/res.c $L -lws2_32 -o "$W/e.exe"
bg "$ZIG" cc $PC src/main.c src/advice.c $S $L -lws2_32 -o "$W/filetype_pc.exe"
bg "$ZIG" cc $PC src/selftest.c src/res.c $L -lws2_32 -o "$W/selftest_pc.exe"
bg "$ZIG" cc $PC src/icon.c src/res.c src/log.c src/life.c src/plat_win.c -lws2_32 -o "$W/icon_pc.exe"
for p in "${pids[@]}"; do wait "$p"; done
if [ -n "$KEEP" ]; then mkdir -p "$KEEP"; cp "$T"/*.exe "$KEEP"; fi
"$T/e.exe"
python tests/make_samples.py "$W/samples"
"$T/t.exe" "$W/samples" 2000
python tests/test_life.py "$W"
ls -l filetype.elf filetype-test.elf filetype-icon.elf
