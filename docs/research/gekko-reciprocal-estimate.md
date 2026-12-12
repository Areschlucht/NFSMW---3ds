# Functional reciprocal estimate for original paired-single shading

Original car harmonic shading uses `ps_res` at801099A4 after a polynomial
power stage. A normal host division is not the same estimate. The new
`mw_gekko_reciprocal_estimate(float)` supplies the functional single-precision
lane result, including signedzero/infinity, quiet NaNs, small-input finite
saturation and large-input flushing. It does not emulate exception or FPSCR
flags. It leaves the existing reciprocal-square-root implementation unchanged.

`vehicle_dolphin_reciprocal.py` builds the checksum-pinned external Dolphin
oracle only in a temporary host directory. `gekko_reciprocal_derive.py` queries
the32segment starts and their second interpolation ticks, then independently
reconstructs half-step integer interpolation and IEEE float exponents. No
external source implementation or lookup table is parsed or copied into the
native port. Derived functional coefficients are ordinary numeric query data.

The private proof report at
`/workspace/port-research/car-lighting-source/reciprocal-validation.json`
records exhaustive checks of all8,388,608normalized float mantissas, signed
exponent/edge vectors and100,000random raw bit patterns, with zero mismatches.
ASan/UBSan tests cover boundary/saturation, half-step interpolation, NaNs and
signed symmetry across65,280additional input combinations. This is emulator
reference evidence, not a physical Gekko exception-state or rendering test.

The original harmonic shader still needs its whole numeric/geometry/material
consumers; an exact reciprocal helper alone does not establish car-rendering
parity.
