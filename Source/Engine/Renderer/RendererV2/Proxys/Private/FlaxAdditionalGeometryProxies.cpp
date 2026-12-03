// Copyright (c) Wojciech Figat. All rights reserved.
#include "../FlaxActorDataProxies.h"
#include "../RenderPipelineActorVisibility.h"
#include "../IRenderPipelineGeometryDataProxy.h"
#include "../IRenderPipelineDecalDataProxy.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Level/Actors/AnimatedModel.h"
#include "Engine/Level/Actors/SplineModel.h"
#include "Engine/Foliage/Foliage.h"
#include "Engine/UI/SpriteRender.h"
#include "Engine/UI/TextRender.h"
#include "Engine/Physics/Actors/Cloth.h"
#include "Engine/Level/Actors/Decal.h"
namespace
{
    template<class T> class ActorProxy : public IRenderPipelineGeometryDataProxy
    {
        ScriptingObjectReference<T> Source;
        RPFlaxTransform World;
        RPFlaxBounds Bounds;
    public:
        explicit ActorProxy(T* actor) : Source(actor) {}
        StringView GetTypeID() const override;
        bool IsVisible(const SceneRenderTask* task) const override
        {
            return IsRenderPipelineActorVisible(Source.Get(), task, true);
        }
        Guid GetSourceID() const override { return Source ? Source->GetID() : Guid::Empty; }
        IRenderPipelineWorldTransform* GetWorldTransform() override { if (!Source) return nullptr; World.Value = Source->GetTransform(); return &World; }
        IRenderPipelineWorldBounds* GetWorldBounds() override { if (!Source) return nullptr; Bounds.Value = Source->GetBoundingBox(); return &Bounds; }
        uint64 GetGeometryVersion() const override { return 0; }
        int32 GetSDFObjectCount() const override { return 0; }
        bool GetSDFObject(int32, RenderPipelineSDFObject&) const override { return false; }
        int32 GetSurfaceCount() const override { return 0; }
        bool GetSurface(int32, RenderPipelineGeometrySurface&) const override { return false; }
        void SubmitSurface(int32, RenderContext&) override {}
        void SubmitGeometry(RenderContext& context) override
        {
            if (!IsVisible(context.Task)) return;
            RenderContextBatch batch(context); batch.EnableAsync = false;
            auto* gpu = GPUDevice::Instance->GetMainContext();
            // Native draw extensions allocate and upload skinning buffers around submission.
            context.List->PreDraw(gpu, batch);
            Source->Draw(batch);
            batch.FlushWaitLabels();
            context.List->PostDraw(gpu, batch);
        }
    };
    template<> StringView ActorProxy<AnimatedModel>::GetTypeID() const { return TEXT("AnimatedModel"); }
    template<> StringView ActorProxy<SplineModel>::GetTypeID() const { return TEXT("SplineModel"); }
    template<> StringView ActorProxy<Foliage>::GetTypeID() const { return TEXT("Foliage"); }
    template<> StringView ActorProxy<SpriteRender>::GetTypeID() const { return TEXT("SpriteRender"); }
    template<> StringView ActorProxy<TextRender>::GetTypeID() const { return TEXT("TextRender"); }
    template<> StringView ActorProxy<Cloth>::GetTypeID() const { return TEXT("Cloth"); }
    template<> uint64 ActorProxy<Foliage>::GetGeometryVersion() const
    {
        if (!Source) return 0;
        uint64 hash = Source->GetPipelineGeometryVersion();
        for (const auto& type : Source->FoliageTypes)
            hash = (hash * 1099511628211ull) ^ (uint64)(uintptr)type.Model.Get();
        return hash;
    }
    template<> int32 ActorProxy<Foliage>::GetSDFObjectCount() const { return Source ? Source->Instances.Count() : 0; }
    template<> bool ActorProxy<Foliage>::GetSDFObject(int32 index, RenderPipelineSDFObject& data) const
    {
        if (!Source || index < 0 || index >= Source->Instances.Count()) return false;
        const auto& instance = Source->Instances[index];
        if (!Source->FoliageTypes.IsValidIndex(instance.Type)) return false;
        auto& type = Source->FoliageTypes[instance.Type];
        if (!type.IsReady() || !type.Model || !type.Model->IsLoaded() || EnumHasNoneFlags(type.GetDrawModes(), DrawPass::GlobalSDF) || !type.Model->SDF.Texture) return false;
        data.SDF = &type.Model->SDF; data.World = Source->GetTransform().LocalToWorld(instance.Transform);
        BoundingBox::FromSphere(instance.Bounds, data.Bounds); data.Flags = Source->GetStaticFlags(); return true;
    }
    template<> int32 ActorProxy<Foliage>::GetSurfaceCount() const { return Source ? Source->Instances.Count() : 0; }
    template<> bool ActorProxy<Foliage>::GetSurface(int32 index, RenderPipelineGeometrySurface& data) const
    {
        if (!Source || index < 0 || index >= Source->Instances.Count()) return false;
        auto& instance = Source->Instances[index];
        if (!Source->FoliageTypes.IsValidIndex(instance.Type)) return false;
        auto& type = Source->FoliageTypes[instance.Type];
        if (!type.IsReady() || !type.Model || !type.Model->CanBeRendered() || EnumHasNoneFlags(type.GetDrawModes(), DrawPass::GlobalSurfaceAtlas)) return false;
        data.Key = &instance; data.Quality = .5f; data.World = Source->GetTransform().LocalToWorld(instance.Transform);
        data.Bounds = instance.Bounds; data.LocalBounds = type.Model->LODs.Last().GetBox(); data.Flags = Source->GetStaticFlags(); return true;
    }
    template<> void ActorProxy<Foliage>::SubmitSurface(int32 index, RenderContext& context)
    {
        if (Source) Source->DrawInstanceForPipeline(index, context);
    }
    class DecalProxy final : public IRenderPipelineDecalDataProxy
    {
        ScriptingObjectReference<Decal> Source;
        RPFlaxTransform World;
        RPFlaxBounds Bounds;
    public:
        explicit DecalProxy(Decal* actor) : Source(actor) {}
        bool IsVisible(const SceneRenderTask* task) const override
        {
            return IsRenderPipelineActorVisible(Source.Get(), task, false) && (!task || EnumHasAnyFlags(task->View.Flags, ViewFlags::Decals));
        }
        Guid GetSourceID() const override { return Source ? Source->GetID() : Guid::Empty; }
        IRenderPipelineWorldTransform* GetWorldTransform() override { if (!Source) return nullptr; World.Value = Source->GetTransform(); return &World; }
        IRenderPipelineWorldBounds* GetWorldBounds() override { if (!Source) return nullptr; Bounds.Value = Source->GetBoundingBox(); return &Bounds; }
        void SubmitDecal(RenderContext& context) override
        {
            if (!IsVisible(context.Task)) return;
            RenderContextBatch batch(context); batch.EnableAsync = false; Source->Draw(batch); batch.FlushWaitLabels();
        }
    };
}
IRenderPipelineDataProxy* CreateRenderPipelineAnimatedModelProxy(AnimatedModel* actor) { return New<ActorProxy<AnimatedModel>>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineSplineModelProxy(SplineModel* actor) { return New<ActorProxy<SplineModel>>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineFoliageProxy(Foliage* actor) { return New<ActorProxy<Foliage>>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineSpriteRenderProxy(SpriteRender* actor) { return New<ActorProxy<SpriteRender>>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineTextRenderProxy(TextRender* actor) { return New<ActorProxy<TextRender>>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineClothProxy(Cloth* actor) { return New<ActorProxy<Cloth>>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineDecalProxy(Decal* actor) { return New<DecalProxy>(actor); }
