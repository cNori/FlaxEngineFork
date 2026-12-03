// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "WorldLightingStageBase.h"
/// <summary>Explicit GlobalSDFStage graph stage with independently owned GPU kernels.</summary>
API_CLASS() class FLAXENGINE_API GlobalSDFStage : public WorldLightingStageBase
{
    DECLARE_SCRIPTING_TYPE(GlobalSDFStage);
    GlobalSDFRenderer Kernel;
    uint32 MissingSDF = 0;
    GlobalSDFRenderer::UpdateStatistics Statistics;

public:
    ~GlobalSDFStage() override;
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
    /// <summary>Total full volume resets for the last rendered view.</summary>
    API_PROPERTY() uint64 GetCacheResets() const { return Statistics.CacheResets; }
    /// <summary>Chunk compute dispatches during the last update.</summary>
    API_PROPERTY() uint32 GetChunkDispatches() const { return Statistics.ChunkDispatches; }
    /// <summary>Registered models without a generated mesh SDF; excluded from distance-field tracing.</summary>
    API_PROPERTY() uint32 GetMissingSDF() const
    {
        return MissingSDF;
    }
};
