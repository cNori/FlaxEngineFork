// Copyright (c) Wojciech Figat. All rights reserved.

#include "../CombineStage.h"
#include "../../RenderPipeline.h"
#include "Engine/Core/Collections/HashSet.h"

CombineStage::CombineStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

void CombineStage::Init()
{
    AddInput(TEXT("A"), RenderGraphResourceType::DataProxies, TEXT("Filter.MatchedObjects"));
    AddInput(TEXT("B"), RenderGraphResourceType::DataProxies, TEXT("Filter.RemainingObjects"));
    AddOutput(TEXT("Combined Objects"), RenderGraphResourceType::DataProxies, TEXT("Combine.Objects"));
}

StageResult CombineStage::Render(RenderPipeline* pipeline)
{
    CombinedProxies.Clear();
    if (!pipeline)
        return StageResult::Failed;

    HashSet<IRenderPipelineDataProxy*> seen;
    for (const auto& input : GetInputs())
    {
        if (input.Type != RenderGraphResourceType::DataProxies)
            continue;
        for (auto* proxy : GetInputDataProxies(pipeline, input.Name))
        {
            if (proxy && seen.Add(proxy))
                CombinedProxies.Add(proxy);
        }
    }
    return StageResult::Completed;
}

Array<IRenderPipelineDataProxy*> CombineStage::GetOutputDataProxies(const String& name) const
{
    return name == TEXT("Combined Objects") ? CombinedProxies : Array<IRenderPipelineDataProxy*>();
}
