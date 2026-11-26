// This file is part of the FidelityFX SDK.
//
// Copyright (C) 2024 Advanced Micro Devices, Inc.
// Portions Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files(the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions :
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.

// Portable traversal extracted from FidelityFX SSSR 1.5, SDK v1.1.4:
// https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v1.1.4/sdk/include/FidelityFX/gpu/sssr/ffx_sssr_intersect.h
// Flax adaptations: explicit texture/mip inputs, integer mip extents, guarded
// loads and termination, and clear-depth rejection. Wave-occupancy early exit is
// omitted: it is a scheduling optimization and requires wave-capable shaders.
// This extraction uses ordinary SM5 operations on every vendor.

#ifndef FFX_SSSR
#define FFX_SSSR
#define FFX_SSSR_PORTABLE_VERSION 10500
#define FFX_SSSR_FLOAT_MAX 3.402823466e+38

void FFX_SSSR_InitialAdvanceRay(float3 origin, float3 direction, float3 inv_direction, float2 current_mip_resolution, float2 current_mip_resolution_inv, float2 floor_offset, float2 uv_offset, out float3 position, out float current_t) {
    float2 current_mip_position = current_mip_resolution * origin.xy;

    // Intersect ray with the half box that is pointing away from the ray origin.
    float2 xy_plane = floor(current_mip_position) + floor_offset;
    xy_plane = xy_plane * current_mip_resolution_inv + uv_offset;

    // o + d * t = p' => t = (p' - o) / d
    float2 t = xy_plane * inv_direction.xy - origin.xy * inv_direction.xy;
    current_t = min(t.x, t.y);
    position = origin + current_t * direction;
}

bool FFX_SSSR_AdvanceRay(float3 origin, float3 direction, float3 inv_direction, float2 current_mip_position, float2 current_mip_resolution_inv, float2 floor_offset, float2 uv_offset, float surface_z, inout float3 position, inout float current_t) {
    // Create boundary planes
    float2 xy_plane = floor(current_mip_position) + floor_offset;
    xy_plane = xy_plane * current_mip_resolution_inv + uv_offset;
    float3 boundary_planes = float3(xy_plane, surface_z);

    // Intersect ray with the half box that is pointing away from the ray origin.
    // o + d * t = p' => t = (p' - o) / d
    float3 t = boundary_planes * inv_direction - origin * inv_direction;

    // Prevent using z plane when shooting out of the depth buffer.
#ifdef FFX_SSSR_INVERTED_DEPTH_RANGE
    t.z = direction.z < 0 ? t.z : FFX_SSSR_FLOAT_MAX;
#else
    t.z = direction.z > 0 ? t.z : FFX_SSSR_FLOAT_MAX;
#endif

    // Choose nearest intersection with a boundary.
    float t_min = min(min(t.x, t.y), t.z);

#ifdef FFX_SSSR_INVERTED_DEPTH_RANGE
    // Larger z means closer to the camera.
    bool above_surface = surface_z < position.z;
#else
    // Smaller z means closer to the camera.
    bool above_surface = surface_z > position.z;
#endif

    // Decide whether we are able to advance the ray until we hit the xy boundaries or if we had to clamp it at the surface.
    // We use the asuint comparison to avoid NaN / Inf logic, also we actually care about bitwise equality here to see if t_min is the t.z we fed into the min3 above.
    bool skipped_tile = asuint(t_min) != asuint(t.z) && above_surface;

    // Make sure to only advance the ray if we're still above the surface.
    current_t = above_surface ? t_min : current_t;

    // Advance ray
    position = origin + current_t * direction;

    return skipped_tile;
}

float2 FFX_SSSR_GetMipResolution(float2 screen_dimensions, int mip_level) {
    return max(floor(screen_dimensions * exp2(-(float)mip_level)), 1.0);
}

// highest_mip is the largest available mip index, not the mip count.
// A candidate is valid only after traversal reaches the most detailed surface.
float3 FFX_SSSR_HierarchicalRaymarch(Texture2D depthBuffer, uint highest_mip,
    float3 origin, float3 direction, float2 screen_size, int most_detailed_mip,
    uint max_traversal_intersections, out bool valid_hit)
{
    valid_hit = false;
    if (!all(isfinite(origin)) || !all(isfinite(direction)) || any(origin < 0) ||
        any(origin > 1) || all(direction.xy == 0) || max_traversal_intersections == 0)
        return 0;

    uint width, height, mip_count;
    depthBuffer.GetDimensions(0, width, height, mip_count);
    screen_size = float2(width, height);
    highest_mip = min(highest_mip, mip_count - 1);
    most_detailed_mip = max(most_detailed_mip, 0);
    if (most_detailed_mip > (int)highest_mip)
        return 0;
    const float3 inv_direction = select(direction != 0, 1.0 / direction, FFX_SSSR_FLOAT_MAX);
    int current_mip = most_detailed_mip;
    float2 current_mip_resolution = FFX_SSSR_GetMipResolution(screen_size, current_mip);
    float2 current_mip_resolution_inv = rcp(current_mip_resolution);
    float2 uv_offset = 0.005 * exp2((float)most_detailed_mip) / screen_size;
    uv_offset.x = direction.x < 0 ? -uv_offset.x : uv_offset.x;
    uv_offset.y = direction.y < 0 ? -uv_offset.y : uv_offset.y;
    float2 floor_offset = float2(direction.x < 0 ? 0 : 1, direction.y < 0 ? 0 : 1);
    float current_t;
    float3 position;
    FFX_SSSR_InitialAdvanceRay(origin, direction, inv_direction, current_mip_resolution,
        current_mip_resolution_inv, floor_offset, uv_offset, position, current_t);

    uint i = 0;
    float surface_z = 0;
    LOOP
    while (i < max_traversal_intersections && current_mip >= most_detailed_mip)
    {
        if (!all(isfinite(position)) || any(position.xy < 0) || any(position.xy >= 1) ||
            position.z < 0 || position.z > 1)
            return position;
        float2 current_mip_position = current_mip_resolution * position.xy;
        surface_z = depthBuffer.Load(int3(current_mip_position, current_mip)).x;
        bool skipped_tile = FFX_SSSR_AdvanceRay(origin, direction, inv_direction,
            current_mip_position, current_mip_resolution_inv, floor_offset, uv_offset,
            surface_z, position, current_t);
        bool next_mip_is_out_of_range = skipped_tile && current_mip >= (int)highest_mip;
        if (!next_mip_is_out_of_range)
        {
            current_mip += skipped_tile ? 1 : -1;
            if (current_mip >= most_detailed_mip)
            {
                current_mip_resolution = FFX_SSSR_GetMipResolution(screen_size, current_mip);
                current_mip_resolution_inv = rcp(current_mip_resolution);
            }
        }
        ++i;
    }

    // A budget stop is not an intersection, even if i == the permitted budget.
    valid_hit = current_mip < most_detailed_mip && all(isfinite(position)) &&
        all(position.xy >= 0) && all(position.xy < 1) && position.z >= 0 && position.z <= 1;
#ifdef FFX_SSSR_INVERTED_DEPTH_RANGE
    valid_hit = valid_hit && surface_z != 0;
#else
    valid_hit = valid_hit && surface_z != 1;
#endif
    return position;
}

#endif // FFX_SSSR
