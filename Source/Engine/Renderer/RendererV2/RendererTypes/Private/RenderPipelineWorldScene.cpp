// Copyright (c) Wojciech Figat. All rights reserved.
#include "../RenderPipelineWorldScene.h"
#include "Engine/Core/Math/OrientedBoundingBox.h"
#include "../RenderPipelineViewpoint.h"
#include "../RPFlaxSpatialData.h"
#include "../../RenderPipeline.h"
#include "Engine/Graphics/Graphics.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include <cmath>

bool PrepareWorldView(RenderPipeline* pipeline, const RenderPipelineViewpoint* viewpoint, RenderBuffers* buffers,
                      const RenderPipelineViewSettings* settings, RenderContext& context)
{
    const auto* origin = viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    if (!pipeline || !viewpoint || !origin || !buffers)
        return false;
    context.Task = pipeline->ActiveRenderTask;
    context.Buffers = buffers;
    context.List = RenderList::GetFromPool();
    auto& view = context.View;
    view.SetUp(viewpoint->View, viewpoint->Projection);
    view.Origin = origin->Value.Translation;
    view.Position = view.IV.GetTranslation();
    view.WorldPosition = view.Origin + Vector3(view.Position);
    view.Direction = view.IV.GetForward();
    const BoundingFrustum projection(viewpoint->Projection);
    view.Near = Math::Abs(projection.GetNear().D);
    view.Far = Math::Abs(projection.GetFar().D);
    view.Pass = DrawPass::GBuffer;
    view.Mode = ViewMode::Default;
    view.PrevOrigin = view.Origin;
    view.PrevViewProjection = view.ViewProjection();
    view.TemporalAAJitter = Float4::Zero;
    if (context.Task)
    {
        view.Flags = context.Task->View.Flags;
        view.RenderLayersMask = context.Task->View.RenderLayersMask;
        view.IsOfflinePass = context.Task->View.IsOfflinePass;
        view.IsSingleFrame = context.Task->View.IsSingleFrame;
        view.IsCullingDisabled = context.Task->View.IsCullingDisabled;
        view.MaxShadowsQuality = context.Task->View.MaxShadowsQuality;
    }
    view.Prepare(context);
    view.TemporalAAJitter=viewpoint->TemporalJitter;view.PrevViewProjection=viewpoint->PreviousViewProjection;view.PrevOrigin=viewpoint->PreviousOrigin;
    if (viewpoint->TemporalAA && !view.IsOrthographicProjection())
    {
        view.NonJitteredProjection = viewpoint->Projection;
        view.NonJitteredProjection.Values[2][0] -= viewpoint->TemporalJitter.X;
        view.NonJitteredProjection.Values[2][1] -= viewpoint->TemporalJitter.Y;
    }
    context.List->Settings = settings ? settings->Settings : Graphics::PostProcessSettings;
    return true;
}
void RenderPipelineWorldScene::Build(const Array<IRenderPipelineDataProxy*>& objects, RenderContext& context)
{
    Buffers = context.Buffers;
    Meshes.Clear();
    ProceduralGeometry.Clear();
    DirtyBounds.Clear();
    DirtyObjects.Clear();
    MissingSDF = 0;
    Dictionary<uint64, Snapshot> current;
    for (auto* proxy : objects)
    {
        if(auto* geometry=proxy?dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()):nullptr)
        {
            auto* transform=dynamic_cast<RPFlaxTransform*>(geometry->GetWorldTransform());
            auto* bounds=dynamic_cast<RPFlaxBounds*>(geometry->GetWorldBounds());
            if(!transform||!bounds||!(geometry->GetHeightfieldCount()||geometry->GetSurfaceCount()||geometry->GetSDFObjectCount()))continue;
            uint64 id=((uint64)proxy->GetRenderTransformID().Generation<<32)|proxy->GetRenderTransformID().Index;
            uint64 version=geometry->GetGeometryVersion();ProceduralGeometry.Add({id,geometry});
            current.Add(id,{transform->Value,bounds->Value,version});const auto* old=Previous.TryGet(id);
            if(!old||old->World!=transform->Value||old->Version!=version||old->Bounds!=bounds->Value)
            {
                if(old)DirtyBounds.Add(old->Bounds);DirtyBounds.Add(bounds->Value);
                for(int i=0;i<geometry->GetSurfaceCount();i++){RenderPipelineGeometrySurface surface;if(geometry->GetSurface(i,surface))DirtyObjects.Add(surface.Key);}
            }
            continue;
        }
        auto* source = proxy ? dynamic_cast<IRenderPipelineMeshDataProxy*>(proxy->GetSourceProxy()) : nullptr;
        const auto* transform = source ? dynamic_cast<const RPFlaxTransform*>(source->GetWorldTransform()) : nullptr;
        if (!source || !transform ||
            !EnumHasAnyFlags(source->GetDrawModes(), DrawPass::GlobalSDF | DrawPass::GlobalSurfaceAtlas | DrawPass::GBuffer))
            continue;
        bool haveBounds = false;
        BoundingBox local;
        uint64 version = source->GetGeometryVersion();
        for (int i = 0; i < source->GetMeshCount(); i++)
            if (const auto* mesh = source->GetMesh(i))
            {
                if (!haveBounds)
                {
                    local = mesh->GetBox();
                    haveBounds = true;
                }
                else
                    BoundingBox::Merge(local, mesh->GetBox(), local);
                version ^= (uint64)(uintptr)mesh;
                if (auto* material = source->GetMaterial(i))
                    version ^= (uint64)(uintptr)material->GetShader();
            }
        bool surface = false;
        for (int i = 0; i < source->GetMeshCount(); i++)
        {
            auto* material = source->GetMaterial(i);
            surface |= !material || EnumHasAnyFlags(material->GetInfo().GetOutputFlags(), MaterialOutputFlags::Surface);
        }
        if (!surface) continue;
        if (!haveBounds || !std::isfinite((double)local.Minimum.X) || !std::isfinite((double)local.Maximum.X))
            continue;
        const auto* sdf = source->GetSDF();
        if (!sdf || !sdf->Texture)
            MissingSDF++;
        else
            version ^= (uint64)(uintptr)sdf->Texture;
        MeshEntry entry;
        entry.ID = ((uint64)proxy->GetRenderTransformID().Generation << 32) | proxy->GetRenderTransformID().Index;
        entry.Source = source;
        entry.World = transform->Value;
        entry.LocalBounds = local;
        entry.Flags = source->GetStaticFlags();
        entry.Version = version;
        OrientedBoundingBox worldBounds(local);
        worldBounds.Transform(entry.World);
        worldBounds.GetBoundingBox(entry.Bounds);
        Meshes.Add(entry);
        current.Add(entry.ID, {entry.World, entry.Bounds, version});
        const auto* old = Previous.TryGet(entry.ID);
        if (!old || old->World != entry.World || old->Version != version || old->Bounds != entry.Bounds)
        {
            if (old)
                DirtyBounds.Add(old->Bounds);
            DirtyBounds.Add(entry.Bounds);
            DirtyObjects.Add((void*)(uintptr)entry.ID);
        }
    }
    for (const auto& old : Previous)
        if (!current.ContainsKey(old.Key))
            DirtyBounds.Add(old.Value.Bounds);
    Previous = MoveTemp(current);
}
void RenderPipelineWorldScene::TrackLights(RenderContext& context)
{
    DirtyLights.Clear();
    Dictionary<Guid, ShaderLightData> current;
    const auto track = [&](const auto& lights) {
        for (const auto& light : lights)
        {
            ShaderLightData value = {};
            light.SetShaderData(value, false);
            const auto* old = PreviousLights.TryGet(light.ID);
            if (!old || Platform::MemoryCompare(old, &value, sizeof(value)))
                DirtyLights.Add(light.ID);
            current.Add(light.ID, value);
        }
    };
    track(context.List->DirectionalLights);
    track(context.List->PointLights);
    track(context.List->SpotLights);
    for (const auto& old : PreviousLights)
        if (!current.ContainsKey(old.Key))
            DirtyLights.Add(old.Key);
    PreviousLights = MoveTemp(current);
    if (context.List->SkyLights.HasItems() && context.List->SkyLights[0].CubemapImageView)
        Sky = context.List->SkyLights[0].CubemapImageView;
}
void RenderPipelineWorldScene::CollectSDF(GlobalSDFRenderer& renderer, const RenderContext& context, const BoundingBox& bounds,
                                          float minimumRadius)
{
    if (Geometry && Geometry != this)
    {
        Geometry->CollectSDF(renderer, context, bounds, minimumRadius);
        return;
    }
    for (const auto& entry : ProceduralGeometry)
        for (int i = 0; i < entry.Source->GetSDFObjectCount(); i++)
        {
            RenderPipelineSDFObject object;
            if (entry.Source->GetSDFObject(i, object) && object.SDF && object.Bounds.Intersects(bounds) && object.Bounds.GetSize().Length() * .5f >= minimumRadius)
                renderer.RasterizeObject(*object.SDF, object.World, object.Bounds, object.Flags);
        }
    for(const auto& entry:ProceduralGeometry)
        for(int i=0;i<entry.Source->GetHeightfieldCount();i++)
        {
            RenderPipelineHeightfield data;
            if(entry.Source->GetHeightfield(i,data)&&data.Bounds.Intersects(bounds)&&data.Bounds.GetSize().Length()*.5f>=minimumRadius)
                renderer.RasterizeHeightfield(data.Texture,data.World,data.Bounds,data.LocalToUV,data.Flags);
        }
    for (const auto& mesh : Meshes)
        if (mesh.Bounds.Intersects(bounds))
            if (mesh.Bounds.GetSize().Length() * 0.5f >= minimumRadius)
                if (const auto* sdf = mesh.Source->GetSDF())
                    renderer.RasterizeObject(*sdf, mesh.World, mesh.Bounds, mesh.Flags);
}
void RenderPipelineWorldScene::CollectSurfaces(SurfaceAtlasRenderer& renderer, const RenderContext& context,
                                               const Vector4& positionDistance, float minimumRadius)
{
    if (Geometry && Geometry != this)
    {
        Geometry->CollectSurfaces(renderer, context, positionDistance, minimumRadius);
        return;
    }
    const Vector3 position = Vector3(positionDistance) + context.View.Origin;
    for(const auto& entry:ProceduralGeometry)
        for(int i=0;i<entry.Source->GetSurfaceCount();i++)
        {
            RenderPipelineGeometrySurface data;
            if(entry.Source->GetSurface(i,data)&&data.Bounds.Radius>=minimumRadius&&Vector3::Distance(position,data.Bounds.Center)-data.Bounds.Radius<=positionDistance.W)
                renderer.RasterizeObject(data.Key,data.Bounds,data.World,data.LocalBounds,data.Flags,GetHash(entry.ID)^(uint32)i,data.TilesMask,data.UseVisibility,data.Quality);
        }
    for (const auto& mesh : Meshes)
    {
        BoundingSphere sphere;
        BoundingSphere::FromBox(mesh.Bounds, sphere);
        if (sphere.Radius < minimumRadius || Vector3::Distance(position, sphere.Center) - sphere.Radius > positionDistance.W)
            continue;
        renderer.RasterizeObject((void*)(uintptr)mesh.ID, sphere, mesh.World, mesh.LocalBounds, mesh.Flags, GetHash(mesh.ID));
    }
}
void RenderPipelineWorldScene::DrawSurface(void* key, RenderContext& context)
{
    if (Geometry && Geometry != this)
    {
        Geometry->DrawSurface(key, context);
        return;
    }
    for(const auto& entry:ProceduralGeometry)
        for(int i=0;i<entry.Source->GetSurfaceCount();i++)
        {
            RenderPipelineGeometrySurface data;
            if(entry.Source->GetSurface(i,data)&&data.Key==key){entry.Source->SubmitSurface(i,context);return;}
        }
    for (const auto& entry : Meshes)
        if ((void*)(uintptr)entry.ID == key)
        {
            Matrix world;
            Transform relative(entry.World);
            relative.Translation -= context.View.Origin;
            relative.GetWorld(world);
            if (entry.Source->SubmitDraws(context, world)) return;
            for (int i = 0; i < entry.Source->GetMeshCount(); i++)
            {
                const auto* mesh = entry.Source->GetMesh(i);
                auto* material = entry.Source->GetMaterial(i);
                if (mesh && mesh->IsInitialized() && material && material->IsReady() && material->IsSurface() &&
                    EnumHasAnyFlags(material->GetDrawModes(), DrawPass::GBuffer))
                    mesh->Draw(context, material, world, entry.Flags, false, DrawPass::GBuffer);
            }
            return;
        }
}
