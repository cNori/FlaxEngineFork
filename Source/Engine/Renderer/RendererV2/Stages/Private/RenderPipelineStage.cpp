// Copyright (c) Wojciech Figat. All rights reserved.

#include "../RenderPipelineStage.h"
#include "../../RenderPipeline.h"

namespace
{
    const RenderStageResource* FindPort(const Array<RenderStageResource>& ports, const String& name)
    {
        for (const auto& port : ports)
        {
            if (port.Name == name)
                return &port;
        }
        return nullptr;
    }

    bool AddPort(Array<RenderStageResource>& ports, const String& name, RenderGraphResourceType type, const String& sharedResourceName, const String& typeTag)
    {
        const bool supported = (uint32)type <= (uint32)RenderGraphResourceType::Buffer || type == RenderGraphResourceType::DataProxies || type == RenderGraphResourceType::Viewpoint || type == RenderGraphResourceType::GBuffer || type == RenderGraphResourceType::Shadows || type == RenderGraphResourceType::ViewSettings || type == RenderGraphResourceType::WorldLighting || type == RenderGraphResourceType::DebugDraw || type == RenderGraphResourceType::LightVisibility || type == RenderGraphResourceType::GeometryVisibility || type == RenderGraphResourceType::SelectedGeometry || type == RenderGraphResourceType::DrawBatches || type == RenderGraphResourceType::Boolean || type == RenderGraphResourceType::Integer || type == RenderGraphResourceType::Float;
        if (name.IsEmpty() || sharedResourceName.IsEmpty() || !supported || (type != RenderGraphResourceType::DataProxies && typeTag.HasChars()) || FindPort(ports, name))
            return false;
        auto& port = ports.AddOne();
        port.Name = name;
        port.Type = type;
        port.SharedResourceName = sharedResourceName;
        port.TypeTag = typeTag;
        return true;
    }

    GPUResource* ResolvePort(const RenderPipeline* pipeline, const RenderStageResource* port)
    {
        auto* resource = pipeline && port ? pipeline->GetSharedResource(port->SharedResourceName) : nullptr;
        return port && port->MatchesGPUResource(resource) ? resource : nullptr;
    }
}

bool RenderStageResource::MatchesGPUResource(const GPUResource* resource) const
{
    return resource && (uint32)Type <= (uint32)RenderGraphResourceType::Buffer
        && (uint32)Type == (uint32)resource->GetResourceType();
}

RenderPipelineStage::RenderPipelineStage(const SpawnParams& params)
    : ScriptingObject(params)
{
    AddInput(TEXT("Enable"), RenderGraphResourceType::Boolean, TEXT("Stage.Enable"));
}
String RenderPipelineStage::GetNameTag() const { return NameTag; }
void RenderPipelineStage::Init()
{
}

bool RenderPipelineStage::AddInput(const String& name, RenderGraphResourceType type, const String& sharedResourceName, const String& typeTag)
{
    return AddPort(Inputs, name, type, sharedResourceName, typeTag);
}

bool RenderPipelineStage::AddOutput(const String& name, RenderGraphResourceType type, const String& sharedResourceName, const String& typeTag)
{
    return AddPort(Outputs, name, type, sharedResourceName, typeTag);
}

GPUResource* RenderPipelineStage::GetInputResource(const RenderPipeline* pipeline, const String& name) const
{
    return ResolvePort(pipeline, FindPort(Inputs, name));
}

GPUResource* RenderPipelineStage::GetOutputResource(const RenderPipeline* pipeline, const String& name) const
{
    return ResolvePort(pipeline, FindPort(Outputs, name));
}

bool RenderPipelineStage::SetOutputResource(RenderPipeline* pipeline, const String& name, GPUResource* resource)
{
    const auto* port = FindPort(Outputs, name);
    if (!pipeline || !port || !port->MatchesGPUResource(resource))
        return false;
    return pipeline->SetSharedResource(port->SharedResourceName, resource);
}

Array<IRenderPipelineDataProxy*> RenderPipelineStage::GetInputDataProxies(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs, name);
    if (pipeline && port && port->Type == RenderGraphResourceType::DataProxies)
        return pipeline->GetSharedDataProxies(port->SharedResourceName, port->TypeTag);
    return {};
}

const RenderPipelineViewpoint* RenderPipelineStage::GetInputViewpoint(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs, name);
    return pipeline && port && port->Type == RenderGraphResourceType::Viewpoint
        ? pipeline->GetSharedViewpoint(port->SharedResourceName) : nullptr;
}

void RenderPipelineStage::OnBeginFrame(RenderPipeline* RefRenderPipeline){}
StageResult RenderPipelineStage::Render(RenderPipeline* RefRenderPipeline)
{
    return StageResult::Skipped;
}
void RenderPipelineStage::OnEndFrame(RenderPipeline* RefRenderPipeline){}

RenderBuffers* RenderPipelineStage::GetInputRenderBuffers(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs, name);
    return pipeline && port && port->Type == RenderGraphResourceType::GBuffer
        ? pipeline->GetSharedRenderBuffers(port->SharedResourceName) : nullptr;
}

RenderPipelineDrawCommands* RenderPipelineStage::GetInputDrawCommands(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs, name);
    return pipeline && port && (port->Type == RenderGraphResourceType::SelectedGeometry || port->Type == RenderGraphResourceType::DrawBatches) ? pipeline->GetSharedDrawCommands(port->SharedResourceName) : nullptr;
}

const RenderPipelineGeometryVisibility* RenderPipelineStage::GetInputGeometryVisibility(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs, name);
    return pipeline && port && port->Type == RenderGraphResourceType::GeometryVisibility ? pipeline->GetSharedGeometryVisibility(port->SharedResourceName) : nullptr;
}

const RenderPipelineLightVisibility* RenderPipelineStage::GetInputLightVisibility(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs, name);
    return pipeline && port && port->Type == RenderGraphResourceType::LightVisibility ? pipeline->GetSharedLightVisibility(port->SharedResourceName) : nullptr;
}

RenderPipelineShadowData* RenderPipelineStage::GetInputShadows(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs, name);
    return pipeline && port && port->Type == RenderGraphResourceType::Shadows ? pipeline->GetSharedShadows(port->SharedResourceName) : nullptr;
}

const RenderPipelineViewSettings* RenderPipelineStage::GetInputViewSettings(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs,name); return pipeline && port && port->Type == RenderGraphResourceType::ViewSettings ? pipeline->GetSharedViewSettings(port->SharedResourceName) : nullptr;
}
const RenderPipelineWorldResources* RenderPipelineStage::GetInputWorldResources(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs,name); return pipeline && port && port->Type == RenderGraphResourceType::WorldLighting ? pipeline->GetSharedWorldResources(port->SharedResourceName) : nullptr;
}

const RenderPipelineDebugDrawData* RenderPipelineStage::GetInputDebugDrawData(const RenderPipeline* pipeline, const String& name) const
{
    const auto* port = FindPort(Inputs, name);
    return pipeline && port && port->Type == RenderGraphResourceType::DebugDraw ? pipeline->GetSharedDebugDrawData(port->SharedResourceName) : nullptr;
}

Variant RenderPipelineStage::GetInputValue(const RenderPipeline* pipeline,const String& name,const Variant& fallback) const
{
    const auto* port=FindPort(Inputs,name);
    if (!pipeline || !port || port->SharedResourceName.IsEmpty()) return fallback;
    return pipeline->GetSharedValue(port->SharedResourceName);
}
