# Original GameCube memory-card locale reader

`mw_memcard_locale` reads the supplied original `LOCALE_ENGLISH.loc` directly
and copies strings by their original small integer IDs into native UTF16. It
does not add text, alter wording, format placeholders or implement save/delete
workflows. The original source asset is privately staged as
`frontend-original/card-english.loc`; no original strings are embedded in C or
committed as a replacement asset.

The supported original file is 5,624 bytes, SHA256
`7d6011941609a0f2c77ba2be53ed0af3a6cfb1a02306628dccafdb21461b8df8`, CRC32
`6944020a`. Open pins that size/CRC and validates the original tables, index
ordering, string offsets, UTF16 termination and surrogate pairing. The caller
retains immutable source storage. Failed opens preserve the previous view.

The file consists of:

- `LOCH` at offset0, 20 bytes: index offset20, original version/flags1, one
  locale and current language0, followed by that locale's offset196.
- `LOCI` at offset20, 176 bytes: 40 entries, each an original little-endian
  unsigned16 string ID and unsigned16 string ordinal.
- `LOCL` at offset196, 5,428 bytes: language0, count40, 40 little-endian32
  string offsets relative to this chunk, then original UTF16LE strings.

These are not localization hashes. ID37 is the original delete-file
confirmation prompt; IDs11 and12 are the source yes/no labels. Their actual
dialog order/default-selection policy belongs to the original memory-card
controller, not the locale reader. Nonbreaking spaces, trailing spaces, quotes
and percent placeholders are preserved rather than normalized.

`mw_memcard_locale_copy` takes capacity including the terminator and publishes
length excluding it. Missing IDs, short capacity, unsupported IDs outside the
16-bit index domain, or overlapping source/output/length buffers fail without
changing either destination or length. The reader performs no allocation or
I/O and requires no original pointer fixups.

## Original executable verification

`tools/verify_memcard_locale.py` executes the shipped original functions:

- `LOCALE_create` `8039944c..80399560`, which converts string code units in
  place into the GameCube's native big-endian order.
- `LOCALE_setstate` `80399254..8039926c`, selecting language0.
- `LOCALE_getstrA` `80399310..8039944c`, with original `getstringidbyindex`
  and `bsearch`, to obtain each original returned string pointer.

The portable reader leaves source bytes untouched and decodes each unit on
copy, producing the same native character values. All 40 strings, totaling
2,545 UTF16 units, match the original reader exactly. Three missing-ID cases
also agree. The reference does not substitute an index lookup or string getter.

A standalone ASan/UBSan harness additionally rejects all 5,624 shorter file
prefixes and 5,624 single-byte corruptions while preserving the previous open
view, plus 2,585 undersized-copy cases and source/destination overlap attempts.
It also checks exact-capacity success and untouched output guards. Private
results are in
`/workspace/port-research/frontend-fng-layout-20261212/memcard-locale-verification.json`.

```sh
PYTHONPATH=/path/to/python-deps python tools/verify_memcard_locale.py \
  --dol /private/Speed.dol --locale /private/LOCALE_ENGLISH.loc \
  --output /private/memcard-locale-verification.json
```

This verifies original text retrieval. It does not establish that the current
3DS alias/profile workflow, dialog formatting or memory-card operations match
the original game.
