// Copyright (c) Wojciech Figat. All rights reserved.
#include "../GBufferDebugStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "Engine/Content/Content.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Graphics.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Renderer/Config.h"
#include "Engine/Serialization/JsonTools.h"
#include <cmath>
namespace
{
    GPU_CB_STRUCT(DebugViewData {
        ShaderGBufferData GBuffer;
        Float4 UVScaleBias;
        int32 Mode;
        float DepthRange;
        float MotionScale;
        int32 EncodeColor;
    });
}
GBufferDebugStage::GBufferDebugStage(const SpawnParams& params) : RenderPipelineStage(params) {}
GBufferDebugStage::~GBufferDebugStage()
{
#if COMPILE_WITH_DEV_ENV
    if (ShaderAsset) ShaderAsset->Reloading.Unbind<GBufferDebugStage, &GBufferDebugStage::OnShaderReloading>(this);
#endif
    SAFE_DELETE_GPU_RESOURCE(State);
    for (auto& view : Views) if (view.Color) RenderTargetPool::Release(view.Color);
}
#if COMPILE_WITH_DEV_ENV
void GBufferDebugStage::OnShaderReloading(Asset*) { if (State) State->ReleaseGPU(); }
#endif
void GBufferDebugStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get());
    if (json.HasParseError() || !json.IsObject()) return;
    Mode = static_cast<GBufferDebugMode>(JsonTools::GetInt(json, "Mode", static_cast<int32>(Mode)));
    DepthRange = JsonTools::GetFloat(json, "DepthRange", DepthRange);
    MotionScale = JsonTools::GetFloat(json, "MotionScale", MotionScale);
}
void GBufferDebugStage::Init()
{
    AddInput(TEXT("Depth Range"),RenderGraphResourceType::Float,TEXT("Debug.DepthRange"));
    AddInput(TEXT("Motion Scale"),RenderGraphResourceType::Float,TEXT("Debug.MotionScale"));
    AddInput(TEXT("Mode"),RenderGraphResourceType::Integer,TEXT("Debug.Mode"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("GBuffer.Viewpoint"));
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Color"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Debug.Color"));
}
void GBufferDebugStage::OnBeginFrame(RenderPipeline*) { for (auto& view : Views) view.Valid = false; }
StageResult GBufferDebugStage::Render(RenderPipeline* pipeline)
{
    const float depthRange=(float)GetInputValue(pipeline,TEXT("Depth Range"),Variant(DepthRange));
    const float motionScale=(float)GetInputValue(pipeline,TEXT("Motion Scale"),Variant(MotionScale));
    const auto mode=(GBufferDebugMode)(int32)GetInputValue(pipeline,TEXT("Mode"),Variant((int32)Mode));
    const int32 index = pipeline ? pipeline->ActiveViewpointIndex : -1;
    if (index < 0 || !std::isfinite(depthRange) || depthRange <= 0 || !std::isfinite(motionScale) || motionScale < 0 ||
        static_cast<uint32>(mode) > static_cast<uint32>(GBufferDebugMode::MotionVectors)) return StageResult::Failed;
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    if (!buffers || !viewpoint || (mode == GBufferDebugMode::Emissive && !input)) return StageResult::Failed;
    if (!ShaderAsset)
    {
        ShaderAsset = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/RendererV2/DebugView"));
        if (!ShaderAsset) return StageResult::Failed;
#if COMPILE_WITH_DEV_ENV
        ShaderAsset->Reloading.Bind<GBufferDebugStage, &GBufferDebugStage::OnShaderReloading>(this);
#endif
    }
    if (!ShaderAsset->IsLoaded()) return StageResult::Skipped;
    auto* shader = ShaderAsset->GPU;
    auto* cb = shader ? shader->GetCB(0) : nullptr;
    if (!cb || cb->GetSize() != sizeof(DebugViewData)) return StageResult::Failed;
    if (!State) State = GPUDevice::Instance->CreatePipelineState();
    if (!State->IsValid())
    {
        auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
        description.PS = shader->GetPS("PS_DebugView");
        if (!description.PS || State->Init(description)) return StageResult::Failed;
    }
    if (index >= Views.Count()) Views.Resize(index + 1);
    auto& state = Views[index]; state.Valid = false;
    if (!state.Color || state.Color->Width() != buffers->GetWidth() || state.Color->Height() != buffers->GetHeight())
    {
        if (state.Color) RenderTargetPool::Release(state.Color);
        state.Color = RenderTargetPool::Get(GPUTextureDescription::New2D(buffers->GetWidth(), buffers->GetHeight(), PixelFormat::R8G8B8A8_UNorm));
    }
    if (!state.Color || !state.Color->IsAllocated()) return StageResult::Failed;
    RenderContext context;
    if (!PrepareWorldView(pipeline, viewpoint, buffers, nullptr, context)) return StageResult::Failed;
    DebugViewData data = {};
    data.GBuffer.ViewInfo = context.View.ViewInfo;
    data.GBuffer.ScreenSize = context.View.ScreenSize;
    data.GBuffer.ViewPos = context.View.Position;
    data.GBuffer.ViewFar = context.View.Far;
    Matrix::Transpose(context.View.IV, data.GBuffer.InvViewMatrix);
    Matrix::Transpose(context.View.IP, data.GBuffer.InvProjectionMatrix);
    RenderList::ReturnToPool(context.List);
    const auto& vp = viewpoint->Viewport;
    data.UVScaleBias = Float4(vp.Width / buffers->GetWidth(), vp.Height / buffers->GetHeight(), vp.X / buffers->GetWidth(), vp.Y / buffers->GetHeight());
    data.Mode = static_cast<int32>(mode); data.DepthRange = depthRange; data.MotionScale = motionScale;
    data.EncodeColor = !Graphics::GammaColorSpace;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->ResetRenderTarget(); gpu->ResetSR();
    gpu->SetViewportAndScissors(vp);
    gpu->Clear(state.Color->View(), Color(0, 0, 0, 1));
    gpu->SetRenderTarget(state.Color->View());
    gpu->UpdateCB(cb, &data); gpu->BindCB(0, cb);
    gpu->BindSR(0, buffers->GBuffer0); gpu->BindSR(1, buffers->GBuffer1); gpu->BindSR(2, buffers->GBuffer2);
    gpu->BindSR(3, buffers->DepthBuffer); gpu->BindSR(4, buffers->GBuffer3);
    gpu->BindSR(5, buffers->MotionVectors && buffers->MotionVectors->IsAllocated() ? buffers->MotionVectors : GPUDevice::Instance->GetDefaultBlackTexture());
    gpu->BindSR(6, input ? input : GPUDevice::Instance->GetDefaultBlackTexture());
    gpu->SetState(State); gpu->DrawFullscreenTriangle();
    gpu->ResetRenderTarget(); gpu->ResetSR(); state.Valid = true;
    return StageResult::Completed;
}
GPUResource* GBufferDebugStage::GetOutputGPUResource(const String& name, int32 index) const
{
    return name == TEXT("Color") && index >= 0 && index < Views.Count() && Views[index].Valid ? Views[index].Color : nullptr;
}
