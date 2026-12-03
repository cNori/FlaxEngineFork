// Copyright (c) Wojciech Figat. All rights reserved.

#include "../VolumetricFogRenderer.h"
#include "../LightEmissionRenderer.h"
#include "../MaterialVolumeRenderer.h"
#include "../RenderPipelineLightVisibility.h"
#include "../IRenderPipelineWorldScene.h"
#include "../RenderPipelineShadowData.h"
#include "../VolumeShadowRenderer.h"
#include "Engine/Renderer/Lighting/ShadowsPass.h"
#include "Engine/Renderer/DrawCall.h"
#include "Engine/Renderer/GBufferPass.h"
#include "Engine/Renderer/GI/DynamicDiffuseGlobalIllumination.h"
#include "Engine/Graphics/Graphics.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderTools.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/GPULimits.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/Shaders/GPUVertexLayout.h"
#include "Engine/Content/Assets/CubeTexture.h"
#include "Engine/Content/Content.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Engine/Units.h"

// Must match shader source
int32 VolumetricFogGridInjectionGroupSize = 4;
int32 VolumetricFogIntegrationGroupSize = 8;
#define VOLUMETRIC_FOG_GRID_Z_LINEAR 1

GPU_CB_STRUCT(SkyLightData {
    Float3 MultiplyColor;
    float VolumetricScatteringIntensity;
    Float3 AdditiveColor;
    float Dummy0;
});

GPU_CB_STRUCT(Data {
    ShaderGBufferData GBuffer;

    Float3 GlobalAlbedo;
    float GlobalExtinctionScale;

    Float3 GlobalEmissive;
    float HistoryWeight;

    Float3 GridSize;
    uint32 MissedHistorySamplesCount;

    uint32 GridSizeIntX;
    uint32 GridSizeIntY;
    uint32 GridSizeIntZ;
    float PhaseG;

    Float2 VolumetricFogRange;
    float Orthographic;
    float InverseSquaredLightDistanceBiasScale;

    Float4 FogParameters;
    Float4 GridSliceParameters;

    Matrix PrevWorldToClip;

    Float4 FrameJitterOffsets[8];

    ShaderLightData DirectionalLight;
    SkyLightData SkyLight;
    DynamicDiffuseGlobalIlluminationPass::ConstantsData DDGI;
    Float4 FogScatteringSettings;
    GlobalSDFRenderer::ConstantsData SDF;
    Float4 SDFTracing;
    Float4 ViewUV;
});

GPU_CB_STRUCT(PerLight {
    Float2 SliceToDepth;
    int32 MinZ;
    float LocalLightScatteringIntensity;

    Float4 ViewSpaceBoundingSphere;
    Matrix ViewToVolumeClip;

    ShaderLightData LocalLight;
    Float4 EmissionRight;
    Float4 EmissionUp;
});

struct FrameCache
{
    Float3 GridSize;
    int32 GridPixelSize;
    int32 GridSizeZ;
    bool FogJitter;
    float HistoryWeight;
    int32 MissedHistorySamplesCount;
    float InverseSquaredLightDistanceBiasScale;
    float SphereRasterizeRadiusBias;
    Data Data;
};

namespace
{
// Kept with the view's render buffers, so captures and other cameras cannot share history metadata.
struct FogHistoryState : RenderBuffers::CustomBuffer
{
    VolumetricFogOptions Options = {};
    Matrix Projection = Matrix::Identity;
    IFogRenderer* Renderer = nullptr;
    float Near = 0, Far = 0, Start = 0;
    bool Valid = false;
};
// Store the actual grid mapping with its view, including a trimmed local-only
// near plane. Repeated executions must publish this mapping unchanged.
struct FogGridState : RenderBuffers::CustomBuffer
{
    GPUTexture* Transmission = nullptr;
    ~FogGridState() { RenderTargetPool::Release(Transmission,3); }
    Float4 SliceParameters = Float4::One;
    Float4 ViewUV = Float4(1, 1, 0, 0);
    uint64 Frame = 0;
    float ParticleDepthCell = 0;
    int32 ParticleQuality = -1;
    uint64 ParticleDepthFrame = 0;
    uint32 ParticleDepthShrinkFrames = 0;
};
bool SameFogOptions(const VolumetricFogOptions& a, const VolumetricFogOptions& b)
{
    return a.Enable == b.Enable && a.ScatteringDistribution == b.ScatteringDistribution && a.Albedo == b.Albedo &&
           a.Emissive == b.Emissive && a.ExtinctionScale == b.ExtinctionScale && a.Distance == b.Distance &&
           a.FogParameters == b.FogParameters;
}
bool SameProjectionShape(const Matrix& a, const Matrix& b)
{
    // M31/M32 carry TAA jitter; that changes every frame without changing the lens.
    return a.M11 == b.M11 && a.M22 == b.M22 && a.M33 == b.M33 && a.M34 == b.M34 && a.M43 == b.M43 && a.M44 == b.M44;
}
} // namespace
String VolumetricFogRenderer::ToString() const
{
    return TEXT("VolumetricFogPass");
}

bool VolumetricFogRenderer::Init()
{
    const auto& limits = GPUDevice::Instance->Limits;
    _isSupported = limits.HasGeometryShaders && limits.HasVolumeTextureRendering && limits.HasCompute && limits.HasInstancing;

    // Create pipeline states
    _psInjectLight.CreatePipelineStates();

    // Load assets
    _shader = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/Lighting/VolumetricFog"));
    if (_shader == nullptr)
        return true;
    BIND_SHADER_RELOADING(_shader, VolumetricFogRenderer, OnShaderReloading);

    return false;
}

bool VolumetricFogRenderer::setupResources()
{
    if (!_shader->IsLoaded())
        return true;
    auto shader = _shader->GPU;
    CHECK_INVALID_SHADER_PASS_CB_SIZE(shader, 0, Data);
    // CB1 is used for per-draw info (ObjectIndex)
    CHECK_INVALID_SHADER_PASS_CB_SIZE(shader, 2, PerLight);

    // Cache compute shaders
    _csInitialize = shader->GetCS("CS_Initialize");
    _csLightScattering.Get(shader, "CS_LightScattering");
    _csFinalIntegration = shader->GetCS("CS_FinalIntegration");

    // Create pipeline stages
    GPUPipelineState::Description psDesc;
    if (!_psInjectLight.IsValid())
    {
        psDesc = GPUPipelineState::Description::DefaultFullscreenTriangle;
        psDesc.BlendMode = BlendingMode::Add;
        psDesc.VS = shader->GetVS("VS_WriteToSlice");
        psDesc.GS = shader->GetGS("GS_WriteToSlice");
        if (_psInjectLight.Create(psDesc, shader, "PS_InjectLight"))
            return true;
    }

    return false;
}

void VolumetricFogRenderer::Dispose()
{
    // Base
    RendererPassBase::Dispose();

    // Cleanup
    _psInjectLight.Delete();
    _csInitialize = nullptr;
    _csLightScattering.Clear();
    _csFinalIntegration = nullptr;
    SAFE_DELETE_GPU_RESOURCE(_vbCircleRasterize);
    SAFE_DELETE_GPU_RESOURCE(_ibCircleRasterize);
    _shader = nullptr;
}

Float4 GetGridSliceParameters(float fogStart, float fogEnd, int32 gridSizeZ)
{
    float sliceToUV = 1.0f / (float)gridSizeZ;
#if VOLUMETRIC_FOG_GRID_Z_LINEAR
    float sliceToDepth = (fogEnd - fogStart) / (float)gridSizeZ;
    float sliceToDepthInv = 1.0f / sliceToDepth;
    return Float4(sliceToDepth, 1.0f / sliceToDepth, -fogStart * sliceToDepthInv, sliceToUV);
#else
    // Use logarithmic distribution for Z slices to have more resolution for close distances and less for far ones (less aliasing near
    // camera)
    const float distribution = 220.0f; // Manually adjusted to give a good distribution across the range
    fogStart += UNITS_TO_METERS(10);   // Bias start a bit for some more quality
    float y = (fogEnd - fogStart * Math::Exp2((float)(gridSizeZ - 1) / distribution)) / (fogEnd - fogStart);
    float x = (1.0f - y) / fogStart;
    return Float4(x, y, distribution, sliceToUV);
#endif
}

float GetDepthFromSlice(float slice, const Float4& gridSliceParameters)
{
#if VOLUMETRIC_FOG_GRID_Z_LINEAR
    return (slice - gridSliceParameters.Z) * gridSliceParameters.X;
#else
    return (Math::Exp2(slice / gridSliceParameters.Z) - gridSliceParameters.Y) / gridSliceParameters.X;
#endif
}

float GetSliceFromDepth(float sceneDepth, const Float4& gridSliceParameters)
{
#if VOLUMETRIC_FOG_GRID_Z_LINEAR
    return sceneDepth * gridSliceParameters.Y + gridSliceParameters.Z;
#else
    return Math::Log2(sceneDepth * gridSliceParameters.X + gridSliceParameters.Y) * gridSliceParameters.Z;
#endif
}

struct alignas(Float4) RasterizeSphere
{
    Float3 Center;
    float Radius;
    Float3 ViewSpaceCenter;
    uint16 VolumeZBoundsMin;
    uint16 VolumeZBoundsMax;
};

bool VolumetricFogRenderer::Init(FrameCache& cache, RenderContext& renderContext, GPUContext* context, const MaterialVolumeRenderer* materials)
{
    const auto& fog = renderContext.List->Fog;
    float fogStart = Math::Max(renderContext.View.Near, fog.ExponentialHeightFogData.StartDistance);
    float fogEnd = Math::Min(fog.VolumetricFog.Distance, renderContext.View.Far);
    const bool localOnly = materials && materials->HasVolumes() && !materials->HasWorldVolume() && !fog.Renderer && renderContext.List->VolumetricFogParticles.Count() == 0;
    if (localOnly)
    {
        float nearest = fogEnd;
        for (const auto& volume : materials->GetDefinitions()) nearest = Math::Min(nearest, volume.DepthBounds.X);
        // Vacuum before a local volume requires neither lighting voxels nor
        // integration samples. Preserve the same depth precision as it recedes.
        fogStart = Math::Max(fogStart, nearest);
        fogEnd = Math::Min(fogEnd, materials->Distance);
    }
    const float minimumRange = localOnly ? 0.001f : METERS_TO_UNITS(1);
    if (!renderContext.List->Setup.UseVolumetricFog || !_isSupported || !fog.VolumetricFog.UseVolumetricFog() ||
        fogStart + minimumRange >= fogEnd || checkIfSkipPass())
    {
        RenderTargetPool::Release(renderContext.Buffers->VolumetricFog, 3);
        renderContext.Buffers->VolumetricFog = nullptr;
        RenderTargetPool::Release(renderContext.Buffers->VolumetricFogHistory, 3);
        renderContext.Buffers->VolumetricFogHistory = nullptr;
        renderContext.Buffers->LastFrameVolumetricFog = 0;
        return true;
    }
    auto& options = fog.VolumetricFog;

    // Setup configuration
    cache.FogJitter = renderContext.Task && renderContext.List->Setup.UseTemporalAAJitter;
    cache.HistoryWeight = 0.92f;
    // Dynamic mesh particles are evaluated deterministically from the current
    // transforms. Old extinction/material history would smear moving overlaps.
    if (materials)
        for (const auto& volume : materials->GetDefinitions())
            if (volume.HasParticleUnion)
            {
                cache.HistoryWeight = 0;
                cache.FogJitter = false;
                break;
            }

    if (ArrayShadows)
    {
        auto& history = *renderContext.Buffers->GetCustomBuffer<FogHistoryState>(TEXT("V2.FogHistory"));
        if (!history.Valid || history.Renderer != fog.Renderer || !SameFogOptions(history.Options, options) ||
            !SameProjectionShape(history.Projection, renderContext.View.Projection) || history.Near != renderContext.View.Near ||
            history.Far != renderContext.View.Far || history.Start != fogStart)
            cache.HistoryWeight = 0;
        history.Options = options;
        history.Projection = renderContext.View.Projection;
        history.Renderer = fog.Renderer;
        history.Near = renderContext.View.Near;
        history.Far = renderContext.View.Far;
        history.Start = fogStart;
        history.Valid = true;
    }
    cache.InverseSquaredLightDistanceBiasScale = 1.0f;
    switch (Graphics::VolumetricFogQuality)
    {
    case Quality::Low:
        cache.GridPixelSize = 24;
        cache.GridSizeZ = 50;
        cache.MissedHistorySamplesCount = 1;
        break;
    case Quality::Medium:
        cache.GridPixelSize = 20;
        cache.GridSizeZ = 54;
        cache.MissedHistorySamplesCount = 2;
        break;
    case Quality::High:
        cache.GridPixelSize = 16;
        cache.GridSizeZ = 64;
        cache.MissedHistorySamplesCount = 4;
        break;
    case Quality::Ultra:
        cache.GridPixelSize = 10;
        cache.GridSizeZ = 128;
        cache.MissedHistorySamplesCount = 8;
        break;
    }
    bool particleVolumes = false;
    if (localOnly)
        for (const auto& volume : materials->GetDefinitions()) particleVolumes |= volume.HasParticleUnion;
    if (particleVolumes)
    {
        const int32 quality = Math::Clamp((int32)Graphics::ParticleVolumeQuality, 0, 3);
        const int32 pixels[] = {16, 12, 8, 4};
        const int32 slices[] = {32, 48, 64, 96};
        cache.GridPixelSize = pixels[quality];
        cache.GridSizeZ = slices[quality];
        auto& grid = *renderContext.Buffers->GetCustomBuffer<FogGridState>(TEXT("V2.FogGrid"));
        const float required = Math::Max((fogEnd - fogStart) / (cache.GridSizeZ - 3), .0001f);
        const float requestedCell = Math::Pow(2.0f, Math::Ceil(Math::Log2(required) * 4.0f) * .25f);
        if (grid.ParticleDepthCell <= 0 || grid.ParticleQuality != quality || grid.ParticleDepthFrame + 120 < Engine::FrameCount ||
            (fogEnd - fogStart) / 123 > grid.ParticleDepthCell)
        {
            grid.ParticleDepthCell = requestedCell;
            grid.ParticleDepthShrinkFrames = 0;
        }
        else if (requestedCell <= grid.ParticleDepthCell * .5f)
        {
            if (grid.ParticleDepthFrame != Engine::FrameCount && ++grid.ParticleDepthShrinkFrames >= 90)
            {
                grid.ParticleDepthCell *= .5f;
                grid.ParticleDepthShrinkFrames = 0;
            }
        }
        else grid.ParticleDepthShrinkFrames = 0;
        grid.ParticleDepthFrame = Engine::FrameCount;
        grid.ParticleQuality = quality;
        const float step = grid.ParticleDepthCell;
        const float offset = renderContext.View.View.M43 - (float)Vector3::Dot(renderContext.View.Origin, Vector3(renderContext.View.Direction));
        const float start = Math::Floor((fogStart - offset) / step) * step + offset;
        const int32 count = Math::CeilToInt((fogEnd - start) / step) + 1;
        const float end = start + count * step;
        // Preserve the actual camera clipping interval when a volume touches it.
        if (start >= renderContext.View.Near && end <= renderContext.View.Far && count <= 128)
        {
            fogStart = start;
            fogEnd = end;
            cache.GridSizeZ = count;
        }
    }
    auto& fogData = renderContext.Buffers->VolumetricFogData;
    fogData.MaxDistance = fogEnd;

    // Reduce Z resolution when fog range is smaller than reference
    float referenceRangeScaleZ = METERS_TO_UNITS(60);
    float fogRange = fogData.MaxDistance - fogStart;
    if (!particleVolumes)
        cache.GridSizeZ = Math::CeilToInt(Math::Clamp(fogRange / referenceRangeScaleZ, 0.3f, 1.5f) * cache.GridSizeZ);

    // Calculate volumetric fog size
    const int32 width = renderContext.Buffers->GetWidth();
    const int32 height = renderContext.Buffers->GetHeight();
    constexpr int32 resolutionLimit = 1920; // Limit resolution to 1080p to save on perf for players on 2k/4k displays (incl. consoles)
    if (resolutionLimit > 0)
    {
        const int32 limitX = resolutionLimit; // Controls screen width limit, height depends on the aspect ratio
        const int32 limitY = Math::CeilToInt((float)limitX * (float)height / (float)width);
        if (width > limitX || height > limitY)
        {
            const float scaleX = (float)Math::Max(width, limitX) / limitX;
            const float scaleY = (float)Math::Max(height, limitY) / limitY;
            cache.GridPixelSize = Math::CeilToInt(cache.GridPixelSize * Math::Max(scaleX, scaleY));
        }
    }
    cache.Data.ViewUV = Float4(1, 1, 0, 0);
    cache.GridSize = Float3((float)Math::DivideAndRoundUp(width, cache.GridPixelSize),
                            (float)Math::DivideAndRoundUp(height, cache.GridPixelSize), (float)cache.GridSizeZ);
    if (particleVolumes)
    {
        // Crop whole cells from a fixed screen lattice. Fitting the spacing to
        // each new bounds rectangle otherwise makes the silhouette shimmer.
        const int32 minimumCells[] = {32, 48, 64, 96};
        const int32 detail = minimumCells[Math::Clamp((int32)Graphics::ParticleVolumeQuality, 0, 3)];
        const int32 canvasX = Math::DivideAndRoundUp(Math::Max(detail, Math::DivideAndRoundUp(width, cache.GridPixelSize)), 4) * 4;
        const int32 canvasY = Math::DivideAndRoundUp(Math::Max(detail, Math::DivideAndRoundUp(height, cache.GridPixelSize)), 4) * 4;
        Float2 minimum(1.0f), maximum(0.0f);
        bool fullView = false;
        for (const auto& volume : materials->GetDefinitions())
        {
            Float3 corners[8]; volume.Bounds.GetCorners(corners);
            for (const auto& corner : corners)
            {
                const auto clip = Float4::Transform(Float4(corner, 1), renderContext.View.ViewProjection());
                if (clip.W <= .00001f) { fullView = true; break; }
                const Float2 uv(clip.X / clip.W * .5f + .5f, .5f - clip.Y / clip.W * .5f);
                minimum = Float2::Min(minimum, uv);
                maximum = Float2::Max(maximum, uv);
            }
            if (fullView) break;
        }
        if (fullView) { minimum = Float2::Zero; maximum = Float2::One; }
        int32 firstX = Math::Clamp(Math::FloorToInt((minimum.X * canvasX - 2) / 4) * 4, 0, canvasX - 4);
        int32 firstY = Math::Clamp(Math::FloorToInt((minimum.Y * canvasY - 2) / 4) * 4, 0, canvasY - 4);
        int32 lastX = Math::Clamp(Math::CeilToInt((maximum.X * canvasX + 2) / 4) * 4, firstX + 4, canvasX);
        int32 lastY = Math::Clamp(Math::CeilToInt((maximum.Y * canvasY + 2) / 4) * 4, firstY + 4, canvasY);
        cache.GridSize.X = (float)(lastX - firstX);
        cache.GridSize.Y = (float)(lastY - firstY);
        cache.Data.ViewUV = Float4((float)(lastX-firstX)/canvasX, (float)(lastY-firstY)/canvasY, (float)firstX/canvasX, (float)firstY/canvasY);
    }
    else if (localOnly)
    {
        // A small distant medium must not disappear into a single full-view
        // lighting texel. Spend the grid on its projected occupied rectangle.
        Float2 minimum(1.0f), maximum(0.0f);
        bool fullView = false;
        for (const auto& volume : materials->GetDefinitions())
        {
            Float3 corners[8]; volume.Bounds.GetCorners(corners);
            for (const auto& corner : corners)
            {
                const auto clip = Float4::Transform(Float4(corner, 1), renderContext.View.ViewProjection());
                if (clip.W <= 0.00001f) { fullView = true; break; }
                const Float2 uv(clip.X / clip.W * 0.5f + 0.5f, 0.5f - clip.Y / clip.W * 0.5f);
                minimum = Float2::Min(minimum, uv); maximum = Float2::Max(maximum, uv);
            }
            if (fullView) break;
        }
        if (!fullView)
        {
            minimum = Float2::Clamp(minimum, Float2::Zero, Float2::One) * Float2((float)width, (float)height);
            maximum = Float2::Clamp(maximum, Float2::Zero, Float2::One) * Float2((float)width, (float)height);
            const float minimumCells[] = {16, 24, 32, 48};
            const float detail = minimumCells[Math::Clamp((int32)Graphics::VolumetricFogQuality, 0, 3)];
            const Float2 extent = maximum - minimum;
            const Float2 padding(2 * Math::Max(1.0f, Math::Min((float)cache.GridPixelSize, extent.X / detail)),
                                 2 * Math::Max(1.0f, Math::Min((float)cache.GridPixelSize, extent.Y / detail)));
            minimum.X = Math::Clamp(Math::Floor(minimum.X - padding.X), 0.0f, (float)width);
            minimum.Y = Math::Clamp(Math::Floor(minimum.Y - padding.Y), 0.0f, (float)height);
            maximum.X = Math::Clamp(Math::Ceil(maximum.X + padding.X), minimum.X + 1, (float)width);
            maximum.Y = Math::Clamp(Math::Ceil(maximum.Y + padding.Y), minimum.Y + 1, (float)height);
            const Float2 pixels = maximum - minimum;
            cache.Data.ViewUV = Float4(pixels.X / width, pixels.Y / height, minimum.X / width, minimum.Y / height);
            cache.GridSize.X = (float)Math::DivideAndRoundUp((int32)Math::Ceil(Math::Max(pixels.X / cache.GridPixelSize, Math::Min(detail, pixels.X))), 4) * 4;
            cache.GridSize.Y = (float)Math::DivideAndRoundUp((int32)Math::Ceil(Math::Max(pixels.Y / cache.GridPixelSize, Math::Min(detail, pixels.Y))), 4) * 4;
        }
    }
    if (!renderContext.Buffers->VolumetricFogHistory || renderContext.Buffers->VolumetricFogHistory->Size3() != cache.GridSize ||
        !renderContext.Task || renderContext.Task->IsCameraCut || renderContext.View.IsOriginTeleport() ||
        (renderContext.Buffers->VolumetricFog && renderContext.Buffers->VolumetricFog->Size3() != cache.GridSize) ||
        Engine::FrameCount - renderContext.Buffers->LastFrameVolumetricFog > 4)
    {
        // Don't blend with history on camera cuts or teleport or resizes
        cache.HistoryWeight = 0.0f;
    }

    // Init data (partial, without directional light or sky light data);
    GBufferPass::SetInputs(renderContext.View, cache.Data.GBuffer);
    cache.Data.GlobalAlbedo = options.Albedo.ToFloat3() * options.Albedo.A;
    cache.Data.GlobalExtinctionScale = options.ExtinctionScale;
    cache.Data.GlobalEmissive = options.Emissive.ToFloat3() * options.Emissive.A;
    cache.Data.GridSize = cache.GridSize;
    cache.Data.GridSizeIntX = (uint32)cache.GridSize.X;
    cache.Data.GridSizeIntY = (uint32)cache.GridSize.Y;
    cache.Data.GridSizeIntZ = (uint32)cache.GridSize.Z;
    cache.Data.HistoryWeight = cache.HistoryWeight;
    cache.Data.Orthographic = renderContext.View.IsOrthographicProjection() ? 1.0f : 0.0f;
    cache.Data.FogParameters = options.FogParameters;
    cache.Data.GridSliceParameters = GetGridSliceParameters(fogStart, fogEnd, cache.GridSizeZ);
    // Reprojection below uses the current grid mapping. A cropped/resized local
    // volume cannot reuse a differently mapped history texture, even when its
    // dimensions happen to match: doing so stretches old density over the AABB.
    const auto* previousGrid = renderContext.Buffers->GetCustomBuffer<FogGridState>(TEXT("V2.FogGrid"), false);
    if (!previousGrid || previousGrid->ViewUV != cache.Data.ViewUV || previousGrid->SliceParameters != cache.Data.GridSliceParameters)
        cache.HistoryWeight = cache.Data.HistoryWeight = 0;

    /*static bool log = true;
    if (log)
    {
        log = false;
        LOG(Info, "Fog range: {} - {}", fogStart, fogData.MaxDistance);
        for (int slice = 0; slice < cache.GridSizeZ; slice++)
        {
            float depth = GetDepthFromSlice((float)slice, cache.Data.GridSliceParameters);
            LOG(Info, "Slice {} -> {}", slice, depth);
            ASSERT((int32)GetSliceFromDepth(depth, cache.Data.GridSliceParameters) == slice);
        }
    }*/
    cache.Data.InverseSquaredLightDistanceBiasScale = cache.InverseSquaredLightDistanceBiasScale;
    cache.Data.PhaseG = options.ScatteringDistribution;
    cache.Data.FogScatteringSettings = Float4(ArrayShadows && options.FogParameters.X > 0 ? Math::Saturate(options.ScatteringIntensity) : 0, Math::Clamp(options.ScatteringDistance, 1.0f, 10000.0f), 0, 0);
    cache.Data.VolumetricFogRange = Float2(fogStart, fogEnd);
    cache.Data.MissedHistorySamplesCount =
        Math::Clamp(cache.MissedHistorySamplesCount, 1, (int32)ARRAY_COUNT(cache.Data.FrameJitterOffsets));
    Matrix::Transpose(renderContext.View.PrevViewProjection, cache.Data.PrevWorldToClip);
    cache.Data.SkyLight.VolumetricScatteringIntensity = 0;

    // Fill frame jitter history
    const Float4 defaultOffset(0.5f, 0.5f, 0.5f, 0.0f);
    for (int32 i = 0; i < ARRAY_COUNT(cache.Data.FrameJitterOffsets); i++)
        cache.Data.FrameJitterOffsets[i] = defaultOffset;
    cache.SphereRasterizeRadiusBias = 0.0f;
    if (ArrayShadows)
    {
        // Fixed sub-cell samples keep current direct lighting stable, without retaining old light positions.
        for (int32 i = 0; i < cache.MissedHistorySamplesCount; i++)
            cache.Data.FrameJitterOffsets[i] = Float4(RenderTools::TemporalHalton(i + 1, 2), RenderTools::TemporalHalton(i + 1, 3),
                                                      RenderTools::TemporalHalton(i + 1, 5), 0);
        cache.SphereRasterizeRadiusBias = fogRange / cache.GridSize.Z * 0.25f;
    }
    else if (cache.FogJitter)
    {
        for (int32 i = 0; i < cache.MissedHistorySamplesCount; i++)
        {
            const uint64 frameNumber = renderContext.Task->LastUsedFrame - i;
            cache.Data.FrameJitterOffsets[i] =
                Float4(RenderTools::TemporalHalton(frameNumber & 1023, 2), RenderTools::TemporalHalton(frameNumber & 1023, 3),
                       RenderTools::TemporalHalton(frameNumber & 1023, 5), 0);
        }

        // Add bias to radius when using jittering to avoid pixelization on the circle borders (cell offset is randomized)
        float worldUnitsPerDepthCell = fogRange / cache.GridSize.Z;
        // TODO: include XY size too?
        cache.SphereRasterizeRadiusBias = worldUnitsPerDepthCell * 0.25f;
    }

    // Set constant buffer data
    auto cb0 = _shader->GPU->GetCB(0);
    context->UpdateCB(cb0, &cache.Data);

    // Clear local lights scattering table if was used and will be probably reused later
    if (renderContext.Buffers->LocalShadowedLightScattering)
    {
        if (Float3::NearEqual(renderContext.Buffers->LocalShadowedLightScattering->Size3(), cache.GridSize))
        {
            context->Clear(renderContext.Buffers->LocalShadowedLightScattering->ViewVolume(), Color::Transparent);
        }
        else
        {
            RenderTargetPool::Release(renderContext.Buffers->LocalShadowedLightScattering, 3);
            renderContext.Buffers->LocalShadowedLightScattering = nullptr;
        }
    }

    // Render fog this frame
    renderContext.Buffers->LastFrameVolumetricFog = Engine::FrameCount;
    return false;
}

bool VolumetricFogRenderer::InitSphereRasterize(FrameCache& cache, RasterizeSphere& sphere, RenderView& view, const Float3& center,
                                                float radius)
{
    ASSERT_LOW_LAYER(!center.IsNanOrInfinity() && !isnan(radius) && !isinf(radius));
    sphere.Center = center;
    sphere.Radius = radius + cache.SphereRasterizeRadiusBias;

    // Calculate sphere volume bounds in camera frustum depth range (min and max)
    sphere.ViewSpaceCenter = Float3::Transform(center, view.View);
    if (sphere.ViewSpaceCenter.Z + sphere.Radius < cache.Data.VolumetricFogRange.X ||
        sphere.ViewSpaceCenter.Z - sphere.Radius > cache.Data.VolumetricFogRange.Y)
        return true;
    const float furthestSliceIndex = GetSliceFromDepth(sphere.ViewSpaceCenter.Z + sphere.Radius, cache.Data.GridSliceParameters);
    const float closestSliceIndex = GetSliceFromDepth(sphere.ViewSpaceCenter.Z - sphere.Radius, cache.Data.GridSliceParameters);
    sphere.VolumeZBoundsMin = (uint16)Math::Clamp(closestSliceIndex, 0.0f, cache.GridSize.Z - 1.0f);
    sphere.VolumeZBoundsMax = (uint16)Math::Clamp(furthestSliceIndex, 0.0f, cache.GridSize.Z - 1.0f);

    // Cull
    if ((view.Position - sphere.Center).LengthSquared() >= Math::Square(cache.Data.VolumetricFogRange.Y + sphere.Radius) ||
        sphere.VolumeZBoundsMin > sphere.VolumeZBoundsMax)
    {
        return true;
    }

    return false;
}

GPUTextureView* VolumetricFogRenderer::GetLocalShadowedLightScattering(FrameCache& cache, RenderContext& renderContext,
                                                                       GPUContext* context) const
{
    if (renderContext.Buffers->LocalShadowedLightScattering == nullptr)
    {
        ASSERT(renderContext.Buffers->LastFrameVolumetricFog == Engine::FrameCount);
        const GPUTextureDescription volumeDescRGB = GPUTextureDescription::New3D(
            cache.GridSize, PixelFormat::R11G11B10_Float,
            GPUTextureFlags::RenderTarget | GPUTextureFlags::ShaderResource | GPUTextureFlags::UnorderedAccess);
        const auto texture = RenderTargetPool::Get(volumeDescRGB);
        RENDER_TARGET_POOL_SET_NAME(texture, "VolumetricFog.LocalShadowedLightScattering");
        renderContext.Buffers->LocalShadowedLightScattering = texture;
        context->Clear(texture->ViewVolume(), Color::Transparent);
    }

    return renderContext.Buffers->LocalShadowedLightScattering->ViewVolume();
}

template <typename T>
void VolumetricFogRenderer::RenderRadialLight(FrameCache& cache, RenderContext& renderContext, GPUContext* context, T& light,
                                              PerLight& perLight, GPUConstantBuffer* cb2)
{
    RasterizeSphere sphere;
    if (InitSphereRasterize(cache, sphere, renderContext.View, light.Position, light.Radius + cache.Data.FogScatteringSettings.X * cache.Data.FogScatteringSettings.Y))
        return;

    // Setup data
    perLight.SliceToDepth.X = cache.Data.GridSize.Z;
    perLight.SliceToDepth.Y = cache.Data.VolumetricFogRange.Y;
    perLight.MinZ = sphere.VolumeZBoundsMin;
    perLight.LocalLightScatteringIntensity = light.VolumetricScatteringIntensity;
    perLight.ViewSpaceBoundingSphere = Float4(sphere.ViewSpaceCenter, sphere.Radius);
    Matrix::Transpose(renderContext.View.Projection, perLight.ViewToVolumeClip);
    bool withShadow = light.CastVolumetricShadow && light.HasShadow;
    light.SetShaderData(perLight.LocalLight, withShadow);
    perLight.EmissionRight=Float4(light.EmissionRight,light.EmissionTexture?1.f:0.f);
    perLight.EmissionUp=Float4(light.EmissionUp,light.IESTexture?1.f:0.f);
    context->BindSR(15,light.IESTexture);
    context->BindSR(16,light.EmissionTexture);
    if (renderContext.WorldScene)
    {
        withShadow = false;
        const auto* shadows = renderContext.WorldScene->GetShadows();
        if (shadows && light.CastVolumetricShadow)
        {
            perLight.LocalLight.Dummy0 = shadows->VolumeShadows->GetStrength(light.ID);
            const auto* address = shadows->LightAddresses.TryGet(light.ID);
            const auto* atlas = shadows->LightAtlases.TryGet(light.ID);
            if (address && atlas && *atlas)
            {
                perLight.LocalLight.ShadowsBufferAddress = *address;
                context->BindSR(0, (*atlas)->ViewArray());
                withShadow = true;
            }
        }
    }

    // Upload data
    context->UpdateCB(cb2, &perLight);
    context->BindCB(2, cb2);

    // Ensure to have valid buffers created
    if (_vbCircleRasterize == nullptr || _ibCircleRasterize == nullptr)
        InitCircleBuffer();

    // Call rendering to the volume
    const int32 psIndex = (withShadow ? 1 : 0) + (ArrayShadows ? 2 : 0);
    context->SetState(_psInjectLight.Get(psIndex));
    const int32 instanceCount = sphere.VolumeZBoundsMax - sphere.VolumeZBoundsMin + 1;
    const int32 indexCount = _ibCircleRasterize->GetElementsCount();
    context->BindVB(ToSpan(&_vbCircleRasterize, 1));
    context->BindIB(_ibCircleRasterize);
    if (renderContext.LightVisibility && renderContext.LightVisibility->IsKnownOccluded(light.ID)) return;
    context->SetDrawPredicate(renderContext.LightVisibility ? renderContext.LightVisibility->GetQuery(light.ID) : 0);
    context->DrawIndexedInstanced(indexCount, instanceCount, 0);
    context->SetDrawPredicate(0);
}

void VolumetricFogRenderer::Render(RenderContext& renderContext, MaterialVolumeRenderer* materials, float sdfTraceDistance)
{
    // A repeated execution in one frame must publish the cached result, rather than use an uninitialized FrameCache.
    if (renderContext.Buffers->LastFrameVolumetricFog == Engine::FrameCount && renderContext.Buffers->VolumetricFog)
    {
        auto* volume = renderContext.Buffers->VolumetricFog;
        auto& fog = renderContext.List->Fog;
        fog.VolumetricFogTexture = volume->ViewVolume();
        const auto* rgbGrid = renderContext.Buffers->FindCustomBuffer<FogGridState>(TEXT("V2.FogGrid"),false);
        fog.VolumetricTransmissionTexture = rgbGrid && rgbGrid->Transmission ? rgbGrid->Transmission->ViewVolume() : nullptr;
        const auto* grid = renderContext.Buffers->FindCustomBuffer<FogGridState>(TEXT("V2.FogGrid"), false);
        fog.VolumetricFogData.GridSliceParameters = grid && grid->Frame == Engine::FrameCount ? grid->SliceParameters : GetGridSliceParameters(
            Math::Max(renderContext.View.Near, fog.ExponentialHeightFogData.StartDistance), fog.VolumetricFog.Distance, volume->Depth());
        fog.VolumetricFogData.ViewUV = grid && grid->Frame == Engine::FrameCount ? grid->ViewUV : Float4(1, 1, 0, 0);
        return;
    }
    LightEmissionRenderer::Prepare(*renderContext.List);
    auto context = GPUDevice::Instance->GetMainContext();
    FrameCache cache;
    if (Init(cache, renderContext, context, materials))
        return;
    if (materials && (materials->HasVolumes() || materials->HadVolumes))
    {
        // Material parameters and transforms can change independently of fog.
        // Current-frame density/emission must never leave stale volume history.
        cache.HistoryWeight = cache.Data.HistoryWeight = 0;
    }
    PROFILE_GPU_CPU("Volumetrics");

    // TODO: test exponential depth distribution (should give better quality near the camera)
    // TODO: use tiled light culling and render shadowed/unshadowed lights in single pass

    // Try to get shadows atlas
    GPUTexture* shadowMap = nullptr;
    GPUBufferView* shadowsBuffer = nullptr;
    const auto* v2Shadows = renderContext.WorldScene ? renderContext.WorldScene->GetShadows() : nullptr;
    if (v2Shadows)
        shadowsBuffer = v2Shadows->Projections.GetBuffer()->View();
    else if (!renderContext.WorldScene)
        ShadowsPass::GetShadowAtlas(renderContext.Buffers, shadowMap, shadowsBuffer);

    const auto* volumeShadows = v2Shadows ? v2Shadows->VolumeShadows : nullptr;
    const auto bindVolumeShadows = [&]()
    {
        context->BindSR(11, volumeShadows && volumeShadows->Count ? volumeShadows->Atlas->ViewVolume() : nullptr);
        context->BindSR(12, volumeShadows && volumeShadows->Count ? volumeShadows->Descriptors.GetBuffer()->View() : nullptr);
    };
    // Init directional light data
    Platform::MemoryClear(&cache.Data.DirectionalLight, sizeof(cache.Data.DirectionalLight));
    if (renderContext.List->DirectionalLights.HasItems())
    {
        const int32 dirLightIndex = (int32)renderContext.List->DirectionalLights.Count() - 1;
        const auto& dirLight = renderContext.List->DirectionalLights[dirLightIndex];
        const float brightness = dirLight.VolumetricScatteringIntensity;
        if (brightness > ZeroTolerance)
        {
            const bool useShadow = shadowMap && dirLight.CastVolumetricShadow && dirLight.HasShadow;
            dirLight.SetShaderData(cache.Data.DirectionalLight, useShadow);
            if (v2Shadows && dirLight.CastVolumetricShadow)
            {
                cache.Data.DirectionalLight.Dummy0 = v2Shadows->VolumeShadows->GetStrength(dirLight.ID);
                const auto* address = v2Shadows->LightAddresses.TryGet(dirLight.ID);
                const auto* atlas = v2Shadows->LightAtlases.TryGet(dirLight.ID);
                if (address && atlas && *atlas)
                {
                    cache.Data.DirectionalLight.ShadowsBufferAddress = *address;
                    shadowMap = *atlas;
                }
            }
            cache.Data.DirectionalLight.Color *= brightness;
        }
    }

    // Init GI data
    bool useDDGI = false;
    DynamicDiffuseGlobalIlluminationPass::BindingData bindingDataDDGI;
    if (EnumHasAnyFlags(renderContext.View.Flags, ViewFlags::GI))
    {
        switch (renderContext.List->Settings.GlobalIllumination.Mode)
        {
        case GlobalIlluminationMode::DDGI:
            if ((renderContext.WorldScene ? renderContext.WorldScene->GetGI(bindingDataDDGI)
                                          : !DDGIRenderer::Get(renderContext.Buffers, bindingDataDDGI)))
            {
                cache.Data.DDGI = bindingDataDDGI.Constants;
                useDDGI = true;
            }
            break;
        }
    }

    // Init sky light data
    GPUTextureView* skyLightImage = nullptr;
    Platform::MemoryClear(&cache.Data.SkyLight, sizeof(cache.Data.SkyLight));
    if (renderContext.List->SkyLights.HasItems() && !useDDGI)
    {
        const auto& skyLight = renderContext.List->SkyLights.Last();
        if (skyLight.VolumetricScatteringIntensity > ZeroTolerance)
        {
            cache.Data.SkyLight.MultiplyColor = skyLight.Color;
            cache.Data.SkyLight.AdditiveColor = skyLight.AdditiveColor;
            cache.Data.SkyLight.VolumetricScatteringIntensity = skyLight.VolumetricScatteringIntensity;
            skyLightImage = skyLight.CubemapImageView;
        }
    }

    GlobalSDFRenderer::BindingData sdf = {};
    if (sdfTraceDistance > 0 && renderContext.WorldScene && renderContext.WorldScene->GetSDF(sdf) && sdf.Texture && sdf.TextureMip)
    {
        cache.Data.SDF = sdf.Constants;
        cache.Data.SDFTracing = Float4(Math::Clamp(sdfTraceDistance, 1.0f, 1000000.0f), 0, 0, 0);
    }
    else
    {
        cache.Data.SDF = {};
        cache.Data.SDFTracing = Float4::Zero;
    }

    // Set constant buffer data
    auto cb0 = _shader->GPU->GetCB(0);
    context->UpdateCB(cb0, &cache.Data);
    context->BindCB(0, cb0);

    // Allocate buffers
    const GPUTextureDescription volumeDesc =
        GPUTextureDescription::New3D(cache.GridSize, PixelFormat::R16G16B16A16_Float,
                                     GPUTextureFlags::RenderTarget | GPUTextureFlags::ShaderResource | GPUTextureFlags::UnorderedAccess);
    const GPUTextureDescription volumeDescRGB =
        GPUTextureDescription::New3D(cache.GridSize, PixelFormat::R11G11B10_Float,
                                     GPUTextureFlags::RenderTarget | GPUTextureFlags::ShaderResource | GPUTextureFlags::UnorderedAccess);
    auto vBufferA = RenderTargetPool::Get(volumeDesc);
    RENDER_TARGET_POOL_SET_NAME(vBufferA, "VolumetricFog.VBufferA");
    // SDF marching injects non-negative material coefficients, so emission
    // uses the compact unsigned RGB format.
    auto vBufferB = RenderTargetPool::Get(volumeDescRGB);
    auto chromatic = RenderTargetPool::Get(volumeDesc);
    context->Clear(chromatic->ViewVolume(),Color::Transparent);
    RENDER_TARGET_POOL_SET_NAME(vBufferB, "VolumetricFog.VBufferB");
    const auto lightScattering = RenderTargetPool::Get(volumeDesc);
    RENDER_TARGET_POOL_SET_NAME(lightScattering, "VolumetricFog.LightScattering");
    auto* indirectHistory = ArrayShadows ? RenderTargetPool::Get(volumeDesc) : nullptr;
    if (indirectHistory)
    {
        RENDER_TARGET_POOL_SET_NAME(indirectHistory, "VolumetricFog.IndirectHistory");
    }

    int32 groupCountX = Math::DivideAndRoundUp((int32)cache.GridSize.X, VolumetricFogGridInjectionGroupSize);
    int32 groupCountY = Math::DivideAndRoundUp((int32)cache.GridSize.Y, VolumetricFogGridInjectionGroupSize);
    int32 groupCountZ = Math::DivideAndRoundUp((int32)cache.GridSize.Z, VolumetricFogGridInjectionGroupSize);

    // Initialize fog volume properties
    {
        PROFILE_GPU("Initialize");
        context->ResetRenderTarget();
        context->BindUA(0, vBufferA->ViewVolume());
        context->BindUA(1, vBufferB->ViewVolume());
        context->Dispatch(_csInitialize, groupCountX, groupCountY, groupCountZ);
        context->ResetUA();
    }

    // Render local fog particles
    if (renderContext.List->VolumetricFogParticles.Count() != 0)
    {
        PROFILE_GPU_CPU_NAMED("Local Fog");

        // Bind the output
        GPUTextureView* rt[] = {vBufferA->ViewVolume(), vBufferB->ViewVolume()};
        context->SetRenderTarget(nullptr, Span<GPUTextureView*>(rt, 2));
        context->SetViewportAndScissors((float)volumeDesc.Width, (float)volumeDesc.Height);

        // Ensure to have valid buffers created
        if (_vbCircleRasterize == nullptr || _ibCircleRasterize == nullptr)
            InitCircleBuffer();

        MaterialBase::BindParameters bindParams(context, renderContext);
        CustomData customData;
        customData.Shader = _shader->GPU;
        customData.GridSize = cache.GridSize;
        customData.VolumetricFogMaxDistance = cache.Data.VolumetricFogRange.Y;
        customData.GridSliceParameters = cache.Data.GridSliceParameters;
        bindParams.CustomData = &customData;
        bindParams.BindViewData();
        bindParams.DrawCall = renderContext.List->VolumetricFogParticles.begin();
        bindParams.BindDrawData();

        for (auto& drawCall : renderContext.List->VolumetricFogParticles)
        {
            RasterizeSphere sphere;
            if (InitSphereRasterize(cache, sphere, renderContext.View, drawCall.Particle.VolumetricFog.Position,
                                    drawCall.Particle.VolumetricFog.Radius))
                continue;

            // Setup material shader data
            customData.ParticleIndex = drawCall.Particle.VolumetricFog.ParticleIndex;
            bindParams.DrawCall = &drawCall;
            drawCall.Material->Bind(bindParams);

            // Setup volumetric shader data
            PerLight perLight;
            auto cb2 = _shader->GPU->GetCB(2);
            perLight.SliceToDepth.X = cache.Data.GridSize.Z;
            perLight.SliceToDepth.Y = cache.Data.VolumetricFogRange.Y;
            perLight.MinZ = sphere.VolumeZBoundsMin;
            perLight.ViewSpaceBoundingSphere = Float4(sphere.ViewSpaceCenter, sphere.Radius);
            Matrix::Transpose(renderContext.View.Projection, perLight.ViewToVolumeClip);

            // Upload data
            context->UpdateCB(cb2, &perLight);
            context->BindCB(2, cb2);

            // Call rendering to the volume
            const int32 instanceCount = sphere.VolumeZBoundsMax - sphere.VolumeZBoundsMin + 1;
            const int32 indexCount = _ibCircleRasterize->GetElementsCount();
            context->BindVB(ToSpan(&_vbCircleRasterize, 1));
            context->BindIB(_ibCircleRasterize);
            context->DrawIndexedInstanced(indexCount, instanceCount, 0);
        }

        context->ResetRenderTarget();
        context->BindCB(0, cb0);
    }

    if (materials)
    {
        materials->Render(renderContext, vBufferA, vBufferB, cache.Data.GridSliceParameters, cache.Data.ViewUV,Graphics::VolumetricRayMarchSamples,chromatic);
        context->BindCB(0, cb0);
    }

    context->BindSR(13,chromatic->ViewVolume());context->BindSR(14,vBufferA->ViewVolume());
    // Render Lights
    GPUTextureView* localShadowedLightScattering = nullptr;
    {
        // Get lights to render
        Array<uint16, InlinedAllocation<64, RendererAllocation>> pointLights;
        Array<uint16, InlinedAllocation<64, RendererAllocation>> spotLights;
        Float3 viewPosition = renderContext.View.Position;
        float distance = cache.Data.VolumetricFogRange.Y;
        for (int32 i = 0; i < renderContext.List->PointLights.Count(); i++)
        {
            const auto& light = renderContext.List->PointLights.Get()[i];
            if (light.VolumetricScatteringIntensity > ZeroTolerance &&
                (viewPosition - light.Position).LengthSquared() < Math::Square(distance + light.Radius + cache.Data.FogScatteringSettings.X * cache.Data.FogScatteringSettings.Y))
                pointLights.Add(i);
        }
        for (int32 i = 0; i < renderContext.List->SpotLights.Count(); i++)
        {
            const auto& light = renderContext.List->SpotLights.Get()[i];
            if (light.VolumetricScatteringIntensity > ZeroTolerance &&
                (viewPosition - light.Position).LengthSquared() < Math::Square(distance + light.Radius + cache.Data.FogScatteringSettings.X * cache.Data.FogScatteringSettings.Y))
                spotLights.Add(i);
        }

        // Skip if no lights to render
        if (pointLights.Count() + spotLights.Count())
        {
            PROFILE_GPU_CPU_NAMED("Lights Injection");

            // Allocate temporary buffer for light scattering injection
            localShadowedLightScattering = GetLocalShadowedLightScattering(cache, renderContext, context);

            // Prepare
            PerLight perLight;
            perLight.SliceToDepth.X = cache.Data.GridSize.Z;
            perLight.SliceToDepth.Y = cache.Data.VolumetricFogRange.Y;
            auto cb2 = _shader->GPU->GetCB(2);

            // Bind the output
            context->SetRenderTarget(localShadowedLightScattering);
            context->SetViewportAndScissors((float)volumeDesc.Width, (float)volumeDesc.Height);

            // V2 binds each light's array atlas in RenderRadialLight. The legacy
            // texture's per-slice view is depth-only and cannot be bound as an SRV.
            if (!ArrayShadows)
                context->BindSR(0, shadowMap);
            context->BindSR(1, shadowsBuffer);
            context->BindSR(9, sdf.Texture ? sdf.Texture->ViewVolume() : nullptr);
            context->BindSR(10, sdf.TextureMip ? sdf.TextureMip->ViewVolume() : nullptr);
            bindVolumeShadows();
            auto* pointLightsIdxPtr = pointLights.Get();
            auto* pointLightsPtr = renderContext.List->PointLights.Get();
            for (int32 i = 0; i < pointLights.Count(); i++)
                RenderRadialLight(cache, renderContext, context, pointLightsPtr[pointLightsIdxPtr[i]], perLight, cb2);
            auto* spotLightsIdxPtr = spotLights.Get();
            auto* spotLightsPtr = renderContext.List->SpotLights.Get();
            for (int32 i = 0; i < spotLights.Count(); i++)
                RenderRadialLight(cache, renderContext, context, spotLightsPtr[spotLightsIdxPtr[i]], perLight, cb2);

            // Cleanup
            context->UnBindCB(2);
            context->ResetRenderTarget();
            context->FlushState();
        }
        else if (renderContext.Buffers->LocalShadowedLightScattering)
        {
            localShadowedLightScattering = renderContext.Buffers->LocalShadowedLightScattering->ViewVolume();
        }
    }

    // Light Scattering
    {
        PROFILE_GPU("Light Scattering");

        const bool temporalHistoryIsValid = renderContext.Buffers->VolumetricFogHistory &&
                                            Float3::NearEqual(renderContext.Buffers->VolumetricFogHistory->Size3(), cache.GridSize);
        const auto lightScatteringHistory = temporalHistoryIsValid ? renderContext.Buffers->VolumetricFogHistory : nullptr;

        context->BindUA(0, lightScattering->ViewVolume());
        if (indirectHistory)
            context->BindUA(1, indirectHistory->ViewVolume());
        context->BindSR(13,chromatic->ViewVolume());context->BindSR(14,vBufferA->ViewVolume());
        context->BindSR(0, vBufferA->ViewVolume());
        context->BindSR(1, vBufferB->ViewVolume());
        context->BindSR(2, lightScatteringHistory ? lightScatteringHistory->ViewVolume() : nullptr);
        context->BindSR(3, localShadowedLightScattering);
        context->BindSR(4, shadowMap ? (ArrayShadows ? shadowMap->ViewArray() : shadowMap->View()) : nullptr);
        context->BindSR(5, shadowsBuffer);
        context->BindSR(9, sdf.Texture ? sdf.Texture->ViewVolume() : nullptr);
        context->BindSR(10, sdf.TextureMip ? sdf.TextureMip->ViewVolume() : nullptr);
        bindVolumeShadows();
        int32 csIndex;
        if (useDDGI)
        {
            context->BindSR(6, bindingDataDDGI.ProbesData);
            context->BindSR(7, bindingDataDDGI.ProbesDistance);
            context->BindSR(8, bindingDataDDGI.ProbesIrradiance);
            csIndex = 1;
        }
        else
        {
            context->BindSR(6, skyLightImage);
            csIndex = 0;
        }
        context->Dispatch(_csLightScattering.Get(csIndex + (ArrayShadows ? 2 : 0)), groupCountX, groupCountY, groupCountZ);

        context->ResetSR();
        context->ResetUA();
    }

    // Release resources
    RenderTargetPool::Release(vBufferA, 3);
    RenderTargetPool::Release(vBufferB, 3);

    // Update the temporal history buffer
    RenderTargetPool::Release(renderContext.Buffers->VolumetricFogHistory, 3);
    renderContext.Buffers->VolumetricFogHistory = ArrayShadows ? indirectHistory : lightScattering;

    // Get buffer for the integrated light scattering (try to reuse the previous frame if it's valid)
    GPUTexture* integratedLightScattering = renderContext.Buffers->VolumetricFog;
    if (integratedLightScattering == nullptr || !Float3::NearEqual(integratedLightScattering->Size3(), cache.GridSize))
    {
        RenderTargetPool::Release(integratedLightScattering, 3);
        integratedLightScattering = RenderTargetPool::Get(volumeDesc);
        RENDER_TARGET_POOL_SET_NAME(integratedLightScattering, "VolumetricFog.Integrated");
        renderContext.Buffers->VolumetricFog = integratedLightScattering;
    }
    renderContext.Buffers->LastFrameVolumetricFog = Engine::FrameCount;

    // Update fog to be used by other passes
    renderContext.List->Fog.VolumetricFogTexture = integratedLightScattering->ViewVolume();
    renderContext.List->Fog.VolumetricFogData.GridSliceParameters = cache.Data.GridSliceParameters;
    auto* gridState = renderContext.Buffers->GetCustomBuffer<FogGridState>(TEXT("V2.FogGrid"), false);
    if(!gridState->Transmission || gridState->Transmission->Size3()!=cache.GridSize)
    {
        RenderTargetPool::Release(gridState->Transmission,3);
        gridState->Transmission=RenderTargetPool::Get(volumeDesc);
    }
    renderContext.List->Fog.VolumetricTransmissionTexture=gridState->Transmission->ViewVolume();
    gridState->SliceParameters = cache.Data.GridSliceParameters;
    gridState->ViewUV = cache.Data.ViewUV;
    gridState->Frame = gridState->LastFrameUsed = Engine::FrameCount;
    renderContext.List->Fog.VolumetricFogData.ViewUV = cache.Data.ViewUV;

    groupCountX = Math::DivideAndRoundUp((int32)cache.GridSize.X, VolumetricFogIntegrationGroupSize);
    groupCountY = Math::DivideAndRoundUp((int32)cache.GridSize.Y, VolumetricFogIntegrationGroupSize);

    // Final Integration
    {
        PROFILE_GPU("Final Integration");
        context->BindUA(0, integratedLightScattering->ViewVolume());
        context->BindSR(0, lightScattering->ViewVolume());
        context->BindSR(1,chromatic->ViewVolume());
        context->BindUA(1,gridState->Transmission->ViewVolume());
        context->Dispatch(_csFinalIntegration, groupCountX, groupCountY, 1);
    }

    // Cleanup
    context->ResetUA();
    context->ResetSR();
    context->ResetRenderTarget();
    RenderTargetPool::Release(chromatic,3);
    if (ArrayShadows)
        RenderTargetPool::Release(lightScattering, 3);
    if (renderContext.Task)
        context->SetViewportAndScissors(renderContext.Task->GetViewport());
    else
        context->SetViewportAndScissors(renderContext.View.ScreenSize.X, renderContext.View.ScreenSize.Y);
}

void VolumetricFogRenderer::InitCircleBuffer()
{
    const int32 vertices = 8;
    const int32 triangles = vertices - 2;
    const int32 rings = vertices;
    const float radiansPerRingSegment = PI / (float)rings;
    Float2 vbData[vertices];
    uint16 ibData[triangles * 3];

    const float radiusScale = 1.0f / Math::Cos(radiansPerRingSegment);
    for (int32 vertexIndex = 0; vertexIndex < vertices; vertexIndex++)
    {
        const float angle = vertexIndex / static_cast<float>(vertices - 1) * 2 * PI;
        vbData[vertexIndex] = Float2(radiusScale * Math::Cos(angle) * 0.5f + 0.5f, radiusScale * Math::Sin(angle) * 0.5f + 0.5f);
    }
    int32 ibIndex = 0;
    for (int32 triangleIndex = 0; triangleIndex < triangles; triangleIndex++)
    {
        const int32 firstVertexIndex = triangleIndex + 2;
        ibData[ibIndex++] = 0;
        ibData[ibIndex++] = firstVertexIndex - 1;
        ibData[ibIndex++] = firstVertexIndex;
    }

    // Create buffers
    ASSERT_LOW_LAYER(_vbCircleRasterize == nullptr && _ibCircleRasterize == nullptr);
    _vbCircleRasterize = GPUDevice::Instance->CreateBuffer(TEXT("VolumetricFog.CircleRasterize.VB"));
    _ibCircleRasterize = GPUDevice::Instance->CreateBuffer(TEXT("VolumetricFog.CircleRasterize.IB"));
    auto layout = GPUVertexLayout::Get({{VertexElement::Types::TexCoord, 0, 0, 0, PixelFormat::R32G32_Float}});
    if (_vbCircleRasterize->Init(GPUBufferDescription::Vertex(layout, sizeof(Float2), vertices, vbData)) ||
        _ibCircleRasterize->Init(GPUBufferDescription::Index(sizeof(uint16), triangles * 3, ibData)))
    {
        LOG(Fatal, "Failed to setup volumetric fog buffers.");
    }
}
