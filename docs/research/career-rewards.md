# Source marker offers and reward consumers

`mw_career_rewards` implements the original marker offer's numeric ordering,
source PRNG, two-choice limit, confirmation boundary and63-slot inventory. It
produces exact cash/preset-car commands for the actual profile/garage owner.
Those external commands are requirements, not dummy success callbacks: selecting
an ordinary stock model does not implement the source pink-slip reward.

## Entitlement and six source records

Original Game.NotifyRaceFinished's marker-award portion801C3B2C..3BAC enumerates
field50104D90 and emits EAwardUpgrade for each original ordered key, only when
that source event was NOT already won. This differs from the wallet prize path,
which can pay again on a later race instance. Replaying a won final race cannot
replenish its marker offer.

EAwardUpgrade801D497C resolves the actual reward collection. Direct unlock
upgrades take a different branch. Marker awards defer into the temporary manager
when actual GetIsMarkerRace801A55EC is true; its source field isF2FE50D7.
`FEMarkerManager::AwardMarker`8017C28C converts source MarkerType06A077D5 and
subtype3C2FDAAB through the original21-row conversion table. Cash uses source
fieldAB0179F4 with fctiwz truncation; pink slips use FEngHashString("BL%d",
current/defeated bin). Other represented markers have parameter0 in that consumer.

The private NRP1 packet exports the one final marker event for every bin2..15:
14 events and84 exact reward records. Each event is source IsMarkerRace=true and
has exactly six distinct ordered AwardArray targets. Bin1 has no generic source
six-card offer and is deliberately absent. Actual source first-win result,
rank1, career mode2 and matching event/bin are required to construct an offer.
The native ledger's first_event_win result supplies that first-win boundary;
loading an existing offer must not construct or randomize it again.

For Sonny/bin15 the source final event is5A736888. Its AwardArray order is
brakes, cash_bonus, out_of_jail_free, pink_slip, rims, vinyls. This is NOT the
reward folder's Children ordering. Source cash bonus is10,000. The original
constructor groups these into mystery cards first, then visual, body, performance.
It then randomizes only the first three mystery cards, leaving the other groups
in their source relative order.

## Exact PRNG and constructor order

Original bRandom(limit,&seed)8005CCB8 returns OLD seed modulo limit. For nonzero
limit it also computes, using unsigned32 operations:

```
a = old ^ 0x1d872b41
b = a ^ (a >> 5)
c = a ^ (b << 27)
new_seed = b ^ c
```

For limit0 it returns0 and does not advance the seed. The constructor performs
exactly three calls to bRandom(3), swapping slots0,1,2 with each returned slot.
This is the original biased three-swap algorithm, not Fisher-Yates or libc RNG.
The caller supplies its actual source-global RNG snapshot; the original global
is80415958. Prepare returns prng_after for that owner to commit transactionally.
Identical seeds and offers reproduce identical ordering across native platforms;
this does not claim that unrelated game systems already share a complete source
RNG scheduler in the app.

## Choices, inventory, confirmation and commands

Original NotificationMessage803C48FC processes selection message0C407210. It
allows a selection while the existing selected count is at most1, rejects an
already chosen slot and applies that slot's effect. With two selected, a later
accept opens the confirmation dialog. Accepted confirmationE1FDE1D1 clears the
temporary six records and continues the real rival flow.

`choose` returns a complete trial plus command, leaving its input unchanged.
Inventory insertion is already applied to that trial using the original first
empty slot among63 records. A full inventory silently retains its contents,
exactly as source AddMarkerToInventory8017BE78 does; the command reports this
explicitly. Source generic marker enums cover performance/body/visual vouchers,
get-out-of-jail, extra impound strike, and impound release. Their later garage/
police utilization remains caller-owned. Inventory count preserves the source
vinyl parameter0 wildcard; consumption matches an exact type/value and clears
type/usable while leaving the old value word, as original UtilizeMarker does.

Cash commands require actual unsigned32 wallet addition. Pink-slip commands
contain the original BLn preset handle, model/preset names, original frontend and
vehicle keys,139 original part hashes, source preset flags/physics level, and
all seven original presetride performance levels. Their indices match actual
Physics::Upgrades::Type: tires, brakes, chassis, transmission, engine, induction,
nos. The BL15 preset is Sonny's GTI, with engine1/transmission1 and other levels0;
a stock GTI with no preset parts is not equivalent.

Source AwardRivalCar80164F5C finds/creates the preset, creates a career car with
filter0x000F0002, ORs owned/rival bit0x40, reconstructs its actual parts through
RideInfo, and applies presetride physics upgrades. Those creation/filter commands
are explicit fields. Original CreateNewCareerCar80165118 checks the25-car career
capacity and requires actual car/customization/career record slots. The owner
must apply these real consumers, preserving preset parts and physics. Failure
must retain the input reward state; do not mark a pink slip chosen merely because
a model loads or a row is added to a browser. This module does not claim those
external garage/render/upgrade consumers are integrated.

After publishing two successfully applied trial choices, `ready_to_confirm` is
true, but `done` remains false. Only actual accepted confirmation calls `confirm`.
Thus the app must not automatically advance ledger MARKERS after the second
click. Persist wallet/garage/inventory and reward state atomically, using the
exact (Alias,event,slot) command identity to prevent replay across save recovery.
No successful owner action or accepted confirmation is fabricated by this module.

## Data and persistence

`tools/career_rewards_source.py` reads SHA-pinned GAMEPLAY, ATTRIBUTES, USA DOL,
and GLOBAL-GLOBALB_VM_NGC preset bundle. Source field byte ranges, final event
AwardArray ordering, actual marker flag, conversion/category tables and full
preset records are retained in private JSON evidence. The packet embeds all four
source identities, fixed row sizes and CRC32; loading checks all source bounds,
valid types/categories, six distinct records and three mystery cards per offer.

Private packet:
`/workspace/port-research/career-rewards/native-v1/career-rewards.nrp`
11840 bytes, SHA256
`c3129d089db3aa9e4b34491529c16d66a7cb448e2398adcb1949b8c17c40381c`.
Adjacent JSON retains provenance, original fields and presetride levels.

Reward persistence is a separate1024-byte NRW1 sidecar containing Alias/NRP CRC,
event/defeated bin, before/after PRNG state, exact cards, selection/confirmation
state and all63 owned inventory records. Loading reconstructs the exact offer
from its seed and packet before admitting it, preventing mismatched source
records/order/seeds from being silently accepted. It does not overwrite an NCS
opening-career save. The application owns atomic file I/O and external profile
transactions; this is not an original GameCube save converter.

## Validation

`tools/career_rewards_reference.py` executes unchanged original code and data:

-1024 bRandom calls, including zero/large limits and unsigned boundary seeds.
-896 numeric constructor windows803C4550..4694 across all14 source offers.
-896 full selection NotificationMessage calls, including selected/repeated slots,
 two-choice limits, full inventory, cash overflow and pink-slip commands.
-2048 complete inventory count/consume calls with value/wildcard/state fixtures.
-One original accepted confirmation notification and actual temporary-list clear.

All compare to native consumers with zero mismatches. Actual UI focus/animation
are supplied boundaries; AwardRivalCar is captured as its source command. The
rest of the frontend constructor and actual full garage ownership/ride creation
are not claimed validated by these numeric windows. Private report:
`/workspace/port-research/career-rewards/original-reference.json`.

Host tests verify real source entitlement gates, two choices plus confirmation,
BL15 preset/upgrade metadata, inventory/full-inventory behavior, Alias round trips,
all1024 save-byte corruptions and CRC-valid impossible state. Strict C11 and
ASan/UBSan pass. No new release or completed whole-game claim follows from these
component checks.
