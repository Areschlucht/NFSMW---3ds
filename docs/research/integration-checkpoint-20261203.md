# December 3 integration checkpoint

This continues the existing streamed development application. It is not a
completed opening-career release or a claim of whole-game equivalence.

Connected changes:

- Actual admitted performance shop purchases prepare complete source-derived
  physical profiles, admit a candidate body, persist the debit/recipe, then
  replace the active actor. Resume uses that saved recipe.
- Cold career resume initializes a missing camera before world streaming,
  preserving the car pose and existing source camera math.
- Starter physical keys bind to original cached Ginsu acceleration banks using
  actual EngineRacer RPM and throttle. Phone playback borrows a separate audio
  channel while music and engine retain their device ownership.
- Original midday sky geometry and textures now render in two camera-centered
  layers before the world. Four ordered material draws submit352triangles.

Validated source modules also include the original road walker and authored
sun/shadow direction. These remain independent modules: the walker still needs
original live racing road classification, and shadow direction still needs its
original geometry/terrain/render consumers. They are not active gameplay merely
because their numerical comparisons pass.

Build without diagnostic reset/trace macros:

```
bash tools/build_streamed_rockport.sh \
  TARGET=nfsmw-opening-integration-dec03 BUILD=build-opening-integration-dec03 \
  'EXTRA_CFLAGS=-DNFS_STREAMED_WORLD -ffp-contract=off'
```

Private asset staging remains `tools/stage_opening_runtime.py`; it includes the
installed performance bank, Ginsu packets and source sky conversions. It does
not package an executable, test Alias or player save. Original assets are not
Git inputs. The old November30 private ZIP is not this checkpoint's install.

The isolated Azahar shop fixture proved failed-save preservation, successful
$3100 Cobalt brakes purchase from$4000 cash, duplicate no-op and subsequent
driving. A cold restart admitted the upgraded Cobalt and displayed textured sky
above Rockport. Audio ASan/UBSan tests cover simultaneous speech/music/engine,
model changes and unavailable-device handling. The emulator currently reports
audio unavailable; audible output and physical hardware speed are unverified.

See the linked research documents for actual source comparison counts and
boundaries. Original opponent/police lifecycle and strategy integration,
complete beginning sound controllers, visual/customization purchases, complete
opening playthrough, directional shadow rendering, live weather and full-game
story remain unfinished. No release ZIP should be described as complete on the
strength of this checkpoint.
