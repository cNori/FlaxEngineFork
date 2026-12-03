// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

class IRenderPipelineWorldBounds;
struct Matrix;

/// <summary>World-space transform operations implemented using the provider's coordinate representation.</summary>
/// <remarks>
/// Inputs are borrowed and remain unchanged. Pointer results are owned by the caller and allocated with New.
/// Operations returning a pointer return null when the coordinate representations are incompatible.
/// </remarks>
class IRenderPipelineWorldTransform
{
public:
    virtual ~IRenderPipelineWorldTransform() = default;

    virtual IRenderPipelineWorldTransform* Clone() const = 0;

    /// <summary>Creates a stable rendering origin near this position. Override to snap the origin in the provider's coordinate system.</summary>
    /// <remarks>Must remain unchanged during small camera movements. The caller owns the returned transform.</remarks>
    virtual IRenderPipelineWorldTransform* CreateRenderOrigin() const { return Clone(); }

    /// <summary>Copies a compatible transform. Returns false without modification if unsupported.</summary>
    virtual bool CopyFrom(const IRenderPipelineWorldTransform& other) = 0;

    /// <summary>Returns this * local. The local transform is applied first.</summary>
    virtual IRenderPipelineWorldTransform* Compose(const IRenderPipelineWorldTransform& local) const = 0;

    /// <summary>Returns the inverse, or null for a singular transform.</summary>
    virtual IRenderPipelineWorldTransform* Inverse() const = 0;

    /// <summary>Returns a transform offset by the other's position, preserving this rotation and scale.</summary>
    virtual IRenderPipelineWorldTransform* Translate(const IRenderPipelineWorldTransform& offset) const = 0;

    /// <summary>Transforms a bounds volume conservatively using the full transform.</summary>
    virtual IRenderPipelineWorldBounds* TransformBounds(const IRenderPipelineWorldBounds& bounds) const = 0;

    /// <summary>Offsets bounds by this position only, preserving the bounds' representation.</summary>
    virtual IRenderPipelineWorldBounds* Translate(const IRenderPipelineWorldBounds& bounds) const = 0;

    /// <summary>
    /// Returns a native-precision transform relative to the origin's position.
    /// The origin's rotation and scale are ignored. The source transform remains unchanged.
    /// </summary>
    virtual IRenderPipelineWorldTransform* RelativeTo(const IRenderPipelineWorldTransform& origin) const = 0;

    /// <summary>
    /// Explicit conversion used by stages requiring a float matrix.
    /// Returns false without modifying result if a finite result cannot be produced.
    /// </summary>
    virtual bool TryGetMatrix(Matrix& result) const = 0;
};

