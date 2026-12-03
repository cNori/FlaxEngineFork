// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef RENDER_PIPELINE_TRANSFORMS_HLSL
#define RENDER_PIPELINE_TRANSFORMS_HLSL
// Matches RenderTransformGPUData (80 bytes). uint2 identity = (Index, Generation).
struct RenderTransformData
{
    row_major float4x4 LocalToWorld;
    uint Generation;
    uint Valid;
    uint2 Padding;
};
bool IsRenderTransformValid(RenderTransformData transform, uint2 id)
{
    return id.x != 0 && transform.Valid != 0 && transform.Generation == id.y;
}
// Bind a StructuredBuffer<RenderTransformData> in the consuming shader.
// Read records at ViewTransformBase + id.x. Refresh the base after table growth.
#endif
