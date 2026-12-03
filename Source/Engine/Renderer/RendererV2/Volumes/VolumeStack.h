// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "VolumeComponent.h"
/// <summary>Resolved volume overrides for one view. Shared profiles are never modified while blending.</summary>
API_CLASS() class FLAXENGINE_API VolumeStack : public ScriptingObject
{
    DECLARE_SCRIPTING_TYPE(VolumeStack);
    PostProcessSettings Settings;
    Array<VolumeComponent*> Components;
public:
    ~VolumeStack() override;
    void Reset(const PostProcessSettings& defaults);
    void Blend(VolumeComponent* source, float weight);
    void ImportSettings();
    /// <summary>Resolved native settings consumed by lighting, AA and final image stages.</summary>
    API_PROPERTY() const PostProcessSettings& GetSettings() const { return Settings; }
    PostProcessSettings& EditSettings() { return Settings; }
    API_FUNCTION() VolumeComponent* GetComponent(const String& typeName) const;
    API_FUNCTION() Array<VolumeComponent*> GetImageEffects(VolumeEffectLocation location) const;
};
