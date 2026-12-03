// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/Types/BaseTypes.h"
#include "Engine/Core/Math/Vector3.h"
class GPUContext;
class MaterialBase;
class GPUTexture;
class RenderList;
/// <summary>Shared, on-demand RGB angular emission profiles. Call Prepare before opening a draw pass.</summary>
class FLAXENGINE_API LightEmissionRenderer
{
public:
    /// <summary>Bind the source light properties, or canonical values for a material preview.</summary>
    static void BindContext(GPUContext* context, const Float3& color, float power, const Float3& position);
    static void Prepare(RenderList& list);
    static void Invalidate(MaterialBase* material);
    static GPUTexture* GetTexture(MaterialBase* material);
    static uint32 GetBakeCount(MaterialBase* material);
};
