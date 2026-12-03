// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Core/Collections/Array.h"
#include "Engine/Core/ISerializable.h"
#include "Engine/Core/Types/String.h"
#include "Engine/Core/Math/Vector2.h"
#include "Engine/Scripting/ScriptingType.h"
#include "RendererTypes/RenderPipelineCompositorParameter.h"

#if USE_EDITOR
#include "Engine/Visject/VisjectGraph.h"
#endif

class RenderPipelineStage;

/// <summary>A stage instance in the compositor graph.</summary>
API_STRUCT() struct FLAXENGINE_API RenderPipelineGraphStage : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderPipelineGraphStage);
    API_AUTO_SERIALIZATION();

    API_FIELD() uint32 Id = 0;
    API_FIELD() String TypeName;
    /// <summary>Settings owned and interpreted by the stage implementation.</summary>
    API_FIELD(Attributes="HideInEditor") String Settings;
    API_FIELD(Attributes="HideInEditor") String ProxyTypeID = TEXT("Mesh");
    API_FIELD(Attributes="HideInEditor") bool SortBackToFront = false;
    API_FIELD() Float2 Position = Float2::Zero;
};

/// <summary>A connection between two named compositor ports.</summary>
API_STRUCT() struct FLAXENGINE_API RenderPipelineGraphLink : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderPipelineGraphLink);
    API_AUTO_SERIALIZATION();

    API_FIELD() uint32 Source = 0;
    API_FIELD() String SourcePort;
    API_FIELD() uint32 Target = 0;
    API_FIELD() String TargetPort;
};

/// <summary>Editor routing control. Connections pass through it without a runtime stage.</summary>
API_STRUCT() struct FLAXENGINE_API RenderPipelineGraphReroute : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderPipelineGraphReroute);
    API_AUTO_SERIALIZATION();
    API_FIELD() uint32 Id = 0;
    API_FIELD() Float2 Position = Float2::Zero;
};

/// <summary>The saved stage nodes and connections for a compositor.</summary>
API_STRUCT() struct FLAXENGINE_API RenderPipelineCompositorGraph : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderPipelineCompositorGraph);
    API_AUTO_SERIALIZATION();
    RenderPipelineCompositorGraph();

    API_FIELD() String Name;
    API_FIELD(Attributes="HideInEditor") int32 MaterialNodeVersion = 0;
    API_FIELD() Array<RenderPipelineCompositorParameterGroup> ParameterGroups;
    API_FIELD() Array<RenderPipelineCompositorParameter> Parameters;
    API_FIELD(Attributes="HideInEditor") Float2 ParametersPosition = Float2(-320, 400);
    API_FIELD(Attributes="HideInEditor") String OutputResource;
    API_FIELD(Attributes="HideInEditor") Array<RenderPipelineGraphStage> StageNodes;
    API_FIELD(Attributes="HideInEditor") Array<RenderPipelineGraphLink> Links;
    API_FIELD(Attributes="HideInEditor") Array<RenderPipelineGraphReroute> RerouteNodes;
    API_FIELD(Attributes="HideInEditor") Float2 WorldPosition = Float2::Zero;
    API_FIELD(Attributes="HideInEditor") Float2 EditorWorldPosition = Float2(20, 220);
    API_FIELD(Attributes="HideInEditor") Float2 OutputPosition = Float2::Zero;
    API_FIELD(Attributes="HideInEditor") Float2 ViewPosition = Float2::Zero;
    API_FIELD(Attributes="HideInEditor") float ViewScale = 0.0f;
};

class RenderPipelineCompositor
{
public:
    RenderPipelineCompositorGraph Graph;
    Array<RenderPipelineStage*> Stages;

    struct StageState
    {
        uint32 NodeID = 0;
        // Required source bits: World=1, EditorWorld=2. Optional mix inputs do not propagate these bits.
        uint8 Sources = 0;
        bool Began = false;
        bool PerView = false;
        bool Completed = false;
        bool FailureLogged = false;
    };
    struct Dependency
    {
        int32 Source;
        int32 Target;
        bool Optional = false;
    };
    Array<StageState> StageStates;
    Array<Dependency> Dependencies;
    String OutputBinding;
    bool OwnsStages = false;
    bool Valid = false;

#if USE_EDITOR
    Array<VisjectGraphNode<>> Nodes;
#endif
};
