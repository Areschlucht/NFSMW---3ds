# Original car blend state and harmonic alpha

Treating a decoded car texture's alpha histogram as its framebuffer opacity classification changes the original rendering. `eSetBlendMode` 801066D8 reads the actual `TextureInfo` selector at +0x56; it does not inspect texels.

| Source blend byte | GX blend mode | Source/destination factors | Depth compare/write |
| --- | --- | --- | --- |
| 0 | NONE | SRCALPHA / INVSRCALPHA, ignored with NONE | enabled / enabled |
| 1,3,4,5,6,7,8 | BLEND | SRCALPHA / INVSRCALPHA | enabled / disabled |
| 2 | BLEND | SRCALPHA / ONE | enabled / disabled |
| other | NONE | ONE / ZERO | enabled / enabled |

Actual `TextureInfo` +0x55 equal to 1 enables the independent alpha test. `eUpdateAlphaTest` 80106630 selects GEQUAL with reference 40 (initialized 8041AFB2), AND ALWAYS. Other values select ALWAYS AND ALWAYS at this source boundary. Alpha-test and blend classifications must therefore remain distinct. The reference value can be changed at runtime; 40 is the initialized source value, not a universal asset property.

The corrected ordinary harmonic graph computes `A0=clamp(base_texture_alpha * COLOR0.alpha)` in source stage 0. Final stage 5 emits `clamp(2*A0)` (source bias ZERO, scale TWO, clamp enabled). Its exact captured `GXSetTevAlphaOp` arguments are `(5,0,0,1,1,0)`, whose fields are stage/op/bias/scale/clamp/destination; scale enum 1 is multiply by two. The same A0 also weights the COLOR1 specular and environment contributions. Consequently raw texture alpha is a lighting mask and an input to final alpha; it is not directly the final fragment opacity for arbitrary material alpha. For an opaque blend-mode-0 body, framebuffer RGB ignores final alpha altogether. Genuine blended surfaces still need the actual final harmonic alpha and their original blend selector.

A source-backed interim renderer correction is to bind known original blend-mode-0 batches as opaque, keep their original texture alpha available to the shader, preserve explicitly selected blended/additive batches, and bind alpha test independently. This fixes a concrete classification error without claiming that the current simplified car shader reproduces the six-stage original. Missing metadata is unresolved provenance, not permission to label every window or body opaque by name.

`tools/capture_car_blend_state.py` executes the complete original selector for blend bytes 0–9 and alpha-test bytes 0,1,2 (30 calls). It asserts original GX blend parameters, depth-state helper parameters, and alpha compare parameters. GX, fog, and depth helper calls are explicit observed boundaries; the test does not render pixels or evaluate fog. No game-derived fixture is committed.
