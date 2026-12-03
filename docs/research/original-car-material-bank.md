# Original car harmonic material bank

`tools/build_car_harmonic_materials.py` packages the 156 source-executed material caches from the verified USA executable into private NHM1 data. This supplies the actual 18 float coefficients and four packed state words to `mw_original_car_harmonic`; it does not invent a material from a name or substitute a paint for unresolved CARSKIN.

The builder checks executable identity, coefficient-routine code identity, capture identity, unique source material keys/names, and finite coefficients. The capture was produced with executable static defaults. Runtime paint customization and later coefficient updates still require their source producers.

NHM1 is little endian: 96-byte header (`NHM1`, version 1, total bytes, CRC32 of bytes 16 onward, record count, stride 128, two reserved zero words, executable SHA256, capture SHA256). Each 128-byte row holds source material key at 0, NUL-padded ASCII name at 4 (32 bytes), original cache's 18 float words at 36, four state words at 108, and reserved zero at 124. All 22 cache words are individually endian converted from the original capture. The first two state words are source cache offsets 0x48/0x4C, the packed TEV K0/K1 RGBA values. Their integer byte ordering must be explicitly converted when a renderer uses ABGR packing.

`mw_car_harmonic_materials_open/get/find` performs bounded, CRC-checked admission without allocation. The bank retains the caller's backing bytes; row names point into those bytes, whereas returned coefficient/state values are copied. The source material key is the lookup key. Missing keys return failure with no guessed fallback. The parser's structural/CRC checks are not a cryptographic authenticity claim; private staging owns source provenance.

Validation compares all 156 native rows byte-for-byte to the original big-endian cache capture, then tests native admission and malformed records under ASan/UBSan. Run `python tests/test_car_harmonic_materials.py PRIVATE_NHM PRIVATE_CACHE_JSON`. No game-derived cache data is included in this repository.
