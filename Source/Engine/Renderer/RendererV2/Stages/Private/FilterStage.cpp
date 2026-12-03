// Copyright (c) Wojciech Figat. All rights reserved.

#include "../FilterStage.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"

FilterStage::FilterStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

void FilterStage::Init()
{
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddOutput(TEXT("Filtered Objects"), RenderGraphResourceType::DataProxies, TEXT("Filter.MatchedObjects"));
    AddOutput(TEXT("Remaining Objects"), RenderGraphResourceType::DataProxies, TEXT("Filter.RemainingObjects"));
}

StageResult FilterStage::Render(RenderPipeline* pipeline)
{
    FilteredProxies.Clear();
    RemainingProxies.Clear();
    if (!pipeline || TypeID.IsEmpty())
        return StageResult::Failed;

    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Objects")))
    {
        if (!proxy)
            continue;
        if (proxy->GetTypeID() == TypeID || (TypeID == TEXT("Geometry") &&
            (dynamic_cast<IRenderPipelineMeshDataProxy*>(proxy->GetSourceProxy()) ||
             dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()))))
            FilteredProxies.Add(proxy);
        else
            RemainingProxies.Add(proxy);
    }
    return StageResult::Completed;
}

Array<IRenderPipelineDataProxy*> FilterStage::GetOutputDataProxies(const String& name) const
{
    if (name == TEXT("Filtered Objects"))
        return FilteredProxies;
    if (name == TEXT("Remaining Objects"))
        return RemainingProxies;
    return {};
}
