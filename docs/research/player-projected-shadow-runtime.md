# Projected player shadow in the current development build

The default streamed build now enables `NFS_ORIGINAL_PROJECTED_SHADOW` alongside
the existing ambient shadow and original treatment. This extends the current
application and does not add a replacement demo. The private NKP profile and
original SHADOWRAMP texture are included by the runtime asset stager.

The player bridge runs immediately after successful ambient production. It
requires the same actual app/tick, admitted starter model and established ground
state, then borrows the same committed terrain. Source car translation and
CarScale binding come from the actual driving render matrix. The five admitted
source CarTypeInfo records have usage0. The current KIT00 LOD_B selection is
LOD1, matching the source ordinary single-player RideInfo/CarRenderInfo B1/B1
defaults and clamp. CarTypeInfo usage is distinct from CarRenderUsage; the latter
is the constructor's Player0 argument. Full source gates/LOD proof are recorded
in `original-projected-shadow-producer.md`.

The projected producer receives the actual MIDDAY source sun and the exact
altitude fade retained by the preceding ambient producer. It operates on a
trial WWorldPos state and an inactive bounded geometry buffer. Only after valid
GPU submission does the bridge publish geometry and update the shared source
state. Failed terrain or GPU admission preserves the last published geometry
and source state. The profile and texture load once; frame calls allocate and
read no files. The large owner candidate is allocated on the heap during open,
avoiding a large loading-time ARM stack frame.

Frontend rendering remains on the original separate ambient path, since the
source flow3 caller skips projected rendering. NPC/cinematic projected owners,
all other car models and dynamic sun/profile transitions are not completed by
this player integration.

## Verification

ASan/UBSan bridge checks use the real private profile and numeric producer with
explicit app-terrain and GPU adapter boundaries. They cover same-owner/tick
admission, source usage rejection, missing initial ground, terrain/GPU failure
publication, and drawing after the profile/texture files have been removed from
the fixture. The separate SDK adapter tests cover strip indices, opacity, depth
bias, buffer validation and GPU dirty-bit restoration. Pinned ARM SDK builds
compiled and linked both the normal application and isolated QA variant.

The current application ran in the existing isolated emulator session. In the
parked Cobalt source view it submitted12strips/78vertices, hull18 and7terrain
queries with packed producer color1A808080. The adapter batches that into one
indexed triangle draw. With the player hidden, QA mode18 keeps ambient only and
mode2 enables both source shadow layers. Comparing the same400x240 view changed
2952pixels in bounds(165,152)..(226,217), maximumRGBdifference22. No diagnostic
depth bypass or alpha boost was enabled. Ordinary player rendering and respawn
were also exercised. These checks are emulator observations, not physical-console
performance or full original-game pixel parity.

Private evidence: `projected-shadow/native-v1/live-pixels.json` and the existing
isolated emulator's `projected-live-off.png`, `projected-live-on.png`,
`projected-car-final.png` and `qa-projected-shadow.log`. These and generated
source assets are not Git inputs.

The user subsequently requested a `.3dsx` immediately, overriding the earlier
hold on builds. The resulting package is a current development snapshot;
earlier gameplay/visual tasks and the requested added day/night cycle remain
unfinished. It must not be described as the completed game or a1:1 release.
