// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/ISerializable.h"
#include "Engine/Core/Types/Variant.h"
#include "Engine/Core/Collections/Array.h"
#include "Engine/Scripting/ScriptingType.h"

/// <summary>The pin type and editor control used by a compositor parameter.</summary>
API_ENUM() enum class RenderPipelineParameterType { Boolean, Integer, Float, Enum };

/// <summary>A named group of compositor controls.</summary>
API_STRUCT() struct FLAXENGINE_API RenderPipelineCompositorParameterGroup : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderPipelineCompositorParameterGroup);
    API_AUTO_SERIALIZATION();
    API_FIELD() String Name;
    API_FIELD() String DisplayName;
};

/// <summary>Declares a typed output pin and how its control is presented outside the graph.</summary>
API_STRUCT() struct FLAXENGINE_API RenderPipelineCompositorParameter : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderPipelineCompositorParameter);
public:
    bool ShouldSerialize(const void* otherObj) const override;
    void Serialize(SerializeStream& stream, const void* otherObj) override;
    void Deserialize(DeserializeStream& stream, ISerializeModifier* modifier) override;
    /// <summary>Stable port name used by graph connections and runtime overrides.</summary>
    API_FIELD() String Name;
    API_FIELD() String DisplayName;
    API_FIELD() String Group;
    API_FIELD() String Tooltip;
    API_FIELD() RenderPipelineParameterType Type = RenderPipelineParameterType::Boolean;
    API_FIELD() Variant DefaultValue = Variant(false);
    /// <summary>Enum option labels, in integer-value order.</summary>
    API_FIELD() Array<String> Options;
    /// <summary>Shows enum choices directly in their group instead of adding a named submenu.</summary>
    API_FIELD() bool InlineOptions = false;
    /// <summary>For inline enums, set bits keep choices in this group; cleared bits place them at the top level. Options beyond 64 stay grouped.</summary>
    API_FIELD() int64 GroupedOptionsMask = -1;
    API_FIELD() float Minimum = 0;
    API_FIELD() float Maximum = 1;
    API_FIELD() float Step = 0.01f;
};
