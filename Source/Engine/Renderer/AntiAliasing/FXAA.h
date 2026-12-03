// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/FXAARenderer.h"

/// <summary>Legacy singleton facade for the shared FXAA implementation.</summary>
class FXAA : public Singleton<FXAA>, public FXAARenderer
{
};
