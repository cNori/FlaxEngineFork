// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/HistogramRenderer.h"

/// <summary>Legacy singleton facade for the shared Histogram implementation.</summary>
class HistogramPass : public Singleton<HistogramPass>, public HistogramRenderer
{
};
