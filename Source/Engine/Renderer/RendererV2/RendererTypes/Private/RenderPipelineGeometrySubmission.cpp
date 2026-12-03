// Copyright (c) Wojciech Figat. All rights reserved.
#include "../RenderPipelineGeometrySubmission.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Renderer/RenderList.h"
#include <cmath>

namespace
{
    int FilterUnsupported(const RenderPipeline& pipeline, RenderList& list, int first, int firstBatch)
    {
        int accepted = 0;
        const int added = list.DrawCalls.Count() - first + list.BatchedDrawCalls.Count() - firstBatch;
        for (int i = first; i < list.DrawCalls.Count(); i++) accepted += pipeline.SupportsShadingModel(list.DrawCalls[i].Material->GetInfo().ShadingModel);
        for (int i = firstBatch; i < list.BatchedDrawCalls.Count(); i++) accepted += pipeline.SupportsShadingModel(list.BatchedDrawCalls[i].DrawCall.Material->GetInfo().ShadingModel);
        if (accepted == added) return accepted;
        for (auto& draws : list.DrawCallsLists)
        {
            int start = draws.Indices.Count();
            while (start > 0 && draws.Indices[start - 1] >= first) start--;
            int kept = start;
            for (int i = start; i < draws.Indices.Count(); i++)
            {
                const int index = draws.Indices[i];
                if (index < first || pipeline.SupportsShadingModel(list.DrawCalls[index].Material->GetInfo().ShadingModel)) draws.Indices[kept++] = index;
            }
            draws.Indices.Resize(kept);
            start = draws.PreBatchedDrawCalls.Count();
            while (start > 0 && draws.PreBatchedDrawCalls[start - 1] >= firstBatch) start--;
            kept = start;
            for (int i = start; i < draws.PreBatchedDrawCalls.Count(); i++)
            {
                const int index = draws.PreBatchedDrawCalls[i];
                if (index < firstBatch || pipeline.SupportsShadingModel(list.BatchedDrawCalls[index].DrawCall.Material->GetInfo().ShadingModel)) draws.PreBatchedDrawCalls[kept++] = index;
            }
            draws.PreBatchedDrawCalls.Resize(kept);
        }
        return accepted;
    }
}

bool RenderPipelineGeometrySubmission::GetWorld(RenderPipeline& pipeline, const IRenderPipelineDataProxy& proxy, Matrix& world)
{
    if (!pipeline.Transforms.GetMatrix(proxy.GetRenderTransformID(), proxy.GetTransformTableBase(), world)) return false;
    for (float value : world.Raw) if (!std::isfinite(value)) return false;
    return true;
}
bool RenderPipelineGeometrySubmission::TracksTransform(IRenderPipelineDataProxy& proxy)
{
    const auto* source = proxy.GetSourceProxy();
    if (auto* mesh = dynamic_cast<const IRenderPipelineMeshDataProxy*>(source))
        return EnumHasNoneFlags(mesh->GetStaticFlags(), StaticFlags::Transform);
    const auto type = source ? source->GetTypeID() : StringView::Empty;
    return type == TEXT("AnimatedModel") || type == TEXT("SpriteRender") || type == TEXT("TextRender");
}
int RenderPipelineGeometrySubmission::SubmitMesh(const IRenderPipelineMeshDataProxy& source, const Matrix& world,
                                                 RenderContext& context, const Matrix* previousWorld, bool shadowCasting, const RenderPipeline* pipeline)
{
    const auto passes = source.GetDrawModes() & context.View.Pass;
    if (passes == DrawPass::None) return 0;
    const int firstDraw = context.List->DrawCalls.Count(), firstBatch = context.List->BatchedDrawCalls.Count();
    const int first = firstDraw + firstBatch;
    if (!source.SubmitDraws(context, world, previousWorld))
    {
        for (int section = 0; section < source.GetMeshCount(); section++)
        {
            if (shadowCasting && !source.CanCastShadow(section, context.View.IsOfflinePass)) continue;
            const auto* mesh = source.GetMesh(section);
            auto* material = source.GetMaterial(section);
            if (!mesh || !mesh->IsInitialized() || !material || !material->IsReady() || !material->IsSurface() ||
                EnumHasNoneFlags(material->GetDrawModes(), passes)) continue;
            const int before = context.List->DrawCalls.Count();
            mesh->Draw(context, material, world, source.GetStaticFlags(), true, passes);
            if (previousWorld && context.List->DrawCalls.Count() > before)
                context.List->DrawCalls[before].Surface.PrevWorld = *previousWorld;
        }
    }
    return pipeline ? FilterUnsupported(*pipeline, *context.List, firstDraw, firstBatch) : context.List->DrawCalls.Count() + context.List->BatchedDrawCalls.Count() - first;
}
int RenderPipelineGeometrySubmission::Submit(RenderPipeline& pipeline, IRenderPipelineDataProxy& proxy,
                                             RenderContext& context, const Matrix* previousWorld)
{
    auto* source = proxy.GetSourceProxy();
    const int first = context.List->DrawCalls.Count(), firstBatch = context.List->BatchedDrawCalls.Count();
    if (auto* geometry = dynamic_cast<IRenderPipelineGeometryDataProxy*>(source))
    {
        geometry->SubmitGeometry(context);
        Matrix world;
        if (previousWorld && TracksTransform(proxy) && GetWorld(pipeline, proxy, world))
        {
            Matrix inverse; Matrix::Invert(world, inverse);
            for (int i = first; i < context.List->DrawCalls.Count(); i++)
            {
                auto& draw = context.List->DrawCalls[i];
                draw.Surface.PrevWorld = draw.World * inverse * *previousWorld;
            }
        }
    }
    else if (auto* mesh = dynamic_cast<IRenderPipelineMeshDataProxy*>(source))
    {
        Matrix world;
        if (GetWorld(pipeline, proxy, world)) SubmitMesh(*mesh, world, context, previousWorld, false, &pipeline);
    }
    // External instance batches bypass RenderList::AddDrawCall. Apply the same
    // conservative depth-visibility rule, exempting vertex-deformed materials.
    for (int i = firstBatch; i < context.List->BatchedDrawCalls.Count(); i++)
    {
        auto& draw = context.List->BatchedDrawCalls[i].DrawCall;
        const auto& info = draw.Material->GetInfo();
        draw.OcclusionQuery = EnumHasNoneFlags(info.UsageFlags, MaterialUsageFlags::UsePositionOffset | MaterialUsageFlags::UseDisplacement) &&
            EnumHasNoneFlags(info.FeaturesFlags, MaterialFeaturesFlags::DisableDepthTest) ? context.DrawVisibilityQuery : 0;
    }
    return FilterUnsupported(pipeline, *context.List, first, firstBatch);
}
