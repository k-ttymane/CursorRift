#!/usr/bin/env bash
set -euo pipefail
if [[ ${CR_BUILD_TRACE:-0} == 1 ]]; then set -x; fi
cd -- "$(dirname -- "$0")"
mkdir -p build
compiler=${CC:-cc}
suffix=
sanitizer=(-fsanitize=undefined)
for name in deadline geometry effects settings; do
    "$compiler" -std=c11 -O2 -Wall -Wextra -Werror "${sanitizer[@]}" "tests/${name}_test.c" -lm -o "build/${name}-test${suffix}"
    "./build/${name}-test${suffix}"
done
