// Copyright (c) Wojciech Figat. All rights reserved.
#include "../ShadowStage.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineGeometrySubmission.h"
#include "../../RendererTypes/RenderPipelineLightVisibility.h"
#include "../../Proxys/IRenderPipelineSettingsDataProxy.h"
#include "../../RendererTypes/RenderPipelineShadowData.h"
#include "../../RendererTypes/VolumeShadowRenderer.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Engine/Units.h"
#include "Engine/Graphics/Graphics.h"
#include "Engine/Graphics/PixelFormatExtensions.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Profiler/Profiler.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Graphics/GPULimits.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Serialization/JsonTools.h"
#include <cmath>

namespace
{
struct Tile
{
    int32 X, Y, Width, Height, Slice;
};
// Every slot in a pool has the same size. Returning a slot cannot fragment the pool.
struct ShadowAtlasPool
{
    int32 Resolution, Size, Slices, NextSlot = 0;
    Array<int32> FreeSlots;
    GPUTexture* Texture = nullptr;
    DynamicTypedBuffer Occupancy;
    bool OccupancyDirty = true;
    ShadowAtlasPool(int32 resolution, int32 slices)
        : Resolution(resolution), Size(resolution), Slices(slices),
          Occupancy(64, PixelFormat::R32_UInt, false, TEXT("V2 Shadow Slice Occupancy"))
    {
    }
    ~ShadowAtlasPool()
    {
        SAFE_DELETE_GPU_RESOURCE(Texture);
    }
    Tile* Insert()
    {
        if (FreeSlots.IsEmpty() && NextSlot >= Slices)
            return nullptr;
        const int32 slot = FreeSlots.HasItems() ? FreeSlots.Pop() : NextSlot++;
        auto* tile = New<Tile>();
        tile->X = tile->Y = 0;
        tile->Slice = slot;
        OccupancyDirty = true;
        tile->Width = tile->Height = Resolution;
        return tile;
    }
    void Free(Tile* tile)
    {
        FreeSlots.Add(tile->Slice);
        OccupancyDirty = true;
        Delete(tile);
    }
};
struct Caster
{
    IRenderPipelineMeshDataProxy* Mesh;
    Matrix World;
    BoundingBox Bounds;
    bool HasBounds = false;
};
struct Projection
{
    Matrix View, MatrixProjection, Culling;
    Matrix WorldToShadow;
    Tile* Rect = nullptr;
    float Border = 0;
    void Set(const RenderView& view)
    {
        View = view.View;
        MatrixProjection = view.Projection;
        Culling = view.ViewProjection();
        const Matrix clipToUV(0.5f, 0, 0, 0, 0, -0.5f, 0, 0, 0, 0, 1, 0, 0.5f, 0.5f, 0, 1);
        Matrix value = view.ViewProjection() * clipToUV;
        Matrix::Transpose(value, WorldToShadow);
    }
};
bool Finite(const Matrix& matrix)
{
    for (float value : matrix.Raw)
        if (!std::isfinite(value))
            return false;
    return true;
}
// Plane tests on both convex volumes are conservative: an ambiguous edge overlap stays visible.
// Test the receiving volume, never the camera visibility of its shadow casters.
bool IntersectsFrusta(const BoundingFrustum& a, const BoundingFrustum& b)
{
    Vector3 aCorners[8], bCorners[8];
    a.GetCorners(aCorners);
    b.GetCorners(bCorners);
    for (int32 i = 0; i < 8; i++)
        for (int32 axis = 0; axis < 3; axis++)
            if (!std::isfinite(aCorners[i].Raw[axis]) || !std::isfinite(bCorners[i].Raw[axis]))
                return true;
    const auto separated = [](const BoundingFrustum& frustum, const Vector3* corners) {
        const Plane planes[] = {frustum.GetNear(), frustum.GetFar(), frustum.GetLeft(), frustum.GetRight(), frustum.GetTop(), frustum.GetBottom()};
        for (const auto& plane : planes)
        {
            bool outside = true;
            for (int32 i = 0; i < 8; i++)
                outside &= Vector3::Dot(plane.Normal, corners[i]) + plane.D < -0.5;
            if (outside)
                return true;
        }
        return false;
    };
    return !separated(a, bCorners) && !separated(b, aCorners);
}
uint8 PointShadowFaces(const BoundingFrustum& camera, const Float3& position, float radius)
{
    if (camera.Contains(Vector3(position)) != ContainmentType::Disjoint)
        return 0x3f;
    RenderView face;
    face.SetUpCube(METERS_TO_UNITS(0.1f), radius, position, 110.0f * DegreesToRadians);
    uint8 mask = 0;
    for (int32 i = 0; i < 6; i++)
    {
        face.SetFace(i);
        if (!Finite(face.ViewProjection()))
            return 0x3f;
        if (IntersectsFrusta(camera, BoundingFrustum(face.ViewProjection())))
            mask |= 1 << i;
    }
    return mask;
}
// The near rings depend on the light's detail range, while the extra outer cascade covers the visible camera range.
float DirectionalVisibleRadius(const RenderView& view)
{
    float radius = 0;
    for (int32 y = -1; y <= 1; y += 2)
        for (int32 x = -1; x <= 1; x += 2)
        {
            Float3 corner;
            Float3::TransformCoordinate(Float3((float)x, (float)y, GPU_DEPTH_RANGE_MAX), view.IP, corner);
            const float distance = corner.Length();
            if (std::isfinite(distance))
                radius = Math::Max(radius, distance);
        }
    return radius;
}
Float4 DirectionalRingSplits(const RenderView& view, const RenderDirectionalLightData& light, int32 nearCount)
{
    // Extract the lens planes without the view transform: plane D in a world frustum includes the camera pose.
    const BoundingFrustum lens(view.Projection);
    const float nearDistance = Math::Max(Math::Abs(lens.GetNear().D), 0.001f);
    const float nearRange = Math::Max(light.ShadowsDistance, nearDistance + 0.01f);
    Float4 splits(nearRange);
    float spacing[4] = {light.Cascade1Spacing, light.Cascade2Spacing, light.Cascade3Spacing, light.Cascade4Spacing};
    for (int32 i = 1; i < 4; i++)
        spacing[i] = Math::Max(spacing[i - 1], spacing[i]);
    for (int32 i = 0; i < nearCount; i++)
    {
        float split;
        if (light.PartitionMode == PartitionMode::Manual)
        {
            const int32 selected = nearCount == 1 ? 3 : nearCount == 2 ? (i == 0 ? 1 : 3) : nearCount == 3 ? i + 1 : i;
            split = nearDistance + spacing[selected] * (nearRange - nearDistance);
        }
        else
        {
            const float t = (float)(i + 1) / nearCount;
            const float logarithmic = nearDistance * Math::Pow(nearRange / nearDistance, t);
            const float uniform = nearDistance + (nearRange - nearDistance) * t;
            split = Math::Lerp(uniform, logarithmic, light.PartitionMode == PartitionMode::PSSM ? 0.5f : 0.0f);
        }
        splits.Raw[i] = Math::Clamp(split, i == 0 ? nearDistance : splits.Raw[i - 1], nearRange);
    }
    return splits;
}
void DirectionalProjections(const RenderView& view, const RenderDirectionalLightData& light, int32 nearCount, int32 resolution,
                            float outerRadius, Projection* projections, Float4& splits)
{
    splits = DirectionalRingSplits(view, light, nearCount);
    const auto up = Math::Abs(Float3::Dot(light.Direction, Float3::Up)) > 0.9f ? Float3::Right : Float3::Up;
    const auto right = Float3::Normalize(Float3::Cross(up, light.Direction));
    const auto lightUp = Float3::Cross(light.Direction, right);
    const Vector3 absoluteCamera = view.Origin + Vector3(view.Position);
    const double absoluteX = absoluteCamera.X * right.X + absoluteCamera.Y * right.Y + absoluteCamera.Z * right.Z;
    const double absoluteY = absoluteCamera.X * lightUp.X + absoluteCamera.Y * lightUp.Y + absoluteCamera.Z * lightUp.Z;
    const int32 count = nearCount + (outerRadius > splits.Raw[nearCount - 1] ? 1 : 0);
    for (int32 cascade = 0; cascade < count; cascade++)
    {
        const float receiverRadius = cascade < nearCount ? splits.Raw[cascade] : outerRadius;
        // Leave a texel margin for stable snapping without cutting the edge of a receiver sphere.
        const float radius = Math::Max(Math::Ceil(receiverRadius * 16) / 16, 0.01f) * resolution / Math::Max(resolution - 4, 1);
        const double texel = radius * 2.0 / resolution;
        const Float3 center = view.Position + right * (float)(std::round(absoluteX / texel) * texel - absoluteX) +
                              lightUp * (float)(std::round(absoluteY / texel) * texel - absoluteY);
        Matrix lightView, projection, culling;
        Matrix::LookAt(center - light.Direction * radius, center, up, lightView);
        const float extrusion = METERS_TO_UNITS(1000.0f);
        Matrix::OrthoOffCenter(-radius, radius, -radius, radius, -extrusion, radius * 2 + extrusion, culling);
        Matrix::OrthoOffCenter(-radius, radius, -radius, radius, 0, radius * 2, projection);
        RenderView shadowView;
        shadowView.SetUp(lightView, projection);
        projections[cascade].Set(shadowView);
        projections[cascade].Culling = lightView * culling;
    }
}
} // namespace
// Persistent allocation state is separate from the per-render shadow contents.
struct ShadowStageView
{
    struct Allocation
    {
        ShadowAtlasPool* Owner = nullptr;
        Tile* Rects[6] = {};
        int32 Count = 0;
        int32 Resolution = 0;
        int32 ShrinkFrames = 0;
        uint64 LastSeen = 0;
        uint64 LastRendered = 0;
        bool HasContents = false;
        uint8 ValidFaces = 0;
        bool Distant = false;
        Vector3 LightPosition = Vector3::Zero;
        Float3 LightDirection = Float3::Zero;
        Float3 LightUp = Float3::Zero;
        Matrix ProjectionMatrix = Matrix::Identity;
        float Border = 0;
    };
    RenderPipelineShadowData Output;
    ScriptingObjectReference<SceneRenderTask> Task;
    Guid TaskID;
    int32 ViewIndex = 0;
    uint64 Tick = 0;
    int32 AtlasSize = 0;
    Array<ShadowAtlasPool*> Pools;
    Dictionary<Guid, Allocation> Lights;

    ~ShadowStageView()
    {
        Reset();
    }
    void Free(Allocation& allocation)
    {
        for (int32 i = 0; i < allocation.Count; i++)
            allocation.Owner->Free(allocation.Rects[i]);
        allocation = Allocation();
    }
    void Reset()
    {
        for (auto& entry : Lights)
            Free(entry.Value);
        Lights.Clear();
        for (auto* pool : Pools)
            Delete(pool);
        Pools.Clear();
        Output.Atlases.Clear();
        Output.LightAtlases.Clear();
        Output.Atlas = nullptr;
    }
    int32 PoolSlices(int32 resolution, int32 count) const
    {
        // Grow by small pages instead of reserving the legacy 2D atlas's capacity at every resolution.
        // Six point faces or all directional rings still stay in one array for a single light binding.
        const uint64 bytesPerSlice = (uint64)resolution * resolution * 2;
        const int32 pooled = Math::Clamp((int32)((8ull * 1024 * 1024) / bytesPerSlice), 2, 16);
        return Math::Min(Math::Max(count, pooled), (int32)GPUDevice::Instance->Limits.MaximumTexture2DArraySize);
    }
    ShadowAtlasPool* GetPool(int32 resolution, int32 count)
    {
        const int32 slices = PoolSlices(resolution, count);
        if (slices < count)
            return nullptr;
        for (auto* pool : Pools)
            if (pool->Resolution == resolution && pool->Slices == slices &&
                pool->FreeSlots.Count() + pool->Slices - pool->NextSlot >= count)
                return pool;
        auto* pool = New<ShadowAtlasPool>(resolution, slices);
        pool->Texture = GPUDevice::Instance->CreateTexture(TEXT("V2 Uniform Shadow Atlas"));
        PixelFormat format = PixelFormat::Unknown;
        for (auto candidate : {PixelFormat::D16_UNorm, PixelFormat::D24_UNorm_S8_UInt, PixelFormat::D32_Float})
        {
            const auto depthSupport = GPUDevice::Instance->GetFormatFeatures(candidate).Support;
            const auto sampleSupport =
                GPUDevice::Instance->GetFormatFeatures(PixelFormatExtensions::FindShaderResourceFormat(candidate, false)).Support;
            if (EnumHasAllFlags(depthSupport, FormatSupport::DepthStencil | FormatSupport::Texture2D) &&
                EnumHasAllFlags(sampleSupport, FormatSupport::ShaderSample | FormatSupport::ShaderSampleComparison))
            {
                format = candidate;
                break;
            }
        }
        if (format == PixelFormat::Unknown ||
            pool->Texture->Init(GPUTextureDescription::New2D(
                pool->Size, pool->Size, format, GPUTextureFlags::ShaderResource | GPUTextureFlags::DepthStencil, pool->Slices)))
        {
            Delete(pool);
            return nullptr;
        }
        auto* context = GPUDevice::Instance->GetMainContext();
        context->ResetRenderTarget();
        context->ResetSR();
        context->ClearDepth(pool->Texture->ViewArray());
        Pools.Add(pool);
        RenderPipelineShadowAtlas descriptor;
        descriptor.Resolution = resolution;
        descriptor.Texture = pool->Texture;
        Output.Atlases.Add(descriptor);
        return pool;
    }
    bool Allocate(Allocation& allocation, int32 count, int32 requested, Allocation& previous)
    {
        const bool canKeep = allocation.Count == count && allocation.Resolution > 0 && allocation.Owner->Slices == PoolSlices(allocation.Resolution, count);
        if (canKeep && allocation.Resolution == requested)
            return true;
        for (int32 resolution = requested; resolution >= 32; resolution /= 2)
        {
            if (canKeep && allocation.Resolution >= resolution && requested >= allocation.Resolution)
                return true;
            auto* pool = GetPool(resolution, count);
            if (!pool)
                continue;
            Tile* rects[6] = {};
            int32 inserted = 0;
            for (; inserted < count; inserted++)
            {
                rects[inserted] = pool->Insert();
                if (!rects[inserted])
                    break;
            }
            if (inserted == count)
            {
                previous = allocation;
                allocation = Allocation();
                allocation.LastSeen = previous.LastSeen;
                allocation.Owner = pool;
                allocation.Count = count;
                allocation.Resolution = resolution;
                for (int32 i = 0; i < count; i++)
                    allocation.Rects[i] = rects[i];
                return true;
            }
            for (int32 i = 0; i < inserted; i++)
                pool->Free(rects[i]);
        }
        return canKeep;
    }
};
ShadowStage::ShadowStage(const SpawnParams& params) : RenderPipelineStage(params) {}
ShadowStage::~ShadowStage()
{
    SAFE_DELETE_GPU_RESOURCE(DepthReduceState);
    for (auto* view : CachedViews)
        Delete(view);
}
void ShadowStage::Configure(const String& settings)
{
    if (settings.IsEmpty())
        return;
    JsonTools::Document document;
    document.Parse(StringAnsi(settings).Get());
    if (!document.HasParseError() && document.IsObject())
    {
        UseLightShadowDistance = JsonTools::GetBool(document, "UseLightShadowDistance", UseLightShadowDistance);
        CacheDistantShadows = JsonTools::GetBool(document, "CacheDistantShadows", CacheDistantShadows);
        DistantShadowDistance = JsonTools::GetFloat(document, "DistantShadowDistance", DistantShadowDistance);
        VolumetricShadows = JsonTools::GetBool(document, "VolumetricShadows", VolumetricShadows);
        VolumeShadowResolution = JsonTools::GetInt(document, "VolumeShadowResolution", VolumeShadowResolution);
        VolumeShadowSamples = JsonTools::GetInt(document, "VolumeShadowSamples", VolumeShadowSamples);
        MaxVolumeShadowCasters = JsonTools::GetInt(document, "MaxVolumeShadowCasters", MaxVolumeShadowCasters);
        VolumeShadowDistance = JsonTools::GetFloat(document, "VolumeShadowDistance", VolumeShadowDistance);
        DebugAtlasResolution = JsonTools::GetInt(document, "DebugAtlasResolution", DebugAtlasResolution);
        DebugAtlasPage = JsonTools::GetInt(document, "DebugAtlasPage", DebugAtlasPage);
    }
}
void ShadowStage::Init()
{
    AddInput(TEXT("Visibility"), RenderGraphResourceType::LightVisibility, TEXT("Lights.Visibility"));
    AddInput(TEXT("Particles"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Fog"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Lights"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddOutput(TEXT("Shadows"), RenderGraphResourceType::Shadows, TEXT("Shadows.Data"));
    AddOutput(TEXT("Atlas"), RenderGraphResourceType::RenderTarget, TEXT("Shadows.Atlas"));
    AddOutput(TEXT("Allocation Mask"), RenderGraphResourceType::Buffer, TEXT("Shadows.AllocationMask"));
    AddOutput(TEXT("Volume Density"), RenderGraphResourceType::VolumeTexture, TEXT("Shadows.VolumeDensity"));
    AddOutput(TEXT("Projections"), RenderGraphResourceType::Buffer, TEXT("Shadows.Projections"));
}
void ShadowStage::OnBeginFrame(RenderPipeline* pipeline)
{
    Views.Clear();
    for (int32 i = CachedViews.Count() - 1; i >= 0; i--)
    {
        auto* view = CachedViews[i];
        if (view->TaskID.IsValid() && !view->Task)
        {
            Delete(view);
            CachedViews.RemoveAt(i);
        }
        else
            view->Output.Valid = false;
    }
}
StageResult ShadowStage::Render(RenderPipeline* pipeline)
{
    ShadowedLights = DrawnMeshes = Tiles = DroppedLights = LayoutChanges = ResolutionChanges = DistanceCulledLights = AllocationFailures =
        0;
    AtlasOccupancy = 0;
    CachedLights = UpdatedDistantLights = DepthTransfers = 0;
    FrustumCulledLights = CulledPointFaces = CopiedPointFaces = DrawnPointFaces = 0;
    if (!pipeline || !GPUDevice::Instance || !std::isfinite(DistantShadowDistance) || DistantShadowDistance < 0)
        return StageResult::Failed;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    const auto* visibility = GetInputLightVisibility(pipeline, TEXT("Visibility"));
    const auto* origin = viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    const int32 viewIndex = pipeline->ActiveViewpointIndex;
    if (!origin || !buffers || viewIndex < 0)
        return StageResult::Failed;
    // Explicit graph links may refer to a different view; never reuse its visibility.
    if (visibility && (visibility->Origin != origin->Value.Translation || visibility->ViewProjection != viewpoint->View * viewpoint->Projection)) visibility = nullptr;
    const Guid taskID = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->GetID() : Guid::Empty;
    ShadowStageView* cachedView = nullptr;
    for (auto* item : CachedViews)
        if (item->TaskID == taskID && item->ViewIndex == viewIndex)
        {
            cachedView = item;
            break;
        }
    if (!cachedView)
    {
        cachedView = New<ShadowStageView>();
        cachedView->Task = pipeline->ActiveRenderTask;
        cachedView->TaskID = taskID;
        cachedView->ViewIndex = viewIndex;
        CachedViews.Add(cachedView);
    }
    auto& allocationState = *cachedView;
    allocationState.Tick++;
    if (viewIndex >= Views.Count())
        Views.AddZeroed(viewIndex + 1 - Views.Count());
    Views[viewIndex] = &allocationState.Output;
    auto& frame = allocationState.Output;
    frame.Valid = false;
    frame.VolumeShadows->Clear();
    VolumeShadowCasters = DroppedVolumeShadowCasters = 0;
    frame.LightAddresses.Clear();
    frame.LightAtlases.Clear();
    frame.Atlas = nullptr;
    frame.DebugAllocationMask = nullptr;
    frame.Projections.Clear();
    frame.Projections.Write(Float4::Zero);
    frame.Origin = origin->Value.Translation;
    frame.ViewProjection = viewpoint->View * viewpoint->Projection;
    RenderContext main;
    main.Buffers = buffers;
    main.Task = pipeline->ActiveRenderTask;
    main.List = RenderList::GetFromPool();
    auto& view = main.View;
    view.SetUp(viewpoint->View, viewpoint->Projection);
    view.Origin = frame.Origin;
    view.Position = view.IV.GetTranslation();
    view.Direction = view.IV.GetForward();
    if (main.Task)
    {
        view.Flags = main.Task->View.Flags;
        view.RenderLayersMask = main.Task->View.RenderLayersMask;
        view.MaxShadowsQuality = main.Task->View.MaxShadowsQuality;
        view.IsOfflinePass = main.Task->View.IsOfflinePass;
    }
    view.Pass = DrawPass::GBuffer;
    const BoundingFrustum projectionFrustum(viewpoint->Projection);
    view.Near = Math::Abs(projectionFrustum.GetNear().D);
    view.Far = Math::Abs(projectionFrustum.GetFar().D);
    view.Prepare(main);
    view.TemporalAAJitter=viewpoint->TemporalJitter;view.PrevViewProjection=viewpoint->PreviousViewProjection;view.PrevOrigin=viewpoint->PreviousOrigin;
    Float4 fogFilterProfile = Float4::Zero;
    Float4 fogFilterSettings = Float4::Zero;
    float haloRadius = 0;
    float haloConeAngle = 0;
    if (EnumHasAnyFlags(view.Flags, ViewFlags::Fog))
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Fog")))
            if (auto* source = proxy ? dynamic_cast<IRenderPipelineFogDataProxy*>(proxy->GetSourceProxy()) : nullptr)
                if (auto* fog = source->GetFog())
                {
                    ShaderExponentialHeightFogData data = {};
                    fog->GetExponentialHeightFogData(view, data);
                    const float scatteringWeight = data.ScatteringAlbedoIntensity.W * Math::Saturate(Math::Max(data.ScatteringAlbedoIntensity.X,
                        Math::Max(data.ScatteringAlbedoIntensity.Y, data.ScatteringAlbedoIntensity.Z)));
                    if (data.FogDensity > 0 && scatteringWeight > 0)
                    {
                        fogFilterProfile = Float4(data.FogDensity, data.FogHeight, data.FogHeightFalloff, data.ScatteringSettings.X);
                        fogFilterSettings = Float4(scatteringWeight, data.ScatteringSettings.Y, 0, 0);
                        haloRadius = data.ScatteringSettings.X * data.ScatteringAlbedoIntensity.W;
                        haloConeAngle = Math::Atan(0.5f * Math::Sqrt(Math::Max(1 - data.ScatteringSettings.Y, 0.0f))) * RadiansToDegrees;
                    }
                    break;
                }
    frame.Quality = Math::Clamp(Math::Min((int32)Graphics::ShadowsQuality, (int32)view.MaxShadowsQuality), 0, 3);
    auto* context = GPUDevice::Instance->GetMainContext();
    if (!EnumHasAnyFlags(view.Flags, ViewFlags::Shadows))
    {
        frame.Projections.Flush(context);
        frame.Valid = true;
        RenderList::ReturnToPool(main.List);
        return StageResult::Completed;
    }
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Lights")))
        if (auto* light = proxy ? dynamic_cast<IRenderPipelineLightDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            light->AppendLightData(main);
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Particles")))
        if (auto* geometry = proxy ? dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            geometry->SubmitLighting(main);
    Array<RenderLightData*> lights;
    for (auto& light : main.List->DirectionalLights)
        if (light.CanRenderShadow(view))
            lights.Add(&light);
    Dictionary<Guid, uint8> pointFaces;
    const auto addLocalLights = [&](auto& localLights) {
        for (auto& light : localLights)
        {
            if (visibility && visibility->IsKnownOccluded(light.ID)) continue;
            // Separate casting eligibility from the legacy camera-distance policy and atlas capacity.
            if (!light.RenderLightData::CanRenderShadow(view) || light.Radius <= METERS_TO_UNITS(0.1f))
                continue;
            if (UseLightShadowDistance && !light.CanRenderShadow(view))
            {
                DistanceCulledLights++;
                continue;
            }
            // Includes generated particle lights, before allocating, copying or drawing any shadow slice.
            const float radius = light.Radius + haloRadius;
            const Vector3 extent(radius);
            if (!viewpoint->Frustum.Intersects(BoundingBox(Vector3(light.Position) - extent, Vector3(light.Position) + extent)))
            {
                FrustumCulledLights++;
                continue;
            }
            if (light.IsPointLight)
            {
                const uint8 mask = PointShadowFaces(viewpoint->Frustum, light.Position, radius);
                if (!mask)
                {
                    FrustumCulledLights++;
                    continue;
                }
                pointFaces.Add(light.ID, mask);
            }
            lights.Add(&light);
        }
    };
    addLocalLights(main.List->SpotLights);
    addLocalLights(main.List->PointLights);
    if (VolumetricShadows)
    {
        Array<IRenderPipelineDataProxy*> volumeObjects = GetInputDataProxies(pipeline, TEXT("Objects"));
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Particles")))
            if (!volumeObjects.Contains(proxy)) volumeObjects.Add(proxy);
        frame.VolumeShadows->Build(volumeObjects, main, lights, VolumeShadowResolution, VolumeShadowSamples, MaxVolumeShadowCasters, VolumeShadowDistance);
    }
    VolumeShadowCasters = frame.VolumeShadows->Count;
    DroppedVolumeShadowCasters = frame.VolumeShadows->Dropped;
    // Stable ordering prevents atlas placement from following dictionary iteration order.
    for (int32 i = 1; i < lights.Count(); i++)
    {
        auto* item = lights[i];
        int32 j = i;
        while (j > 0 && ((lights[j - 1]->IsDirectionalLight < item->IsDirectionalLight) ||
                         (lights[j - 1]->IsDirectionalLight == item->IsDirectionalLight && GetHash(lights[j - 1]->ID) > GetHash(item->ID))))
        {
            lights[j] = lights[j - 1];
            j--;
        }
        lights[j] = item;
    }
    if (lights.HasItems())
    {
        if (!DepthReduceState || !DepthReduceState->IsValid())
        {
            auto* shader = GPUDevice::Instance->QuadShader;
            if (!shader || !shader->GetPS("PS_ShadowDepthReduce") || !shader->GetCB(0) || shader->GetCB(0)->GetSize() != sizeof(Float4) ||
                !shader->GetCB(2) || shader->GetCB(2)->GetSize() != sizeof(Float4) || !shader->GetCB(3) ||
                shader->GetCB(3)->GetSize() != sizeof(Float4) * 2)
            {
                RenderList::ReturnToPool(main.List);
                return StageResult::Failed;
            }
            if (!DepthReduceState)
                DepthReduceState = GPUDevice::Instance->CreatePipelineState();
            auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
            description.PS = shader->GetPS("PS_ShadowDepthReduce");
            description.DepthEnable = description.DepthWriteEnable = true;
            description.DepthFunc = ComparisonFunc::Always;
            if (DepthReduceState->Init(description))
            {
                RenderList::ReturnToPool(main.List);
                return StageResult::Failed;
            }
        }
        const int32 baseAtlasSize = Math::Min(1024 << Math::Clamp((int32)Graphics::ShadowMapsQuality, 0, 3),
                                              (int32)GPUDevice::Instance->Limits.MaximumTexture2DSize);
        const int32 hdResolution =
            Math::Clamp((int32)pipeline->DynamicShadowHDResolution, 32, (int32)GPUDevice::Instance->Limits.MaximumTexture2DSize);
        if (allocationState.AtlasSize != baseAtlasSize)
        {
            allocationState.Reset();
            allocationState.AtlasSize = baseAtlasSize;
        }
        for (auto* light : lights)
            if (auto* allocation = allocationState.Lights.TryGet(light->ID))
            {
                // A light returning after a visibility gap may have missed moving casters.
                if (allocationState.Tick - allocation->LastSeen > 1)
                    allocation->ValidFaces = 0;
                allocation->LastSeen = allocationState.Tick;
            }
        Array<Guid> retired;
        for (const auto& entry : allocationState.Lights)
            if (allocationState.Tick - entry.Value.LastSeen > 8)
                retired.Add(entry.Key);
        for (const auto& id : retired)
        {
            allocationState.Free(allocationState.Lights[id]);
            allocationState.Lights.Remove(id);
            LayoutChanges++;
        }
        // Refresh the oldest stable distant light first. Near lights, cold allocations and changed projections are never postponed.
        Guid refreshLight = Guid::Empty;
        uint64 oldest = MAX_uint64;
        for (auto* light : lights)
        {
            if (light->IsDirectionalLight)
                continue;
            auto& allocation = allocationState.Lights[light->ID];
            const auto* local = (const RenderLocalLightData*)light;
            const float distance = Math::Max(0.0f, Float3::Distance(light->Position, view.Position) - local->Radius);
            allocation.Distant = CacheDistantShadows && distance > DistantShadowDistance * (allocation.Distant ? 0.9f : 1.1f);
            if (allocation.Distant && allocation.HasContents && allocation.LastRendered < oldest)
            {
                refreshLight = light->ID;
                oldest = allocation.LastRendered;
            }
        }
        Array<Caster> casters;
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Objects")))
        {
            auto* mesh = proxy ? dynamic_cast<IRenderPipelineMeshDataProxy*>(proxy->GetSourceProxy()) : nullptr;
            auto* transform = mesh ? mesh->GetWorldTransform() : nullptr;
            if (!transform)
                continue;
            auto* relative = transform->RelativeTo(*origin);
            Caster caster;
            caster.Mesh = mesh;
            const bool valid = relative && relative->TryGetMatrix(caster.World) && Finite(caster.World);
            if (relative)
                Delete(relative);
            if (!valid)
                continue;
            if (auto* bounds = mesh->GetWorldBounds())
            {
                auto* relativeBounds = bounds->RelativeTo(*origin);
                caster.HasBounds = relativeBounds && relativeBounds->TryGetBoundingBox(caster.Bounds) && !relativeBounds->IsEmpty();
                if (relativeBounds)
                    Delete(relativeBounds);
            }
            casters.Add(caster);
        }
        context->ResetRenderTarget();
        context->ResetSR();

        for (auto* light : lights)
        {
            const int32 nearCount = light->IsDirectionalLight ? Math::Clamp(((RenderDirectionalLightData*)light)->CascadeCount, 1, 4) : 0;
            const float outerRadius = light->IsDirectionalLight ? DirectionalVisibleRadius(view) : 0;
            const bool outerCascade =
                light->IsDirectionalLight &&
                outerRadius > DirectionalRingSplits(view, *(RenderDirectionalLightData*)light, nearCount).Raw[nearCount - 1];
            const int32 count = light->IsPointLight ? 6 : light->IsDirectionalLight ? nearCount + (outerCascade ? 1 : 0) : 1;
            auto& allocation = allocationState.Lights[light->ID];
            allocation.LastSeen = allocationState.Tick;
            int32 requested = light->ShadowsResolution > 0
                                  ? Math::Min(light->ShadowsResolution, (int32)GPUDevice::Instance->Limits.MaximumTexture2DSize)
                                  : (light->IsDirectionalLight ? baseAtlasSize / 4 : hdResolution);
            if (!light->IsDirectionalLight && light->ShadowsResolution == 0)
            {
                const float pixels = hdResolution * Math::Saturate(light->ScreenSize);
                if (allocation.Resolution > 0)
                {
                    requested = Math::Min(allocation.Resolution, hdResolution);
                    while (requested < hdResolution && pixels > requested * 1.8f)
                        requested *= 2;
                    if (pixels < allocation.Resolution * 0.75f)
                    {
                        if (++allocation.ShrinkFrames >= 8)
                            while (requested > 32 && pixels < requested * 0.75f)
                                requested /= 2;
                    }
                    else
                        allocation.ShrinkFrames = 0;
                }
                else
                    while (requested > 32 && requested > pixels)
                        requested /= 2;
            }
            const bool distant = allocation.Distant;
            if (distant && light->ShadowsResolution == 0)
                requested = Math::Min(requested, 64);
            const int32 previousResolution = allocation.Resolution;
            Tile* previousRect = allocation.Count ? allocation.Rects[0] : nullptr;
            ShadowStageView::Allocation previous;
            if (!allocationState.Allocate(allocation, count, requested, previous))
            {
                DroppedLights++;
                AllocationFailures++;
                continue;
            }
            if (previousRect != allocation.Rects[0])
                LayoutChanges++;
            if (previousResolution && previousResolution != allocation.Resolution)
                ResolutionChanges++;
            allocation.Distant = distant;
            const int32 resolution = allocation.Resolution;
            const int32 atlasSize = allocation.Owner->Size;
            auto* atlasTexture = allocation.Owner->Texture;
            Projection projections[6];
            for (int32 i = 0; i < count; i++)
                projections[i].Rect = allocation.Rects[i];
            float normalOffset = light->ShadowsNormalOffsetScale * METERS_TO_UNITS(1.0f) / resolution;
            float bias = light->ShadowsDepthBias;
            // Port Flax's filter/resolution bias compensation, including local-light radius scaling.
            const int32 mapQuality = Math::Clamp((int32)Graphics::ShadowMapsQuality, 0, 3);
            static const float depthBias[4][4] = {
                {0.003f, 0.001f, 0, 0}, {0.008f, 0.003f, 0.001f, 0}, {0.012f, 0.006f, 0.002f, 0}, {0, 0, 0, 0}};
            bias += depthBias[frame.Quality][mapQuality];
            float strength = Math::Saturate(light->ShadowsStrength);
            if (!light->IsDirectionalLight)
            {
                static const float normalBias[4][4] = {{0, 0, 0, 0}, {25, 10, 0, 0}, {20, 15, 5, 0}, {0, 0, 0, 0}};
                normalOffset += normalBias[frame.Quality][mapQuality];
                const auto* local = (RenderLocalLightData*)light;
                normalOffset *= Math::Lerp(1.0f, Math::Lerp(10.0f, 50.0f, Math::Saturate(local->Radius / METERS_TO_UNITS(500.0f))),
                                           Math::Saturate(local->Radius / METERS_TO_UNITS(100.0f)));
                if (UseLightShadowDistance)
                {
                    const float fadeDistance = Math::Max(light->ShadowsFadeDistance, 0.1f);
                    strength *= 1 - Math::Saturate((Float3::Distance(light->Position, view.Position) - local->Radius -
                                                    Math::Min(view.Far, light->ShadowsDistance) + fadeDistance) /
                                                   fadeDistance);
                }
            }
            Float4 splits = Float4::Zero;
            const float blend = Graphics::AllowCSMBlending && light->IsDirectionalLight
                                    ? Math::Saturate(((RenderDirectionalLightData*)light)->CascadeBlendSize)
                                    : 0;
            if (light->IsDirectionalLight)
                DirectionalProjections(view, *(RenderDirectionalLightData*)light, nearCount, resolution, outerCascade ? outerRadius : 0,
                                       projections, splits);
            else
                for (int32 tile = 0; tile < count; tile++)
                {
                    RenderView shadowView;
                    if (light->IsPointLight)
                    {
                        auto* local = (RenderPointLightData*)light;
                        const float border = frame.Quality + 1.0f;
                        shadowView.SetUpCube(METERS_TO_UNITS(0.1f), local->Radius + haloRadius, light->Position, 110.0f * DegreesToRadians);
                        shadowView.NonJitteredProjection = shadowView.Projection;
                        Matrix::Invert(shadowView.Projection, shadowView.IP);
                        shadowView.SetFace(tile);
                        projections[tile].Border = border;
                    }
                    else
                    {
                        auto* local = (RenderSpotLightData*)light;
                        shadowView.SetProjector(METERS_TO_UNITS(0.1f), local->Radius + haloRadius, light->Position, light->Direction, local->UpVector,
                                                Math::Min(local->OuterConeAngle + haloConeAngle, 85.0f) * 2);
                    }
                    projections[tile].Set(shadowView);
                }
            bool valid = true;
            for (int32 i = 0; i < count; i++)
                valid &= Finite(projections[i].WorldToShadow);
            if (!valid)
            {
                allocationState.Free(allocation);
                allocationState.Free(previous);
                DroppedLights++;
                continue;
            }
            const Vector3 worldLightPosition = frame.Origin + Vector3(light->Position);
            const Float3 lightUp = light->IsSpotLight ? ((const RenderSpotLightData*)light)->UpVector : Float3::Zero;
            const auto matchesProjection = [&](const ShadowStageView::Allocation& cached) {
                return cached.HasContents && Vector3::DistanceSquared(cached.LightPosition, worldLightPosition) <= 0.0001 &&
                       cached.LightDirection == light->Direction && cached.LightUp == lightUp &&
                       cached.ProjectionMatrix == projections[0].MatrixProjection && cached.Border == projections[0].Border;
            };
            // Retain the budgeted distant cache. Its scheduled updates must produce valid contents even when occluded.
            const uint64 predicate = !distant && visibility && visibility->Origin == view.Origin && visibility->ViewProjection == viewpoint->View * viewpoint->Projection ? visibility->GetQuery(light->ID) : 0;
            const bool transfer =
                !predicate && !light->IsDirectionalLight && previous.Count == count && previous.Resolution >= resolution && matchesProjection(previous);
            const bool changedProjection = !matchesProjection(allocation);
            const bool redraw = !transfer && (predicate || !distant || changedProjection || light->ID == refreshLight);
            const uint8 requiredFaces = light->IsPointLight ? pointFaces[light->ID] : (1 << count) - 1;
            if (changedProjection)
                allocation.ValidFaces = 0;
            // Dropped faces must be refreshed immediately when they become relevant again.
            allocation.ValidFaces &= requiredFaces;
            bool copiedAny = false, drawnAny = false;
            frame.LightAtlases.Add(light->ID, atlasTexture);
            const uint32 address = frame.Projections.Data.Count() / sizeof(Float4);
            frame.LightAddresses.Add(light->ID, address);
            auto* packed = frame.Projections.WriteReserve<Float4>(4);
            Color32 bits((byte)(Math::Clamp(light->ShadowsSharpness, 0.0f, 10.0f) * 25.5f), (byte)(strength * 255),
                         (byte)(light->IsDirectionalLight ? nearCount | (outerCascade ? 0x10 : 0) : count), (byte)(blend * 255));
            float packedBits;
            Platform::MemoryCopy(&packedBits, &bits, sizeof(float));
            packed[0] = Float4(packedBits, Math::Max(light->ShadowsFadeDistance, 0.1f), normalOffset, bias);
            packed[1] = splits;
            packed[2] = fogFilterProfile;
            packed[3] = fogFilterSettings;
            for (int32 tile = 0; tile < count; tile++)
            {
                const auto& projection = projections[tile];
                const auto* rect = projection.Rect;
                packed = frame.Projections.WriteReserve<Float4>(5);
                packed[0] = Float4((rect->Width - projection.Border * 2) / atlasSize, (rect->Height - projection.Border * 2) / atlasSize,
                                   rect->Slice + projection.Border / atlasSize, projection.Border / atlasSize);
                packed[1] = projection.WorldToShadow.GetColumn1();
                packed[2] = projection.WorldToShadow.GetColumn2();
                packed[3] = projection.WorldToShadow.GetColumn3();
                packed[4] = projection.WorldToShadow.GetColumn4();
                const uint8 faceBit = 1 << tile;
                if (!(requiredFaces & faceBit))
                {
                    if (light->IsPointLight)
                        CulledPointFaces++;
                    continue;
                }
                const bool copyFace = transfer && (previous.ValidFaces & faceBit);
                const bool drawFace = !copyFace && (redraw || !(allocation.ValidFaces & faceBit));
                if (!drawFace && !copyFace)
                    continue;
                // Array slices can use a native depth clear instead of rasterizing a full-resolution clear quad.
                context->ResetRenderTarget();
                context->ResetSR();
                context->ClearDepth(atlasTexture->View(rect->Slice));
                if (copyFace)
                {
                    PROFILE_GPU_CPU("V2 Shadow Depth Transfer");
                    const auto* source = previous.Rects[tile];
                    const float border = light->IsPointLight ? frame.Quality + 1.0f : 0.0f;
                    Float4 sourceRect(source->Width - border * 2, source->Height - border * 2, border, border);
                    GPUTexture* sourceTexture = previous.Owner->Texture;
                    int32 sourceSlice = source->Slice, sourceResolution = previous.Resolution;
                    GPUTexture* scratch = nullptr;
                    auto* shader = GPUDevice::Instance->QuadShader;
                    do
                    {
                        const int32 nextResolution = Math::Max(resolution, sourceResolution / 2);
                        const bool last = nextResolution == resolution;
                        GPUTexture* target = last ? atlasTexture
                                                  : RenderTargetPool::Get(GPUTextureDescription::New2D(
                                                        nextResolution, nextResolution, atlasTexture->Format(),
                                                        GPUTextureFlags::ShaderResource | GPUTextureFlags::DepthStencil, 2));
                        if (!target || !target->IsAllocated())
                        {
                            if (scratch)
                                RenderTargetPool::Release(scratch);
                            if (!last && target)
                                RenderTargetPool::Release(target);
                            context->ResetRenderTarget();
                            context->ResetSR();
                            allocationState.Free(previous);
                            RenderList::ReturnToPool(main.List);
                            return StageResult::Failed;
                        }
                        const int32 targetSlice = last ? rect->Slice : 0;
                        const Float4 destination(border, border, nextResolution - border * 2, nextResolution - border * 2);
                        const Float4 slice[2] = {Float4((float)sourceSlice, 0, 0, 0), Float4::Zero};
                        context->ResetRenderTarget();
                        context->ResetSR();
                        context->SetRenderTarget(target->View(targetSlice), (GPUTextureView*)nullptr);
                        context->UpdateCB(shader->GetCB(0), &sourceRect);
                        context->BindCB(0, shader->GetCB(0));
                        context->UpdateCB(shader->GetCB(2), &destination);
                        context->BindCB(2, shader->GetCB(2));
                        context->UpdateCB(shader->GetCB(3), slice);
                        context->BindCB(3, shader->GetCB(3));
                        context->SetViewportAndScissors(Viewport(destination.X, destination.Y, destination.Z, destination.W));
                        context->BindSR(0, sourceTexture->ViewArray());
                        context->SetState(DepthReduceState);
                        context->DrawFullscreenTriangle();
                        context->ResetRenderTarget();
                        context->ResetSR();
                        if (scratch)
                            RenderTargetPool::Release(scratch);
                        scratch = last ? nullptr : target;
                        sourceTexture = target;
                        sourceSlice = targetSlice;
                        sourceResolution = nextResolution;
                        sourceRect = Float4(destination.Z, destination.W, destination.X, destination.Y);
                    } while (sourceResolution != resolution);
                    allocation.ValidFaces |= faceBit;
                    copiedAny = true;
                    if (light->IsPointLight)
                        CopiedPointFaces++;
                    continue;
                }
                PROFILE_GPU_CPU("V2 Shadow Geometry");
                RenderContext shadow;
                shadow.IsShadowPass = true;
                shadow.Task = main.Task;
                shadow.Buffers = buffers;
                shadow.List = RenderList::GetFromPool();
                shadow.LodProxyView = &view;
                shadow.View.SetUp(projection.View, projection.MatrixProjection);
                shadow.View.Origin = view.Origin;
                shadow.View.Position = shadow.View.IV.GetTranslation();
                shadow.View.Direction = shadow.View.IV.GetForward();
                shadow.View.Pass = DrawPass::Depth;
                shadow.View.DepthPassDepthClip = !light->IsDirectionalLight;
                shadow.View.Flags = view.Flags;
                shadow.View.RenderLayersMask = view.RenderLayersMask;
                shadow.View.IsOfflinePass = view.IsOfflinePass;
                shadow.View.PrepareCache(shadow, (float)resolution, (float)resolution, Float2::Zero, &view);
                shadow.View.CullingFrustum.SetMatrix(projection.Culling);
                for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Objects")))
                    if (auto* geometry = proxy ? dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()) : nullptr)
                    {
                        const int32 before = shadow.List->DrawCalls.Count() + shadow.List->BatchedDrawCalls.Count();
                        RenderPipelineGeometrySubmission::Submit(*pipeline, *proxy, shadow);
                        DrawnMeshes += shadow.List->DrawCalls.Count() + shadow.List->BatchedDrawCalls.Count() - before;
                    }
                for (const auto& caster : casters)
                {
                    if (caster.HasBounds && !shadow.View.CullingFrustum.Intersects(caster.Bounds))
                        continue;
                    DrawnMeshes += RenderPipelineGeometrySubmission::SubmitMesh(*caster.Mesh, caster.World, shadow, nullptr, true, pipeline);
                }

                shadow.List->SortDrawCalls(shadow, false, DrawCallsListType::Depth, DrawPass::Depth);
                context->ResetRenderTarget();
                context->ResetSR();
                context->SetViewportAndScissors(Viewport(rect->X + projection.Border, rect->Y + projection.Border,
                                                         rect->Width - projection.Border * 2, rect->Height - projection.Border * 2));
                context->SetRenderTarget(atlasTexture->View(rect->Slice), (GPUTextureView*)nullptr);
                context->SetDrawPredicate(predicate);
                shadow.List->ExecuteDrawCalls(shadow, DrawCallsListType::Depth);
                context->SetDrawPredicate(0);
                RenderList::ReturnToPool(shadow.List);
                Tiles++;
                allocation.ValidFaces |= faceBit;
                drawnAny = true;
                if (light->IsPointLight)
                    DrawnPointFaces++;
            }
            if (copiedAny)
                DepthTransfers++;
            if (!drawnAny && !copiedAny)
                CachedLights++;
            if (drawnAny && distant)
                UpdatedDistantLights++;
            if (drawnAny || copiedAny)
            {
                allocation.HasContents = allocation.ValidFaces != 0;
                allocation.LastRendered = drawnAny ? allocationState.Tick : previous.LastRendered;
                allocation.LightPosition = worldLightPosition;
                allocation.LightDirection = light->Direction;
                allocation.LightUp = lightUp;
                allocation.ProjectionMatrix = projections[0].MatrixProjection;
                allocation.Border = projections[0].Border;
            }
            allocationState.Free(previous);
            ShadowedLights++;
        }
    }
    context->ResetRenderTarget();
    context->ResetSR();
    for (int32 i = allocationState.Pools.Count() - 1; i >= 0; i--)
    {
        auto* pool = allocationState.Pools[i];
        if (pool->NextSlot != pool->FreeSlots.Count())
            continue;
        for (int32 j = frame.Atlases.Count() - 1; j >= 0; j--)
            if (frame.Atlases[j].Texture == pool->Texture)
                frame.Atlases.RemoveAt(j);
        Delete(pool);
        allocationState.Pools.RemoveAt(i);
    }
    uint64 reserved = 0, capacity = 0;
    for (const auto& entry : allocationState.Lights)
        reserved += (uint64)entry.Value.Count * entry.Value.Resolution * entry.Value.Resolution;
    for (auto* pool : allocationState.Pools)
        capacity += (uint64)pool->Size * pool->Size * pool->Slices;
    if (capacity)
        AtlasOccupancy = (float)reserved / capacity;
    for (auto* pool : allocationState.Pools)
    {
        if (!pool->OccupancyDirty)
            continue;
        pool->Occupancy.Clear();
        for (int32 slice = 0; slice < pool->Slices; slice++)
            pool->Occupancy.Write((uint32)(slice < pool->NextSlot && !pool->FreeSlots.Contains(slice)));
        pool->Occupancy.Flush(context);
        pool->OccupancyDirty = false;
    }
    // Debug selection is independent of the atlas bound for each light during lighting.
    frame.Atlas = nullptr;
    int32 selectedResolution = DebugAtlasResolution;
    if (selectedResolution == 0)
        for (const auto& entry : allocationState.Lights)
            if (entry.Value.LastSeen == allocationState.Tick && entry.Value.HasContents)
                selectedResolution = Math::Max(selectedResolution, entry.Value.Resolution);
    int32 page = 0;
    for (const auto& atlas : frame.Atlases)
        if (atlas.Resolution == selectedResolution && page++ == Math::Max(0, DebugAtlasPage))
        {
            frame.Atlas = atlas.Texture;
            for (auto* pool : allocationState.Pools)
                if (pool->Texture == atlas.Texture)
                    frame.DebugAllocationMask = pool->Occupancy.GetBuffer();
            break;
        }
    frame.Projections.Flush(context);
    frame.Valid = true;
    RenderList::ReturnToPool(main.List);
    return StageResult::Completed;
}
RenderPipelineShadowData* ShadowStage::GetOutputShadows(const String& name, int32 index) const
{
    return name == TEXT("Shadows") && index >= 0 && index < Views.Count() && Views[index] && Views[index]->Valid ? Views[index] : nullptr;
}
GPUResource* ShadowStage::GetOutputGPUResource(const String& name, int32 index) const
{
    if (index < 0 || index >= Views.Count() || !Views[index] || !Views[index]->Valid)
        return nullptr;
    if (name == TEXT("Atlas"))
        return Views[index]->LightAddresses.HasItems() ? Views[index]->Atlas : nullptr;
    if (name == TEXT("Allocation Mask"))
        return Views[index]->DebugAllocationMask;
    if (name == TEXT("Volume Density"))
        return Views[index]->VolumeShadows->Count ? Views[index]->VolumeShadows->Atlas : nullptr;
    if (name == TEXT("Projections"))
        return Views[index]->Projections.GetBuffer();
    return nullptr;
}
