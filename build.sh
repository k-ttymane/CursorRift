#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
mkdir -p build
CC_WIN=${CC_WIN:-i686-w64-mingw32-gcc}
command -v "$CC_WIN" >/dev/null || { echo 'Install the i686 MinGW-w64 cross compiler (see README.md).' >&2; exit 1; }
flags=(-std=c11 -O2 -Wall -Wextra -Werror -static-libgcc)
"$CC_WIN" "${flags[@]}" -shared src/highrefresh.c -o build/highrefresh.dll -Wl,--kill-at -luser32
"$CC_WIN" "${flags[@]}" -mwindows demo/halo.c -o build/CursorRift.exe -luser32 -lgdi32 -lm
file build/highrefresh.dll build/CursorRift.exe
objdump -p build/highrefresh.dll > build/exports.txt
sed -n '/\[Ordinal\/Name Pointer\] Table/,+8p' build/exports.txt
for name in HS_Start HS_Stop HS_Status HS_LastError HS_Skipped; do
    grep -Eq "[[:space:]]${name}$" build/exports.txt || { echo "Missing undecorated export: $name" >&2; exit 1; }
done
(cd build && sha256sum highrefresh.dll CursorRift.exe > SHA256SUMS.txt && cat SHA256SUMS.txt)
