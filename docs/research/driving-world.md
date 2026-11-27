# Owning original static-world driving provider

`mw_driving_world` owns the full source grid and surface catalog, original BND
primitive/ground geometry, source instance list and two transactional cache
banks. Each tick preserves the committed cache, WWorldPos, plane and event
queue until all numerical body/wheel/chassis phases succeed. Source ordering
includes grid admission, barrier insertion, compound sphere-prepend/box-append
order, swept sphere admission, wall callbacks, full2D ground response, drag and
sleep. Sleeping states instead perform the original global WWorldPos update.

The material catalog NDS1 carries separate wheel grip, WORLD_FRICTION and
GROUND_FRICTION for47 source collections. Its source hashes and record CRC
must match. Neither world solver substitutes wheel grip for source friction.

Source bootstrap uses actual global rigorous height, followed by four wheel
queries sharing a WWorldPos initialized with the physical half-height. No
visual road query, flattened fallback or art bbox determines ground pose.
A private1500-tick source-world trajectory completed with1487grounded ticks,
56.4044255m travel,24wall contacts and13events; ASan/UBSan produced the same
result. This test records queued events without game listeners. The app
harness additionally applies the original suspension listener at queue-drain
time and consequently follows a different valid trajectory.

Static source category2 OBB candidates, registered dynamic objects, emulated
bodies and unsupported3D collision branches reject explicitly. The current
provider is an actual source normal-player/static-world domain; it does not
claim dynamic pairs, breakable objects or complete original-game parity.

## Source-ID lookup ownership

Each activation builds a persistent sorted source-ID to original candidate
index table. Only indexes are sorted; the actual candidate snapshot and WGrid
traversal retain their exact order. Duplicate IDs resolve to the first original
candidate, including when that candidate is excluded or has no loaded asset.
Collider-cache admission and all global point/rigorous height lookups share
this immutable activation index. Queries still use the two-pass source
traversal for atomic capacity failure, with a2KiB seen bitmap rather than a
32KiB stack array. No allocation occurs in a query or simulation tick.

This removes repeated linear scans across every active CI for every grid ID.
It does not change activation, source cache hysteresis, distance tests,
triangle admission, NIS retry behavior or rendering budgets.
