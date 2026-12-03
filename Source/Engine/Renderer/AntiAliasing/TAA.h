// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/TAARenderer.h"

/// <summary>Legacy singleton facade for the shared TAA implementation.</summary>
class TAA : public Singleton<TAA>, public TAARenderer
{
};
