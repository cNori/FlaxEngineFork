// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/DepthOfFieldRenderer.h"

/// <summary>Legacy singleton facade for the shared DepthOfField implementation.</summary>
class DepthOfFieldPass : public Singleton<DepthOfFieldPass>, public DepthOfFieldRenderer
{
};
