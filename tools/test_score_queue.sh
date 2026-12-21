#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
binary=$(mktemp)
trap 'rm -f -- "$binary"' EXIT
"${CC:-cc}" -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic \
    -DMW_MOVIE_NO_JPEG -fsanitize=address,undefined -no-pie \
    -Iinclude -Itests/game_audio_mock tests/test_score_queue.c tests/game_audio_mock/3ds.c \
    source_bmw/mw_audio_stream.c source_bmw/mw_movie.c source_rockport/mw_movie_audio.c \
    source_rockport/mw_game_audio.c -Wl,--wrap=ndspChnWaveBufAdd -lm -pthread -o "$binary"
"$binary" "${1:?Supply the converted interactive music directory}"
