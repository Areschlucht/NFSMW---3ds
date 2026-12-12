# Original dynamic frontend image binding

`mw_feng_image` implements small original image operations without allocating,
performing I/O or touching a GPU. It is intended for per-node controller overrides
in the existing original frontend adapter, not replacement artwork or a different
menu composition.

## Texture assignment preserves geometry

Original `FEngSetTextureHash` `80132340..80132368` and `FEngSetButtonTexture`
`80132368..80132390` change the object's `Handle` only when the requested hash
differs. A changed hash adds `FF_Dirty | FF_DirtyCode` (`0x02400000`). An unchanged
hash preserves all flags. They do **not** change authored Size, UVs, pivot,
script keys, resource request index, or `ImageFlags`.

The native `mw_feng_image_texture_flags(old_flags,old_handle,new_handle)` returns
the corresponding flags; the caller stores the new handle on the particular
node. This distinction matters because many dynamic icon placeholders share
resource request index 0. Changing a single global resource entry would bind
several different icons to the same texture.

The matching `FEImage` debug layout has only `ImageFlags` at offset `0x5c` beyond
the base object. No `bImageSizeValid` field was found there, and neither verified
texture setter touches a size-valid flag or resets a canonical rectangle.
Do not invent an automatic resize/UV reset when assigning an original icon.
`IconOption::SetFEngObject` captures the authored image Size before the original
controller assigns its Item texture; its scaling/layout uses those dimensions.

Original `FEngGetBottomRightUV` `80131dd4..80131e80` converts the lower-right
normalized UV into source texture pixels. `FEngSetBottomRightUV`
`80131e80..80131f40` divides supplied pixel coordinates by source Width/Height,
stores only LowerRight, and adds `FF_DirtyCode` even if values are unchanged.
The native get/set helpers preserve that arithmetic for positive source
dimensions `1..32767`. They reject nonfinite/invalid inputs without modifying
outputs. Texture assignment does not imply calling either UV helper.

## Zero handle uses an original transparent texture

`RenderImage` calls `GetTextureInfo(Handle,1,0)`. Original `GetTextureInfo`
`800fd4a0..800fd624` sends handle zero directly to `DefaultTextureInfo` at
`8041ab74`; it does not skip the image or synthesize a white texture. That
pointer is installed from original `DEFAULTALPHA`, texture hash `66994f4a`,
when its texture pack is attached. If fallback is requested but that pointer
is absent, the original calls `bBreak` and returns null.

The supplied GLOBALB archive contains that exact asset: 8×8 pixels, all 64 RGBA
texels zero, alpha usage 2 and additive blend mode 2. Thus its normal frontend
draw contributes no visible color. The private converted resource is
`default-original/resources/66994f4a.nfr` (384 bytes), SHA256
`3d9bc09c22df2ca8a39ae5146f187031089d31ca8a838dc4bffd434caa627c00`.
`MW_FENG_DEFAULT_TEXTURE_KEY` names this original fallback; it contains no pixels.

## Live pose conventions

For images and groups, original `FEngGetCenter` `80131600` returns raw `Pos.x/y`.
It does not transform a pivot or apply parent coordinates. `FEngSetCenter`
`80131790` assigns requested X/Y and preserves Z before calling
`FEObject::SetPosition(false)`.

`FEngSetTopLeftY` obtains `GetTopLeftX`, then calls `FEngSetTopLeft` `80131204`.
For images, the getter uses a separate half-size multiplication and subtraction;
the setter uses fused multiply-add. The resulting live image position is:

```text
left = f32(Pos.x - f32(Size.x * .5))
new Pos.x = fma(Size.x, .5, left)
new Pos.y = fma(Size.y, .5, requestedTopY)
```

Pivot and Z remain unchanged. The X round trip can change its last bit; simply
preserving X is not always identical. The native live-pose helpers preserve
this arithmetic. They deliberately do not claim to implement the full original
SetPosition operation, which also mutates script base values/caches. A controller
applying a final live override after script evaluation must preserve that scope
until those original state mutations are connected.

## Main and alias supplemental original textures

All six main-menu Item textures, the alias action textures, bookend and fallback
have been privately converted from the supplied archives. They are collected in
`/workspace/port-research/feng-resources-20261212/default-original/resources`:

| Original name | Texture key | Dimensions |
| --- | --- | --- |
| MAIN_ICON_CAREER | `03704f3d` | 64×64 |
| MODE_ICON_CHALLENGE_SERIES | `9a962438` | 64×64 |
| MAIN_ICON_QUICK_RACE | `4e6fbb02` | 64×64 |
| MAIN_ICON_CUSTOMIZE_CAR | `b0c46023` | 64×64 |
| MAIN_ICON_PROFILE_MANAGER | `6b303856` | 64×64 |
| MAIN_ICON_OPTIONS | `3058fe37` | 64×64 |
| MAIN_ICON_PROFILE_ADD | `43798644` | 64×64 |
| GENERIC_ICON_LOAD | `2287e063` | 64×64 |
| GENERIC_ICON_SAVE | `228b7e32` | 64×64 |
| MAIN_ICON_PROFILE_DELETE | `0d9035ce` | 64×64 |
| END_OF_SCROLLER | `43b6310f` | 32×32 |
| DEFAULTALPHA | `66994f4a` | 8×8 |

The original main controller uses `MAIN_ICON_CUSTOMIZE_CAR`, not the different
`MAIN_ICON_CAR_SELECT` (`c6a1a6e0`) asset. The former GLOBALB/frontend 121-texture
bank alone does not include every dynamically requested icon. The supplemental
bank plus that existing bank now cover these dependencies without requiring a
separate runtime `menu-original` source folder.

The clean complete supplemental conversion is at
`/workspace/port-research/feng-resources-20261212/default-original-main-complete`.
Its 27 resources, including original MainMenu static requests, are independently
inverse-checked across 425,856 texels with zero RGBA mismatches, no resizing and
transparent RGB retained. The complete manifest is also preserved as
`default-original/main-supplemental-manifest.json`; earlier manifests were not
overwritten. The remaining unresolved MainMenu requests are the dynamic
multi-texture placeholder and two PC key textures, which retail platform
initialization hides. This is coverage of the selected archives/menus, not an
inventory proving all game assets are integrated.

Reproduce into a fresh private output directory; the builder refuses to replace
a differing existing manifest:

```sh
PYTHONPATH=/workspace/toolchains/python-deps python tools/build_feng_resources.py \
  --packages /private/original-decoded-fng --package MainMenu.fng \
  --extra-texture DEFAULTALPHA --extra-texture END_OF_SCROLLER \
  --extra-texture MAIN_ICON_PROFILE_ADD --extra-texture GENERIC_ICON_LOAD \
  --extra-texture GENERIC_ICON_SAVE --extra-texture MAIN_ICON_PROFILE_DELETE \
  --extra-texture MAIN_ICON_CUSTOMIZE_CAR --extra-texture MAIN_ICON_CAREER \
  --extra-texture MODE_ICON_CHALLENGE_SERIES --extra-texture MAIN_ICON_QUICK_RACE \
  --extra-texture MAIN_ICON_PROFILE_MANAGER --extra-texture MAIN_ICON_OPTIONS \
  --globala /private/GLOBAL-GLOBALA.BUN --globalb /private/GLOBAL-GLOBALB.BUN \
  --frontb /private/FRONTEND-FRONTB.BUN --output /private/supplemental-frontend
```

## Clipping boundary

The main/alias icon placeholders are plain FEImage objects, even when their
resource request says `(Multi-Textured Image)`. That request is not evidence
that the icon needs a multitexture material. Original GameCube
`GenerateRenderContext` `8016bbd0..8016bd0c` clears `clipObject` when a group
changes, then walks its child links without generating a clip object. No
invented clipping rectangle should be derived from that empty loop.
`IconScroller::ClipEdges` instead toggles icon visibility from its center bounds.
Existing native quad clipping remains explicitly unsupported if a real non-null
clip context is later supplied; these findings do not establish all game clipping
or special materials.

## Verification

`tools/verify_feng_image.py` compares 8,192 original texture/button assignments,
4,096 pixel UV setters, 4,096 UV getters, four original zero-handle lookup paths,
1,024 image/group center getters, 512 scriptless center setters and 512
scriptless TopLeftY sequences, with zero output bit mismatches. Texture
assignment checks the entire object and live data, proving unrelated geometry
is unchanged. Eighteen invalid input cases preserve outputs. UV texture metadata
is an explicit input provider; full archive lookup and all-script SetPosition
mutation are excluded.

```sh
PYTHONPATH=/workspace/toolchains/python-deps python tools/verify_feng_image.py \
  /path/to/Speed.dol --output /private/feng-image-verification.json
```

These are bounded offline original-executable comparisons and original asset
conversions, not evidence that the whole menu flow or game is already 1:1.
