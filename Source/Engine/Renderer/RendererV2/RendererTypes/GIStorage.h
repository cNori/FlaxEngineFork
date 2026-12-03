// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Graphics/GPUDevice.h"

// Must match Shaders/GI/GIStorage.hlsl. SM5 shader packages are portable to
// baseline D3D11 hardware and must not require additional typed UAV loads.
inline bool UseLegacyGIStorage()
{
    return GPUDevice::Instance->GetFeatureLevel() < FeatureLevel::SM6;
}
