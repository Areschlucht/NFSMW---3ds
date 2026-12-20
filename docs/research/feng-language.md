# Original English localization for the authored frontend

`build_feng_language.py` converts the supplied English text bank into `NLL1`,
retaining all 4,464 original label hashes and decoded Unicode strings. It does
not replace missing labels, translate text or add content. The source is pinned
to SHA256 `fda4935491869ddaa3eba335c3425aa9cbc8fcbd82a58a20f7334ecbbbd8fa4a`.

The original bank is a `0x39000` language chunk. Its histogram and sorted label
table are decoded before conversion. This matters for the 123 packed strings
containing bytes above ASCII: interpreting the bank as UTF-8 or replacing those
bytes would change the original text. The original histogram decoder at
`8015cebc..8015cf70` is the reference. Its zero-lookup branch retains the input
byte, unlike the recovered C++ implementation; the converter follows the binary.

The 64-byte NLL1 header contains version, total length, CRC, row count/stride,
string offset and original bank identity. Each sorted 12-byte row stores the
original hash, absolute string offset and Unicode length. Strings are complete
little-endian UTF16 with terminators. The runtime validates extents, exact
contiguous storage, ordering, terminators, identity and checksum before opening
a borrowed view. Lookup copies to caller-owned native UTF16. Missing labels and
short buffers preserve both output and length. They do not become guessed text.

`verify_feng_language.py` compares all 4,464 decoded strings against unmodified
original instructions with the supplied histogram. There are zero code-unit
mismatches, including non-ASCII packed strings. It also checks every short
output buffer, 500 missing labels and 394,143 truncated/structurally malformed
packs with output preservation. This tests histogram conversion and lookup,
not markup, font layout, rendering or menu behavior.

Private conversion output:
`/workspace/port-research/feng-resources-20261212/english.nll`, 394,136 bytes,
SHA256 `05236c89ff3c5ce306e78d150e0372e1d854a5d677f30869ab861987a5869fd9`.
Keep original text and converted banks outside source Git.
