// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/DDGIRenderer.h"

/// <summary>Legacy renderer service. V2 stages own independent DDGIRenderer instances.</summary>
class FLAXENGINE_API DynamicDiffuseGlobalIlluminationPass : public Singleton<DynamicDiffuseGlobalIlluminationPass>, public DDGIRenderer
{
};
