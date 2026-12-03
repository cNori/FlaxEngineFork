// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "GeometryGBufferStage.h"
#include "Engine/Content/Assets/Model.h"
/// <summary>Draws the selected sky behind opaque geometry and supplies a cached sky cubemap for lighting.</summary>
API_CLASS() class FLAXENGINE_API SkyStage : public GeometryGBufferStage
{
    DECLARE_SCRIPTING_TYPE(SkyStage);
    AssetReference<Model> Sphere;
    Array<GPUTexture*> Cubes;
    bool Drawn = false;
public:
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
    API_PROPERTY() bool GetDrawn() const { return Drawn; }
};
