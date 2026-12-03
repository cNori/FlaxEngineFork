// Copyright (c) Wojciech Figat. All rights reserved.

#include "../WorldWarpStage.h"
#include "../../RenderPipeline.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/RenderTask.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"

namespace
{
    class WarpedDataProxy final : public IRenderPipelineDataProxy
    {
        IRenderPipelineDataProxy* Source;
        String TypeID;
        uint32 TableBase;
        IRenderPipelineWorldTransform* Transform;
        IRenderPipelineWorldBounds* Bounds;

    public:
        WarpedDataProxy(IRenderPipelineDataProxy* source, IRenderPipelineWorldTransform* transform, IRenderPipelineWorldBounds* bounds, uint32 tableBase)
            : Source(source)
            , TypeID(source->GetTypeID())
            , TableBase(tableBase)
            , Transform(transform)
            , Bounds(bounds)
        {
        }

        ~WarpedDataProxy() override
        {
            if (Transform)
                Delete(Transform);
            if (Bounds)
                Delete(Bounds);
        }

        RenderTransformID GetRenderTransformID() const override { return Source->GetRenderTransformID(); }
        uint32 GetTransformTableBase() const override { return TableBase; }
        IRenderPipelineDataProxy* GetSourceProxy() override { return Source->GetSourceProxy(); }
        IRenderPipelineWorldTransform* GetWorldTransform() override { return Transform; }
        IRenderPipelineWorldBounds* GetWorldBounds() override { return Bounds; }
        StringView GetTypeID() const override { return TypeID; }
    };
}

WorldWarpStage::WorldWarpStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

WorldWarpStage::~WorldWarpStage()
{
    if (TransformOwner)
        TransformOwner->Transforms.ReleaseStage(GetID());
    ClearResults();
}

void WorldWarpStage::Init()
{
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"), TEXT("DataProxy"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddOutput(TEXT("Transforms"), RenderGraphResourceType::Buffer, TEXT("View.Transforms"));
    AddOutput(TEXT("Warped Objects"), RenderGraphResourceType::DataProxies, TEXT("View.WarpedObjects"), TEXT("WarpedDataProxy"));
}

void WorldWarpStage::ClearResults()
{
    for (auto* proxy : WarpedProxies)
        Delete(proxy);
    WarpedProxies.Clear();
}

StageResult WorldWarpStage::Render(RenderPipeline* pipeline)
{
    ClearResults();
    if (!pipeline)
        return StageResult::Failed;

    const auto objects = GetInputDataProxies(pipeline, TEXT("Objects"));
    WarpedProxies.EnsureCapacity(objects.Count());
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!viewpoint)
        return StageResult::Failed;
    const auto* origin = viewpoint->Origin;
    for (auto* proxy : objects)
        if (auto* world = proxy ? proxy->GetWorldTransform() : nullptr)
            if (!pipeline->Transforms.Update(proxy->GetRenderTransformID(), *world))
                return StageResult::Failed;
    uint32 tableBase;
    if (!GPUDevice::Instance || !pipeline->Transforms.Prepare(GetID(),
        pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->GetID() : Guid::Empty,
        pipeline->ActiveViewpointIndex, origin, GPUDevice::Instance->GetMainContext(), tableBase))
        return StageResult::Failed;
    TransformOwner = pipeline;

    for (auto* proxy : objects)
    {
        if (!proxy)
            continue;

        auto* sourceTransform = proxy->GetWorldTransform();
        auto* sourceBounds = proxy->GetWorldBounds();
        auto* transform = sourceTransform ? (origin ? sourceTransform->RelativeTo(*origin) : sourceTransform->Clone()) : nullptr;
        auto* bounds = sourceBounds ? (origin ? sourceBounds->RelativeTo(*origin) : sourceBounds->Clone()) : nullptr;
        if ((sourceTransform && !transform) || (sourceBounds && !bounds))
        {
            if (transform)
                Delete(transform);
            if (bounds)
                Delete(bounds);
            ClearResults();
            LOG(Warning, "World Warp cannot resolve proxy '{0}' against the current origin.", String(proxy->GetTypeID()));
            return StageResult::Failed;
        }
        WarpedProxies.Add(New<WarpedDataProxy>(proxy, transform, bounds, tableBase));
    }
    return StageResult::Completed;
}

Array<IRenderPipelineDataProxy*> WorldWarpStage::GetOutputDataProxies(const String& name) const
{
    return name == TEXT("Warped Objects") ? WarpedProxies : Array<IRenderPipelineDataProxy*>();
}

GPUResource* WorldWarpStage::GetOutputGPUResource(const String& name, int32 viewpointIndex) const
{
    return name == TEXT("Transforms") && TransformOwner ? TransformOwner->GetTransformBuffer() : nullptr;
}
