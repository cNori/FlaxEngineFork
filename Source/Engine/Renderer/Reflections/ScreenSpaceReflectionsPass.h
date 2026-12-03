// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/ScreenSpaceReflectionsRenderer.h"

/// <summary>Legacy renderer facade. V2 owns an independent tracing kernel and per-view history.</summary>
class ScreenSpaceReflectionsPass : public Singleton<ScreenSpaceReflectionsPass>, public ScreenSpaceReflectionsRenderer
{
public:
    GPUTexture* Render(RenderContext& context, GPUTextureView* reflections, GPUTextureView* color);
};
