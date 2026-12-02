# Original per-car performance package bindings

`mw_upgrade_parts` exposes the actual pvehicle performance-package map and
ordered component references to the live shop. It distinguishes a source
installed level from an analysis RefSpec array index. The former is normalized
against an explicit original maximum attribute; it is not an array index.

## Source data and native API

The seven 28-byte entries at Speed.dol8041F080 bind source package type0..6 to
tires, brakes, chassis, transmission, engine, induction and NOS. Each entry
provides a reference field, separate maximum-level field, current-level field,
junkman field and component class. `GetPartMap802217EC` performs the original
map lookup. `GetMaxLevel80222F20` reads its explicit maximum field and returns0
when the lookup is absent; the maximum is not reference_count-1.

`build_upgrade_parts.py` fresh-parses pinned original ATTRIBUTES and Speed.dol,
follows original inherited typed fields and verifies RefSpec classes and nonnull
collection targets. Abstract pvehicle rows with no reference field stay absent.
It preserves the original null upper brake reference in rx8speedt instead of
inventing a component. An advertised positive maximum therefore does not alone
prove that a package can be resolved.

Private packet:
`/workspace/port-research/parts-shop/source-components-v1/upgrade-parts.nup`,
30,640 bytes, 665 role records and 978 ordered references, SHA256
`f83b69ad0b3f4042c342cfade0db369c06024e1648a5b55d12ede5a2aeeae336`.
All seven roles exist for the five actual opening physical profiles:
39DAE0F8 BMW career-start,5A784095 Cobalt,79054B53 GTI,5BFF2FB0 IS300 and
A6EE7A11 Punto. Of113source pvehicle collections,18abstract rows lack these
reference fields. The packet carries both original source hashes.

`mw_upgrade_parts_get` returns actual package maxima, field identities and
reference counts. `mw_upgrade_parts_reference` reads a bounded reference key.
`mw_upgrade_parts_plan` calls the already recovered level planner, resolving
its two actual endpoint keys and rejecting null endpoints. For exactly three
references those are slots1/2; other admitted arrays use0/1. Interior plans
retain both endpoints and the original float fraction; they are not installed
profiles. Equal-level no-op and downgrade plans have zero endpoint keys.

The original career-start BMW has zero maximum for six categories, while NOS
has maximum3. Other starter cars have maxima3or4. These facts come directly
from source data; a global career unlock does not override them.

## Verification

`verify_upgrade_parts.py` compares665complete original GetMaxLevel calls and
683actual endpoint/installed-level plans with the native result. The original
map lookup, type/count guards, endpoint selection, RefSpec copies and numeric
normalization execute unchanged. Typed Attrib field/element ownership is
supplied from freshly parsed original data. All comparisons pass;126missing
abstract role fields stay absent, and the null rx8speedt endpoint rejects.
Private report: `source-components-v1/verification.json`.

`test_upgrade_parts.py` runs ASan/UBSan tests for truncation, every single-byte
corruption, repaired-CRC malformed metadata, lookup/output preservation,
source maximum versus reference-count distinction, two/three-reference endpoint
policy, no-op/downgrade plans and rejected null endpoints.

## Remaining installation boundary

The existing analysis exporters' `*-level` arguments select raw reference
indices through `vehicle_export_contact.component_reference`. Stock index0
remains correct. They must not be relabeled as installed performance levels.
No existing exporter semantics or factory profile was changed here.

This map does not construct an interior mutable Attrib graph, debit cash,
save installed packages or admit upgraded driving. The original PUPartNode and
UpgradeInternal graph mutation/iteration is still required for ordinary
intermediate package levels. The separate endpoint wrapper remains limited to
stock/direct-maximum source endpoints and is not activated on main gameplay.
