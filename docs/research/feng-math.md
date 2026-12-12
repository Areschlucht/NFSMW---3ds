# Native original FEng quaternion math

`mw_feng_math` supplies the original scalar operations used by FEng quaternion
interpolation. `mw_feng_math_open` validates a borrowed, immutable `NMT1` pack;
`mw_feng_math_bind` returns `MwFengKeyMath` callbacks that borrow that pack for
their full lifetime. Open/bind allocate nothing and preserve outputs on failure.

`tools/build_feng_math.py` reads only the SHA-pinned supplied USA `Speed.dol`
and converts the original 209-row `bASin` table at `8041595c` into little-endian
records. The private pack is 1,736 bytes, including fixed offsets/count/stride,
source identity and CRC. No original table or executable bytes are embedded in
the C/Python source or checked into Git. The `NMT1` name deliberately differs
from the existing mesh format `NFM1`.

The original providers are:

- `FEngACos` `80188b24`: original `bASin` `8005d0a0` selects a nonuniform table
  cell from the input's fixed-point bucket, adds its truncated slope correction,
  and returns a 16-bit angle. Arc-cosine subtracts that angle from `0x4000`, wraps
  to 16 bits and converts to radians. It does not use host `acosf`.
- `FEngSin` `80188b04`: original `bSin(float)` `8005ceec` converts radians into
  the original truncated 16-bit phase, then uses the existing verified
  `mw_original_camera_sine` polynomial. No host `sinf` is substituted.
- `FEngSqrt` `80188aa4`: the original cutoff and two rounded Newton iterations
  match `mw_gekko_sqrt_newton2`. Its reciprocal estimate is the existing native
  Gekko functional model; no external implementation is linked into the game.

The native contracts accept finite arc-cosine inputs in `[-1,1]`, sine inputs in
`[-400,400]`, and nonnegative finite square-root inputs. These cover the original
quaternion interpolation inputs. Rejected scalar calls preserve the output.

`tools/verify_feng_math.py` compares native results against the unmodified
original functions. It covers both signs of every `bASin` fixed-point bucket,
neighboring binary32 values at nonuniform cell boundaries, random arc-cosine
inputs, sine phase-quantization boundaries, square-root exponent/cutoff edges,
random float-bit patterns, malformed/truncated/unaligned packs and scalar
rejection contracts. This is coverage of all fixed-point buckets and selected
float values, not an exhaustive enumeration of all binary32 inputs.

On 12 December 2026, 198,926 scalar outputs matched exactly: 131,074 signed
fixed-grid arc-sine outputs, 11,245 additional arc-sine boundary/random outputs,
11,245 arc-cosine outputs, 34,580 sine outputs and 10,782 square-root outputs.
All 1,751 malformed pack cases and 14 invalid scalar cases were rejected;
the valid unaligned pack was accepted.

The complete key evaluator additionally passes 22,356 original track comparisons
with the **native** math callbacks: 9,222 outputs from 600 synthetic tracks and
13,134 outputs from 4,000 authored tracks, across all six parameter types. This
includes arbitrary-axis quaternion composition and both near-aligned and
spherical interpolation; no original instruction callback runs on the native
evaluation path. Fifteen invalid/unsupported key cases preserve outputs.

Reproduce with private inputs:

```sh
python tools/build_feng_math.py /path/to/Speed.dol /private/frontend-math.nmt
PYTHONPATH=/workspace/toolchains/python-deps python tools/verify_feng_math.py \
  /path/to/Speed.dol /path/to/pinned/dolphin/reference \
  --output /private/feng-math-verification.json
PYTHONPATH=/workspace/toolchains/python-deps python tools/verify_feng_key.py \
  /path/to/Speed.dol /path/to/pinned/dolphin/reference --native-math \
  --cases 600 --layouts /private/decoded-fng-json --authored-limit 4000 \
  --output /private/feng-key-native-math-verification.json
```

These are numeric comparisons in the existing bounded offline PPC/Gekko model,
not console traces. They establish neither complete FEng script/message/event
playback nor the original menu presentation. The app must still stage the
private converted table, open it and bind these callbacks to its track evaluator.
