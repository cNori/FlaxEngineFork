// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "OverlayStage.h"
/// <summary>Explicit UI drawing in the compositor.</summary>
API_CLASS() class FLAXENGINE_API UIStage : public OverlayStage
{
    DECLARE_SCRIPTING_TYPE(UIStage);
protected:
    RenderPipelineOverlayCategory GetCategory() const override { return RenderPipelineOverlayCategory::UI; }
};
