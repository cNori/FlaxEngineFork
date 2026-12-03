// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/SurfaceAtlasRenderer.h"

/// <summary>Legacy renderer service. V2 stages own independent SurfaceAtlasRenderer instances.</summary>
class FLAXENGINE_API GlobalSurfaceAtlasPass : public Singleton<GlobalSurfaceAtlasPass>, public SurfaceAtlasRenderer
{
};
