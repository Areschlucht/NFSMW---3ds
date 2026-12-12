# Original AI behavior in the source driving session

`mw_original_ai_session` connects the recovered `OnDriving` controls and
transmission bridge to the existing native driving session. This is a physical
execution boundary, not a new opponent movement model.

The session performs the following transaction:

1. Integrate the actual source rigid body and complete world/body processing.
2. Invoke the optional source owner producer, then update the original owner's
   signed speed/slip caches from that body.
3. Ask the supplied AI observation producer for the actual steering/strategy
   inputs. Stage `OnDriving` on a copy of the committed driver. Transmission
   getters observe a shadow transmission on which source `Shift` requests have
   already been applied.
4. Call `mw_vehicle_source_produce` exactly once with the staged raw controls.
   Preserve the original runtime clock and NOS request, and reject raw manual
   gear requests. Bind an accepted AI shift to the normalized produced packet.
5. Execute the existing transmission, tires, chassis and world tail. Publish the
   staged driver only after the complete physical tick succeeds. Any failure,
   including a later world/tail failure, discards staged driver controls, PID,
   reversing and shift state with the rest of the session trial.

No adapter is installed on the ordinary human session path. The generic
session behavior API requires all four lifecycle callbacks together and refuses
replacement/removal during a trial or commit/abort dispatch. The AI adapter
rejects human owners and requires driver class 2 or 3 with actual AI controls.
Keep the adapter, driver and session at stable addresses and explicitly unbind
the adapter before closing the session. An observation callback must not mutate
the committed driver or live session/backend.

## Verification

`tools/verify_original_ai_session.py` compiles the full native source physics and
world stack with strict warnings, ASan and UBSan. It requires the private staged
career installation, `world.nwc` and a compatible activation file. The fixture
loads the real career-start runtime/wheel/mechanical/body/owner profiles, source
world grid and surfaces, bounds, event start pose, ground placement and original
static collision world. Its explicitly supplied AI observation points behind
the source body to exercise a reverse request. This observation is a controlled
test input, not a recovered race route or strategy.

The December 2 fixture completed 61 physical ticks with 62 observations. The
first trial deliberately failed after numeric physics at the world tail: the
committed driver, backend and session frame remained byte-identical. Retrying
the retained tick debt accepted gear 2 to reverse exactly once through the
normalized packet; 60 more ticks completed without a duplicate gear event.
Human binding and removal during the active trial were refused.

The unmodified human path also completed the 1,560-tick sanitized source-world
fixture: 1,547 grounded ticks, 66.6502334 m traveled, 24 wall contacts and 74 cache
rebuilds. These are native integration checks, not a hardware performance claim
or a full original-game trajectory comparison.

## Still required before live race AI activation

The main game's actual AI owner/task construction and strategy, navigation,
road-position and destination producers are still missing. This adapter does
not invent them and is not activated on main gameplay opponents. Opponent
behavior must supply those recovered inputs and bind each actual AI session;
passing a synthetic target does not make race AI faithful. Original owner task
state, catch-up/path behavior, pursuit behaviors and a full GameCube trajectory
comparison remain separate work. The original interface-presence flags must
describe actual owners and interfaces, rather than being set merely to admit
execution.
