// Copyright (c) Wojciech Figat. All rights reserved.
#include "./Flax/Common.hlsl"
META_CB_BEGIN(0, CoverageData)
uint RayCapacity;uint TraceWidth;uint TraceHeight;uint BinCount;
uint InstanceCount;uint HasSky;uint2 Padding;
META_CB_END
#ifdef _CS_MissCoverage
Texture2D<float4> CoverageMask : register(t0);
RWBuffer<uint> CoverageCounts : register(u0);
groupshared uint2 CoverageGroup[64];
META_CS(true,FEATURE_LEVEL_SM5)
[numthreads(8,8,1)]
void CS_MissCoverage(uint3 id:SV_DispatchThreadID,uint lane:SV_GroupIndex)
{
    bool valid=id.x<TraceWidth && id.y<TraceHeight;
    CoverageGroup[lane]=uint2(valid && CoverageMask.Load(int3(id.xy,0)).r>0?1:0,valid?1:0);
    GroupMemoryBarrierWithGroupSync();
    UNROLL for(uint step=32;step>0;step>>=1)
    {
        if(lane<step)CoverageGroup[lane]+=CoverageGroup[lane+step];
        GroupMemoryBarrierWithGroupSync();
    }
    if(lane==0){InterlockedAdd(CoverageCounts[0],CoverageGroup[0].x);InterlockedAdd(CoverageCounts[1],CoverageGroup[0].y);}
}
#endif

#ifdef _PS_MissMask
#include "./Flax/GBuffer.hlsl"
META_CB_BEGIN(1, MissMaskData)
GBufferData GBuffer;
float RoughnessThreshold;float FadeOutDistance;float2 MaskPadding;
META_CB_END
DECLARE_GBUFFERDATA_ACCESS(GBuffer)
Texture2D ReflectionResult : register(t4);
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_MissMask(Quad_VS2PS input) : SV_Target0
{
    GBufferSample surface = SampleGBuffer(GetGBufferData(), input.TexCoord);
    float miss = 0;
    if (surface.ShadingModel != SHADING_MODEL_UNLIT && surface.Roughness <= RoughnessThreshold && surface.ViewPos.z <= FadeOutDistance)
        miss = 1 - saturate(ReflectionResult.SampleLevel(SamplerPointClamp, input.TexCoord, 0).a);
    return float4(miss.xxx, 1);
}
#endif
