# Original pursuit state and cop perception consumers

`mw_pursuit_owner.[ch]` recovers source pursuit numeric owners, while leaving actual police spawning, world visibility queries, and damage/destruction ownership explicit. It is not activated as a freeworld police simulation merely because the opening's native two-cop controller exists.

## Source data and heat selection

`tools/build_pursuit_owner.py` creates a private NPO1 pack from matching USA ATTRIBUTES.BIN and Speed.dol. It verifies original scalar, array and RefSpec bytes and exports all 21 source pursuit profiles, the ten-entry freeworld and ordinary-race escalation tables, hidden multiplier, vision ranges, heat rise fields, cooldown, engagement/backup fields, rep/bonus fields, and all 15 source heat-time multipliers.

The actual source escalation collection is `EEC2271A`. `AIPerpVehicle.SetHeat` (`800237B4`) selects array `D4B0CC11` for freeworld or an original pursuit race, and `2283ECAF` for an active non-pursuit race. The distinction uses `GRaceParameters.GetIsPursuitRace` (`801A565C`, source boolean field `2B1F54F6`), rather than assuming original race type8 means the same thing. The level table index is `trunc(heat)-1`. The cop bounty array, separately, uses `mCurrentPursuitLevel=trunc(heat)` directly. The native selector exposes the latter index explicitly so callers cannot confuse them.

Actual freeworld heat1 selects `E1A5CE21`: 100 rep points per source ten-second bucket, 10-second cop bonus window, cooldown-required20, and heat-time multiplier600 at original blacklist-byte index14. The recovered `80034678..800346B4` heat window multiplies the source heat divisor by the actual selected time multiplier, adds `dt/period`, and clamps against the actual source bin/race base and maximum. Bin15's original world base/max/scale fields are `8F186AC4=1`, `E8C24416=2`, `1823B89E=1`; the profile/time-array owner still needs the actual career blacklist byte, not a guessed bin-name conversion.

The source damage and duration stats gate is **freeworld OR GetIsPursuitRace**, while pending bounty is **freeworld OR original race type8**. `mw_pursuit_progress` therefore receives explicit original stats admission separately from its bounty context.

## Cop visibility

`AIVehicleCopCar.CanSeeTarget` (`8002501C`,1128 bytes) is recovered as `mw_pursuit_sight_can_see`. The actual cop and target positions, cop forward vector, source attached-pursuit/level ownership and actual perpetrator hiding flag are inputs. The native consumer preserves:

- Source near/far ranges, or the original 50/150 fallback when no applicable level exists.
- The constructor's forward-cone cosine `-0.30000001192092896f`, strict source comparisons, and original Gekko vector length/dot/normalization arithmetic.
- The hiding latch: a hidden target which failed visibility remains unseen while that actual hiding flag persists.
- `PursuitMeterCanShowBusted` (`800435D4`): visibility reacquisition is suppressed during the original cooldown display's first2.5 seconds.
- The final **actual** `WCollisionMgr.CheckHitWorld` (`802F11BC`) query with both endpoints raised0.5, homogeneous coordinate1, and mode3.

A world-query callback returning failure means unavailable geometry, not clear visibility. Native sight state remains unchanged on that failure; its caller must hold or restore the admitted frame. The existing vertical ground query and swept wall-contact packet are not a substitute for this original LOS query.

The original `AIVehiclePursuit.Update` visibility window (`80028114..800281D8`) samples once per0.25-second refresh boundary and preserves any refresh remainder. A long update does not invent catch-up visibility samples. A true sight observation resets the source seen age to **-0.25**, so negative seen ages are valid. No target/inactive target sets both refresh and seen age to **+0.25**. Source constructor fields are refresh0 and seen age99. `mw_pursuit_sight_step` recovers this clock but does not claim the rest of original cop steering/update ownership.

## Pursuit cooldown, reacquisition, and termination

`mw_pursuit_owner_finish_task` implements the complete numeric tail `8003556C..80035AA4` of the original AIPursuit task. The actual preceding per-cop perception producer supplies the minimum source seen age. The tail computes original hiding acceleration, last known position, pursuit meter, strict **greater than7 seconds** lost-sight admission, **greater than2.5 seconds** mode latch, source cooldown duration and remaining time, cooldown state2, evaded state4, and reacquisition decay0.93 with floor0.05. It returns the actual source player-infraction/HUD commands for the owner to consume.

`mw_pursuit_owner_busted_timer` is the original separate busted-timer task `8003434C..80034378`: add the actual original simulation-task increment and clamp at0. It does not generate that increment from guessed speed or proximity.

`mw_pursuit_owner_should_end` implements the complete original `ShouldEnd` (`80035B6C`). A missing target, evade level at least1, or state4 ends it. If busted/bailed, it waits until the **actual source GetNumCops roster is empty**. The caller must then use the actual busted state to select the correct source profile outcome; a scripted Bail flag is not a successful evasion award.

## Evidence and remaining activation

`tools/pursuit_owner_reference.py` executes the unchanged original tail, busted-task and heat windows plus whole ShouldEnd and SetHeat selector control flow. Attribute/allocator/owner calls are explicit fixtures; the selector comparison concerns the requested original field/index and selected profile key, not a native replacement for the original heap/cache.

`tools/pursuit_sight_reference.py` executes the entire original CanSeeTarget, original vector/sqrt/rsqrt helpers, and visibility refresh window. It uses the checksum-pinned external Dolphin frsqrte model only offline; no emulator or external source code is part of the native executable. The actual world hit is an explicit comparison fixture. 4096 cases per covered consumer pass with zero mismatches. Host sanitizer tests cover genuine source transitions, failed-world-query rollback and source-pack selection; ARMv6K compilation passes.

The remaining actual owners are CheckHitWorld's source world-bank query, complete source cop/perp constructor and engagement/backup state, patrol/pursuit admission/spawn, and actual damage/destruction delivery. These parts must be connected before the new source tail can be activated for freeworld evasion. Distance-only visibility or a fabricated destruction/bounty event is not an implementation of those owners.
