// Copyright (c) Wojciech Figat. All rights reserved.
#include "../LightOcclusionStage.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "../../Proxys/IRenderPipelineSettingsDataProxy.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Renderer/DrawCall.h"
#include <cmath>

LightOcclusionStage::LightOcclusionStage(const SpawnParams& params) : RenderPipelineStage(params) {}
void LightOcclusionStage::Init()
{
    AddInput(TEXT("Lights"), RenderGraphResourceType::DataProxies, TEXT("Scene.Lights"));
    AddInput(TEXT("Fog"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddOutput(TEXT("Lights"), RenderGraphResourceType::DataProxies, TEXT("Lights.Candidates"));
    AddOutput(TEXT("Culled Lights"), RenderGraphResourceType::DataProxies, TEXT("Lights.Culled"));
    AddOutput(TEXT("Untrusted Lights"), RenderGraphResourceType::DataProxies, TEXT("Lights.Untrusted"));
}
StageResult LightOcclusionStage::Render(RenderPipeline* pipeline)
{
    Visible.Clear(); Culled.Clear(); Untrusted.Clear(); TestedLights = 0;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!viewpoint || !viewpoint->Origin) return StageResult::Failed;
    RenderView view;
    view.SetUp(viewpoint->View, viewpoint->Projection);
    if (const auto* origin = dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin))
        view.Origin = origin->Value.Translation;
    view.Position = view.IV.GetTranslation();
    view.WorldPosition = view.Origin + Vector3(view.Position);
    view.Flags = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->View.Flags : ViewFlags::DefaultGame;
    float halo = 0;
    if (EnumHasAnyFlags(view.Flags, ViewFlags::Fog))
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Fog")))
            if (auto* fog = proxy ? dynamic_cast<IRenderPipelineFogDataProxy*>(proxy->GetSourceProxy()) : nullptr)
                if (auto* renderer = fog->GetFog())
                {
                    ShaderExponentialHeightFogData data = {};
                    renderer->GetExponentialHeightFogData(view, data);
                    if (data.FogDensity > 0) halo = Math::Max(0.0f, data.ScatteringSettings.X * data.ScatteringAlbedoIntensity.W);
                    break;
                }
    // Stable camera frustum; raster jitter must not change CPU light eligibility.
    const auto& frustum = viewpoint->Frustum;
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Lights")))
    {
        auto* source = proxy ? dynamic_cast<IRenderPipelineLightDataProxy*>(proxy->GetSourceProxy()) : nullptr;
        if (!source) continue;
        auto* influence = source->GetInfluenceBounds();
        bool known = false, intersects = true;
        if (influence && !influence->IsEmpty())
        {
            auto* relative = influence->RelativeTo(*viewpoint->Origin);
            BoundingBox box;
            const bool bounded = relative && relative->TryGetBoundingBox(box);
            if (relative) Delete(relative);
            if (bounded && !box.Minimum.IsNanOrInfinity() && !box.Maximum.IsNanOrInfinity()
                && box.Minimum.X < box.Maximum.X && box.Minimum.Y < box.Maximum.Y && box.Minimum.Z < box.Maximum.Z
                && std::isfinite(halo))
            {
                const Vector3 padding(halo);
                box.Minimum -= padding; box.Maximum += padding;
                if (!box.Minimum.IsNanOrInfinity() && !box.Maximum.IsNanOrInfinity())
                {
                    known = true;
                    intersects = frustum.Intersects(box);
                }
            }
            else if (!bounded && halo == 0)
                known = influence->TryIntersects(frustum, *viewpoint->Origin, intersects);
        }
        if (known) TestedLights++;
        else Untrusted.Add(proxy);
        if (known && !intersects) Culled.Add(proxy);
        else Visible.Add(proxy);
    }
    return StageResult::Completed;
}
Array<IRenderPipelineDataProxy*> LightOcclusionStage::GetOutputDataProxies(const String& name) const
{
    if (name == TEXT("Lights")) return Visible;
    if (name == TEXT("Culled Lights")) return Culled;
    if (name == TEXT("Untrusted Lights")) return Untrusted;
    return {};
}
