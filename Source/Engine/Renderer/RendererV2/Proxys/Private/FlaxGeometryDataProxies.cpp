// Copyright (c) Wojciech Figat. All rights reserved.
#include "../FlaxActorDataProxies.h"
#include "../RenderPipelineActorVisibility.h"
#include "../IRenderPipelineGeometryDataProxy.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "Engine/Graphics/PixelFormat.h"
#include "Engine/Particles/ParticleEffect.h"
#include "Engine/Particles/Particles.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Terrain/TerrainPatch.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Renderer/RenderList.h"
#include <type_traits>
namespace
{
    void SubmitActor(Terrain* actor, RenderContextBatch& batch, ParticleDrawTargets) { actor->Draw(batch); }
    void SubmitActor(ParticleEffect* actor, RenderContextBatch& batch, ParticleDrawTargets targets) { actor->DrawForPipeline(batch, targets); }
    void SubmitParticleData(Terrain*, RenderContext&, ParticleDrawTargets) {}
    void SubmitParticleData(ParticleEffect* actor, RenderContext& context, ParticleDrawTargets targets)
    {
        if (!actor || !actor->IsActiveInHierarchy()) return;
        RenderContext view(context); view.View.Pass=DrawPass::GBuffer|DrawPass::Forward;
        RenderContextBatch batch(view);batch.EnableAsync=false;
        actor->DrawForPipeline(batch,targets);batch.FlushWaitLabels();
    }
    uint64 GeometryVersion(ParticleEffect*) { return 0; }
    uint64 GeometryVersion(Terrain* actor)
    {
        uint64 version=actor->GetPipelineGeometryVersion();
        for(int i=0;i<actor->GetPatchesCount();i++)
        {
            auto* patch=actor->GetPatch(i);
            if(patch->Heightmap && patch->Heightmap->GetTexture())
                version^=(uint64)(uintptr)patch->Heightmap->GetTexture() ^ patch->Heightmap->GetTexture()->ResidentMipLevels();
            for(int c=0;c<Terrain::ChunksCount;c++)
            {
                auto* material=patch->Chunks[c].OverrideMaterial.Get();
                if(!material)material=actor->Material.Get();
                if(material)version^=(uint64)(uintptr)material+(uint64)(uintptr)material->GetShader()*(c+1);
            }
        }
        return version;
    }
    int HeightfieldCount(ParticleEffect*) { return 0; }
    int HeightfieldCount(Terrain* actor) { return actor->GetPatchesCount(); }
    bool Heightfield(ParticleEffect*,int,RenderPipelineHeightfield&) { return false; }
    bool Heightfield(Terrain* actor,int i,RenderPipelineHeightfield& data)
    {
        if(i<0||i>=actor->GetPatchesCount()||EnumHasNoneFlags(actor->DrawModes,DrawPass::GlobalSDF))return false;
        auto* patch=actor->GetPatch(i);auto* texture=patch->Heightmap?patch->Heightmap->GetTexture():nullptr;
        if(!texture||!texture->ResidentMipLevels())return false;
        float size=(float)texture->Width();float scale=.25f/(TERRAIN_UNITS_PER_VERTEX*actor->GetChunkSize());
        data.Texture=texture;data.LocalToUV=Float4(scale*(size-1)/size,scale*(size-1)/size,.5f/size,.5f/size);
        Transform local(Vector3(patch->GetX()*actor->GetPatchSize(),patch->GetOffsetY(),patch->GetZ()*actor->GetPatchSize()),Quaternion::Identity,Float3(1,patch->GetHeightY(),1));
        data.World=actor->GetTransform().LocalToWorld(local);actor->GetPatchBounds(i,data.Bounds);data.Flags=actor->GetStaticFlags();return true;
    }
    int SurfaceCount(ParticleEffect*) { return 0; }
    int SurfaceCount(Terrain* actor) { return actor->GetPatchesCount()*Terrain::ChunksCount; }
    bool Surface(ParticleEffect*,int,RenderPipelineGeometrySurface&) { return false; }
    bool Surface(Terrain* actor,int i,RenderPipelineGeometrySurface& data)
    {
        if(i<0||i>=SurfaceCount(actor)||EnumHasNoneFlags(actor->DrawModes,DrawPass::GlobalSurfaceAtlas))return false;
        auto* patch=actor->GetPatch(i/Terrain::ChunksCount);if(!patch->Heightmap||!patch->Heightmap->GetTexture()->ResidentMipLevels())return false;
        auto* chunk=&patch->Chunks[i%Terrain::ChunksCount];data.Key=chunk;data.TilesMask=1<<2;data.UseVisibility=false;data.World=chunk->GetTransform();data.Flags=actor->GetStaticFlags();BoundingSphere::FromBox(chunk->GetBounds(),data.Bounds);
        Matrix world,inverse;data.World.GetWorld(world);Matrix::Invert(world,inverse);BoundingBox::Transform(chunk->GetBounds(),inverse,data.LocalBounds);return true;
    }
    void SubmitSurface(ParticleEffect*,int,RenderContext&) {}
    void SubmitSurface(Terrain* actor,int i,RenderContext& context)
    {
        if(i<0||i>=SurfaceCount(actor))return;
        auto* chunk=&actor->GetPatch(i/Terrain::ChunksCount)->Chunks[i%Terrain::ChunksCount];
        if(chunk->PrepareDraw(context))chunk->Draw(context,DrawPass::GBuffer);
    }
    template<class T> class GeometryProxy final : public IRenderPipelineGeometryDataProxy
    {
        ScriptingObjectReference<T> Actor;
        RPFlaxTransform World;
        RPFlaxBounds Bounds;
        void Submit(RenderContext& context, ParticleDrawTargets targets)
        {
            if (!Actor || !Actor->IsActiveInHierarchy()) return;
            RenderContextBatch batch(context);
            batch.EnableAsync = false;
            SubmitActor(Actor.Get(),batch,targets);
            batch.FlushWaitLabels();
            context.List->DrainDelayedDraws(GPUDevice::Instance->GetMainContext(), batch, 0);
        }
    public:
        explicit GeometryProxy(T* actor) : Actor(actor) {}
        StringView GetTypeID() const override { return std::is_same<T, Terrain>::value ? TEXT("Terrain") : TEXT("Particles"); }
        bool IsVisible(const SceneRenderTask* task) const override
        {
            return IsRenderPipelineActorVisible(Actor.Get(), task, true) && (!task || !std::is_same<T, ParticleEffect>::value || EnumHasAnyFlags(task->View.Flags, ViewFlags::Particles));
        }
        Guid GetSourceID() const override { return Actor ? Actor->GetID() : Guid::Empty; }
        IRenderPipelineWorldTransform* GetWorldTransform() override { if (!Actor) return nullptr; World.Value=Actor->GetTransform(); return &World; }
        IRenderPipelineWorldBounds* GetWorldBounds() override { if (!Actor) return nullptr; Bounds.Value=Actor->GetBoundingBox(); return &Bounds; }
        uint64 GetGeometryVersion() const override { return Actor?GeometryVersion(Actor.Get()):0; }
        int32 GetHeightfieldCount() const override { return Actor?HeightfieldCount(Actor.Get()):0; }
        bool GetHeightfield(int32 index,RenderPipelineHeightfield& data) const override { return Actor&&Heightfield(Actor.Get(),index,data); }
        int32 GetSurfaceCount() const override { return Actor?SurfaceCount(Actor.Get()):0; }
        bool GetSurface(int32 index,RenderPipelineGeometrySurface& data) const override { return Actor&&Surface(Actor.Get(),index,data); }
        void SubmitSurface(int32 index,RenderContext& context) override { if(Actor)::SubmitSurface(Actor.Get(),index,context); }
        void SubmitGeometry(RenderContext& context) override { Submit(context,ParticleDrawTargets::Geometry); }
        void SubmitLighting(RenderContext& context) override { SubmitParticleData(Actor.Get(),context,ParticleDrawTargets::Lights); }
        void SubmitVolumes(RenderContext& context) override { SubmitParticleData(Actor.Get(),context,ParticleDrawTargets::Volumes); }
    };
}
IRenderPipelineDataProxy* CreateRenderPipelineTerrainProxy(Terrain* actor) { return New<GeometryProxy<Terrain>>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineParticleEffectProxy(ParticleEffect* actor) { return New<GeometryProxy<ParticleEffect>>(actor); }
