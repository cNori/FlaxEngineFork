// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef REFLECTION_RECONSTRUCTION_INCLUDED
#define REFLECTION_RECONSTRUCTION_INCLUDED
#include "./Flax/GBuffer.hlsl"
float4 ReflectionCubic(float t)
{
    float t2=t*t,t3=t2*t;
    return float4(1-3*t+3*t2-t3,4-6*t2+3*t3,1+3*t+3*t2-3*t3,t3)*(1.0/6.0);
}
// A positive cubic footprint changes continuously as a low-resolution ray grid
// moves. Guide coordinates match the exact raster pixel used to launch each ray.
float4 ReconstructReflection(Texture2D radiance,float2 size,GBufferData data,float2 uv,GBufferSample center)
{
    if(all(size>=data.ScreenSize.xy-.5))return radiance.SampleLevel(SamplerLinearClamp,uv,0);
    float2 position=uv*size-.5,base=floor(position),fraction=frac(position);
    float4 wx=ReflectionCubic(fraction.x),wy=ReflectionCubic(fraction.y);
    float footprint=max(abs(data.InvProjectionMatrix[0][0])/size.x,abs(data.InvProjectionMatrix[1][1])/size.y);
    float tolerance=max(.02,abs(center.ViewPos.z)*footprint*.5);
    float4 color=0;float total=0;
    float4 values[16];float guides[16];float lights[16];
    float minimum=1,maximum=0,allGuides=1;
    UNROLL for(int y=0;y<4;y++)
    UNROLL for(int x=0;x<4;x++)
    {
        float2 pixel=clamp(base+float2(x-1,y-1),0,size-1),rayUV=(pixel+.5)/size;
        float2 guideUV=(floor(rayUV*data.ScreenSize.xy)+.5)*data.ScreenSize.zw;
        GBufferSample guide=SampleGBuffer(data,guideUV);
        float normalMatch=saturate(dot(center.Normal,guide.Normal));
        float planeDistance=abs(dot(guide.WorldPos-center.WorldPos,center.Normal));
        float materialDistance=abs(center.Roughness-guide.Roughness)*12+abs(center.Metalness-guide.Metalness)*12;
        float weight=wx[x]*wy[y]*smoothstep(.8,.98,normalMatch)*exp2(-planeDistance/tolerance-materialDistance);
        if(guide.ShadingModel!=center.ShadingModel)weight=0;
        float4 value=radiance.SampleLevel(SamplerPointClamp,rayUV,0);
        int index=y*4+x;
        values[index]=value;
        guides[index]=smoothstep(.8,.98,normalMatch)*exp2(-planeDistance/tolerance-materialDistance);
        if(guide.ShadingModel!=center.ShadingModel)guides[index]=0;
        allGuides=min(allGuides,guides[index]);
        float light=max(dot(value.rgb,float3(.2126,.7152,.0722)),0);
        lights[index]=light/(1+light);
        minimum=min(minimum,lights[index]);maximum=max(maximum,lights[index]);
        color+=value*weight;total+=weight;
    }
    float4 result=total>1e-8?color/total:0;
    // Follow coherent reflected edges along their tangent instead of magnifying
    // the ray-grid staircase. Opposing gradients cancel for thin lines/spokes.
    // Keep the original HD guide reconstruction at receiver geometry boundaries.
    BRANCH if(allGuides>.5 && maximum-minimum>max(.025,maximum*.1))
    {
        float2 gradient=0;float energy=0;
        UNROLL for(int gy=0;gy<3;gy++)
        UNROLL for(int gx=0;gx<3;gx++)
        {
            int i=gy*4+gx;
            float2 g=.5*float2(lights[i+1]+lights[i+5]-lights[i]-lights[i+4],
                                lights[i+4]+lights[i+5]-lights[i]-lights[i+1]);
            float2 d=float2(gx,gy)-fraction;
            float w=exp2(-dot(d,d)*.5);
            gradient+=g*w;energy+=length(g)*w;
        }
        float coherence=length(gradient)/max(energy,1e-6);
        float strength=smoothstep(.75,.98,coherence);
        BRANCH if(strength>0)
        {
            float2 n=gradient/max(length(gradient),1e-6),t=float2(-n.y,n.x);
            float4 directed=0;float weights=0;
            UNROLL for(int ay=0;ay<4;ay++)
            UNROLL for(int ax=0;ax<4;ax++)
            {
                float2 d=float2(ax-1,ay-1)-fraction;
                float along=dot(d,t),across=dot(d,n);
                float w=exp2(-2*(across*across/(.6*.6)+along*along/(1.4*1.4)))*guides[ay*4+ax];
                directed+=values[ay*4+ax]*w;weights+=w;
            }
            if(weights>1e-6)result=lerp(result,directed/weights,strength);
        }
    }
    return result;
}
#endif
