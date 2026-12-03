// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/GlobalSDFRenderer.h"

/// <summary>Legacy renderer service. V2 stages own independent GlobalSDFRenderer instances.</summary>
class FLAXENGINE_API GlobalSignDistanceFieldPass : public Singleton<GlobalSignDistanceFieldPass>, public GlobalSDFRenderer
{
};
