// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef __VOLUME_SHADOWS__
#define __VOLUME_SHADOWS__

// The atlas stores extinction coefficients, not shaded camera colour. All
// callers use view-origin-relative positions and unit light directions.
float SampleVolumeShadow(Texture3D<float4> atlas, Buffer<float4> descriptors,
                         float3 origin, float3 direction, float maxDistance)
{
    float4 header = descriptors[0];
    uint count = min((uint)header.x, 32u);
    uint samples = clamp((uint)header.y, 4u, 64u);
    float opticalDepth = 0;
    [loop] for (uint volume = 0; volume < count; volume++)
    {
        float4 lower = descriptors[1 + volume*2];
        float3 inverseSize = descriptors[2 + volume*2].xyz;
        float3 upper = lower.xyz + rcp(inverseSize);
        float entry = 0, exit = maxDistance;
        bool intersects = true;
        [unroll] for (uint axis = 0; axis < 3; axis++)
        {
            if (abs(direction[axis]) < 0.00000001)
                intersects = intersects && origin[axis] >= lower[axis] && origin[axis] <= upper[axis];
            else
            {
                float a = (lower[axis]-origin[axis])/direction[axis];
                float b = (upper[axis]-origin[axis])/direction[axis];
                entry = max(entry, min(a,b));
                exit = min(exit, max(a,b));
            }
        }
        if (!intersects || exit <= entry) continue;
        float step = (exit-entry)/samples;
        float halfCell = 0.5/header.z;
        [loop] for (uint i = 0; i < samples; i++)
        {
            float3 uvw = (origin+direction*(entry+(i+0.5)*step)-lower.xyz)*inverseSize;
            uvw = clamp(uvw, halfCell, 1-halfCell);
            uvw.y = 1-uvw.y;
            uvw.z = (lower.w+uvw.z*header.z)*header.w;
            float4 medium = atlas.SampleLevel(SamplerLinearClamp, uvw, 0);
            opticalDepth += max(medium.a + Luminance(max(medium.rgb,0)),0)*step;
            if (opticalDepth >= 9.21034) return 0;
        }
    }
    return exp(-opticalDepth);
}

float SampleLightVolumeShadow(Texture3D<float4> atlas, Buffer<float4> descriptors, LightData light, float3 position)
{
    // Dummy0 is reserved for V2 volume-shadow strength; legacy paths set zero.
    if (light.Dummy0 <= 0) return 1;
    float3 direction = light.Direction;
    float distance = 100000000;
    if (light.Radius > 0)
    {
        direction = light.Position-position;
        distance = length(direction);
        direction /= max(distance,0.00001);
    }
    return lerp(1, SampleVolumeShadow(atlas, descriptors, position, direction, distance), saturate(light.Dummy0));
}
#endif
