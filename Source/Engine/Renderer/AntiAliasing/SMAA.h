// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/SMAARenderer.h"

/// <summary>Legacy singleton facade for the shared SMAA implementation.</summary>
class SMAA : public Singleton<SMAA>, public SMAARenderer
{
};
