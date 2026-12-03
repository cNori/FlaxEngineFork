// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "VolumeComponent.h"
#include "Engine/Content/SoftAssetReference.h"
class Texture;
class GPUPipelineState;
API_ENUM(Attributes="Flags") enum class TextureOverlaySettingsOverride { None=0, Texture=1, Opacity=2, Rectangle=4, All=7 };
DECLARE_ENUM_OPERATORS(TextureOverlaySettingsOverride);
API_STRUCT() struct FLAXENGINE_API TextureOverlaySettings : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(TextureOverlaySettings);
    API_AUTO_SERIALIZATION();
    API_FIELD(Attributes="HideInEditor") TextureOverlaySettingsOverride OverrideFlags = TextureOverlaySettingsOverride::None;
    API_FIELD(Attributes="PostProcessSetting((int)TextureOverlaySettingsOverride.Texture)") SoftAssetReference<class Texture> Texture;
    API_FIELD(Attributes="PostProcessSetting((int)TextureOverlaySettingsOverride.Opacity), Limit(0,1)") float Opacity=1;
    API_FIELD(Attributes="PostProcessSetting((int)TextureOverlaySettingsOverride.Rectangle)") Float4 Rectangle=Float4(0,0,1,1);
};
/// <summary>Alpha-composites a texture over the completed image. Never submits or depth-tests scene geometry.</summary>
API_CLASS() class FLAXENGINE_API TextureOverlayVolumeComponent : public VolumeComponent
{
    DECLARE_SCRIPTING_TYPE(TextureOverlayVolumeComponent);
    API_AUTO_SERIALIZATION();
    GPUPipelineState* State=nullptr;
public:
    API_FIELD(Attributes="EditorDisplay(null, EditorDisplayAttribute.InlineStyle)") TextureOverlaySettings Settings;
    ~TextureOverlayVolumeComponent() override;
    VolumeEffectLocation GetLocation() const override { return VolumeEffectLocation::Overlay; }
    bool IsActive() const override { return Active && Settings.Opacity > 0 && Settings.Texture; }
    void Reset(const PostProcessSettings&) override;
    void Override(VolumeComponent* source,float weight) override;
    void Render(GPUContext* context,RenderContext& view,GPUTexture* input,GPUTexture* output) override;
};
