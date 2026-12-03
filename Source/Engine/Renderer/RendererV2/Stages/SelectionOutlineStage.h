// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "OverlayStage.h"
/// <summary>Explicit SelectionOutline drawing in the compositor.</summary>
API_CLASS() class FLAXENGINE_API SelectionOutlineStage : public OverlayStage
{
    DECLARE_SCRIPTING_TYPE(SelectionOutlineStage);
protected:
    RenderPipelineOverlayCategory GetCategory() const override { return RenderPipelineOverlayCategory::SelectionOutline; }
};
