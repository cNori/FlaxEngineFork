// Copyright (c) Wojciech Figat. All rights reserved.
#include "../RenderPipelineShadowData.h"
#include "../VolumeShadowRenderer.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
RenderPipelineShadowData::RenderPipelineShadowData()
    : Projections(1024, PixelFormat::R32G32B32A32_Float, false, TEXT("V2 Shadow Projections"))
{
    VolumeShadows = New<VolumeShadowRenderer>();
}
RenderPipelineShadowData::~RenderPipelineShadowData()
{
    Delete(VolumeShadows);
    // Atlas textures belong to the persistent per-resolution pools in ShadowStage.
}
