# Original parts-shop prices and mutable unlock consumer

December 2. New native module `mw_shop_prices` provides source price lookup,
performance-category mapping, the career unlock predicate and source mutable
unlock bank operations. It is not activated in the shop UI and does not perform
purchases or install upgrades.

## Prices

`UnlockSystem.GetPerfPackageCost8017BA68` maps source Physics::Upgrades::Type
through `MapPerfPkgToUnlockable8017B7D4`: types0..6 map to entities4..10, namely
tires, brakes, chassis, transmission, engine, induction and NOS. Invalid types
map0. The cost function ignores its filter/car arguments in this observed USA
implementation; no per-car price multiplier is inferred.

`LookupFEPartInfo8017B850` resolves class frontend/85885722, enumerates its
collections and compares **direct** Instance.GetParent with the original
StringToKey("carparts")/97D6F4E0. It matches entity field3B874697 and the first
matching level in array1002EA65. The original source type is FECarPartInfo:
three words containing level, an uninterpreted word+4 and float cost+8.
GetPerfPackageCost truncates the selected float with fctiwz; a missing row
returns the original zero default. The native API distinguishes a found zero
row from a miss for caller diagnostics. Neither means the item is purchasable.

`build_shop_prices.py` pins original ATTRIBUTES, FE_ATTRIB and DOL hashes,
checks original typed field byte ranges, and exports all21direct carparts
categories/125rows. This includes visual parts as well as performance packages.
The uninterpreted row word is preserved, not assigned a guessed meaning.
NSP1 is128header bytes plus16bytes per row, with original hashes, full size and
payload CRC. Native open rejects bad size/order/duplicates, unsupported levels,
NaN/negative/out-of-signed-conversion-range prices. No original price table is
embedded in authored source.

Private packet: `/workspace/port-research/parts-shop/source-prices-v1/shop-prices.nsp`.
It is2,128bytes, SHA256
`673183289c17a6640a80cc370b74f558f7d4202f241003f6e8a46aac368eb4a2`.
Parent integration may add a private stager mapping to this path after the
shop owner is ready. The generated manifest contains original data and stays
private.

## Actual career availability

`CareerUnlocker.IsUnlockableUnlocked8017A6B8` reads the signed first byte of
TheUnlockData80473AC4[entity*8], global8041EEB0, active profile+E8 bit14 and
profile+9118. Its ordinary result accepts a source requested level at/below the
actual signed unlock level, or the actual bypass flags. When the original
include-backroom argument is true, the next level also qualifies; when the
unsigned stored level equals gMaxPartLevels80473C8C[entity], source levels up
to7 qualify. This predicate does not prove that the separate backroom frontend
is currently available or that a given car supports the requested part.

`mw_shop_unlock_default` reconstructs DefaultUnlockData80179724: clears57
eight-byte records and57maximum bytes, then sets the original sparse category
maximums. `mw_shop_unlock_apply` reconstructs UnlockUnlockableThing801797C4:
negative input level clamps0, stored values use the low byte, filter bit1 takes
precedence over bit2, and the original selected bytes are overwritten. It does
not invent max/increment semantics. `mw_shop_career_state` supplies the exact
signed career byte plus maximum and explicit actual bypass flags to the
predicate. No Blacklist-number-to-part-level rule is guessed.

These are real mutable state operations, but the game still needs actual
career/script unlock-command delivery, source order and save/reload ownership.
The default bank alone is not the fully admitted bin15 unlock state.

## Award command consumer

mw_shop_award_upgrade now reproduces AwardUnlockUpgrade8017C528 and its
case-sensitive type mapper8017C4C0. Supplied gameplay field3C2FDAAB selects
the original part category, D267FACC supplies the level, and the command uses
career filter2. Decals level1/2/3 maps to entity44/46/48; other levels retain
the generic decals entity50. Unknown strings are completed no-ops.

An additional140unchanged-original executions compare the complete513-byte
unlock bank/maxima after each command, including all18known categories,
unknown/case-mismatched names and signed/byte-boundary levels. GetFieldData
is an explicit supplied typed-field boundary; mapping, bStrCmp, dispatch and
the actual bank mutation execute original instructions. Zero mismatches.
Report: source-prices-v1/award-verification.json. This does not yet deliver
the commands from live EEnterBin/reward events or persist them in NPS.
Original bin entry also invokes ClearAllNewStatus before its ordered baseline
awards; do not reconstruct those effects by simply taking a maximum level.

## Verification and limits

`verify_shop_prices.py` passes125source-row comparisons and99unchanged-original
performance cost executions. Original MapPerfPkgToUnlockable, branch, float
load and fctiwz execute unchanged; collection lookup is an explicit supplied
source-provenanced row boundary. It also executes the entire original career
unlock predicate in5,040cases and default/apply bank code in4,105cases, comparing
all513original bank/maximum bytes after each command. Reset's memset is an
explicit external ownership boundary; original assignment/apply code executes
unchanged. All comparisons have zero mismatches.

`tests/test_shop_prices.py` passes strict host compilation and ASan/UBSan for
quote/truncation, missing rows, mapping, corruption, malformed floats, atomic
rejection, signed unlock predicates and mutable bank operations.

Still required for a working faithful shop: live original unlock producers and
persistence, car/part compatibility, active ride/backroom checks, original
purchase/installation transaction, rendering the selected part and exporting
the corresponding upgraded physical profile. Presetride levels must **not**
be used as RefSpec indexes; the separately documented PUPartNode interpolation
producer is still required. This module does not relax that restriction.
