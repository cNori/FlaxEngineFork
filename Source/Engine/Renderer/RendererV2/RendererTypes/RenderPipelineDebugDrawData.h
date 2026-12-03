// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/Collections/Array.h"
#include "Engine/Scripting/ScriptingType.h"

/// <summary>Independent editor shape categories. A drawing stage can select any combination.</summary>
API_ENUM(Attributes="Flags") enum class RenderPipelineDebugDrawCategory
{
    None = 0,
    General = 1,
    PointLights = 2,
    SpotLights = 4,
    DirectionalLights = 8,
    OtherLights = 16,
    UntrustedBounds = 32,
    AllLights = PointLights | SpotLights | DirectionalLights | OtherLights,
    All = General | AllLights | UntrustedBounds,
};
DECLARE_ENUM_OPERATORS(RenderPipelineDebugDrawCategory);

struct RenderPipelineDebugDrawBatch
{
    RenderPipelineDebugDrawCategory Category = RenderPipelineDebugDrawCategory::General;
    void* Context = nullptr;
};

/// <summary>CPU primitive submission borrowed for one view. Its producing stage owns reusable category batches.</summary>
struct RenderPipelineDebugDrawData
{
    Array<RenderPipelineDebugDrawBatch> Batches;
    uint32 Primitives = 0;
    uint32 Culled = 0;
};
