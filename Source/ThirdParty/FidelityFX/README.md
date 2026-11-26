# FidelityFX SSSR traversal extraction

`ffx_sssr.h` contains the portable traversal portion of AMD FidelityFX SSSR 1.5,
adapted from SDK v1.1.4:

https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v1.1.4/sdk/include/FidelityFX/gpu/sssr/ffx_sssr_intersect.h

The AMD MIT notice is retained in the header. This is an extraction with Flax
adaptations, not a verbatim copy of the full SDK effect. Classification, ray lists,
sampling, hit confidence and denoising are supplied separately by the renderer.

Adaptations:

- Ordinary SM5 HLSL types and explicit depth texture / highest mip index inputs.
- No wave intrinsics or fixed wave-size assumptions. The upstream occupancy exit
  is omitted; it affects scheduling rather than the intersection definition.
- Integer texture mip extents, bounded loads, finite-input and clear-depth checks.
- Validity requires reaching a finest-level surface. A traversal-budget stop is
  a miss. This deliberately corrects the reference's permissive budget check.

Callers must check `valid_hit` before using a candidate. Configure reversed depth
with `FFX_SSSR_INVERTED_DEPTH_RANGE`. `highest_mip` is an index, not a mip count;
it is clamped to the texture's allocated levels.

The extraction is used through Flax's graphics abstraction. It requires no
manufacturer-specific runtime or shader model 6 features.
