// Copyright (c) Wojciech Figat. All rights reserved.

// Implementation based on:
// "Volumetric fog: Unified, compute shader based solution to atmospheric scattering" - Bart Wronski at Siggraph 2014
// and
// "Physically Based and Unified Volumetric Rendering in Frostbite" - Sebastien Hillaire at Siggraph 2015

#define NO_GBUFFER_SAMPLING
#define LIGHTING_NO_DIRECTIONAL 1
#define LIGHTING_NO_SPECULAR 0
#define SHADOWS_QUALITY 1

// Debug voxels world space positions
#define DEBUG_VOXEL_WS_POS 0

// Debug voxels so CS_FinalIntegration will just copy data without modifications
#define DEBUG_VOXELS 0

#include "./Flax/Common.hlsl"
#include "./Flax/Lighting/IESProfile.hlsl"
#include "./Flax/Lighting/LightEmission.hlsl"
#include "./Flax/Math/Math.hlsl"
#include "./Flax/Lighting/LightingCommon.hlsl"
#include "./Flax/Shadows/ShadowsSampling.hlsl"
#include "./Flax/GBuffer.hlsl"
#include "./Flax/Lighting/VolumetricFog.hlsl"
#include "./Flax/Lighting/HeightFogCommon.hlsl"
#include "./Flax/Lighting/FogLightScattering.hlsl"
#include "./Flax/GI/DDGI.hlsl"
#include "./Flax/Utils/GlobalSignDistanceField.hlsl"

struct SkyLightData
{
	float3 MultiplyColor;
	float VolumetricScatteringIntensity;
	float3 AdditiveColor;
	float Dummy0;	
};

META_CB_BEGIN(0, Data)
GBufferData GBuffer;

float3 GlobalAlbedo;
float GlobalExtinctionScale;

float3 GlobalEmissive;
float HistoryWeight;

float3 GridSize;
uint MissedHistorySamplesCount;

uint3 GridSizeInt;
float PhaseG;

float2 VolumetricFogRange;
float Orthographic;
float InverseSquaredLightDistanceBiasScale;

float4 FogParameters;
float4 GridSliceParameters;

float4x4 PrevWorldToClip;

float4 FrameJitterOffsets[8];

LightData DirectionalLight;
SkyLightData SkyLight;
DDGIData DDGI;
float4 FogScatteringSettings;
GlobalSDFData VolumeSDF;
float4 VolumeSDFTracing;
float4 VolumeViewUV;
META_CB_END

META_CB_BEGIN(2, PerLight)
float2 SliceToDepth;
int MinZ;
float LocalLightScatteringIntensity;

float4 ViewSpaceBoundingSphere;
float4x4 ViewToVolumeClip;

LightData LocalLight;
float4 LocalEmissionRight;
float4 LocalEmissionUp;
META_CB_END

Texture2D LocalIESTexture : register(t15);
Texture2D LocalEmissionTexture : register(t16);
Texture3D<snorm float> VolumeSDFTexture : register(t9);
Texture3D<snorm float> VolumeSDFMip : register(t10);
Texture3D<float4> VolumeShadowAtlas : register(t11);
Buffer<float4> VolumeShadowDescriptors : register(t12);
#include "./Flax/Lighting/VolumeShadows.hlsl"
float TraceVolumeGeometry(float3 origin, float3 direction, float distance)
{
    if (VolumeSDFTracing.x <= 0 || VolumeSDF.CascadesCount == 0)
        return 1;
    GlobalSDFTrace ray;
    ray.Init(origin, direction, 0, min(distance, VolumeSDFTracing.x));
    GlobalSDFHit hit = RayTraceGlobalSDF(VolumeSDF, VolumeSDFTexture, VolumeSDFMip, ray);
    return hit.IsHit() ? 0 : 1;
}

// The Henyey-Greenstein phase function
// [Henyey and Greenstein 1941, https://www.astro.umd.edu/~jph/HG_note.pdf]
float HenyeyGreensteinPhase(float g, float cosTheta)
{
	g = clamp(g, -0.99f, 0.99f);
    float denominator = max(1 + g * g + 2 * g * clamp(cosTheta, -1, 1), 0.000001f);
    return (1 - g * g) / (4 * PI * denominator * sqrt(denominator));
}

float GetPhase(float g, float cosTheta)
{
	return HenyeyGreensteinPhase(g, cosTheta);
}

float3 GetCellPositionWS(uint3 gridCoordinate, float3 cellOffset, out float sceneDepth)
{
    float2 volumeUV = (gridCoordinate.xy + cellOffset.xy) / GridSize.xy;
    if (all(VolumeViewUV.xy > 0)) volumeUV = volumeUV * VolumeViewUV.xy + VolumeViewUV.zw;
    float depth = GetDepthFromSlice(GridSliceParameters, gridCoordinate.z + cellOffset.z);
    sceneDepth = depth / GBuffer.ViewFar;
    float3 viewPosition = GetViewPos(GBuffer, volumeUV, 1);
    viewPosition = Orthographic > 0 ? float3(viewPosition.xy, depth) : viewPosition * (depth / viewPosition.z);
    return mul(float4(viewPosition, 1), GBuffer.InvViewMatrix).xyz;
}

float3 GetCellPositionWS(uint3 gridCoordinate, float3 cellOffset)
{
	float sceneDepth;
	return GetCellPositionWS(gridCoordinate, cellOffset, sceneDepth);
}

float3 GetVolumeUV(float3 worldPosition, float4x4 worldToClip)
{
    float4 clip = mul(float4(worldPosition, 1), worldToClip);
    if (abs(clip.w) < 0.000001f) return -1;
    float depth = Orthographic > 0 ? mul(float4(0, 0, clip.z, 1), GBuffer.InvProjectionMatrix).z : clip.w;
    float2 uv = clip.xy / clip.w * float2(0.5f, -0.5f) + 0.5f;
    if (all(VolumeViewUV.xy > 0)) uv = (uv - VolumeViewUV.zw) / VolumeViewUV.xy;
    return float3(uv, GetSliceFromDepth(GridSliceParameters, depth) * GridSliceParameters.w);
}

Texture3D<float4> PhaseCorrection : register(t13);
Texture3D<float4> MediumCoefficients : register(t14);
float MediumPhase(uint3 grid)
{
    float scattering=Luminance(MediumCoefficients[grid].rgb);
    return clamp(PhaseG+PhaseCorrection[grid].w/max(scattering,.0000001),-.99,.99);
}
// Vertex shader that writes to a range of slices of a volume texture
META_VS(true, FEATURE_LEVEL_SM5)
META_FLAG(VertexToGeometryShader)
Quad_VS2GS VS_WriteToSlice(float2 TexCoord : TEXCOORD0, uint LayerIndex : SV_InstanceID)
{
	Quad_VS2GS output;

	uint slice = LayerIndex + MinZ;
	float depth = GetDepthFromSlice(GridSliceParameters, slice + 0.5f);
	float halfSlice = abs(GetDepthFromSlice(GridSliceParameters, slice + 1) - GetDepthFromSlice(GridSliceParameters, slice)) * 0.5f;
    float depthOffset = max(abs(depth - ViewSpaceBoundingSphere.z) - halfSlice, 0);

	float radius = sqrt(max(ViewSpaceBoundingSphere.w * ViewSpaceBoundingSphere.w - depthOffset * depthOffset, 0));
	float3 positionVS = float3(ViewSpaceBoundingSphere.xy + (TexCoord * 2 - 1) * radius, depth);
    output.Vertex.Position = mul(float4(positionVS, 1), ViewToVolumeClip);
    if (all(VolumeViewUV.xy > 0))
    {
        float2 uv = output.Vertex.Position.xy / output.Vertex.Position.w * float2(0.5,-0.5) + 0.5;
        output.Vertex.Position.xy = ((uv - VolumeViewUV.zw) / VolumeViewUV.xy * float2(2,-2) + float2(-1,1)) * output.Vertex.Position.w;
    }
#if VULKAN
    output.Vertex.Position.y *= -1;
#endif

	output.Vertex.TexCoord = TexCoord;
	output.LayerIndex = slice;

	return output;
}

// Geometry shader that writes to a range of slices of a volume texture
META_GS(true, FEATURE_LEVEL_SM5)
[maxvertexcount(3)]
void GS_WriteToSlice(triangle Quad_VS2GS input[3], inout TriangleStream<Quad_GS2PS> stream)
{
	Quad_GS2PS vertex;

	vertex.Vertex = input[0].Vertex;
	vertex.LayerIndex = input[0].LayerIndex;
	stream.Append(vertex);

	vertex.Vertex = input[1].Vertex;
	vertex.LayerIndex = input[1].LayerIndex;
	stream.Append(vertex);

	vertex.Vertex = input[2].Vertex;
	vertex.LayerIndex = input[2].LayerIndex;
	stream.Append(vertex);
}

#if USE_SHADOW
SHADOW_TEXTURE_TYPE ShadowMap : register(t0);
Buffer<float4> ShadowsBuffer : register(t1);
#endif

META_PS(true, FEATURE_LEVEL_SM5)
META_PERMUTATION_2(USE_SHADOW=0, SHADOWS_TEXTURE_ARRAY=0)
META_PERMUTATION_2(USE_SHADOW=1, SHADOWS_TEXTURE_ARRAY=0)
META_PERMUTATION_2(USE_SHADOW=0, SHADOWS_TEXTURE_ARRAY=1)
META_PERMUTATION_2(USE_SHADOW=1, SHADOWS_TEXTURE_ARRAY=1)
float4 PS_InjectLight(Quad_GS2PS input) : SV_Target0
{
	uint3 gridCoordinate = uint3(input.Vertex.Position.xy, input.LayerIndex);
	if (any(gridCoordinate >= GridSizeInt))
		return 0;
        
    // Supersample if history buffer is outside the view
	float3 historyUV = GetVolumeUV(GetCellPositionWS(gridCoordinate, 0.5f), PrevWorldToClip);
	float historyAlpha = HistoryWeight;
	FLATTEN
	if (any(historyUV < 0) || any(historyUV > 1))
		historyAlpha = 0;
	uint samplesCount = historyAlpha < 0.01f ? MissedHistorySamplesCount : 1;
#if SHADOWS_TEXTURE_ARRAY
    samplesCount = MissedHistorySamplesCount;
#endif

	float NoL = 0;
	bool isSpotLight = IsSpotLight(LocalLight);
	float4 scattering = 0;
	for (uint sampleIndex = 0; sampleIndex < samplesCount; sampleIndex++)
	{
		float3 cellOffset = FrameJitterOffsets[sampleIndex].xyz;
		float3 positionWS = GetCellPositionWS(gridCoordinate, cellOffset);
		float3 cameraVector = normalize(positionWS - GBuffer.ViewPos);
		float cellRadius = length(positionWS - GetCellPositionWS(gridCoordinate + uint3(1, 1, 1), cellOffset));
		float distanceBias = max(cellRadius * InverseSquaredLightDistanceBiasScale, 1);
		float3 toLight = LocalLight.Position - positionWS;
		float distanceSqr = dot(toLight, toLight);
		float3 L = toLight * rsqrt(max(distanceSqr, 0.000001f));

		// Calculate the light attenuation
		float attenuation = 1;
		GetRadialLightAttenuation(LocalLight, isSpotLight, float3(0, 0, 1), distanceSqr, distanceBias * distanceBias, toLight, L, NoL, attenuation);

        float transmission = HeightFogTransmittance(LocalLight.Position, positionWS, float4(FogParameters.x * GlobalExtinctionScale, FogParameters.yz, 0));
        attenuation *= transmission;

        float haloAttenuation = 0;
        LightData halo = (LightData)0;
#if SHADOWS_TEXTURE_ARRAY
        if (FogScatteringSettings.x > 0 && transmission < 0.99999f && any(GlobalAlbedo > 0))
        {
            float distance = sqrt(distanceSqr);
            halo = FogScatteredLight(LocalLight, distance, transmission, float4(GlobalAlbedo, FogScatteringSettings.x), float2(FogScatteringSettings.y, PhaseG));
            haloAttenuation = 1;
            GetRadialLightAttenuation(halo, isSpotLight, float3(0,0,1), distanceSqr, distanceBias * distanceBias, toLight, L, NoL, haloAttenuation);
        }
#endif
        // Share projection and map lookup setup, retaining direct and redistributed visibility separately.
        float shadow = 1;
        float scatteredShadow = 1;
#if USE_SHADOW
        if (attenuation > 0 || haloAttenuation > 0)
        {
            ShadowSample visibility;
            if (isSpotLight) visibility = SampleSpotLightShadow(LocalLight, ShadowsBuffer, ShadowMap, positionWS);
            else visibility = SamplePointLightShadow(LocalLight, ShadowsBuffer, ShadowMap, positionWS);
            shadow = visibility.SurfaceShadow;
            scatteredShadow = visibility.ScatteringShadow;
        }
#endif
        if (attenuation > 0 || haloAttenuation > 0)
        {
            float geometryVisibility = TraceVolumeGeometry(positionWS, L, sqrt(distanceSqr));
            shadow *= geometryVisibility;
            scatteredShadow *= geometryVisibility;
        }
        float mediumShadow = SampleLightVolumeShadow(VolumeShadowAtlas, VolumeShadowDescriptors, LocalLight, positionWS);
        shadow *= mediumShadow;
        scatteredShadow *= mediumShadow;
        float3 angularEmission=1;
        if(LocalEmissionUp.w>0)angularEmission*=ComputeLightProfileMultiplier(LocalIESTexture,positionWS,LocalLight.Position,-LocalLight.Direction);
        if(LocalEmissionRight.w>0)angularEmission*=SampleLightEmission(LocalEmissionTexture,positionWS,LocalLight.Position,LocalEmissionRight.xyz,LocalEmissionUp.xyz);
        scattering.rgb += angularEmission * LocalLight.Color * (GetPhase(MediumPhase(gridCoordinate), dot(L, -cameraVector)) * attenuation * shadow * LocalLightScatteringIntensity);
        scattering.rgb += angularEmission * halo.Color * (haloAttenuation * scatteredShadow * LocalLightScatteringIntensity / (4 * PI));

	}

	scattering.rgb /= (float)samplesCount;
	return scattering;
}

#if defined(_CS_Initialize)

RWTexture3D<float4> RWVBufferA : register(u0);
RWTexture3D<float4> RWVBufferB : register(u1);

META_CS(true, FEATURE_LEVEL_SM5)
[numthreads(4, 4, 4)]
void CS_Initialize(uint3 DispatchThreadId : SV_DispatchThreadID)
{
	uint3 gridCoordinate = DispatchThreadId;
	float3 positionWS = GetCellPositionWS(gridCoordinate, 0.5f);

	// Unpack the fog parameters (packing done in C++ ExponentialHeightFog::GetVolumetricFogOptions)
	float fogDensity = FogParameters.x;
	float fogHeight = FogParameters.y;
	float fogHeightFalloff = FogParameters.z;

	// Calculate the global fog density that matches the exponential height fog density
	float globalDensity = HeightFogExtinction(positionWS, float4(fogDensity, fogHeight, fogHeightFalloff, 0));
	float extinction = max(0.0f, globalDensity * max(GlobalExtinctionScale, 0));

	float3 scattering = saturate(GlobalAlbedo) * extinction;
	float absorption = max(0.0f, extinction - Luminance(scattering));

	if (all(gridCoordinate < GridSizeInt))
	{
		RWVBufferA[gridCoordinate] = float4(scattering, absorption);
		RWVBufferB[gridCoordinate] = float4(GlobalEmissive, 0);
	}
}

#elif defined(_CS_LightScattering)

RWTexture3D<float4> RWLightScattering : register(u0);
#if SHADOWS_TEXTURE_ARRAY
RWTexture3D<float4> RWIndirectHistory : register(u1);
#endif

Texture3D<float4> VBufferA : register(t0);
Texture3D<float4> VBufferB : register(t1);
Texture3D<float4> LightScatteringHistory : register(t2);
Texture3D<float4> LocalShadowedLightScattering : register(t3);
SHADOW_TEXTURE_TYPE ShadowMap : register(t4);
Buffer<float4> ShadowsBuffer : register(t5);
#if USE_DDGI
Texture2D<snorm float4> ProbesData : register(t6);
Texture2D<float4> ProbesDistance : register(t7);
Texture2D<float4> ProbesIrradiance : register(t8);
#else
TextureCube SkyLightImage : register(t6);
#endif

META_CS(true, FEATURE_LEVEL_SM5)
META_PERMUTATION_2(USE_DDGI=0, SHADOWS_TEXTURE_ARRAY=0)
META_PERMUTATION_2(USE_DDGI=1, SHADOWS_TEXTURE_ARRAY=0)
META_PERMUTATION_2(USE_DDGI=0, SHADOWS_TEXTURE_ARRAY=1)
META_PERMUTATION_2(USE_DDGI=1, SHADOWS_TEXTURE_ARRAY=1)
[numthreads(4, 4, 4)]
void CS_LightScattering(uint3 DispatchThreadId : SV_DispatchThreadID)
{
	uint3 gridCoordinate = DispatchThreadId;
	if (any(gridCoordinate >= GridSizeInt))
		return;
        
    float4 materialScatteringAndAbsorption = VBufferA[gridCoordinate];
    float extinction = max(materialScatteringAndAbsorption.w + Luminance(materialScatteringAndAbsorption.xyz), 0);
    materialScatteringAndAbsorption.xyz = clamp(materialScatteringAndAbsorption.xyz, 0, max(extinction+PhaseCorrection[gridCoordinate].rgb,0));
    float3 materialEmissive = VBufferB[gridCoordinate].xyz;
    // Empty space has no scattering, absorption or emission. Avoid running
    // light, shadow and GI samples for it, and do not retain stale history.
    if (extinction <= 0 && !any(materialEmissive > 0))
    {
        RWLightScattering[gridCoordinate] = 0;
#if SHADOWS_TEXTURE_ARRAY
        RWIndirectHistory[gridCoordinate] = 0;
#endif
        return;
    }

    // Supersample if history buffer is outside the view
	float3 historyUV = GetVolumeUV(GetCellPositionWS(gridCoordinate, 0.5f), PrevWorldToClip);
	float historyAlpha = HistoryWeight;
	FLATTEN
	if (any(historyUV < 0) || any(historyUV > 1))
		historyAlpha = 0;
	uint samplesCount = historyAlpha < 0.01f ? MissedHistorySamplesCount : 1;
#if SHADOWS_TEXTURE_ARRAY
    samplesCount = MissedHistorySamplesCount;
#endif
    
	float3 lightScattering = 0;
    float3 indirectScattering = 0;
	for (uint sampleIndex = 0; sampleIndex < samplesCount; sampleIndex++)
	{
		float3 cellOffset = FrameJitterOffsets[sampleIndex].xyz;
		float3 positionWS = GetCellPositionWS(gridCoordinate, cellOffset);
		float3 cameraVector = positionWS - GBuffer.ViewPos;
		float cameraVectorLength = length(cameraVector);
		float3 cameraVectorNormalized = cameraVector / cameraVectorLength;

		// Directional light
        {
            float shadow = SampleDirectionalLightShadow(DirectionalLight, ShadowsBuffer, ShadowMap, positionWS, cameraVectorLength).SurfaceShadow;
            if (any(DirectionalLight.Color > 0))
                shadow *= TraceVolumeGeometry(positionWS, DirectionalLight.Direction, VolumeSDFTracing.x);
            // Flax directional-light color is the incident illumination at the scene,
            // not extraterrestrial sunlight. Applying an infinite atmospheric path here
            // would extinguish horizontal/upward lights and disagree with surface lighting.
            shadow *= SampleLightVolumeShadow(VolumeShadowAtlas, VolumeShadowDescriptors, DirectionalLight, positionWS);
            lightScattering += DirectionalLight.Color * (shadow * GetPhase(MediumPhase(gridCoordinate), dot(DirectionalLight.Direction, -cameraVectorNormalized)));
		}

#if SHADOWS_TEXTURE_ARRAY
        // Indirect light is temporally filtered; one sample is sufficient while direct shadows use spatial samples.
        if (sampleIndex == 0)
#endif
        {
#if USE_DDGI
        // Dynamic Diffuse Global Illumination
        indirectScattering += SampleDDGIIrradiance(DDGI, ProbesData, ProbesDistance, ProbesIrradiance, positionWS, cameraVectorNormalized, 0.0f, cellOffset.x) * (1.0f / PI); // Isotropic incident-radiance approximation from surface irradiance.
#else
		// Sky light
		if (SkyLight.VolumetricScatteringIntensity > 0)
		{
			float3 skyLighting = SkyLightImage.SampleLevel(SamplerLinearClamp, float3(0, 0, 0), 10000).rgb;
			skyLighting = skyLighting * SkyLight.MultiplyColor + SkyLight.AdditiveColor;
			indirectScattering += skyLighting * SkyLight.VolumetricScatteringIntensity;
		}
#endif
        }
	}
	lightScattering /= (float)samplesCount;
#if !SHADOWS_TEXTURE_ARRAY
    indirectScattering /= (float)samplesCount;
#endif

	// Apply scattering from the point and spot lights
	lightScattering += LocalShadowedLightScattering[gridCoordinate].rgb;

    float4 scatteringAndExtinction;
#if SHADOWS_TEXTURE_ARRAY
    // Accumulate noisy indirect lighting separately. Direct lights and their shadows are always current,
    // so moving lights cannot leave old beams or force GI history rejection.
    float4 indirectAndExtinction = float4(indirectScattering * materialScatteringAndAbsorption.xyz + materialEmissive, extinction);
    if (historyAlpha > 0)
        indirectAndExtinction = lerp(indirectAndExtinction, LightScatteringHistory.SampleLevel(SamplerLinearClamp, historyUV, 0), historyAlpha);
    indirectAndExtinction = select(or(isnan(indirectAndExtinction), isinf(indirectAndExtinction)), 0, indirectAndExtinction);
    indirectAndExtinction = max(indirectAndExtinction, 0);
    RWIndirectHistory[gridCoordinate] = indirectAndExtinction;
    scatteringAndExtinction = float4(lightScattering * materialScatteringAndAbsorption.xyz + indirectAndExtinction.rgb, indirectAndExtinction.a);
#else
    scatteringAndExtinction = float4((lightScattering + indirectScattering) * materialScatteringAndAbsorption.xyz + materialEmissive, extinction);
    if (historyAlpha > 0)
        scatteringAndExtinction = lerp(scatteringAndExtinction, LightScatteringHistory.SampleLevel(SamplerLinearClamp, historyUV, 0), historyAlpha);
#endif

	scatteringAndExtinction = select(or(isnan(scatteringAndExtinction), isinf(scatteringAndExtinction)), 0, scatteringAndExtinction);
	RWLightScattering[gridCoordinate] = max(scatteringAndExtinction, 0);
}

#elif defined(_CS_FinalIntegration)

RWTexture3D<float4> RWIntegratedLightScattering : register(u0);
RWTexture3D<float4> RWIntegratedTransmission : register(u1);
Texture3D<float4> ChromaticExtinction : register(t1);

Texture3D<float4> LightScattering : register(t0);

META_CS(true, FEATURE_LEVEL_SM5)
[numthreads(8, 8, 1)]
void CS_FinalIntegration(uint3 DispatchThreadId : SV_DispatchThreadID)
{
	uint3 gridCoordinate = DispatchThreadId;
	if (any(gridCoordinate.xy >= GridSizeInt.xy))
		return;
	float4 acc = float4(0, 0, 0, 1);
    float3 transmissionRGB=1;
	float3 prevPositionWS = GetCellPositionWS(uint3(gridCoordinate.xy, 0), float3(0.5f, 0.5f, 0));

	for (uint layerIndex = 0; layerIndex < GridSizeInt.z; layerIndex++)
	{
		uint3 coords = uint3(gridCoordinate.xy, layerIndex);
		float4 scatteringExtinction = LightScattering[coords];
		float3 positionWS = GetCellPositionWS(coords, float3(0.5f, 0.5f, 1));
		
		// Ref: "Physically Based and Unified Volumetric Rendering in Frostbite"
		float stepDistance = length(positionWS - prevPositionWS);
		float3 sigma=max(scatteringExtinction.w+ChromaticExtinction[coords].rgb,0);
        float3 transmittance=exp(-sigma*stepDistance);
        float3 integral=float3(FogSegmentIntegral(sigma.x,stepDistance),FogSegmentIntegral(sigma.y,stepDistance),FogSegmentIntegral(sigma.z,stepDistance));
        float3 scatteringIntegratedOverSlice=scatteringExtinction.rgb*integral;

        // Accumulate
		acc.rgb += scatteringIntegratedOverSlice * transmissionRGB;
        transmissionRGB*=transmittance;
        acc.a=Luminance(transmissionRGB);
        RWIntegratedTransmission[coords]=float4(-log(max(transmissionRGB,.00000001)),0);
#if DEBUG_VOXELS
		RWIntegratedLightScattering[coords] = float4(scatteringExtinction.rgb, 1.0f);
#elif DEBUG_VOXEL_WS_POS
		RWIntegratedLightScattering[coords] = float4(positionWS.rgb, 1.0f);
#else
		RWIntegratedLightScattering[coords] = acc;
#endif

		prevPositionWS = positionWS;
	}
}

#endif
