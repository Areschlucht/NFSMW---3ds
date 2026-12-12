#!/usr/bin/env bash
set -euo pipefail
project_dir="$(cd -- "$(dirname -- "$0")/.." && pwd)"
exec env -u DOCKER_HOST -u DOCKER_CONTEXT -u DOCKER_TLS -u DOCKER_TLS_VERIFY -u DOCKER_CERT_PATH \
 docker --host=unix:///var/run/docker.sock run --rm --network none --user "$(id -u):$(id -g)" \
 --mount "type=bind,src=$project_dir,dst=/project" -w /project/tools/opaque_car_material_sdk_check \
 devkitpro/devkitarm@sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5 \
 make -j2 TARGET=opaque-car-material-sdk-check BUILD=build-sdk \
 'SOURCES=source ../../source_rockport' 'INCLUDES=../../include' \
 'CFILES=sdk_check.c mw_opaque_car_material_render.c' 'PICAFILES=opaque_car_material.v.pica' \
 'LIBS=-lcitro3d -lctru -lm' NO_SMDH=1 "$@"
