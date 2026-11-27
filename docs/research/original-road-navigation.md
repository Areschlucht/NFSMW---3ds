# Original road navigation ownership

This module implements recovered WRoadNav logic for the existing game port.
It does not activate replacement NPC controls until the remaining original
current-road, behavior and occlusion owners are connected.

## Implemented source functions

| Original function | Address | Native API |
| --- | --- | --- |
| SetBoundPos | 80302910 | mw_original_road_set_bound |
| SetControlPos | 80302330 | mw_original_road_set_control |
| SnapToSelectableLane | 802FB9AC | mw_original_road_snap_lane |
| RebuildSplines | 802FD644 | mw_original_road_rebuild |
| EvaluateSplines | 802FD6CC | mw_original_road_evaluate |
| UpdateLaneChange | 803040F8 | mw_original_road_lane_change |
| GetNextOffset | 802FB258 | mw_original_road_next_offset |
| PrivateIncNavPosition | 802FDDD0 | mw_original_road_private_advance |
| UpdateCookieTrail | 802FD870 | mw_original_road_cookie_update |
| IncNavPosition | 802FDC90 | mw_original_road_advance |

Direction and Path navigation use actual source topology, directional connector
chains, source route filters, path-segment ownership, the original random state,
original lane selection and physical bounds. GetNextOffset preserves its
20-segment scoring, compressed length budget, shortcut decision masks, strict
score comparison and U-turn outputs. Traffic's distinct GetNextTraffic is not
substituted by this implementation; the public advance API rejects that owner.

Private advancement retains original chord-based parameter increments, endpoint
transitions, ongoing lane changes, continuous endpoint carryover and spline
rebuild/evaluation order. SetControlPos uses the original compressed handle
scale and .01 metre minimum chord. This is not distance stepping on a fitted
polyline or on the MWT exporter's approximate length.

Cookie ownership retains the source 32-slot ring, navigation index, current
cookie, source forward/left/right coordinates, distances, curvature, quantized
parameter and packed segment/node. Clear-on-reversal and overflow behavior
retain the original ordering. Original NavCookie.Padding44 comes from
uninitialized stack storage and has no semantic consumer; the port zeroes it
and reference comparisons exclude it. Other cookie fields and ring contents
are compared exactly. A newly admitted empty source trail has count 0, cursor -1;
`present` records actual source trail allocation, rather than a fabricated
empty callback.

The outer source IncNavPosition second float argument controls cookie spacing:
positive values are scaled by1/26 and clamped to[1,3]; otherwise spacing3 is
used. Positive advances with an active trail are split at spacing*1.1 and
followed by the actual cookie update. This argument is not elapsed render time.

## Actual source assets

`tools/build_original_road_nav.py` exports NRN1 from the supplied original
L2RA.BUN. It retains all original raw RNnd32,RNsg22,RNpf64 and RNrd8 arrays,
including source RNrd road/shortcut records omitted from MWT1. The reader
borrows validated file storage and adds no fitted width, curve length, route
flags or road connectivity. Original negative profile indices use the audited
zero invalid-profile record. It validates byte ranges, CRC, node/profile/road
references and reciprocal adjacency before publishing pointers.

The available source contains 4385 nodes, 6538 segments, 710 profiles and 1308
roads. 691 distinct profiles are referenced by the bound/lane tests. The raw
static graph has no shortcut flag0x80 segments: runtime race-route graph flag
updates remain original owner work, not a reason to invent static flags.

Private exported artifact:
`/workspace/port-research/race-ai/original-road-network.nrn` (340192 bytes),
SHA256 4d0b13865720643892e1a1c65f7d198cc37c72155b85d6eec4cbb56ae03e91dc.
Original game bytes remain outside the repository.

## Verification

All references execute the SHA-pinned original executable unchanged, retaining
its original calls and branches. Original reciprocal-square-root estimates use
the existing independent Dolphin reference. The existing emulator model's
floating-point exception/subnormal limitations still apply.

- 6538 complete SetBoundPos pairs and6538 SetControlPos pairs match all bits.
- 6538 complete SnapToSelectableLane calls match output bits.
- 6538 complete rebuild/evaluate/lane-change calls match all state bits.
- 6538 complete GetNextOffset calls match lane output, segment/node choice,
 continuity, nav-type changes and shared RNG state, including 267 U-turns.
- 6538 complete PrivateIncNavPosition calls match all represented geometry and
 owner state, covering 17340 segment transitions, 3269 active lane changes,
934 zero-direction and960 negative-distance cases.
- 4096 complete UpdateCookieTrail calls match semantic state, including 2759
 insertions, 35 clears and 2473 full-ring continuation checks.
- The complete coupled IncNavPosition 128-case smoke passes with 70 source
 segment transitions. Expanded 4096-case verification is running separately.

Reports live in `/workspace/port-research/race-ai/road-nav-*-verification.json`.
The ASan/UBSan regression checks ring overflow, retained current-cookie state,
reversal clearing and transactional rejection. The actual NRN1 reader also
passes with all original arrays and rejects corrupted CRC without publishing
partial output.

## Remaining activation dependencies

AIVehicle.UpdateRoads80021A28 still needs its complete current-road/walker and
FindClosestSegmentInd ownership. AIActionRace.UpdateNavPos8001A188 requires
actual body projection and UpdateOccludedPosition802FF654. Occlusion includes
original avoidable collection, cookie hole punching and selected clear path;
it must not be replaced by an empty callback.

Normal race shortcut attributes also require GRaceParameters.GetShortcut's
actual event marker: event key0x7B6D296E indexes the marker identity, then marker
keys0x4EFB950A/0x16FABA11 supply the threshold endpoints. The racer shortcut
skill is original clamp01(fBaseSkill+fGlueOutput), not a substitute difficulty
value. Explicit attribute-provider inputs do not establish their game-world
production. The reference graph has no shortcut-flagged branches, so its full
route test does not claim shortcut-attribute branch coverage.

After these owners exist, the completed source OnDriving controller and this
navigation can feed real IInput controls into the shared batch body simulation.
The current native route controller must not be relabeled as that source owner.
