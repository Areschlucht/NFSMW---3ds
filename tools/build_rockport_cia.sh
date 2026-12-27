#!/usr/bin/env bash
# Requires the staged private runtime, Pillow, makerom and bannertool on PATH.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${NFSMW_RSF:?Set NFSMW_RSF to the Anemone3DS meta/app.rsf template}"
research=${NFSMW_RESEARCH:-../port-research}
bash tools/build_streamed_rockport.sh TARGET=nfsmw-cia BUILD=build-rockport-cia 'EXTRA_CFLAGS=-DNFS_ROMFS -DNFS_STREAMED_WORLD -DNFS_ORIGINAL_VISUAL_GPU -DNFS_ORIGINAL_AMBIENT_SHADOW -DNFS_ORIGINAL_PROJECTED_SHADOW -ffp-contract=off'
if [[ -z "${NFSMW_INGAMEA:-}" ]]; then
    candidates=(../attachments/*/GLOBAL-INGAMEA.BUN)
    NFSMW_INGAMEA="${candidates[0]}"
fi
python3 tools/build_live_minimap.py "$research/remaining-game-files/ZZDATA1.BIN.part02.bin" \
    "$research/v018-decoded/GLOBAL-GLOBALB_VM_NGC.BUN" "$NFSMW_INGAMEA" "$research/pursuit-progress/owner.npo" dist/minimap.nmm
decoder=${NFSMW_VGMSTREAM:-../toolchains/vgmstream/build/cli/vgmstream-cli}
if [[ -n "${NFSMW_SCORE:-}" || -n "${NFSMW_SCORE_MANIFEST:-}" ]]; then
    score=(--score "${NFSMW_SCORE:?}" --score-manifest "${NFSMW_SCORE_MANIFEST:?}")
else
    # Without these four banks the first chase falls back to the driving playlist.
    score_tmp=$(mktemp -d)
    trap 'rm -rf -- "$score_tmp"' EXIT
    python3 tools/build_interactive_music.py --source "$research/full-music" \
        --output "$score_tmp/music" --decoder "$decoder" --manifest "$score_tmp/score.json"
    score=(--score "$score_tmp/music" --score-manifest "$score_tmp/score.json")
fi
if [[ -z "${NFSMW_INGAMEB_VM:-}" ]]; then
    candidates=(../attachments/*/GLOBAL-INGAMEB_VM_NGC.BUN)
    NFSMW_INGAMEB_VM="${candidates[0]}"
fi
globala=(../attachments/*/GLOBAL-GLOBALA.BUN)
attributes=(../attachments/*/ATTRIBUTES.BIN)
candidates=(../attachments/*/Speed.dol)
PYTHONPATH="${NFSMW_PYTHON_DEPS:-../toolchains/python-deps}:${PYTHONPATH:-}" python3 tools/package_rockport_cia.py \
    --shifts "${NFSMW_ATTRIBUTES:-${attributes[0]}}" "${NFSMW_DOL:-${candidates[0]}}" "$research/game-audio" \
    --lamp-sources "$research" --radio "${NFSMW_DOL:-${candidates[0]}}" "$research/opening-story-services" "$decoder" \
    --pursuit-hud "$NFSMW_INGAMEA" "${NFSMW_GLOBALA:-${globala[0]}}" --collision-bundle "$NFSMW_INGAMEB_VM" --driving-audio "$research/game-audio" "${score[@]}" --rev-archive "$research/original-archives/ZZDATA1.BIN" --minimap dist/minimap.nmm \
    --opendsp "${NFSMW_OPENDSP:-../toolchains/opendsp-v1.3.1}" --assets dist/career-integration-install/3ds/nfsmw-rockport \
    --elf nfsmw-cia.elf --rsf "$NFSMW_RSF" \
    --home-icon "${NFSMW_HOME_ICON:-$research/NFSMW_icon.png}" \
    --logo "$research/ui-dual-screen/original-art/MW_LOGO-on-dark.png" \
    --audio "$research/game-audio/decoded/50ab2229_001.wav" \
    --output "${NFSMW_OUTPUT:-dist/NFSMW-dev.cia}"
