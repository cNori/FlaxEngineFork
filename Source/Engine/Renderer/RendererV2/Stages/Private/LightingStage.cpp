// Copyright (c) Wojciech Figat. All rights reserved.
#include "../LightingStage.h"
#include "../../RendererTypes/LightEmissionRenderer.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineLightVisibility.h"
#include "../../RendererTypes/RenderPipelineShadowData.h"
#include "../../RendererTypes/VolumeShadowRenderer.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "../../Proxys/IRenderPipelineSettingsDataProxy.h"
#include "Engine/Renderer/DrawCall.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Content/Content.h"
#include "Engine/Renderer/Config.h"
#include "Engine/Graphics/RenderTools.h"
#include "Engine/Graphics/GPULimits.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Renderer/RenderList.h"

namespace
{
    GPU_CB_STRUCT(LightingLightData {
        ShaderLightData Light;
        Matrix WVP;
        Float4 EmissionRight;
        Float4 EmissionUp;
    });
    GPU_CB_STRUCT(LightingFrameData {
        ShaderGBufferData GBuffer;
        Float4 FogParameters;
        Float4 FogScattering;
        Float4 FogSettings;
    });
}

LightingStage::LightingStage(const SpawnParams& params) : RenderPipelineStage(params) {}
LightingStage::~LightingStage()
{
#if COMPILE_WITH_DEV_ENV
    if (ShaderAsset) ShaderAsset->Reloading.Unbind<LightingStage, &LightingStage::OnShaderReloading>(this);
#endif
    ReleaseStates();
    for (auto& view : Views)
    {
        if (view.Color) RenderTargetPool::Release(view.Color);
        if (view.WhiteAlbedo) RenderTargetPool::Release(view.WhiteAlbedo);
    }
}
void LightingStage::Init()
{
    AddInput(TEXT("White Materials"), RenderGraphResourceType::Boolean, TEXT("Lighting.WhiteMaterials"));
    AddInput(TEXT("Visibility"), RenderGraphResourceType::LightVisibility, TEXT("Lights.Visibility"));
    AddInput(TEXT("Sky"), RenderGraphResourceType::CubeTexture, TEXT("Sky.Cubemap"));
    AddInput(TEXT("Particles"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("GBuffer.Color"));
    AddInput(TEXT("Shadows"), RenderGraphResourceType::Shadows, TEXT("Shadows.Data"));
    AddInput(TEXT("Fog"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Lights"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Lighting.Color"));
}
void LightingStage::OnBeginFrame(RenderPipeline* pipeline)
{
    for (auto& view : Views) view.Valid = false;
}
StageResult LightingStage::Render(RenderPipeline* pipeline)
{
    LightCount = 0;
    if (!pipeline || !GPUDevice::Instance) return StageResult::Failed;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    const auto* visibility = GetInputLightVisibility(pipeline, TEXT("Visibility"));
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    const auto* shadows = GetInputShadows(pipeline, TEXT("Shadows"));
    const auto* origin = viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    const int32 index = pipeline->ActiveViewpointIndex;
    if (!viewpoint || !origin || !buffers || !input || !input->IsAllocated() || index < 0
        || input->Width() != buffers->GetWidth() || input->Height() != buffers->GetHeight()
        || input->IsDepthStencil() || !EnumHasAnyFlags(input->Flags(), GPUTextureFlags::ShaderResource)) return StageResult::Failed;
    // Explicit graph links may refer to a different view; never reuse its visibility.
    if (visibility && (visibility->Origin != origin->Value.Translation || visibility->ViewProjection != viewpoint->View * viewpoint->Projection)) visibility = nullptr;
    if (shadows && (shadows->Origin != origin->Value.Translation || shadows->ViewProjection != viewpoint->View * viewpoint->Projection)) return StageResult::Failed;
    const auto resources = PrepareResources();
    if (resources != StageResult::Completed) return resources;
    if (index >= Views.Count()) Views.Resize(index + 1);
    auto& state = Views[index];
    state.Valid = false;
    if (!state.Color || state.Color->Width() != input->Width() || state.Color->Height() != input->Height())
    {
        if (state.Color) RenderTargetPool::Release(state.Color);
        state.Color = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), PixelFormat::R16G16B16A16_Float));
    }
    if (!state.Color || !state.Color->IsAllocated()) return StageResult::Failed;
    RenderPipelineWorldScene scene;
    if (auto* sky = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Sky")))) scene.Sky = sky->ViewArray();
    RenderContext renderContext;
    renderContext.WorldScene = &scene;
    renderContext.Task = pipeline->ActiveRenderTask;
    renderContext.Buffers = buffers;
    renderContext.List = RenderList::GetFromPool();
    auto& view = renderContext.View;
    view.SetUp(viewpoint->View, viewpoint->Projection);
    view.Origin = origin->Value.Translation;
    view.Position = view.IV.GetTranslation();
    view.Direction = view.IV.GetForward();
    if (pipeline->ActiveRenderTask)
    {
        view.Flags = pipeline->ActiveRenderTask->View.Flags;
        view.RenderLayersMask = pipeline->ActiveRenderTask->View.RenderLayersMask;
    }
    // Keep GBuffer sampling consistent; debug display modes and shadows are separate graph stages.
    view.Mode = ViewMode::Default;
    view.Pass = DrawPass::GBuffer;
    const BoundingFrustum projectionFrustum(viewpoint->Projection);
    view.Near = Math::Abs(projectionFrustum.GetNear().D);
    view.Far = Math::Abs(projectionFrustum.GetFar().D);
    view.PrevViewProjection = view.ViewProjection();
    view.TemporalAAJitter = Float4::Zero;
    view.Prepare(renderContext);
    view.TemporalAAJitter=viewpoint->TemporalJitter;view.PrevViewProjection=viewpoint->PreviousViewProjection;view.PrevOrigin=viewpoint->PreviousOrigin;
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Lights")))
        if (auto* light = proxy ? dynamic_cast<IRenderPipelineLightDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            light->AppendLightData(renderContext);
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Particles")))
        if (auto* geometry = proxy ? dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            geometry->SubmitLighting(renderContext);
    LightCount = renderContext.List->DirectionalLights.Count() + renderContext.List->PointLights.Count()
        + renderContext.List->SpotLights.Count() + renderContext.List->SkyLights.Count();
    LightEmissionRenderer::Prepare(*renderContext.List);
    auto* context = GPUDevice::Instance->GetMainContext();
    context->ResetRenderTarget(); context->ResetSR();
    context->SetViewportAndScissors(Viewport(0, 0, input->Width(), input->Height()));
    context->SetRenderTarget(state.Color->View());
    context->BindSR(8, input);
    context->SetState(SeedState);
    context->DrawFullscreenTriangle();
    context->ResetRenderTarget(); context->ResetSR();
    context->SetViewportAndScissors(viewpoint->Viewport);
    const auto& depth = buffers->GetReadOnlyDepthBuffer();
    context->SetRenderTarget(depth.RTV, state.Color->View());
    LightingFrameData frameData = {};
    if (EnumHasAnyFlags(view.Flags, ViewFlags::Fog))
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Fog")))
            if (auto* source = proxy ? dynamic_cast<IRenderPipelineFogDataProxy*>(proxy->GetSourceProxy()) : nullptr)
                if (auto* fog = source->GetFog())
                {
                    ShaderExponentialHeightFogData parameters = {};
                    fog->GetExponentialHeightFogData(view, parameters);
                    frameData.FogParameters = Float4(parameters.FogDensity, parameters.FogHeight, parameters.FogHeightFalloff, 0);
                    frameData.FogScattering = parameters.ScatteringAlbedoIntensity;
                    frameData.FogSettings = parameters.ScatteringSettings;
                    break;
                }
    frameData.GBuffer.ViewInfo = view.ViewInfo;
    frameData.GBuffer.ScreenSize = view.ScreenSize;
    frameData.GBuffer.ViewPos = view.Position;
    frameData.GBuffer.ViewFar = view.Far;
    Matrix::Transpose(view.IV, frameData.GBuffer.InvViewMatrix);
    Matrix::Transpose(view.IP, frameData.GBuffer.InvProjectionMatrix);
    auto* shader = ShaderAsset->GPU;
    auto* cb0 = shader->GetCB(0);
    auto* cb1 = shader->GetCB(1);
    context->UpdateCB(cb1, &frameData);
    GPUTexture* albedo = buffers->GBuffer0;
    if ((bool)GetInputValue(pipeline, TEXT("White Materials"), Variant(false)))
    {
        context->ResetRenderTarget(); context->ResetSR();
        if (state.WhiteAlbedo && (state.WhiteAlbedo->Width() != albedo->Width() || state.WhiteAlbedo->Height() != albedo->Height()))
        {
            RenderTargetPool::Release(state.WhiteAlbedo); state.WhiteAlbedo = nullptr;
        }
        if (!state.WhiteAlbedo) state.WhiteAlbedo = RenderTargetPool::Get(albedo->GetDescription());
        if (!WhiteAlbedoState) WhiteAlbedoState = GPUDevice::Instance->CreatePipelineState();
        if (!WhiteAlbedoState->IsValid())
        {
            auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
            description.PS = GPUDevice::Instance->QuadShader->GetPS("PS_Clear");
            description.BlendMode.RenderTargetWriteMask = BlendingMode::ColorWrite::RGB;
            if (!description.PS || WhiteAlbedoState->Init(description)) { RenderList::ReturnToPool(renderContext.List); return StageResult::Failed; }
        }
        if (!state.WhiteAlbedo) { RenderList::ReturnToPool(renderContext.List); return StageResult::Failed; }
        context->CopyResource(state.WhiteAlbedo, albedo);
        context->SetRenderTarget(state.WhiteAlbedo->View());
        auto* clearCB = GPUDevice::Instance->QuadShader->GetCB(0);
        context->UpdateCB(clearCB, &Color::White); context->BindCB(0, clearCB);
        context->SetState(WhiteAlbedoState); context->DrawFullscreenTriangle();
        context->ResetRenderTarget(); context->ResetSR();
        context->SetRenderTarget(depth.RTV, state.Color->View());
        albedo = state.WhiteAlbedo;
    }
    context->BindSR(0, albedo);
    context->BindSR(1, buffers->GBuffer1);
    context->BindSR(2, buffers->GBuffer2);
    context->BindSR(3, depth.SRV);
    context->BindSR(4, buffers->GBuffer3);
    context->BindSR(9, shadows ? shadows->Projections.GetBuffer()->View() : nullptr);
    context->BindSR(10, (GPUTexture*)nullptr);
    const auto* volumeShadows = shadows ? shadows->VolumeShadows : nullptr;
    context->BindSR(11, volumeShadows && volumeShadows->Count ? volumeShadows->Atlas->ViewVolume() : nullptr);
    context->BindSR(12, volumeShadows && volumeShadows->Count ? volumeShadows->Descriptors.GetBuffer()->View() : nullptr);
    const int32 shadowQuality = shadows ? shadows->Quality : 0;
    const auto applyShadow = [&](ShaderLightData& data, const RenderLightData& light)
    {
        data.Dummy0 = volumeShadows ? volumeShadows->GetStrength(light.ID) : 0;
        GPUTexture* atlas = nullptr;
        if (shadows)
        {
            const auto* address = shadows->LightAddresses.TryGet(light.ID);
            const auto* texture = shadows->LightAtlases.TryGet(light.ID);
            if (address && texture && *texture) {data.ShadowsBufferAddress = *address; atlas = *texture;}
        }
        context->BindSR(10, atlas ? atlas->ViewArray() : nullptr);
    };
    LightingLightData lightData;
    const bool disableSpecular = EnumHasNoneFlags(view.Flags, ViewFlags::SpecularLight);
    const auto& sphere = SphereModel->LODs[0].Meshes[0];
    const auto shadeLocal = [&](const auto& lights)
    {
        for (const auto& light : lights)
        {
            if (visibility && visibility->IsKnownOccluded(light.ID)) continue;
            Matrix world, wvp;
            bool inside;
            RenderTools::ComputeSphereModelDrawMatrix(view, light.Position, light.Radius + (frameData.FogParameters.X > 0 ? frameData.FogSettings.X * frameData.FogScattering.W : 0), world, inside);
            Matrix::Multiply(world, view.ViewProjection(), wvp);
            Matrix::Transpose(wvp, lightData.WVP);
            light.SetShaderData(lightData.Light, false);
            applyShadow(lightData.Light, light);
            context->BindSR(6, light.IESTexture);
            context->BindSR(13,light.EmissionTexture);
            lightData.EmissionRight=Float4(light.EmissionRight,light.EmissionTexture?1.f:0.f);
            lightData.EmissionUp=Float4(light.EmissionUp,0);
            context->UpdateCB(cb0, &lightData);
            context->BindCB(0, cb0); context->BindCB(1, cb1);
            if (DepthBounds)
            {
                auto bounds = RenderTools::GetDepthBounds(view, BoundingSphere(light.Position, light.Radius + (frameData.FogParameters.X > 0 ? frameData.FogSettings.X * frameData.FogScattering.W : 0)));
                context->SetDepthBounds(GPU_DEPTH_RANGE_BOUNDS(bounds.X, bounds.Y));
            }
            context->SetState((inside ? LocalInsideStates : LocalStates).Get(((disableSpecular ? 1 : 0) + (light.IESTexture ? 2 : 0)) * 4 + shadowQuality));
            const uint64 predicate = visibility && visibility->Origin == view.Origin && visibility->ViewProjection == viewpoint->View * viewpoint->Projection ? visibility->GetQuery(light.ID) : 0;
            context->SetDrawPredicate(predicate);
            sphere.Render(context);
            context->SetDrawPredicate(0);
        }
    };
    shadeLocal(renderContext.List->PointLights);
    shadeLocal(renderContext.List->SpotLights);
    for (const auto& light : renderContext.List->DirectionalLights)
    {
        light.SetShaderData(lightData.Light, false);
        applyShadow(lightData.Light, light);
        context->UpdateCB(cb0, &lightData);
        context->BindCB(0, cb0); context->BindCB(1, cb1);
        if (DepthBounds) context->SetDepthBounds(GPU_DEPTH_RANGE_BOUNDS(GPU_DEPTH_RANGE_MIN, RenderTools::DepthBoundMaxBackground));
        context->SetState(DirectionalStates.Get((disableSpecular ? 4 : 0) + shadowQuality));
        context->DrawFullscreenTriangle();
    }
    for (const auto& light : renderContext.List->SkyLights)
    {
        Matrix world, wvp;
        bool inside;
        RenderTools::ComputeSphereModelDrawMatrix(view, light.Position, light.Radius, world, inside);
        Matrix::Multiply(world, view.ViewProjection(), wvp);
        Matrix::Transpose(wvp, lightData.WVP);
        light.SetShaderData(lightData.Light, false);
        context->BindSR(7, light.CubemapImageView);
        context->UpdateCB(cb0, &lightData);
        context->BindCB(0, cb0); context->BindCB(1, cb1);
        if (DepthBounds)
        {
            auto bounds = RenderTools::GetDepthBounds(view, BoundingSphere(light.Position, light.Radius));
            context->SetDepthBounds(GPU_DEPTH_RANGE_BOUNDS(bounds.X, bounds.Y));
        }
        context->SetState(inside ? SkyInsideState : SkyState);
        sphere.Render(context);
    }
    if (DepthBounds) context->SetDepthBounds();
    context->ResetRenderTarget(); context->ResetSR(); context->ResetCB();
    RenderList::ReturnToPool(renderContext.List);
    state.Valid = true;
    return StageResult::Completed;
}
GPUResource* LightingStage::GetOutputGPUResource(const String& name, int32 viewpointIndex) const
{
    return name == TEXT("Color") && viewpointIndex >= 0 && viewpointIndex < Views.Count() && Views[viewpointIndex].Valid ? Views[viewpointIndex].Color : nullptr;
}

void LightingStage::ReleaseStates()
{
    DirectionalStates.Delete(); LocalStates.Delete(); LocalInsideStates.Delete();
    SAFE_DELETE_GPU_RESOURCE(SeedState);
    SAFE_DELETE_GPU_RESOURCE(WhiteAlbedoState);
    SAFE_DELETE_GPU_RESOURCE(SkyState); SAFE_DELETE_GPU_RESOURCE(SkyInsideState);
}
#if COMPILE_WITH_DEV_ENV
void LightingStage::OnShaderReloading(Asset* asset)
{
    ReleaseStates();
}
#endif
StageResult LightingStage::PrepareResources()
{
    if (!ShaderAsset)
    {
        ShaderAsset = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/RendererV2/Lighting"));
        SphereModel = Content::LoadAsyncInternal<Model>(TEXT("Engine/Models/Sphere"));
        if (!ShaderAsset || !SphereModel) return StageResult::Failed;
#if COMPILE_WITH_DEV_ENV
        ShaderAsset->Reloading.Bind<LightingStage, &LightingStage::OnShaderReloading>(this);
#endif
    }
    if (!ShaderAsset->IsLoaded() || !SphereModel->CanBeRendered()) return StageResult::Skipped;
    auto* shader = ShaderAsset->GPU;
    if (!shader || !shader->GetCB(0) || !shader->GetCB(1)
        || shader->GetCB(0)->GetSize() != sizeof(LightingLightData) || shader->GetCB(1)->GetSize() != sizeof(LightingFrameData)) return StageResult::Failed;
    if (SeedState && SeedState->IsValid() && SkyState && SkyInsideState && SkyState->IsValid() && SkyInsideState->IsValid() && DirectionalStates.IsValid() && LocalStates.IsValid() && LocalInsideStates.IsValid()) return StageResult::Completed;
    ReleaseStates();
    DirectionalStates.CreatePipelineStates(); LocalStates.CreatePipelineStates(); LocalInsideStates.CreatePipelineStates();
    SeedState = GPUDevice::Instance->CreatePipelineState();
    SkyState = GPUDevice::Instance->CreatePipelineState(); SkyInsideState = GPUDevice::Instance->CreatePipelineState();
    DepthBounds = GPUDevice::Instance->Limits.HasDepthBounds && GPUDevice::Instance->Limits.HasReadOnlyDepth;
    auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
    description.PS = shader->GetPS("PS_CopyBaseLighting");
    if (SeedState->Init(description)) return StageResult::Failed;
    description.BlendMode = BlendingMode::Add;
    description.BlendMode.RenderTargetWriteMask = BlendingMode::ColorWrite::RGB;
    description.DepthWriteEnable = false;
    description.DepthEnable = description.DepthBoundsEnable = DepthBounds;
    if (DirectionalStates.Create(description, shader, "PS_Directional")) return StageResult::Failed;
    description = GPUPipelineState::Description::DefaultNoDepth;
    description.BlendMode = BlendingMode::Add;
    description.BlendMode.RenderTargetWriteMask = BlendingMode::ColorWrite::RGB;
    description.VS = shader->GetVS("VS_Model");
    description.DepthEnable = true; description.DepthBoundsEnable = DepthBounds;
    description.CullMode = CullMode::Normal;
    if (LocalStates.Create(description, shader, "PS_LocalLight")) return StageResult::Failed;
    description.DepthFunc = ComparisonFunc::DefaultInv; description.CullMode = CullMode::Inverted;
    if (LocalInsideStates.Create(description, shader, "PS_LocalLight")) return StageResult::Failed;
    description.PS = shader->GetPS("PS_Sky");
    if (SkyInsideState->Init(description)) return StageResult::Failed;
    description.DepthFunc = ComparisonFunc::Default; description.CullMode = CullMode::Normal;
    if (SkyState->Init(description)) return StageResult::Failed;
    return StageResult::Completed;
}
