// SPDX-FileCopyrightText: 2011-2022 Blender Foundation
// SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause
// Four-dimensional extension of BlenderNoise.hlsl. See BlenderNoise.LICENSE.txt.
#ifndef FLAX_BLENDER_NOISE_4D
#define FLAX_BLENDER_NOISE_4D
#include "./Flax/Math/BlenderNoise.hlsl"
uint BlenderNoiseHash(uint x,uint y,uint z,uint w)
{
    uint seed=0xdeadbeef+(4<<2)+13,a=seed+x,b=seed+y,c=seed+z;
    a-=c;a^=BlenderNoiseRotate(c,4);c+=b;
    b-=a;b^=BlenderNoiseRotate(a,6);a+=c;
    c-=b;c^=BlenderNoiseRotate(b,8);b+=a;
    a-=c;a^=BlenderNoiseRotate(c,16);c+=b;
    b-=a;b^=BlenderNoiseRotate(a,19);a+=c;
    c-=b;c^=BlenderNoiseRotate(b,4);b+=a;
    return BlenderNoiseFinalize(a+w,b,c);
}
// The 4D gradient selects three of four axes and their signs.
float BlenderNoiseGrad4(uint hash,float4 p)
{
    uint h=hash&31;float u=h<24?p.x:p.y,v=h<16?p.y:p.z,t=h<8?p.z:p.w;
    return ((h&1)?-u:u)+((h&2)?-v:v)+((h&4)?-t:t);
}
float BlenderSignedNoise(float4 p)
{
    p=fmod(p,100000)+.5*float4(abs(p.x)>=1000000,abs(p.y)>=1000000,abs(p.z)>=1000000,abs(p.w)>=1000000);
    int4 cell=(int4)floor(p);float4 f=p-floor(p),weight=float4(BlenderNoiseFade(f.x),BlenderNoiseFade(f.y),BlenderNoiseFade(f.z),BlenderNoiseFade(f.w));
    float sum=0;
    [unroll]for(int i=0;i<16;i++)
    {
        int4 c=int4(i&1,(i>>1)&1,(i>>2)&1,(i>>3)&1);float4 w=lerp(1-weight,weight,(float4)c);
        sum+=BlenderNoiseGrad4(BlenderNoiseHash(cell.x+c.x,cell.y+c.y,cell.z+c.z,cell.w+c.w),f-c)*w.x*w.y*w.z*w.w;
    }
    return sum*.8344;
}
float BlenderNoiseFBM(
        float4 p, float detail, float roughness, float lacunarity, bool normalized)
{
    float fscale = 1.0f;
    float amp = 1.0f;
    float maxamp = 0.0f;
    float sum = 0.0f;

    for (int i = 0; i <= int(detail); i++)

    {
        float t = BlenderSignedNoise(fscale * p);
        sum += t * amp;
        maxamp += amp;
        amp *= roughness;
        fscale *= lacunarity;
    }
    float rmd = detail - floor(detail);
    if (rmd != 0.0f)
    {
        float t = BlenderSignedNoise(fscale * p);
        float sum2 = sum + t * amp;
        return normalized ? lerp(0.5f * sum / maxamp + 0.5f, 0.5f * sum2 / (maxamp + amp) + 0.5f, rmd) :
                                              lerp(sum, sum2, rmd);
    }
    else
    {
        return normalized ? 0.5f * sum / maxamp + 0.5f : sum;
    }
}
float BlenderNoiseMultifractal(float4 p,
                                                                                            float detail,
                                                                                            float roughness,
                                                                                            float lacunarity)
{
    float value = 1.0f;
    float pwr = 1.0f;

    for (int i = 0; i <= int(detail); i++)

    {
        value *= (pwr * BlenderSignedNoise(p) + 1.0f);
        pwr *= roughness;
        p *= lacunarity;
    }

    float rmd = detail - floor(detail);
    if (rmd != 0.0f)
    {
        value *= (rmd * pwr * BlenderSignedNoise(p) + 1.0f);
    }

    return value;
}
float BlenderNoiseHeteroTerrain(
        float4 p, float detail, float roughness, float lacunarity, float offset)
{
    float pwr = roughness;


    float value = offset + BlenderSignedNoise(p);
    p *= lacunarity;

    for (int i = 1; i <= int(detail); i++)

    {
        float increment = (BlenderSignedNoise(p) + offset) * pwr * value;
        value += increment;
        pwr *= roughness;
        p *= lacunarity;
    }

    float rmd = detail - floor(detail);
    if (rmd != 0.0f)
    {
        float increment = (BlenderSignedNoise(p) + offset) * pwr * value;
        value += rmd * increment;
    }

    return value;
}
float BlenderNoiseHybrid(
        float4 p, float detail, float roughness, float lacunarity, float offset, float gain)
{
    float pwr = 1.0f;
    float value = 0.0f;
    float weight = 1.0f;

    for (int i = 0; (weight > 0.001f) && (i <= int(detail)); i++)

    {
        if (weight > 1.0f)
        {
            weight = 1.0f;
        }

        float signal = (BlenderSignedNoise(p) + offset) * pwr;
        pwr *= roughness;
        value += weight * signal;
        weight *= gain * signal;
        p *= lacunarity;
    }

    float rmd = detail - floor(detail);
    if ((rmd != 0.0f) && (weight > 0.001f))
    {
        if (weight > 1.0f)
        {
            weight = 1.0f;
        }
        float signal = (BlenderSignedNoise(p) + offset) * pwr;
        value += rmd * weight * signal;
    }

    return value;
}
float BlenderNoiseRidged(
        float4 p, float detail, float roughness, float lacunarity, float offset, float gain)
{
    float pwr = roughness;

    float signal = offset - abs(BlenderSignedNoise(p));
    signal *= signal;
    float value = signal;
    float weight = 1.0f;

    for (int i = 1; i <= int(detail); i++)

    {
        p *= lacunarity;
        weight = saturate(signal * gain);
        signal = offset - abs(BlenderSignedNoise(p));
        signal *= signal;
        signal *= weight;
        value += signal * pwr;
        pwr *= roughness;
    }

    return value;
}
float BlenderNoiseFractal(float4 p, float detail, float roughness, float lacunarity, float offset, float gain, int type, bool normalized)
{
    switch (type)
    {
    case 1: return BlenderNoiseMultifractal(p,detail,roughness,lacunarity);
    case 2: return BlenderNoiseHeteroTerrain(p,detail,roughness,lacunarity,offset);
    case 3: return BlenderNoiseHybrid(p,detail,roughness,lacunarity,offset,gain);
    case 4: return BlenderNoiseRidged(p,detail,roughness,lacunarity,offset,gain);
    default: return BlenderNoiseFBM(p,detail,roughness,lacunarity,normalized);
    }
}
float4 BlenderNoiseOffset4D(float seed)
{
    return float4(BlenderNoiseHashFloat(float2(seed,0)),BlenderNoiseHashFloat(float2(seed,1)),BlenderNoiseHashFloat(float2(seed,2)),BlenderNoiseHashFloat(float2(seed,3)))*100+100;
}
float4 BlenderNoiseTexture(float4 p,float scale,float detail,float roughness,float lacunarity,float distortion,float offset,float gain,int type,bool normalized,bool colorNeeded)
{
    p*=scale;detail=clamp(detail,0,15);roughness=max(roughness,0);
    if(distortion!=0)p+=float4(BlenderSignedNoise(p+BlenderNoiseOffset4D(0)),BlenderSignedNoise(p+BlenderNoiseOffset4D(1)),BlenderSignedNoise(p+BlenderNoiseOffset4D(2)),BlenderSignedNoise(p+BlenderNoiseOffset4D(3)))*distortion;
    float fac=BlenderNoiseFractal(p,detail,roughness,lacunarity,offset,gain,type,normalized);float3 color=fac;
    if(colorNeeded){color.g=BlenderNoiseFractal(p+BlenderNoiseOffset4D(4),detail,roughness,lacunarity,offset,gain,type,normalized);color.b=BlenderNoiseFractal(p+BlenderNoiseOffset4D(5),detail,roughness,lacunarity,offset,gain,type,normalized);}
    return float4(color,fac);
}
#endif
