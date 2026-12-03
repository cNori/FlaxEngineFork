// Copyright (c) Wojciech Figat. All rights reserved.
#define USE_GBUFFER_CUSTOM_DATA
#include "./Flax/Common.hlsl"
#include "./Flax/GBuffer.hlsl"
#include "./Flax/Lighting/BRDF.hlsl"
#include "./Flax/PostFX/GammaCorrectionCommon.hlsl"
META_CB_BEGIN(0, Data)
GBufferData GBuffer;
float4 UVScaleBias;
int Mode;
float DepthRange;
float MotionScale;
int EncodeColor;
META_CB_END
DECLARE_GBUFFERDATA_ACCESS(GBuffer)
Texture2D Motion : register(t5);
Texture2D Emissive : register(t6);
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_DebugView(Quad_VS2PS input) : SV_Target
{
    float2 uv = input.TexCoord * UVScaleBias.xy + UVScaleBias.zw;
    if (Mode == 12)
        return float4(saturate(Motion.SampleLevel(SamplerPointClamp, uv, 0).xy * MotionScale + 0.5), 0.5, 1);
    if (Mode == 11)
    {
        float3 color = SAMPLE_RT(Emissive, uv).rgb;
        return float4(EncodeColor ? LinearToSrgb(max(color, 0)) : color, 1);
    }
    if (abs(SampleZ(uv) - DEPTH_RANGE_MAX) < 1e-8)
        return float4(0, 0, 0, 1);
    GBufferSample surface = SampleGBuffer(GetGBufferData(), uv);
    // Unlit materials have no diffuse response; retain their visible color in color-inspection views.
    if (surface.ShadingModel == SHADING_MODEL_UNLIT && (Mode == 0 || Mode == 10))
    {
        float3 color = SAMPLE_RT(Emissive, uv).rgb;
        return float4(EncodeColor ? LinearToSrgb(max(color, 0)) : color, 1);
    }
    float3 result = 0;
    bool colorChannel = false;
    switch (Mode)
    {
    case 0: result = surface.Color; colorChannel = true; break;
    case 1: result = surface.Normal * 0.5 + 0.5; break;
    case 2: result = saturate(log2(1 + max(surface.ViewPos.z, 0)) / log2(1 + DepthRange)); break;
    case 3: result = surface.AO; break;
    case 4: result = surface.Roughness; break;
    case 5: result = surface.Metalness; break;
    case 6: result = surface.Specular; break;
    case 7: result = GetSpecularColor(surface); colorChannel = true; break;
    case 8: result = surface.CustomData.rgb; colorChannel = true; break;
    case 9:
        switch (surface.ShadingModel)
        {
        case SHADING_MODEL_UNLIT: result = float3(1, 0.44, 0.929); break;
        case SHADING_MODEL_LIT: result = float3(0.768, 0.988, 0.388); break;
        case SHADING_MODEL_SUBSURFACE: result = float3(0.478, 0.086, 0.098); break;
        case SHADING_MODEL_FOLIAGE: result = float3(0.182, 0.711, 0.235); break;
        default: result = 1; break;
        }
        break;
    case 10: result = surface.Color * surface.AO; colorChannel = true; break;
    }
    if (colorChannel && EncodeColor)
        result = LinearToSrgb(max(result, 0));
    return float4(result, 1);
}
