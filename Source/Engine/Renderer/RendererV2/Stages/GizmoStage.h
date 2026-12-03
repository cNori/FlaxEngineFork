// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "OverlayStage.h"
/// <summary>Explicit Gizmo drawing in the compositor.</summary>
API_CLASS() class FLAXENGINE_API GizmoStage : public OverlayStage
{
    DECLARE_SCRIPTING_TYPE(GizmoStage);
protected:
    RenderPipelineOverlayCategory GetCategory() const override { return RenderPipelineOverlayCategory::Gizmos; }
};
