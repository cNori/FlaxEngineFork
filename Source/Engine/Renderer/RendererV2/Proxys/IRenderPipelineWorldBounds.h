// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

class IRenderPipelineWorldTransform;
struct BoundingFrustum;
struct BoundingBox;

/// <summary>World-space volume operations implemented using the provider's coordinate representation.</summary>
/// <remarks>
/// Inputs are borrowed. Pointer results are caller-owned and allocated with New.
/// Try queries return false for unsupported representations and leave result unchanged.
/// A supported query returns true and writes its geometric result, including false for a miss.
/// </remarks>
class IRenderPipelineWorldBounds
{
public:
    virtual ~IRenderPipelineWorldBounds() = default;

    virtual IRenderPipelineWorldBounds* Clone() const = 0;
    virtual bool CopyFrom(const IRenderPipelineWorldBounds& other) = 0;
    virtual bool IsEmpty() const = 0;

    /// <summary>Offsets the volume by a transform's position only.</summary>
    virtual IRenderPipelineWorldBounds* Translate(const IRenderPipelineWorldTransform& offset) const = 0;

    /// <summary>Applies the full transform and returns a conservative volume.</summary>
    virtual IRenderPipelineWorldBounds* TransformBy(const IRenderPipelineWorldTransform& transform) const = 0;

    /// <summary>Returns native-precision bounds relative to the origin's position.</summary>
    virtual IRenderPipelineWorldBounds* RelativeTo(const IRenderPipelineWorldTransform& origin) const = 0;

    /// <summary>Returns conservative bounds enclosing both volumes, or null if unsupported.</summary>
    virtual IRenderPipelineWorldBounds* Merge(const IRenderPipelineWorldBounds& other) const = 0;

    virtual bool TryContains(const IRenderPipelineWorldTransform& point, bool& result) const = 0;
    virtual bool TryContains(const IRenderPipelineWorldBounds& other, bool& result) const = 0;
    virtual bool TryIntersects(const IRenderPipelineWorldBounds& other, bool& result) const = 0;

    /// <summary>
    /// Tests containment of a camera-relative frustum using a native-precision world origin.
    /// Perform the query in native precision, preserving large bounds extents.
    /// </summary>
    virtual bool TryContains(const BoundingFrustum& frustum, const IRenderPipelineWorldTransform& origin, bool& result) const = 0;

    /// <summary>Tests intersection with camera-relative frustum planes at a native-precision origin.</summary>
    virtual bool TryIntersects(const BoundingFrustum& frustum, const IRenderPipelineWorldTransform& origin, bool& result) const = 0;

    /// <summary>
    /// Explicit conversion for stages requiring Flax bounds. Returns false if the bounds
    /// cannot be represented conservatively using finite coordinates.
    /// </summary>
    virtual bool TryGetBoundingBox(BoundingBox& result) const = 0;
};

