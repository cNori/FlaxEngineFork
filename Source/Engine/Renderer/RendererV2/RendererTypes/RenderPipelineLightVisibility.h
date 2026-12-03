// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/Collections/Dictionary.h"
#include "Engine/Core/Types/Guid.h"
#include "Engine/Core/Math/Matrix.h"
#include "Engine/Core/Math/Vector3.h"
#include "Engine/Graphics/GPUDevice.h"
/// <summary>Current-view GPU predicates and an optional batch-resolved CPU visibility table. Missing entries stay visible.</summary>
struct RenderPipelineLightVisibility
{
    Dictionary<Guid, uint64> Queries;
    Dictionary<Guid, uint32> Slots;
    Dictionary<Guid, bool> Resolved;
    GPUBuffer* Values = nullptr;
    uint32 GetSlot(const Guid& id) const { const auto* slot = Slots.TryGet(id); return slot ? *slot : 0; }
    bool IsKnownOccluded(const Guid& id) const
    {
        if (const auto* visible = Resolved.TryGet(id)) return !*visible;
        return false; // GPU-only mode must not poll one query per light on the CPU.
    }
    Matrix ViewProjection;
    Vector3 Origin;
    uint64 GetQuery(const Guid& id) const
    {
        const auto* query = Queries.TryGet(id);
        return query ? *query : 0;
    }
};
