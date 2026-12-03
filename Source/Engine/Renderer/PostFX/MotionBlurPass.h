// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/MotionBlurRenderer.h"

/// <summary>Legacy singleton facade for the shared MotionBlur implementation.</summary>
class MotionBlurPass : public Singleton<MotionBlurPass>, public MotionBlurRenderer
{
};
