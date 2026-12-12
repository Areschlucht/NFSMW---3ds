# Original FEng object and group transforms

`mw_feng_transform` implements the numerical portion of the USA GameCube
`cFEngRender::MakeRenderMatrix` at `8016a8ac..8016aba8`. It accepts native
`FEObjData` fields and an optional original parent render context. It publishes
the source matrix and signed BGRA channels without allocating or drawing.

The original order is translation, pivot translation, quaternion rotation,
inverse pivot translation and scale, followed by parent-context composition.
`bMulMatrix` swaps its operands before `PSMTX44Concat`. Quaternion matrix
construction uses the original sequential subtractions, rather than combining
squared terms first. Identity multiplication is retained for signed-zero
behavior. Parent colors modulate each signed object channel with the original
`(parentByte * channel + 128) >> 8` arithmetic.

This module uses recovered arithmetic and existing original object state; it
creates no replacement layouts or assets. Input floats must be finite. Signed
color inputs are bounded to `[-32768,32767]` to prevent host integer overflow.
Outputs are transactional on rejection. A parent context requires its four
original BGRA bytes; parent clipping and its clip-object pointer remain caller
responsibilities. The native object structure is 68 bytes; borrowed FNG bytes
must be decoded before use, not cast to this structure.

`tools/verify_feng_transform.py` executes the unmodified original function and
matrix/rotation callees using the pinned supplied executable. It compares all
11,495 static objects across the 99 unique original FNGs, plus 512 synthetic
objects exercising pivots, identity and nonidentity rotations/scales, negative
colors and extra scale. Each runs with and without a parent matrix/context.
All **24,014 matrix/color results match the original bits**. The tool also
checks 39 nonfinite inputs preserve both outputs.

```sh
PYTHONPATH=/workspace/toolchains/python-deps python tools/verify_feng_transform.py \
  --dol /private/Speed.dol --fng-directory /private/decoded-fngs \
  --output /private/feng-transform-verification.json
```

This checks the transform stage, including its original matrix arithmetic. It
does not check screen-center offset, perspective/aspect adaptation, polygon
creation, clipping, sorting, source shader/blend behavior, visibility or GPU
drawing. It is a building block for the original-layout renderer, not evidence
that the current frontend UI has already been replaced.
