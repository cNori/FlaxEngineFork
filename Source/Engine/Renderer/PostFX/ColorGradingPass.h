// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/ColorGradingRenderer.h"

/// <summary>Legacy singleton facade for the shared ColorGrading implementation.</summary>
class ColorGradingPass : public Singleton<ColorGradingPass>, public ColorGradingRenderer
{
};
