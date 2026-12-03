// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef REFLECTION_SCREEN_HIT
#define REFLECTION_SCREEN_HIT
// Depth/normal/material are point-sampled raster data. Reconstruct at that same
// pixel centre, not at an arbitrary coarse-march boundary or half-resolution UV.
// Otherwise an inclined plane acquires tiny depth steps and false self-intersections.
GBufferSample SampleReflectionSurface(GBufferData data, float2 uv)
{
    float2 pixel = clamp(floor(uv * data.ScreenSize.xy), 0, data.ScreenSize.xy - 1);
    float2 rasterUV = (pixel + 0.5) * data.ScreenSize.zw;
    return SampleGBuffer(data, rasterUV);
}

// A depth texel identifies a surface, not the exact reflection point on it.
// Refine the ray against its local tangent plane and confirm it against nearby
// full-resolution raster data. Never interpolate normals/depth across silhouettes.
void RefineReflectionHit(float3 rayOrigin, float3 rayDirection, float bias,
    GBufferData data, float4x4 viewMatrix, float4x4 viewProjectionMatrix, inout float2 hitUV, inout GBufferSample hit)
{
    // Intersect geometric depth, not a normal-mapped shading plane. Choose the
    // nearer depth neighbour on each axis so a silhouette cannot tilt the plane.
    float2 pixel = floor(hitUV * data.ScreenSize.xy);
    float2 centerUV = (pixel + 0.5) * data.ScreenSize.zw;
    float3 center = hit.WorldPos;
    float3 left = GetWorldPos(data, centerUV - float2(data.ScreenSize.z, 0));
    float3 right = GetWorldPos(data, centerUV + float2(data.ScreenSize.z, 0));
    float3 up = GetWorldPos(data, centerUV - float2(0, data.ScreenSize.w));
    float3 down = GetWorldPos(data, centerUV + float2(0, data.ScreenSize.w));
    float3 dx = dot(left - center, left - center) < dot(right - center, right - center) ? center - left : right - center;
    float3 dy = dot(up - center, up - center) < dot(down - center, down - center) ? center - up : down - center;
    float3 geometric = cross(dx, dy);
    float geometricLength = length(geometric);
    float3 planeNormal = hit.Normal;
    if (all(pixel > 0) && all(pixel < data.ScreenSize.xy - 1) && geometricLength > 1e-8)
    {
        geometric /= geometricLength;
        geometric *= dot(geometric, hit.Normal) < 0 ? -1 : 1;
        if (dot(geometric, hit.Normal) > 0.9)
            planeNormal = geometric;
    }
    float denominator = dot(planeNormal, rayDirection);
    if (abs(denominator) < 0.001)
        return;
    float distance = dot(hit.WorldPos - rayOrigin, planeNormal) / denominator;
    if (distance <= max(bias, 0.001))
        return;
    float3 position = rayOrigin + rayDirection * distance;
    float3 projected = ProjectWorldToUV(position, viewProjectionMatrix);
    if (!all(isfinite(projected)) || any(projected < 0) || any(projected > 1) ||
        any(abs(projected.xy - hitUV) * data.ScreenSize.xy > 4))
        return;
    GBufferSample candidate = SampleReflectionSurface(data, projected.xy);
    if (candidate.ShadingModel != hit.ShadingModel || dot(candidate.Normal, hit.Normal) < 0.99995 ||
        abs(candidate.Roughness - hit.Roughness) > 0.01)
        return;
    float pixelRadius = 2 * abs(candidate.ViewPos.z) *
        max(abs(data.InvProjectionMatrix[0][0]) * data.ScreenSize.z,
            abs(data.InvProjectionMatrix[1][1]) * data.ScreenSize.w);
    if (abs(dot(position - candidate.WorldPos, planeNormal)) > max(pixelRadius * 0.05, 0.01))
        return;
    hitUV = projected.xy;
    hit = candidate;
    hit.WorldPos = position;
    hit.ViewPos = mul(float4(position, 1), viewMatrix).xyz;
}

#endif
