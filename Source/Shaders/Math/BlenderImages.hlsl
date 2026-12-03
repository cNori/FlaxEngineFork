// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef FLAX_BLENDER_IMAGES
#define FLAX_BLENDER_IMAGES
#include "./Flax/Math/BlenderUtility.hlsl"
float4 BU_CubicWeights(float t)
{
    float s=1-t;return float4(s*s*s,3*t*t*t-6*t*t+4,-3*t*t*t+3*t*t+3*t+1,t*t*t)/6;
}
float4 BU_ImageSample(Texture2D image,float2 uv,int interpolation,int extension,bool derivativesAllowed)
{
    float2 dx=0,dy=0;
    if(derivativesAllowed){dx=ddx(uv);dy=ddy(uv);}
    if(extension==3)uv=1-abs(frac(uv*.5)*2-1);
    if(extension==2&&any(uv<0||uv>1))return 0;
    bool wrap=extension==0;
    if(interpolation==0)
    {
        if(derivativesAllowed)return wrap?image.SampleGrad(SamplerLinearWrap,uv,dx,dy):image.SampleGrad(SamplerLinearClamp,uv,dx,dy);
        return wrap?image.SampleLevel(SamplerLinearWrap,uv,0):image.SampleLevel(SamplerLinearClamp,uv,0);
    }
    if(interpolation==1)
        return wrap?image.SampleLevel(SamplerPointWrap,uv,0):image.SampleLevel(SamplerPointClamp,uv,0);
    // Bicubic reconstruction at the selected mip level, with explicit texel
    // centres. The derivatives are taken before wrapping/clipping the UVs.
    uint width,height,levels;image.GetDimensions(0,width,height,levels);
    float level=derivativesAllowed?max(0,.5*log2(max(dot(dx*float2(width,height),dx*float2(width,height)),dot(dy*float2(width,height),dy*float2(width,height))))):0;
    level=min(floor(level),(float)max((int)levels-1,0));image.GetDimensions((uint)level,width,height,levels);
    float2 pixel=uv*float2(width,height)-.5,base=floor(pixel),f=frac(pixel);
    float4 wx=BU_CubicWeights(f.x),wy=BU_CubicWeights(f.y),result=0;
    [unroll]for(int y=0;y<4;y++)[unroll]for(int x=0;x<4;x++)
    {
        float2 tap=(base+float2(x-1,y-1)+.5)/float2(width,height);
        result+=(wrap?image.SampleLevel(SamplerPointWrap,tap,level):image.SampleLevel(SamplerPointClamp,tap,level))*wx[x]*wy[y];
    }
    return result;
}
float2 BU_EnvironmentUV(float3 direction,int projection)
{
    direction=BU_Normalize(direction);
    if(projection==1)
    {
        float d=2*sqrt(max(direction.x*direction.x+direction.z*direction.z+(direction.y+1)*(direction.y+1),1e-20));
        return float2(direction.x/d+.5,direction.z/d+.5);
    }
    return float2(atan2(direction.y,direction.x)/6.28318530718+.5,acos(clamp(direction.z,-1,1))/3.14159265359);
}
float4 BU_Image(Texture2D image,float3 p,float3 normal,int projection,int interpolation,int extension,float blend,bool derivativesAllowed)
{
    if(projection==0)return BU_ImageSample(image,p.xy,interpolation,extension,derivativesAllowed);
    if(projection==2)return BU_ImageSample(image,BU_EnvironmentUV(p-.5,0),interpolation,extension,derivativesAllowed);
    if(projection==3)return BU_ImageSample(image,float2(atan2(p.y-.5,p.x-.5)/6.28318530718+.5,p.z),interpolation,extension,derivativesAllowed);
    float3 weight=abs(normal);
    if(blend<=0)weight=weight.x>=weight.y&&weight.x>=weight.z?float3(1,0,0):weight.y>=weight.z?float3(0,1,0):float3(0,0,1);
    else {weight=pow(weight,1/max(blend,1e-4));weight/=max(weight.x+weight.y+weight.z,1e-20);}
    return BU_ImageSample(image,p.yz,interpolation,extension,derivativesAllowed)*weight.x+BU_ImageSample(image,p.xz,interpolation,extension,derivativesAllowed)*weight.y+BU_ImageSample(image,p.xy,interpolation,extension,derivativesAllowed)*weight.z;
}
#endif
