# Original performance-upgrade blending

December2 recovery adds `mw_upgrade_blend`, a bounded numerical producer for
source performance-level normalization, endpoint selection and typed field
interpolation. It does not install a performance package or mutate the source
Attrib collection graph, and is not connected to the live shop yet.

## Level and endpoint policy

ApplyPreset80222A80 first queries the actual maximum for each of seven source
part categories. GetMaxLevel80222F20 reads an explicit pvehicle maximum-level
attribute from its part-map; it does not calculate the maximum from the length
of its component-reference array. Categories with maximum<=0 are skipped.
ApplyPreset80222BE0..80222BF4 selects min(actualMaximum,presetLevel).

SetLevel802235BC compares the current level first. Equal levels succeed without
change. A changed requested level<=0 routes to DownGradeInternal80222C58.
A positive level requires maximum>0 and requested<=maximum. The original signed
integer conversions and fdivs80223648..80223694 produce fraction=level/maximum.

UpgradeInternal80223024 verifies an actual RefSpec array with length>1.
At8022314C..8022315C, exactly three references select lower slot1 and upper
slot2. Every other accepted length selects slots0 and1. In particular, a
preset level3 on a component whose actual maximum is1 means fraction1 with
those same endpoint indices; it does not authorize reference-array index3.

PUPartNode80221E54 starts from the lower reference. Its branch at80221E8C uses
the upper reference directly for fraction>=1. Fractions<=0 retain the lower
reference. For an interior fraction it creates a mutable copy and iterates
the upper instance's attributes. The native plan explicitly marks direct upper
selection at fraction1, so callers must preserve the original endpoint fields
instead of unnecessarily blending them (including signed zeros and types).

## Field arithmetic

The constructor compares actual attribute type keys and skips mismatches.
It uses the maximum endpoint attribute length, with a missing element supplying
the original zero default, and dispatches only these recovered numeric types:

| Type | Original BlendParts | Native arithmetic |
| --- | --- | --- |
| float | 80229FE8 | fma(lower,rounded(1-fraction),rounded(upper*fraction)) |
| signed int | 8022A110 | same after signed-int-to-float; truncate result toward zero |
| AxlePair | 802219A0 | same float operation separately for both axle values |

The native scalar and axle helpers accept NULL endpoint elements for the source
zero default. They validate finite values and preserve output on rejection.
The int helper rejects out-of-range conversion rather than claiming source
FPSCR/fctiwz-indefinite behavior. These helpers implement field arithmetic;
they do not decide inherited iterator membership, type compatibility or element
counts for a complete vehicle collection. Unknown types must not be copied as
if supported just because the field blend API exists.

## Evidence and remaining installation work

`tools/verify_upgrade_blend.py` compares1024normalization/endpoint/preset plans
and3072complete original BlendParts executions with zero mismatches. It runs
unchanged original direct-scalar access branches and field arithmetic. Indexed
Attrib element lookup is an explicit supplied-data ownership boundary. Private
report: `parts-shop/upgrade-blend-reference.json` under port-research.
`tests/test_upgrade_blend.py` passes strict host compilation and ASan/UBSan,
including incorrect-index prevention, downgrade/no-op/refusal policies, missing
elements, integer truncation and transactional malformed-input rejection.

A usable shop still needs actual part-map/reference resolution, full mutable
Attrib graph construction/iteration, source multi-category mutation/commit
ordering, actual unlock-command delivery/persistence, inventory/economy commit,
visual parts and rebuilding matching upgraded physics. The original collection
operations at8022324C..802235A0 are not implemented by this numerical helper.
No upgraded NVR or player save was generated or modified, and no purchase or
runtime admission restriction was relaxed by this work.
