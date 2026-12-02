# Destination integration, December 2

The live renderer now loads original GIcon geometry for safehouse(type8),
customshop(type10), carlot(type9), sprint(type1) and circuit(type2). It restores
each exported mesh's original bounds using NVO1, places at the source NFD
destination with source-proven zero yaw, and preserves texture vertex colors,
alpha and additive flags. Source particles/material scroll remain unfinished.
See destination-world-geometry.md for data/placement provenance.

The same destination-availability predicate feeds minimap icons, world signs
and interaction prompts. Source parts/shop/carlot unlock ownership still needs
completion. The current bounded render distance follows the port world far
plane; original GIcon lifetime/fade/distance policy is not claimed complete.

Original safehouse geometry was visually verified in the isolated Azahar QA
profile after a fresh SDK build. Private image:
`/workspace/toolchains/azahar/state/nfsmw-qa-070ffb5-tyxjfkc_/original-safehouse-world-sign.png`.
Probe-only build defines NFS_DESTINATION_PROBE_KEY=0x7443133d, never shipping.
Original source point4257.524,78.698,9.291 is inside the real map. Early tests
accidentally held the menu's Explore/Y key into driving, where Y reverses.
The resulting car displacement was NOT evidence of a collision/trigger bug.
Corrected bounded key presses leave the player inside the original ring.
The prompt, tap-to-enter safehouse with current car, and return-to-free-roam
without moving the car were all visually verified. Private captures:
safehouse-clean-entry.png, safehouse-tap-entered.png and
safehouse-return-verified.png in the same QA directory. Do not arbitrarily
enlarge source radii. The probe now uses the actual original frontend-return
spawn instead of assuming a trigger center is a valid car spawn.
Radius39BF8002 constructs type3; the separately recovered type2 sphere/body
helper is NOT the destination consumer. The correct type3 body-cylinder query
now passes1024original cases. The live interaction preview uses that geometry
with the actual committed physical radius and zero prediction time; full
trigger-manager scheduling/latches, pursuit gates and ownership remain separate.

Touching the destination status area now uses the same dispatch as D-pad UP;
the UI enables it only for nearby destinations outside races with loaded map
status. Touch MENU and START now share the actual race pause transition.
Host boundary tests, race frozen-clock tests and SDK compilation pass.

Safehouse menus and race preparation have live entry paths. The current carlot
entry still opens a preview, and shop purchase/install remains unavailable.
The source-price/unlock module is independently verified but not connected to
career unlock delivery, persistence, inventory or upgraded physical recipes.
These are unfinished gameplay requirements, not a finished opening milestone.
