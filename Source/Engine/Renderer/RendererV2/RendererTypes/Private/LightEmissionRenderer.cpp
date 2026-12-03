// Copyright (c) Wojciech Figat. All rights reserved.
#include "../LightEmissionRenderer.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Content/Assets/MaterialInstance.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Engine/Time.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/RendererV2/RenderPipeline.h"
#include "Engine/Engine/EngineService.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Renderer/DrawCall.h"
#include "Engine/Renderer/RenderList.h"

namespace
{
GPUConstantBuffer* ProfileContext = nullptr;
struct EmissionEntry
{
    AssetReference<MaterialBase> Material;
    Guid LightID;
    Float3 Color = Float3::One, Position = Float3::Zero;
    float Power = 1;
    Array<AssetReference<Asset>> Sources;
    GPUTexture* Texture = nullptr;
    uint64 LastFrame = 0;
    uint64 CheckedFrame = MAX_uint64;
    uint32 Signature = 0, Bakes = 0;
    bool Dirty = true;
    void Changed(Asset*)
    {
        Dirty = true;
    }
    explicit EmissionEntry(MaterialBase* material) : Material(material)
    {
        RefreshSources();
    }
    void RefreshSources()
    {
        Array<Asset*> sources;
        for (auto* current = Material.Get(); current;)
        {
            if (sources.Contains(current))
                break;
            sources.Add(current);
            auto* instance = dynamic_cast<MaterialInstance*>(current);
            current = instance ? instance->GetBaseMaterial() : nullptr;
        }
        for (const auto& parameter : Material->Params)
        {
            auto value = Material->GetParameterValue(parameter.GetName());
            if (value.Type.Type == VariantType::Asset && value.AsAsset && !sources.Contains(value.AsAsset))
                sources.Add(value.AsAsset);
        }
        bool same = sources.Count() == Sources.Count();
        if (same)
            for (int i = 0; i < sources.Count(); i++)
                same &= sources[i] == Sources[i].Get();
        if (same)
            return;
        for (auto& source : Sources)
        {
            if (!source)
                continue;
            source->Loaded.Unbind<EmissionEntry, &EmissionEntry::Changed>(this);
            source->Reloading.Unbind<EmissionEntry, &EmissionEntry::Changed>(this);
        }
        Sources.Clear();
        for (auto* source : sources)
        {
            Sources.Add(source);
            source->Loaded.Bind<EmissionEntry, &EmissionEntry::Changed>(this);
            source->Reloading.Bind<EmissionEntry, &EmissionEntry::Changed>(this);
        }
        Dirty = true;
    }
    ~EmissionEntry()
    {
        for (auto& source : Sources)
        {
            if (!source)
                continue;
            source->Loaded.Unbind<EmissionEntry, &EmissionEntry::Changed>(this);
            source->Reloading.Unbind<EmissionEntry, &EmissionEntry::Changed>(this);
        }
        if (Texture)
            Texture->DeleteObject();
    }
};
Array<EmissionEntry*> Entries;
class EmissionService final : public EngineService
{
public:
    EmissionService() : EngineService(TEXT("LightEmission"), 30)
    {
    }
    void Dispose() override
    {
        for (auto* entry : Entries)
            Delete(entry);
        Entries.Clear();
        SAFE_DELETE_GPU_RESOURCE(ProfileContext);
    }
} Service;

bool Bake(EmissionEntry& entry)
{
    auto* material = entry.Material.Get();
    auto* shader = material->GetShader();
    auto* vs = shader ? shader->GetVS("VS_LightProfile") : nullptr;
    auto* ps = shader ? shader->GetPS("PS_LightProfile") : nullptr;
    if (!vs || !ps)
        return false;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    auto* state = GPUDevice::Instance->CreatePipelineState();
    auto desc = GPUPipelineState::Description::Default;
    desc.VS = vs;
    desc.PS = ps;
    desc.DepthEnable = false;
    desc.DepthWriteEnable = false;
    desc.CullMode = CullMode::TwoSided;
    if (state->Init(desc))
    {
        state->DeleteObject();
        return false;
    }
    if (!entry.Texture)
    {
        entry.Texture = GPUDevice::Instance->CreateTexture(TEXT("Light shader directional emission"));
        if (entry.Texture->Init(GPUTextureDescription::New2D(256, 128, PixelFormat::R16G16B16A16_Float)))
        {
            entry.Texture->DeleteObject();
            entry.Texture = nullptr;
            state->DeleteObject();
            return false;
        }
    }
    RenderContext context;
    context.List = RenderList::GetFromPool();
    context.View.Pass = DrawPass::GBuffer;
    context.View.SetUp(Matrix::Identity, Matrix::Identity);
    context.View.Position = Float3::Zero;
    context.View.ScreenSize = Float4(256, 128, 1.f / 256, 1.f / 128);
    DrawCall draw = {};
    draw.Material = material;
    draw.World = draw.Surface.PrevWorld = Matrix::Identity;
    draw.Surface.GeometrySize = Float3::One;
    draw.ObjectRadius = 1;
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    IMaterial::BindParameters bind(gpu, context, draw);
    if(!EnumHasAnyFlags(material->GetInfo().FeaturesFlags,MaterialFeaturesFlags::SceneTime))
        bind.Time = bind.ScaledTime = 0;
    bind.BindViewData();
    bind.BindDrawData();
    material->Bind(bind);
    LightEmissionRenderer::BindContext(gpu, entry.Color, entry.Power, entry.Position);
    gpu->SetRenderTarget(nullptr, entry.Texture->View());
    gpu->SetViewportAndScissors(256.f, 128.f);
    gpu->SetState(state);
    gpu->DrawInstanced(3, 1);
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    RenderList::ReturnToPool(context.List);
    state->DeleteObject();
    entry.Bakes++;
    return true;
}
GPUTexture* Ensure(MaterialBase* material, const RenderLocalLightData& light)
{
    if (!material)
        return nullptr;
    const auto flags = material->GetInfo().FeaturesFlags;
    const auto dependencies=flags & (MaterialFeaturesFlags::LightInfoColor|MaterialFeaturesFlags::LightInfoPower|MaterialFeaturesFlags::LightInfoPosition);
    const Guid key=dependencies!=MaterialFeaturesFlags::None?light.ID:Guid::Empty;
    EmissionEntry* entry = nullptr;
    for (auto* candidate : Entries)
        if (candidate->Material == material && candidate->LightID == key)
        {
            entry = candidate;
            break;
        }
    // Keep the last valid distribution while an edited shader recompiles.
    if (!material->IsReady())
    {
        if (entry)
            entry->LastFrame = Engine::FrameCount;
        return entry ? entry->Texture : nullptr;
    }
    if (!EnumHasAnyFlags(material->GetInfo().FeaturesFlags, MaterialFeaturesFlags::LightProfile))
        return nullptr;
    if (!entry)
    {
        entry = New<EmissionEntry>(material);
        entry->LightID=key;
        Entries.Add(entry);
    }
    entry->LastFrame = Engine::FrameCount;
    if (entry->CheckedFrame == Engine::FrameCount && !entry->Dirty)
        return entry->Texture;
    entry->CheckedFrame = Engine::FrameCount;
    entry->RefreshSources();
    uint32 signature = GetHash(material->GetShader());
    if(EnumHasAnyFlags(flags,MaterialFeaturesFlags::SceneTime))
    {
        signature=signature*16777619u^GetHash(IMaterial::BindParameters::GetSceneTimeSeconds());
        if(auto* pipeline=Renderer::GetPipeline())signature=signature*16777619u^GetHash(pipeline->SceneFrameRate);
    }
    entry->Color=light.EmissionColor;entry->Power=light.EmissionPower;entry->Position=light.EmissionPosition;
    if(EnumHasAnyFlags(flags,MaterialFeaturesFlags::LightInfoColor))signature=signature*16777619u^GetHash(entry->Color);
    if(EnumHasAnyFlags(flags,MaterialFeaturesFlags::LightInfoPower))signature=signature*16777619u^GetHash(entry->Power);
    if(EnumHasAnyFlags(flags,MaterialFeaturesFlags::LightInfoPosition))signature=signature*16777619u^GetHash(entry->Position);
    for (const auto& parameter : material->Params)
        signature = signature * 16777619u ^ GetHash(material->GetParameterValue(parameter.GetName()));
    if (entry->Dirty || signature != entry->Signature)
    {
        if (!Bake(*entry))
            return entry->Texture;
        entry->Signature = signature;
        entry->Dirty = false;
    }
    return entry->Texture;
}
} // namespace
void LightEmissionRenderer::BindContext(GPUContext* context,const Float3& color,float power,const Float3& position)
{
    if(!ProfileContext)ProfileContext=GPUDevice::Instance->CreateConstantBuffer(32,TEXT("Light profile context"));
    struct Data{Float3 Color;float Power;Float3 Position;float Padding;} data={color,power,position,0};
    context->UpdateCB(ProfileContext,&data);context->BindCB(3,ProfileContext);
}
void LightEmissionRenderer::Prepare(RenderList& list)
{
    for (int i = Entries.Count() - 1; i >= 0; i--)
        if (Engine::FrameCount > Entries[i]->LastFrame + 120)
        {
            Delete(Entries[i]);
            Entries.RemoveAt(i);
        }
    auto prepare=[](RenderLocalLightData& light)
    {
        light.EmissionTexture=Ensure(light.EmissionMaterial,light);
        if(!light.EmissionTexture||!light.EmissionMaterial)return;
        const auto flags=light.EmissionMaterial->GetInfo().FeaturesFlags;
        // Properties explicitly read by the graph are applied there, once.
        if(EnumHasAnyFlags(flags,MaterialFeaturesFlags::LightInfoColor|MaterialFeaturesFlags::LightInfoPower))
            light.Color=(EnumHasAnyFlags(flags,MaterialFeaturesFlags::LightInfoColor)?Float3::One:light.EmissionColor)*
                (EnumHasAnyFlags(flags,MaterialFeaturesFlags::LightInfoPower)?1.f:light.EmissionPower)*light.EmissionScale;
    };
    for (auto& light : list.PointLights)prepare(light);
    for (auto& light : list.SpotLights)prepare(light);
}
void LightEmissionRenderer::Invalidate(MaterialBase* material)
{
    for (auto* entry : Entries)
        if (entry->Material == material)
            entry->Dirty = true;
}
GPUTexture* LightEmissionRenderer::GetTexture(MaterialBase* material)
{
    for (auto* entry : Entries)
        if (entry->Material == material)
            return entry->Texture;
    return nullptr;
}
uint32 LightEmissionRenderer::GetBakeCount(MaterialBase* material)
{
    for (auto* entry : Entries)
        if (entry->Material == material)
            return entry->Bakes;
    return 0;
}
