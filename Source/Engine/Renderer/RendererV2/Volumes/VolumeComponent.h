// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Scripting/SerializableScriptingObject.h"
#include "Engine/Core/ISerializable.h"
#include "Engine/Graphics/PostProcessSettings.h"
#include "Engine/Core/Collections/Array.h"
class GPUContext;
class GPUTexture;
struct RenderContext;
class VolumeStack;
/// <summary>Image processing locations. Settings components never execute image or scene drawing.</summary>
API_ENUM() enum class VolumeEffectLocation { Settings, BeforePostProcessing, AfterPostProcessing, Overlay };
/// <summary>One extensible override component in a VolumeProfile. Rendering state belongs to the per-view clone.</summary>
API_CLASS(Abstract) class FLAXENGINE_API VolumeComponent : public SerializableScriptingObject
{
    DECLARE_SCRIPTING_TYPE(VolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD() bool Active = true;
    API_FIELD() int32 Order = 0;
    API_FUNCTION() virtual VolumeEffectLocation GetLocation() const { return VolumeEffectLocation::Settings; }
    API_FUNCTION() virtual bool IsActive() const { return Active; }
    API_FUNCTION() virtual void Reset(API_PARAM(Ref) const PostProcessSettings& defaults) {}
    API_FUNCTION() virtual void Override(VolumeComponent* source, float weight) {}
    API_FUNCTION() virtual void Apply(API_PARAM(Ref) PostProcessSettings& settings) const {}
    virtual void ImportSettings(const PostProcessSettings& settings) {}
    virtual void BlendSettings(PostProcessSettings& settings, float weight) const {}
    /// <summary>Image-only extension point. Input and output are distinct; no scene draw collection is performed.</summary>
    API_FUNCTION() virtual void Render(GPUContext* context, API_PARAM(Ref) RenderContext& view, GPUTexture* input, GPUTexture* output);
};

/// <summary>Volume overrides for Bloom. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API BloomVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(BloomVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") BloomSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for ToneMapping. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API ToneMappingVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(ToneMappingVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") ToneMappingSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for ColorGrading. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API ColorGradingVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(ColorGradingVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") ColorGradingSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for EyeAdaptation. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API EyeAdaptationVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(EyeAdaptationVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") EyeAdaptationSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for CameraArtifacts. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API CameraArtifactsVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(CameraArtifactsVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") CameraArtifactsSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for LensFlares. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API LensFlaresVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(LensFlaresVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") LensFlaresSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for DepthOfField. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API DepthOfFieldVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(DepthOfFieldVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") DepthOfFieldSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for MotionBlur. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API MotionBlurVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(MotionBlurVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") MotionBlurSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for AntiAliasing. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API AntiAliasingVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(AntiAliasingVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") AntiAliasingSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for GlobalIllumination. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API GlobalIlluminationVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(GlobalIlluminationVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") GlobalIlluminationSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for AmbientOcclusion. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API AmbientOcclusionVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(AmbientOcclusionVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") AmbientOcclusionSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for ScreenSpaceReflections. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API ScreenSpaceReflectionsVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(ScreenSpaceReflectionsVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") ScreenSpaceReflectionsSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};

/// <summary>Volume overrides for PostFxMaterials. Each parameter uses the existing per-field override checkbox.</summary>
API_CLASS() class FLAXENGINE_API PostFxMaterialsVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(PostFxMaterialsVolumeComponent);
    API_AUTO_SERIALIZATION();
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") PostFxMaterialsSettings Settings;
    void Reset(const PostProcessSettings& defaults) override;
    void Override(VolumeComponent* source, float weight) override;
    void Apply(PostProcessSettings& settings) const override;
    void ImportSettings(const PostProcessSettings& settings) override;
    void BlendSettings(PostProcessSettings& settings, float weight) const override;
};
