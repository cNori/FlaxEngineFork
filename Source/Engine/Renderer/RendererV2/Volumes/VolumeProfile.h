// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "VolumeComponent.h"
/// <summary>Serialized, polymorphic component data. Unsupported component types remain in the asset for later reload.</summary>
API_STRUCT() struct FLAXENGINE_API VolumeComponentEntry : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(VolumeComponentEntry);
    API_AUTO_SERIALIZATION();
    API_FIELD() String TypeName;
    API_FIELD() String Data;
};
/// <summary>Reusable volume profile with an editable set of effect components, one entry per type.</summary>
API_CLASS(Attributes="ContentContextMenu(\"New/Rendering/Volume Profile\")") class FLAXENGINE_API VolumeProfile : public ScriptingObject, public ISerializable
{
    DECLARE_SCRIPTING_TYPE(VolumeProfile);
    API_AUTO_SERIALIZATION();
    Array<VolumeComponentEntry> Entries;
    Array<VolumeComponent*> Instances;
    void Synchronize();
public:
    ~VolumeProfile() override;
    API_PROPERTY(Attributes="HideInEditor") const Array<VolumeComponentEntry>& GetComponents() const { return Entries; }
    API_PROPERTY() void SetComponents(const Array<VolumeComponentEntry>& value);
    API_FUNCTION() int32 AddComponent(const String& typeName);
    API_FUNCTION() bool RemoveComponent(int32 index);
    API_FUNCTION() VolumeComponent* GetComponent(int32 index);
    API_FUNCTION() String GetComponentData(int32 index);
    void Blend(VolumeStack& stack, float weight);
    void BlendSettings(PostProcessSettings& settings, float weight);
};
