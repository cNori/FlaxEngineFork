// Copyright (c) Wojciech Figat. All rights reserved.
#include "../VolumetricStage.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineLightVisibility.h"
#include "../../Proxys/IRenderPipelineSettingsDataProxy.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Content/Content.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Serialization/JsonTools.h"
namespace
{
GPU_CB_STRUCT(FogCompositeData {
    ShaderGBufferData GBuffer;
    ShaderExponentialHeightFogData Exponential;
    ShaderVolumetricFogData Volume;
    Float4 Jitter;
});
void ClearFogHistory(RenderBuffers* buffers)
{
    RenderTargetPool::Release(buffers->VolumetricFogHistory);
    buffers->VolumetricFogHistory = nullptr;
    RenderTargetPool::Release(buffers->VolumetricFog);
    buffers->VolumetricFog = nullptr;
    buffers->LastFrameVolumetricFog = 0;
}
struct ListScope
{
    RenderList* List;
    ~ListScope()
    {
        if (List)
            RenderList::ReturnToPool(List);
    }
};
} // namespace
VolumetricStage::VolumetricStage(const SpawnParams& params) : WorldLightingStageBase(params), Kernel(true) {}
VolumetricStage::~VolumetricStage()
{
    SAFE_DELETE_GPU_RESOURCE(TransmissionState);
#if COMPILE_WITH_DEV_ENV
    if (ShaderAsset)
        ShaderAsset->Reloading.Unbind<VolumetricStage, &VolumetricStage::OnShaderReloading>(this);
#endif
    if (KernelInitialized)
        Kernel.Dispose();
}
#if COMPILE_WITH_DEV_ENV
void VolumetricStage::OnShaderReloading(Asset* asset)
{
    CompositeStates.Release();
    AddStates.Release();
    SAFE_DELETE_GPU_RESOURCE(TransmissionState);
}
#endif
void VolumetricStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document document;
    document.Parse(StringAnsi(settings).Get());
    if (!document.HasParseError() && document.IsObject())
    {
        VolumeDistance = Math::Max(JsonTools::GetFloat(document, "VolumeDistance", VolumeDistance), 0.0f);
        TraceGeometry = JsonTools::GetBool(document, "TraceGeometry", TraceGeometry);
        TraceDistance = Math::Max(JsonTools::GetFloat(document, "TraceDistance", TraceDistance), 1.0f);
    }
}
void VolumetricStage::Init()
{
    AddWorldInputs(false, true);
    AddInput(TEXT("Volumes"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Visibility"), RenderGraphResourceType::LightVisibility, TEXT("Lights.Visibility"));
    AddInput(TEXT("Geometry SDF"), RenderGraphResourceType::WorldLighting, TEXT("World.SDF"));
    AddInput(TEXT("GI"), RenderGraphResourceType::WorldLighting, TEXT("World.GI"));
    AddInput(TEXT("Fog"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Shadows"), RenderGraphResourceType::Shadows, TEXT("Shadows.Data"));
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Reflections.Color"));
    AddOutput(TEXT("World Lighting"), RenderGraphResourceType::WorldLighting, TEXT("Fog.WorldLighting"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Fog.Color"));
    AddOutput(TEXT("Volume Definitions"), RenderGraphResourceType::WorldLighting, TEXT("Volumes.Definitions"));
    AddOutput(TEXT("Transmission"),RenderGraphResourceType::VolumeTexture,TEXT("Fog.Transmission"));
    AddOutput(TEXT("Scattering"), RenderGraphResourceType::VolumeTexture, TEXT("Fog.Scattering"));
}
StageResult VolumetricStage::Render(RenderPipeline* pipeline)
{
    RenderContext context;
    auto* frame = PrepareFrame(pipeline, GetInputWorldResources(pipeline, TEXT("GI")), context, false, true);
    if (!frame)
        return StageResult::Failed;
    ListScope scope{context.List};
    auto& MaterialVolumes = frame->MaterialVolumes;
    if (const auto* sdf = GetInputWorldResources(pipeline, TEXT("Geometry SDF")))
    {
        if (sdf->Origin != context.View.Origin || sdf->ViewProjection != context.View.ViewProjection())
            return StageResult::Failed;
        frame->Scene.Resources.SDF = sdf->SDF;
        frame->Scene.Resources.HasSDF = sdf->HasSDF;
    }
    HasGeometrySDF = frame->Scene.Resources.HasSDF;
    const auto* visibility = GetInputLightVisibility(pipeline, TEXT("Visibility"));
    if (visibility && visibility->Origin == context.View.Origin && visibility->ViewProjection == context.View.ViewProjection()) context.LightVisibility = visibility;
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    if (!input || !input->IsAllocated() || input->IsDepthStencil())
        return StageResult::Failed;
    frame->Output = input;
    frame->Scene.Shadows = GetInputShadows(pipeline, TEXT("Shadows"));
    context.List->Fog = RenderFogData();
    context.List->Fog.VolumetricFog = {};
    IFogRenderer* fog = nullptr;
    if (EnumHasAnyFlags(context.View.Flags, ViewFlags::Fog))
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Fog")))
            if (auto* data = proxy ? dynamic_cast<IRenderPipelineFogDataProxy*>(proxy->GetSourceProxy()) : nullptr)
                if ((fog = data->GetFog()))
                    break;
    const auto& volumes = GetInputDataProxies(pipeline, TEXT("Volumes"));
    // Old Fog-stage graphs already connect Scene.Objects to Fog. Use that input
    // until they explicitly connect the new Volumes port.
    const float volumeDistance = VolumeDistance > 0 ? Math::Min(VolumeDistance, context.View.Far) : context.View.Far;
    MaterialVolumes.Collect(volumes.HasItems() ? volumes : GetInputDataProxies(pipeline, TEXT("Fog")), context, volumeDistance);
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Particles")))
        if (auto* geometry = proxy ? dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            geometry->SubmitVolumes(context);
    MaterialVolumes.CollectParticles(context, volumeDistance);
    if(EnumHasAnyFlags(context.View.Flags,ViewFlags::Fog))
        MaterialVolumes.CollectWorld(pipeline->WorldMaterial.Get(),context,volumeDistance);
    MissingVolumeFields = MaterialVolumes.MissingFields;
    frame->Scene.Resources.VolumeDefinitions = &MaterialVolumes;
    const bool localVolumes = MaterialVolumes.HasVolumes() || context.List->VolumetricFogParticles.Count() != 0;
    if (!fog && !localVolumes)
    {
        ClearFogHistory(context.Buffers);
        frame->Scene.Resources.Fog=RenderFogData();
        frame->Scene.Resources.HasFog=false;
        frame->HasHistory = false;
        frame->Valid = true;
        return StageResult::Completed;
    }
    if (fog)
        context.List->Fog.Init(context.View, fog);
    if (localVolumes && !context.List->Fog.VolumetricFog.UseVolumetricFog())
    {
        auto& options = context.List->Fog.VolumetricFog;
        options = {};
        options.Enable = true;
        float distance = MaterialVolumes.Distance;
        for (const auto& draw : context.List->VolumetricFogParticles)
            distance = Math::Max(distance, Float3::Transform(draw.Particle.VolumetricFog.Position, context.View.View).Z + draw.Particle.VolumetricFog.Radius);
        options.Distance = Math::Min(context.View.Far, Math::Max(context.View.Near + 101, Math::Min(volumeDistance, distance + 10)));
    }
    context.List->Setup.UseVolumetricFog = !context.View.IsOfflinePass;
    if (!KernelInitialized)
    {
        Kernel.Init();
        KernelInitialized = true;
    }
    if (Kernel.IsSupported() && !context.View.IsOfflinePass && context.List->Fog.VolumetricFog.UseVolumetricFog())
    {
        if (!Kernel.IsReady())
            return StageResult::Skipped;
        if (frame->HasHistory)
        {
            Matrix shift;
            Matrix::Translation(Float3(context.View.Origin - frame->HistoryOrigin), shift);
            context.View.PrevViewProjection = shift * frame->HistoryViewProjection;
            context.View.PrevOrigin = frame->HistoryOrigin;
        }
        Kernel.Render(context, &MaterialVolumes, TraceGeometry && HasGeometrySDF ? TraceDistance : 0);
    }
    else
    {
        ClearFogHistory(context.Buffers);
        frame->HasHistory = false;
    }
    if (!context.List->Fog.VolumetricFogTexture)
        context.List->Fog.ExponentialHeightFogData.VolumetricFogMaxDistance = -1;
    frame->Scene.Resources.Fog = context.List->Fog;
    frame->Scene.Resources.HasFog = true;
    if (!ShaderAsset)
    {
        ShaderAsset = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/Lighting/Fog"));
        if (!ShaderAsset)
            return StageResult::Failed;
#if COMPILE_WITH_DEV_ENV
        ShaderAsset->Reloading.Bind<VolumetricStage, &VolumetricStage::OnShaderReloading>(this);
#endif
    }
    if (!ShaderAsset->IsLoaded())
        return StageResult::Skipped;
    auto* shader = ShaderAsset->GPU;
    if (!shader)
        return StageResult::Failed;
    if (!CompositeStates.IsValid())
    {
        CompositeStates.CreatePipelineStates();
        auto desc = GPUPipelineState::Description::DefaultFullscreenTriangle;
        desc.BlendMode.BlendEnable = true;
        desc.BlendMode.SrcBlend = BlendingMode::Blend::One;
        desc.BlendMode.DestBlend = BlendingMode::Blend::SrcAlpha;
        desc.BlendMode.BlendOp = BlendingMode::Operation::Add;
        desc.BlendMode.SrcBlendAlpha = BlendingMode::Blend::One;
        desc.BlendMode.DestBlendAlpha = BlendingMode::Blend::Zero;
        desc.BlendMode.BlendOpAlpha = BlendingMode::Operation::Add;
        desc.BlendMode.RenderTargetWriteMask = BlendingMode::ColorWrite::RGB;
        if (CompositeStates.Create(desc, shader, "PS_Fog"))
            return StageResult::Failed;
    }
    if(!TransmissionState)
    {
        AddStates.CreatePipelineStates();
        auto desc=GPUPipelineState::Description::DefaultFullscreenTriangle;
        desc.BlendMode=BlendingMode::Add;
        desc.BlendMode.RenderTargetWriteMask=BlendingMode::ColorWrite::RGB;
        if(AddStates.Create(desc,shader,"PS_Fog"))return StageResult::Failed;
        desc.PS=shader->GetPS("PS_FogTransmission");
        desc.BlendMode.SrcBlend=BlendingMode::Blend::Zero;
        desc.BlendMode.DestBlend=BlendingMode::Blend::SrcColor;
        TransmissionState=GPUDevice::Instance->CreatePipelineState();
        if(TransmissionState->Init(desc)){SAFE_DELETE_GPU_RESOURCE(TransmissionState);return StageResult::Failed;}
    }
    auto* color = PrepareColor(*frame, input);
    if (!color)
        return StageResult::Failed;
    frame->Output = color;
    FogCompositeData data = {};
    data.GBuffer.ViewInfo = context.View.ViewInfo;
    data.GBuffer.ScreenSize = context.View.ScreenSize;
    data.GBuffer.ViewPos = context.View.Position;
    data.GBuffer.ViewFar = context.View.Far;
    Matrix::Transpose(context.View.IV, data.GBuffer.InvViewMatrix);
    Matrix::Transpose(context.View.IP, data.GBuffer.InvProjectionMatrix);
    data.Exponential = context.List->Fog.ExponentialHeightFogData;
    data.Volume = context.List->Fog.VolumetricFogData;
    data.Jitter = context.View.TemporalAAJitter;
    auto* cb = shader->GetCB(0);
    if (!cb || cb->GetSize() != sizeof(data))
        return StageResult::Failed;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->UpdateCB(cb, &data);
    gpu->BindCB(0, cb);
    gpu->BindSR(0, context.Buffers->DepthBuffer);
    gpu->BindSR(1, context.List->Fog.VolumetricFogTexture);
    gpu->BindSR(2, context.List->Fog.VolumetricTransmissionTexture);
    gpu->SetViewportAndScissors(GetInputViewpoint(pipeline, TEXT("Viewpoint"))->Viewport);
    gpu->SetRenderTarget(color->View());
    const bool rgb=context.List->Fog.VolumetricTransmissionTexture!=nullptr;
    if(rgb){gpu->SetState(TransmissionState);gpu->DrawFullscreenTriangle();}
    gpu->SetState(rgb?AddStates.Get(1):CompositeStates.Get(context.List->Fog.VolumetricFogTexture ? 1 : 0));
    gpu->DrawFullscreenTriangle();
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    frame->HistoryOrigin = context.View.Origin;
    frame->HistoryViewProjection = context.View.ViewProjection();
    frame->HasHistory = context.List->Fog.VolumetricFogTexture != nullptr;
    frame->Valid = true;
    return StageResult::Completed;
}
GPUResource* VolumetricStage::GetOutputGPUResource(const String& name, int view) const
{
    if (view < 0 || view >= Frames.Count() || !Frames[view] || !Frames[view]->Valid)
        return nullptr;
    auto* frame = Frames[view];
    if (name == TEXT("Color"))
        return frame->Output;
    if(name==TEXT("Transmission")&&frame->Scene.Resources.Fog.VolumetricTransmissionTexture)return frame->Scene.Resources.Fog.VolumetricTransmissionTexture->GetParent();
    return name == TEXT("Scattering") && frame->Scene.Resources.Fog.VolumetricFogTexture
               ? frame->Scene.Resources.Fog.VolumetricFogTexture->GetParent()
               : nullptr;
}
