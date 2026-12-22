#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
python3 tools/build_impact_audio.py "$1" "$2" "$tmp/impacts.nip"
cp "$tmp/impacts.nip" "$tmp/damaged"
printf '\x00' | dd of="$tmp/damaged" bs=1 seek=14 conv=notrunc status=none
"${CC:-cc}" -std=c11 -O1 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -no-pie \
 -Iinclude -Itests/game_audio_mock tests/test_impact_audio.c tests/game_audio_mock/3ds.c \
 source_rockport/mw_impact_audio.c -lm -pthread -o "$tmp/test"
"$tmp/test" "$tmp/impacts.nip" "$tmp/damaged" "${@:3}"
