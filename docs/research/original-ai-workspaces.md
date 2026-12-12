# Caller-owned original AI workspaces

Main simulation must use the workspace entries for road update, seek and path
spot conversion. The older convenience entries retain stack storage and are
intended for host/offline callers. This distinction prevents more than16KB of
nested owner/seek trial storage before road search and physics callees.

Each family reports `*_workspace_bytes()` and `*_workspace_alignment()`.
Allocate a suitably aligned block once at actor startup, retain it at a stable
address, and pass its pointer/byte count to the corresponding `*_work` entry.
`malloc` storage has the required ordinary alignment; callers using a custom
arena must honor the reported alignment explicitly. No initialization is needed.
Separate simultaneous actors/threads need separate blocks. Storage must not
alias committed state, input, output or another active workspace.

The API families are:

| Family | Workspace entry |
| --- | --- |
| `mw_original_ai_navigation` | `mw_original_ai_navigation_seek_world_work` |
| `mw_original_ai_path` | `mw_original_ai_path_spot_init_work`, `mw_original_ai_path_spot_target_work` |
| `mw_original_ai_roads` | `mw_original_ai_roads_update_work` |
| `mw_original_ai_roads_seek` | `mw_original_ai_roads_seek_work` |

The composed roads/seek block includes its navigation and path trial storage;
its caller does not allocate those again. Its internal road update mutates only
the already staged outer owner, avoiding a second complete owner copy. Failed
execution publishes no owner/cache/RNG state. Standalone road update still
owns its own trial to preserve the same atomic public behavior. Target-aware
path initialization reuses one nav/cookie trial instead of keeping a second
cookie copy in a nested function frame.

Source road-walker/grid acquisition has its own separately owned scratch.
Walker consumers should use the path workspace entries, and projection
consumers should use their own projection workspace entries; this module does
not edit or allocate those blocks.

## Measured stack and validation

The pinned devkitARM image compiled the source with ARMv6K hard-float,
`-O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -fstack-usage`.
Actual `.su` reports are private under
`/workspace/port-research/race-ai/ai-workspace-arm-dec02/`.

| ARM function | Own frame bytes |
| --- | ---: |
| `mw_original_ai_roads_seek_work` |136 |
| `mw_original_ai_navigation_seek_world_work` |96 |
| `mw_original_ai_roads_update_work` |40 |
| internal `roads_update_in_place` |376 |
| `mw_original_ai_path_spot_init_work` |32 |
| `mw_original_ai_path_spot_target_work` |152 |

These are individual frames, not an asserted whole application stack maximum.
Existing road constructor/clone/cookie numerical primitives retain their own
bounded frames. Main must include walker, projection, physics and source task
call depth when budgeting its thread stack. No FPS or hardware claim follows
from these compiler measurements.

The host ABI requires3056bytes for navigation,2552for path,7720for standalone
roads and10783for combined roads/seek. These are **host** figures: runtime
callers must query the platform-specific byte count rather than hardcode them.
ARM object query code reports3008bytes for navigation,2540for path,7672for
standalone roads and10679for composed roads/seek, with4-byte alignment. The
composed byte count includes worst-case alignment padding for its nested seek
block. Both figures are recorded to make platform differences explicit; the
public size/alignment queries remain the runtime allocation contract.

All source comparisons now execute the workspace entries:512entire original
UpdateRoads calls,512target path-spot initializations and32composed original
owner/seek calls match owner state, numeric geometry, cache, RNG and dispatch;
another512entire original seek/constructor/clone/advance calls match the actual
Rockport graph, including3755segment transitions. Private reports:
`ai-roads-owner-workspace-dec02.json` and `ai-navigation-workspace-dec02.json`
under `/workspace/port-research/race-ai`.

ASan/UBSan lifecycle fixtures pass with repeated workspace reuse, failed source
search/late clone rollback, cached RNG updates, and insufficient or misaligned
workspace rejection before owner callbacks. These rejections preserve committed
state, cache, RNG and output. Legacy entries remain exercised by the existing
navigation fixture.
