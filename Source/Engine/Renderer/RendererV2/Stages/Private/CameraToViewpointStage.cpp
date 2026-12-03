// Copyright (c) Wojciech Figat. All rights reserved.

#include "../CameraToViewpointStage.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineCameraDataProxy.h"
#include <cmath>

namespace
{
    bool IsFinite(const Matrix& matrix)
    {
        for (float value : matrix.Raw)
        {
            if (!std::isfinite(value))
                return false;
        }
        return true;
    }
}

CameraToViewpointStage::CameraToViewpointStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

CameraToViewpointStage::~CameraToViewpointStage()
{
    ClearResults();
}

void CameraToViewpointStage::ClearResults()
{
    for (auto* viewpoint : Viewpoints)
    {
        Delete(viewpoint->Origin);
        Delete(viewpoint);
    }
    Viewpoints.Clear();
}

void CameraToViewpointStage::Init()
{
    AddInput(TEXT("Cameras"), RenderGraphResourceType::DataProxies, TEXT("Filter.MatchedObjects"));
    AddOutput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
}

StageResult CameraToViewpointStage::Render(RenderPipeline* pipeline)
{
    ClearResults();
    if (!pipeline)
        return StageResult::Failed;

    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Cameras")))
    {
        auto* camera = proxy ? dynamic_cast<IRenderPipelineCameraDataProxy*>(proxy->GetSourceProxy()) : nullptr;
        auto* transform = camera ? camera->GetWorldTransform() : nullptr;
        if (transform)
            pipeline->Transforms.Update(proxy->GetRenderTransformID(), *transform);
        auto* origin = transform ? transform->CreateRenderOrigin() : nullptr;
        auto* local = origin ? transform->RelativeTo(*origin) : nullptr;
        Matrix world;
        Matrix projection;
        Viewport viewport;
        const bool valid = local && local->TryGetMatrix(world) && camera->TryGetProjection(projection, viewport)
            && std::isfinite(viewport.X) && std::isfinite(viewport.Y) && viewport.X >= 0 && viewport.Y >= 0
            && viewport.Width > 0 && viewport.Height > 0 && std::isfinite(viewport.Width) && std::isfinite(viewport.Height)
            && IsFinite(world) && IsFinite(projection) && world.GetDeterminant() != 0 && projection.GetDeterminant() != 0;
        if (local)
            Delete(local);
        if (!valid)
        {
            if (origin)
                Delete(origin);
            ClearResults();
            LOG(Warning, "Camera-to-viewpoint conversion requires a valid camera proxy, transform, projection and viewport.");
            return StageResult::Failed;
        }

        auto* viewpoint = New<RenderPipelineViewpoint>();
        viewpoint->Origin = origin;
        viewpoint->HasVolumeSettings = camera->TryGetVolumeSettings(viewpoint->VolumePosition, viewpoint->VolumeLayerMask);
        Matrix::Invert(world, viewpoint->View);
        viewpoint->Projection = projection;
        viewpoint->Viewport = viewport;
        if (!IsFinite(viewpoint->View))
        {
            if (origin)
                Delete(origin);
            Delete(viewpoint);
            ClearResults();
            return StageResult::Failed;
        }
        viewpoint->Frustum.SetMatrix(viewpoint->View, viewpoint->Projection);
        Viewpoints.Add(viewpoint);
    }
    return StageResult::Completed;
}

const RenderPipelineViewpoint* CameraToViewpointStage::GetOutputViewpoint(const String& name, int32 viewpointIndex) const
{
    return name == TEXT("Viewpoint") && viewpointIndex >= 0 && viewpointIndex < Viewpoints.Count()
        ? Viewpoints[viewpointIndex] : nullptr;
}

