#!/usr/bin/env bash
# Host checks for the app modules. No private inputs needed.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
build_test() {
    local name=$1
    shift
    "${CC:-cc}" -std=c11 -O1 -Wall -Wextra -Wno-unused-parameter -Werror \
        -fsanitize=address,undefined -no-pie -Iinclude "tests/test_$name.c" "$@" -lm -o "$tmp/$name"
    mkdir "$tmp/$name-data"
    "$tmp/$name" "$tmp/$name-data"
    echo "$name passed"
}
build_test rockport_options source_rockport/rockport_options.c
build_test rockport_controls
build_test rockport_widescreen
build_test rockport_hood -lm
build_test rockport_lamps
build_test rockport_detail
build_test score_intensity
build_test impact_levels
build_test ambience
build_test rockport_audio -Itests/game_audio_mock source_rockport/rockport_audio.c
build_test rockport_bottom -Itests/bottom_mock source_rockport/rockport_bottom.c
build_test rockport_stream -Itests/world_streaming_mock source_rockport/rockport_stream.c
build_test rockport_save source_rockport/rockport_save.c source_bmw/mw_alias{,_files}.c -Wl,--wrap=fwrite
build_test race_timing_ui source_bmw/mw_{ui,menu_icons,menu_layout}.c
