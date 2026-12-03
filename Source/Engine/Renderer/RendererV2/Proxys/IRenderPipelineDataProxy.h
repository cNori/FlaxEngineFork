// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Core/Types/StringView.h"
#include "Engine/Core/Types/Guid.h"
#include "IRenderPipelineWorldTransform.h"
#include "IRenderPipelineWorldBounds.h"
#include "../RendererTypes/RenderTransformRegistry.h"

class SceneRenderTask;

/// <summary>Producer notifications for derived render caches. Combine flags when several fields change.</summary>
API_ENUM(Attributes="Flags") enum class RenderPipelineProxyChange : uint32
{
    None = 0,
    Transform = 1,
    Bounds = 2,
    Geometry = 4,
    Material = 8,
    Visibility = 16,
    All = 31,
};
DECLARE_ENUM_OPERATORS(RenderPipelineProxyChange);

/// <summary>A native render data proxy allocated with the Flax allocator.</summary>
class IRenderPipelineDataProxy
{
    friend class RenderPipeline;
    RenderTransformID TransformID;
    bool OwnsTransformID = false;
public:
    virtual ~IRenderPipelineDataProxy() = default;

    /// <summary>Stable identity shared by this object's mesh sections and all views.</summary>
    virtual RenderTransformID GetRenderTransformID() const { return TransformID; }
    /// <summary>Base record in the global transform buffer for a warped view. Read again after table growth.</summary>
    virtual uint32 GetTransformTableBase() const { return MAX_uint32; }

    /// <summary>Optional producer UUID for explicit editor selection and resource access.</summary>
    virtual Guid GetSourceID() const { return Guid::Empty; }
    /// <summary>Tests producer visibility for a dispatched view. Null denotes off-screen camera discovery.</summary>
    virtual bool IsVisible(const SceneRenderTask* task) const { return true; }

    /// <summary>Returns the raw source proxy. The source must remain registered while a stage consumes it.</summary>
    virtual IRenderPipelineDataProxy* GetSourceProxy() { return this; }

    /// <summary>
    /// The object's transform in world coordinates.
    /// </summary>
    virtual IRenderPipelineWorldTransform* GetWorldTransform() { return nullptr; }

    /// <summary>
    /// Conservative world-space bounds, including light influence when applicable.
    /// </summary>
    virtual IRenderPipelineWorldBounds* GetWorldBounds() { return nullptr; }

    /// <summary>
    /// Returns the proxy type understood by the target pipeline.
    /// </summary>
    virtual StringView GetTypeID() const { return {}; }
};

