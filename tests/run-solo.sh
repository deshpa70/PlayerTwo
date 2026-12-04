#!/bin/sh
set -eu

cd "$(dirname "$0")/.."
test_dir=$(mktemp -d)
trap 'if [ -f "$test_dir/solo-console" ]; then unlink "$test_dir/solo-console"; fi; rmdir "$test_dir"' EXIT

"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -Itests/stubs -Icommon \
    tests/solo_console.c -lm -o "$test_dir/solo-console"
"$test_dir/solo-console"
