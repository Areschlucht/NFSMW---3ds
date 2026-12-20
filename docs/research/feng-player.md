# Original per-object FEng playback

`mw_feng_player` advances one object's authored scripts with caller-owned state
and shared scratch. It creates no UI artwork or timing curves. The caller
supplies the original integer update delta; the outer GameCube FEng clock uses
1,200 units per second. There is no inferred seconds/frame conversion here.

The numeric playback follows the shipped executable's `FEPackage::UpdateObject`
(`8018a5cc..8018aa80`), `UpdateObjectTracks` (`8018aa80..8018ac5c`),
`FEObject::SetCurrentScript` (`80189398..801893c4`) and `SetupMoveToTracks`
(`80189068..80189398`). The recovered source is useful for names, but several
important details are checked against the executable rather than assumed.

The implementation includes:

- Original INIT selection/MoveTo setup and standard time-zero initialization.
- Original SetScript behavior: same selection without force preserves time;
  a forced selection performs setup and resets the clock even if unchanged.
- Play-once completion at `Length+1`, loop modulo, ping-pong period modulo,
  zero-length handling and negative-time clamping.
- One original chain transition per update. The previous script's overrun
  state is applied before the new script's MoveTo setup; remaining time is
  carried to the new script without recursively skipping further chains.
- MoveTo interpolation's first-delta replacement from current native state,
  including original integer/color subtraction and quaternion composition.
- `FEKeyInterpFast` cache behavior for tracks without delta keys, reset when
  selecting a script or wrapping a looping script.
- The special first color-track pass, followed by alpha-zero suppression of
  other track updates, and original dirty flag/mask transitions.

The cache allows eight tracks per script. All supplied packages use at most
five; larger scripts return an explicit unsupported result. The original signed
field-offset and original key/math support boundaries remain enforced. The
player's source buffers are immutable, and its state/cache changes commit only
after the complete numeric step succeeds. Shared staging/key scratch may change
on failure; published state and the player remain unchanged.

## Events and controller boundary

Events are never silently dropped. The player obtains the original script EV
records and range selection through `mw_feng_messages`. A caller-provided event
buffer receives original script ID, message ID, destination and source time in
authored dispatch order. Without adequate storage, the step returns
`MW_FENG_PLAYER_EVENTS_PENDING` and preserves player/object state; a supplied
queue descriptor reports the required record count. The caller can allocate or
provide storage and repeat the same update. A successful step publishes those
events together with its numeric state; the caller must consume them.

This module does **not** implement synchronous game notifications, sound queues,
button selection, target lookup, controller callbacks, response dispatch or
group/list/movie finalizers. Original destination words are retained so those
effects can be handled explicitly by the outer engine. In particular, receiving
an event record is not proof its effect has been implemented. External effects
that change the current object during dispatch require the appropriate original
engine phase; the standalone numeric player does not guess that integration.

For message response command 0 (`MR_SetScript`), the original binary at
`8018814c..80188174` checks for an object, finds the requested script, calls
`SetCurrentScript`, then stores command ID zero into `CurTime`. Thus a present
script uses `mw_feng_player_select(..., force=true, ...)`. A missing script is a
no-op in that response handler; its explicit native missing-script result must
be handled as such by that caller rather than replacing it with another script.

## Verification

`tools/verify_feng_player.py` materializes the original authored script records
and executes unmodified original `SetCurrentScript`, INIT track interpolation,
`SetupMoveToTracks`, `UpdateObject` and `UpdateObjectTracks`. It compares script
ID, current time, all object state words, dirty flags and per-track fast-cache
bits after each update. Mixed deltas include zero, negative time, ordinary
20/40-unit updates and larger 400/1600-unit advances. Forced script switches
exercise interruption. Selection prioritizes MoveTo tracks and event/chain/loop
scripts across all 99 unique supplied packages.

The recorded run compares 365 objects, 8,760 updates and 662 forced selections
with zero bit mismatches. It also checks 301 event-pending retries preserve
state. The oracle fixtures use primitive finalization and empty original
message-effect lists to isolate numeric playback; original event range and
response traversal have their own executable comparisons in the messages tool.
Those exclusions prevent this result from being called complete FEng/gameplay
equivalence. All interpolation math in the native path uses the converted
original NMT1 data and native providers, rather than original-math callbacks.

A standalone AddressSanitizer/UndefinedBehaviorSanitizer harness runs 12,096
updates and checks guards, invalid deltas, buffer/player overlap, unchanged-script
selection and 91 pending-event queue rollback/retry cases on authored inputs.
Original files and verification
reports remain private. Reproduce with:

```sh
PYTHONPATH=/path/to/python-deps python tools/verify_feng_player.py \
  --dol /private/Speed.dol --directory /private/decoded-fngs \
  --dolphin-reference /private/pinned-dolphin-reference \
  --output /private/native-player-verification.json
```

This provides numeric playback to an original-layout renderer. A rendered
screen still needs resource/font rendering and the complete original menu
controller/message integration; parsed or playing scripts alone do not provide
that user flow.
