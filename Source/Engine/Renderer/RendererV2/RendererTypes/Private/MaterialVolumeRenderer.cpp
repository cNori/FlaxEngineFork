// Copyright (c) Wojciech Figat. All rights reserved.
#include "../MaterialVolumeRenderer.h"
#include "../RPFlaxSpatialData.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Content/Assets/Model.h"
#include "Engine/Graphics/Graphics.h"
#include "Engine/Graphics/Materials/MaterialVolumeParticleData.h"
#include "Engine/Particles/Graph/CPU/ParticleEmitterGraph.CPU.h"
#include "Engine/Particles/Particles.h"
#include "Engine/Particles/ParticleEmitter.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Renderer/RendererPass.h"
#include "Engine/Engine/Engine.h"
#include <algorithm>

GPU_CB_STRUCT(MaterialVolumeData {
    Matrix InverseViewProjection;
    Matrix WorldToLocal;
    Float3 GridSize;
    uint32 FirstSlice;
    Float4 SliceParameters;
    Float3 LocalMinimum;
    uint32 LastSlice;
    Float3 LocalSize;
    uint32 Samples;
    Float3 FieldMul;
    float FieldDistanceScale;
    Float3 FieldAdd;
    uint32 FieldType;
    Float4 ViewUV;
    Matrix ParticleWorld;
    uint32 ParticleStride;
    uint32 ParticleIndex;
    uint32 ParticleCount;
    uint32 ParticlePositionOffset;
    uint32 ParticleRotationOffset;
    uint32 ParticleScaleOffset;
    uint32 ParticleRecordOffset;
    uint32 ParticleTreeOffset;
    float ParticleBlendRadius;
    uint32 ParticleTreeNodes;
    uint32 ParticleMaterialContributors;
    float BasePhaseG;
    Matrix ParticleWorldInverse;
    Matrix ParticleMaterialWorld;
    Matrix ParticleMaterialWorldInverse;
    Float3 ParticleMeshMinimum;
    uint32 ParticleMeshType;
    Float3 ParticleMeshSize;
    uint32 ParticleMeshPadding;
    Float3 ParticleGroupCenter;
    uint32 ParticleGroupPadding;
});

namespace
{
struct ParticleBoundsItem
{
    BoundingBox Box;
    uint32 Particle;
};
struct ParticleBoundsNode
{
    Float3 Minimum;
    uint32 Escape;
    Float3 Maximum;
    uint32 Particle;
};
static_assert(sizeof(ParticleBoundsNode) == 32, "Particle bounds node layout");
void BuildParticleBounds(Array<ParticleBoundsItem>& items, int32 begin, int32 end, Array<ParticleBoundsNode>& nodes)
{
    const int32 node = nodes.Count();
    nodes.Add(ParticleBoundsNode());
    BoundingBox box = items[begin].Box;
    BoundingBox centers(box.GetCenter(), box.GetCenter());
    for (int32 i = begin + 1; i < end; i++)
    {
        box.Merge(items[i].Box);
        const auto center = items[i].Box.GetCenter();
        centers.Merge(BoundingBox(center, center));
    }
    uint32 particle = MAX_uint32;
    if (end - begin == 1) particle = items[begin].Particle;
    else
    {
        const auto size = centers.GetSize();
        const int axis = size.X > size.Y ? (size.X > size.Z ? 0 : 2) : (size.Y > size.Z ? 1 : 2);
        const int middle = (begin + end) / 2;
        std::nth_element(items.Get() + begin, items.Get() + middle, items.Get() + end,
            [axis](const ParticleBoundsItem& a, const ParticleBoundsItem& b)
            {
                const auto x = a.Box.GetCenter().Raw[axis], y = b.Box.GetCenter().Raw[axis];
                return x == y ? a.Particle < b.Particle : x < y;
            });
        BuildParticleBounds(items, begin, middle, nodes);
        BuildParticleBounds(items, middle, end, nodes);
    }
    nodes[node] = {Float3(box.Minimum), (uint32)nodes.Count(), Float3(box.Maximum), particle};
}
}

MaterialVolumeRenderer::~MaterialVolumeRenderer()
{
    SAFE_DELETE_GPU_RESOURCE(ParticleUnionBuffer);
}

void MaterialVolumeRenderer::Collect(const Array<IRenderPipelineDataProxy*>& objects, RenderContext& context, float maximumDistance)
{
    Collect(objects, context, maximumDistance, false);
}

void MaterialVolumeRenderer::Collect(const Array<IRenderPipelineDataProxy*>& objects, RenderContext& context, float maximumDistance, bool shadowCasters)
{
    HadVolumes = Volumes.HasItems();
    Volumes.Clear();
    Distance = 0;
    MissingFields = 0;
    const float limit = Math::Min(context.View.Far, maximumDistance);
    if (limit <= context.View.Near) return;
    for (auto* proxy : objects)
    {
        auto* source = proxy ? dynamic_cast<IRenderPipelineMeshDataProxy*>(proxy->GetSourceProxy()) : nullptr;
        auto* transform = source ? dynamic_cast<RPFlaxTransform*>(source->GetWorldTransform()) : nullptr;
        if (!transform || !source->IsVisible(context.Task))
            continue;
        Matrix world;
        auto relative = transform->Value;
        relative.Translation -= context.View.Origin;
        relative.GetWorld(world);
        if (Math::Abs(world.GetDeterminant()) <= ZeroTolerance)
            continue;
        bool sharedFieldAdded = false;
        for (int i = 0; i < source->GetMeshCount(); i++)
        {
            const auto* mesh = source->GetMesh(i);
            auto* material = source->GetMaterial(i);
            if (!mesh || !mesh->IsInitialized() || !material || !material->IsReady() || !material->IsSurface() ||
                EnumHasNoneFlags(material->GetInfo().GetOutputFlags(), MaterialOutputFlags::Volume) ||
                !material->GetShader()->HasShader("PS_MaterialVolume"))
                continue;
            if (shadowCasters && (!source->CanCastShadow(i, context.View.IsOfflinePass) ||
                EnumHasAnyFlags(material->GetInfo().FeaturesFlags, MaterialFeaturesFlags::DisableShadows))) continue;
            bool sharedMedium = true;
            BoundingBox localBounds = mesh->GetBox();
            for (int section = 0; section < source->GetMeshCount(); section++)
            {
                sharedMedium &= source->GetMaterial(section) == material;
                if (shadowCasters) sharedMedium &= source->CanCastShadow(section, context.View.IsOfflinePass);
                if (const auto* part = source->GetMesh(section)) localBounds.Merge(part->GetBox());
            }
            const auto* field = sharedMedium ? source->GetSDF() : nullptr;
            const bool textureField = field && field->Texture && field->Texture->IsAllocated() && field->Texture->ResidentMipLevels() > 0 && field->MaxDistance > 0;
            const bool boxField = source->GetMeshCount() == 1 && mesh->GetModel()->GetPath().EndsWith(TEXT("SimpleBox.flax"), StringSearchCase::IgnoreCase);
            if (!textureField && !boxField)
            {
                // A missing SDF cannot silently turn an arbitrary mesh into its
                // bounding box. The editor exposes this count to diagnose it.
                MissingFields++;
                continue;
            }
            if (sharedFieldAdded) continue;
            BoundingBox bounds;
            BoundingBox::Transform(localBounds, world, bounds);
            if (!context.View.Frustum.Intersects(bounds)) continue;
            BoundingBox viewBounds;
            BoundingBox::Transform(bounds, context.View.View, viewBounds);
            if (viewBounds.Maximum.Z < context.View.Near || viewBounds.Minimum.Z > limit) continue;
            RenderPipelineVolumeDefinition volume = {};
            volume.Hull = mesh;
            volume.MinimumScale = world.GetScaleVector().GetAbsolute().MinValue();
            volume.Bounds = bounds;
            volume.HasAnalyticBox = !textureField && boxField;
            if (textureField)
            {
                volume.Field = *field;
                volume.HasField = true;
            }
            // A model field merges its sections: integrate that field once,
            // independent of the section count and triangle tessellation.
            sharedFieldAdded = true;
            auto& draw = volume.Draw;
            draw.Material = material;
            draw.InstanceCount = 1;
            draw.World = draw.Surface.PrevWorld = world;
            draw.Surface.GeometrySize = localBounds.GetSize();
            draw.WorldDeterminant = world.GetDeterminant() < 0 ? 1 : 0;
            draw.PerInstanceRandom = source->GetPerInstanceRandom();
            draw.ObjectPosition = world.GetTranslation();
            volume.LocalBounds = localBounds;
            volume.DepthBounds = Float2(Math::Max(context.View.Near, viewBounds.Minimum.Z), Math::Min(limit, viewBounds.Maximum.Z));
            Volumes.Add(volume);
            Distance = Math::Max(Distance, volume.DepthBounds.Y);
        }
    }
}

void MaterialVolumeRenderer::CollectParticles(RenderContext& context, float maximumDistance, bool shadowCasters)
{
    const float limit = Math::Min(context.View.Far, maximumDistance);
    auto& particles = context.List->VolumetricFogParticles;
    for (int32 i = particles.Count() - 1; i >= 0; i--)
    {
        const auto source = particles[i];
        auto* material = source.Material;
        if (!material || !material->IsSurface() || EnumHasNoneFlags(material->GetInfo().GetOutputFlags(), MaterialOutputFlags::Volume))
            continue; // Preserve the legacy fog-material route.
        if (i + 1 < particles.Count()) particles[i] = particles[particles.Count() - 1];
        particles.Resize(particles.Count() - 1);
        if (!material->IsReady() || !material->GetShader()->HasShader("PS_MaterialVolumeParticle") ||
            (shadowCasters && EnumHasAnyFlags(material->GetInfo().FeaturesFlags, MaterialFeaturesFlags::DisableShadows)) || limit <= context.View.Near)
            continue;
        auto* buffer = source.Particle.Particles;
        auto* model = Particles::GetVolumeModel(source);
        RenderPipelineVolumeDefinition volume = {};
        volume.Draw.Material = material;
        volume.Draw.InstanceCount = 1;
        volume.Draw.PerInstanceRandom = source.PerInstanceRandom;
        volume.Particles = buffer;
        volume.ParticleIndex = source.Particle.VolumetricFog.ParticleIndex;
        volume.ParticleWorld = source.World;
        volume.ParticleMaterialWorld = source.World;
        if (source.Particle.VolumetricFog.HasMaterialTransform)
        {
            const auto& fog = source.Particle.VolumetricFog;
            Transform(Vector3(fog.MaterialPosition), Quaternion(fog.MaterialRotation.X, fog.MaterialRotation.Y, fog.MaterialRotation.Z, fog.MaterialRotation.W), fog.MaterialScale).GetWorld(volume.ParticleMaterialWorld);
        }

        volume.HasAnalyticSphere = true; // Carries the particle stream in the shared material binding.
        if (model)
        {
            if (!model || !model->IsLoaded() || model->LODs.IsEmpty()) { MissingFields++; continue; }
            const auto& field = model->SDF;
            const bool resident = field.Texture && field.Texture->IsAllocated() && field.Texture->ResidentMipLevels() > 0 && field.MaxDistance > 0;
            const bool box = model->GetPath().EndsWith(TEXT("SimpleBox.flax"), StringSearchCase::IgnoreCase);
            if (!resident && !box) { MissingFields++; continue; }
            volume.ParticleModel = model;
            volume.HasField = resident;
            volume.HasAnalyticBox = !resident && box;
            if (resident) volume.Field = field;
            volume.LocalBounds = resident ? BoundingBox(field.LocalBoundsMin, field.LocalBoundsMax) : model->GetBox();
            bool found = false;
            for (int32 index = 0; buffer && index < buffer->CPU.Count; index++)
            {
                BoundingBox bounds;
                if (!Particles::GetVolumeParticleBounds(buffer, index, model, source.World, bounds)) continue;
                if (found) volume.Bounds.Merge(bounds); else volume.Bounds = bounds;
                found = true;
            }
            if (!found) continue;
            volume.HasParticleUnion = true;
            volume.ParticleBlendRadius = Particles::GetVolumeBlendRadius(source);
            volume.Draw.World = source.World;
        }
        else
        {
            const float scale = source.World.GetScaleVector().GetAbsolute().MaxValue();
            if (scale < .00001f || !(source.Particle.VolumetricFog.Radius > 0)) continue;
            Matrix::Scaling(source.Particle.VolumetricFog.Radius * 2 / scale, volume.Draw.World);
            volume.Draw.World *= source.World;
            volume.Draw.World.SetTranslation(source.Particle.VolumetricFog.Position);
            volume.LocalBounds = BoundingBox(Float3(-.5f), Float3(.5f));
        }
        if (!volume.HasParticleUnion) BoundingBox::Transform(volume.LocalBounds, volume.Draw.World, volume.Bounds);
        BoundingBox culling = volume.Bounds;
        culling.Minimum -= Float3(volume.ParticleBlendRadius);
        culling.Maximum += Float3(volume.ParticleBlendRadius);
        BoundingBox depth;
        BoundingBox::Transform(culling, context.View.View, depth);
        if ((!context.View.IsCullingDisabled && !context.View.Frustum.Intersects(culling)) || depth.Maximum.Z <= context.View.Near || depth.Minimum.Z >= limit)
            continue;
        volume.MinimumScale = volume.Draw.World.GetScaleVector().GetAbsolute().MinValue();
        volume.Draw.Surface.PrevWorld = volume.Draw.World;
        volume.Draw.Surface.GeometrySize = volume.LocalBounds.GetSize();
        volume.Draw.ObjectPosition = volume.Bounds.GetCenter();
        volume.Draw.ObjectRadius = volume.Bounds.GetSize().Length() * .5f;
        volume.DepthBounds = Float2(Math::Max(context.View.Near, depth.Minimum.Z), Math::Min(limit, depth.Maximum.Z));
        bool merged = false;
        if (volume.HasParticleUnion)
            for (auto& group : Volumes)
                if (group.HasParticleUnion && group.Particles == buffer && group.Draw.Material == material && group.ParticleModel == volume.ParticleModel && group.ParticleBlendRadius == volume.ParticleBlendRadius)
                {
                    group.Bounds.Merge(volume.Bounds);
                    merged = true;
                    break;
                }
        if (!merged) Volumes.Add(volume);
        Distance = Math::Max(Distance, volume.DepthBounds.Y);
    }
    for (auto& group : Volumes)
    {
        if (!group.HasParticleUnion) continue;
        group.Bounds.Minimum -= Float3(group.ParticleBlendRadius);
        group.Bounds.Maximum += Float3(group.ParticleBlendRadius);
        const Float3 center = group.Bounds.GetCenter();
        Matrix::Translation(center, group.Draw.World);
        group.Draw.Surface.PrevWorld = group.Draw.World;
        group.Draw.ObjectPosition = center;
        group.Draw.ObjectRadius = group.Bounds.GetSize().Length() * .5f;
        group.LocalBounds = BoundingBox(group.Bounds.Minimum - center, group.Bounds.Maximum - center);
        group.MinimumScale = 1;
        BoundingBox depth;
        BoundingBox::Transform(group.Bounds, context.View.View, depth);
        group.DepthBounds = Float2(Math::Max(context.View.Near, depth.Minimum.Z), Math::Min(limit, depth.Maximum.Z));
        Distance = Math::Max(Distance, group.DepthBounds.Y);
    }

}

bool MaterialVolumeRenderer::CollectWorld(MaterialBase* material,RenderContext& context,float maximumDistance)
{
    if(!material||!material->IsReady()||!EnumHasAnyFlags(material->GetInfo().FeaturesFlags,MaterialFeaturesFlags::WorldOutput)||
        !EnumHasAnyFlags(material->GetInfo().GetOutputFlags(),MaterialOutputFlags::Volume))return false;
    float limit=Math::Min(context.View.Far,maximumDistance);
    if(limit<=context.View.Near)return false;
    auto& volume=Volumes.AddOne();volume.IsWorld=true;
    volume.Draw={};volume.Draw.Material=material;
    Matrix::Translation(-(Float3)context.View.Origin,volume.Draw.World);
    volume.Draw.Surface.PrevWorld=volume.Draw.World;
    volume.Draw.Surface.GeometrySize=Float3::One;
    volume.Draw.ObjectPosition=-(Float3)context.View.Origin;volume.Draw.ObjectRadius=limit;
    volume.LocalBounds=BoundingBox(Float3::Zero,Float3::One);
    volume.DepthBounds=Float2(context.View.Near,limit);
    Distance=Math::Max(Distance,limit);
    return true;
}

void MaterialVolumeRenderer::Render(RenderContext& context, GPUTexture* coefficients, GPUTexture* emission, const Float4& slices)
{
    Render(context, coefficients, emission, slices, Float4(1, 1, 0, 0));
}

void MaterialVolumeRenderer::Render(RenderContext& context, GPUTexture* coefficients, GPUTexture* emission, const Float4& slices, const Float4& viewUV)
{
    Render(context, coefficients, emission, slices, viewUV, Graphics::VolumetricRayMarchSamples);
}

void MaterialVolumeRenderer::Render(RenderContext& context, GPUTexture* coefficients, GPUTexture* emission, const Float4& slices, const Float4& viewUV, int32 raySamples, GPUTexture* chromatic)
{
    DrawCalls = 0;
    RaySamples = Math::Clamp(raySamples, 1, 1024);
    if (Volumes.IsEmpty()) return;
    PROFILE_GPU_CPU("Material Volumes SDF March");
    auto* gpu = GPUDevice::Instance->GetMainContext();
    GPUTextureView* targets[] = {coefficients->ViewVolume(), emission->ViewVolume(),chromatic?chromatic->ViewVolume():nullptr};
    gpu->ResetSR();
    gpu->SetRenderTarget(nullptr, Span<GPUTextureView*>(targets, chromatic?3:2));
    gpu->SetViewportAndScissors((float)coefficients->Width(), (float)coefficients->Height());
    IMaterial::BindParameters bind(gpu, context);
    bind.VolumeInjection = true;
    bind.BindViewData();
    MaterialVolumeData data = {};
    data.BasePhaseG=context.List->Fog.VolumetricFog.ScatteringDistribution;
    Matrix::Transpose(context.View.IVP, data.InverseViewProjection);
    data.GridSize = coefficients->Size3();
    data.SliceParameters = slices;
    data.Samples = RaySamples;
    data.ViewUV = viewUV;
    for (const auto& volume : Volumes)
    {
        MaterialVolumeParticleData particle = {volume.Particles};
        bind.VolumeParticle = volume.HasAnalyticSphere ? &particle : nullptr;
        bind.DrawCall = &volume.Draw;
        bind.BindDrawData();
        volume.Draw.Material->Bind(bind);
        Matrix inverse;
        Matrix::Invert(volume.Draw.World, inverse);
        Matrix::Transpose(inverse, data.WorldToLocal);
        data.LocalMinimum = volume.LocalBounds.Minimum;
        data.LocalSize = volume.LocalBounds.GetSize();
        data.FieldMul = volume.HasField ? volume.Field.LocalToUVWMul : Float3::One / data.LocalSize;
        data.FieldAdd = volume.IsWorld ? Float3(0,volume.DepthBounds.X,volume.DepthBounds.Y) : volume.HasField ? volume.Field.LocalToUVWAdd : Float3::Zero;
        data.FieldDistanceScale = volume.HasField ? volume.Field.MaxDistance : 0;
        data.FieldType = volume.IsWorld ? 5 : volume.HasParticleUnion ? 4 : volume.HasField ? 1 : volume.HasAnalyticSphere ? 3 : 2;
        Matrix::Transpose(volume.ParticleWorld, data.ParticleWorld);
        data.ParticleStride = volume.Particles ? volume.Particles->Stride : 0;
        data.ParticleIndex = volume.ParticleIndex;
        data.ParticleCount = volume.Particles ? volume.Particles->CPU.Count : 0;
        if (volume.HasAnalyticSphere)
            gpu->BindSR(1, volume.Particles && volume.Particles->GPU.Buffer ? volume.Particles->GPU.Buffer->View() : nullptr);
        else
            gpu->BindSR(1, volume.HasField ? volume.Field.Texture->ViewVolume() : nullptr);
        data.FirstSlice = (uint32)Math::Clamp(Math::FloorToInt(volume.DepthBounds.X * slices.Y + slices.Z) - 1, 0, coefficients->Depth() - 1);
        data.LastSlice = (uint32)Math::Clamp(Math::CeilToInt(volume.DepthBounds.Y * slices.Y + slices.Z) + 1, 0, coefficients->Depth() - 1);
        auto* cb = volume.Draw.Material->GetShader()->GetCB(3);
        ASSERT(cb && cb->GetSize() == sizeof(data));
        data.ParticleBlendRadius = 0;
        if (volume.HasParticleUnion)
        {
            PROFILE_GPU_CPU("Particle Volume Bounds");
            const int32 position = volume.Particles->Layout->FindAttributeOffset(TEXT("Position"), -1);
            const int32 rotation = volume.Particles->Layout->FindAttributeOffset(TEXT("Rotation"), -1);
            const int32 scale = volume.Particles->Layout->FindAttributeOffset(TEXT("Scale"), -1);
            auto* prepare = volume.Draw.Material->GetShader()->GetCS("CS_PrepareParticleVolume");
            if (position < 0 || rotation < 0 || scale < 0 || !prepare || !volume.Particles->GPU.Buffer)
                continue;
            data.ParticlePositionOffset = position;
            data.ParticleRotationOffset = rotation;
            data.ParticleScaleOffset = scale;
            Matrix emitterInverse;
            Matrix::Invert(volume.ParticleWorld, emitterInverse);
            Matrix::Transpose(emitterInverse, data.ParticleWorldInverse);
            Matrix::Transpose(volume.ParticleMaterialWorld, data.ParticleMaterialWorld);
            Matrix materialInverse;
            Matrix::Invert(volume.ParticleMaterialWorld, materialInverse);
            Matrix::Transpose(materialInverse, data.ParticleMaterialWorldInverse);

            const auto meshBounds = volume.HasField ? BoundingBox(volume.Field.LocalBoundsMin, volume.Field.LocalBoundsMax) : volume.ParticleModel->GetBox();
            data.ParticleMeshMinimum = meshBounds.Minimum;
            data.ParticleMeshSize = meshBounds.GetSize();
            data.ParticleMeshType = volume.HasField ? 1 : 2;
            data.ParticleGroupCenter = volume.Bounds.GetCenter();
            data.ParticleRecordOffset = (data.ParticleStride * data.ParticleCount + 15) & ~15u;
            data.ParticleBlendRadius = volume.ParticleBlendRadius;
            const int32 quality = Math::Clamp((int32)Graphics::ParticleVolumeQuality, 0, 3);
            data.ParticleMaterialContributors = quality == 3 || volume.ParticleBlendRadius <= 0 ? 0 : (2u << quality);
            Array<ParticleBoundsItem> items;
            items.EnsureCapacity(data.ParticleCount);
            ParticleBufferCPUDataAccessor<Float3> positions(volume.Particles, position);
            ParticleBufferCPUDataAccessor<Float3> rotations(volume.Particles, rotation);
            ParticleBufferCPUDataAccessor<Float3> scales(volume.Particles, scale);
            for (uint32 index = 0; index < data.ParticleCount; index++)
            {
                if (scales[index].GetAbsolute().MinValue() < .00001f) continue;
                Matrix local, world;
                Transform(Vector3(positions[index]), Quaternion::Euler(rotations[index]), scales[index]).GetWorld(local);
                Matrix::Multiply(local, volume.ParticleWorld, world);
                const auto box = BoundingBox::Transform(meshBounds, world);
                items.Add({box, index});
            }
            if (items.IsEmpty()) continue;
            Array<ParticleBoundsNode> nodes;
            nodes.EnsureCapacity(items.Count() * 2 - 1);
            BuildParticleBounds(items, 0, items.Count(), nodes);
            data.ParticleTreeOffset = data.ParticleRecordOffset + data.ParticleCount * 96;
            data.ParticleTreeNodes = nodes.Count();
            const uint32 bytes = data.ParticleTreeOffset + nodes.Count() * sizeof(ParticleBoundsNode);
            if (!ParticleUnionBuffer)
                ParticleUnionBuffer = GPUDevice::Instance->CreateBuffer(TEXT("Particle volume bounds and transforms"));
            if (ParticleUnionBuffer->GetSize() < bytes && ParticleUnionBuffer->Init(GPUBufferDescription::Raw(bytes, GPUBufferFlags::ShaderResource | GPUBufferFlags::UnorderedAccess)))
                continue;
            gpu->ResetRenderTarget();
            gpu->ResetSR();
            gpu->CopyBuffer(ParticleUnionBuffer, volume.Particles->GPU.Buffer, data.ParticleStride * data.ParticleCount);
            gpu->UpdateBuffer(ParticleUnionBuffer, nodes.Get(), nodes.Count() * sizeof(ParticleBoundsNode), data.ParticleTreeOffset);
            gpu->UpdateCB(cb, &data);
            gpu->BindCB(3, cb);
            gpu->BindUA(0, ParticleUnionBuffer->View());
            gpu->BindSR(1, volume.HasField ? volume.Field.Texture->ViewVolume() : nullptr);
            gpu->Dispatch(prepare, (data.ParticleCount + 63) / 64);
            // DX11 defers a slot unbind; clear UAVs before reading this buffer as an SRV.
            gpu->ResetUA();
            bind.DrawCall = &volume.Draw;
            bind.BindDrawData();
            volume.Draw.Material->Bind(bind);
            gpu->SetRenderTarget(nullptr, Span<GPUTextureView*>(targets, chromatic?3:2));
            gpu->BindSR(1, ParticleUnionBuffer->View());
            gpu->BindSR(2, volume.HasField ? volume.Field.Texture->ViewVolume() : nullptr);
        }
        gpu->UpdateCB(cb, &data);
        gpu->BindCB(3, cb);

        if(volume.IsWorld)
        {
            gpu->SetScissor(Rectangle(0,0,data.GridSize.X,data.GridSize.Y));
            gpu->DrawInstanced(3,data.LastSlice-data.FirstSlice+1);
            DrawCalls++;
            continue;
        }
        Float3 corners[8];
        volume.Bounds.GetCorners(corners);
        Float2 minimum(data.GridSize.X, data.GridSize.Y), maximum = Float2::Zero;
        bool nearCrossing = false;
        for (const auto& corner : corners)
        {
            const auto clip = Float4::Transform(Float4(corner, 1), context.View.ViewProjection());
            if (clip.W <= 0.00001f) { nearCrossing = true; break; }
            const Float2 pixel((clip.X / clip.W * 0.5f + 0.5f - viewUV.Z) / viewUV.X * data.GridSize.X,
                               (0.5f - clip.Y / clip.W * 0.5f - viewUV.W) / viewUV.Y * data.GridSize.Y);
            minimum = Float2::Min(minimum, pixel);
            maximum = Float2::Max(maximum, pixel);
        }
        if (nearCrossing) { minimum = Float2::Zero; maximum = Float2(data.GridSize.X, data.GridSize.Y); }
        minimum.X = Math::Clamp(Math::Floor(minimum.X) - 1, 0.0f, data.GridSize.X);
        minimum.Y = Math::Clamp(Math::Floor(minimum.Y) - 1, 0.0f, data.GridSize.Y);
        maximum.X = Math::Clamp(Math::Ceil(maximum.X) + 1, minimum.X, data.GridSize.X);
        maximum.Y = Math::Clamp(Math::Ceil(maximum.Y) + 1, minimum.Y, data.GridSize.Y);
        gpu->SetScissor(Rectangle(minimum, maximum - minimum));
        gpu->DrawInstanced(3, data.LastSlice - data.FirstSlice + 1);
        DrawCalls++;
    }
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->SetViewportAndScissors((float)coefficients->Width(), (float)coefficients->Height());
}
