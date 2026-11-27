#!/usr/bin/env bash
set -euo pipefail
if [[ $# -ne 3 ]]; then echo "Usage: $0 opening-nis.nni actors.nna actions.nac" >&2; exit 2; fi
project_dir="$(cd -- "$(dirname -- "$0")/.." && pwd)"
test_binary="$(mktemp "${TMPDIR:-/tmp}/nfsmw-nis-consumer.XXXXXXXX")"
trap 'rm -f -- "$test_binary"' EXIT
modules=(mw_nis_vehicle_consumer mw_original_rigid_body mw_vehicle_initialization
 mw_gekko_math mw_ai_adaptive_pid mw_original_player_input mw_physics_contact
 mw_nis mw_nis_director mw_nis_actor mw_nis_actions mw_nis_pose)
sources=("$project_dir/source_rockport/mw_opening_cinema.c")
for module in "${modules[@]}"; do sources+=("$project_dir/source_bmw/$module.c"); done
"${CC:-cc}" -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic -ffp-contract=off \
 -ffunction-sections -fdata-sections -Wl,--gc-sections \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie \
 -I"$project_dir/include" "$project_dir/tests/test_nis_vehicle_consumer.c" \
 "${sources[@]}" -lm -o "$test_binary"
"$test_binary" "$@"
