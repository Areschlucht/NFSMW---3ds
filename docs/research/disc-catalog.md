# USA GameCube source inventory

From the repository root with the private research workspace mounted, run

```sh
python3 tools/catalog_disc.py ../port-research ../attachments dist/career-integration-install/3ds/nfsmw-rockport /tmp/disc-index
```

The audit checks all eight items against the supplied extracted file list,
47 part hashes against the manifests and reassembled bytes, and the four
complete archive hashes. It validates the USA executable and directory
revision. No independent full-disc image comparison has been made.

Use archive.csv to locate payloads by archive, byte offset and byte count.
The ZDIR byte offset distinguishes all 1,363 records. Never key by name hash
alone. DYNTEX, GAMEPLAY and LANGUAGETEXTURES have multiple records.
The 87 zero-length entries are included as listed. The .partial archive
names in the research workspace are hard links and are not extra inputs.

1,077 records have candidate paths based on the executable, earlier manifests,
asset strings and path templates checked against the directory hash. A match
does not establish the original spelling or the runtime selection rule.
Content hints include internal labels and development paths, which can differ
from the archive path. The remaining 286 entries still have physical locations
and checksums. Treat embedded files within bundles as a separate indexing task.

runtime.csv checks the 4,603 staged manifest files. Conversions can combine
or split sources. This is not a one-to-one mapping or evidence that gameplay
uses every staged asset. For each feature trace the source record through the
converter to the runtime consumer and test it in-game.

## Nested records

After the first pass, run the following in the same workspace. The HUFF
reference requires the pinned decoder and Unicorn in the toolchain directory.

```sh
PYTHONPATH=../toolchains/python-deps python3 tools/catalog_nested.py ../attachments ../port-research /tmp/disc-index
```

Join tables by zdir_offset (byte offset in ZDIR.BIN). In coverage.csv the
container field includes three additional BUN/LZC counterpart path candidates.
Names beginning with # are unresolved hashes. uploads.csv lists available
uploads and the internal files in whole-game-metadata.zip. The five early
Part01 through Part05 ZIPs were unavailable for inspection. All 47 later
archive parts are present and match the original part manifests.

In chunks.csv each @ offset is relative to the parent buffer. A decoded
step changes the coordinate system. Chunk rows are structural records,
not individual files. Leaf payloads are not necessarily decoded. Opaque means
the reader could not classify the structure. Empty means the directory
listed zero bytes. Specialized formats require their own reader.

ui-packages.csv lists 291 occurrences of 155 distinct FEng packages.
References are strings found in the package, not proof of active use.
sections.csv covers 997 Rockport stream sections. music-segments.csv
records segment boundaries for five MPF/MUS pairs. These are not song counts.
bank-streams.csv joins the existing decoded sound bank inventory by source
hash and ZDIR offset, and checks each decoded WAV hash. Its checksums refer
to decoded WAVs. Runtime files are a separate inventory. No runtime or
hardware behavior is verified by this scan.
