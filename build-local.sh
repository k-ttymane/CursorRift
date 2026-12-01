#!/usr/bin/env bash
# Shared diagnostic entry point. The Windows CMD launcher captures all output.
set -Eeuo pipefail
cd -- "$(dirname -- "$0")"
mode=${1:-msi}
case "$mode" in
    portable|msi) ;;
    *) echo "Usage: bash build-local.sh [portable|msi]" >&2; exit 2 ;;
esac
trap 'rc=$?; printf "\nBUILD FAILED: exit %s, line %s, command: %s\n" "$rc" "$LINENO" "$BASH_COMMAND" >&2; exit "$rc"' ERR
printf 'CursorRift build (%s)\nUTC: %s\nVersion: %s\n' "$mode" "$(date -u '+%Y-%m-%dT%H:%M:%SZ')" "$(cat VERSION)"
printf 'Source directory: %s\nHost: %s\n' "$PWD" "$(uname -srm)"
case $(uname -s) in
    MINGW*|MSYS*|UCRT*|CLANG*)
        # No dependence on PowerShell or user shell startup files.
        export MSYSTEM=UCRT64
        export PATH="/ucrt64/bin:/usr/bin:/mingw32/bin:$PATH"
        compiler=${CC_WIN:-/mingw32/bin/gcc.exe}
        hostcc=${CC:-/mingw32/bin/gcc.exe}
        windres=${WINDRES:-/mingw32/bin/windres.exe}
        objdump=${OBJDUMP_WIN:-/mingw32/bin/objdump.exe}
        ;;
    *)
        compiler=${CC_WIN:-i686-w64-mingw32-gcc}
        hostcc=${CC:-cc}
        windres=${WINDRES:-i686-w64-mingw32-windres}
        objdump=${OBJDUMP_WIN:-i686-w64-mingw32-objdump}
        ;;
esac
printf '\n=== Toolchain preflight ===\n'
tools=("$compiler" "$hostcc" "$windres" "$objdump" file sha256sum grep)
if [[ $mode == msi ]]; then tools+=(wixl msiinfo msiextract python3); fi
missing=0
for tool in "${tools[@]}"; do
    if path=$(command -v "$tool"); then
        printf 'OK: %s -> %s\n' "$tool" "$path"
    else
        printf 'MISSING: %s\n' "$tool" >&2
        missing=1
    fi
done
if (( missing )); then
    echo 'Install the missing dependencies using README.md, then retry.' >&2
    exit 1
fi
"$compiler" --version
"$compiler" -dumpmachine
if [[ $mode == msi ]]; then python3 --version; fi
# Trace commands in child build scripts to make failures diagnosable.
export CR_BUILD_TRACE=1
if [[ $mode == msi ]]; then
    printf '\n=== Tests, compilation and MSI packaging ===\n'
    bash build-msi.sh
else
    printf '\n=== Portable tests ===\n'
    bash test.sh
    printf '\n=== Windows compilation ===\n'
    bash build.sh
fi
printf '\nBUILD SUCCESS (%s). Output: %s/build/\n' "$mode" "$PWD"
