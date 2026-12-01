#!/usr/bin/env bash
# Linux build entry point with persistent diagnostics.
set -uo pipefail
cd -- "$(dirname -- "$0")" || exit 1
mode=${1:-msi}
case "$mode" in
    portable|msi) ;;
    *) echo 'Usage: bash build-local.sh [portable|msi]' >&2; exit 2 ;;
esac
mkdir -p build-logs || exit 1
log="$PWD/build-logs/$mode.log"
(
    set -Eeuo pipefail
    trap 'rc=$?; printf "\nBUILD FAILED: exit %s, line %s, command: %s\n" "$rc" "$LINENO" "$BASH_COMMAND" >&2; exit "$rc"' ERR
    printf 'CursorRift build (%s)\nUTC: %s\nVersion: %s\n' "$mode" "$(date -u '+%Y-%m-%dT%H:%M:%SZ')" "$(cat VERSION)"
    printf 'Source directory: %s\nHost: %s\n' "$PWD" "$(uname -srm)"
    if [[ $(uname -s) != Linux ]]; then
        echo 'Use Arch Linux or Ubuntu/WSL to build.' >&2; exit 1
    fi
    compiler=${CC_WIN:-i686-w64-mingw32-gcc}
    tools=("$compiler" "${CC:-cc}" "${WINDRES:-i686-w64-mingw32-windres}" "${OBJDUMP_WIN:-i686-w64-mingw32-objdump}" file sha256sum grep)
    if [[ $mode == msi ]]; then tools+=(wixl msiinfo msiextract python3); fi
    missing=0
    printf '\n=== Toolchain preflight ===\n'
    for tool in "${tools[@]}"; do
        if path=$(command -v "$tool"); then printf 'OK: %s -> %s\n' "$tool" "$path"
        else printf 'MISSING: %s\n' "$tool" >&2; missing=1; fi
    done
    if (( missing )); then echo 'Install the missing dependencies using README.md.' >&2; exit 1; fi
    "$compiler" --version
    "$compiler" -dumpmachine
    export CR_BUILD_TRACE=1
    if [[ $mode == msi ]]; then bash build-msi.sh
    else bash test.sh; bash build.sh; fi
    printf '\nBUILD SUCCESS (%s). Output: %s/build/\n' "$mode" "$PWD"
) 2>&1 | tee "$log"
status=("${PIPESTATUS[@]}")
rc=${status[0]}
if (( status[1] != 0 && rc == 0 )); then rc=${status[1]}; fi
if ! printf '\nBuild exit code: %s (log writer: %s)\nLog: %s\n' "$rc" "${status[1]}" "$log" | tee -a "$log"; then
    if (( rc == 0 )); then rc=1; fi
fi
if (( rc != 0 )); then echo 'FAILED. Do not use old build artifacts.' >&2; fi
exit "$rc"
