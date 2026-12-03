// Copyright (c) Wojciech Figat. All rights reserved.

@0// Forward Shading: Defines
#define MAX_LOCAL_LIGHTS 4
@1// Forward Shading: Includes
#include "./Flax/Lighting/LightingCommon.hlsl"
#include "./Flax/Lighting/IESProfile.hlsl"
#include "./Flax/Lighting/LightEmission.hlsl"
#include "./Flax/Lighting/VolumeShadows.hlsl"
#include "./Flax/Reflections/ReflectionsCommon.hlsl"
#if USE_REFLECTIONS
#define MATERIAL_REFLECTIONS_SSR 1
#if MATERIAL_REFLECTIONS == MATERIAL_REFLECTIONS_SSR
#include "./Flax/Reflections/SSR.hlsl"
#endif
#endif
#include "./Flax/Lighting/Lighting.hlsl"
#include "./Flax/Lighting/ExponentialHeightFog.hlsl"
#include "./Flax/Lighting/VolumetricFog.hlsl"
#include "./Flax/Lighting/FogLightScattering.hlsl"
#include "./Flax/Shadows/ShadowsSampling.hlsl"
// Share the V2 array/ring implementation without changing the legacy material path.
namespace ForwardArrayShadows
{
#undef __SHADOWS_SAMPLING__
#undef __SHADOWS_COMMON__
#undef SHADOW_TEXTURE_TYPE
#undef SHADOW_UV_TYPE
#undef SHADOW_SAMPLE_UV
#undef SHADOW_TILE_OFFSET
#undef SHADOW_MAP_DIMENSIONS
#undef SHADOWS_TEXTURE_ARRAY
#define SHADOWS_TEXTURE_ARRAY 1
#undef SHADOWS_CSM_BLENDING
#define SHADOWS_CSM_BLENDING 1
#include "./Flax/Shadows/ShadowsSampling.hlsl"
}
#undef SHADOWS_TEXTURE_ARRAY
#define SHADOWS_TEXTURE_ARRAY 0
#undef SHADOWS_CSM_BLENDING
#define SHADOWS_CSM_BLENDING 0
#undef SHADOW_TEXTURE_TYPE
#define SHADOW_TEXTURE_TYPE Texture2D<float>
#undef SHADOW_UV_TYPE
#define SHADOW_UV_TYPE float2
#undef SHADOW_SAMPLE_UV
#define SHADOW_SAMPLE_UV(uv) (uv)
#undef SHADOW_TILE_OFFSET
#define SHADOW_TILE_OFFSET(tile) ((tile).zw)
#undef SHADOW_MAP_DIMENSIONS
#define SHADOW_MAP_DIMENSIONS(tex, size) tex.GetDimensions(size.x, size.y)
@2// Forward Shading: Constants
LightData DirectionalLight;
LightData SkyLight;
EnvProbeData EnvironmentProbe;
ExponentialHeightFogData ExponentialHeightFog;
VolumetricFogData VolumetricFog;
float3 V2ShadowData; // x: array shadows, y: light visibility, z: volume texture availability
uint LocalLightsCount;
LightData LocalLights[MAX_LOCAL_LIGHTS];
uint4 LocalLightVisibility;
float4 LocalEmissionRight[MAX_LOCAL_LIGHTS];
float4 LocalEmissionUp[MAX_LOCAL_LIGHTS];
@3// Forward Shading: Resources
TextureCube EnvProbe : register(t__SRV__);
TextureCube SkyLightTexture : register(t__SRV__);
Buffer<float4> ShadowsBuffer : register(t__SRV__);
Texture2D<float> ShadowMap : register(t__SRV__);
Texture3D VolumetricFogTexture : register(t__SRV__);
Texture2D PreIntegratedGF : register(t__SRV__);
Texture2DArray<float> DirectionalShadowArray : register(t__SRV__);
Texture2DArray<float> LocalShadowArray0 : register(t__SRV__);
Texture2DArray<float> LocalShadowArray1 : register(t__SRV__);
Texture2DArray<float> LocalShadowArray2 : register(t__SRV__);
Texture2DArray<float> LocalShadowArray3 : register(t__SRV__);
Buffer<uint> LightVisibility : register(t__SRV__);
Texture3D<float4> VolumeShadowAtlas : register(t__SRV__);
Buffer<float4> VolumeShadowDescriptors : register(t__SRV__);
Texture3D VolumetricTransmissionTexture : register(t__SRV__);
Texture2D LocalIES0 : register(t__SRV__);
Texture2D LocalIES1 : register(t__SRV__);
Texture2D LocalIES2 : register(t__SRV__);
Texture2D LocalIES3 : register(t__SRV__);
Texture2D LocalEmission0 : register(t__SRV__);
Texture2D LocalEmission1 : register(t__SRV__);
Texture2D LocalEmission2 : register(t__SRV__);
Texture2D LocalEmission3 : register(t__SRV__);

@4// Forward Shading: Utilities
ShadowSample SampleForwardArrayShadow(LightData light, Texture2DArray<float> shadowMap, GBufferSample gBuffer, bool spot)
{
    if (spot) return ForwardArrayShadows::SampleSpotLightShadow(light, ShadowsBuffer, shadowMap, gBuffer);
    return ForwardArrayShadows::SamplePointLightShadow(light, ShadowsBuffer, shadowMap, gBuffer);
}
// Public accessors for lighting data, use them as data binding might change but those methods will remain.
LightData GetDirectionalLight() { return DirectionalLight; }
LightData GetSkyLight() { return SkyLight; }
EnvProbeData GetEnvironmentProbe() { return EnvironmentProbe; }
ExponentialHeightFogData GetExponentialHeightFog() { return ExponentialHeightFog; }
VolumetricFogData GetVolumetricFog() { return VolumetricFog; }
uint GetLocalLightsCount() { return LocalLightsCount; }
bool IsLocalLightVisible(uint i) { return V2ShadowData.y < 0.5 || LightVisibility[LocalLightVisibility[i]] != 0; }
LightData GetLocalLight(uint i) { LightData light = LocalLights[i]; if (!IsLocalLightVisible(i)) light.Color = 0; return light; }
float3 GetLocalLightEmission(uint i,float3 world)
{
    LightData light=LocalLights[i];float3 value=1;
    if(i==0)
    {
        if(LocalEmissionUp[i].w>0)value*=ComputeLightProfileMultiplier(LocalIES0,world,light.Position,-light.Direction);
        if(LocalEmissionRight[i].w>0)value*=SampleLightEmission(LocalEmission0,world,light.Position,LocalEmissionRight[i].xyz,LocalEmissionUp[i].xyz);
    }
    if(i==1)
    {
        if(LocalEmissionUp[i].w>0)value*=ComputeLightProfileMultiplier(LocalIES1,world,light.Position,-light.Direction);
        if(LocalEmissionRight[i].w>0)value*=SampleLightEmission(LocalEmission1,world,light.Position,LocalEmissionRight[i].xyz,LocalEmissionUp[i].xyz);
    }
    if(i==2)
    {
        if(LocalEmissionUp[i].w>0)value*=ComputeLightProfileMultiplier(LocalIES2,world,light.Position,-light.Direction);
        if(LocalEmissionRight[i].w>0)value*=SampleLightEmission(LocalEmission2,world,light.Position,LocalEmissionRight[i].xyz,LocalEmissionUp[i].xyz);
    }
    if(i==3)
    {
        if(LocalEmissionUp[i].w>0)value*=ComputeLightProfileMultiplier(LocalIES3,world,light.Position,-light.Direction);
        if(LocalEmissionRight[i].w>0)value*=SampleLightEmission(LocalEmission3,world,light.Position,LocalEmissionRight[i].xyz,LocalEmissionUp[i].xyz);
    }
    return value;
}
LightData GetLocalLightAt(uint i,float3 world) {LightData light=GetLocalLight(i);light.Color*=GetLocalLightEmission(i,world);return light;}
@5// Forward Shading: Shaders

// Pixel Shader function for Forward Pass
META_PS(USE_FORWARD, FEATURE_LEVEL_ES2)
void PS_Forward(
		in PixelInput input
		,out float4 output : SV_Target0
	)
{
	output = 0;
	MaterialInput materialInput = GetMaterialInput(input);
#if USE_DITHERED_LOD_TRANSITION
	ClipLODTransition(materialInput);
#endif

	// Get material parameters
	Material material = GetMaterialPS(materialInput);

	// Masking
#if MATERIAL_MASKED
	clip(material.Mask - MATERIAL_MASK_THRESHOLD);
#endif

	// Add emissive light
	output = float4(material.Emissive, material.Opacity);

#if MATERIAL_SHADING_MODEL != SHADING_MODEL_UNLIT

	// Setup GBuffer data as proxy for lighting
	GBufferSample gBuffer;
	gBuffer.Normal = material.WorldNormal;
	gBuffer.Roughness = material.Roughness;
	gBuffer.Metalness = material.Metalness;
	gBuffer.Color = material.Color;
	gBuffer.Specular = material.Specular;
	gBuffer.AO = material.AO;
	gBuffer.ViewPos = mul(float4(materialInput.WorldPosition, 1), ViewMatrix).xyz;
#if MATERIAL_SHADING_MODEL == SHADING_MODEL_SUBSURFACE
	gBuffer.CustomData = float4(material.SubsurfaceColor, material.Opacity);
#elif MATERIAL_SHADING_MODEL == SHADING_MODEL_FOLIAGE
	gBuffer.CustomData = float4(material.SubsurfaceColor, material.Opacity);
#else
	gBuffer.CustomData = float4(0, 0, 0, 0);
#endif
	gBuffer.WorldPos = materialInput.WorldPosition;
	gBuffer.ShadingModel = MATERIAL_SHADING_MODEL;

	// Calculate lighting from a single directional light
    float scatteringVisibility = 1;
#if LIGHTING_NO_SHADOW
	float4 shadowMask = (float4)1;
#else
	ShadowSample shadow;
    if (V2ShadowData.x > 0)
        shadow = ForwardArrayShadows::SampleDirectionalLightShadow(DirectionalLight, ShadowsBuffer, DirectionalShadowArray, gBuffer);
    else
        shadow = SampleDirectionalLightShadow(DirectionalLight, ShadowsBuffer, ShadowMap, gBuffer);
	float4 shadowMask = GetShadowMask(shadow);
    scatteringVisibility = shadow.ScatteringShadow;
    float volumeVisibility = SampleLightVolumeShadow(VolumeShadowAtlas, VolumeShadowDescriptors, DirectionalLight, gBuffer.WorldPos);
    shadowMask *= volumeVisibility;
    scatteringVisibility *= volumeVisibility;
#endif
	float4 light = GetLighting(ViewPos, DirectionalLight, gBuffer, shadowMask, false, false);
#if USE_FOG
    if (ExponentialHeightFog.FogDensity > 0 && ExponentialHeightFog.ScatteringAlbedoIntensity.a > 0 && any(ExponentialHeightFog.ScatteringAlbedoIntensity.rgb > 0))
    {
        float4 profile = float4(ExponentialHeightFog.FogDensity, ExponentialHeightFog.FogHeight, ExponentialHeightFog.FogHeightFalloff, 0);
        float distance = ExponentialHeightFog.ScatteringSettings.x;
        float transmission = HeightFogTransmittance(gBuffer.WorldPos, gBuffer.WorldPos + DirectionalLight.Direction * distance, profile);
        float visibility = 1;
        if (V2ShadowData.x > 0 && DirectionalLight.ShadowsBufferAddress != 0)
            visibility = scatteringVisibility;
        LightData halo = DirectionalLight;
        halo.Color *= saturate(ExponentialHeightFog.ScatteringAlbedoIntensity.rgb) * ExponentialHeightFog.ScatteringAlbedoIntensity.a * (1 - transmission);
        light.rgb = light.rgb * transmission + GetFogDiffuseLighting(halo, gBuffer, visibility, false, false);
    }
#endif


	// Calculate lighting from sky light
	light += GetSkyLightLighting(SkyLight, gBuffer, SkyLightTexture);

	// Calculate lighting from local lights
	LOOP
	for (uint localLightIndex = 0; localLightIndex < LocalLightsCount; localLightIndex++)
	{
		if (!IsLocalLightVisible(localLightIndex)) continue;
		const LightData localLight = GetLocalLightAt(localLightIndex,gBuffer.WorldPos);
		bool isSpotLight = localLight.SpotAngles.x > -2.0f;
        shadowMask = 1.0f;
        scatteringVisibility = 1;
#if !LIGHTING_NO_SHADOW
        if (V2ShadowData.x > 0 && localLight.ShadowsBufferAddress != 0)
        {
            ShadowSample localShadow;
#define SAMPLE_FORWARD_LOCAL_SHADOW(tex) SampleForwardArrayShadow(localLight, tex, gBuffer, isSpotLight)
            if (localLightIndex == 0) localShadow = SAMPLE_FORWARD_LOCAL_SHADOW(LocalShadowArray0);
            else if (localLightIndex == 1) localShadow = SAMPLE_FORWARD_LOCAL_SHADOW(LocalShadowArray1);
            else if (localLightIndex == 2) localShadow = SAMPLE_FORWARD_LOCAL_SHADOW(LocalShadowArray2);
            else localShadow = SAMPLE_FORWARD_LOCAL_SHADOW(LocalShadowArray3);
#undef SAMPLE_FORWARD_LOCAL_SHADOW
            shadowMask = GetShadowMask(localShadow);
            scatteringVisibility = localShadow.ScatteringShadow;
        }
#endif
#if !LIGHTING_NO_SHADOW
        float localVolumeVisibility = SampleLightVolumeShadow(VolumeShadowAtlas, VolumeShadowDescriptors, localLight, gBuffer.WorldPos);
        shadowMask *= localVolumeVisibility;
        scatteringVisibility *= localVolumeVisibility;
#endif
		float4 localContribution = GetLighting(ViewPos, localLight, gBuffer, shadowMask, true, isSpotLight);
#if USE_FOG
        float transmission = HeightFogTransmittance(localLight.Position, gBuffer.WorldPos,
            float4(ExponentialHeightFog.FogDensity, ExponentialHeightFog.FogHeight, ExponentialHeightFog.FogHeightFalloff, 0));
        localContribution.rgb *= transmission;
        if (ExponentialHeightFog.ScatteringAlbedoIntensity.a > 0 && transmission < 0.99999f)
        {
            float distance = length(localLight.Position - gBuffer.WorldPos);
            float visibility = 1;
            visibility = scatteringVisibility;
            LightData halo = FogScatteredLight(localLight, distance, transmission, ExponentialHeightFog.ScatteringAlbedoIntensity, ExponentialHeightFog.ScatteringSettings.xy);
            localContribution.rgb += GetFogDiffuseLighting(halo, gBuffer, visibility, true, isSpotLight);
        }
#endif
        light += localContribution;
	}

	// Calculate lighting from Global Illumination
#if USE_GI
	light += GetGlobalIlluminationLighting(gBuffer);
    // TODO: when using both indirect and specular lighting from DDGI, merge cascade selection and probes visibility resolving to be done once
#endif

	// Calculate reflections
#if USE_REFLECTIONS
    float4 reflectionsProbe = SampleReflectionProbe(ViewPos, EnvProbe, EnvironmentProbe, gBuffer.WorldPos, gBuffer.Normal, gBuffer.Roughness);
    float3 reflections = reflectionsProbe.rgb * reflectionsProbe.a;
#if USE_GI
    float4 reflectionsGI = GetGlobalIlluminationSpecular(gBuffer);
    reflections = lerp(reflections, reflectionsGI.rgb, reflectionsGI.a);
#endif

#if MATERIAL_REFLECTIONS == MATERIAL_REFLECTIONS_SSR
	// Screen Space Reflections
	Texture2D sceneDepthTexture = MATERIAL_REFLECTIONS_SSR_DEPTH; // Material Generator inserts depth and color buffers and plugs it via internal define
	Texture2D sceneColorTexture = MATERIAL_REFLECTIONS_SSR_COLOR;
	float2 screenUV = materialInput.SvPosition.xy * ScreenSize.zw;
	float stepSize = ScreenSize.z; // 1 / screenWidth
	float maxSamples = 50;
	float worldAntiSelfOcclusionBias = 0.1f;
	float brdfBias = 0.82f;
	float drawDistance = 5000.0f;
	float3 hit = TraceScreenSpaceReflection(screenUV, gBuffer, sceneDepthTexture, ViewPos, ViewMatrix, ViewProjectionMatrix, stepSize, maxSamples, false, 0.0f, worldAntiSelfOcclusionBias, brdfBias, drawDistance);
	if (hit.z > 0)
	{
		float3 screenColor = sceneColorTexture.SampleLevel(SamplerPointClamp, hit.xy, 0).rgb;
		reflections = lerp(reflections, screenColor, hit.z);
	}

	// Fallback to software tracing if possible
#if USE_GLOBAL_SURFACE_ATLAS && CAN_USE_GLOBAL_SURFACE_ATLAS
	if (hit.z < REFLECTIONS_HIT_THRESHOLD)
	{
		float3 reflectWS = ScreenSpaceReflectionDirection(screenUV, gBuffer, ViewPos);
		float4 surfaceAtlas;
		if (TraceSDFSoftwareReflections(gBuffer, reflectWS, surfaceAtlas))
		{
			float3 screenColor = sceneColorTexture.SampleLevel(SamplerPointClamp, hit.xy, 0).rgb;
        	reflections = lerp(surfaceAtlas, float4(screenColor, 1), hit.z);
		}
	}
#endif
#endif

	light.rgb += reflections * GetReflectionSpecularLighting(PreIntegratedGF, ViewPos, gBuffer);
#endif

	// Add lighting
	output.rgb += light.rgb;
#endif

#if USE_FOG
	// Calculate exponential height fog
	float fogSceneDistance = mul(float4(materialInput.WorldPosition, 1), ViewMatrix).z;
	float fogSkipDistance = max(ExponentialHeightFog.VolumetricFogMaxDistance, 0);
	float4 fog = GetExponentialHeightFog(ExponentialHeightFog, materialInput.WorldPosition, ViewPos, fogSkipDistance, fogSceneDistance);
    float3 transmissionRGB=fog.a;
	if (V2ShadowData.z > 0)
	{
		// Sample volumetric fog and mix it in
		float2 screenUV = materialInput.SvPosition.xy * ScreenSize.zw;
		float4 volumetricFog = SampleVolumetricFog(VolumetricFogTexture, VolumetricFog, fogSceneDistance, screenUV, TemporalAAJitter);
		transmissionRGB*=V2ShadowData.z>1.5?SampleVolumeTransmission(VolumetricTransmissionTexture,VolumetricFog,fogSceneDistance,screenUV):volumetricFog.a;
        fog = CombineVolumetricFog(fog, volumetricFog);
	}

	// Apply fog to the output color
#if MATERIAL_BLEND == MATERIAL_BLEND_OPAQUE
	output = float4(output.rgb * transmissionRGB + fog.rgb, output.a);
#elif MATERIAL_BLEND == MATERIAL_BLEND_TRANSPARENT
	output = float4(output.rgb * transmissionRGB + fog.rgb, output.a);
#elif MATERIAL_BLEND == MATERIAL_BLEND_ADDITIVE
	output = float4(output.rgb * transmissionRGB + fog.rgb, output.a * fog.a);
#elif MATERIAL_BLEND == MATERIAL_BLEND_MULTIPLY
	output = float4(lerp(float3(1, 1, 1), output.rgb, transmissionRGB * transmissionRGB), output.a);
#endif

#endif
}
