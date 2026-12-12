# Original FEng layout and animation extraction

`tools/frontend_fng_layout.py` decodes the authored object hierarchy, resource
requests, static transforms and per-object animation tracks from the supplied
USA GameCube decoded FNG packages. It creates no replacement artwork or guessed
layout. Keep its JSON output private: it contains original asset data.

The definitions come from the recovered `FEPackageReader.cpp`,
`FEPackageChunks.h`, `FEObject.h`, `FETypeNode.h`, `FEScript.h`, `FEKeyTrack.h`,
`FETypes.h`, and `FEEvent.h` in the upstream reference checkout at
`80993f35224c61d2f1b135beba76c6f8234c7940`. The recovered reader marks several
functions UNSOLVED, so parsing agreement is not a claim of executable parity.

## Layout details that affect reproduction

* Chunk IDs and sizes and tag IDs/sizes are little endian, including on the
  GameCube. A chunk header is eight bytes; a tag header is four bytes. Lengths
  describe payloads, and nested chunks cannot escape their parent.
* `PkHd`'s object count is the number of root objects, not the number of all
  descendants. All 99 unique original packages agree with this distinction.
* `RsRq` begins with a request count and has 24-byte records; `pFilename` is an
  offset into `RsNm`. Object resource indices are zero based; `0xffff` is the
  no-request/inherited-resource sentinel.
* `ObjD` describes a GUID, parent group, object type, flags and resource index.
  Parent groups precede their children. `SA` has the type-specific static data.
  The common 68-byte base includes **signed 32-bit B, G, R, A color channels**,
  pivot XYZ, position XYZ, quaternion XYZW and size XYZ. Color is not four
  float channels and its word order is not RGBA. Image-derived data additionally
  contain two UV endpoint pairs at byte offsets 68 and 76.
* Each `Scrp` is an authored script identified by hash. `Sh` specifies duration,
  flags and track count. `FI` defines parameter type/size, interpolation/action
  and duration. **`To` uses its first payload byte as an offset in 32-bit words.**
  The UNSOLVED recovered reader incorrectly expresses this as swapped
  `Getu16(0) >> 8`. Original DOL `8018dc94..8018dca0` loads an unswapped native
  halfword, shifts right eight and stores the result: raw `07000000` means word
  offset 7, or position at byte 28. The optional original fragment check executes
  all 256 first bytes against four distinct second bytes: 1,024 cases, zero
  mismatches. Reading a little-endian u16 and shifting would misdirect all these
  position tracks into color fields.
* Each `Kd` is an array of signed 32-bit source times followed by parameter bytes.
  The first record is the base key; the remaining records are delta keys.
  `Sc` stores a chained script hash and `EV` stores event ID, target and unsigned
  source time. Parameter bytes and the separately interpreted values are retained.
  Original `cFEng::Service` at `8013400c` multiplies elapsed real seconds by
  **`1200.0f`** (constant at `803e1374`) using `fmuls` and truncates with `fctiwz`
  before calling FEngine::Update. The recovered source says `1000.0f`, which
  disagrees with the original executable. Durations such as 1600 and 4800 mean
  1⅓ and 4 seconds before per-frame truncation. These are neither milliseconds
  nor physics ticks nor frame counts. The JSON uses `time_units_per_second`,
  `length_time_units` and `time_units` rather than misleading `_ms` fields.
* Static `SA` is not the final initial screen. The original loader selects
  `FEHASH_INIT` (`0x001744b3`) and evaluates tracks at time zero before attaching
  objects to groups. Menu code, event responses, localization, hierarchy
  transforms and later scripts further affect the visible result.

## Verified extraction coverage

The private directory currently has 103 filenames representing **99 unique
original package hashes**. Four earlier scratch files duplicate PressStart,
MainMenu, MainMenu_Sub and LS_THXMovie. The exporter identifies unique coverage
by source SHA256 rather than inflating totals with these duplicate filenames.

All 99 named decoded hashes match the existing `frontend-flow/inventory.json`:

| Extracted field | Unique-original total |
| --- | ---: |
| Resource requests | 1,678 |
| Objects / root objects | 11,495 / 2,871 |
| Scripts | 31,036 |
| Tracks | 41,151 |
| Keys | 73,086 |
| Script events | 2,213 |

MainMenu has 93 objects under 37 roots, 237 scripts and 584 keys. PressStart has
33 objects under 12 roots, 86 scripts and 226 keys. No unknown `ObjD` or script
tags occur in this corpus. This does not mean every extracted feature has a
native implementation: `MsgR`, `PkgR` and `Targ` payloads are retained explicitly
as deferred chunks, not executed callbacks.

The reader checks package/chunk/tag boundaries, request/string offsets, GUID
uniqueness, existing parent groups, resource indices, static data sizes, track
counts and field write bounds, key stride, finite float values and declaration
counts. Unknown object tags or script features are exposed; library-patch
scripts are rejected clearly instead of guessing inheritance. The current
corpus contains no inherited library objects.

Run the source-only malformed-input checks:

```sh
python tests/test_frontend_fng_layout.py
```

Reproduce the private extraction using existing decoded inputs:

```sh
python tools/frontend_fng_layout.py /workspace/port-research/frontend-flow \
  /workspace/port-research/frontend-fng-layout-20261212 \
  --inventory /workspace/port-research/frontend-flow/inventory.json
```

The 15 tests include every prefix truncation of a structurally valid synthetic
package, nested overflow, tag overflow, invalid resource pointers, bad hierarchy,
duplicate GUIDs, header/track count mismatch, empty/partial keys, invalid generic
value sizes, out-of-bounds track destinations, nonfinite parameters and explicit
unknown-chunk preservation. They do not duplicate or redistribute original art.

This extraction is input to a future native layout/script renderer. It does not
yet replace the runtime UI, establish original animation timing in the native
build, or verify a visually faithful full menu flow.
