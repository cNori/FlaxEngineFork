// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "GeometryGBufferStage.h"
/// <summary>Draws opaque batches into attachments owned by ViewPreparationStage.</summary>
API_CLASS() class FLAXENGINE_API GBufferStage : public GeometryGBufferStage
{
    DECLARE_SCRIPTING_TYPE(GBufferStage);
protected:
    bool ShadeOnly = false;
private:
    uint32 DrawnMeshes = 0;
    uint32 SkippedObjects = 0;
public:
    void Init() override;
    GPUResource* GetOutputGPUResource(const String& name,int32 view) const override;
    StageResult Render(RenderPipeline* pipeline) override;
    API_PROPERTY() uint32 GetDrawnMeshes() const { return DrawnMeshes; }
    API_PROPERTY() uint32 GetSkippedObjects() const { return SkippedObjects; }
};

/// <summary>Evaluates opaque custom shader closures after V2 shadows are ready, using the existing depth and batches.</summary>
API_CLASS() class FLAXENGINE_API MaterialShadingStage : public GBufferStage
{
    DECLARE_SCRIPTING_TYPE(MaterialShadingStage);
public:
    void Init() override;
};
