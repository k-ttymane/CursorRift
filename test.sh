#!/usr/bin/env bash
set -euo pipefail
if [[ ${CR_BUILD_TRACE:-0} == 1 ]]; then set -x; fi
cd -- "$(dirname -- "$0")"
mkdir -p build
case $(uname -s) in
    MINGW*|MSYS*|UCRT*|CLANG*)
        export PATH="/ucrt64/bin:/usr/bin:/mingw32/bin:$PATH"
        compiler=${CC:-/mingw32/bin/gcc.exe}
        suffix=.exe
        sanitizer=(-static-libgcc) # Run native PE tests; Linux runs UBSan by default.
        ;;
    *)
        compiler=${CC:-cc}
        suffix=
        sanitizer=(-fsanitize=undefined)
        ;;
esac
for name in deadline geometry effects; do
    "$compiler" -std=c11 -O2 -Wall -Wextra -Werror "${sanitizer[@]}" "tests/${name}_test.c" -lm -o "build/${name}-test${suffix}"
    "./build/${name}-test${suffix}"
done
