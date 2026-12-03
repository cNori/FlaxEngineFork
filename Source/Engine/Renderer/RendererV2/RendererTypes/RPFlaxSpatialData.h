// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "../Proxys/IRenderPipelineWorldTransform.h"
#include "../Proxys/IRenderPipelineWorldBounds.h"
#include "Engine/Core/Math/Transform.h"
#include "Engine/Core/Math/BoundingBox.h"

class FLAXENGINE_API RPFlaxTransform final : public IRenderPipelineWorldTransform
{
public:
    Transform Value = Transform::Identity;
    RPFlaxTransform() = default;
    explicit RPFlaxTransform(const Transform& value) : Value(value) {}
    IRenderPipelineWorldTransform* Clone() const override;
    IRenderPipelineWorldTransform* CreateRenderOrigin() const override;
    bool CopyFrom(const IRenderPipelineWorldTransform& other) override;
    IRenderPipelineWorldTransform* Compose(const IRenderPipelineWorldTransform& local) const override;
    IRenderPipelineWorldTransform* Inverse() const override;
    IRenderPipelineWorldTransform* Translate(const IRenderPipelineWorldTransform& offset) const override;
    IRenderPipelineWorldBounds* TransformBounds(const IRenderPipelineWorldBounds& bounds) const override;
    IRenderPipelineWorldBounds* Translate(const IRenderPipelineWorldBounds& bounds) const override;
    IRenderPipelineWorldTransform* RelativeTo(const IRenderPipelineWorldTransform& origin) const override;
    bool TryGetMatrix(Matrix& result) const override;
};

class FLAXENGINE_API RPFlaxBounds final : public IRenderPipelineWorldBounds
{
public:
    BoundingBox Value = BoundingBox::Zero;
    RPFlaxBounds() = default;
    explicit RPFlaxBounds(const BoundingBox& value) : Value(value) {}
    IRenderPipelineWorldBounds* Clone() const override;
    bool CopyFrom(const IRenderPipelineWorldBounds& other) override;
    bool IsEmpty() const override;
    IRenderPipelineWorldBounds* Translate(const IRenderPipelineWorldTransform& offset) const override;
    IRenderPipelineWorldBounds* TransformBy(const IRenderPipelineWorldTransform& transform) const override;
    IRenderPipelineWorldBounds* RelativeTo(const IRenderPipelineWorldTransform& origin) const override;
    IRenderPipelineWorldBounds* Merge(const IRenderPipelineWorldBounds& other) const override;
    bool TryContains(const IRenderPipelineWorldTransform& point, bool& result) const override;
    bool TryContains(const IRenderPipelineWorldBounds& other, bool& result) const override;
    bool TryIntersects(const IRenderPipelineWorldBounds& other, bool& result) const override;
    bool TryContains(const BoundingFrustum& frustum, const IRenderPipelineWorldTransform& origin, bool& result) const override;
    bool TryIntersects(const BoundingFrustum& frustum, const IRenderPipelineWorldTransform& origin, bool& result) const override;
    bool TryGetBoundingBox(BoundingBox& result) const override;
};
