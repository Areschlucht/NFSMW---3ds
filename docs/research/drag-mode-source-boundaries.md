# Drag mode source boundaries

Read-only research, December 2. This identifies original USA code/data needed
for the earliest blocked normal career chain: Baron bin10, C3309945 -> 63041ACE
(`race_bin_10/10_7_3_drag`). It does not enable drag or establish numeric parity.
Addresses and sizes below come from the supplied original debug ELF; selected
direct call edges were checked in the uploaded Speed.dol instructions.

## Separate player and physical behavior

Drag is not ordinary sprint geometry with a different label. Source behavior
constructors are InputPlayerDrag80243C3C (96bytes), EngineDragster802584F0
(328bytes) and DamageDragster802418D8 (132bytes). Factory Construct entrypoints
are80268964,80258638 and80241824 respectively. These behavior selections must
come from the original mode/vehicle ownership before admitting the race.

InputPlayerDrag.FetchInput80243C9C is32bytes; OnAction80243CBC is224bytes. The
latter directly looks up COM interfaces at80243D04/80243D50. Recover those
interface/action identities and virtual calls before assigning 3DS shift or
lane controls. Existing ordinary player automatic-shift recovery does not
establish drag input semantics.

## Shift quality, engine heat and failure

| Original function | Address | Size |
| --- | --- | ---: |
| EngineDragster.OnGearChange | 802589F4 | 404 |
| EngineDragster.UpdateShiftPotential | 80258B88 | 568 |
| EngineDragster.CalcPotentialShiftBonus | 80258DC0 | 456 |
| EngineDragster.OnTaskSimulate | 80258888 | 364 |
| EngineDragster.ComputeEngineHeat | 80258F88 | 412 |
| EngineDragster.Blow | 802586DC | 76 |
| EngineDragster.GetShiftBoost | 80269F40 | 140 |
| EngineDragster.GetHeat | 80269FD4 | 64 |
| EngineDragster.GetOverRev | 80269FCC | 8 |
| EngineDragster.UseRevLimiter | 8026A014 | 72 |
| EngineRacer.FindShiftPotential | 80255DE0 | 420 |

Verified direct edges: OnTaskSimulate first calls the base EngineRacer task at
802588B4 ->8025762C, then heat at802588C0 ->80258F88. OnGearChange calls the
base8025607C at80258A7C and80258AD8, and constructs EPerfectShift through
80258B30 ->801DEB80 or EMissShift through80258B58 ->801DA750.
UpdateShiftPotential calls base80255F84 at80258BDC/80258C0C and drag bonus
80258DC0 at80258D08. It also reads an original attribute array through
GetLength80058124 at80258D50 and DefaultDataArea801E9C48 at80258D70.

Recover the actual fields/array endpoints from that access before exporting a
drag packet. No perfect-shift RPM range, misshift penalty, boost duration or
overheat constant has been established by this note. EPerfectShift801DEB80 and
EMissShift801DA750 are each36byte event constructors. Original UI consumers
include DragTachometer.Update80150674 (512bytes), SetGear8017F3C4 (20bytes),
SetInPerfectLaunchRange8017F3D8 (8bytes) and SetShifting8017F3E0 (8bytes).
They should observe actual engine outputs, not manufacture shift quality.

## Lane and damage owners

AIVehicleHuman.IsDragRacing8001BCE8 (92bytes), IsDragSteering8001BD44 (212bytes)
and ChangeDragLanes8001BE18 (112bytes) lead to WRoadNav.ChangeDragLanes80303BEC
(1292bytes). The direct call at8001BE70 ->80303BEC is verified. WRoadNav also
has ChangeDragDecision80303198 (1668bytes), IncLane8030381C (976bytes),
UpdateLaneChange803040F8 (116bytes), InitLaneOffset803013E0 (1116bytes), and
SnapToSelectableLane802FB9AC (2068bytes). Use the actual road-network/profile lanes and source
lane selection/filter/cookie state; no lane width or auto-steering substitute
is justified by these names alone.

DamageDragster.CheckTotaling8024195C (396bytes) and OnCollision80241AE8
(60bytes) are separate required collision/destroyed producers. Their thresholds
and event payloads remain unrecovered. Existing ordinary damage/engine-blown
story paths must not be treated as proof that drag totaling already works.

## Finish, ranking and stategraph dispatch

No dedicated drag-named Lua script appears among the258 already decoded opening
scripts; that alone does not establish that drag uses every base handler.
Resolve the original event's inherited handler graph to select exact overrides.
The selected event's original gameplay row lives in the existing private
pursuit-progress/rows.json: collection63041ACE, Name field at file1889968,
CollectionName at1883684, package-name field at1889872. The staged NRE record
has type2, one lap and three ordered checkpoint references. Those references
are not proof that ordinary lap/finish scoring can be reused unchanged.

Verified symbols for the scoring/notification recovery route are
GRaceParameters.GetRaceType801A7320 (232bytes), GRaceStatus.CalculateRankings
8019DEF4 (416bytes), GRacerInfo.Update801A2710 (1100bytes),
Game_NotifyRaceFinished801C3924 (1360bytes), Game_NotifyRacePlacement801C45A8
(140bytes) and Game_NotifyFinished801C6414 (120bytes). Their drag branches
still need instruction-level recovery and comparisons.

Existing decoded failure-handler candidates include
stategraph_basicrace_racing_handler_notifyengineblown key465678B2, compressed
gameplay offset1399360; its constants include PlayerIsLocal, DDayRace,
GetRacerIndex, RacerIsHuman, AllHumanPlayersDone, ShowPostRace and raceover.
The alternative key20A8A0FA at1399136 sets the original eblown timer. Vehicle
destroyed handler33E75C78 at1376880 has local/human/raceover/postrace branches.
Confirm graph binding before choosing either engine-blown variant.

The full ending path should continue through the existing verified source
post-race dispatch (PostRaceActivity field64273C71), retaining an unsupported
next target durably. No source event, threshold, win or result was fabricated
and no runtime guard was relaxed during this investigation.
