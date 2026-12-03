// Copyright (c) Wojciech Figat. All rights reserved.
#include "../FlaxActorDataProxies.h"
#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#endif
#include "../RenderPipelineActorVisibility.h"
#include "../IRenderPipelineCameraDataProxy.h"
#include "../IRenderPipelineMeshDataProxy.h"
#include "../IRenderPipelineLightDataProxy.h"
#include "../IRenderPipelineSettingsDataProxy.h"
#include "Engine/Level/Actors/PostFxVolume.h"
#include "Engine/Level/Actors/ExponentialHeightFog.h"
#include "../IRenderPipelineReflectionProbeDataProxy.h"
#include "Engine/Level/Actors/EnvironmentProbe.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Level/Actors/DirectionalLight.h"
#include "Engine/Level/Actors/PointLight.h"
#include "Engine/Level/Actors/SpotLight.h"
#include "Engine/Level/Actors/SkyLight.h"
#include "Engine/Graphics/RenderContext.h"
#include <type_traits>
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "Engine/Level/Actors/Camera.h"
#include "Engine/Level/Actors/StaticModel.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/GPUDevice.h"

namespace
{
    bool IsWorldSettingsVisible(Actor* actor, const SceneRenderTask* task)
    {
        return IsRenderPipelineActorVisible(actor, task);
    }
    class SettingsProxy final:public IRenderPipelineSettingsDataProxy
    {
        ScriptingObjectReference<PostFxVolume> Actor;
    public:
        explicit SettingsProxy(PostFxVolume* actor):Actor(actor){}
        bool IsVisible(const SceneRenderTask* task)const override{const LayersMask all;return IsRenderPipelineActorVisible(Actor.Get(),task,false,&all);}
        void AppendSettings(RenderContext& context)const override{if(IsVisible(context.Task))Actor->Collect(context);}
    };
    class FogProxy final:public IRenderPipelineFogDataProxy
    {
        ScriptingObjectReference<ExponentialHeightFog> Actor;
    public:
        explicit FogProxy(ExponentialHeightFog* actor):Actor(actor){}
        bool IsVisible(const SceneRenderTask* task)const override{return IsWorldSettingsVisible(Actor.Get(),task);}
        IFogRenderer* GetFog()const override{return Actor.Get();}
    };
    template<typename T>
    class LightProxy final : public IRenderPipelineLightDataProxy
    {
        ScriptingObjectReference<T> Actor;
        RPFlaxTransform World;
        RPFlaxBounds Bounds;
    public:
        explicit LightProxy(T* actor) : Actor(actor) {}
        bool IsVisible(const SceneRenderTask* task) const override
        {
            return IsRenderPipelineActorVisible(Actor.Get(), task, false);
        }
        Guid GetSourceID() const override { return Actor ? Actor->GetID() : Guid::Empty; }
        IRenderPipelineWorldTransform* GetWorldTransform() override { if (!Actor) return nullptr; World.Value = Actor->GetTransform(); return &World; }
        IRenderPipelineWorldBounds* GetWorldBounds() override { if (!Actor) return nullptr; Bounds.Value = Actor->GetBoundingBox(); return &Bounds; }
        IRenderPipelineWorldBounds* GetInfluenceBounds() override
        {
            if constexpr (std::is_same<T, PointLight>::value || std::is_same<T, SpotLight>::value)
            {
                if (!Actor) return nullptr;
                // Use the radial influence enclosure, rather than the editor's tighter
                // spot-cone bounds, so fog's angular spreading cannot escape this test.
                const Vector3 extent(Actor->GetScaledRadius());
                Bounds.Value = BoundingBox(Actor->GetPosition() - extent, Actor->GetPosition() + extent);
                return &Bounds;
            }
            return nullptr;
        }
        RenderPipelineDebugDrawCategory GetDebugCategory() const override
        {
            if constexpr (std::is_same<T,PointLight>::value) return RenderPipelineDebugDrawCategory::PointLights;
            if constexpr (std::is_same<T,SpotLight>::value) return RenderPipelineDebugDrawCategory::SpotLights;
            if constexpr (std::is_same<T,DirectionalLight>::value) return RenderPipelineDebugDrawCategory::DirectionalLights;
            return RenderPipelineDebugDrawCategory::OtherLights;
        }
        void SubmitDebug(RenderContext& context) const override
        {
#if USE_EDITOR
            if (IsVisible(context.Task)) DebugDraw::DrawLightDebug(Actor, context.View);
#endif
        }
        void AppendLightData(RenderContext& context) const override
        {
            if (!IsVisible(context.Task)) return;
            // Realtime skylights consume the cubemap supplied by SkyStage; never invoke legacy sky capture.
            if constexpr (std::is_same<T, SkyLight>::value)
                if (Actor->Mode == SkyLight::Modes::RealtimeSkybox && !context.WorldScene) return;
            Actor->CollectLightData(context);
        }

    };

    class ReflectionProbeProxy final : public IRenderPipelineReflectionProbeDataProxy
    {
        ScriptingObjectReference<EnvironmentProbe> Actor;
        RPFlaxTransform World;
        RPFlaxBounds Bounds;
    public:
        explicit ReflectionProbeProxy(EnvironmentProbe* actor) : Actor(actor) {}
        bool IsVisible(const SceneRenderTask* task) const override
        {
            return IsRenderPipelineActorVisible(Actor.Get(), task, false);
        }
        Guid GetSourceID() const override { return Actor ? Actor->GetID() : Guid::Empty; }
        IRenderPipelineWorldTransform* GetWorldTransform() override { if (!Actor) return nullptr; World.Value = Actor->GetTransform(); return &World; }
        IRenderPipelineWorldBounds* GetWorldBounds() override { if (!Actor) return nullptr; Bounds.Value = Actor->GetBoundingBox(); return &Bounds; }
        void RequestCapture() const override
        {
            if (Actor && Actor->IsActiveInHierarchy() && Actor->UpdateMode == EnvironmentProbe::ProbeUpdateMode::Realtime &&
                !Actor->IsUsingCustomProbe())
                Actor->Bake(0);
        }
        bool GetProbeData(const RenderContext& context, RenderEnvironmentProbeData& data) const override
        {
            if (!IsVisible(context.Task) || Actor->Brightness <= ZeroTolerance || Actor->GetRadius() <= ZeroTolerance) return false;
            auto* texture = Actor->GetProbe();
            if (!texture || !texture->IsAllocated() || !texture->IsCubeMap()) return false;
            data = {};
            const auto& transform = Actor->GetTransform();
            data.Texture = texture;
            data.Position = Float3(transform.Translation - context.View.Origin);
            data.Radius = Actor->GetRadius();
            data.Brightness = Actor->Brightness;
            data.SortOrder = Actor->SortOrder;
            data.HashID = GetHash(Actor->GetID());
            data.BlendDistance = Math::Clamp(Actor->BlendDistance, 0.001f, data.Radius * transform.Scale.MinValue());
            data.BoxProjection = Actor->BoxProjection;
            data.Orientation = transform.Orientation;
            data.Scale = transform.Scale;
            return true;
        }
    };

    class CameraProxy final : public IRenderPipelineCameraDataProxy
    {
        ScriptingObjectReference<Camera> Actor;
        RPFlaxTransform World;
    public:
        explicit CameraProxy(Camera* actor):Actor(actor) {}
        bool TryGetVolumeSettings(Vector3& position, LayersMask& mask) const override
        {
            if (!Actor) return false; mask = Actor->VolumeLayerMask; position = Actor->VolumeAnchor ? Actor->VolumeAnchor->GetPosition() : Actor->GetPosition(); return true;
        }
        bool IsVisible(const SceneRenderTask* task) const override { return !task && Actor && Actor->GetScene() && Actor->IsActiveInHierarchy(); }
        Guid GetSourceID() const override { return Actor ? Actor->GetID() : Guid::Empty; }
        IRenderPipelineWorldTransform* GetWorldTransform() override { World.Value=Actor->GetTransform(); return &World; }
        bool TryGetProjection(Matrix& projection,Viewport& viewport) const override
        {
            if (!Actor) return false;
            viewport=Actor->GetViewport();
            Matrix view;
            Actor->GetMatrices(view,projection,viewport,Actor->GetPosition());
            return true;
        }
    };
    class ViewProxy final : public IRenderPipelineCameraDataProxy
    {
        ScriptingObjectReference<SceneRenderTask> Task;
        RPFlaxTransform World;
    public:
        explicit ViewProxy(SceneRenderTask* task):Task(task) {}
        bool TryGetVolumeSettings(Vector3& position, LayersMask& mask) const override
        {
            if (!Task) return false;
            auto* camera = Task->Camera.Get();
            mask = camera ? camera->VolumeLayerMask : Task->VolumeLayerMask;
            auto* anchor = camera ? camera->VolumeAnchor.Get() : Task->VolumeAnchor.Get();
            position = anchor ? anchor->GetPosition() : Task->View.Origin + Vector3(Task->View.Position); return true;
        }
        bool IsVisible(const SceneRenderTask* task) const override { return Task && Task.Get()==task; }
        Guid GetSourceID() const override { return Task ? Task->GetID() : Guid::Empty; }
        IRenderPipelineWorldTransform* GetWorldTransform() override
        {
            World.Value=Transform(Task->View.Origin+Vector3(Task->View.Position),Quaternion::RotationMatrix(Task->View.IV));
            return &World;
        }
        bool TryGetProjection(Matrix& projection,Viewport& viewport) const override
        {
            if (!Task) return false;
            projection=Task->View.Projection;
            viewport=Task->GetViewport();
            return true;
        }
    };
    class MeshProxy final : public IRenderPipelineMeshDataProxy
    {
        ScriptingObjectReference<StaticModel> Actor;
        RPFlaxTransform World;
        RPFlaxBounds Bounds;
        int32 GetLOD() const { return Actor && Actor->Model && Actor->Model->CanBeRendered() ? Actor->Model->HighestResidentLODIndex() : -1; }
    public:
        explicit MeshProxy(StaticModel* actor):Actor(actor) {}
        bool SubmitDraws(RenderContext& context, const Matrix& world, const Matrix* previousWorld) const override
        {
            if (!IsVisible(context.Task)) return true;
            Actor->DrawForPipeline(context, world, previousWorld);
            return true;
        }

        bool IsVisible(const SceneRenderTask* task) const override
        {
            return IsRenderPipelineActorVisible(Actor.Get(), task, true) && EnumHasAnyFlags(Actor->GetDrawModes(), DrawPass::GBuffer | DrawPass::Depth | DrawPass::Forward | DrawPass::Distortion);
        }
        Guid GetSourceID() const override { return Actor ? Actor->GetID() : Guid::Empty; }
        IRenderPipelineWorldTransform* GetWorldTransform() override { World.Value=Actor->GetTransform(); return &World; }
        IRenderPipelineWorldBounds* GetWorldBounds() override { Bounds.Value=Actor->GetBoundingBox(); return &Bounds; }
        const ModelBase::SDFData* GetSDF() const override { return Actor && Actor->Model && Actor->Model->IsLoaded() ? &Actor->Model->SDF : nullptr; }
        StaticFlags GetStaticFlags() const override { return Actor ? Actor->GetStaticFlags() : StaticFlags::None; }
        uint64 GetGeometryVersion() const override { return Actor && Actor->Model ? (uint64)(uintptr)Actor->Model.Get() : 0; }
        DrawPass GetDrawModes() const override { return Actor ? Actor->GetDrawModes() : DrawPass::None; }
        bool CanCastShadow(int32 section, bool offline) const override
        {
            if (!Actor || !EnumHasAnyFlags(Actor->GetDrawModes(), DrawPass::Depth)) return false;
            const auto* mesh = GetMesh(section);
            if (!mesh) return false;
            const int32 slot = mesh->GetMaterialSlotIndex();
            auto mode = ShadowsCastingMode::All;
            if (slot < Actor->Entries.Count()) mode = Actor->Entries[slot].ShadowsMode;
            if (slot < Actor->Model->MaterialSlots.Count()) mode = mode & Actor->Model->MaterialSlots[slot].ShadowsMode;
            return EnumHasAnyFlags(mode, offline ? ShadowsCastingMode::StaticOnly : ShadowsCastingMode::DynamicOnly);
        }
        int32 GetMeshCount() const override
        {
            const int32 lod=GetLOD();
            return lod>=0 ? Actor->Model->LODs[lod].Meshes.Count() : 0;
        }
        const Mesh* GetMesh(int32 index) const override
        {
            const int32 lod=GetLOD();
            if (lod<0 || index<0 || index>=Actor->Model->LODs[lod].Meshes.Count()) return nullptr;
            const auto& mesh=Actor->Model->LODs[lod].Meshes[index];
            const int32 slot=mesh.GetMaterialSlotIndex();
            if (slot<Actor->Entries.Count() && !Actor->Entries[slot].Visible) return nullptr;
            return &mesh;
        }
        float GetPerInstanceRandom() const override { return Actor ? Actor->GetPerInstanceRandom() : 0.0f; }
        MaterialBase* GetMaterial(int32 index) const override
        {
            if (!GetMesh(index)) return nullptr;
            auto* material=Actor->GetMaterial(index,GetLOD());
            return material ? material : GPUDevice::Instance->GetDefaultMaterial();
        }
    };
}
IRenderPipelineDataProxy* CreateRenderPipelineCameraProxy(Camera* actor) { return New<CameraProxy>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineMeshProxy(StaticModel* actor) { return New<MeshProxy>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineViewProxy(SceneRenderTask* task) { return New<ViewProxy>(task); }

IRenderPipelineDataProxy* CreateRenderPipelineLightProxy(DirectionalLight* actor) { return New<LightProxy<DirectionalLight>>(actor); }

IRenderPipelineDataProxy* CreateRenderPipelineLightProxy(PointLight* actor) { return New<LightProxy<PointLight>>(actor); }

IRenderPipelineDataProxy* CreateRenderPipelineLightProxy(SpotLight* actor) { return New<LightProxy<SpotLight>>(actor); }

IRenderPipelineDataProxy* CreateRenderPipelineLightProxy(SkyLight* actor) { return New<LightProxy<SkyLight>>(actor); }

IRenderPipelineDataProxy* CreateRenderPipelineReflectionProbeProxy(EnvironmentProbe* actor) { return New<ReflectionProbeProxy>(actor); }

IRenderPipelineDataProxy* CreateRenderPipelineSettingsProxy(PostFxVolume* actor){return New<SettingsProxy>(actor);}
IRenderPipelineDataProxy* CreateRenderPipelineFogProxy(ExponentialHeightFog* actor){return New<FogProxy>(actor);}
