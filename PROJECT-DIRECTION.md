# Original-game baseline first

User direction, 12 December 2026: reproduce the complete original game first,
then do the dedicated optimization pass, then adapt the interface for both
3DS screens. This supersedes further redesign around bottom-screen menus.

The reference is the USA GameCube release of Need for Speed: Most Wanted
(2005), `GOWE69`. Preserve the existing native dev build and original assets.
Use the recovered source from the upstream decompilation where available;
verify disputed behavior against the original executable and game. A complete
decompilation is useful but finishing it in its entirety is not a prerequisite
for recovering and integrating individual systems.

## First phase: faithful, complete original game

The target includes driving and camera behavior, vehicle-specific attributes,
all cars and their presentation, original world geometry and collisions,
traffic and police, race rules and opponents, career/Blacklist progression,
shops and safehouses, save/load, story sequences and movies, sound effects,
engine audio, music, and the original menus/HUD/loading presentation.

The original menu flow, content and HUD should be usable on the top screen
with physical controls. Fit the original presentation to the display rather
than redesigning the flow for two screens. Keep the existing temporary controls
usable during the transition; do not break a playable build by removing the
bottom interface before its replacement works. Further bottom-screen layout,
touch workflow and information redistribution are deferred.

Start with a connected original beginning: alias creation and recovery, intro
and opening events, police involvement, loss of the opening car, starter-car
selection/purchase, and working safehouse/shop/race destinations. Continue
through the full career and remaining original modes/content, using original
progression and world activation rather than prototype unlock shortcuts.

Original assets only remain the map/content rule. Extra features such as a
custom continuous day/night cycle or redesigned menus are not part of this
baseline and should be revisited after it exists.

This phase is not complete. In particular, the console's reported map-load
and alias-creation failures have not been confirmed resolved. Exact failure
messages/SD diagnostics remain necessary to identify those hardware-side faults.

## Second phase: dedicated performance work

After the original game baseline is functionally complete, profile and improve
rendering, streaming, memory use, CPU scheduling and asset quality settings.
The desired targets remain 60 FPS on New 3DS and 30 FPS on Old 3DS; these are
goals, not established results or guarantees.

Crashes, save integrity, missing assets and resource failures still require
fixes throughout development so the game remains testable. Necessary bounded
streaming/platform adaptation is part of building a functioning port. Defer
the broad speed/quality tuning pass rather than allowing known correctness
failures to accumulate until the end.

## Third phase: dual-screen adaptation

Once the original flows work, decide which maps, status information, menus and
touch controls benefit from the bottom screen. Compare each adaptation with
the working original-style baseline. Preserve full physical-control access.

## Evidence and completion

Use explicit states: incomplete, implemented, tested in the native build, and
verified against the original. A parsed asset, successful load, matching helper
function, sanitizer pass or similar screenshot does not establish a complete
system or a complete game. Full handling requires original trajectory/input
comparison beyond isolated arithmetic; full career requires connected event,
reward, unlock, save/resume and story behavior through a playthrough.

Keep source/tooling checkpoints on GitHub and private assets outside source
Git. Preserve player saves and existing work. Hardware tests should be reserved
for meaningful milestones and faults the emulator cannot reproduce.
