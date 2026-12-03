// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "WorldLightingStageBase.h"
#include "../RendererTypes/VolumetricFogRenderer.h"
#include "../RendererTypes/MaterialVolumeRenderer.h"
#include "Engine/Graphics/GPUPipelineStatePermutations.h"
/// <summary>Integrates material volumes, volume particles and optional height fog into scene lighting.</summary>
API_CLASS() class FLAXENGINE_API VolumetricStage : public WorldLightingStageBase
{
    DECLARE_SCRIPTING_TYPE(VolumetricStage);
    VolumetricFogRenderer Kernel;
    AssetReference<Shader> ShaderAsset;
    GPUPipelineStatePermutationsPs<2> CompositeStates;
    GPUPipelineStatePermutationsPs<2> AddStates;
    GPUPipelineState* TransmissionState = nullptr;
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* asset);
#endif
public:
    /// <summary>Maximum view depth for mesh material volumes, in centimetres. Zero follows the camera far plane.</summary>
    API_FIELD(Attributes="Limit(0), EditorOrder(0)") float VolumeDistance = 0.0f;
    /// <summary>Trace scene geometry in the supplied SDF for volumetric light visibility.</summary>
    API_FIELD() bool TraceGeometry = false;
    /// <summary>Maximum length of SDF light-visibility traces, in centimetres.</summary>
    API_FIELD(Attributes="Limit(1)") float TraceDistance = 10000.0f;
    /// <summary>Whether this view has an SDF available for tracing.</summary>
    API_FIELD(ReadOnly) bool HasGeometrySDF = false;
    /// <summary>Visible mesh sections skipped because their local volume SDF is unavailable. The known box primitive has an exact analytic SDF.</summary>
    API_FIELD(ReadOnly) int32 MissingVolumeFields = 0;
    ~VolumetricStage() override;
    void Configure(const String& settings) override;
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int view) const override;
};
