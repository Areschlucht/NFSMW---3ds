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
