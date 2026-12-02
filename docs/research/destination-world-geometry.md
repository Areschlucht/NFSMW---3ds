# Original destination world geometry

Original 3D signs are now exported privately by
`tools/build_destination_world_geometry.py`, rather than representing them
with the mini-map glyphs or replacement billboards.

The original `GIcon.kEffectInfo` table at8041D3DC has17records of three
big-endian words: type, geometry hash and particle effect hash. Spawn801B529C
indexes that table, calls CreateGeometry801B56BC for word+4, and
CreateParticleEffect801B5598 for word+8. The geometry consumer calls
802E2804. Relevant original meshes are in GLOBAL-INGAMEA.BUN; their shared
OBJ_CHECKPOINT_SCROLL texture443BAC6F is in GLOBAL-GLOBALB.BUN.

| Kind | Original GIcon type | Geometry hash | Original name |
| --- | ---: | --- | --- |
| Sprint | 1 | 9E535570 | CHECKPOINT_GEOMETRY_SPRINT_00 |
| Circuit | 2 | 3A583CA3 | CHECKPOINT_GEOMETRY_CIRCUIT_00 |
| Safehouse | 8 | 9E3223D3 | CHECKPOINT_GEOMETRY_SAFEHOUSE_00 |
| Car lot | 9 | 85C25E95 | CHECKPOINT_GEOMETRY_CARLOT_00 |
| Parts shop | 10 | 868C2E14 | CHECKPOINT_GEOMETRY_CHOPSHOP_00 |

Each of these meshes has64original submitted triangles. The full export has
12source meshes/864triangles,17binding records and12native textures. All
98,304native GPU texture bytes were independently compared with pinned tex3ds
output. Original triangle positions, colors and UVs are retained. Native flat
normals are reconstructed; source world meshes do not provide normal streams.

Private output is
`/workspace/port-research/free-roam-destinations/world-geometry-v2/`.
Each ICON_nn folder has platform.nfm, marker.origin, scene.json and textures.
NFM positions are reversibly centered/normalized; NVO1 restores the exact
original bounding center and extent with CRC binding. The ordinary signs are
less than6source units in half extent and fit the existing origin loader.
The stager copies runtime files to destination-markers/ICON_nn/ and excludes
source PNG/JSON files. The source binding table and detailed provenance remain
in private bindings.json.

## Placement evidence and limits

GIcon ctor801B513C takes its f1 argument as degrees, converts to a uint16 turn
at+1C, and stores the supplied position at+10. GTrigger ctor initializes f31
to the source zero at8019AD10 and passes it to menu GIcon allocation; race
allocation explicitly loads the same zero at8019AFF8. GIcon.SetPosition801B5758
constructs an identity matrix, applies that yaw at801B57B8, and copies original
position at801B57D8..801B57E4. No replacement scale or vertical lift is needed:
source sign mesh geometry already spans approximately0.207..1.797above its
position. Native coordinate conversion is source(X,Y,Z) to viewer(X,Z,-Y).
Source mesh header matrices are not additionally applied by this export.

This establishes static original signs, not full original FX. The particle
emitter group bindings are retained, but particle simulation/glow and the
OBJ_CHECKPOINT_SCROLL material animation have not been ported here. Original
trigger actor/body overlap and interaction acceptance are separate from sign
rendering and are not established by this export. The source radius must not
be arbitrarily expanded to cover a player-body ejection near a wall.
