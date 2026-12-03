// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/AmbientOcclusionRenderer.h"

/// <summary>Legacy singleton facade for the shared ASSAO implementation.</summary>
class AmbientOcclusionPass : public Singleton<AmbientOcclusionPass>, public AmbientOcclusionRenderer
{
};
