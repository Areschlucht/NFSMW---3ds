#!/usr/bin/env bash
# Genuine private music NAG, Ginsu directory and original SMS10 speech NVS.
set -euo pipefail
if [[ $# -lt 3 ]]; then
 echo 'Usage: test_beginning_audio.sh music.nag ginsu-directory cellcall10.nvs [radio.nag ...]' >&2
 exit 2
fi
cd -- "$(dirname -- "$0")/.."
beginning_audio_binary="$(mktemp /tmp/nfsmw-beginning-audio.XXXXXXXX)"
trap 'rm -f -- "$beginning_audio_binary"' EXIT
"${CC:-cc}" -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic -ffp-contract=off \
 -DMW_MOVIE_NO_JPEG -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie \
 -Iinclude -Itests/game_audio_mock tests/test_beginning_audio.c tests/game_audio_mock/3ds.c \
 source_bmw/mw_audio_stream.c source_bmw/mw_movie.c source_bmw/mw_story_speech.c \
 source_rockport/mw_movie_audio.c source_rockport/mw_story_audio.c source_rockport/mw_game_audio.c \
 source_rockport/mw_beginning_audio.c source_bmw/mw_ginsu_audio.c source_bmw/mw_ginsu_bindings.c source_bmw/mw_ginsu.c \
 -lm -pthread -o "$beginning_audio_binary"
"$beginning_audio_binary" "$@"
