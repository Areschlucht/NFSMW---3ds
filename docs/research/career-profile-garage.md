# Complete native career ownership and atomic profile

`mw_career_garage` and `mw_career_profile` close the logical pink-slip ownership
consumer. Claiming a pink slip now creates a real persistent owned record with
its original preset metadata. Cash, inventory, selected reward flags and owned
cars are composed into one Alias-bound save; no opaque acceptance callback is
used to declare a reward applied.

This is a native logical ownership provider. The actual renderer and source
vehicle runtime still must consume the selected record's full recipe. A base GTI
scene is not a faithful substitute for Sonny's BL15 preset merely because its
model name matches. The following does not claim that original preset rendering,
all upgrade application, police impound state, or a full career playthrough are
already connected in the app.

## Source boundaries and native handles

Source `CreateNewCareerCar`80165118 calls GetNumCareerCars and refuses a count
above24. It invokes actual CreateCar with filter0x000F0002 and requires valid
car/customization/career record allocation. AwardRivalCar80164F5C then ORs0x40
into the awarded record. The native provider therefore owns at most25 cars and
uses0x000F0002 for factory acquisitions and0x000F0042 for rival preset ownership.

The original GetCarRecordByHandle801645F8 scans200 source FE records for an exact
handle. CreateNewCarRecord80164644 uses the first free source slot; CreateCar
8016538C clones the template, preserves its upper filter bits, and creates a
customization record. Its stock path executes RideInfo.SetRandomPaint and
SetStockParts before copying actual ride state. These are real external part
resolution consumers, not139 fabricated default hashes.

The native garage stores the owned subset in25 bounded slots, using native
handles0..24. Handle0 is valid; UINT32_MAX denotes no native selection. These
handles are explicitly a native namespace, not original process pointers or the
original200-slot FE table's unowned factory/preset rows. Enumeration preserves
slot order; getters and logical current-car selection require owned membership.
Awarding a rival car does not automatically select it, matching AwardRivalCar's
lack of a CurrentCar assignment. Selection remains an explicit player action.

## First stock purchase and full rival metadata

`garage_start` requires the existing opening career's actual FREE_ROAM state,
step5, known wallet and selected/owned source car match. It resolves that car
against the original four NFC purchase records and the source vehicle catalog.
It creates one owned FACTORY recipe without charging the purchase price again.
The four NFC keys and same-named pvehicle keys were verified in original data:
gti79054B53, is3005BFF2FB0, cobaltss5A784095, puntoA6EE7A11.

A FACTORY recipe records original model/key identity and the stock/default
construction policy. Its zero parts array is explicitly not a resolved139-part
list or a claim that stock paint/randomization has been reconstructed here.
The actual stock RideInfo/part-database consumer remains required at runtime.

A RIVAL_PRESET recipe preserves all original model/preset names, frontend and
vehicle keys,139 part hashes, seven source presetride upgrade levels, preset
flags/physics level, source award event/slot and BLn template handle. Garage
admission checks these against the source NRP packet and matching vehicle catalog
entry before adding the record. It refuses a base-model-only or altered preset.
The same Alias/event/slot is idempotent; a different slot cannot issue the same
source pink slip again. Full capacity or malformed data leaves ownership and
reward selection unchanged. No sell API was added: deleting a row would not
implement original sale price, pursuit history, impound and current-car policy.

## Runtime integration

Keep current/trial profiles and22528-byte serialized buffers in static or heap
storage on3DS. Do not put several complete ownership objects on the frame stack.
Start, claim and load use bounded heap staging; getters, selection and garage
addition allocate no memory. Large save encoders write caller-owned buffers only
after validation; the UI/source owner is assumed single-threaded during a trial.

1. Open actual NFC, NCP, NRP and vehicle catalog views and retain them. Populate
   `MwCareerProfileSources`: `.garage={opening,vehicles,rewards}` and
   `.progression=progression`.
2. If a valid NPS profile exists for this Alias, load it. Its wallet and selected
   owned handle are authoritative after the opening purchase; the old NCS remains
   an opening-story snapshot, not a reason to replace current cash or ownership.
3. Only on a genuine fresh completed purchase call `profile_start` with source
   special flags and current source-global RNG snapshot. Source new-career flags
   are1 after Default/StartNewCareer. Do not set rap-sheet bit10 or initial
   safehouse bit20 without their actual source consumers.
4. Admit the actual event/world/actors, create a distinct trial with
   `profile_begin_race`, persist it and then publish it. Its run ID identifies one
   result transaction. Actual admitted ranking calls `profile_finish_race`.
   The helper applies real ordinary cash/win state and constructs a marker offer
   only on the actual source final event's first win. It commits the source PRNG
   advance with that offer; it does not reshuffle on load.
5. Actual milestone/speedtrap/bounty snapshots call `profile_source_progress`.
   After actual rival state-entry/SMS consumption, `profile_rival_unlocked`
   acknowledges that transition. Missing producers do not grant eligibility.
6. After both real rival placement notifications and explicit accept, call
   `profile_accept_rival_done`. New-bin activation, baseline unlocks and source
   world resources still must be admitted before publishing that trial.
7. On a reward-card choice call `profile_claim_reward`. Inventory insertion,
   cash addition or full persistent preset ownership are already applied inside
   the returned profile. The returned command reports the effect; DO NOT apply
   its cash or car again externally. Persist the complete trial, then publish.
8. Two choices alone do not advance. Actual accepted confirmation calls
   `profile_confirm_rewards`; it updates both offer confirmation and ledger flow.
   Actual completed autosave/media/bio/region consumers then acknowledge through
   `profile_flow_finished`. This helper cannot skip MARKERS or a missing asset.
9. `profile_select_car` chooses an owned native handle only outside active races.
   Retrieve the complete recipe through garage_get/nth and admit that recipe for
   rendering/physics before publishing the selection. Career My Cars must use
   owned enumeration; a global catalog browser does not confer ownership.

Every helper returns a distinct trial and increments its generation. Failure
leaves trial/current state unchanged. The controller must persist successfully
before publishing a trial. Rendering or SD failure must retain the previous
profile, not acknowledge a reward or silently select a base model.

A typical transaction is:

```c
if (mw_career_profile_claim_reward(&current, &sources, slot,
                                  &trial, &effect) &&
    save_complete_profile(&trial)) {
    current = trial;
    /* effect is informational here: wallet/ownership were already applied. */
}
```

Use the same pattern for results, source progression, rival acceptance,
confirmation, flow completion and selection. User media skips must follow the
existing explicitly accepted skip policy rather than inventing playback success.
Final bin1's epic pursuit/ending remains a separate story consumer; no generic
bin1->0 completion was added.

## One file transaction and compatibility

The NPS1 envelope is22528 bytes:128-byte header,2048-byte NCL ledger, optional
1024-byte NRW offer/inventory, and19328-byte NGR garage. Header and component
checksums bind Alias, original source packets, lengths, offsets and generation.
Load validates all components together and rejects cross-component contradictions:
a selected pink slip without its actual owned preset, an owned current-offer car
whose slot is unselected, changed part/upgrade data, or confirmed rewards whose
ledger still waits at MARKERS. Vehicle catalog expansion alone does not invalidate
a profile if the actual owned source identities still resolve correctly.

The app should write a new `.pending` file, flush/close it, read it back through
`profile_load`, preserve the previous valid file as `.bak`, and replace the live
file as one operation in the same directory. On load, validate live and backup
copies and preserve invalid inputs for diagnosis. FAT/SD power-loss behavior is
not claimed transactionally atomic merely because a rename succeeds; checksums
and backup recovery are still necessary.

Existing NCS/NCL/NRW files are never deleted, overwritten or silently reinterpreted
by these modules. This API does not yet import arbitrary old independently saved
ledger/reward pairs: they lack a shared transaction generation and may have lost
ownership history. If an NPS is absent but such files exist, preserve them and
implement a verified lossless import or leave them read-only. Do not initialize
a fresh profile from an old opening balance and silently discard later progress.
The ordinary no-later-progress NCS purchase can seed a new NPS as described above.

## Verification and remaining consumers

`tests/test_career_profile.py` builds the real C modules and runs the complete
native ownership transaction fixture: opening state flow through first stock
purchase, three distinct bin15 wins plus repeat prizes, authoritative source
progress fixtures, both actual Sonny event keys, six-card first-win offer,
BL15 ownership preserving139 parts/seven levels, cash marker once, explicit
confirmation and source flow acknowledgments, owned selection and one-file
reload. It also checks25-car admission failure, duplicate claims, unchanged old
opening state, wrong Alias/truncation, sampled corruption throughout the22528-byte
file, and CRC-valid cross-component corruption of presets/upgrade levels,
selection/ownership and phase consistency. A previous profile reload contains
neither half of an uncommitted claim. Strict host checks, ASan/UBSan and actual
3DS ARMv6K compilation of both modules pass.

This host test supplies explicit media/rank/milestone/bounty boundary fixtures.
It is not an emulator career playthrough, actual pursuit validation, SD power-loss
test, or full original garage binary-format comparison. Source field/consumer
boundaries were recovered from the matching executable; native ownership handles
and the NPS save representation are authored adapters. Actual stock/preset part
resolution/rendering, preset-aware NVR/source physics application, complete car
customization/sale/impound/pursuit-history consumers and all later story content
remain integration requirements. Logical ownership no longer ends at an unused
pink-slip command.

## Actual runtime integration

`source_rockport/rockport_main.c` now loads NRP and NCB together with NFC/NCP/NVC,
then creates its first NPS only after the original opening purchase has actually
completed. `career_selected_recipe` exposes the complete selected ownership
record and `career_current_bin` supplies the ledger's real current tier to world
activation. Career safehouse My Cars uses the owned subset; exploration retains
the independent catalog viewer. A rival preset is owned in full after a pink
slip, but selection for play remains blocked until both original preset visual
parts and matching upgraded physical profiles are admitted. A stock GTI does
not stand in for Sonny's tuned car.

A career race reserves its persistent source run nonce only after actual world,
collision, grid and player admission. Its genuine rank enters the profile result
transaction. Continue/retry cannot pay the same run twice. Failed result/cancel
persistence prevents the menu from abandoning its pending transaction. Native
opening NCS results remain a separate, unchanged opening lifecycle.

NPS disk writes serialize the whole envelope to `.nps.pending`, flush and close,
read it back through the complete bounded decoder, rotate the existing live NPS
to `.nps.bak`, then rename pending to live. Only then is the immutable trial
published to live memory. An invalid live profile or recovery-only backup is
preserved and opened read-only; it is not silently reset to the old NCS first-car
balance. Existing `.ncl`, `.nrw` or `.ngr` sidecars likewise require explicit
migration rather than an implicit reset. This follows the platform's rename
semantics; it does not claim hardware power-loss guarantees beyond successful
flush/close and recoverable files.

The original marker offer displays six source cards, preserves its three hidden
mystery outcomes, commits each choice's inventory/cash/full-preset ownership as
one NPS update, and requires explicit confirmation after two choices. Actual
media playback completion or accepted skip acknowledges its source movie; a
missing movie never advances the flow. Native biography pages display the
recovered original name, alias, car, strength and full biography before their
explicit acknowledgment. Region changes use the actual newly admitted source
world; autosave acknowledgment follows a successful complete-profile save.

The source challenge SMS inbox extends previously zero NPS header words72..80
with its NCB CRC, delivered mask and read mask. File length/version remain NPS1
22528 bytes; old zero-inbox NPS files still decode unchanged. New inbox files
require the matching NCB source; a recomputed envelope CRC cannot invent a read
message or a challenge for a tier that was never unlocked. This native inbox
owns the recovered per-rival challenge subset, not all unrelated original SMS
or their speech scheduling.

Outstanding gameplay owners are the original multi-race rival challenge
scheduler, actual police pursuit lifecycle producers, all unrelated SMS/story
scheduling, full preset rendering and physics, and the final bin1 ending flow.
The source generic boss placement handler counts notifications; the runtime
must not replace its missing linked-series producer with guessed counters.

## Chain transaction update

The profile's optional `series` source binding admits the original NCH packet.
`queue_done` persists the original context and its exact queued source target;
`pending_transition` reconstructs its four original commands. Generic cancel
refuses an unconsumed queued command. `acknowledge_roam` clears only a genuine
SET_ROAMING plan after its caller has restored the actual source world. For
Activity.Run, `begin_race` accepts only the exact queued target, cancels the
finished old nonce in its trial, creates the next nonce and clears the queue in
that same trial. Main persists that trial only after actual next-race admission.
The caller must never publish a trial before its whole-envelope save succeeds.
See `career-series-source.md` for context provenance, save layout and runtime
failure/reload behavior.
