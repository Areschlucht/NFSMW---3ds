#!/usr/bin/env bash
# Arguments are private directories containing staged assets, score, radio,
# driving loops and the USA archive. Only symlinks are staged for large clips.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
base="$tmp/sdmc:/3ds/nfsmw-rockport"
mkdir -p "$base"/{music,audio,speech}
ln -s "$(realpath "$1")"/music/mw_music_*.nag "$(realpath "$2")"/mw_mus_*.nag "$base/music/"
ln -s "$(realpath "$1")"/audio/{ginsu,ui_*.nag} "$(realpath "$4")"/*.nag "$base/audio/"
ln -s "$(realpath "$1")"/speech/cellcall10.nvs "$base/speech/"
if [[ -n "${6:-}" ]]; then
    ln -s "$(realpath "$6")" "$base/audio/shifts"
    export TEST_SHIFTS=1
fi
ln -s "$(realpath "$3")" "$base/speech/radio"
PYTHONPATH=tools python3 - "$5" "$base" <<'PY'
from package_rockport_cia import stage_ambience
from pathlib import Path
import sys
stage_ambience(*map(Path,sys.argv[1:]))
PY
cc -std=c11 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -no-pie -Iinclude tests/test_ambience.c -o "$tmp/zones"
"$tmp/zones" private "$base/audio/ambience.map"
cc -std=c11 -O1 -Wall -Wextra -Werror -ffp-contract=off -DMW_MOVIE_NO_JPEG \
 -fsanitize=address,undefined -no-pie -Iinclude -Itests/game_audio_mock \
 tests/test_rockport_audio_live.c tests/game_audio_mock/3ds.c \
 source_bmw/mw_{audio_stream,movie,story_speech,ginsu_audio,ginsu_bindings,ginsu}.c \
 source_rockport/{rockport_audio,mw_movie_audio,mw_story_audio,mw_game_audio,mw_beginning_audio,mw_impact_audio}.c \
 -lm -pthread -o "$tmp/live"
(cd "$tmp" && ./live)
