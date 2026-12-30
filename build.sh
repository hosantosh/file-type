#!/usr/bin/env bash
# Builds FileType/filetype.elf and runs the detector's tests on this PC (Git Bash).
#   ./build.sh <zig.exe> <ps5-payload-sdk folder>     zig 0.17.1, SDK v0.50 (see README.md)
set -e
cd "$(dirname "$0")"
ZIG=$1; SDK=$(cygpath -m "$2"); D=$(LC_ALL=C date "+%d %b %Y"); T=$(mktemp -d)
for f in main detect inflate env advice log plat_ps5; do
  "$ZIG" clang -target x86_64-sie-ps5 -fvisibility-nodllstorageclass=default -isysroot "$SDK" -isystem "$SDK/target/include" \
    -fno-stack-protector -fno-plt -femulated-tls -O2 -Wall -Werror -DBUILD_DATE="\"$D\"" -c src/$f.c -o "$(cygpath -m "$T")/$f.o"
done
"$ZIG" ld.lld -m elf_x86_64 -pie "-T$SDK/ldscripts/elf_x86_64.x" --eh-frame-hdr -z max-page-size=0x4000 -mllvm -emulated-tls --strip-all \
  "-L$SDK/target/lib" "$SDK/target/lib/crt1.o" $(cygpath -m "$T")/*.o -lc -lSceLibcInternal -lSceNet -lkernel_web --hash-style=gnu -o FileType/filetype.elf
"$ZIG" cc -target x86_64-windows-gnu -D_FILE_OFFSET_BITS=64 -O0 -fsanitize=undefined -fno-sanitize-recover=undefined \
  tests/test_detect.c src/detect.c src/inflate.c -o "$(cygpath -m "$T")/t.exe"
"$ZIG" cc -target x86_64-windows-gnu -D_FILE_OFFSET_BITS=64 tests/test_env.c src/env.c src/log.c src/plat_win.c -lws2_32 -o "$(cygpath -m "$T")/e.exe"
"$T/e.exe"
python tests/make_samples.py "$(cygpath -m "$T")/samples"
"$T/t.exe" "$(cygpath -m "$T")/samples" 2000
rm -r "$T"
ls -l FileType/filetype.elf
