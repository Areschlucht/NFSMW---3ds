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

Latest user direction: remove duplicate bottom-screen menus once their original
top-screen page is usable. Title and Main now present only on the top display;
the bottom display is black and its hidden menu touch hitboxes are disabled.
Pages whose original top-screen interface is still missing keep their temporary
controls until replacement, so they remain usable during this transition.

Start with a connected original beginning: alias creation and recovery, intro
and opening events, police involvement, loss of the opening car, starter-car
selection/purchase, and working safehouse/shop/race destinations. Continue
through the full career and remaining original modes/content, using original
progression and world activation rather than prototype unlock shortcuts.

Use only the supplied original game assets across the whole game, including
menus, fonts, textures, models, audio, movies and authored animations. Convert
these into formats the 3DS can consume; do not create or add replacement art,
audio or other content. Menu camera transitions and layouts must follow the
original data and behavior. Platform code and conversion tools are necessary
to interpret those assets and reproduce their rendering and gameplay; asset
conversion alone does not reproduce the original engine.

Extra features such as a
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

After the full original game is complete, produce separate Old 3DS and New 3DS
versions. Share game behavior and original content while allowing each version
to use an appropriate memory, rendering and CPU configuration. The New 3DS
version should use its available clock/cache and hardware capabilities; the
Old 3DS version must remain compatible with Old 3DS. Do not fork gameplay or
start two separate implementations during the incomplete original-game phase.

Updated user direction, 12 December 2026: during the first phase, do the
performance work necessary for playable 25–30 FPS with the New 3DS 804 MHz
clock and L2 cache enabled. This is the immediate performance target; it does
not establish measured performance or supersede original behavior with new
content. The more ambitious targets above remain later goals. Validate frame
times on representative gameplay, including crowded views, rather than
inferring hardware performance from emulator FPS.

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
