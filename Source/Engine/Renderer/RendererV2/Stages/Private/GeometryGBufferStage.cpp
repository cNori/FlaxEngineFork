// Copyright (c) Wojciech Figat. All rights reserved.
#include "../GeometryGBufferStage.h"
#include "../../RenderPipeline.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
GeometryGBufferStage::GeometryGBufferStage(const SpawnParams& params) : RenderPipelineStage(params) {}
void GeometryGBufferStage::Init()
{
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Color"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddOutput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("Geometry.GBuffer"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Geometry.Color"));
    AddOutput(TEXT("Depth"), RenderGraphResourceType::RenderTarget, TEXT("Geometry.Depth"));
    AddOutput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("Geometry.Viewpoint"));
    AddOutput(TEXT("Motion Vectors"), RenderGraphResourceType::RenderTarget, TEXT("Geometry.MotionVectors"));
    for (int32 i = 0; i < 4; i++)
    {
        const String name = String::Format(TEXT("GBuffer {0}"), i);
        AddOutput(name, RenderGraphResourceType::RenderTarget, String::Format(TEXT("Geometry.GBuffer{0}"), i));
    }
}
void GeometryGBufferStage::OnBeginFrame(RenderPipeline*) { Views.Clear(); }
GPUResource* GeometryGBufferStage::GetOutputGPUResource(const String& name, int32 index) const
{
    if (index < 0 || index >= Views.Count() || !Views[index].Buffers) return nullptr;
    const auto& s = Views[index];
    if (name == TEXT("Color")) return s.Color;
    if (name == TEXT("Depth")) return s.Buffers->DepthBuffer;
    if (name == TEXT("Motion Vectors")) return s.Buffers->MotionVectors;
    if (name == TEXT("GBuffer 0")) return s.Buffers->GBuffer0;
    if (name == TEXT("GBuffer 1")) return s.Buffers->GBuffer1;
    if (name == TEXT("GBuffer 2")) return s.Buffers->GBuffer2;
    if (name == TEXT("GBuffer 3")) return s.Buffers->GBuffer3;
    return nullptr;
}
RenderBuffers* GeometryGBufferStage::GetOutputRenderBuffers(const String& name, int32 index) const
{
    return name == TEXT("GBuffer") && index >= 0 && index < Views.Count() ? Views[index].Buffers : nullptr;
}
const RenderPipelineViewpoint* GeometryGBufferStage::GetOutputViewpoint(const String& name, int32 index) const
{
    return name == TEXT("Viewpoint") && index >= 0 && index < Views.Count() ? Views[index].Viewpoint : nullptr;
}

StageResult GeometryGBufferStage::Publish(RenderPipeline* pipeline)
{
    const int32 index = pipeline ? pipeline->ActiveViewpointIndex : -1;
    if (index < 0) return StageResult::Failed;
    if (index >= Views.Count()) Views.Resize(index + 1);
    auto& state = Views[index];
    state.Buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    state.Color = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    state.Viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    return state.Buffers && state.Color && state.Viewpoint ? StageResult::Completed : StageResult::Failed;
}
