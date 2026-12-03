// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef __LIGHT_EMISSION__
#define __LIGHT_EMISSION__
float3 SampleLightEmission(Texture2D profile,float3 world,float3 position,float3 right,float3 up)
{
    float3 delta=world-position;
    float3 d=delta*rsqrt(max(dot(delta,delta),1e-12));
    float3 forward=cross(right,up);
    float3 local=float3(dot(d,right),dot(d,up),dot(d,forward));
    float2 uv=float2(atan2(local.x,local.z)/(2*PI)+.5,acos(clamp(local.y,-1,1))/PI);
    uint width,height;profile.GetDimensions(width,height);
    uv.y=clamp(uv.y,.5/max(height,1),1-.5/max(height,1));
    return max(profile.SampleLevel(SamplerLinearWrap,uv,0).rgb,0);
}
#endif
