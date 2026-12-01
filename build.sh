#!/usr/bin/env bash
set -euo pipefail
if [[ ${CR_BUILD_TRACE:-0} == 1 ]]; then set -x; fi
cd -- "$(dirname -- "$0")"
mkdir -p build
case $(uname -s) in
    MINGW*|MSYS*|UCRT*|CLANG*)
        export PATH="/ucrt64/bin:/usr/bin:/mingw32/bin:$PATH"
        # Native MSYS2 Windows packaging tools are x64; compiler targets x86.
        CC_WIN=${CC_WIN:-/mingw32/bin/gcc.exe}
        WINDRES=${WINDRES:-/mingw32/bin/windres.exe}
        OBJDUMP_WIN=${OBJDUMP_WIN:-/mingw32/bin/objdump.exe}
        ;;
    *)
        CC_WIN=${CC_WIN:-i686-w64-mingw32-gcc}
        WINDRES=${WINDRES:-i686-w64-mingw32-windres}
        OBJDUMP_WIN=${OBJDUMP_WIN:-i686-w64-mingw32-objdump}
        ;;
esac
for tool in "$CC_WIN" "$WINDRES" "$OBJDUMP_WIN" file sha256sum; do
    command -v "$tool" >/dev/null || { echo "Missing $tool (see README.md)." >&2; exit 1; }
done
# Check the actual target before invoking the compiler.
case $("$CC_WIN" -dumpmachine) in
    i[3-6]86-w64-mingw32) ;;
    *) echo 'Expected a 32-bit Windows MinGW compiler.' >&2; exit 1 ;;
esac
rm -f build/CursorRift.exe build/highrefresh.dll build/SHA256SUMS.txt build/exports.txt
version=$(cat VERSION)
if [[ ! $version =~ ^(0|[1-9][0-9]{0,2})\.(0|[1-9][0-9]{0,2})\.(0|[1-9][0-9]{0,4})$ ]]; then
    echo 'VERSION must be three decimal fields (major.minor.patch).' >&2; exit 1
fi
major=${BASH_REMATCH[1]}; minor=${BASH_REMATCH[2]}; patch=${BASH_REMATCH[3]}
if (( major > 255 || minor > 255 || patch > 65535 )); then
    echo 'VERSION exceeds MSI version field limits.' >&2; exit 1
fi
printf '#define CR_VERSION_NUM %s,%s,%s,0\n#define CR_VERSION_STR "%s"\n#define CR_VERSION_WSTR L"%s"\n' "$major" "$minor" "$patch" "$version" "$version" > build/version.h
flags=(-std=c11 -O2 -Wall -Wextra -Werror -static-libgcc)
"$WINDRES" -I build -i installer/highrefresh.rc -O coff -o build/highrefresh-res.o
"$WINDRES" -I build -i installer/CursorRift.rc -O coff -o build/CursorRift-res.o
"$CC_WIN" "${flags[@]}" -shared src/highrefresh.c build/highrefresh-res.o -o build/highrefresh.dll -Wl,--kill-at -luser32
"$CC_WIN" "${flags[@]}" -I build -mwindows demo/halo.c build/CursorRift-res.o -o build/CursorRift.exe -luser32 -lgdi32 -lcomdlg32 -ladvapi32 -lm
file build/highrefresh.dll build/CursorRift.exe
for binary in build/highrefresh.dll build/CursorRift.exe; do
    "$OBJDUMP_WIN" -f "$binary" | grep -F 'file format pei-i386' >/dev/null || { echo "Not x86 PE: $binary" >&2; exit 1; }
done
"$OBJDUMP_WIN" -p build/highrefresh.dll > build/exports.txt
for name in HS_Start HS_Stop HS_Status HS_LastError HS_Skipped; do
    grep -Eq "[[:space:]]${name}$" build/exports.txt || { echo "Missing undecorated export: $name" >&2; exit 1; }
done
(cd build && sha256sum highrefresh.dll CursorRift.exe > SHA256SUMS.txt && cat SHA256SUMS.txt)
