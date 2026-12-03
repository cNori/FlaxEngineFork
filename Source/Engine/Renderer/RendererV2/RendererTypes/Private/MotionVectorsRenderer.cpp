// Copyright (c) Wojciech Figat. All rights reserved.
#include "../MotionVectorsRenderer.h"
#include "Engine/Content/Content.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Renderer/GBufferPass.h"
GPU_CB_STRUCT(Data {
    ShaderGBufferData GBuffer;
    Matrix CurrentVP;
    Matrix PreviousVP;
    Float4 TemporalAAJitter;

    float VelocityScale;
    float Dummy0;
    int32 MaxBlurSamples;
    uint32 VariableTileLoopCount;

    Float2 Input0SizeInv;
    Float2 Input2SizeInv;

    Float3 PrevWorldOriginOffset;
    float Dummy1;
});

bool MotionVectorsRenderer::Init()
{
#if !GPU_ENABLE_PRELOADING_RESOURCES
    _lazyInit = false;
#endif
    CameraState = GPUDevice::Instance->CreatePipelineState();
    ShaderAsset = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/PostFX/MotionBlur"));
    if (!ShaderAsset)
        return true;
    BIND_SHADER_RELOADING(ShaderAsset, MotionVectorsRenderer, OnShaderReloading);
    return false;
}
void MotionVectorsRenderer::Dispose()
{
#if COMPILE_WITH_DEV_ENV
    if (ShaderAsset)
        ShaderAsset->Reloading.Unbind<MotionVectorsRenderer, &MotionVectorsRenderer::OnShaderReloading>(this);
#endif
    SAFE_DELETE_GPU_RESOURCE(CameraState);
    ShaderAsset = nullptr;
    RendererPassBase::Dispose();
}
bool MotionVectorsRenderer::setupResources()
{
    if (!ShaderAsset || !ShaderAsset->IsLoaded())
        return true;
    auto* shader = ShaderAsset->GPU;
    CHECK_INVALID_SHADER_PASS_CB_SIZE(shader, 0, Data);
    if (!CameraState->IsValid())
    {
        auto desc = GPUPipelineState::Description::DefaultFullscreenTriangle;
        desc.PS = shader->GetPS("PS_CameraMotionVectors");
        if (CameraState->Init(desc))
            return true;
    }
    return false;
}
bool MotionVectorsRenderer::Render(RenderContext& renderContext, bool cameraMotion)
{
    auto* texture = renderContext.Buffers->MotionVectors;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    if (!texture->IsAllocated() || texture->Width() != renderContext.Buffers->GetWidth() ||
        texture->Height() != renderContext.Buffers->GetHeight())
        if (texture->Init(GPUTextureDescription::New2D(renderContext.Buffers->GetWidth(), renderContext.Buffers->GetHeight(),
                                                       PixelFormat::R16G16_Float)))
            return true;
    Data data = {};
    GBufferPass::SetInputs(renderContext.View, data.GBuffer);
    Matrix::Transpose(renderContext.View.ViewProjection(), data.CurrentVP);
    Matrix::Transpose(renderContext.View.PrevViewProjection, data.PreviousVP);
    data.TemporalAAJitter = renderContext.View.TemporalAAJitter;
    data.PrevWorldOriginOffset = Float3(renderContext.View.Origin - renderContext.View.PrevOrigin);
    auto* cb = ShaderAsset->GPU->GetCB(0);
    gpu->UpdateCB(cb, &data);
    gpu->BindCB(0, cb);
    gpu->BindSR(0, renderContext.Buffers->DepthBuffer);
    if (cameraMotion)
    {
        gpu->SetRenderTarget(texture->View());
        gpu->SetState(CameraState);
        gpu->DrawFullscreenTriangle();
    }
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->SetRenderTarget(renderContext.Buffers->DepthBuffer->View(), texture->View());
    renderContext.View.Pass = DrawPass::MotionVectors;
    renderContext.List->ExecuteDrawCalls(renderContext, DrawCallsListType::MotionVectors);
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    return false;
}
