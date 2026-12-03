# Original treatment in the current streamed application

The default `tools/build_streamed_rockport.sh` build now enables
`NFS_ORIGINAL_VISUAL_GPU` and `NFS_ORIGINAL_AMBIENT_SHADOW`. This extends the
existing development application, career, source driving owner and world;
it is not a replacement demonstration. The previous optional RGB tint stays
disabled. There is no player toggle for the original treatment.

## Frame ownership

Drive and rendered NIS frames go to a private 256x512 RGBA8 VRAM texture with
the existing 240x400 viewport. The GPU treatment filters its intensity copy,
performs the source response lookups, and composites onto the linked display
target in the same frame. The runtime apply call does no CPU readback,
per-frame texture upload, heap allocation or file access. The bottom LCD
retains its opaque full-frame HUD; fragment lighting and all combiners are
reset before Citro2D renders it.

The admitted profile is the actual direct default look (source state2,
time-of-day0). Source weather-region blending, automatic profile transitions
and frontend treatment are not connected by this change. Movies retain their
own playback path. The current car material renderer is still incomplete;
postprocessing cannot supply missing car reflection/material inputs.

`mw_visual_reference` loads the private NVL data and derives the source
responses once. Its CPU capture modes are diagnostics. They complete and
fence an unlinked scene frame before reading it; Citro3D's transfer function
queues work when called inside an active frame, despite its name. These
modes are substantially slower and are not the default build.

## Player ambient shadow

The bridge uses the real current source driving view and borrowed committed
terrain, resetting on source respawn and model changes. It draws before the
visible player mesh. An unsupported model disables this shadow without
preventing car selection or retaining another car's bounds. Currently the
five starter-scene bounds are admitted; NPC/NIS shadow owners and the
separate original projected silhouette remain unfinished. See
`player-ambient-shadow-renderer.md` for exact producer/asset limitations.

The source-view frontend now also invokes the original gameflow3 ambient
branch with the actual garage car placement and camera. Both paths apply
the recovered strip-color/TEV conversion, GEQUAL reversed depth and the
original camera-centred sorting bias. Actual shadow on/off pixel comparisons
now verify a visible footprint in the retained free-roam and main-menu views;
strip submission alone had failed to establish that in the first integration.

## Verification

The actual current application compiled against the pinned ARM SDK and ran
in the existing isolated Azahar session. The source world and both LCDs
rendered with the GPU-only treatment. In the retained stationary free-roam
view, the trace reported frame1, blocked0, 366 world instances, 962 draw
runs and 37134 triangles. The ambient shadow bridge admitted COBALTSS against
real terrain, publishing strip mask7, 18 producer queries and RGBA18808080.
Respawn returned to a valid source frame and admitted shadow state.

The same emulator view returned to approximately25–26FPS after replacing
the diagnostic CPU bridge (approximately9FPS). These are emulator observations,
not Old/New3DS performance measurements. Shader probes and source comparisons
are documented separately in `pica-dependent-visual-lookup.md`; the GPU port
has small precision differences and is not a pixel-perfect GameCube claim.

Private source assets, captures, emulator saves, executable builds and
generated source comparison fixtures are excluded from Git. A complete
gameplay/release acceptance pass is not implied by this rendering checkpoint.
