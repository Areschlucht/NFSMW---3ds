# Original body/world and collider cache work

These helpers belong to the existing port. They do not activate a separate demo
or replace the devbuild's controller until its complete world provider exists.

`mw_body_world` preserves original begin-frame flags, clears consumed forces only
after integration, and seeds gravity for the next interval. Its static-wall helper
runs the source penetration correction, player collision modifier, 16-pass
response, and numerical collision event. Event identities are portable keys;
actual event dispatch remains the caller's responsibility.

The original `GetLocalVector` event-arm calculation uses a fused Y product added
to the rounded X product, then a fused Z product. The source Dot leaf rounds the
X and Y products separately. Reusing Dot produced 128 event-only mismatches in
4,096 cases despite matching body velocities. The event path now preserves the
transform's arithmetic order. The complete 4,096-case rerun passes with zero
mismatches, including all 2,058 emitted collision events.

`mw_world_cache` exposes actual NWC instances, the original L2RA static WGrid,
source cache admission/order, barrier distance ordering, and collider region
refresh policy. Original grid/admission comparison: 100 cases, 7,531 loaded CIs,
1,907 admissions, zero mismatches. Dynamic grid insertion is not represented.

`tools/vehicle_collider_cache_reference.py` executes unchanged original
Refresh/GetUpdateMask/InRegion/CalcNewRegion and GetBarrierList routines against
private input files. Cache mutation/fill and preallocated storage are explicit
boundaries. Barrier fixtures use ordered subsets of actual source identity-basis
CIs. The original barrier packet's two unused padding bytes are excluded from
comparison; all meaningful endpoint, flag, inverse-length, material, distance,
and list-order words are compared. The 1,024-case
comparison has zero region or barrier mismatches, covering 3,506 eligible source
CIs and 1,519 barrier admissions, with region inputs spanning source-sized world
coordinates. It does not claim allocation behavior, original career activation,
or arbitrary transformed CI support.

## Remaining integration requirements

- Actual collider CI/barrier/triangle/OBB cache production with source ordering.
- Ground constraints and 2D/3D body-instance collision branches.
- OBB/object responses, dynamic grid insertion and moving-body pairs.
- Original event consumption by owners, damage, breakables and other systems.
- Whole sequential body/wheel/engine traces on actual terrain.

Original OnEndFrame for status 0 orders collider update, clear body flag 4,
world collision when the collider is nonempty, drag, sleep policy, then clear
flag 0x400. Status 1/2 instead updates the body WWorldPos with the actual owner
position and ground-normal outputs; it retains flag 4 and skips collision, drag
and sleep. Every branch clears 0x400. Wall contact sets flag 4
regardless of whether a positive impulse event is emitted. A caller must not
clear that flag after contact response or silently report a missing collision
phase as successful.
