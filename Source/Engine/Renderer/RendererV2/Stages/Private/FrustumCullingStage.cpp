// Copyright (c) Wojciech Figat. All rights reserved.

#include "../FrustumCullingStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Core/Math/BoundingBox.h"
#include "Engine/Core/Math/BoundingFrustum.h"

namespace
{
    enum class Visibility
    {
        Visible,
        Culled,
        Untrusted
    };

    Visibility Classify(IRenderPipelineDataProxy& proxy, const BoundingFrustum& frustum, const IRenderPipelineWorldTransform* origin)
    {
        auto* source = proxy.GetSourceProxy();
        auto* bounds = source ? source->GetWorldBounds() : nullptr;
        if (!bounds)
            return Visibility::Untrusted;
        if (bounds->IsEmpty())
            return Visibility::Untrusted;

        BoundingBox box;
        const bool hasBox = bounds->TryGetBoundingBox(box);
        if (hasBox && box.Minimum == box.Maximum)
            return Visibility::Untrusted;

        bool intersects;
        if (origin)
        {
            // The source bounds perform subtraction and intersection in their own precision.
            if (bounds->TryIntersects(frustum, *origin, intersects))
                return intersects ? Visibility::Visible : Visibility::Culled;
            return Visibility::Untrusted;
        }

        // With no shifted origin, derive a native zero position for the query.
        auto* transform = source->GetWorldTransform();
        auto* zeroOrigin = transform ? transform->RelativeTo(*transform) : nullptr;
        if (zeroOrigin)
        {
            const bool supported = bounds->TryIntersects(frustum, *zeroOrigin, intersects);
            Delete(zeroOrigin);
            if (supported)
                return intersects ? Visibility::Visible : Visibility::Culled;
        }

        if (hasBox)
            return frustum.Intersects(box) ? Visibility::Visible : Visibility::Culled;
        return Visibility::Untrusted;
    }
}

FrustumCullingStage::FrustumCullingStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

void FrustumCullingStage::Init()
{
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("View.WarpedObjects"), TEXT("WarpedDataProxy"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddOutput(TEXT("Visible Objects"), RenderGraphResourceType::DataProxies, TEXT("View.VisibleObjects"), TEXT("WarpedDataProxy"));
    AddOutput(TEXT("Culled Objects"), RenderGraphResourceType::DataProxies, TEXT("View.CulledObjects"), TEXT("WarpedDataProxy"));
    AddOutput(TEXT("Untrusted Objects"), RenderGraphResourceType::DataProxies, TEXT("View.UntrustedObjects"), TEXT("WarpedDataProxy"));
}

StageResult FrustumCullingStage::Render(RenderPipeline* pipeline)
{
    VisibleProxies.Clear();
    CulledProxies.Clear();
    UntrustedProxies.Clear();
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!viewpoint)
        return StageResult::Failed;

    const auto* frustum = &viewpoint->Frustum;
    const auto* origin = viewpoint->Origin;
    const auto input = GetInputDataProxies(pipeline, TEXT("Objects"));
    for (auto* proxy : input)
    {
        if (!proxy)
            continue;
        switch (Classify(*proxy, *frustum, origin))
        {
        case Visibility::Visible:
            VisibleProxies.Add(proxy);
            break;
        case Visibility::Culled:
            CulledProxies.Add(proxy);
            break;
        case Visibility::Untrusted:
            UntrustedProxies.Add(proxy);
            break;
        }
    }
    return StageResult::Completed;
}

Array<IRenderPipelineDataProxy*> FrustumCullingStage::GetOutputDataProxies(const String& name) const
{
    if (name == TEXT("Visible Objects"))
        return VisibleProxies;
    if (name == TEXT("Culled Objects"))
        return CulledProxies;
    if (name == TEXT("Untrusted Objects"))
        return UntrustedProxies;
    return {};
}
