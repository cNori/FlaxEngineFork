// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/EyeAdaptationRenderer.h"

/// <summary>Legacy singleton facade for the shared EyeAdaptation implementation.</summary>
class EyeAdaptationPass : public Singleton<EyeAdaptationPass>, public EyeAdaptationRenderer
{
};
