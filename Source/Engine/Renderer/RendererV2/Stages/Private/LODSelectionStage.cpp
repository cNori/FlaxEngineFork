// Copyright (c) Wojciech Figat. All rights reserved.
#include "../LODSelectionStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineGeometrySubmission.h"
#include "../../RendererTypes/RenderPipelineGeometryVisibility.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Serialization/JsonTools.h"

LODSelectionStage::LODSelectionStage(const SpawnParams& params) : RenderPipelineStage(params) {}
LODSelectionStage::~LODSelectionStage()
{
    for (auto* state : Storage)
    {
        if (state->Commands.Context.List) RenderList::ReturnToPool(state->Commands.Context.List);
        Delete(state);
    }
}
void LODSelectionStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get());
    if (!json.HasParseError() && json.IsObject()) Forward = JsonTools::GetBool(json, "Forward", Forward);
}
void LODSelectionStage::Init()
{
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("View.SortedObjects"), TEXT("WarpedDataProxy"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("GBuffer.Viewpoint"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddInput(TEXT("Geometry Visibility"), RenderGraphResourceType::GeometryVisibility, TEXT("Geometry.Visibility"));
    AddOutput(TEXT("Selected Geometry"), RenderGraphResourceType::SelectedGeometry, TEXT("Geometry.Selected"));
}
void LODSelectionStage::OnBeginFrame(RenderPipeline*)
{
    Views.Clear();
    for (int32 i = Storage.Count() - 1; i >= 0; i--)
    {
        auto* state = Storage[i];
        if (state->Commands.Context.List) RenderList::ReturnToPool(state->Commands.Context.List);
        state->Commands.Context.List = nullptr;
        if (state->TaskID != Guid::Empty && !state->Task)
        {
            Delete(state);
            Storage.RemoveAt(i);
        }
    }
}
StageResult LODSelectionStage::Render(RenderPipeline* pipeline)
{
    const int32 index = pipeline ? pipeline->ActiveViewpointIndex : -1;
    const auto* view = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    if (index < 0 || !view || !buffers) return StageResult::Failed;
    while (index >= Views.Count()) Views.Add(nullptr);
    const Guid task = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->GetID() : Guid::Empty;
    ViewState* state = nullptr;
    for (auto* entry : Storage) if (entry->TaskID == task && entry->ViewIndex == index) { state = entry; break; }
    if (!state)
    {
        state = New<ViewState>(); state->TaskID = task; state->Task = pipeline->ActiveRenderTask; state->ViewIndex = index;
        Storage.Add(state);
    }
    auto& commands = state->Commands;
    if (commands.Context.List) RenderList::ReturnToPool(commands.Context.List);
    commands.Context = RenderContext();
    commands.Forward = Forward; commands.Batched = false; commands.Submitted = commands.Skipped = 0;
    auto& context = commands.Context;
    if (!PrepareWorldView(pipeline, view, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context)) return StageResult::Failed;
    context.List->Setup.UseMotionVectors = view->MotionVectors;
    context.View.Pass = Forward ? DrawPass::Forward | DrawPass::Distortion :
        (view->MotionVectors ? DrawPass::GBuffer | DrawPass::MotionVectors : DrawPass::GBuffer);
    const auto* visibility = GetInputGeometryVisibility(pipeline, TEXT("Geometry Visibility"));
    if (visibility && (visibility->Origin != context.View.Origin || visibility->ViewProjection != context.View.ViewProjection())) visibility = nullptr;
    const bool reset = view->ResetTemporalHistory || state->LastFrame + 1 < Engine::FrameCount;
    Dictionary<uint64, Matrix> current;
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Objects")))
    {
        if (!proxy) continue;
        if (visibility && dynamic_cast<IRenderPipelineMeshDataProxy*>(proxy->GetSourceProxy()) && visibility->IsKnownOccluded(*proxy)) continue;
        context.DrawVisibilityQuery = visibility ? visibility->GetDrawQuery(*proxy) : 0;
        const auto id = proxy->GetRenderTransformID();
        const uint64 key = ((uint64)id.Generation << 32) | id.Index;
        Matrix world;
        if (!Forward && view->MotionVectors && RenderPipelineGeometrySubmission::TracksTransform(*proxy) &&
            RenderPipelineGeometrySubmission::GetWorld(*pipeline, *proxy, world)) current.Add(key, world);
        // Actor submission selects its resident/forced LOD here, retaining deformation, lightmaps and per-instance data.
        const int count = RenderPipelineGeometrySubmission::Submit(*pipeline, *proxy, context,
            !Forward && view->MotionVectors && !reset ? state->PreviousObjects.TryGet(key) : nullptr);
        commands.Submitted += count;
        commands.Skipped += count == 0;
    }
    context.DrawVisibilityQuery = 0;
    state->PreviousObjects = MoveTemp(current); state->LastFrame = Engine::FrameCount;
    Views[index] = state;
    return StageResult::Completed;
}
RenderPipelineDrawCommands* LODSelectionStage::GetOutputDrawCommands(const String& name, int32 view) const
{
    return name == TEXT("Selected Geometry") && view >= 0 && view < Views.Count() && Views[view] ? &Views[view]->Commands : nullptr;
}
