// Copyright (c) Wojciech Figat. All rights reserved.
#include "../GeometryOcclusionStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineGeometrySubmission.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUPass.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Serialization/JsonTools.h"
#include <cmath>
struct GeometryOcclusionView
{
    ScriptingObjectReference<SceneRenderTask> Task;
    Guid TaskID;
    int32 ViewIndex;
    RenderBuffers* Buffers = nullptr;
    RenderPipelineViewpoint Viewpoint;
    RenderPipelineGeometryVisibility Visibility;
    Matrix PreviousProjection;
    Matrix PreviousVP;
    Vector3 PreviousOrigin;
    Float4 PreviousJitter = Float4::Zero;
    int32 JitterIndex = 0;
    uint64 LastFrame = 0;
    bool HasHistory = false;
    bool WasTemporal = false;
    bool Valid = false;
    void ReleaseQueries()
    {
        for (const auto& entry : Visibility.Queries) GPUDevice::Instance->DiscardQuery(entry.Value);
        Visibility.Queries.Clear(); Visibility.Resolved.Clear();
    }
    ~GeometryOcclusionView() { ReleaseQueries(); if (Buffers) Buffers->DeleteObjectNow(); }
};
GeometryOcclusionStage::GeometryOcclusionStage(const SpawnParams& params) : RenderPipelineStage(params) {}
GeometryOcclusionStage::~GeometryOcclusionStage() { for (auto* view : Storage) Delete(view); }
void GeometryOcclusionStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document document;
    document.Parse(StringAnsi(settings).Get());
    if (!document.HasParseError() && document.IsObject())
        CullGeometry = JsonTools::GetBool(document, "CullGeometry", CullGeometry);
}
void GeometryOcclusionStage::OnBeginFrame(RenderPipeline*)
{
    Views.Clear();
    for (int i = Storage.Count() - 1; i >= 0; i--)
        if (Storage[i]->TaskID.IsValid() && !Storage[i]->Task) { Delete(Storage[i]); Storage.RemoveAt(i); }
        else { Storage[i]->ReleaseQueries(); Storage[i]->Valid = false; }
}
void GeometryOcclusionStage::Init()
{
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("View.SortedObjects"), TEXT("WarpedDataProxy"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddInput(TEXT("Temporal AA"), RenderGraphResourceType::Boolean, TEXT("View.TemporalAA"));
    AddInput(TEXT("Generate Motion Vectors"), RenderGraphResourceType::Boolean, TEXT("View.MotionVectorsEnabled"));
    AddOutput(TEXT("Visibility"), RenderGraphResourceType::GeometryVisibility, TEXT("Geometry.Visibility"));
    AddOutput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("Geometry.PreparedViewpoint"));
    AddOutput(TEXT("Depth"), RenderGraphResourceType::RenderTarget, TEXT("Geometry.OcclusionDepth"));
}
StageResult GeometryOcclusionStage::Render(RenderPipeline* pipeline)
{
    TestedObjects = UntrustedObjects = 0;
    const auto* input = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    const auto* origin = input ? dynamic_cast<const RPFlaxTransform*>(input->Origin) : nullptr;
    const int index = pipeline ? pipeline->ActiveViewpointIndex : -1;
    if (!origin || index < 0 || input->RasterPrepared) return StageResult::Failed;
    const auto& viewport = input->Viewport;
    if (!std::isfinite(viewport.X) || !std::isfinite(viewport.Y) || !std::isfinite(viewport.Width) || !std::isfinite(viewport.Height) || viewport.X < 0 || viewport.Y < 0 || viewport.Width <= 0 || viewport.Height <= 0 || viewport.X + viewport.Width > GPUDevice::Instance->Limits.MaximumTexture2DSize || viewport.Y + viewport.Height > GPUDevice::Instance->Limits.MaximumTexture2DSize) return StageResult::Failed;
    const int width = (int)std::ceil(input->Viewport.X + input->Viewport.Width);
    const int height = (int)std::ceil(input->Viewport.Y + input->Viewport.Height);
    if (width <= 0 || height <= 0 || width > GPUDevice::Instance->Limits.MaximumTexture2DSize || height > GPUDevice::Instance->Limits.MaximumTexture2DSize) return StageResult::Failed;
    const Guid taskID = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->GetID() : Guid::Empty;
    GeometryOcclusionView* selected = nullptr;
    for (auto* frame : Storage) if (frame->TaskID == taskID && frame->ViewIndex == index) { selected = frame; break; }
    if (!selected)
    {
        selected = New<GeometryOcclusionView>(); selected->Task = pipeline->ActiveRenderTask; selected->TaskID = taskID; selected->ViewIndex = index;
        selected->Buffers = ScriptingObject::NewObject<RenderBuffers>(); Storage.Add(selected);
    }
    if (index >= Views.Count()) Views.Resize(index + 1);
    Views[index] = selected; auto& state = *selected;
    const bool resized = state.Buffers->GetWidth() != width || state.Buffers->GetHeight() != height;
    if (state.Buffers->Init(width, height)) return StageResult::Failed;
    if (resized)
    {
        // Only depth is consumed here; avoid retaining a second full GBuffer per view.
        state.Buffers->GBuffer0->ReleaseGPU(); state.Buffers->GBuffer1->ReleaseGPU();
        state.Buffers->GBuffer2->ReleaseGPU(); state.Buffers->GBuffer3->ReleaseGPU();
    }
    RenderContext context;
    const auto* settings = GetInputViewSettings(pipeline, TEXT("Settings"));
    if (!PrepareWorldView(pipeline, input, state.Buffers, settings, context)) return StageResult::Failed;
    struct ListScope { RenderList* List; ~ListScope() { RenderList::ReturnToPool(List); } } scope{context.List};
    auto& view = context.View;
    const bool temporal = (bool)GetInputValue(pipeline, TEXT("Temporal AA"), Variant(true)) && settings && settings->Settings.AntiAliasing.Mode == AntialiasingMode::TemporalAntialiasing && EnumHasAnyFlags(view.Flags, ViewFlags::AntiAliasing) && !view.IsOfflinePass && !view.IsSingleFrame;
    const bool motion = temporal || (settings && settings->Settings.MotionBlur.Enabled && settings->Settings.MotionBlur.Scale > 0 &&
        EnumHasAnyFlags(view.Flags, ViewFlags::MotionBlur) && !view.IsSingleFrame) ||
        (bool)GetInputValue(pipeline, TEXT("Generate Motion Vectors"), Variant(false));
    const bool reset = !state.HasHistory || resized || state.WasTemporal != temporal || state.LastFrame + 1 < Engine::FrameCount || state.PreviousProjection != input->Projection || (context.Task && context.Task->IsCameraCut);
    view.TaaFrameIndex = state.JitterIndex; view.PrevViewProjection = reset ? view.ViewProjection() : state.PreviousVP; view.PrevOrigin = reset ? view.Origin : state.PreviousOrigin;
    view.TemporalAAJitter = reset ? Float4::Zero : state.PreviousJitter;
    context.List->Setup.UseTemporalAAJitter = temporal; context.List->Setup.UseMotionVectors = motion;
    view.Prepare(context);
    if (temporal && view.IsOrthographicProjection()) { view.Projection.Values[3][0] += view.TemporalAAJitter.X; view.Projection.Values[3][1] += view.TemporalAAJitter.Y; view.UpdateCachedData(); view.NonJitteredProjection = input->Projection; view.MainViewProjection = view.ViewProjection(); }
    if (reset) { view.PrevViewProjection = view.ViewProjection(); view.TemporalAAJitter.Z = view.TemporalAAJitter.X; view.TemporalAAJitter.W = view.TemporalAAJitter.Y; }
    state.Viewpoint = *input; state.Viewpoint.Projection = view.Projection; state.Viewpoint.NonJitteredProjection = input->Projection; state.Viewpoint.RasterPrepared = true;
    state.Viewpoint.PreviousViewProjection = view.PrevViewProjection; state.Viewpoint.PreviousOrigin = view.PrevOrigin; state.Viewpoint.TemporalJitter = view.TemporalAAJitter;
    state.Viewpoint.TemporalAA = temporal; state.Viewpoint.MotionVectors = motion; state.Viewpoint.ResetTemporalHistory = reset;
    Array<BoundingBox> boxes; Array<uint64> keys;
    view.Pass = DrawPass::GBuffer | DrawPass::Forward | DrawPass::Distortion;
    const auto objects = GetInputDataProxies(pipeline, TEXT("Objects"));
    // Unsupported backends stay visible without paying for another geometry submission.
    if (CullGeometry && GPUDevice::Instance->GetMainContext()->SetDrawPredicate(0))
    for (auto* proxy : objects)
    {
        auto* source = proxy ? proxy->GetSourceProxy() : nullptr;
        auto* mesh = dynamic_cast<IRenderPipelineMeshDataProxy*>(source);
        auto* geometry = dynamic_cast<IRenderPipelineGeometryDataProxy*>(source);
        if (!mesh && !geometry) continue;
        const int first = context.List->DrawCalls.Count(), batchFirst = context.List->BatchedDrawCalls.Count();
        RenderPipelineGeometrySubmission::Submit(*pipeline, *proxy, context);
        bool trusted = source->GetTypeID() != TEXT("ParticleEffect");
        const auto check = [&](const DrawCall& draw) {
            const auto& info = draw.Material->GetInfo();
            if (EnumHasAnyFlags(info.UsageFlags, MaterialUsageFlags::UsePositionOffset | MaterialUsageFlags::UseDisplacement) || EnumHasAnyFlags(info.FeaturesFlags, MaterialFeaturesFlags::DisableDepthTest)) trusted = false;
        };
        if (mesh)
            for (int section = 0; section < mesh->GetMeshCount(); section++)
                if (auto* material = mesh->GetMaterial(section))
                {
                    const auto& info = material->GetInfo();
                    if (EnumHasAnyFlags(info.UsageFlags, MaterialUsageFlags::UsePositionOffset | MaterialUsageFlags::UseDisplacement) || EnumHasAnyFlags(info.FeaturesFlags, MaterialFeaturesFlags::DisableDepthTest)) trusted = false;
                }
        for (int i = first; i < context.List->DrawCalls.Count(); i++) check(context.List->DrawCalls[i]);
        for (int i = batchFirst; i < context.List->BatchedDrawCalls.Count(); i++) check(context.List->BatchedDrawCalls[i].DrawCall);
        const uint64 key = RenderPipelineGeometryVisibility::Key(*proxy);
        auto* bounds = source->GetWorldBounds();
        auto* relative = bounds ? bounds->RelativeTo(*origin) : nullptr;
        BoundingBox box;
        trusted &= key && relative && !relative->IsEmpty() && relative->TryGetBoundingBox(box);
        if (relative) Delete(relative);
        if (!trusted || box.Minimum.IsNanOrInfinity() || box.Maximum.IsNanOrInfinity() || box.Minimum.X >= box.Maximum.X || box.Minimum.Y >= box.Maximum.Y || box.Minimum.Z >= box.Maximum.Z) { UntrustedObjects++; continue; }
        const Float3 center(box.GetCenter());
        Float3 extent(box.GetSize() * 0.505);
        if (center.IsNanOrInfinity() || extent.IsNanOrInfinity()) { UntrustedObjects++; continue; }
        // Expand by a screen pixel as well as world-space slack, so subpixel boxes
        // do not disappear between raster samples when a camera turns.
        const float pixelScale = Math::Max(2.0f / (Math::Abs(view.Projection.Values[0][0]) * viewport.Width), 2.0f / (Math::Abs(view.Projection.Values[1][1]) * viewport.Height));
        const float distance = view.IsOrthographicProjection() ? 1.0f : Float3::Distance(center, view.Position) + extent.Length();
        const float padding = pixelScale * distance;
        if (!std::isfinite(padding)) { UntrustedObjects++; continue; }
        extent += Float3(padding);
        const auto nearPlane = view.CullingFrustum.GetNear();
        const float nearExtent = Math::Abs(nearPlane.Normal.X) * extent.X + Math::Abs(nearPlane.Normal.Y) * extent.Y + Math::Abs(nearPlane.Normal.Z) * extent.Z;
        if (box.Contains(Vector3(view.Position)) != ContainmentType::Disjoint || Math::Abs(Float3::Dot(nearPlane.Normal, center) + nearPlane.D) <= nearExtent) continue;
        boxes.Add(BoundingBox(Vector3(center - extent - Float3(0.1f)), Vector3(center + extent + Float3(0.1f)))); keys.Add(key);
    }
    // Collect the camera-visible opaque set, independently of shadow-casting flags.
    // Forward draws are retained only to classify their bounds/materials; they never occlude.
    auto& depth = context.List->DrawCallsLists[(int)DrawCallsListType::Depth];
    depth.Indices.Clear(); depth.PreBatchedDrawCalls.Clear();
    const auto occluder = [](const DrawCall& draw) {
        const auto& info = draw.Material->GetInfo();
        return info.BlendMode == MaterialBlendMode::Opaque && EnumHasAnyFlags(draw.Material->GetDrawModes(), DrawPass::Depth) && EnumHasNoneFlags(info.FeaturesFlags, MaterialFeaturesFlags::DisableDepthWrite | MaterialFeaturesFlags::DisableDepthTest);
    };
    for (auto type : {DrawCallsListType::GBuffer, DrawCallsListType::GBufferNoDecals})
    {
        const auto& list = context.List->DrawCallsLists[(int)type];
        for (int i = 0; i < list.Indices.Count(); i++) if (occluder(context.List->DrawCalls[list.Indices[i]])) depth.Indices.Add(list.Indices[i]);
        for (int i = 0; i < list.PreBatchedDrawCalls.Count(); i++) if (occluder(context.List->BatchedDrawCalls[list.PreBatchedDrawCalls[i]].DrawCall)) depth.PreBatchedDrawCalls.Add(list.PreBatchedDrawCalls[i]);
    }
    if (CullGeometry)
    {
        view.Pass = DrawPass::Depth;
        context.List->SortDrawCalls(context, false, DrawCallsListType::Depth, DrawPass::Depth);
        auto* gpu = GPUDevice::Instance->GetMainContext(); gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->SetViewportAndScissors(input->Viewport); gpu->ClearDepth(state.Buffers->DepthBuffer->View());
        { GPUDrawPass pass(gpu, state.Buffers->DepthBuffer->View(), Span<GPUTextureView*>()); context.List->ExecuteDrawCalls(context, DrawCallsListType::Depth); }
        Array<uint64> queries;
        if (Queries.Draw(state.Buffers->DepthBuffer, state.Viewpoint, boxes, queries))
            for (int i = 0; i < queries.Count(); i++) if (queries[i]) { state.Visibility.Queries.Add(keys[i], queries[i]); TestedObjects++; }
    }
    state.Visibility.Origin = view.Origin; state.Visibility.ViewProjection = view.ViewProjection();
    state.PreviousProjection = input->Projection; state.PreviousVP = view.ViewProjection(); state.PreviousOrigin = view.Origin; state.PreviousJitter = view.TemporalAAJitter; state.JitterIndex = view.TaaFrameIndex;
    state.LastFrame = Engine::FrameCount; state.HasHistory = true; state.WasTemporal = temporal; state.Valid = true;
    return StageResult::Completed;
}
const RenderPipelineGeometryVisibility* GeometryOcclusionStage::GetOutputGeometryVisibility(const String& name, int32 index) const { return name == TEXT("Visibility") && index >= 0 && index < Views.Count() && Views[index] && Views[index]->Valid ? &Views[index]->Visibility : nullptr; }
const RenderPipelineViewpoint* GeometryOcclusionStage::GetOutputViewpoint(const String& name, int32 index) const { return name == TEXT("Viewpoint") && index >= 0 && index < Views.Count() && Views[index] && Views[index]->Valid ? &Views[index]->Viewpoint : nullptr; }
GPUResource* GeometryOcclusionStage::GetOutputGPUResource(const String& name, int32 index) const { return CullGeometry && name == TEXT("Depth") && index >= 0 && index < Views.Count() && Views[index] && Views[index]->Valid ? Views[index]->Buffers->DepthBuffer : nullptr; }
