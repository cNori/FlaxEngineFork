// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef __HEIGHT_FOG_COMMON__
#define __HEIGHT_FOG_COMMON__

// Profile: reference extinction per scene unit, reference height, base-2 height falloff, unused.
// Scene units are centimeters. FogDensity=1 maps to sigma_t=0.001/cm at reference height.
float HeightFogExtinction(float3 position, float4 profile)
{
    return max(profile.x, 0) * exp2(clamp(-profile.z * (position.y - profile.y), -80, 80));
}

float FogExponentialAverage(float opticalDepth)
{
    if (abs(opticalDepth) < 0.001f)
        return 1 - opticalDepth * 0.5f + opticalDepth * opticalDepth / 6;
    return (1 - exp(-opticalDepth)) / opticalDepth;
}

float HeightFogOpticalDepth(float3 start, float3 end, float4 profile)
{
    float distance = length(end - start);
    float denseHeight = profile.z >= 0 ? min(start.y, end.y) : max(start.y, end.y);
    float sigma = HeightFogExtinction(float3(0, denseHeight, 0), profile);
    float exponent = abs(profile.z * (end.y - start.y)) * 0.69314718056f;
    return min(sigma * distance * FogExponentialAverage(exponent), 80);
}

float HeightFogTransmittance(float3 start, float3 end, float4 profile)
{
    return exp(-HeightFogOpticalDepth(start, end, profile));
}

// Stable limit at sigma_t=0: the integral becomes distance, including emissive media.
float FogSegmentIntegral(float sigma, float distance)
{
    return distance * FogExponentialAverage(max(sigma, 0) * max(distance, 0));
}
#endif
