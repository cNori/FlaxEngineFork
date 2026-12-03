// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/Collections/Dictionary.h"
#include "Engine/Core/Math/Matrix.h"
#include "Engine/Core/Math/Vector3.h"
#include "Engine/Graphics/GPUDevice.h"
#include "../Proxys/IRenderPipelineDataProxy.h"
/// <summary>Same-frame visibility of geometry proxies. Missing/not-ready queries remain visible.</summary>
struct RenderPipelineGeometryVisibility
{
    Dictionary<uint64, uint64> Queries;
    mutable Dictionary<uint64, bool> Resolved;
    Matrix ViewProjection;
    Vector3 Origin;
    static uint64 Key(const IRenderPipelineDataProxy& proxy)
    {
        const auto id = proxy.GetRenderTransformID();
        return id.IsValid() ? ((uint64)id.Generation << 32) | id.Index : 0;
    }
    uint64 GetQuery(const IRenderPipelineDataProxy& proxy) const
    {
        const auto* query = Queries.TryGet(Key(proxy));
        return query ? *query : 0;
    }
    // A same-frame visible result no longer needs per-object GPU predication.
    // Removing that redundant query lets compatible draws share an instance batch.
    // Pending and occluded queries retain their predicate; never wait for a result.
    uint64 GetDrawQuery(const IRenderPipelineDataProxy& proxy) const
    {
        const uint64 query = GetQuery(proxy);
        const auto* visible = query ? Resolved.TryGet(query) : nullptr;
        return visible && *visible ? 0 : query;
    }
    bool IsKnownOccluded(const IRenderPipelineDataProxy& proxy) const
    {
        const uint64 query = GetQuery(proxy);
        if (!query) return false;
        if (const auto* visible = Resolved.TryGet(query)) return !*visible;
        uint64 visible;
        if (!GPUDevice::Instance->GetQueryResult(query, visible, false)) return false;
        Resolved.Add(query, visible != 0);
        return visible == 0;
    }
};
