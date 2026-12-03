// Copyright (c) Wojciech Figat. All rights reserved.

#include "DeferredMaterialShader.h"
#include "Engine/Renderer/RendererV2/RendererTypes/LightEmissionRenderer.h"
#include "MaterialShaderFeatures.h"
#include "MaterialParams.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Graphics/RenderView.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPULimits.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Renderer/DrawCall.h"
#if USE_EDITOR
#include "Engine/Renderer/Lightmaps.h"
#endif

bool DeferredMaterialShader::CanUseLightmap() const
{
    return true;
}

bool DeferredMaterialShader::CanUseInstancing(const RenderContext& renderContext, InstancingHandler& handler) const
{
    handler = { SurfaceDrawCallHandler::GetHash, SurfaceDrawCallHandler::CanBatch, };
    return _instanced || renderContext.View.Pass == DrawPass::Depth;
}

void DeferredMaterialShader::Bind(BindParameters& params)
{
    auto context = params.GPUContext;
    auto& view = params.RenderContext.View;
    auto& drawCall = *params.DrawCall;
    Span<byte> cb(_cbData.Get(), _cbData.Count());
    int32 srv = EnumHasAnyFlags(_info.GetOutputFlags(), MaterialOutputFlags::Volume) ? 3 : 2;

    if(EnumHasAnyFlags(_info.FeaturesFlags,MaterialFeaturesFlags::LightProfile))
        LightEmissionRenderer::BindContext(context,Float3::One,1.f,Float3::Zero);
    // Setup features
    const bool useLightmap = _info.BlendMode == MaterialBlendMode::Opaque && LightmapFeature::Bind(params, cb, srv);
    if (_info.ShadingModel == MaterialShadingModel::CustomLit)
        ForwardShadingFeature::Bind(params, cb, srv);
    if(EnumHasAnyFlags(_info.FeaturesFlags,MaterialFeaturesFlags::MaterialRayQueries))SDFReflectionsFeature::Bind(params,cb,srv);

    // Setup parameters
    MaterialParameter::BindMeta bindMeta;
    bindMeta.Context = context;
    bindMeta.Constants = cb;
    bindMeta.Input = nullptr;
    bindMeta.Buffers = params.RenderContext.Buffers;
    bindMeta.CanSampleDepth = false;
    bindMeta.CanSampleGBuffer = false;
    MaterialParams::Bind(params.ParamsLink, bindMeta);
    BindVolumeParticleAttributes(params, bindMeta.Constants);
    context->BindSR(0, params.ObjectBuffer);

    // Bind skinning buffer
    const bool useSkinning = drawCall.Surface.Skinning != DrawCall::SkinningMode::None;
    const bool usePerBoneMotionBlur = drawCall.Surface.Skinning == DrawCall::SkinningMode::WithPrevBones;
    if (useSkinning)
    {
        context->BindSR(1, drawCall.Surface.SkinningBones->View());
    }

    // Bind constants
    if (_cb)
    {
        context->UpdateCB(_cb, _cbData.Get());
        context->BindCB(0, _cb);
    }

    if (BindVolumePipeline(params))
        return;

    // Select pipeline state based on current pass and render mode
    const bool cullShadowBackfaces = params.RenderContext.IsShadowPass && EnumHasAnyFlags(_info.FeaturesFlags, MaterialFeaturesFlags::ShadowBackfaceCulling);
    const CullMode depthCull = params.RenderContext.IsShadowPass ? (cullShadowBackfaces ? CullMode::Normal : CullMode::TwoSided) :
        (EnumHasAnyFlags(_info.FeaturesFlags, MaterialFeaturesFlags::MaterialSettings) ? _info.CullMode : CullMode::TwoSided);
    CullMode cullMode = view.Pass == DrawPass::Depth ? depthCull : _info.CullMode;
#if USE_EDITOR
    if (IsRunningRadiancePass)
        cullMode = CullMode::TwoSided;
#endif
    if (cullMode != CullMode::TwoSided && drawCall.WorldDeterminant)
    {
        // Invert culling when scale is negative
        cullMode = cullMode == CullMode::Normal ? CullMode::Inverted : CullMode::Normal;
    }
    const auto cache = params.Instanced ? &_cacheInstanced : &_cache;
    PipelineStateCache* psCache = cache->GetPS(view.Pass, useLightmap, useSkinning, usePerBoneMotionBlur, view.DepthPassDepthClip);
    ASSERT(psCache);
    if(params.RenderContext.IsMaterialShadingPass)
    {
        auto* closure=&_closureCache[useLightmap?2:useSkinning?1:0];
        if(!closure->Desc.PS)
        {
            auto desc=psCache->Desc;desc.DepthWriteEnable=false;
            if(desc.DepthFunc!=ComparisonFunc::Always)desc.DepthFunc=ComparisonFunc::DefaultEqual;
            closure->Init(desc);
        }
        psCache=closure;
    }
    GPUPipelineState* state = psCache->GetPS(this, cullMode);

    // Bind pipeline
    context->SetState(state);
    context->SetStencilRef(drawCall.StencilValue);
}

void DeferredMaterialShader::Unload()
{
    // Base
    MaterialShader::Unload();

    for(auto& cache:_closureCache)cache.Release();
    _cache.Release();
    _cacheInstanced.Release();
}

bool DeferredMaterialShader::Load()
{
    // TODO: support instancing when using ForwardShadingFeature
    _instanced = _info.BlendMode == MaterialBlendMode::Opaque && _info.ShadingModel != MaterialShadingModel::CustomLit;
    _drawModes = DrawPass::Depth | DrawPass::GBuffer | DrawPass::GlobalSurfaceAtlas | DrawPass::MotionVectors | DrawPass::Wireframe;
    bool failed = false;
    auto psDesc = GPUPipelineState::Description::Default;
    const bool wireframeNode=EnumHasAnyFlags(_info.FeaturesFlags,MaterialFeaturesFlags::WireframeNode);
    if(wireframeNode)
    {
        if(!GPUDevice::Instance->Limits.HasGeometryShaders)return true;
        psDesc.GS=_shader->GetGS("GS_MaterialWireframe");
        if(!psDesc.GS)return true;
    }
    psDesc.DepthWriteEnable = EnumHasNoneFlags(_info.FeaturesFlags, MaterialFeaturesFlags::DisableDepthWrite);
    psDesc.Wireframe = EnumHasAnyFlags(_info.FeaturesFlags, MaterialFeaturesFlags::Wireframe);
    psDesc.CullMode = _info.CullMode;
    if (EnumHasAnyFlags(_info.FeaturesFlags, MaterialFeaturesFlags::DisableDepthTest))
    {
        psDesc.DepthFunc = ComparisonFunc::Always;
        if (!psDesc.DepthWriteEnable)
            psDesc.DepthEnable = false;
    }

#if GPU_ALLOW_TESSELLATION_SHADERS
    // Check if use tessellation (both material and runtime supports it)
    const bool useTess = _info.TessellationMode != TessellationMethod::None && GPUDevice::Instance->Limits.HasTessellation;
    if (useTess)
    {
        psDesc.HS = _shader->GetHS("HS");
        psDesc.DS = _shader->GetDS("DS");
    }
#endif

    psDesc.StencilEnable = true;
    psDesc.StencilReadMask = 0;
    psDesc.StencilPassOp = StencilOperation::Replace;

    auto vs = _shader->GetVS("VS");
    auto vsInstanced = _shader->GetVS("VS", 1);
    auto vsSkinned = _shader->GetVS("VS_Skinned");
    auto vsSkinnedInstanced = _shader->GetVS("VS_Skinned", 2);
    failed |= vs == nullptr;
    failed |= vsInstanced == nullptr;
    failed |= vsSkinned == nullptr;
    failed |= vsSkinnedInstanced == nullptr;

    // GBuffer Pass
    psDesc.VS = vs;
    psDesc.PS = _shader->GetPS("PS_GBuffer");
    _cache.Default.Init(psDesc);
    psDesc.VS = vsInstanced;
    _cacheInstanced.Default.Init(psDesc);

    // GBuffer Pass with lightmap (USE_LIGHTMAP=1)
    psDesc.VS = vs;
    psDesc.PS = _shader->GetPS("PS_GBuffer", 1);
    _cache.DefaultLightmap.Init(psDesc);
    psDesc.VS = vsInstanced;
    _cacheInstanced.DefaultLightmap.Init(psDesc);

    // GBuffer Pass with skinning (USE_SKINNING=1)
    psDesc.VS = vsSkinned;
    psDesc.PS = _shader->GetPS("PS_GBuffer");
    _cache.DefaultSkinned.Init(psDesc);
    psDesc.VS = vsSkinnedInstanced;
    _cacheInstanced.DefaultSkinned.Init(psDesc);

    psDesc.StencilEnable = false;
    psDesc.StencilPassOp = StencilOperation::Keep;

#if GPU_ENABLE_DEVELOPMENT
    if (_shader->HasShader("PS_QuadOverdraw"))
    {
        // Quad Overdraw
        _drawModes |= DrawPass::QuadOverdraw;
        psDesc.VS = vs;
        psDesc.PS = _shader->GetPS("PS_QuadOverdraw");
        _cache.QuadOverdraw.Init(psDesc);
        psDesc.VS = vsInstanced;
        _cacheInstanced.QuadOverdraw.Init(psDesc);
        psDesc.VS = vsSkinned;
        _cache.QuadOverdrawSkinned.Init(psDesc);
        psDesc.VS = vsSkinnedInstanced;
        _cacheInstanced.QuadOverdrawSkinned.Init(psDesc);
    }

    // Wireframe
    psDesc.Wireframe = true;
    psDesc.DepthWriteEnable = false;
    psDesc.BlendMode = BlendingMode::AlphaBlend;
    psDesc.PS = GPUDevice::Instance->QuadShader->GetPS("PS_Wireframe");
    psDesc.VS = vs;
    _cache.Wireframe.Init(psDesc);
    psDesc.VS = vsInstanced;
    _cacheInstanced.Wireframe.Init(psDesc);
    psDesc.VS = vsSkinned;
    _cache.WireframeSkinned.Init(psDesc);
    psDesc.VS = vsSkinnedInstanced;
    _cacheInstanced.WireframeSkinned.Init(psDesc);
    psDesc.DepthWriteEnable = EnumHasNoneFlags(_info.FeaturesFlags, MaterialFeaturesFlags::DisableDepthWrite);
    psDesc.Wireframe = EnumHasAnyFlags(_info.FeaturesFlags, MaterialFeaturesFlags::Wireframe);
    psDesc.BlendMode = BlendingMode::Opaque;
#endif

    // Motion Vectors pass
    psDesc.DepthWriteEnable = false;
    psDesc.DepthEnable = true;
    psDesc.DepthFunc = ComparisonFunc::DefaultEqual;
    psDesc.VS = vs;
    psDesc.PS = _shader->GetPS("PS_MotionVectors");
    _cache.MotionVectors.Init(psDesc);
    psDesc.VS = vsInstanced;
    _cacheInstanced.MotionVectors.Init(psDesc);

    // Motion Vectors pass with skinning
    psDesc.VS = vsSkinned;
    _cache.MotionVectorsSkinned.Init(psDesc);
    psDesc.VS = vsSkinnedInstanced;
    _cacheInstanced.MotionVectorsSkinned.Init(psDesc);

    // Motion Vectors pass with skinning (with per-bone motion blur)
    psDesc.VS = _shader->GetVS("VS_Skinned", 1);
    _cache.MotionVectorsSkinnedPerBone.Init(psDesc);
    psDesc.VS = _shader->GetVS("VS_Skinned", 3);
    _cacheInstanced.MotionVectorsSkinnedPerBone.Init(psDesc);

    // Depth Pass
    psDesc.CullMode = CullMode::TwoSided;
    psDesc.DepthClipEnable = false;
    psDesc.DepthWriteEnable = true;
    psDesc.DepthEnable = true;
    psDesc.DepthFunc = ComparisonFunc::Default;
    psDesc.BlendMode.RenderTargetWriteMask = BlendingMode::ColorWrite::None;
#if GPU_ALLOW_TESSELLATION_SHADERS
    // Tessellated materials keep the hull and domain shaders in the depth pass so shadow maps see the displaced surface
    const bool useTessDepth = useTess;
#else
    const bool useTessDepth = false;
#endif
    if (!useTessDepth)
    {
        psDesc.HS = nullptr;
        psDesc.DS = nullptr;
    }
    GPUShaderProgramVS* instancedDepthPassVS;
    if (wireframeNode || useTessDepth || EnumHasAnyFlags(_info.UsageFlags, MaterialUsageFlags::UseMask | MaterialUsageFlags::UsePositionOffset))
    {
        // Materials with masking need full vertex buffer to get texcoord used to sample textures for per pixel masking.
        // Materials with world pos offset need full VB to apply offset using texcoord etc.
        // Tessellated materials need the full vertex output to feed the hull shader.
        psDesc.VS = vs;
        instancedDepthPassVS = vsInstanced;
        psDesc.PS = _shader->GetPS("PS_Depth");
    }
    else
    {
        psDesc.VS = _shader->GetVS("VS_Depth");
        instancedDepthPassVS = _shader->GetVS("VS_Depth", 1);
        psDesc.PS = nullptr;
    }
    _cache.Depth.Init(psDesc);
    psDesc.DepthClipEnable = true;
    _cache.DepthClipped.Init(psDesc);
    psDesc.DepthClipEnable = false;
    psDesc.VS = instancedDepthPassVS;
    _cacheInstanced.Depth.Init(psDesc);
    psDesc.DepthClipEnable = true;
    _cacheInstanced.DepthClipped.Init(psDesc);
    psDesc.DepthClipEnable = false;

    // Depth Pass with skinning
    psDesc.VS = vsSkinned;
    _cache.DepthSkinned.Init(psDesc);
    psDesc.DepthClipEnable = true;
    _cache.DepthClippedSkinned.Init(psDesc);
    psDesc.DepthClipEnable = false;
    psDesc.VS = vsSkinnedInstanced;
    _cacheInstanced.DepthSkinned.Init(psDesc);
    psDesc.DepthClipEnable = true;
    _cacheInstanced.DepthClippedSkinned.Init(psDesc);
    psDesc.DepthClipEnable = false;

    return failed;
}
