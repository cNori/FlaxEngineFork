// Copyright (c) Wojciech Figat. All rights reserved.

#include "../VolumeComponent.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/Textures/GPUTexture.h"

VolumeComponent::VolumeComponent(const SpawnParams& params)
    : SerializableScriptingObject(params)
{
}

void VolumeComponent::Render(GPUContext* context, RenderContext&, GPUTexture* input, GPUTexture* output)
{
    context->Draw(output, input);
}

BloomVolumeComponent::BloomVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void BloomVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.Bloom;
}

void BloomVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<BloomVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void BloomVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.Bloom = Settings;
}

void BloomVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.Bloom;
}

void BloomVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.Bloom.BlendWith(const_cast<BloomVolumeComponent*>(this)->Settings, weight);
}

ToneMappingVolumeComponent::ToneMappingVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void ToneMappingVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.ToneMapping;
}

void ToneMappingVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<ToneMappingVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void ToneMappingVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.ToneMapping = Settings;
}

void ToneMappingVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.ToneMapping;
}

void ToneMappingVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.ToneMapping.BlendWith(const_cast<ToneMappingVolumeComponent*>(this)->Settings, weight);
}

ColorGradingVolumeComponent::ColorGradingVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void ColorGradingVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.ColorGrading;
}

void ColorGradingVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<ColorGradingVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void ColorGradingVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.ColorGrading = Settings;
}

void ColorGradingVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.ColorGrading;
}

void ColorGradingVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.ColorGrading.BlendWith(const_cast<ColorGradingVolumeComponent*>(this)->Settings, weight);
}

EyeAdaptationVolumeComponent::EyeAdaptationVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void EyeAdaptationVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.EyeAdaptation;
}

void EyeAdaptationVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<EyeAdaptationVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void EyeAdaptationVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.EyeAdaptation = Settings;
}

void EyeAdaptationVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.EyeAdaptation;
}

void EyeAdaptationVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.EyeAdaptation.BlendWith(const_cast<EyeAdaptationVolumeComponent*>(this)->Settings, weight);
}

CameraArtifactsVolumeComponent::CameraArtifactsVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void CameraArtifactsVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.CameraArtifacts;
}

void CameraArtifactsVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<CameraArtifactsVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void CameraArtifactsVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.CameraArtifacts = Settings;
}

void CameraArtifactsVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.CameraArtifacts;
}

void CameraArtifactsVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.CameraArtifacts.BlendWith(const_cast<CameraArtifactsVolumeComponent*>(this)->Settings, weight);
}

LensFlaresVolumeComponent::LensFlaresVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void LensFlaresVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.LensFlares;
}

void LensFlaresVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<LensFlaresVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void LensFlaresVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.LensFlares = Settings;
}

void LensFlaresVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.LensFlares;
}

void LensFlaresVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.LensFlares.BlendWith(const_cast<LensFlaresVolumeComponent*>(this)->Settings, weight);
}

DepthOfFieldVolumeComponent::DepthOfFieldVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void DepthOfFieldVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.DepthOfField;
}

void DepthOfFieldVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<DepthOfFieldVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void DepthOfFieldVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.DepthOfField = Settings;
}

void DepthOfFieldVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.DepthOfField;
}

void DepthOfFieldVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.DepthOfField.BlendWith(const_cast<DepthOfFieldVolumeComponent*>(this)->Settings, weight);
}

MotionBlurVolumeComponent::MotionBlurVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void MotionBlurVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.MotionBlur;
}

void MotionBlurVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<MotionBlurVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void MotionBlurVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.MotionBlur = Settings;
}

void MotionBlurVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.MotionBlur;
}

void MotionBlurVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.MotionBlur.BlendWith(const_cast<MotionBlurVolumeComponent*>(this)->Settings, weight);
}

AntiAliasingVolumeComponent::AntiAliasingVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void AntiAliasingVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.AntiAliasing;
}

void AntiAliasingVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<AntiAliasingVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void AntiAliasingVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.AntiAliasing = Settings;
}

void AntiAliasingVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.AntiAliasing;
}

void AntiAliasingVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.AntiAliasing.BlendWith(const_cast<AntiAliasingVolumeComponent*>(this)->Settings, weight);
}

GlobalIlluminationVolumeComponent::GlobalIlluminationVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void GlobalIlluminationVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.GlobalIllumination;
}

void GlobalIlluminationVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<GlobalIlluminationVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void GlobalIlluminationVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.GlobalIllumination = Settings;
}

void GlobalIlluminationVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.GlobalIllumination;
}

void GlobalIlluminationVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.GlobalIllumination.BlendWith(const_cast<GlobalIlluminationVolumeComponent*>(this)->Settings, weight);
}

AmbientOcclusionVolumeComponent::AmbientOcclusionVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void AmbientOcclusionVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.AmbientOcclusion;
}

void AmbientOcclusionVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<AmbientOcclusionVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void AmbientOcclusionVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.AmbientOcclusion = Settings;
}

void AmbientOcclusionVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.AmbientOcclusion;
}

void AmbientOcclusionVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.AmbientOcclusion.BlendWith(const_cast<AmbientOcclusionVolumeComponent*>(this)->Settings, weight);
}

ScreenSpaceReflectionsVolumeComponent::ScreenSpaceReflectionsVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void ScreenSpaceReflectionsVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.ScreenSpaceReflections;
}

void ScreenSpaceReflectionsVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<ScreenSpaceReflectionsVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void ScreenSpaceReflectionsVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.ScreenSpaceReflections = Settings;
}

void ScreenSpaceReflectionsVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.ScreenSpaceReflections;
}

void ScreenSpaceReflectionsVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.ScreenSpaceReflections.BlendWith(const_cast<ScreenSpaceReflectionsVolumeComponent*>(this)->Settings, weight);
}

PostFxMaterialsVolumeComponent::PostFxMaterialsVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

void PostFxMaterialsVolumeComponent::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults.PostFxMaterials;
}

void PostFxMaterialsVolumeComponent::Override(VolumeComponent* source, float weight)
{
    if (auto* typed = dynamic_cast<PostFxMaterialsVolumeComponent*>(source))
        Settings.BlendWith(typed->Settings, weight);
}

void PostFxMaterialsVolumeComponent::Apply(PostProcessSettings& settings) const
{
    settings.PostFxMaterials = Settings;
}

void PostFxMaterialsVolumeComponent::ImportSettings(const PostProcessSettings& settings)
{
    Settings = settings.PostFxMaterials;
}

void PostFxMaterialsVolumeComponent::BlendSettings(PostProcessSettings& settings, float weight) const
{
    settings.PostFxMaterials.BlendWith(const_cast<PostFxMaterialsVolumeComponent*>(this)->Settings, weight);
}
