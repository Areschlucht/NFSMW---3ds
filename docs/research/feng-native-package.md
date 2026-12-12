# Native original FEng package views

`mw_feng_package` reads the original decoded little-endian FNG payload directly.
It does not replace original art, rewrite the layout, allocate memory, perform
I/O, execute scripts or fix up original C++ pointers. The source buffer remains
borrowed and immutable. All public outputs are preserved if an operation fails.

The reader exposes:

- Original package name, path, flags and resource/object/root/button counts.
- Resource requests with their package-local ID, type and original filename.
- Object GUIDs, parent GUIDs, flags, resource indices and complete static data.
- Bounded raw object tags for later text, localization and image consumers.
- Script ID, length, flags, chain target and borrowed track/key views.
- Decoded key timestamps and four caller-owned native-endian value words.

There is no heap-backed object tree. Open validates the entire supported
structure before publishing the borrowed view. Resource strings, chunk/tag
extents, declared counts, unique types/GUIDs, earlier-group parent references,
resource indices, static data sizes, known floating-point fields, track field
offsets and key strides are checked. Fields are decoded by byte reads, so
unaligned source payloads are not treated as aligned native structs. Maximum
input size is 64 MiB, maximum item count is 65,536, and maximum object count is
4,096 (the supplied corpus's largest package has 373 objects). Parent lookup
scans earlier objects to avoid allocating a lookup table; this is a loader,
not a per-frame traversal cache.

The supported version is stripped FEng `0x20000`. Unknown object tags or script
patch forms are rejected, rather than silently interpreted. Package response
and target chunks, and non-script object children, remain bounded opaque bytes;
they are not executed. The reader does not establish source identity or replace
the upstream asset hash checks: callers still select the validated USA files.

Script time remains in original integer time units, **1,200 per second**. The
`To` offset uses the first payload byte times four, matching the original
executable's unswapped halfword load rather than the inaccurate recovered source
expression. `mw_feng_track_key` preserves base and delta values as stored; it
does not convert them into presumed absolute keys. A caller can materialize
`MwFengKey` arrays for the separate original interpolation helper.

## Verification

`tools/verify_feng_package.py` compares all exposed fields against the separate
Python FNG extraction for all **99 unique supplied packages**. This covered
1,678 resource requests, 11,495 objects, 31,036 scripts, 41,151 tracks and
73,086 keys, including raw static bytes and every key's timestamp/value words.

The standalone C harness visits the borrowed views and checks malformed input
under AddressSanitizer and UndefinedBehaviorSanitizer. It rejects every shorter
prefix of each original file, overflowing root/child extents, resource count and
string offset corruption, invalid resource indices, nonfinite static data,
duplicate GUIDs, self-parent references and invalid key parameter sizes. Failed
operations preserve an existing package/view/output value. The private run's
report is `/workspace/port-research/frontend-fng-layout-20261212/native-package-verification.json`.

Reproduce without committing original data:

```sh
python tools/verify_feng_package.py /private/decoded-fngs --sanitize \
  --output /private/native-package-verification.json
```

This is the native reader needed by an original UI renderer. INIT execution,
event dispatch, inherited library objects, transforms, visibility, resource
loading, font rendering and original menu controller behavior are separate
consumers. Parsing all packages does not establish that the current game's
menus are rendered or function exactly like the original.
