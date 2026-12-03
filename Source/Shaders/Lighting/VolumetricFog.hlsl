// Copyright (c) Wojciech Figat. All rights reserved.

#ifndef __VOLUMETRIC_FOG__
#define __VOLUMETRIC_FOG__

#include "./Flax/Math/Noise.hlsl"

#define VOLUMETRIC_FOG_GRID_Z_LINEAR 1

// Structure that contains information about volumetric fog
struct VolumetricFogData
{
    float4 GridSliceParameters;
    float4 ViewUV; // Full-view UV = grid UV * XY + ZW. Identity for global media.
};

float GetDepthFromSlice(float4 gridSliceParameters, float zSlice)
{
#if VOLUMETRIC_FOG_GRID_Z_LINEAR
	return (zSlice - gridSliceParameters.z) * gridSliceParameters.x;
#else
    return (exp2(zSlice / gridSliceParameters.z) - gridSliceParameters.y) / gridSliceParameters.x;
#endif
}

float GetSliceFromDepth(float4 gridSliceParameters, float sceneDepth)
{
#if VOLUMETRIC_FOG_GRID_Z_LINEAR
    return sceneDepth * gridSliceParameters.y + gridSliceParameters.z;
#else
	return (log2(sceneDepth * gridSliceParameters.x + gridSliceParameters.y) * gridSliceParameters.z);
#endif
}

float4 EncodeVolumeOptics(float4 value)
{
    float transmission = saturate(value.a);
    float opticalDepth = -log(max(transmission, 0.00000001));
    float weight = 1-transmission > 0.000001 ? opticalDepth/(1-transmission) : 1;
    return float4(value.rgb*weight, opticalDepth);
}

float4 DecodeVolumeOptics(float4 value)
{
    float transmission = exp(-value.a);
    float weight = value.a > 0.000001 ? (1-transmission)/value.a : 1;
    return float4(value.rgb*weight, transmission);
}

float4 SampleVolumeOpticalPlane(Texture3D volume, float2 uv, int layer)
{
#if CAN_USE_COMPUTE_SHADER
    uint width, height, depth;
    volume.GetDimensions(width, height, depth);
    float2 position = uv*float2(width,height)-0.5;
    int2 base = (int2)floor(position);
    float2 fraction = frac(position);
    int2 maximum = int2(width-1,height-1);
    // Interpolate optical path length, not an exponential of it. Weight the
    // source term consistently, including the zero-extinction emission limit.
    float4 a = EncodeVolumeOptics(volume.Load(int4(clamp(base,0,maximum),layer,0)));
    float4 b = EncodeVolumeOptics(volume.Load(int4(clamp(base+int2(1,0),0,maximum),layer,0)));
    float4 c = EncodeVolumeOptics(volume.Load(int4(clamp(base+int2(0,1),0,maximum),layer,0)));
    float4 d = EncodeVolumeOptics(volume.Load(int4(clamp(base+int2(1,1),0,maximum),layer,0)));
    return DecodeVolumeOptics(lerp(lerp(a,b,fraction.x),lerp(c,d,fraction.x),fraction.y));
#else
    uint width, height, depth;
    volume.GetDimensions(width,height,depth);
    return volume.SampleLevel(SamplerLinearClamp,float3(uv,(layer+0.5)/depth),0);
#endif
}

float4 SampleVolumetricFog(Texture3D volume, VolumetricFogData data, float sceneViewDepth, float2 uv, float4 temporalAAJitter = 0)
{
    if (all(data.ViewUV.xy > 0))
    {
        uv = (uv-data.ViewUV.zw)/data.ViewUV.xy;
        if (any(uv < 0) || any(uv > 1)) return float4(0,0,0,1);
    }
    float slice = GetSliceFromDepth(data.GridSliceParameters, sceneViewDepth);
    if (slice <= 0) return float4(0, 0, 0, 1);
    float count = rcp(data.GridSliceParameters.w);
    slice = min(slice, count);
    float lower = floor(slice);
    float fraction = slice - lower;
    float4 a = lower < 1 ? float4(0, 0, 0, 1) : SampleVolumeOpticalPlane(volume, uv, (int)lower-1);
    float4 b = SampleVolumeOpticalPlane(volume, uv, (int)min(lower+1,count)-1);
    if (a.a < 0.000001f) return a;
    float segmentT = saturate(b.a / a.a);
    float partialT = pow(max(segmentT, 0.0000000001f), fraction);
    float integralFraction = segmentT < 0.9999f ? (1 - partialT) / (1 - segmentT) : fraction;
    return float4(a.rgb + (b.rgb - a.rgb) * integralFraction, a.a * partialT);
}

float4 CombineVolumetricFog(float4 fog, float4 volumetricFog)
{
    return float4(volumetricFog.rgb + fog.rgb * volumetricFog.a, volumetricFog.a * fog.a);
}

// RGB optical depth is interpolated before exponentiation, so colored absorption
// stays independent of cell size and does not turn gray during upsampling.
float3 SampleVolumeTransmission(Texture3D volume,VolumetricFogData data,float depth,float2 uv)
{
    uv=(uv-data.ViewUV.zw)/max(data.ViewUV.xy,.000001);
    if(any(uv<0)||any(uv>1))return 1;
    float slice=GetSliceFromDepth(data.GridSliceParameters,depth);
    float count=rcp(data.GridSliceParameters.w);
    if(slice<=0)return 1;
    slice=min(slice,count);float lower=floor(slice),fraction=frac(slice);
    float3 a=lower<1?0:volume.SampleLevel(SamplerLinearClamp,float3(uv,(lower-.5)/count),0).rgb;
    float3 b=volume.SampleLevel(SamplerLinearClamp,float3(uv,(min(lower+1,count)-.5)/count),0).rgb;
    return exp(-lerp(a,b,fraction));
}
#endif
