// Copyright (c) Wojciech Figat. All rights reserved.

#define USE_GBUFFER_CUSTOM_DATA

#include "./Flax/Common.hlsl"
#include "./Flax/MaterialCommon.hlsl"
#include "./Flax/Lighting/LightingCommon.hlsl"
#include "./Flax/Lighting/IESProfile.hlsl"
#include "./Flax/Lighting/LightEmission.hlsl"
#include "./Flax/Lighting/Lighting.hlsl"
#include "./Flax/Lighting/HeightFogCommon.hlsl"
#include "./Flax/Lighting/FogLightScattering.hlsl"
#include "./Flax/Math/Noise.hlsl"
#include "./Flax/GBuffer.hlsl"
#define SHADOWS_CSM_BLENDING 1
#define SHADOWS_TEXTURE_ARRAY 1
#include "./Flax/Shadows/ShadowsSampling.hlsl"
Buffer<float4> V2ShadowProjections : register(t9);
Texture2DArray<float> V2ShadowAtlas : register(t10);
Texture3D<float4> VolumeShadowAtlas : register(t11);
Buffer<float4> VolumeShadowDescriptors : register(t12);
#include "./Flax/Lighting/VolumeShadows.hlsl"

// Per light data
META_CB_BEGIN(0, PerLight)
LightData Light;
float4x4 WVP;
float4 EmissionRight;
float4 EmissionUp;
META_CB_END

// Per frame data
META_CB_BEGIN(1, PerFrame)
GBufferData GBuffer;
float4 FogParameters;
float4 FogScattering;
float4 FogSettings;
META_CB_END

DECLARE_GBUFFERDATA_ACCESS(GBuffer)

// Light source resources. Shadow input is added with the shadow stage.
Texture2D IESTexture : register(t6);
TextureCube CubeImage : register(t7);
Texture2D EmissionTexture : register(t13);

// Vertex Shader for models rendering
META_VS(true, FEATURE_LEVEL_ES2)
META_VS_IN_ELEMENT(POSITION, 0, R32G32B32_FLOAT, 0, 0, PER_VERTEX, 0, true)
Model_VS2PS VS_Model(ModelInput_PosOnly input)
{
	Model_VS2PS output;
	output.Position = PROJECT_POINT(float4(input.Position.xyz, 1), WVP);
	output.ScreenPos = output.Position;
	return output;
}

// Pixel shader for directional light rendering
META_PS(true, FEATURE_LEVEL_ES2)
META_PERMUTATION_2(LIGHTING_NO_SPECULAR=0,SHADOWS_QUALITY=0)
META_PERMUTATION_2(LIGHTING_NO_SPECULAR=0,SHADOWS_QUALITY=1)
META_PERMUTATION_2(LIGHTING_NO_SPECULAR=0,SHADOWS_QUALITY=2)
META_PERMUTATION_2(LIGHTING_NO_SPECULAR=0,SHADOWS_QUALITY=3)
META_PERMUTATION_2(LIGHTING_NO_SPECULAR=1,SHADOWS_QUALITY=0)
META_PERMUTATION_2(LIGHTING_NO_SPECULAR=1,SHADOWS_QUALITY=1)
META_PERMUTATION_2(LIGHTING_NO_SPECULAR=1,SHADOWS_QUALITY=2)
META_PERMUTATION_2(LIGHTING_NO_SPECULAR=1,SHADOWS_QUALITY=3)
void PS_Directional(Quad_VS2PS input, out float4 output : SV_Target0)
{
	output = 0;

	// Sample GBuffer
	GBufferData gBufferData = GetGBufferData();
	GBufferSample gBuffer = SampleGBuffer(gBufferData, input.TexCoord);

	// Check if cannot shadow pixel
	BRANCH
	if (gBuffer.ShadingModel == SHADING_MODEL_UNLIT)
	{
		discard;
		return;
	}

	// Sample shadow mask
	float4 shadowMask = 1;
    float scatteringVisibility = 1;
    if (Light.ShadowsBufferAddress != 0)
    {
        ShadowSample shadow = SampleDirectionalLightShadow(Light, V2ShadowProjections, V2ShadowAtlas, gBuffer);
        shadowMask = GetShadowMask(shadow);
        scatteringVisibility = shadow.ScatteringShadow;
    }

    float volumeVisibility = SampleLightVolumeShadow(VolumeShadowAtlas, VolumeShadowDescriptors, Light, gBuffer.WorldPos);
    shadowMask *= volumeVisibility;
    scatteringVisibility *= volumeVisibility;
	// Calculate lighting
	output = GetLighting(gBufferData.ViewPos, Light, gBuffer, shadowMask, false, false);
    if (FogParameters.x > 0 && FogScattering.a > 0 && any(FogScattering.rgb > 0))
    {
        // A directional light supplies scene irradiance. Diffuse it over a finite
        // local transport distance, never an unbounded path to the sun.
        float transmission = HeightFogTransmittance(gBuffer.WorldPos, gBuffer.WorldPos + Light.Direction * FogSettings.x, FogParameters);
        float visibility = scatteringVisibility;
        LightData halo = Light;
        halo.Color *= saturate(FogScattering.rgb) * FogScattering.a * (1 - transmission);
        output.rgb = output.rgb * transmission + GetFogDiffuseLighting(halo, gBuffer, visibility, false, false);
    }

}

// Pixel shader for point/spot light rendering
META_PS(true, FEATURE_LEVEL_ES2)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=0,USE_IES_PROFILE=0,SHADOWS_QUALITY=0)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=0,USE_IES_PROFILE=0,SHADOWS_QUALITY=1)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=0,USE_IES_PROFILE=0,SHADOWS_QUALITY=2)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=0,USE_IES_PROFILE=0,SHADOWS_QUALITY=3)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=1,USE_IES_PROFILE=0,SHADOWS_QUALITY=0)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=1,USE_IES_PROFILE=0,SHADOWS_QUALITY=1)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=1,USE_IES_PROFILE=0,SHADOWS_QUALITY=2)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=1,USE_IES_PROFILE=0,SHADOWS_QUALITY=3)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=0,USE_IES_PROFILE=1,SHADOWS_QUALITY=0)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=0,USE_IES_PROFILE=1,SHADOWS_QUALITY=1)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=0,USE_IES_PROFILE=1,SHADOWS_QUALITY=2)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=0,USE_IES_PROFILE=1,SHADOWS_QUALITY=3)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=1,USE_IES_PROFILE=1,SHADOWS_QUALITY=0)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=1,USE_IES_PROFILE=1,SHADOWS_QUALITY=1)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=1,USE_IES_PROFILE=1,SHADOWS_QUALITY=2)
META_PERMUTATION_3(LIGHTING_NO_SPECULAR=1,USE_IES_PROFILE=1,SHADOWS_QUALITY=3)
void PS_LocalLight(Model_VS2PS input, out float4 output : SV_Target0)
{
	output = 0;

	// Sample GBuffer
	float2 uv = ProjectClipToUV(input.ScreenPos.xy / input.ScreenPos.w);
	GBufferData gBufferData = GetGBufferData();
	GBufferSample gBuffer = SampleGBuffer(gBufferData, uv);

	// Check if cannot shadow pixel
	BRANCH
	if (gBuffer.ShadingModel == SHADING_MODEL_UNLIT)
	{
		discard;
		return;
	}

	// Sample shadow mask
	float4 shadowMask = 1;
    float scatteringVisibility = 1;
    if (Light.ShadowsBufferAddress != 0)
    {
        ShadowSample shadow;
        if (IsSpotLight(Light))
            shadow = SampleSpotLightShadow(Light, V2ShadowProjections, V2ShadowAtlas, gBuffer);
        else
            shadow = SamplePointLightShadow(Light, V2ShadowProjections, V2ShadowAtlas, gBuffer);
        shadowMask = GetShadowMask(shadow);
        scatteringVisibility = shadow.ScatteringShadow;
    }

    float volumeVisibility = SampleLightVolumeShadow(VolumeShadowAtlas, VolumeShadowDescriptors, Light, gBuffer.WorldPos);
    shadowMask *= volumeVisibility;
    scatteringVisibility *= volumeVisibility;
	// Calculate lighting
	output = GetLighting(gBufferData.ViewPos, Light, gBuffer, shadowMask, true, IsSpotLight(Light));
    float transmission = HeightFogTransmittance(Light.Position, gBuffer.WorldPos, FogParameters);
    output.rgb *= transmission;
    if (FogScattering.a > 0 && any(FogScattering.rgb > 0) && transmission < 0.99999f)
    {
        float distance = length(Light.Position - gBuffer.WorldPos);
        float visibility = scatteringVisibility;
        LightData halo = FogScatteredLight(Light, distance, transmission, FogScattering, FogSettings.xy);
        output.rgb += GetFogDiffuseLighting(halo, gBuffer, visibility, true, IsSpotLight(Light));
    }

    if(EmissionRight.w>0)output.rgb*=SampleLightEmission(EmissionTexture,gBuffer.WorldPos,Light.Position,EmissionRight.xyz,EmissionUp.xyz);
	// Apply IES texture
#if USE_IES_PROFILE
	output *= ComputeLightProfileMultiplier(IESTexture, gBuffer.WorldPos, Light.Position, -Light.Direction);
#endif
}

// Pixel shader for sky light rendering
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_Sky(Model_VS2PS input) : SV_Target0
{
	float4 output = 0;

	// Sample GBuffer
	float2 uv = ProjectClipToUV(input.ScreenPos.xy / input.ScreenPos.w);
	GBufferData gBufferData = GetGBufferData();
	GBufferSample gBuffer = SampleGBuffer(gBufferData, uv);

	// Check if can light pixel
	if (gBuffer.ShadingModel != SHADING_MODEL_UNLIT)
	{
		output = GetSkyLightLighting(Light, gBuffer, CubeImage);

        // Apply dithering to hide banding artifacts
        output.rgb += rand2dTo1d(uv) * 0.02f * Luminance(saturate(output.rgb));
	}

	return output;
}


#ifdef _PS_CopyBaseLighting
Texture2D BaseLightingColor : register(t8);
// Opaque scene output: preserve emissive/precomputed RGB and initialize alpha for viewport compositing.
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_CopyBaseLighting(Quad_VS2PS input) : SV_Target0
{
    return float4(BaseLightingColor.SampleLevel(SamplerLinearClamp, input.TexCoord, 0).rgb, 1);
}
#endif
