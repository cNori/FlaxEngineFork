// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/Collections/Array.h"
#include "Engine/Core/Math/Matrix.h"
#include "Engine/Core/Types/Guid.h"
#include "Engine/Scripting/ScriptingType.h"

class GPUBuffer;
class GPUContext;
class IRenderPipelineWorldTransform;

/// <summary>Stable transform identity. Index zero is invalid; generation enables GPU validation.</summary>
API_STRUCT() struct FLAXENGINE_API RenderTransformID
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderTransformID);
    API_FIELD() uint32 Index = 0;
    API_FIELD() uint32 Generation = 0;
    bool IsValid() const { return Index != 0 && Generation != 0; }
};

/// <summary>GPU layout: row-major local-to-world matrix followed by generation, validity, and padding.</summary>
struct RenderTransformGPUData
{
    Matrix LocalToWorld = Matrix::Identity;
    uint32 Generation = 0;
    uint32 Valid = 0;
    uint32 Padding[2] = {};
};
static_assert(sizeof(RenderTransformGPUData) == 80, "Transform shader layout must match");

/// <summary>Owns native-precision world transforms and a shared GPU table with per-view ranges.</summary>
class FLAXENGINE_API RenderTransformRegistry
{
    struct Slot { IRenderPipelineWorldTransform* World = nullptr; };
    struct ViewRange
    {
        Guid Stage;
        Guid Task;
        int32 ViewIndex = 0;
        bool Active = false;
    };
    Array<Slot> Slots;
    Array<ViewRange> Ranges;
    Array<RenderTransformGPUData> Records;
    GPUBuffer* Buffer = nullptr;
    uint32 Capacity = 0;
    int32 DirtyFirst = MAX_int32;
    int32 DirtyEnd = 0;
    uint32 LiveCount = 0;
    uint32 LastUploadCount = 0;
    bool ResizeStorage();
    void Dirty(uint32 index);
    bool Flush(GPUContext* context);
public:
    RenderTransformRegistry();
    ~RenderTransformRegistry();
    NON_COPYABLE(RenderTransformRegistry);
    RenderTransformID Register(const IRenderPipelineWorldTransform& world);
    bool Update(RenderTransformID id, const IRenderPipelineWorldTransform& world);
    bool Release(RenderTransformID id);
    bool IsValid(RenderTransformID id) const;
    /// <summary>Prepares a range for this stage/task/view and uploads changed records. Base must be read again after table growth.</summary>
    bool Prepare(const Guid& stage, const Guid& task, int32 view, const IRenderPipelineWorldTransform* origin, GPUContext* context, uint32& base);
    bool GetMatrix(RenderTransformID id, uint32 base, Matrix& result) const;
    void ReleaseStage(const Guid& stage);
    void ReleaseTask(const Guid& task);
    GPUBuffer* GetBuffer() const { return Buffer; }
    uint32 GetLiveCount() const { return LiveCount; }
    uint32 GetLastUploadCount() const { return LastUploadCount; }
};
