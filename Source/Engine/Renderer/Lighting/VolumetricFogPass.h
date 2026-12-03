// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/VolumetricFogRenderer.h"

/// <summary>Legacy renderer service. V2 stages own independent VolumetricFogRenderer instances.</summary>
class FLAXENGINE_API VolumetricFogPass : public Singleton<VolumetricFogPass>, public VolumetricFogRenderer
{
};
