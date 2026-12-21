#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
binary=$(mktemp)
trap 'rm -f -- "$binary"' EXIT
"${CC:-cc}" -std=c11 -O1 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -no-pie \
    -Iinclude tests/test_engine_mix.c source_bmw/mw_ginsu{,_audio,_bindings}.c -lm -o "$binary"
"$binary" "${1:?Supply the ginsu directory}"
