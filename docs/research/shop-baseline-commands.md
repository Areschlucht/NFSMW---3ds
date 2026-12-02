# Original baseline unlock command producer

`build_shop_baseline.py` reparses the pinned USA GAMEPLAY, ATTRIBUTES and
Speed.dol sources and exports the original `BAF89280` arrays for bins1..16.
It checks each typed array's original bytes, file offset and source hash, and
preserves array order, duplicate keys and zero keys. Missing fields are empty
arrays. The private NSB1 packet has16descriptors and73keys,612bytes, SHA256
`c6d5d07cbe7e1a5331ba8a8bd35508fd8ed511186609fd65a627790b19cadc54`.
Its provenance is in
`/workspace/port-research/parts-shop/source-baseline-v1/manifest.json`.

`GetBaselineUnlockCount801A97C0` obtains the field's count through the original
attribute accessor. `GetBaselineUnlock801A9814` returns the indexed key through
GetFieldData. The new native packet reader provides those ordered values.

The EEnterBin constructor801D7C38 first walks downward from CurrentBin-1 to the
target, updating the actual profile bin and enabling source milestones and
speedtraps. It only reaches baseline dispatch when GetInGameplay801AD968 is
false and the original race-bin lookup succeeds. At801D7D0C..801D7D54 it calls
ClearAllNewStatus, then iterates the original baseline array, allocating and
dispatching EAwardUpgrade for each nonzero key.

`mw_shop_baseline_plan` represents **only this already-admitted inner dispatch**.
It emits CLEAR_NEW followed by nonzero AWARD_KEY commands, preserving duplicates
and source order. Insufficient capacity leaves both output and count unchanged.
It does not perform bin transitions, decide gameplay admission, execute awards,
change a save or infer unlock levels from the current Blacklist number. Its
caller must own the complete command transaction and persist its effects.

`mw_shop_unlock_clear_new` reproduces ClearAllNewStatus8017C624 and
ClearNewUnlock8017B644: all57entity records have their new-status bytes1and5 set
to255; actual levels, other bytes and all maxima remain unchanged. The source
calls filter2then1 for each entity. These markers must not be reconstructed by
taking a maximum part level.

The general EAwardUpgrade801D497C dispatcher has distinct part and car paths.
The73baseline keys in this source revision all resolve to part upgrades
(49visual and24physics). The key emitter nevertheless preserves the actual
dispatch boundary; it does not silently reinterpret arbitrary award keys as
part types. Live delivery still needs the actual typed source award lookup,
career transaction and save ownership. Existing `mw_shop_award_upgrade` is the
separate recovered part-consumer boundary.

## Validation and remaining work

`verify_shop_baseline.py` executes unchanged original baseline getters,
EEnterBin inner dispatch and full ClearAllNewStatus code in272cases: all16source
bins plus256synthetic arrays, including zero and duplicate entries. The
attribute-array ownership, event allocation and downstream EAwardUpgrade call
are explicitly supplied boundaries. Every command stream and all513unlock
bank/maxima bytes match the native result. Private report:
`source-baseline-v1/verification.json`.

`test_shop_baseline.py` passes strict host compilation with ASan/UBSan, checking
packet truncation, every single-byte corruption, forged metadata with repaired
CRC, output preservation on rejection, duplicate/order handling and clear-bank
ownership. The existing shop-price sanitizer test also passes.

This is not a working complete shop. Original bin admission, award lookup and
delivery, NPS persistence, car/part compatibility, installed-part/profile
generation and actual purchase/install transactions remain required. No live
shop or career activation is added by this module.
