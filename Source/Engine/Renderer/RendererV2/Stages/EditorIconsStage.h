// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "OverlayStage.h"
/// <summary>Explicit EditorIcons drawing in the compositor.</summary>
API_CLASS() class FLAXENGINE_API EditorIconsStage : public OverlayStage
{
    DECLARE_SCRIPTING_TYPE(EditorIconsStage);
protected:
    RenderPipelineOverlayCategory GetCategory() const override { return RenderPipelineOverlayCategory::EditorIcons; }
};
