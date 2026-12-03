// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "IRenderPipelineWorldScene.h"
#include "Engine/Graphics/PostProcessSettings.h"
#include "Engine/Renderer/RenderList.h"

class VolumeStack;
/// <summary>Resolved settings for one camera, owned by VolumeSettingsStage.</summary>
struct RenderPipelineViewSettings
{
    PostProcessSettings Settings;
    VolumeStack* Stack = nullptr;
};

/// <summary>Borrowed GPU bindings produced explicitly by world-lighting graph stages.</summary>
class RenderPipelineWorldScene;
class MaterialVolumeRenderer;
struct RenderPipelineWorldResources
{
    RenderPipelineWorldScene* Geometry = nullptr; // Borrowed SDF-stage frame, stable for the view.
    Vector3 Origin = Vector3::Zero;
    Matrix ViewProjection = Matrix::Identity;
    GlobalSDFRenderer::BindingData SDF = {};
    SurfaceAtlasRenderer::BindingData SurfaceAtlas = {};
    DDGIRenderer::BindingData GI = {};
    GPUTexture* GIReflections = nullptr;
    const MaterialVolumeRenderer* VolumeDefinitions = nullptr; // Borrowed, stable for this view execution.
    RenderFogData Fog;
    bool HasSDF = false;
    bool HasSurfaceAtlas = false;
    bool HasGI = false;
    bool HasFog = false;
};
