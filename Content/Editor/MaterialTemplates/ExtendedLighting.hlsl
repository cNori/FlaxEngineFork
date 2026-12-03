// Copyright (c) Wojciech Figat. All rights reserved.
// Per-pixel V2 closure lighting. Reuses V2 light selection, shadows and probes.
static int BE_ActiveLight = -2;
LightData BE_Light(int index)
{
    if (index < 0)
        return DirectionalLight;
    return GetLocalLight(index);
}
bool BE_HasLight(int index)
{
    return any(BE_Light(index).Color > 0);
}
float3 BE_LightVector(int index, float3 world)
{
    LightData l = BE_Light(index);
    return index < 0 ? l.Direction : BU_Normalize(l.Position - world);
}
float BE_LightDistance(int index, float3 world)
{
    return index < 0 ? 0 : length(BE_Light(index).Position - world);
}
GBufferSample BE_GBuffer(MaterialInput input, Material m, int model)
{
    GBufferSample b = (GBufferSample)0;
    b.WorldPos = input.WorldPosition;
    b.ViewPos = mul(float4(input.WorldPosition, 1), ViewMatrix).xyz;
    b.Normal = BU_Normalize(mul(m.TangentNormal, input.TBN));
    b.Color = m.Color;
    b.Roughness = max(m.Roughness, .001);
    b.Specular = m.Specular;
    b.Metalness = m.Metalness;
    b.AO = m.AO;
    b.ShadingModel = model;
    b.CustomData = float4(m.SubsurfaceColor, m.Opacity);
    return b;
}
float BE_Visibility(int index, GBufferSample b)
{
    LightData l = BE_Light(index);
    float visibility = 1;
#if !LIGHTING_NO_SHADOW
    if (index < 0 && l.ShadowsBufferAddress != 0)
        visibility = V2ShadowData.x > 0 ? ForwardArrayShadows::SampleDirectionalLightShadow(l, ShadowsBuffer,
                                                                                            DirectionalShadowArray, b)
                                              .SurfaceShadow
                                        : SampleDirectionalLightShadow(l, ShadowsBuffer, ShadowMap, b).SurfaceShadow;
    else if (V2ShadowData.x > 0 && l.ShadowsBufferAddress != 0)
    {
        bool spot = l.SpotAngles.x > -2;
        if (index == 0)
            visibility = SampleForwardArrayShadow(l, LocalShadowArray0, b, spot).SurfaceShadow;
        if (index == 1)
            visibility = SampleForwardArrayShadow(l, LocalShadowArray1, b, spot).SurfaceShadow;
        if (index == 2)
            visibility = SampleForwardArrayShadow(l, LocalShadowArray2, b, spot).SurfaceShadow;
        if (index == 3)
            visibility = SampleForwardArrayShadow(l, LocalShadowArray3, b, spot).SurfaceShadow;
    }
    visibility *= SampleLightVolumeShadow(VolumeShadowAtlas, VolumeShadowDescriptors, l, b.WorldPos);
#endif
    return saturate(visibility);
}
float3 BE_StandardRadiance(MaterialInput input, Material material, int model)
{
    GBufferSample b = BE_GBuffer(input, material, model);
    float3 result = material.Emissive;
    [loop] for (int i = -1; i < (int)LocalLightsCount; i++)
    {
        if (!BE_HasLight(i) || (BE_ActiveLight != -2 && BE_ActiveLight != i))
            continue;
        LightData l = BE_Light(i);
        if(i>=0)l=GetLocalLightAt(i,input.WorldPosition);
        float shadow = BE_Visibility(i, b);
        result += GetLighting(ViewPos, l, b, shadow.xxxx, i >= 0, l.SpotAngles.x > -2).rgb;
    }
    if (BE_ActiveLight == -2)
        result += GetSkyLightLighting(SkyLight, b, SkyLightTexture).rgb;
    return max(result, 0);
}
float3 BE_FresnelConductor(float3 eta, float3 k, float cosine)
{
    float c = saturate(cosine), c2 = c * c, s2 = 1 - c2;
    float3 e2 = eta * eta, k2 = k * k, t0 = e2 - k2 - s2;
    float3 a2b2 = sqrt(t0 * t0 + 4 * e2 * k2), a = sqrt(max((a2b2 + t0) * .5, 0));
    float3 rs = (a2b2 + c2 - 2 * a * c) / max(a2b2 + c2 + 2 * a * c, .000001);
    float3 rp = rs * (c2 * a2b2 + s2 * s2 - 2 * a * c * s2) / max(c2 * a2b2 + s2 * s2 + 2 * a * c * s2, .000001);
    return saturate((rp + rs) * .5);
}
// Bounded tangent-lobe hair shading for realtime mesh/card geometry. It does
// not claim Cycles strand intersection or multiple-scattering equivalence.
float3 BE_HairColor(int method, float3 color, float melanin, float redness, float3 tint, float3 absorption)
{
    if (method == 2)
        return saturate(color);
    if (method == 1)
    {
        float m = -log(max(1 - saturate(melanin), .00001));
        absorption = m * lerp(float3(.506, .841, 1.653), float3(.343, .733, 1.924), saturate(redness));
        absorption += pow(-log(max(saturate(tint), .00001)), 2);
    }
    return exp(-2 * max(absorption, 0));
}
float BE_HairGaussian(float angle, float width)
{
    width = max(width, .025);
    return exp(-.5 * pow(angle / width, 2)) / (sqrt(2 * PI) * width);
}
float3 BE_ClosureBRDF(int kind, float3 color, float roughness, float anisotropy, float3 tangent, float3 eta,
                      float3 extinction, float ior, float size, float smooth, float rotation, float3 N, float3 V,
                      float3 L)
{
    float nl = dot(N, L), nv = max(abs(dot(N, V)), .0001);
    float3 H = BU_Normalize(V + L);
    float nh = saturate(dot(N, H)), vh = saturate(dot(V, H));
    float r = max(roughness, .025), a = r * r;
    float3 F = F_Schlick(color, vh);
    if (kind == 1)
    {
        float sigma = roughness * roughness, A = 1 - .5 * sigma / (sigma + .33), B = .45 * sigma / (sigma + .09);
        float sv = sqrt(saturate(1 - nv * nv)), sl = sqrt(saturate(1 - nl * nl));
        float c = dot(BU_Normalize(V - N * nv), BU_Normalize(L - N * nl));
        return color * (A + B * max(c, 0) * sv * sl / max(nv, max(nl, .0001))) / PI;
    }
    if (kind == 11)
        return color / PI * (nl < 0 ? 1 : 0);
    if (kind == 10 || kind == 110)
    {
        float angle = acos(kind == 110 ? saturate(dot(reflect(-L, N), V)) : saturate(nl));
        float limit = saturate(size) * PI;
        return color * (1 - smoothstep(limit, max(limit + smooth * PI, limit + .00001), angle)) / PI;
    }
    if (kind == 4 || kind == 5 || kind == 44)
    {
        float tv = clamp(dot(tangent, V), -.999, .999), tl = clamp(dot(tangent, L), -.999, .999);
        float theta = asin(tv) + asin(tl);
        float3 pv = BU_Normalize(V - tangent * tv), pl = BU_Normalize(L - tangent * tl);
        float azimuth = clamp(dot(pv, pl), -1, 1);
        float radial = max(anisotropy, .025), exponent = max(2 / (radial * radial) - 2, 0);
        float reflection = pow(saturate(.5 + .5 * azimuth), exponent) * (exponent + 1) / (2 * PI);
        float transmission = pow(saturate(.5 - .5 * azimuth), exponent) * (exponent + 1) / (2 * PI);
        if (kind != 5)
            return color * BE_HairGaussian(theta - rotation, r) * (kind == 44 ? transmission : reflection);
        float fresnel = BU_Fresnel(max(ior, 1.01), sqrt(saturate(1 - tv * tv)));
        float R = BE_HairGaussian(theta - 2 * rotation, r) * reflection * fresnel * max(eta.x, 0);
        float TT = BE_HairGaussian(theta + rotation, r * max(size, .1)) * transmission * (1 - fresnel) * max(eta.y, 0);
        float TRT = BE_HairGaussian(theta + 4 * rotation, r * 2) * reflection * fresnel * (1 - fresnel) * max(eta.z, 0);
        return R.xxx * (1 + saturate(smooth)) + color * TT + color * color * TRT;
    }
    if (kind == 9)
    {
        float sinH = sqrt(saturate(1 - nh * nh));
        float D = (2 + 1 / r) * pow(max(sinH, .00001), 1 / r) / (2 * PI);
        return color * D / (4 * max(nv + saturate(nl) - nv * saturate(nl), .00001));
    }
    if (kind == 15)
    {
        float3 radius = max(eta * max(size, 0), .001);
        float3 wrap = saturate((nl + radius) / (1 + radius));
        return color * wrap / max(abs(nl), .0001) / PI;
    }
    float D, vis;
    if (abs(anisotropy) > .0001)
    {
        float aspect = sqrt(1 - .9 * saturate(abs(anisotropy)));
        float ax = max(a / aspect, .001), ay = max(a * aspect, .001);
        if (anisotropy < 0)
        {
            float q = ax;
            ax = ay;
            ay = q;
        }
        float3 T = BU_Normalize(tangent - N * dot(tangent, N)), B = cross(N, T);
        if (dot(T, T) < .1)
        {
            T = BU_Normalize(cross(abs(N.z) < .9 ? float3(0, 0, 1) : float3(0, 1, 0), N));
            B = cross(N, T);
        }
        float3 tr = T * cos(rotation * 2 * PI) + B * sin(rotation * 2 * PI), br = cross(N, tr);
        float d = pow(dot(H, tr) / ax, 2) + pow(dot(H, br) / ay, 2) + nh * nh;
        D = 1 / (PI * ax * ay * max(d * d, .000001));
        float lv = sqrt(1 + (pow(ax * dot(V, tr), 2) + pow(ay * dot(V, br), 2)) / (nv * nv));
        float ll = sqrt(1 + (pow(ax * dot(L, tr), 2) + pow(ay * dot(L, br), 2)) / max(nl * nl, .000001));
        vis = 1 / max(2 * nv * abs(nl) * (lv + ll), .000001);
    }
    else
    {
        int distribution = size >= 10 ? (int)size - 10 : 1;
        if (distribution == 0)
        {
            float nh2 = max(nh * nh, .000001);
            D = exp((nh2 - 1) / max(a * a * nh2, .000001)) / max(PI * a * a * nh2 * nh2, .000001);
        }
        else if (kind == 3 && distribution == 2)
        {
            float exponent = max(2 / (a * a) - 2, 0);
            D = (exponent + 2) / (2 * PI) * pow(nh, exponent);
        }
        else
            D = D_GGX(a, nh);
        vis = V_Smith(a, nv, max(abs(nl), .0001));
    }
    if (kind == 6)
    {
        if (any(extinction > 0))
            F = BE_FresnelConductor(eta, extinction, vh);
        else
        {
            const float mu = .1391731;
            float3 reference = F_Schlick(color, mu);
            float3 correction = reference * (1 - saturate(eta)) / (mu * pow(1 - mu, 6));
            F = saturate(F - correction * vh * pow(1 - vh, 6));
        }
    }
    if (kind == 2 || kind == 8)
    {
        float f = BU_Fresnel(max(ior, 1.0001), vh);
        F = f.xxx;
    }
    return nl > 0 ? max(D * vis * F, 0) : 0;
}
float3 BE_ClosureRadiance(MaterialInput input, int kind, float3 color, float roughness, float anisotropy, float3 N,
                          float3 tangent, float3 eta, float3 extinction, float ior, float size, float smooth,
                          float rotation)
{
    N = BU_Normalize(N);
    if (dot(N, N) < .1)
        N = input.TBN[2];
    tangent = BU_Normalize(tangent);
    if (dot(tangent, tangent) < .1)
        tangent = input.TBN[0];
    float3 V = BU_Normalize(ViewPos - input.WorldPosition), result = 0;
    Material m = (Material)0;
    m.TangentNormal = mul(N, transpose(input.TBN));
    m.AO = 1;
    m.Opacity = 1;
    GBufferSample b = BE_GBuffer(input, m, 1);
    [loop] for (int i = -1; i < (int)LocalLightsCount; i++)
    {
        if (!BE_HasLight(i) || (BE_ActiveLight != -2 && BE_ActiveLight != i))
            continue;
        LightData light = BE_Light(i);
        if(i>=0)light=GetLocalLightAt(i,input.WorldPosition);
        float3 L = BE_LightVector(i, input.WorldPosition);
        float attenuation = 1, nl = saturate(dot(N, L));
        if (i >= 0)
        {
            float3 d = light.Position - input.WorldPosition;
            float distance2 = dot(d, d);
            GetRadialLightAttenuation(light, light.SpotAngles.x > -2, N, distance2, 1, d, L, nl, attenuation);
        }
        float cosine =
            (kind == 11 || kind == 4 || kind == 5 || kind == 44 || kind == 15) ? abs(dot(N, L)) : saturate(dot(N, L));
        if (kind==11 || kind==15 || kind==4 || kind==5 || kind==44) b.Normal=dot(N,L)<0?-N:N;
        result += light.Color *
                  BE_ClosureBRDF(kind, color, roughness, anisotropy, tangent, eta, extinction, ior, size, smooth,
                                 rotation, N, V, L) *
                  cosine * attenuation * BE_Visibility(i, b);
    }
    if (BE_ActiveLight == -2)
    {
        b.Normal = N;
        b.Color = color;
        b.AO = 1;
        b.Roughness = roughness;
        b.Specular = .5;
        b.Metalness = (kind == 3 || kind == 6) ? 1 : 0;
        b.ShadingModel = 1;
        if (kind == 1 || kind == 11 || kind == 15)
            result += GetSkyLightLighting(SkyLight, b, SkyLightTexture).rgb;
        else
        {
            float3 environment =
                EnvProbeSphereRadius(EnvironmentProbe) > 0
                    ? EnvProbe
                          .SampleLevel(SamplerLinearClamp, reflect(-V, N), ProbeMipFromRoughness(max(roughness, .001)))
                          .rgb
                    : SkyLightTexture
                              .SampleLevel(SamplerLinearClamp, reflect(-V, N),
                                           ProbeMipFromRoughness(max(roughness, .001)))
                              .rgb *
                          SkyLight.Color;
            result += environment * EnvBRDFApprox(color, roughness, abs(dot(N, V)));
        }
    }
    return max(result, 0);
}
float3 BE_Transmission(MaterialInput input, Texture2D scene, float3 color, float3 N, float ior, int kind,
                       float roughness)
{
    float3 incident = BU_Normalize(input.WorldPosition - ViewPos);
    N = dot(N, incident) > 0 ? -N : N;
    float3 direction = refract(incident, BU_Normalize(N), 1 / max(ior, 1.0001));
    if (dot(direction, direction) < .001)
        return 0;
    float depth = abs(mul(float4(input.WorldPosition, 1), ViewMatrix).z);
    float4 projected = mul(float4(input.WorldPosition + direction * max(depth * .05, 1), 1), ViewProjectionMatrix);
    float2 uv = projected.xy / max(abs(projected.w), .00001) * float2(.5, -.5) + .5;
    float2 pixel = ScreenSize.zw * clamp(roughness, 0, 1) * 8;
    float3 transmitted = scene.SampleLevel(SamplerLinearClamp, saturate(uv), 0).rgb * .5;
    transmitted += scene.SampleLevel(SamplerLinearClamp, saturate(uv + pixel), 0).rgb * .125;
    transmitted += scene.SampleLevel(SamplerLinearClamp, saturate(uv - pixel), 0).rgb * .125;
    transmitted += scene.SampleLevel(SamplerLinearClamp, saturate(uv + pixel * float2(1, -1)), 0).rgb * .125;
    transmitted += scene.SampleLevel(SamplerLinearClamp, saturate(uv + pixel * float2(-1, 1)), 0).rgb * .125;
    float fresnel = kind == 8 ? 0 : BU_Fresnel(max(ior, 1.0001), saturate(-dot(incident, N)));
    return transmitted * saturate(color) * (1 - fresnel);
}

float4 BE_EvaluateLight(MaterialInput input, float3 world, float3 normal, float roughness, int mode)
{
    float3 N = BU_Normalize(normal), V = BU_Normalize(ViewPos - world);
    LightData l = BE_Light(BE_ActiveLight);
    if(BE_ActiveLight>=0)l=GetLocalLightAt(BE_ActiveLight,world);
    float3 L = BE_LightVector(BE_ActiveLight, world);
    float attenuation = 1, nl = saturate(dot(N, L));
    if (BE_ActiveLight >= 0)
    {
        float3 d = l.Position - world;
        float d2 = dot(d, d);
        GetRadialLightAttenuation(l, l.SpotAngles.x > -2, N, d2, 1, d, L, nl, attenuation);
    }
    Material m = (Material)0;
    m.TangentNormal = mul(N, transpose(input.TBN));
    m.AO = 1;
    m.Opacity = 1;
    GBufferSample b = BE_GBuffer(input, m, 1);
    b.WorldPos = world;
    float response =
        mode == 0 ? nl / PI : BE_ClosureBRDF(3, 1, roughness, 0, input.TBN[0], 1.5, 0, 1.5, .5, 0, 0, N, V, L).x * nl;
    return float4(max(response * attenuation * Luminance(l.Color), 0), BE_Visibility(BE_ActiveLight, b),
                  BE_LightDistance(BE_ActiveLight, world), 0);
}

#if MATERIAL_RAY_QUERIES
float3 BE_Portal(float3 origin, float3 direction)
{
    direction = BU_Normalize(direction);
    if (dot(direction, direction) < .001)
        return 0;
    if (GlobalSDF.CascadesCount > 0)
    {
        GlobalSDFTrace trace;
        trace.Init(origin, direction, 0, min(GLOBAL_SDF_WORLD_SIZE, ViewFar));
        GlobalSDFHit hit = RayTraceGlobalSDF(GlobalSDF, GlobalSDFTex, GlobalSDFMip, trace, 2);
        if (hit.IsHit())
            return SampleGlobalSurfaceAtlas(GlobalSurfaceAtlas, GlobalSurfaceAtlasChunks,
                                            RWGlobalSurfaceAtlasCulledObjects, GlobalSurfaceAtlasObjects,
                                            GlobalSurfaceAtlasDepth, GlobalSurfaceAtlasTex, hit.GetHitPosition(trace),
                                            -direction, GetGlobalSurfaceAtlasThreshold(GlobalSDF, hit))
                .rgb;
    }
    return SkyLightTexture.SampleLevel(SamplerLinearClamp, direction, 0).rgb * SkyLight.Color;
}
#endif
