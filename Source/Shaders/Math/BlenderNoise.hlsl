// Blender 4.2 Noise Texture, ported to HLSL (1D, 2D and 3D).
// Copyright 2009-2010 Sony Pictures Imageworks Inc., et al. All Rights Reserved.
// Copyright 2011-2022 Blender Foundation.
// SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause
// Adapted from Cycles kernel/svm/{noise,fractal_noise,noisetex}.h and util/hash.h.
// Changes: HLSL types/intrinsics, prefixed symbols, dimensional overloads, shared
// graph outputs, and no evaluation of unused color channels. See BlenderNoise.LICENSE.txt.
#ifndef __BLENDER_NOISE__
#define __BLENDER_NOISE__

uint BlenderNoiseRotate(uint x, uint k) { return (x << k) | (x >> (32-k)); }
uint BlenderNoiseFinalize(uint a, uint b, uint c)
{
    c ^= b; c -= BlenderNoiseRotate(b, 14);
    a ^= c; a -= BlenderNoiseRotate(c, 11);
    b ^= a; b -= BlenderNoiseRotate(a, 25);
    c ^= b; c -= BlenderNoiseRotate(b, 16);
    a ^= c; a -= BlenderNoiseRotate(c, 4);
    b ^= a; b -= BlenderNoiseRotate(a, 14);
    c ^= b; c -= BlenderNoiseRotate(b, 24);
    return c;
}
uint BlenderNoiseHash(uint x)
{
    uint seed = 0xdeadbeefu + (1u << 2) + 13u;
    return BlenderNoiseFinalize(seed+x, seed, seed);
}
uint BlenderNoiseHash(uint x, uint y)
{
    uint seed = 0xdeadbeefu + (2u << 2) + 13u;
    return BlenderNoiseFinalize(seed+x, seed+y, seed);
}
uint BlenderNoiseHash(uint x, uint y, uint z)
{
    uint seed = 0xdeadbeefu + (3u << 2) + 13u;
    return BlenderNoiseFinalize(seed+x, seed+y, seed+z);
}
float BlenderNoiseHashFloat(float x) { return float(BlenderNoiseHash(asuint(x))) / 4294967295.0f; }
float BlenderNoiseHashFloat(float2 p) { return float(BlenderNoiseHash(asuint(p.x),asuint(p.y))) / 4294967295.0f; }
float BlenderNoiseFloorFrac(float x, out int cell)
{
    float lower = floor(x);
    cell = (int)lower;
    return x-lower;
}

float BlenderNoiseFade(float t)
{
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float BlenderNoiseNegateIf(float val, int condition)
{
    return (condition) ? -val : val;
}

float BlenderNoiseGrad1(int hash, float x)
{
    int h = hash & 15;
    float g = 1 + (h & 7);
    return BlenderNoiseNegateIf(g, h & 8) * x;
}

float BlenderPerlin1D(float x)
{
    int X;
    float fx = BlenderNoiseFloorFrac(x, X);
    float u = BlenderNoiseFade(fx);

    return lerp(BlenderNoiseGrad1(BlenderNoiseHash(X), fx), BlenderNoiseGrad1(BlenderNoiseHash(X + 1), fx - 1.0f), u);
}

float BlenderNoiseBiMix(float v0, float v1, float v2, float v3, float x, float y)
{
    float x1 = 1.0f - x;
    return (1.0f - y) * (v0 * x1 + v1 * x) + y * (v2 * x1 + v3 * x);
}

float BlenderNoiseTriMix(float v0,
                                                  float v1,
                                                  float v2,
                                                  float v3,
                                                  float v4,
                                                  float v5,
                                                  float v6,
                                                  float v7,
                                                  float x,
                                                  float y,
                                                  float z)
{
    float x1 = 1.0f - x;
    float y1 = 1.0f - y;
    float z1 = 1.0f - z;
    return z1 * (y1 * (v0 * x1 + v1 * x) + y * (v2 * x1 + v3 * x)) +
                  z * (y1 * (v4 * x1 + v5 * x) + y * (v6 * x1 + v7 * x));
}

float BlenderNoiseGrad2(int hash, float x, float y)
{
    int h = hash & 7;
    float u = h < 4 ? x : y;
    float v = 2.0f * (h < 4 ? y : x);
    return BlenderNoiseNegateIf(u, h & 1) + BlenderNoiseNegateIf(v, h & 2);
}

float BlenderNoiseGrad3(int hash, float x, float y, float z)
{
    int h = hash & 15;
    float u = h < 8 ? x : y;
    float vt = ((h == 12) || (h == 14)) ? x : z;
    float v = h < 4 ? y : vt;
    return BlenderNoiseNegateIf(u, h & 1) + BlenderNoiseNegateIf(v, h & 2);
}

float BlenderPerlin2D(float x, float y)
{
    int X;
    int Y;

    float fx = BlenderNoiseFloorFrac(x, X);
    float fy = BlenderNoiseFloorFrac(y, Y);

    float u = BlenderNoiseFade(fx);
    float v = BlenderNoiseFade(fy);

    float r = BlenderNoiseBiMix(BlenderNoiseGrad2(BlenderNoiseHash(X, Y), fx, fy),
                                      BlenderNoiseGrad2(BlenderNoiseHash(X + 1, Y), fx - 1.0f, fy),
                                      BlenderNoiseGrad2(BlenderNoiseHash(X, Y + 1), fx, fy - 1.0f),
                                      BlenderNoiseGrad2(BlenderNoiseHash(X + 1, Y + 1), fx - 1.0f, fy - 1.0f),
                                      u,
                                      v);

    return r;
}

float BlenderPerlin3D(float x, float y, float z)
{
    int X;
    int Y;
    int Z;

    float fx = BlenderNoiseFloorFrac(x, X);
    float fy = BlenderNoiseFloorFrac(y, Y);
    float fz = BlenderNoiseFloorFrac(z, Z);

    float u = BlenderNoiseFade(fx);
    float v = BlenderNoiseFade(fy);
    float w = BlenderNoiseFade(fz);

    float r = BlenderNoiseTriMix(BlenderNoiseGrad3(BlenderNoiseHash(X, Y, Z), fx, fy, fz),
                                        BlenderNoiseGrad3(BlenderNoiseHash(X + 1, Y, Z), fx - 1.0f, fy, fz),
                                        BlenderNoiseGrad3(BlenderNoiseHash(X, Y + 1, Z), fx, fy - 1.0f, fz),
                                        BlenderNoiseGrad3(BlenderNoiseHash(X + 1, Y + 1, Z), fx - 1.0f, fy - 1.0f, fz),
                                        BlenderNoiseGrad3(BlenderNoiseHash(X, Y, Z + 1), fx, fy, fz - 1.0f),
                                        BlenderNoiseGrad3(BlenderNoiseHash(X + 1, Y, Z + 1), fx - 1.0f, fy, fz - 1.0f),
                                        BlenderNoiseGrad3(BlenderNoiseHash(X, Y + 1, Z + 1), fx, fy - 1.0f, fz - 1.0f),
                                        BlenderNoiseGrad3(BlenderNoiseHash(X + 1, Y + 1, Z + 1), fx - 1.0f, fy - 1.0f, fz - 1.0f),
                                        u,
                                        v,
                                        w);
    return r;
}

float BlenderNoiseScale1(float result)
{
    return 0.2500f * result;
}

float BlenderNoiseScale2(float result)
{
    return 0.6616f * result;
}

float BlenderNoiseScale3(float result)
{
    return 0.9820f * result;
}

float BlenderSignedNoise(float p)
{
    float precision_correction = 0.5f * float(abs(p) >= 1000000.0f);


    p = fmod(p, 100000.0f) + precision_correction;

    return BlenderNoiseScale1(BlenderPerlin1D(p));
}

float BlenderSignedNoise(float2 p)
{
    float2 precision_correction = 0.5f * float2(float(abs(p.x) >= 1000000.0f),
                                                                                                      float(abs(p.y) >= 1000000.0f));

    p = fmod(p, 100000.0f) + precision_correction;

    return BlenderNoiseScale2(BlenderPerlin2D(p.x, p.y));
}

float BlenderSignedNoise(float3 p)
{
    float3 precision_correction = 0.5f * float3(float(abs(p.x) >= 1000000.0f),
                                                                                                      float(abs(p.y) >= 1000000.0f),
                                                                                                      float(abs(p.z) >= 1000000.0f));

    p = fmod(p, 100000.0f) + precision_correction;

    return BlenderNoiseScale3(BlenderPerlin3D(p.x, p.y, p.z));
}

float BlenderNoiseFBM(
        float p, float detail, float roughness, float lacunarity, bool normalized)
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

float BlenderNoiseFBM(
        float2 p, float detail, float roughness, float lacunarity, bool normalized)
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

float BlenderNoiseFBM(
        float3 p, float detail, float roughness, float lacunarity, bool normalized)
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

float BlenderNoiseMultifractal(float p,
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

float BlenderNoiseMultifractal(float2 p,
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

float BlenderNoiseMultifractal(float3 p,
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
        float p, float detail, float roughness, float lacunarity, float offset)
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

float BlenderNoiseHeteroTerrain(
        float2 p, float detail, float roughness, float lacunarity, float offset)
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

float BlenderNoiseHeteroTerrain(
        float3 p, float detail, float roughness, float lacunarity, float offset)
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
        float p, float detail, float roughness, float lacunarity, float offset, float gain)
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

float BlenderNoiseHybrid(
        float2 p, float detail, float roughness, float lacunarity, float offset, float gain)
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

float BlenderNoiseHybrid(
        float3 p, float detail, float roughness, float lacunarity, float offset, float gain)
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
        float p, float detail, float roughness, float lacunarity, float offset, float gain)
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

float BlenderNoiseRidged(
        float2 p, float detail, float roughness, float lacunarity, float offset, float gain)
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

float BlenderNoiseRidged(
        float3 p, float detail, float roughness, float lacunarity, float offset, float gain)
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

float BlenderNoiseOffset1D(float seed)
{
    return 100.0f + BlenderNoiseHashFloat(seed) * 100.0f;
}

float2 BlenderNoiseOffset2D(float seed)
{
    return float2(100.0f + BlenderNoiseHashFloat(float2(seed, 0.0f)) * 100.0f,
                                          100.0f + BlenderNoiseHashFloat(float2(seed, 1.0f)) * 100.0f);
}

float3 BlenderNoiseOffset3D(float seed)
{
    return float3(100.0f + BlenderNoiseHashFloat(float2(seed, 0.0f)) * 100.0f,
                                          100.0f + BlenderNoiseHashFloat(float2(seed, 1.0f)) * 100.0f,
                                          100.0f + BlenderNoiseHashFloat(float2(seed, 2.0f)) * 100.0f);
}

// Type encoding is shared with the material node: fBM, multifractal,
// hetero terrain, hybrid multifractal, ridged multifractal.
float BlenderNoiseFractal(float p, float detail, float roughness, float lacunarity, float offset, float gain, int type, bool normalized)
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

float4 BlenderNoiseTexture(float p, float scale, float detail, float roughness, float lacunarity, float distortion, float offset, float gain, int type, bool normalized, bool colorNeeded)
{
    p *= scale;
    detail = clamp(detail,0.0,15.0);
    roughness = max(roughness,0.0);
    if (distortion != 0)
    {
        p += BlenderSignedNoise(p+BlenderNoiseOffset1D(0.0))*distortion;
    }
    float fac = BlenderNoiseFractal(p,detail,roughness,lacunarity,offset,gain,type,normalized);
    float3 color = fac;
    if (colorNeeded)
    {
        color.g = BlenderNoiseFractal(p+BlenderNoiseOffset1D(1.0),detail,roughness,lacunarity,offset,gain,type,normalized);
        color.b = BlenderNoiseFractal(p+BlenderNoiseOffset1D(2.0),detail,roughness,lacunarity,offset,gain,type,normalized);
    }
    return float4(color,fac);
}

// Type encoding is shared with the material node: fBM, multifractal,
// hetero terrain, hybrid multifractal, ridged multifractal.
float BlenderNoiseFractal(float2 p, float detail, float roughness, float lacunarity, float offset, float gain, int type, bool normalized)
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

float4 BlenderNoiseTexture(float2 p, float scale, float detail, float roughness, float lacunarity, float distortion, float offset, float gain, int type, bool normalized, bool colorNeeded)
{
    p *= scale;
    detail = clamp(detail,0.0,15.0);
    roughness = max(roughness,0.0);
    if (distortion != 0)
    {
        p += float2(BlenderSignedNoise(p+BlenderNoiseOffset2D(0.0)),BlenderSignedNoise(p+BlenderNoiseOffset2D(1.0)))*distortion;
    }
    float fac = BlenderNoiseFractal(p,detail,roughness,lacunarity,offset,gain,type,normalized);
    float3 color = fac;
    if (colorNeeded)
    {
        color.g = BlenderNoiseFractal(p+BlenderNoiseOffset2D(2.0),detail,roughness,lacunarity,offset,gain,type,normalized);
        color.b = BlenderNoiseFractal(p+BlenderNoiseOffset2D(3.0),detail,roughness,lacunarity,offset,gain,type,normalized);
    }
    return float4(color,fac);
}

// Type encoding is shared with the material node: fBM, multifractal,
// hetero terrain, hybrid multifractal, ridged multifractal.
float BlenderNoiseFractal(float3 p, float detail, float roughness, float lacunarity, float offset, float gain, int type, bool normalized)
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

float4 BlenderNoiseTexture(float3 p, float scale, float detail, float roughness, float lacunarity, float distortion, float offset, float gain, int type, bool normalized, bool colorNeeded)
{
    p *= scale;
    detail = clamp(detail,0.0,15.0);
    roughness = max(roughness,0.0);
    if (distortion != 0)
    {
        p += float3(BlenderSignedNoise(p+BlenderNoiseOffset3D(0.0)),BlenderSignedNoise(p+BlenderNoiseOffset3D(1.0)),BlenderSignedNoise(p+BlenderNoiseOffset3D(2.0)))*distortion;
    }
    float fac = BlenderNoiseFractal(p,detail,roughness,lacunarity,offset,gain,type,normalized);
    float3 color = fac;
    if (colorNeeded)
    {
        color.g = BlenderNoiseFractal(p+BlenderNoiseOffset3D(3.0),detail,roughness,lacunarity,offset,gain,type,normalized);
        color.b = BlenderNoiseFractal(p+BlenderNoiseOffset3D(4.0),detail,roughness,lacunarity,offset,gain,type,normalized);
    }
    return float4(color,fac);
}

#endif
