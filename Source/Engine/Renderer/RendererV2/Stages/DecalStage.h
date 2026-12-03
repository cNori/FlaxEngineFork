// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "GeometryGBufferStage.h"
#include "Engine/Content/Assets/Model.h"
/// <summary>Projects registered decals and completes opaque geometry that does not receive decals.</summary>
API_CLASS() class FLAXENGINE_API DecalStage : public GeometryGBufferStage
{
    DECLARE_SCRIPTING_TYPE(DecalStage);
    AssetReference<Model> Box;
    uint32 DrawnDecals = 0;
public:
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    API_PROPERTY() uint32 GetDrawnDecals() const { return DrawnDecals; }
};
