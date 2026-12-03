// Copyright (c) Wojciech Figat. All rights reserved.
#include "../VolumeShadowRenderer.h"
#include "../MaterialVolumeRenderer.h"
#include "../RPFlaxSpatialData.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Content/Assets/Model.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Profiler/Profiler.h"
#include "Engine/Particles/ParticleEmitter.h"
#include "Engine/Particles/Particles.h"

namespace
{
bool CanShadowVisibleReceivers(const BoundingBox& bounds, const RenderLightData& light, const BoundingFrustum& receiver)
{
    const auto center = bounds.GetCenter();
    const auto extent = bounds.GetSize() * .5;
    for (int32 i = 0; i < 6; i++)
    {
        const auto plane = receiver.GetPlane(i);
        const Vector3 normal(plane.Normal);
        const auto support = Math::Abs(normal.X) * extent.X + Math::Abs(normal.Y) * extent.Y + Math::Abs(normal.Z) * extent.Z;
        const auto maximum = Vector3::Dot(normal, center) + support + plane.D;
        if (maximum >= -.5) continue;
        // If every possible shadow ray remains outside this receiver plane,
        // the off-screen caster cannot affect any pixel in this view.
        if (light.IsDirectionalLight)
        {
            if (Vector3::Dot(normal, Vector3(light.Direction)) <= 0) return false;
        }
        else if (Vector3::Dot(normal, center - Vector3(light.Position)) + support <= 0) return false;
    }
    return true;
}
}

VolumeShadowRenderer::VolumeShadowRenderer()
    : Descriptors(32, PixelFormat::R32G32B32A32_Float, false, TEXT("Volume shadow bounds"))
{
}
VolumeShadowRenderer::~VolumeShadowRenderer()
{
    SAFE_DELETE_GPU_RESOURCE(Atlas);
    SAFE_DELETE_GPU_RESOURCE(Scratch);
    SAFE_DELETE_GPU_RESOURCE(Emission);
}
void VolumeShadowRenderer::Clear()
{
    Count = Dropped = 0;
    LightStrengths.Clear();
    Descriptors.Clear();
}
float VolumeShadowRenderer::GetStrength(const Guid& id) const
{
    const auto* value = Count ? LightStrengths.TryGet(id) : nullptr;
    return value ? *value : 0;
}
void VolumeShadowRenderer::Build(const Array<IRenderPipelineDataProxy*>& objects, RenderContext& main, const Array<RenderLightData*>& lights,
                                 int32 resolution, int32 samples, int32 maxCasters, float distance)
{
    Clear();
    if (lights.IsEmpty() || distance <= 0 || maxCasters <= 0) return;
    resolution = Math::Clamp(resolution, 16, 64);
    samples = Math::Clamp(samples, 4, 64);
    maxCasters = Math::Clamp(maxCasters, 1, 32);
    struct Caster { IRenderPipelineDataProxy* Proxy; BoundingBox Bounds; float Distance; bool Particles; };
    Array<Caster> casters;
    const auto addCaster = [&](IRenderPipelineDataProxy* proxy, const BoundingBox& bounds, bool particles)
    {
        const float dst = Float3::Distance(Float3::Clamp(main.View.Position, bounds.Minimum, bounds.Maximum), main.View.Position);
        if (dst > distance) return;
        bool relevant = false;
        for (auto* light : lights)
            if ((light->IsDirectionalLight || Float3::Distance(Float3::Clamp(light->Position, bounds.Minimum, bounds.Maximum), light->Position) < static_cast<RenderLocalLightData*>(light)->Radius) &&
                CanShadowVisibleReceivers(bounds, *light, main.View.Frustum))
            { relevant = true; break; }
        if (!relevant) return;
        Caster caster = {proxy, bounds, dst, particles};
        int32 at = 0;
        while (at < casters.Count() && casters[at].Distance <= dst) at++;
        casters.Insert(at, caster);
        if (casters.Count() > maxCasters) { casters.RemoveLast(); Dropped++; }
    };
    RenderContext gather;
    gather.Buffers = main.Buffers;
    gather.Task = main.Task;
    gather.View = main.View;
    gather.View.IsCullingDisabled = true;
    gather.List = RenderList::GetFromPool();
    for (auto* proxy : objects)
    {
        // One bounded shadow field per effect, rather than one allocation per
        // particle. Off-screen particles can still cast onto visible receivers.
        if (auto* geometry = proxy ? dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()) : nullptr)
        {
            if (!geometry->IsVisible(main.Task)) continue;
            gather.List->VolumetricFogParticles.Clear();
            geometry->SubmitVolumes(gather);
            BoundingBox bounds = BoundingBox::Empty;
            bool found = false;
            for (const auto& draw : gather.List->VolumetricFogParticles)
            {
                if (!draw.Material || !draw.Material->IsSurface() || EnumHasNoneFlags(draw.Material->GetInfo().GetOutputFlags(), MaterialOutputFlags::Volume) ||
                    EnumHasAnyFlags(draw.Material->GetInfo().FeaturesFlags, MaterialFeaturesFlags::DisableShadows)) continue;
                const auto* buffer = draw.Particle.Particles;
                auto* model = Particles::GetVolumeModel(draw);
                const float padding = Particles::GetVolumeBlendRadius(draw);
                const Float3 extent(draw.Particle.VolumetricFog.Radius + padding);
                BoundingBox sphere(draw.Particle.VolumetricFog.Position - extent,
                                   draw.Particle.VolumetricFog.Position + extent);
                if (model)
                {
                    bool meshFound = false;
                    for (int32 index = 0; buffer && index < buffer->CPU.Count; index++)
                    {
                        BoundingBox particle;
                        if (!Particles::GetVolumeParticleBounds(draw.Particle.Particles, index, model, draw.World, particle)) continue;
                        if (meshFound) sphere.Merge(particle); else sphere = particle;
                        meshFound = true;
                    }
                    if (!meshFound) continue;
                    sphere.Minimum -= Float3(padding);
                    sphere.Maximum += Float3(padding);
                }
                if (found) bounds.Merge(sphere); else bounds = sphere;
                found = true;
            }
            if (found) addCaster(proxy, bounds, true);
            continue;
        }
        auto* source = proxy ? dynamic_cast<IRenderPipelineMeshDataProxy*>(proxy->GetSourceProxy()) : nullptr;
        auto* transform = source ? dynamic_cast<RPFlaxTransform*>(source->GetWorldTransform()) : nullptr;
        if (!transform || !source->IsVisible(main.Task)) continue;
        BoundingBox bounds = BoundingBox::Empty;
        bool found = false;
        for (int32 i = 0; i < source->GetMeshCount(); i++)
        {
            const auto* mesh = source->GetMesh(i);
            auto* material = source->GetMaterial(i);
            if (!mesh || !mesh->IsInitialized() || !material || !material->IsReady() ||
                !material->IsSurface() || EnumHasNoneFlags(material->GetInfo().GetOutputFlags(), MaterialOutputFlags::Volume) ||
                EnumHasAnyFlags(material->GetInfo().FeaturesFlags, MaterialFeaturesFlags::DisableShadows) ||
                !source->CanCastShadow(i, main.View.IsOfflinePass)) continue;
            if (!found) bounds = mesh->GetBox();
            else bounds.Merge(mesh->GetBox());
            found = true;
        }
        if (!found) continue;
        const auto* field = source->GetSDF();
        const bool residentField = field && field->Texture && field->Texture->IsAllocated() && field->Texture->ResidentMipLevels() > 0 && field->MaxDistance > 0;
        const bool boxField = source->GetMeshCount() == 1 && source->GetMesh(0)->GetModel()->GetPath().EndsWith(TEXT("SimpleBox.flax"), StringSearchCase::IgnoreCase);
        if (!residentField && !boxField) continue;
        Matrix world;
        auto relative = transform->Value;
        relative.Translation -= main.View.Origin;
        relative.GetWorld(world);
        if (Math::Abs(world.GetDeterminant()) <= ZeroTolerance) continue;
        BoundingBox::Transform(bounds, world, bounds);
        addCaster(proxy, bounds, false);
    }
    RenderList::ReturnToPool(gather.List);
    if (casters.IsEmpty()) return;
    PROFILE_GPU_CPU("Volume Shadow Density");
    auto* gpu = GPUDevice::Instance->GetMainContext();
    const auto ensure = [](GPUTexture*& texture, const GPUTextureDescription& desc, const Char* name)
    {
        if (texture && texture->GetDescription() == desc) return true;
        if (!texture) texture = GPUDevice::Instance->CreateTexture(name);
        return !texture->Init(desc);
    };
    // Allocate only the selected casters, with explicit bounds on the VRAM cost.
    const int32 depth = resolution * casters.Count();
    if (!ensure(Atlas, GPUTextureDescription::New3D(resolution, resolution, depth, PixelFormat::R16G16B16A16_Float, GPUTextureFlags::ShaderResource), TEXT("Volume shadow density")) ||
        !ensure(Scratch, GPUTextureDescription::New3D(resolution, resolution, resolution, PixelFormat::R16G16B16A16_Float), TEXT("Volume shadow scratch")) ||
        !ensure(Emission, GPUTextureDescription::New3D(resolution, resolution, resolution, PixelFormat::R11G11B10_Float), TEXT("Volume shadow emission scratch"))) return;
    Atlas->SetResidentMipLevels(1);
    Descriptors.Write(Float4(0, (float)samples, (float)resolution, 1.0f / depth));
    RenderContext capture;
    capture.Buffers = main.Buffers;
    capture.Task = main.Task;
    capture.List = RenderList::GetFromPool();
    MaterialVolumeRenderer renderer;
    for (const auto& caster : casters)
    {
        auto bounds = caster.Bounds;
        const Float3 padding = Float3::Max(bounds.GetSize() / (float)(resolution - 2), Float3(0.01f));
        bounds.Minimum -= padding;
        bounds.Maximum += padding;
        const Float3 size = bounds.GetSize();
        const Float3 eye(bounds.GetCenter().X, bounds.GetCenter().Y, bounds.Minimum.Z - 1);
        Matrix view, projection;
        Matrix::LookAt(eye, eye + Float3::Forward, Float3::Up, view);
        Matrix::Ortho(size.X, size.Y, 1, size.Z + 1, projection);
        capture.View = main.View;
        capture.View.SetUp(view, projection);
        capture.View.Position = eye;
        capture.View.Direction = Float3::Forward;
        capture.View.Near = 1;
        capture.View.Far = size.Z + 1;
        capture.List->Setup.UseTemporalAAJitter = false;
        capture.View.Prepare(capture);
        // A wide cloud has a perfectly invertible orthographic projection
        // whose determinant can fall below Matrix::Invert's absolute cutoff.
        // Invert the known diagonal/translation form exactly; a zero IVP
        // otherwise turns world-space noise and boundary fades into NaNs.
        auto& inverseProjection = capture.View.IP;
        inverseProjection = Matrix::Identity;
        inverseProjection.M11 = 1.0f / projection.M11;
        inverseProjection.M22 = 1.0f / projection.M22;
        inverseProjection.M33 = 1.0f / projection.M33;
        inverseProjection.M41 = -projection.M41 / projection.M11;
        inverseProjection.M42 = -projection.M42 / projection.M22;
        inverseProjection.M43 = -projection.M43 / projection.M33;
        Matrix::Multiply(inverseProjection, capture.View.IV, capture.View.IVP);
        capture.View.ScreenSize = Float4((float)resolution, (float)resolution, 1.0f/resolution, 1.0f/resolution);
        Array<IRenderPipelineDataProxy*> single;
        single.Add(caster.Proxy);
        renderer.Collect(single, capture, capture.View.Far, true);
        if (caster.Particles)
        {
            capture.View.IsCullingDisabled = true;
            capture.List->VolumetricFogParticles.Clear();
            static_cast<IRenderPipelineGeometryDataProxy*>(caster.Proxy->GetSourceProxy())->SubmitVolumes(capture);
            renderer.CollectParticles(capture, capture.View.Far, true);
        }
        if (!renderer.HasVolumes()) continue;
        gpu->ResetRenderTarget();
        gpu->ResetSR();
        gpu->Clear(Scratch->ViewVolume(), Color::Transparent);
        gpu->Clear(Emission->ViewVolume(), Color::Transparent);
        const float step = size.Z / resolution;
        renderer.Render(capture, Scratch, Emission, Float4(step, 1/step, -1/step, 1.0f/resolution), Float4(1,1,0,0), resolution);
        gpu->CopyTexture(Atlas, 0, 0, 0, Count * resolution, Scratch, 0);
        Descriptors.Write(Float4(bounds.Minimum, (float)(Count * resolution)));
        Descriptors.Write(Float4(Float3::One / size, 0));
        Count++;
    }
    RenderList::ReturnToPool(capture.List);
    if (Count)
    {
        // Patch the header only after successful material captures.
        ((Float4*)Descriptors.Data.Get())[0].X = (float)Count;
        Descriptors.Flush(gpu);
        for (auto* light : lights) LightStrengths[light->ID] = Math::Saturate(light->ShadowsStrength);
    }
}
