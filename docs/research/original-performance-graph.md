# Original interior performance component graph

`tools/vehicle_upgrade_graph.py` supplies a `VehicleAttributes`-compatible
interpreted database for actual installed performance levels. It resolves the
original pvehicle part map, explicit maximum level and reference endpoints via
the previously recovered source map and native level plan. A stock selection
retains reference0. A maximum-level selection retains the original upper
reference directly, including every field bit and source identity. Interior
levels construct a derived mutable component; they are not reference-array
indices or multipliers applied to exported vehicle statistics.

## The observed source schema specialization

The original `PUPartNode` constructor80221E54 initializes from the lower
reference. For fraction>=1 it selects the upper reference directly; fraction<=0
retains the lower. Interior fractions clone the lower collection and iterate
the upper collection. For every field it compares the two resolved type keys,
takes the maximum attribute length, requests that count on the mutable result,
and dispatches original Float/Int32/AxlePair element blending. An element beyond
an endpoint's length supplies the original zero default. The recovered native
numeric functions preserve source float operation order and integer conversion.

The generic source iterator visits the collection's optional hash entries and
the class layout entries. The seven actual component classes—tires, brakes,
chassis, transmission, engine, induction and NOS—have **only required numeric
layout fields**. Their487original component collections all have zero optional
entries. Float and AxlePair are the actual field types in these schemas. The
graph producer verifies this specialization before producing an interior
component. It refuses optional or unsupported schemas rather than claiming a
general Attrib heap/iterator implementation. Int32 uses the separately recovered
native integer consumer if an admitted numeric schema supplies it.

The generic constructor requests `Add` before its unsupported-type logging
branch. Consequently, silently skipping every unknown field would not be a
verified implementation of arbitrary Attrib classes. This specialization never
reaches that branch on the observed performance schemas.

## Export interface and identity

Use `with PerformanceGraph(attributes, dol, physical_profile, levels) as g:`.
All seven role names must appear in `levels`. `g.db` implements `find`,
`field_value` and `fields`, while retaining the original database's immutable
`raw` bytes and source hash. `g.indices` supplies the analysis-reference indices
expected by existing exporters; interior components are explicitly placed into
the interpreted physical role's slot0. `g.plan` records source maxima,
endpoints, normalized float bits and effective component identities.

Derived fields have `stream='native-derived'`, no original file offset or
original byte claim, and include both original endpoint provenance records.
Required field owners and the overridden physical reference owner point to the
native derived identity. Original source buffers and schema objects are not
modified.

The source mutable collection name/key comes from process-dependent
`GenerateUniqueKey`; this exporter does not claim that transient identity is
reproduced. It uses a deterministic native key derived from physical key, role
and installed level, checked for collision against the original class. This
identity is independent of the other six installed levels, so different role
profiles can be composed and checked without changing unrelated component IDs.

## Verification

`verify_upgrade_graph.py` executes the complete original PUPartNode constructor
and complete original Float/Int32/AxlePair BlendParts bodies. Typed Attrib
instance construction, iteration, attribute access and allocation are explicit
ownership boundaries. No numeric field result is supplied by the callbacks.
The original constructor's fraction branches, type/count checks, Add requests
and element-loop arithmetic execute unchanged.

The actual source starter profiles—career-start BMW, Cobalt SS, GTI, IS300 and
Punto—passed all99positive installed package levels:844fields and1296elements,
with zero bit mismatches. Endpoint cases also confirmed direct upper selection
without cloning or Add requests. Private report:
`/workspace/port-research/parts-shop/interior-graph-v1/verification.json`.

`test_upgrade_graph.py` verifies stock identity, direct-maximum identity,
interior provenance, independent component identities when another role changes,
rejection of unsupported schemas and endpoint misuse, and cleanup/source
preservation after invalid installed-level rejection.

This is an offline source component producer. Runtime profile export/admission,
installed-level save ownership and wallet/purchase transactions remain separate
consumers. It does not activate a live shop or establish whole-game handling
trajectory parity by itself.
