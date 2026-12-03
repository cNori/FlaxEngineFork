// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "VolumetricStage.h"
/// <summary>Compatibility name for saved graphs. New graphs can use VolumetricStage for all participating media.</summary>
API_CLASS() class FLAXENGINE_API VolumetricFogStage : public VolumetricStage
{
    DECLARE_SCRIPTING_TYPE(VolumetricFogStage);
};
