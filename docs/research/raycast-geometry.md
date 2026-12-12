# World ray geometry numerical verification

December 2: the unchanged original MakeSegSpaceMatrix80307E0C and general
FindFaceInCInst802F0818/FindFaceInTriStrip802EFCB0 were compared with native
geometry on 1,024 actual static identity collision-instance queries. All
segment matrices, hit/miss decisions, selected triangle coordinates, material,
attributes and distance bits match (483 hits, zero mismatches).

The initial run had 42 distance mismatches. bVector3::Cross801917D0 fuses
`u.z*w.x - rounded(u.x*w.z)` for Y, and
`u.x*w.y - rounded(u.y*w.x)` for Z. The previous native normal helper negated
the reversed expressions. Algebraic equivalence did not preserve the original
rounding. The corrected helper is shared by terrain and ray queries.

Eighteen collision tests and the wheel-world regression passed after the fix.
Private before/after reports are driving-engine/raycast-geometry-dec02.json and
driving-engine/raycast-geometry-dec02-fixed.json under port-research.

This verifies the numerical geometry stage for static identity instances.
The ordered-list consumer and grid wrapper are now implemented for static
identity instances, with caller-owned scratch and atomic hit publication.
Mode2 barrier comparisons against unchanged original contact assembly pass
256 cases (136 hits), including ray reversal and strict vertical endpoints.
Host ASan/UBSan tests cover masks, nearest barriers, misses, malformed banks,
unsupported instances, source-order enforcement and unchanged output on errors.
The private barrier report is driving-engine/raycast-barriers-dec02.json;
the reproducible tool is tools/verify_world_raycast_barriers.py.

The complete original CheckHitWorld caller and original segment admission now
pass 1,024 actual static identity NWC queries: 402 hits, zero mismatches in
hit/miss, original contact kind, point xyz and normal xyz bits; barrier material
keys also match. Native triangle material is resolved extra metadata: the
original triangle caller leaves its contact material unset, so that field is
not claimed as byte-identical. Allocator/container ownership is preallocated
in the offline reference; original geometry and query stages execute unchanged.
Report: driving-engine/raycast-grid-dec02.json; reproducible tool:
tools/verify_world_raycast_grid.py. Mode1/2/3 are all covered with real source
coordinates and immutable static activation of the supplied collision banks.

This exposed two additional caller distinctions: world wall endpoints must be
rounded before computing the barrier normal; CheckHitWorld uses paired-single
bCross80193010 instead of scalar bVector3::Cross801917D0. Intersection output
uses separately rounded multiply/add801932E0, not a fused expression. All three
are now represented explicitly without changing the triangle query helper.

A further 256 queries covering outer masks0/1/4/0x40/0x80 pass with111hits
and zero mismatches (raycast-grid-masked-dec02.json). The original segment
WWorldPos creates a temporary manager with mask0/mode3 at80308AB8..80308AC8.
Consequently the outer mask filters CI admission and barriers, while its bits
are not applied to triangle attributes. A host regression covers this distinction.

Rotated/dynamic instances and live police visibility integration remain
unfinished. The new list query is not enabled in the player
build until that validation and service ownership are completed. This is
not a claim that the opening pursuit or whole-game AI is complete.
