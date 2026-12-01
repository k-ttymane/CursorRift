#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
mkdir -p build
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined tests/deadline_test.c -o build/deadline-test
./build/deadline-test
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined tests/geometry_test.c -o build/geometry-test
./build/geometry-test
