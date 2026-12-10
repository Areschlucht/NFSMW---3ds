# Original frontend car reflection maps

The ordinary car material's texture1 override has four original images already
present in the supplied DYNTEX bank. These are the source garage car-selection
environment maps. They are distinct from the dynamic ingame SphereMap and the
separate lights-only SpecularMap. No static sky replacement is needed for this
frontend branch.

| Source garage type | Source prefix | Source platform | Texture key |
| --- | --- | --- | --- |
| 1 | QRACE | PLATFORMCRIB | 45AF4DA7 |
| 2 | CAREER | CAREER_SAFEHOUSE | F71430ED |
| 3 | CSHOP | CUSTOMIZATION_SHOP | F17FE458 |
| 4 | CSHOP | CUSTOMIZATION_SHOP_BACKROOM | F17FE458 |
| 5 | CARLOT | CAR_LOT | 3F9E1600 |

The source texture name is the prefix followed by `_CARSELECTENVMAP`. Current
native platform indices0..3 correspond to source garage types1,2,3,5; callers
must not pass the native index as the source garage type. The small immutable
`mw_car_frontend_environment` module returns the source prefix, name, key,
platform path and relative native texture path for source types1..5. Types3/4
intentionally share one texture. Unsupported types reject without modifying
the descriptor; the caller must clear an unavailable override rather than
retaining another garage's texture. Leaving the frontend also requires the
actual renderer to switch back to the source ingame environment producer.

## Source execution and assets

`GetGaragePrefixFromType801346E0..80134758` and
`GetGarageNameFromType80134650..801346DC` are executed from the pinned original
DOL. The complete `EnvMapTextureLoadedCallback800FEAE4..800FEB60` then executes
its real manager getter, garage type/prefix lookup, original
`bStringHash80062ECC..80062EF8` and store to
`pTextureInfoCarSelectEnvMap8041AC48`. The simple `%s_%s` formatting operation and
the lookup in an initialized texture bank are explicit reference boundary
hooks. They do not execute the asynchronous loader, package lifetime or actual
texture GPU binding. All11 source callback cases, including all five source
garage types and signed invalid boundaries, match the native descriptor API.

Original source file `GLOBAL-DYNTEX-266086400.BIN` is pinned to SHA256
`519ef3ece5ed45ec28341982770cbb0f2cc254b10b325835f83a60eb193191fa`.
Each selected compressed table entry is checked against its real key table,
JDLZ source packet, original texture name/key and format/dimensions. The decoder
filters the original compressed table before decompressing unrelated HUFF
textures. No source package headers or texture names are regenerated. The
selected source packets use CMPR at128x128, with alpha-test0/blend0. Decoded
pixels match the earlier retained PNGs and pinned per-image SHA256 values.

The four private Tex3DS outputs contain262144GPU bytes in total. Every byte
matches the separate Morton/ABGR converter. This establishes native transport
of the existing decoded source pixels; it is not original-console texture
sampling or final material pixel parity. The original source image is not
vertically flipped by the builder. The shader must apply the source normal
projection and the existing texture-coordinate transport consistently.
Full GX filtering/wrap/LOD state remains a separate renderer consumer.

## Reproduce and integrate

```sh
PYTHONPATH=tools:/workspace/toolchains/python-deps \
python tools/build_car_frontend_environments.py \
  --dol PRIVATE/Speed.dol --elf PRIVATE/original-debug.elf \
  --bank PRIVATE/GLOBAL-DYNTEX-266086400.BIN \
  --decoded PRIVATE/decoded/GLOBAL-DYNTEX-266086400 \
  --output PRIVATE/frontend-environments/native-v1
```

The private output directory has `manifest.json` and `textures/KEY.t3x`.
For runtime staging, copy those four native textures into
`car-lighting/frontend-env/KEY.t3x`, matching the API's relative path.
The manifest records source DOL/debug ELF/bank identities, source manager and
callback results, texture packet/record/pixel/native hashes and byte checks.
No source pixels, original executable data or generated texture files enter Git.

Strict host compilation/source comparison and pinned ARMv6k SDK syntax checks
cover the descriptor API. Actual menu reflection/material rendering is owned
by the main renderer integration and is not completed by this asset module.
