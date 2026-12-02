# Applying original baseline part awards

`mw_shop_awards` closes the gap between the ordered baseline key plan and the
recovered mutable part-unlock consumer. It resolves a source key to the actual
upgrade-type string and signed level, clears new-status markers, then calls
`mw_shop_award_upgrade` in the original array order on a trial bank. The complete
bank publishes only after all referenced records resolve. A missing late record
or mismatched source revision preserves the output; in-place publication is
also supported.

`build_shop_awards.py` rebuilds the baseline arrays and reparses the pinned
GAMEPLAY/ATTRIBUTES/Speed.dol sources rather than trusting saved analysis rows.
It follows inherited typed fields and checks their original byte provenance.
EAwardUpgrade801D497C takes the part path when its award-category pointer is
nonnull; the 73 source baseline records resolve to 49 visual and 24 physics
records. The exporter admits only these observed categories. Type field
3C2FDAAB and signed level D267FACC feed AwardUnlockUpgrade8017C528. Its separate
car-award branch is not implemented or coerced into a part award here.

Private packet:
`/workspace/port-research/parts-shop/source-awards-v1/shop-awards.nsa`, 1,811 bytes,
SHA256 `5dec7e5331a4e961464ed5c1f9a3590159a8ffcb23c54e42377b5acf0ef1beb9`.
NSA1 has a 128-byte source-bound header, sorted 16-byte key/string-offset/level
records and bounded terminated ASCII type strings. The source hashes must match
the baseline packet at application. The private runtime stager includes it.

## Verification

The extended `verify_shop_baseline.py --awards ...` passes the existing 272
original dispatch/full-bank cases and 32 actual award-bank comparisons: each
of 16 bins starts from an independent random bank, followed by cumulative
16-to-1 progression from the original default bank. All 513 original mutable
bank/maxima bytes match after every bin. The 73 native key/type/level lookups
also match the fresh original export.

The reference executes the unchanged original inner EEnterBin dispatch,
ClearAllNewStatus and ordered AwardUnlockUpgrade calls. Attribute lookup and
the classification of the typed part record are explicit source-data boundaries;
this is not a full gameplay manager or general EAwardUpgrade execution.

ASan/UBSan tests check packet truncation/corruption, missing keys, signed-level
decoding, output preservation after a late missing record, source mismatch and
in-place publication.

## Remaining live integration

This module does not decide when EEnterBin is admitted, mutate a career bin,
reconstruct an old save's award history, or save the unlock bank in NPS. The
actual career transaction and save ownership must consume it before purchases
are activated. Compatible part selection, installation and the resulting
source vehicle attribute profile remain separate. This does not make the
current parts-shop placeholder a working purchase menu.
