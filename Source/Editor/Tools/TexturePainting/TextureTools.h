// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Scripting/ScriptingType.h"
#include "Engine/Core/Math/Transform.h"
#include "Engine/Core/Collections/Array.h"
class Texture;
class Model;
class MaterialBase;
class GPUTexture;
class GPUContext;
/// <summary>Linear RGBA texture editing and unlit material baking for editor tools.</summary>
API_CLASS(Static, Namespace="FlaxEditor") class FLAXENGINE_API TextureTools
{
    DECLARE_SCRIPTING_TYPE_NO_SPAWN(TextureTools);
public:
    /// <summary>Reads mip zero as linear RGBA8 bytes. Does not read back the GPU.</summary>
    API_FUNCTION() static bool ReadRGBA(Texture* texture, API_PARAM(Out) Array<byte>& pixels);
    /// <summary>Reads an RGBA8 bake target on the render thread using a one-off staging copy.</summary>
    API_FUNCTION() static bool ReadBakeRGBA(GPUContext* gpu, GPUTexture* target, API_PARAM(Out) Array<byte>& pixels);
    /// <summary>Saves RGBA8 mask data, retaining the target asset identity.</summary>
    API_FUNCTION() static bool SaveRGBA(Texture* texture, const String& path, int32 width, int32 height, const Array<byte>& pixels);
    /// <summary>Renders an unlit bake graph into a linear RGBA target. UV -1 renders a flat plane.</summary>
    API_FUNCTION() static bool Bake(GPUContext* gpu, GPUTexture* target, MaterialBase* material, Model* model, API_PARAM(Ref) const Transform& transform, int32 uvChannel = -1, int32 materialSlot = -1);
};
