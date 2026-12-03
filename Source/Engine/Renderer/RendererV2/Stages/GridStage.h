// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "OverlayStage.h"
/// <summary>Explicit Grid drawing in the compositor.</summary>
API_CLASS() class FLAXENGINE_API GridStage : public OverlayStage
{
    DECLARE_SCRIPTING_TYPE(GridStage);
protected:
    RenderPipelineOverlayCategory GetCategory() const override { return RenderPipelineOverlayCategory::Grid; }
};
