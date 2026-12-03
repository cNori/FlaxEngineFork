// Copyright (c) Wojciech Figat. All rights reserved.

#include "../ZSortingStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Core/Math/Matrix.h"
#include <algorithm>
#include <cmath>

ZSortingStage::ZSortingStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

void ZSortingStage::Init()
{
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("View.VisibleObjects"), TEXT("WarpedDataProxy"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddOutput(TEXT("Sorted Objects"), RenderGraphResourceType::DataProxies, TEXT("View.SortedObjects"), TEXT("WarpedDataProxy"));
    AddOutput(TEXT("Untrusted Objects"), RenderGraphResourceType::DataProxies, TEXT("View.UnsortedObjects"), TEXT("WarpedDataProxy"));
}

StageResult ZSortingStage::Render(RenderPipeline* pipeline)
{
    Entries.Clear();
    SortedObjects.Clear();
    UntrustedObjects.Clear();
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!viewpoint)
        return StageResult::Failed;
    const auto* view = &viewpoint->View;
    for (float value : view->Raw)
    {
        if (!std::isfinite(value))
            return StageResult::Failed;
    }

    const auto objects = GetInputDataProxies(pipeline, TEXT("Objects"));
    Entries.EnsureCapacity(objects.Count());
    SortedObjects.EnsureCapacity(objects.Count());
    for (auto* proxy : objects)
    {
        if (!proxy)
            continue;
        Matrix world;
        if (!pipeline->Transforms.GetMatrix(proxy->GetRenderTransformID(), proxy->GetTransformTableBase(), world))
        {
            UntrustedObjects.Add(proxy);
            continue;
        }
        const double depth = static_cast<double>(world.M41) * view->M13
            + static_cast<double>(world.M42) * view->M23
            + static_cast<double>(world.M43) * view->M33 + view->M43;
        if (!std::isfinite(depth))
        {
            UntrustedObjects.Add(proxy);
            continue;
        }
        auto& entry = Entries.AddOne();
        entry.Proxy = proxy;
        entry.Depth = depth;
    }

    if (Entries.Count() > 1)
    {
        const bool backToFront = BackToFront;
        std::stable_sort(Entries.Get(), Entries.Get() + Entries.Count(), [backToFront](const SortEntry& a, const SortEntry& b)
        {
            return backToFront ? a.Depth > b.Depth : a.Depth < b.Depth;
        });
    }
    for (const auto& entry : Entries)
        SortedObjects.Add(entry.Proxy);
    return StageResult::Completed;
}

Array<IRenderPipelineDataProxy*> ZSortingStage::GetOutputDataProxies(const String& name) const
{
    if (name == TEXT("Sorted Objects"))
        return SortedObjects;
    if (name == TEXT("Untrusted Objects"))
        return UntrustedObjects;
    return {};
}
