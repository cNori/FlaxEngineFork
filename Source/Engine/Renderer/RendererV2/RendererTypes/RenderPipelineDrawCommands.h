// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Graphics/RenderContext.h"

/// <summary>Frame-local selected geometry. Owned by LODSelectionStage; batching and drawing borrow it.</summary>
struct RenderPipelineDrawCommands
{
    RenderContext Context;
    uint32 Submitted = 0;
    uint32 Skipped = 0;
    bool Forward = false;
    bool Batched = false;
};
