// Copyright (c) Wojciech Figat. All rights reserved.
#include "../UntrustedBoundsDebugStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "../../Proxys/IRenderPipelineWorldBounds.h"
#include "Engine/Serialization/JsonTools.h"
#include "Engine/Debug/DebugDraw.h"
#include <cmath>

UntrustedBoundsDebugStage::UntrustedBoundsDebugStage(const SpawnParams& params) : DebugDrawDataStage(params) {}
void UntrustedBoundsDebugStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get());
    if (json.HasParseError() || !json.IsObject()) return;
    Enabled=JsonTools::GetBool(json,"Enabled",Enabled); MarkerSize=JsonTools::GetFloat(json,"MarkerSize",MarkerSize);
}
void UntrustedBoundsDebugStage::Init()
{
    AddInput(TEXT("Objects"),RenderGraphResourceType::DataProxies,TEXT("View.UntrustedObjects"),TEXT("WarpedDataProxy"));
    AddInput(TEXT("Viewpoint"),RenderGraphResourceType::Viewpoint,TEXT("View.Viewpoint"));
    AddOutput(TEXT("Primitives"),RenderGraphResourceType::DebugDraw,TEXT("Editor.UntrustedBounds"));
}
StageResult UntrustedBoundsDebugStage::Render(RenderPipeline* pipeline)
{
    Count=Unpositioned=0;
    if (!pipeline || !pipeline->IsEditorWorld()) return StageResult::Skipped;
    if (!std::isfinite(MarkerSize) || MarkerSize<=0) return StageResult::Failed;
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
    const auto* viewpoint=GetInputViewpoint(pipeline,TEXT("Viewpoint"));
    const auto* origin=viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    if (!origin) return StageResult::Failed;
    auto& data=ResetView(pipeline->ActiveViewpointIndex);
    if (!Enabled) return StageResult::Completed;
    void* context=GetCategoryContext(data,RenderPipelineDebugDrawCategory::UntrustedBounds);
    struct Scope { void* Previous; ~Scope() { DebugDraw::SetContext(Previous); } } scope{DebugDraw::GetContext()};
    DebugDraw::SetContextOrigin(context,Vector3::Zero); DebugDraw::SetContext(context);
    const Color color(1,0,1,1);
    const auto finite=[](const Vector3& p) { return std::isfinite(p.X) && std::isfinite(p.Y) && std::isfinite(p.Z); };
    for (auto* proxy : GetInputDataProxies(pipeline,TEXT("Objects")))
    {
        if (!proxy || !proxy->GetSourceProxy()->IsVisible(pipeline->ActiveRenderTask)) continue;
        Count++;
        BoundingBox box; auto* bounds=proxy->GetWorldBounds();
        const bool validBox=bounds && bounds->TryGetBoundingBox(box) && finite(box.Minimum) && finite(box.Maximum) &&
            box.Minimum.X<=box.Maximum.X && box.Minimum.Y<=box.Maximum.Y && box.Minimum.Z<=box.Maximum.Z && box.GetSize().LengthSquared()>1e-8;
        Matrix matrix; Vector3 center; auto* transform=proxy->GetWorldTransform();
        bool positioned=transform && transform->TryGetMatrix(matrix);
        if (positioned) { center=Vector3(matrix.GetTranslation()); positioned=finite(center); }
        if (!positioned && validBox) { center=box.GetCenter(); positioned=finite(center); }
        if (!positioned) { Unpositioned++; continue; }
        const Vector3 radius(MarkerSize*0.5f);
        DebugDraw::DrawWireBox(validBox ? box : BoundingBox(center-radius,center+radius),color,0,false);
        for (auto axis : {Vector3(MarkerSize,0,0),Vector3(0,MarkerSize,0),Vector3(0,0,MarkerSize)}) DebugDraw::DrawLine(center-axis,center+axis,color,0,false);
        DebugDraw::DrawText(String(proxy->GetTypeID()),center,color,16,0);
    }
    DebugDraw::DrawText(String::Format(TEXT("Untrusted bounds: {0} | unpositioned: {1}"),Count,Unpositioned),Float2(12,12),color,16,0);
    // These proxies were already warped. Tag their relative coordinates with the view's origin without translating them twice.
    DebugDraw::SetContextOrigin(context,origin->Value.Translation);
    data.Primitives=DebugDraw::GetPrimitiveCount(context);
    return StageResult::Completed;
#else
    return StageResult::Skipped;
#endif
}
