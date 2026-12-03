// Copyright (c) Wojciech Figat. All rights reserved.
// Independent bounded-work realtime procedural kernels for the Blender node interfaces.
#ifndef FLAX_BLENDER_EXTENDED_TEXTURES
#define FLAX_BLENDER_EXTENDED_TEXTURES
#include "./Flax/Math/BlenderUtility.hlsl"
uint BE_Hash(uint x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
float BE_Random(uint x)
{
    return (BE_Hash(x) >> 8) * (1.0 / 16777216.0);
}
float3 BE_Gabor(float3 p, int dimensions, float frequency, float anisotropy, float angle, float3 orientation)
{
    int3 cell = (int3)floor(p);
    float2 sum = 0;
    float energy = 0;
    int z0 = dimensions == 0 ? 0 : -1, z1 = dimensions == 0 ? 0 : 1;
    [loop] for (int z = z0; z <= z1; z++)[loop] for (int y = -1; y <= 1; y++)[loop] for (int x = -1; x <= 1; x++)
    {
        int3 q = cell + int3(x, y, z);
        uint h = BE_Hash(asuint(q.x) * 0x9e3779b9u ^ asuint(q.y) * 0x85ebca6bu ^ asuint(q.z) * 0xc2b2ae35u);
        [unroll] for (uint k = 0; k < 2; k++)
        {
            uint seed = BE_Hash(h + k * 0x27d4eb2du);
            float3 offset = float3(BE_Random(seed), BE_Random(seed + 1), BE_Random(seed + 2));
            float3 delta = p - (float3(q) + offset);
            if (dimensions == 0)
                delta.z = 0;
            float r2 = dot(delta, delta);
            if (r2 > 1)
                continue;
            float phi = 6.28318530718 * BE_Random(seed + 3);
            float3 randomDirection = float3(cos(phi), sin(phi), dimensions == 0 ? 0 : BE_Random(seed + 4) * 2 - 1);
            float3 target = dimensions == 0 ? float3(cos(angle), sin(angle), 0) : BU_Normalize(orientation);
            if (dot(target, target) < .001)
                target = float3(1, 0, 0);
            float3 direction = BU_Normalize(lerp(randomDirection, target, saturate(anisotropy)));
            float phase = 6.28318530718 * (max(frequency, 0) * dot(delta, direction) + BE_Random(seed + 5));
            float window = exp(-3.14159265359 * r2) * (1 - r2) * (1 - r2);
            sum += window * float2(cos(phase), sin(phase));
            energy += window;
        }
    }
    float magnitude = length(sum);
    return float3(.5 + .5 * sum.x / max(sqrt(max(energy, .000001)), 1), frac(atan2(sum.y, sum.x) / 6.28318530718 + .5),
                  saturate(magnitude / max(energy, .000001)));
}
float3 BE_Perez(float theta, float gamma, float3 A, float3 B, float3 C, float3 D, float3 E)
{
    return (1 + A * exp(B / max(cos(theta), .01))) * (1 + C * exp(D * gamma) + E * cos(gamma) * cos(gamma));
}
float3 BE_Preetham(float3 direction, float3 sun, float turbidity, float albedo)
{
    direction = BU_Normalize(direction);
    sun = BU_Normalize(sun);
    float T = clamp(turbidity, 1, 20);
    float theta = acos(clamp(direction.z, .001, 1)), ts = acos(clamp(sun.z, .001, 1)),
          gamma = acos(clamp(dot(direction, sun), -1, 1));
    float3 A = float3(.1787 * T - 1.463, -.0193 * T - .2592, -.0167 * T - .2608);
    float3 B = float3(-.3554 * T + .4275, -.0665 * T + .0008, -.095 * T + .0092);
    float3 C = float3(-.0227 * T + 5.3251, -.0004 * T + .2125, -.0079 * T + .2102);
    float3 D = float3(.1206 * T - 2.5771, -.0641 * T - .8989, -.0441 * T - 1.6537);
    float3 E = float3(-.067 * T + .3703, -.0033 * T + .0452, -.0109 * T + .0529);
    float t2 = ts * ts, t3 = t2 * ts;
    float Y = (4.0453 * T - 4.971) * tan((4.0 / 9 - T / 120) * (3.14159265359 - 2 * ts)) - .2155 * T + 2.4192;
    float zx = T * T * (.00165 * t3 - .00374 * t2 + .00208 * ts) +
               T * (-.02902 * t3 + .06377 * t2 - .03202 * ts + .00394) +
               (.11693 * t3 - .21196 * t2 + .06052 * ts + .25885);
    float zy = T * T * (.00275 * t3 - .00610 * t2 + .00316 * ts) +
               T * (-.04214 * t3 + .08970 * t2 - .04153 * ts + .00515) +
               (.15346 * t3 - .26756 * t2 + .06670 * ts + .26688);
    float3 yxy =
        float3(max(Y, 0), zx, zy) * BE_Perez(theta, gamma, A, B, C, D, E) / max(BE_Perez(0, ts, A, B, C, D, E), .00001);
    float3 xyz = float3(yxy.y * yxy.x / max(yxy.z, .0001), yxy.x, (1 - yxy.y - yxy.z) * yxy.x / max(yxy.z, .0001));
    float3 rgb = max(float3(dot(xyz, float3(3.2406, -1.5372, -.4986)), dot(xyz, float3(-.9689, 1.8758, .0415)),
                            dot(xyz, float3(.0557, -.204, 1.057))),
                     0) *
                 .05;
    return direction.z >= 0 ? rgb : rgb * saturate(albedo) * .2;
}
float BE_Falloff(int mode, float strength, float smooth, float distance)
{
    float d = max(distance * .01, .00001);
    float factor = mode == 0 ? 1 : mode == 1 ? d : d * d;
    return max(strength, 0) * factor * d * d / max(d * d + max(smooth, 0), .00000001);
}
float2 BE_SphereInterval(float3 p, float3 d, float r)
{
    float b = dot(p, d), c = dot(p, p) - r * r, h = b * b - c;
    return h < 0 ? float2(1, -1) : float2(-b - sqrt(h), -b + sqrt(h));
}
float3 BE_Atmosphere(float3 d, float elevation, float rotation, float altitude, float air, float aerosol, float ozone,
                     float sunSize, float intensity, int disc, int multiple)
{
    const float ground = 6360000, top = 6460000;
    float3 origin = float3(0, 0, ground + max(altitude, 1));
    d = BU_Normalize(d);
    float3 sun = float3(cos(elevation) * cos(rotation), cos(elevation) * sin(rotation), sin(elevation));
    float2 interval = BE_SphereInterval(origin, d, top), planet = BE_SphereInterval(origin, d, ground);
    float rayLength = max(interval.y, 0);
    if (planet.x > 0)
        rayLength = min(rayLength, planet.x);
    float3 betaR = float3(5.802, 13.558, 33.1) * .000001 * max(air, 0), betaM = .000021 * max(aerosol, 0),
           betaO = float3(.65, 1.881, .085) * .000001 * max(ozone, 0);
    float3 sum = 0, optical = 0;
    float ds = rayLength / 12;
    float mu = dot(d, sun);
    float phaseR = 3 / (16 * PI) * (1 + mu * mu), g = .8;
    float phaseM =
        3 / (8 * PI) * (1 - g * g) * (1 + mu * mu) / ((2 + g * g) * pow(max(1 + g * g - 2 * g * mu, .0001), 1.5));
    [loop] for (int i = 0; i < 12; i++)
    {
        float3 p = origin + d * ((i + .5) * ds);
        float h = max(length(p) - ground, 0);
        float r = exp(-h / 8000), m = exp(-h / 1200), o = max(1 - abs(h - 25000) / 15000, 0);
        float3 extinction = betaR * r + betaM * m + betaO * o;
        optical += extinction * ds * .5;
        float sunLength = BE_SphereInterval(p, sun, top).y;
        float3 sunDepth = 0;
        float2 hitGround = BE_SphereInterval(p, sun, ground);
        bool blocked = hitGround.x > 0;
        [unroll] for (int j = 0; j < 6; j++)
        {
            float sh = max(length(p + sun * ((j + .5) * sunLength / 6)) - ground, 0);
            sunDepth +=
                (betaR * exp(-sh / 8000) + betaM * exp(-sh / 1200) + betaO * max(1 - abs(sh - 25000) / 15000, 0)) *
                sunLength / 6;
        }
        float3 incoming = blocked ? 0 : exp(-sunDepth);
        if (multiple != 0)
            incoming += (1 - exp(-sunDepth)) * .18;
        sum += exp(-optical) * incoming * (betaR * r * phaseR + betaM * m * phaseM) * ds;
        optical += extinction * ds * .5;
    }
    if (disc != 0 && dot(d, sun) > cos(max(sunSize, .0001) * .5))
        sum += exp(-optical) * 10;
    return max(sum * 20 * max(intensity, 0), 0);
}

// Hosek-Wilkie analytic distribution, RGB coefficients fitted on CPU from the
// original BSD-licensed dataset (L. Hosek and A. Wilkie, 2012-2013).
float3 BE_Hosek(float3 direction, float3 sun, float3 A, float3 B, float3 C, float3 D, float3 E, float3 F, float3 G,
                float3 I, float3 H, float3 radiance)
{
    direction = BU_Normalize(direction);
    sun = BU_Normalize(sun);
    float ct = max(direction.z, 0), cg = clamp(dot(direction, sun), -1, 1), gamma = acos(cg);
    float3 mie = (1 + cg * cg) / pow(max(1 + H * H - 2 * H * cg, .0001), 1.5);
    float3 sky =
        (1 + A * exp(B / (ct + .01))) * (C + D * exp(E * gamma) + F * cg * cg + G * mie + I * sqrt(ct)) * radiance;
    return direction.z >= 0 ? max(sky, 0) : 0;
}
#endif
