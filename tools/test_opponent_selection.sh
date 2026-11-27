#!/usr/bin/env bash
set -euo pipefail
if [[ $# -ne 5 ]]; then
  echo "Usage: $0 opponent-performance.nrs opponents.nro events.nre road-network.mwt pursuit.npp" >&2
  exit 2
fi
project_dir="$(cd -- "$(dirname -- "$0")/.." && pwd)"
test_binary="$(mktemp "${TMPDIR:-/tmp}/nfsmw-opponent-selection.XXXXXXXX")"
trap 'rm -f -- "$test_binary"' EXIT
modules=(mw_opponent_selection mw_opening_actors mw_race_ai mw_pursuit mw_traffic
 mw_event_catalog mw_race_progress mw_playable_race mw_race_countdown
 mw_race_knockout mw_race_session mw_alias mw_story_tutorial driving_controller)
sources=()
for module in "${modules[@]}"; do sources+=("$project_dir/source_bmw/$module.c"); done
"${CC:-cc}" -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic -ffp-contract=off \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie \
 -I"$project_dir/include" "$project_dir/tests/test_opponent_selection.c" \
 "${sources[@]}" -lm -o "$test_binary"
"$test_binary" "$@"
