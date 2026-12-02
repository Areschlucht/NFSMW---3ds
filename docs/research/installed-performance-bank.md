# Source-derived installed performance profile bank

`mw_performance_bank` composes complete matching source physics/owner profiles
for the five actual opening physical cars from their seven installed package
levels. It uses no per-frame allocation or file I/O and does not overwrite the
factory profiles. The native result is a transactional 2,072-byte owned object
containing NVR runtime, NDP wheels, MMP mechanical, NBS rigid-body specification
and NVP chassis-owner sidecars plus the physical key and seven levels.

The caller can map those byte arrays directly to `MwDrivingAppProfile`. The
normal source driving-app admission still validates the full numeric profiles,
physical/body/chassis identities and original collision asset. The bank does
not own a purchase, wallet debit, garage selection or player save.

## Source graph and bounded composition

`build_performance_bank.py` generates each individual component level through
`PerformanceGraph` from vehicle_upgrade_graph.py, then uses the existing runtime,
wheel, rigid-body and chassis-owner exporters with that explicit database view.
The specialized graph's original constructor/type/length/arithmetic evidence
is described in original-performance-graph.md. Interior mutable component keys
are deterministic native export identities, not a claim that original transient
GenerateUniqueKey process addresses/identities have been preserved.

Every category starts from the same factory car and changes only its own
source component. The builder collects the **union** of byte offsets modified
by all levels of each category. Those sets must be disjoint across the seven
categories; overlap aborts the build. NVR, embedded NDP/MMP and NVP checksum
fields are excluded and recalculated after native composition. The rigid-body
NBS bytes must remain identical for every component variant. There is no
last-writer-wins policy or guessed overlap resolution.

This gives134individual source-level variants across five cars instead of
prebuilding every Cartesian combination. The source bank is21,476bytes:
`/workspace/port-research/parts-shop/installed-bank-v1/performance-bank.npb`,
SHA256 `25b7e5c29db1ed798c7b5624db52fef115d90fcb6f23e22b1856d23904b0ba04`.
Its source-bound header carries ATTRIBUTES, DOL and collision-bundle hashes.

NPB1 uses canonical sorted40-byte physical-profile descriptors, seven16-byte
category descriptors per profile, a16-byte descriptor for every installed level,
and sorted4-byte byte-patch entries. Factory NVR/NVP/NBS follow each profile's
patch data. The reader validates all offsets/counts, profile ordering, source
hash bindings, embedded base checksums and byte ownership before publication.
Overlapping category patches and attempts to patch checksum bytes reject even
when an outer checksum has been repaired.

## Exporter injection and factory preservation

`build_vehicle_runtime.export`, `build_vehicle_dynamics.export` and
`build_vehicle_source.export` accept an optional explicit `db=` parameter.
The supplied view must retain the exact pinned original raw bytes/hash. Runtime
passes the same view to its wheel exporter; owner export uses the same resolved
chassis. Default calls retain their prior factory behavior. No global class or
module monkeypatching is used.

`verify_profile_export_injection.py` checked all63admitted factory profiles:
default export, injected original DB and existing private NVR/NDP/MMP/NVP assets
are byte-identical. Private result:
`parts-shop/source-components-v1/factory-injection-verification.json`.

The separate build_installed_endpoint_runtime.py is a deliberately bounded
single-NVR analysis utility: stock levels select reference0, a true maximum
selects the original upper endpoint, and interior levels refuse. It is not the
full live profile-bank path and does not alter the older raw-index CLI semantics.

## Verification

The bank builder independently regenerated95fresh whole mixed recipes through
the complete source-specialized graph and exporters. All five sidecars matched
native bank composition byte for byte. Recipes include stock, every category at
its maximum, first available levels and deterministic mixed levels. The builder
also proves disjoint category-offset sets across every individual level.

ASan/UBSan tests cover all packet truncations, sampled corruption, CRC-repaired
malformed offsets/counts, cross-category overlap, stock identity, all four
checksum updates and unchanged output on rejected physical keys/levels.

`verify_performance_bank_runtime.py` then ran10actual memory-profile driving-app
cases: first-level and maximum recipes for all five starter physical profiles.
All completed1,560ticks each under ASan/UBSan on the real original static Rockport
collision world,15,600ticks in total. The fixture frees temporary profile bytes
immediately after app admission; all later physics uses the app's copied data.
Private overlays contain assembled sidecars and symlinks to original assets;
existing factory files and player saves stay untouched.

Observed first/max fixture speeds in m/s were Cobalt23.25/27.61, GTI24.91/31.03,
IS30024.06/26.37 and Punto22.65/26.06. These are checks of meaningful native
execution, not original-game trajectory or console performance claims. The BMW
career-start profile only accepts its source NOS package; six other source
maxima are0. Its two fixtures therefore retain the same ordinary powered motion.

Full report:
`/workspace/port-research/parts-shop/installed-bank-v1/runtime-sanitize/report.json`.

## Remaining ownership

The main game must still assemble/admit a complete candidate before committing
installed levels and cash together, retain the previous admitted car if that
transaction fails, and publish the admitted candidate after successful save.
The bank does not implement that economy/garage transaction. Other physical
cars, junkman/tuning effects, visual customization and a whole original-game
trajectory comparison are outside this five-car bank.
