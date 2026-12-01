#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
mkdir -p build
case $(uname -s) in
    MINGW*|MSYS*|UCRT*|CLANG*)
        export PATH="/mingw32/bin:$PATH"
        compiler=${CC:-/mingw32/bin/gcc.exe}
        suffix=.exe
        sanitizer=() # Run native PE tests; Linux runs UBSan by default.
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
