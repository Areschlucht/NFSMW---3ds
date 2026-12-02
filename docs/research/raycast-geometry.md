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
The complete CheckHitWorld ordered-list consumer, barriers, rotated/dynamic
instances and live police visibility integration remain unfinished. This is
not a claim that the opening pursuit or whole-game AI is complete.
