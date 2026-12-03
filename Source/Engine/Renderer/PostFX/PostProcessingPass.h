// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Renderer/RendererV2/RendererTypes/PostProcessingRenderer.h"

/// <summary>Legacy singleton facade for the shared PostProcessing implementation.</summary>
class PostProcessingPass : public Singleton<PostProcessingPass>, public PostProcessingRenderer
{
};
