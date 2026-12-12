# Original frontend camera exponential decay

`mw_original_exp` implements the finite nonpositive branch of the original USA
GameCube `expf` at `8031c740..8031c96c`. The menu camera uses this helper for
`exp(-damping * normalizedTimeSquared)`. The supplied frontend records use
damping values 7, 8, 9 and binary32 12.3, so their normal animation domain is
contained in the supported input range `[-100,0]`.

The implementation follows the fdlibm exponential reduction and polynomial,
with the original executable's split `ln(2)` constants, operation order,
explicit binary32 rounding and fused multiply-add operations. It calls no host
`expf` and includes no original executable bytes or authored asset data. The
Sun permission notice is retained in the source.

`tools/verify_original_exp.py` executes the unmodified original function in the
bounded offline PPC harness using the SHA-pinned supplied `Speed.dol`. The
default run checks uniform and float-bit-distributed random inputs, adjacent
binary32 values around reduction and exponent-scaling boundaries, all integer
reduction half steps in the domain, and normalized time samples for each actual
frontend damping value. On 12 December 2026, 21,763 distinct binary32 inputs
matched exactly, with zero output bit mismatches. Seven out-of-domain values
and a null output are rejected; rejected inputs preserve the output value.

Reproduce with the private original executable:

```sh
PYTHONPATH=/workspace/toolchains/python-deps python tools/verify_original_exp.py \
  /path/to/Speed.dol --output /private/output/original-exp-verification.json
```

This verifies the exponential helper in the offline reference model. It does
not establish whole-camera equivalence, hardware performance, or original menu
presentation. The caller must still supply the original damping, normalized
time, cosine phase, camera state and transition selection.
