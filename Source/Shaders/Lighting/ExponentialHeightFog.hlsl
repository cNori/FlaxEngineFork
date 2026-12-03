// Copyright (c) Wojciech Figat. All rights reserved.

#ifndef __EXPONENTIAL_HEIGHT_FOG__
#define __EXPONENTIAL_HEIGHT_FOG__

#include "./Flax/Common.hlsl"
#include "./Flax/Math/Math.hlsl"
#include "./Flax/Lighting/HeightFogCommon.hlsl"

// Structure that contains information about exponential height fog
struct ExponentialHeightFogData
{
    float3 FogInscatteringColor;
    float FogMinOpacity;

    float FogDensity;
    float FogHeight;
    float FogHeightFalloff;
    float FogAtViewPosition;

    float3 InscatteringLightDirection;
    float ApplyDirectionalInscattering;

    float3 DirectionalInscatteringColor;
    float DirectionalInscatteringExponent;

    float FogCutoffDistance;
    float VolumetricFogMaxDistance;
    float DirectionalInscatteringStartDistance;
    float StartDistance;
    float4 ScatteringAlbedoIntensity;
    float4 ScatteringSettings;
};

float4 GetExponentialHeightFog(ExponentialHeightFogData exponentialHeightFog, float3 posWS, float3 camWS, float skipDistance, float sceneDistance)
{
    float3 cameraToPos = posWS - camWS;
    float3 cameraToReceiverNorm = cameraToPos * rsqrt(max(dot(cameraToPos, cameraToPos), 0.000001f));

    float startFraction = sceneDistance > 0 ? saturate(max(skipDistance, exponentialHeightFog.StartDistance) / sceneDistance) : 1;
    float3 start = lerp(camWS, posWS, startFraction);
    float4 profile = float4(exponentialHeightFog.FogDensity, exponentialHeightFog.FogHeight, exponentialHeightFog.FogHeightFalloff, 0);
    float opticalDepth = HeightFogOpticalDepth(start, posWS, profile);
    float expFogFactor = max(exp(-opticalDepth), exponentialHeightFog.FogMinOpacity);

    // Calculate the directional light inscattering
    float3 inscatteringColor = exponentialHeightFog.FogInscatteringColor;
    float3 directionalInscattering = 0;
    BRANCH
    if (exponentialHeightFog.ApplyDirectionalInscattering > 0)
    {
        float3 directionalLightInscattering = exponentialHeightFog.DirectionalInscatteringColor * pow(saturate(dot(cameraToReceiverNorm, exponentialHeightFog.InscatteringLightDirection)), exponentialHeightFog.DirectionalInscatteringExponent);
        float directionStart = sceneDistance > 0 ? saturate(max(exponentialHeightFog.DirectionalInscatteringStartDistance, max(skipDistance, exponentialHeightFog.StartDistance)) / sceneDistance) : 1;
        float directionalInscatteringFogFactor = HeightFogTransmittance(lerp(camWS, posWS, directionStart), posWS, profile);
        directionalInscattering = directionalLightInscattering * (1.0f - directionalInscatteringFogFactor);
    }

    // Disable fog after a certain distance
    FLATTEN
    if (exponentialHeightFog.FogCutoffDistance > 0 && sceneDistance > exponentialHeightFog.FogCutoffDistance)
    {
        expFogFactor = 1;
        directionalInscattering = 0;
    }

    return float4(inscatteringColor * (1.0f - expFogFactor) + directionalInscattering, expFogFactor);
}

float4 GetExponentialHeightFog(ExponentialHeightFogData exponentialHeightFog, float3 posWS, float3 camWS, float skipDistance)
{
    return GetExponentialHeightFog(exponentialHeightFog, posWS, camWS, skipDistance, distance(posWS, camWS));
}

#endif
