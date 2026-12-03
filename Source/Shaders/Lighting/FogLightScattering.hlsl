// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef __FOG_LIGHT_SCATTERING__
#define __FOG_LIGHT_SCATTERING__
#include "./Flax/Lighting/HeightFogCommon.hlsl"
// Local-light angular diffusion approximation. Extinction partitions the incident
// energy into transmitted, absorbed and scattered components; no volume bounce pass.
float FogLightSpread(float distance, float transmission, float2 settings)
{
    return min(max(settings.x, 0), distance * sqrt(max((1 - clamp(settings.y, -0.99f, 0.99f)) * (1 - transmission), 0)) * 0.5f);
}
LightData FogScatteredLight(LightData light, float distance, float transmission, float4 albedoIntensity, float2 settings)
{
    float spread = FogLightSpread(distance, transmission, settings);
    float normalization = 1;
    if (IsSpotLight(light))
    {
        float outer = clamp(light.SpotAngles.x, -0.99f, 0.99999f);
        float inner = min(outer + rcp(max(light.SpotAngles.y, 0.00001f)), 0.99999f);
        float q = spread / max(distance, 1);
        float cosine = rsqrt(1 + q * q);
        float sine = q * cosine;
        float wideOuter = max(outer * cosine - sqrt(max(1 - outer * outer, 0)) * sine, 0.001f);
        float wideInner = max(inner * cosine - sqrt(max(1 - inner * inner, 0)) * sine, wideOuter + 0.00001f);
        // Integral of the engine's squared cone ramp over solid angle.
        float originalPower = 1 - inner + (inner - outer) / 3;
        float haloPower = 1 - wideInner + (wideInner - wideOuter) / 3;
        normalization = originalPower / max(haloPower, 0.00001f);
        light.SpotAngles = float2(wideOuter, rcp(wideInner - wideOuter));
    }
    light.Color *= saturate(albedoIntensity.rgb) * saturate(albedoIntensity.a) * (1 - transmission) * normalization;
    light.Radius += max(settings.x, 0) * saturate(albedoIntensity.a);
    light.RadiusInv = rcp(max(light.Radius, 0.0001f));
    return light;
}
float3 GetFogDiffuseLighting(LightData light, GBufferSample surface, float visibility, bool radial, bool spot)
{
    float3 L = light.Direction;
    float NoL = saturate(dot(surface.Normal, L));
    float attenuation = 1;
    if (radial)
    {
        float3 toLight = light.Position - surface.WorldPos;
        float distanceSquared = max(dot(toLight, toLight), 0.000001f);
        L = toLight * rsqrt(distanceSquared);
        GetRadialLightAttenuation(light, spot, surface.Normal, distanceSquared, 1, toLight, L, NoL, attenuation);
    }
    return light.Color * surface.Color * (1 - surface.Metalness) * (NoL * attenuation * visibility / PI);
}
#endif
