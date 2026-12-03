// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/MultiScalerRenderer.h"

/// <summary>Legacy service facade. V2 algorithms own independent scaling and Hi-Z kernels.</summary>
class MultiScaler : public Singleton<MultiScaler>, public MultiScalerRenderer
{
};
