#!/usr/bin/env bash
# Requires the staged private runtime, Pillow, makerom and bannertool on PATH.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${NFSMW_RSF:?Set NFSMW_RSF to the Anemone3DS meta/app.rsf template}"
research=${NFSMW_RESEARCH:-../port-research}
bash tools/build_streamed_rockport.sh TARGET=nfsmw-cia BUILD=build-rockport-cia 'EXTRA_CFLAGS=-DNFS_ROMFS -DNFS_STREAMED_WORLD -DNFS_ORIGINAL_VISUAL_GPU -DNFS_ORIGINAL_AMBIENT_SHADOW -DNFS_ORIGINAL_PROJECTED_SHADOW -ffp-contract=off'
python3 tools/package_rockport_cia.py \
    --opendsp "${NFSMW_OPENDSP:-../toolchains/opendsp-v1.3.1}" --assets dist/career-integration-install/3ds/nfsmw-rockport \
    --elf nfsmw-cia.elf --rsf "$NFSMW_RSF" \
    --logo "$research/ui-dual-screen/original-art/MW_LOGO-on-dark.png" \
    --audio "$research/game-audio/decoded/50ab2229_001.wav" \
    --output "${NFSMW_OUTPUT:-dist/NFSMW-dev.cia}"
