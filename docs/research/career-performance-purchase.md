# Source-bound performance purchase and installed save recipe

The career profile now owns seven installed performance package levels for
each admitted factory garage car. `mw_career_profile_performance_quote` resolves
the actual car's physical key, compatible maximum and original price level.
`mw_career_profile_buy_performance` assembles the complete candidate runtime,
wheel, mechanical, body and owner profile, debits the source quote, changes only
the selected owned car's installed level and increments the generation in one
trial. The application must be in the actual shop, admit that complete physical
profile through real world/body checks, then save and publish the trial. Failed
physical admission or save must retain the old profile and old actor. No
callback substitutes for logical purchase.

## Original price and economic behavior

`CarCustomizeManager::GetPartPrice803B0E94` does not directly price the local
installed level. For a normal performance item it computes:

`global price/unlock level = GetMaxPackages(type) - GetNumPackages(car,type) + requested level`

`GetMaxPackages803B15A0` returns3 for types0/2/5/6 and4 for1/3/4.
`GetNumPackages803B15F0` wraps `Physics::Upgrades::GetMaxLevel80222F20` on the
actual car's pvehicle. NUP `maximum_level` is thus the required provider, not
reference-array count. The original list803B3378 enumerates local levels1
through actualMaximum, uses the mapped global level for unlock/new status,
and obtains the price through `GetPerfPackageCost8017BA68`.

`CanTradeIn803B0598` immediately returnsfalse for performance items. The
performance AddToCart path803B06D8..076C consequently has no trade-in item.
Checkout803B0C24 reads the item's complete source cost, subtracts only an actual
trade-in if present, calls `CareerSettings::SpendCash8015FDF8`, then invokes
`InstallPerfPkg803B1410`. That install stores the level in the selected
customization record's seven words at+118 (or the distinct Junkman branch for
level7). No purchased-level inventory or free reinstallation is recovered on
this path. Native purchase charges the full quote for a changed package; it
does not calculate a price delta or refund. Selecting an already installed
package is rejected without another debit.

`CanCheckout803B5AD8` compares the total with wallet cash as signed integers.
Native purchase rejects insufficient cash and cash above INT32_MAX, rather
than accepting a value the original sees as negative. Successful checkout
debits exactly once. Backroom/Junkman and stock0 purchase remain outside the
recovered normal-list transaction.

Unlock checks use the persisted actual baseline bank with ordinary normal-shop
flags and no backroom/bypass grant. Missing unlock history does not unlock a
package. Physical compatibility requires matching factory garage/catalog ecar
identity and matching NUP/NPB actual maxima for all7types. Preset reward cars
remain unavailable to this factory-only path.

## Installed ownership and NPS1 version3

A new factory profile created with the paired price/NUP/NPB sources has an
explicit known stock recipe for its actual first purchased car. Source CRCs and
a per-garage-handle mask bind installed levels. The garage factory record still
identifies base model/visual parts; these separate saved levels extend its
physical recipe. Every driving and car-switch admission must consume this
extension, not silently load stock physics after purchase.

NPS1 version3 is23,552bytes. It retains prior ledger/reward/garage offsets and
the576-byte NUB1 unlock trailer, then appends a448-byte NIP1 block at23,104.
NIP1 stores three source CRCs, a25-bit car mask and175installed-level bytes
(25cars times7types). No pointers/padding are serialized. Header+124 identifies
presence; inner and outer CRCs cover it. Levels are bounded by each actual
car's matching NUP/NPB maximum.

Actual version1 (22,528bytes) and version2 (23,104bytes) remain readable. Missing
performance state remains absent after loading/resaving. It is not silently
reconstructed as stock or made purchasable from the model name. Existing
unlock-history compatibility remains intact.

## Verification

`verify_performance_purchase.py` executes original quote/GetNumPackages/
GetMaxPackages/price arithmetic, CanTradeIn, CanCheckout, SpendCash and
InstallPerfPkg instructions against source data for the five currently
assembled physical profiles:99quotes,99no-trade-in checks,495affordability
checks and198checkout wallet/install checks, with zero mismatches. Actual
pvehicle maximum and FE-row lookup are supplied typed source boundaries.
Checkout stops before cart teardown; WriteRecordIntoPhysics and preview are
supplied success boundaries because profile graph/world admission is verified
separately. Private report:
`/workspace/port-research/parts-shop/installed-bank-v1/purchase-verification.json`.

The actual-source profile fixture runs under ASan/UBSan. It checks a first
unlocked affordable package, complete prepared sidecars, unchanged old wallet
until publication, source-cost debit, installed recipe save/reload, exact
affordability, insufficient/signed-invalid cash, locked/stock0/duplicate/unowned
rejection, output preservation, failed save recovery, v1/v2 absence preservation
and v3 source/mask/out-of-range-level corruption rejection with repaired CRCs.

## Connected application validation, December 3

The streamed application now prepares a second real driving app from the full
candidate profile, admits its body at the current native pose and source time,
persists the trial, then publishes that app and closes the old one. A rejected
save closes the candidate without publishing it. Resume admission assembles the
saved seven-level recipe rather than reopening the base stock files.

An isolated emulator Alias drove from an actual shop return spawn into its
original trigger volume; normal interaction admitted the performance menu.
The Cobalt's initial unlocked level1 brakes quote was$3100 with$4000 cash.
An empty directory at that fixture's pending-save filename forced a write
failure: the menu reported failure and the entire previous save SHA256 stayed
unchanged. After removing only that test obstruction, purchase displayed
INSTALLED and$900 cash. The saved NIP1 recipe became[0,1,0,0,0,0,0]. Repeating
the selection left the entire successful save unchanged. Resuming driving
produced a valid physical frame with the candidate app. This test uses private
fixtures; no QA Alias or save belongs in an install ZIP.

Cold career resume also exposed an initialization dependency: streaming needed
a valid camera before the first physical step, while the resume path preserved
the car pose and skipped camera reset. The application now initializes only
the missing camera at that pose before world preparation. Emulator trace
confirmed frame1, blocked0 and a valid approximately90degree FOV after resume.
This changes initialization order, not the source camera math.

The application adapter recreates the source body at the same pose for a
purchase; complete original frontend actor-lifecycle parity is not established.
The emulator checks do not prove physical-hardware performance or complete
opening-career playthrough.
The ordinary shop-price sanitizer regression also passes.

This module does not implement visual parts, Junkman/backroom economics,
preset-car graph mutation, selling, cart trade-ins or the entire career economy.
Full original gameplay/handling parity is not established by these checks.
