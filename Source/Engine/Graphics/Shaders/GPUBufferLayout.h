// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/ISerializable.h"
#include "Engine/Core/Collections/Array.h"
#include "Engine/Core/Types/String.h"
#include "Engine/Graphics/GPUBufferDescription.h"

/// <summary>32-bit scalar/vector field types in a shader buffer record. Boolean fields occupy four bytes.</summary>
API_ENUM() enum class GPUBufferFieldType : byte
{
    Float, Float2, Float3, Float4,
    Int, Int2, Int3, Int4,
    Uint,
    Bool,
};

/// <summary>A named field with an explicit byte offset in a shader buffer record.</summary>
API_STRUCT() struct FLAXENGINE_API GPUBufferLayoutField : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(GPUBufferLayoutField);
    API_AUTO_SERIALIZATION();
    API_FIELD() String Name = TEXT("Value");
    API_FIELD() GPUBufferFieldType Type = GPUBufferFieldType::Float;
    API_FIELD() int32 Offset = 0;
    int32 GetSize() const;
};

/// <summary>Portable named buffer-record layout. Material reads use raw shader-resource buffers and explicitly decode these fields.</summary>
API_STRUCT() struct FLAXENGINE_API GPUBufferLayout : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(GPUBufferLayout);
    API_AUTO_SERIALIZATION();
    API_FIELD() String Name = TEXT("BufferData");
    API_FIELD() int32 Stride = 16;
    API_FIELD() Array<GPUBufferLayoutField> Fields;
    /// <summary>Empty for a valid layout; otherwise describes invalid identifiers, overlapping fields or stride.</summary>
    String GetValidationError() const;
    /// <summary>Checks raw shader-resource flags and that the buffer contains complete records.</summary>
    bool IsCompatible(const GPUBufferDescription& description) const;
    /// <summary>Creates a read-only raw shader-resource description for a positive number of records. Returns an empty description for invalid input.</summary>
    GPUBufferDescription CreateBufferDescription(int32 elementCount) const;
    static bool Parse(const String& json, GPUBufferLayout& result, String& error);
    static const Char* GetFieldTypeName(GPUBufferFieldType type);
};
