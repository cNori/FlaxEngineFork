// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererPass.h"
/// <summary>Draws camera velocity and material motion vectors without running motion blur.</summary>
class FLAXENGINE_API MotionVectorsRenderer : public RendererPassBase
{
    AssetReference<Shader> ShaderAsset;
    GPUPipelineState* CameraState = nullptr;
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* asset)
    {
        if (CameraState)
            CameraState->ReleaseGPU();
        invalidateResources();
    }
#endif
public:
    String ToString() const override
    {
        return TEXT("Motion Vectors");
    }
    bool Init() override;
    void Dispose() override;
    bool Render(RenderContext& context, bool cameraMotion = true);

protected:
    bool setupResources() override;
};
