# Original FEng static state and script-field application

`mw_feng_state` connects the bounded native FNG reader, original key evaluator
and native `MwFengObjectData` transform input. It copies every original static
32-bit little-endian word into native state, including type-specific/image data
beyond the 68-byte base. It never casts an unaligned file payload to a C struct.

A caller can select an original script by ID and evaluate its tracks at an
explicit original time value. The caller supplies both a complete staging
buffer and key scratch large enough for the largest individual track. Tracks
are materialized from original key bytes and applied in original order to the
staged state at their original offsets. Only a wholly successful script commits
to the published output. Unsupported math or a failed later track preserves
the previous complete state, even if an earlier track changed staging.

`mw_feng_state_initialize` performs the numeric package-load initialization:
copy static state, find script `0x001744b3` (INIT), and evaluate each track at
time zero. This ordering is confirmed by original
`FEPackageReader::ReadObjectChunk` at `8018c490..8018c4f8`: it looks up that ID,
sets the selected script, stores `CurTime=0`, and calls `FEKeyInterp` with time
zero for each track when loading a non-library object. Missing INIT is reported
explicitly rather than creating a guessed default script.

The original `FEInterpLinear` and `FEInterpNone` script wrappers sign-extend the
stored LongOffset byte before multiplying by four (`801823fc..80182408` and
`80183230..8018323c`). Every supplied track offset is at most 132 bytes. The
bridge rejects negative original offset encodings and scripts exceeding the
original 8-bit track iteration range; it does not turn them into unsigned
writes elsewhere in memory. All regular writes are also bounded by the actual
object data size. It does not infer a field's semantics from its offset: the
original parameter type defines the evaluator, and the original validated
offset selects its destination words.

The application returns explicit invalid, unsupported, missing-script and
insufficient-scratch results. Unknown key interpolation/math providers remain
unsupported through `mw_feng_key_evaluate`. Library reference objects are not
initialized because their inherited state has not been resolved. Source object
bytes, published state, staging and key storage must remain disjoint. The
original source buffer remains borrowed and immutable. Math providers must not
mutate those buffers. Scratch may change on failure; published state does not.

The original script time base remains 1,200 units per second. This helper does
not advance time, loop scripts, dispatch events, follow script chains, change
visibility, invoke list-cell/controller callbacks or choose menu actions.
`mw_feng_state_object_data` copies the base state for the separate original
transform helper. Package-load list/code-list setup and their callbacks are
outside this numeric state boundary.

## Verification

`tools/verify_feng_state.py` executes the unmodified original reader's INIT loop
`8018c4b0..8018c4f8` and the real script/object `FEKeyInterp` wrapper at
`80182288`. Each original track is represented with its actual parameter size,
interpolation, time, base/delta keys and field offset. Comparison covers the
complete resulting object data, including untouched type-specific words. This
is stronger than checking independent field results without the original
destination-offset consumer.

The recorded corpus run compares all 99 unique original FNG packages and all
11,495 object INIT states (10,848 INIT tracks), plus 300 selected non-INIT
script instants at start, interior and endpoint times. There were zero state
bit mismatches or unsupported cases. With `--native-math`, all application
math runs in the native providers bound to the converted original NMT1 table;
the oracle still executes the unmodified original numeric providers. Without
that flag, explicit original-math callbacks provide a narrower evaluator
boundary for research. The recorded run uses fully native math.

A standalone C harness runs with AddressSanitizer and UndefinedBehaviorSanitizer
and checks guard bytes, short buffers/key scratch, overlap rejection, missing
scripts and rollback after the second track is deliberately made unsupported.
All 11,495 objects pass those initialization checks, and 85 packages provide
multi-track INIT cases for the deliberate failed-second-track rollback check.
Private results are written to
`/workspace/port-research/frontend-fng-layout-20261212/native-state-verification.json`.
No original data or executable instruction bytes are copied into source Git.

```sh
PYTHONPATH=/path/to/python-deps python tools/verify_feng_state.py \
  --dol /private/Speed.dol --directory /private/decoded-fngs \
  --dolphin-reference /private/pinned-dolphin-reference \
  --native-math \
  --output /private/native-state-verification.json
```

This verifies numeric object initialization and selected script field writes.
It does not establish a complete FEng lifecycle, authored menu flow, rendered
UI, or hardware frame rate.
