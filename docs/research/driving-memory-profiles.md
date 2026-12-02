# Complete source profile admission from memory

`MwDrivingAppConfig.vehicle_profile` optionally supplies one complete
`MwDrivingAppProfile`: runtime, wheel, mechanical, rigid-body and chassis-owner
byte views. All views are borrowed only during `mw_driving_app_open`; numerical
tables, rigid-body specification and owner state are copied into the admitted
app. Later ticks retain none of the supplied profile pointers.

This uses the ordinary source loaders and the actual staged collision binding.
It checks physical/body/owner identities, byte-identical embedded wheel and
mechanical sidecars, the original model's BND shape and runtime half-extents.
Missing or inconsistent sidecars reject admission. The original BND is loaded
and retained by the backend until close, with the same ownership as the file
profile path. Grid, surfaces, placement and complete static-world admission are
unchanged. Passing bytes does not skip world or source owner construction.

The source-app fixture has a `--memory-profile` mode. It rejects a truncated
wheel sidecar, admits the complete profile, immediately frees all five source
buffers and then runs the same real-world 1,560-tick simulation, collision,
respawn rejection and once-only sabotage/engine-blown checks. The ASan/UBSan run
passes and its reported numerical/contact outputs equal the ordinary file
profile run. Private reports are under
`/workspace/port-research/parts-shop/assembled-app-dec02`.

The performance-bank fixture separately admits ten generated starter recipes
through this path and runs 15,600 source-world ticks under sanitizers. The
installed bank documentation records its original graph/byte comparisons.

The caller still owns the purchase transaction: prepare a complete profile,
admit its source body/world, save cash and the installed recipe together, then
publish the admitted candidate. Profile admission alone does not spend money
or claim original whole-game driving/trajectory parity.
