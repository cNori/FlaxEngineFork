// Copyright (c) Wojciech Figat. All rights reserved.
#include "../DebugDrawDataStage.h"
#include "Engine/Debug/DebugDraw.h"
DebugDrawDataStage::DebugDrawDataStage(const SpawnParams& p) : RenderPipelineStage(p) {}
DebugDrawDataStage::~DebugDrawDataStage()
{
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
    for (auto& view : Views) for (auto& batch : view.Batches) if (batch.Context) DebugDraw::FreeContext(batch.Context);
#endif
}
void* DebugDrawDataStage::GetCategoryContext(RenderPipelineDebugDrawData& data,RenderPipelineDebugDrawCategory category)
{
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
    for (auto& batch : data.Batches) if (batch.Category==category) return batch.Context;
    auto& batch=data.Batches.AddOne(); batch.Category=category; batch.Context=DebugDraw::AllocateContext(); return batch.Context;
#else
    return nullptr;
#endif
}
RenderPipelineDebugDrawData& DebugDrawDataStage::ResetView(int32 index)
{
    if (index >= Views.Count()) Views.Resize(index+1);
    auto& view = Views[index];
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
    for (auto& batch : view.Batches) DebugDraw::UpdateContext(batch.Context,MAX_float);
#endif
    view.Primitives = view.Culled = 0;
    return view;
}
void DebugDrawDataStage::OnBeginFrame(RenderPipeline*) { for (int32 i=0;i<Views.Count();i++) ResetView(i); }
const RenderPipelineDebugDrawData* DebugDrawDataStage::GetOutputDebugDrawData(const String& name,int32 view) const
{ return name==TEXT("Primitives") && view>=0 && view<Views.Count() ? &Views[view] : nullptr; }
