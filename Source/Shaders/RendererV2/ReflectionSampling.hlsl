// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef REFLECTION_SAMPLING
#define REFLECTION_SAMPLING
#include "./Flax/Lighting/BRDF.hlsl"

// A deterministic representative direction for real-time reflection transport.
// Material graphs still supply the normal, roughness and Fresnel reflectance.
// The integrated GGX response and ray-footprint prefilter approximate the rough
// lobe without stochastic directions, sample weights or convergence history.
float3 GetWorldReflection(float3 incoming,float3 normal,float roughness,float3 f0,out float3 weight)
{
    if(dot(normal,incoming)>0)normal=-normal;
    float NoV=saturate(dot(normal,-incoming));
    weight=roughness<=0.041?F_Schlick(f0,NoV):EnvBRDFApprox(f0,roughness,NoV);
    return reflect(incoming,normal);
}
#endif
