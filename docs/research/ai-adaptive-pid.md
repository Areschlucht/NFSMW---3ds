# Original adaptive AI steering PID

`mw_ai_adaptive_pid` implements the numeric state of original
`AdaptivePIDControllerBase` and `AdaptivePIDControllerComplicated`, including all
four real time-window histories. It is an owned, cloneable native C state with
no original process pointers, frame allocation or runtime executable emulation.
The actual AI owner supplies terms, source tuning and the pause-aware signed
4000Hz WorldTimer value. This module does not invent steering gains, target
headings, path selection, vehicle interfaces or a complete racing AI.

The unchanged source constructor `8002A1FC` supplies time slice0.2, alpha1,
coefficient clamp[0,1], term clamp[-99999,99999], threshold0.01, adaptation
gain0.00005 and initially zero coefficients/error. Source `AverageWindow`
capacity is `trunc(fma(window_seconds,45,0.5))`, with the original rounding.
The actual AIVehiclePid window0.1 uses five slots. Native bounded storage allows
64 slots and explicitly rejects a source configuration needing more; no window
is silently shortened or substituted. The original owner may override the public
configuration using its actual constructor/cache data.

`UpdateBase` (`8002A3FC`) selects one PID coefficient using the actual world clock,
time slice and modulo3. It adapts only when that source term reaches its tuning
threshold, applies source coefficient clamps, and records the computed derivative
into the selected history. The other two histories record zero at the same time.
The actual model-error derivative records afterward, using original minimum
seconds0.001. All six adaptation rules and the original unknown-rule zero path
are preserved. Source sensitivity uses the model-error/coefficient derivative
averages, threshold1e-9, clamp[-1000,1000] and source near-zero sign policy.
`Complicated::Update` computes measurement-minus-setpoint before this operation.
`GetOutput` (`8002A5EC`) clamps actual owner terms, then combines source
coefficients in the original fused multiply-add order.

`mw_ai_source_asin` implements original scalar `asinf` (`8031C1C4`) for finite
inputs[-1,1], including its original rational-polynomial float constants and
operation order. Its positive-normal square-root path reproduces the original
integer sqrtf consumer (`8031D704`); no native libm approximation or lookup table
is substituted. Endpoints, signed zero and branch boundaries are preserved.
Out-of-domain/invalid native inputs reject without overwriting output.

`tools/ai_adaptive_pid_reference.py` executes the unchanged complete original
Complicated constructor, UpdateBase/derivative/history consumers and GetOutput.
Only allocator and memset operations are supplied memory boundaries. Virtual
GetTerm, AverageWindow construction and Record arithmetic execute original code.
The reference compares all modeled configuration/scalar fields plus every active
history value, timestamp, counter, cursor and average across continued updates.
It checks all six adaptation rules and an unknown-rule path, four history window
sizes, tuning changes, coefficient/term clamps, source timing and history expiry.

Results:28 complete original constructors,4096 complete original updates,4096
complete original GetOutput calls and4116 complete original asinf calls, with zero
float-bit/state mismatches. Source asin comparisons include the actual original
fabsf and integer sqrtf implementations and branch/signed-zero boundary cases.
Private evidence:
`/workspace/port-research/race-ai/adaptive-pid-verification.json`.

Host ASan/UBSan tests additionally verify owned-state cloning, actual source term
scheduling, under-threshold behavior, history expiry, atomic failed updates and
asin input boundaries. This is finite arithmetic evidence, excluding floating
exception/subnormal/rare rounding-tie behavior outside the documented reference
model. Full source owner/path/control/world integration and whole-race parity
remain separate requirements.
