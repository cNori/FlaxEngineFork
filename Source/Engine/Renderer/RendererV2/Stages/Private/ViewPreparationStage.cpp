// Copyright (c) Wojciech Figat. All rights reserved.

#include "../ViewPreparationStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineWorldResources.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Renderer/RenderList.h"
#include <cmath>
#include "Engine/Serialization/JsonTools.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Graphics/Graphics.h"

ViewPreparationStage::ViewPreparationStage(const SpawnParams& params) : RenderPipelineStage(params) {}

ViewPreparationStage::~ViewPreparationStage()
{
    for (auto* view : ViewStorage)
        ReleaseView(view);
}

void ViewPreparationStage::ReleaseView(ViewState* view)
{
    if (view->Buffers)
        view->Buffers->DeleteObjectNow();
    if (view->Color)
        RenderTargetPool::Release(view->Color);
    Delete(view);
}

void ViewPreparationStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get());
    if (json.HasParseError() || !json.IsObject()) return;
    UseTemporalAA = JsonTools::GetBool(json, "UseTemporalAA", UseTemporalAA);
    GenerateMotionVectors = JsonTools::GetBool(json, "GenerateMotionVectors", GenerateMotionVectors);
}
void ViewPreparationStage::Init()
{
    AddInput(TEXT("Temporal AA"),RenderGraphResourceType::Boolean,TEXT("View.TemporalAA"));
    AddInput(TEXT("Generate Motion Vectors"),RenderGraphResourceType::Boolean,TEXT("View.MotionVectorsEnabled"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("GBuffer.Settings"));
    AddOutput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("GBuffer.Viewpoint"));
    AddOutput(TEXT("Motion Vectors"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.MotionVectors"));
    AddOutput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Color"));
    AddOutput(TEXT("Depth"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Depth"));
    AddOutput(TEXT("GBuffer 0"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Albedo"));
    AddOutput(TEXT("GBuffer 1"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Normals"));
    AddOutput(TEXT("GBuffer 2"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Material"));
    AddOutput(TEXT("GBuffer 3"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Custom"));
}

void ViewPreparationStage::OnBeginFrame(RenderPipeline* pipeline)
{
    Views.Clear();
    for (int i = ViewStorage.Count() - 1; i >= 0; i--)
        if (ViewStorage[i]->TaskID != Guid::Empty && !ViewStorage[i]->Task)
        {
            ReleaseView(ViewStorage[i]);
            ViewStorage.RemoveAt(i);
        }
}

StageResult ViewPreparationStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline)
        return StageResult::Failed;

    const int32 index = pipeline->ActiveViewpointIndex;
    if (index >= 0 && index < Views.Count())
        if (Views[index])
            Views[index]->Valid = false;

    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    const auto* origin = viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    if (!viewpoint || !origin || !GPUDevice::Instance || index < 0)
        return StageResult::Failed;

    const auto& viewport = viewpoint->Viewport;
    const double width = static_cast<double>(viewport.X) + viewport.Width;
    const double height = static_cast<double>(viewport.Y) + viewport.Height;
    const auto maxSize = GPUDevice::Instance->Limits.MaximumTexture2DSize;
    if (!std::isfinite(viewport.X) || !std::isfinite(viewport.Y) || viewport.X < 0 || viewport.Y < 0 || !std::isfinite(viewport.Width) ||
        !std::isfinite(viewport.Height) || viewport.Width <= 0 || viewport.Height <= 0 || !std::isfinite(width) || !std::isfinite(height) ||
        width > maxSize || height > maxSize)
        return StageResult::Failed;
    const int32 targetWidth = static_cast<int32>(std::ceil(width));
    const int32 targetHeight = static_cast<int32>(std::ceil(height));

    while (index >= Views.Count())
        Views.Add(nullptr);
    const Guid taskID = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->GetID() : Guid::Empty;
    ViewState* selected = nullptr;
    for (auto* view : ViewStorage)
        if (view->TaskID == taskID && view->ViewIndex == index)
        {
            selected = view;
            break;
        }
    if (!selected)
    {
        selected = New<ViewState>();
        selected->Task = pipeline->ActiveRenderTask;
        selected->TaskID = taskID;
        selected->ViewIndex = index;
        ViewStorage.Add(selected);
    }
    Views[index] = selected;
    auto& state = *selected;
    const bool resized = !state.Color || state.Color->Width() != targetWidth || state.Color->Height() != targetHeight;
    if (!state.Color || state.Color->Width() != targetWidth || state.Color->Height() != targetHeight)
    {
        if (state.Color)
            RenderTargetPool::Release(state.Color);
        const auto description = GPUTextureDescription::New2D(targetWidth, targetHeight, PixelFormat::R16G16B16A16_Float);
        state.Color = RenderTargetPool::Get(description);
    }
    auto* color = state.Color;
    if (!color || !color->IsAllocated())
        return StageResult::Failed;
    if (!state.Buffers)
        state.Buffers = ScriptingObject::NewObject<RenderBuffers>();
    if (state.Buffers->Init(color->Width(), color->Height()))
        return StageResult::Failed;

    RenderContext renderContext;
    renderContext.Buffers = state.Buffers;
    renderContext.Task = pipeline->ActiveRenderTask;
    renderContext.List = RenderList::GetFromPool();
    auto& view = renderContext.View;
    view.SetUp(viewpoint->View, viewpoint->Projection);
    view.Origin = origin->Value.Translation;
    view.Position = view.IV.GetTranslation();
    view.WorldPosition = view.Origin + Vector3(view.Position);
    if (pipeline->ActiveRenderTask)
    {
        view.Flags = pipeline->ActiveRenderTask->View.Flags;
        view.IsOfflinePass = pipeline->ActiveRenderTask->View.IsOfflinePass;
        view.IsSingleFrame = pipeline->ActiveRenderTask->View.IsSingleFrame;
        view.RenderLayersMask = pipeline->ActiveRenderTask->View.RenderLayersMask;
    }
    view.Direction = view.IV.GetForward();
    const BoundingFrustum projectionFrustum(viewpoint->Projection);
    view.Near = Math::Abs(projectionFrustum.GetNear().D);
    view.Far = Math::Abs(projectionFrustum.GetFar().D);
    view.Pass = DrawPass::GBuffer;
    const auto* settings = GetInputViewSettings(pipeline, TEXT("Settings"));
    if (settings)
        renderContext.List->Settings = settings->Settings;
    const Matrix baseProjection = viewpoint->RasterPrepared ? viewpoint->NonJitteredProjection : viewpoint->Projection;
    const bool temporal = viewpoint->RasterPrepared ? viewpoint->TemporalAA : (bool)GetInputValue(pipeline,TEXT("Temporal AA"),Variant(UseTemporalAA)) && settings && settings->Settings.AntiAliasing.Mode == AntialiasingMode::TemporalAntialiasing &&
                          EnumHasAnyFlags(view.Flags, ViewFlags::AntiAliasing) && !view.IsOfflinePass && !view.IsSingleFrame;
    const bool reflectionMotion = settings && settings->Settings.ScreenSpaceReflections.Intensity > ZeroTolerance &&
        settings->Settings.ScreenSpaceReflections.TemporalEffect && EnumHasAllFlags(view.Flags, ViewFlags::SSR | ViewFlags::Reflections) &&
        !view.IsOfflinePass && !view.IsSingleFrame && !view.IsOrthographicProjection();
    const bool motionVectors = temporal || reflectionMotion || (settings && settings->Settings.MotionBlur.Enabled && settings->Settings.MotionBlur.Scale > 0 &&
        EnumHasAnyFlags(view.Flags, ViewFlags::MotionBlur) && !view.IsSingleFrame) ||
        (bool)GetInputValue(pipeline,TEXT("Generate Motion Vectors"),Variant(GenerateMotionVectors));
    const bool reset = !state.HistoryValid || resized || !state.HadMotionVectors || state.WasTemporal != temporal || state.LastFrame + 1 < Engine::FrameCount ||
                       state.PreviousProjection != baseProjection || (renderContext.Task && renderContext.Task->IsCameraCut);
    view.TaaFrameIndex = state.JitterIndex;
    view.PrevViewProjection = reset ? view.ViewProjection() : state.PreviousVP;
    view.PrevOrigin = reset ? view.Origin : state.PreviousOrigin;
    view.TemporalAAJitter = reset ? Float4::Zero : state.PreviousJitter;
    renderContext.List->Setup.UseTemporalAAJitter = temporal && !viewpoint->RasterPrepared;
    renderContext.List->Setup.UseMotionVectors = motionVectors;
    view.Prepare(renderContext);
    // RenderView's stock jitter does not shift orthographic matrices.
    if (temporal && !viewpoint->RasterPrepared && view.IsOrthographicProjection())
    {
        view.Projection.Values[3][0] += view.TemporalAAJitter.X;
        view.Projection.Values[3][1] += view.TemporalAAJitter.Y;
        view.UpdateCachedData();
        view.NonJitteredProjection = viewpoint->Projection;
        view.MainViewProjection = view.ViewProjection();
    }
    if (viewpoint->RasterPrepared)
    {
        view.TemporalAAJitter = viewpoint->TemporalJitter;
        view.NonJitteredProjection = baseProjection;
        view.PrevViewProjection = viewpoint->PreviousViewProjection;
        view.PrevOrigin = viewpoint->PreviousOrigin;
    }
    if (reset)
    {
        view.PrevViewProjection = view.ViewProjection();
        view.TemporalAAJitter.Z = view.TemporalAAJitter.X;
        view.TemporalAAJitter.W = view.TemporalAAJitter.Y;
    }
    state.PreparedView = *viewpoint;
    state.PreparedView.Projection = view.Projection;
    state.PreparedView.PreviousViewProjection = view.PrevViewProjection;
    state.PreparedView.PreviousOrigin = view.PrevOrigin;
    state.PreparedView.TemporalJitter = view.TemporalAAJitter;
    state.PreparedView.TemporalAA = temporal;
    state.PreparedView.MotionVectors = motionVectors;
    state.PreparedView.ResetTemporalHistory = reset;
    state.PreparedView.RasterPrepared = true;
    RenderList::ReturnToPool(renderContext.List);
    state.PreviousVP = view.ViewProjection();
    state.PreviousProjection = baseProjection;
    state.PreviousOrigin = view.Origin;
    state.PreviousJitter = view.TemporalAAJitter;
    state.JitterIndex = view.TaaFrameIndex;
    state.WasTemporal = temporal;
    state.HadMotionVectors = motionVectors;
    state.HistoryValid = true;
    state.LastFrame = Engine::FrameCount;
    state.Valid = true;
    return StageResult::Completed;
}

GPUResource* ViewPreparationStage::GetOutputGPUResource(const String& name, int32 viewpointIndex) const
{
    if (viewpointIndex < 0 || viewpointIndex >= Views.Count() || !Views[viewpointIndex] || !Views[viewpointIndex]->Valid)
        return nullptr;
    const auto& view = *Views[viewpointIndex];
    if (name == TEXT("Color"))
        return view.Color;
    if (name == TEXT("Motion Vectors"))
        return view.Buffers->MotionVectors;
    if (name == TEXT("Depth"))
        return view.Buffers->DepthBuffer;
    if (name == TEXT("GBuffer 0"))
        return view.Buffers->GBuffer0;
    if (name == TEXT("GBuffer 1"))
        return view.Buffers->GBuffer1;
    if (name == TEXT("GBuffer 2"))
        return view.Buffers->GBuffer2;
    if (name == TEXT("GBuffer 3"))
        return view.Buffers->GBuffer3;
    return nullptr;
}

RenderBuffers* ViewPreparationStage::GetOutputRenderBuffers(const String& name, int32 viewpointIndex) const
{
    return name == TEXT("GBuffer") && viewpointIndex >= 0 && viewpointIndex < Views.Count() && Views[viewpointIndex] &&
                   Views[viewpointIndex]->Valid
               ? Views[viewpointIndex]->Buffers
               : nullptr;
}

const RenderPipelineViewpoint* ViewPreparationStage::GetOutputViewpoint(const String& name, int32 index) const
{
    return name == TEXT("Viewpoint") && index >= 0 && index < Views.Count() && Views[index] && Views[index]->Valid
               ? &Views[index]->PreparedView
               : nullptr;
}
