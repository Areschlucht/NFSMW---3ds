# Original FEng key interpolation

`mw_feng_key_evaluate` evaluates one original animation track without allocating
or writing an object structure. The caller supplies native-endian generic words,
with the base key followed by ordered delta keys. Source time is in **1200
units per second**, established from the original `cFEng::Service` multiplier;
the recovered source's apparent millisecond convention is incorrect.

Supported parameter types are signed integer (1), float (2), float2 (3), float3
(4), quaternion XYZW (5), and signed BGRA color (6). Supported interpolation
types are none (0) and linear (1/3). Linear actions clamp (0) and loop (1) are
implemented. Action bit `0x80` is ignored here, as in standard `FEKeyInterp`;
`FEKeyInterpFast` cache/skip policy belongs to its caller. Other parameter,
interpolation or linear action types return `MW_FENG_KEY_UNSUPPORTED` rather
than inventing behavior. Invalid finite-data/size/order/time contracts return
`MW_FENG_KEY_INVALID`. All rejections preserve every output word.

Original binary comparison resolves several details that the recovered C++
does not faithfully express:

- Keys contain value data at node offset `0x10`, after the timestamp; neither
  endpoint copies nor interpolation read the timestamp as a value.
- A linear track evaluates **base plus delta**. A none track copies the selected
  key value directly. A linear track with no delta keys copies the base.
- Loop interpolation before the first or after the last delta key uses the
  original last-to-first interval. No guessed modulo is applied in this helper;
  script-time progression is a separate original system.
- Color/integer interpolation uses the source fused multiply-add with `+0.5`,
  then truncation toward zero. This also applies to negative deltas; substituting
  symmetric rounding changes fading values.
- Quaternion composition uses the source cross-product order. Interior spherical
  interpolation depends on lookup/angle-quantized `FEngACos` and `FEngSin`, plus
  `FEngSqrt` for near-aligned keys. The evaluator accepts explicit source-math
  callbacks and does not silently substitute host trigonometry. Exact-key
  quaternion composition and base-only tracks need no callbacks.
- The near-aligned quaternion branch reads the original second key, while the
  spherical branch uses its sign-corrected temporary. The evaluator preserves
  this binary behavior rather than replacing it with a textbook slerp.

Primary original functions are `FEInterpLinear` `80182420..80182a88`,
`FEInterpNone` `80183254..80183314`, key search `80183678..80183768`,
integer/float/vector/color interpolation in `80182a88..80183214`, and quaternion
interpolation `80182b98..801830b4`. The bounded verifier executes these unmodified
instructions against caller-supplied synthetic tracks and decoded original
tracks. Quaternion scalar callbacks execute original `FEngACos`, `FEngSin` and
`FEngSqrt`, with the existing pinned external reciprocal-square-root reference.
It copies no executable or lookup data into the native source.

On 12 December 2026, 600 synthetic tracks produced 9,222 comparisons and the
first 4,000 authored tracks produced 13,134 comparisons, all bit exact across
all six parameter types, including arbitrary-axis quaternion composition and
both spherical and near-aligned interpolation. Fifteen invalid/unsupported
cases check output
preservation, missing quaternion providers, malformed sizes/order, nonfinite
float data, time bounds and null arguments. Reproduce with private inputs:

```sh
PYTHONPATH=/workspace/toolchains/python-deps python tools/verify_feng_key.py \
  /path/to/Speed.dol /path/to/pinned/dolphin/reference \
  --cases 600 --layouts /private/decoded-fng-json --authored-limit 4000 \
  --output /private/feng-key-verification.json
```

This verifies the numeric track evaluator within the existing offline PPC/Gekko
model, not a console trace. It does not implement script selection, time
advancement, chaining, event/message handling, parent transforms or rendering.
The original menu as a whole is not thereby verified. Native original scalar
providers and a private converted lookup are now available through
[`mw_feng_math`](feng-math.md). Pass `--native-math` to the verifier to exercise
that native path; it passes the same 22,356 outputs. The app must still stage the
lookup and bind the callbacks before quaternion interior playback can work.
