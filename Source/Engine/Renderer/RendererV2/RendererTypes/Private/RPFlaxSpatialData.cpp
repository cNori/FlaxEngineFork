// Copyright (c) Wojciech Figat. All rights reserved.
#include "../RPFlaxSpatialData.h"
#include "Engine/Core/Math/BoundingFrustum.h"
#include <cmath>
#include "Engine/Level/LargeWorlds.h"

IRenderPipelineWorldTransform* RPFlaxTransform::Clone() const { return New<RPFlaxTransform>(Value); }
IRenderPipelineWorldTransform* RPFlaxTransform::CreateRenderOrigin() const
{
    Vector3 origin = Vector3::Zero;
    LargeWorlds::UpdateOrigin(origin, Value.Translation);
    return New<RPFlaxTransform>(Transform(origin));
}
bool RPFlaxTransform::CopyFrom(const IRenderPipelineWorldTransform& other)
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&other);
    if (!rhs) return false;
    Value=rhs->Value;
    return true;
}
IRenderPipelineWorldTransform* RPFlaxTransform::Compose(const IRenderPipelineWorldTransform& local) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&local);
    return rhs ? New<RPFlaxTransform>(Value.LocalToWorld(rhs->Value)) : nullptr;
}
IRenderPipelineWorldTransform* RPFlaxTransform::Inverse() const
{
    return Value.Scale.X==0 || Value.Scale.Y==0 || Value.Scale.Z==0 ? nullptr : New<RPFlaxTransform>(Value.WorldToLocal(Transform::Identity));
}
IRenderPipelineWorldTransform* RPFlaxTransform::Translate(const IRenderPipelineWorldTransform& offset) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&offset);
    return rhs ? New<RPFlaxTransform>(Value.Add(rhs->Value.Translation)) : nullptr;
}
IRenderPipelineWorldBounds* RPFlaxTransform::TransformBounds(const IRenderPipelineWorldBounds& bounds) const { return bounds.TransformBy(*this); }
IRenderPipelineWorldBounds* RPFlaxTransform::Translate(const IRenderPipelineWorldBounds& bounds) const { return bounds.Translate(*this); }
IRenderPipelineWorldTransform* RPFlaxTransform::RelativeTo(const IRenderPipelineWorldTransform& origin) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&origin);
    return rhs ? New<RPFlaxTransform>(Value.Add(-rhs->Value.Translation)) : nullptr;
}
bool RPFlaxTransform::TryGetMatrix(Matrix& result) const
{
    Matrix matrix=Value.GetWorld();
    for (float value:matrix.Raw) if (!std::isfinite(value)) return false;
    result=matrix;
    return true;
}
IRenderPipelineWorldBounds* RPFlaxBounds::Clone() const { return New<RPFlaxBounds>(Value); }
bool RPFlaxBounds::CopyFrom(const IRenderPipelineWorldBounds& other)
{
    const auto* rhs=dynamic_cast<const RPFlaxBounds*>(&other);
    if (!rhs) return false;
    Value=rhs->Value;
    return true;
}
bool RPFlaxBounds::IsEmpty() const { return Value.Minimum==Value.Maximum; }
IRenderPipelineWorldBounds* RPFlaxBounds::Translate(const IRenderPipelineWorldTransform& offset) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&offset);
    return rhs ? New<RPFlaxBounds>(BoundingBox(Value.Minimum+rhs->Value.Translation,Value.Maximum+rhs->Value.Translation)) : nullptr;
}
IRenderPipelineWorldBounds* RPFlaxBounds::TransformBy(const IRenderPipelineWorldTransform& transform) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&transform);
    if (!rhs) return nullptr;
    BoundingBox result;
    BoundingBox::Transform(Value,rhs->Value,result);
    return New<RPFlaxBounds>(result);
}
IRenderPipelineWorldBounds* RPFlaxBounds::RelativeTo(const IRenderPipelineWorldTransform& origin) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&origin);
    return rhs ? New<RPFlaxBounds>(BoundingBox(Value.Minimum-rhs->Value.Translation,Value.Maximum-rhs->Value.Translation)) : nullptr;
}
IRenderPipelineWorldBounds* RPFlaxBounds::Merge(const IRenderPipelineWorldBounds& other) const
{
    const auto* rhs=dynamic_cast<const RPFlaxBounds*>(&other);
    if (!rhs) return nullptr;
    BoundingBox result=Value; result.Merge(rhs->Value);
    return New<RPFlaxBounds>(result);
}
bool RPFlaxBounds::TryContains(const IRenderPipelineWorldTransform& point,bool& result) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&point);
    if (!rhs) return false;
    result=Value.Contains(rhs->Value.Translation)!=ContainmentType::Disjoint;
    return true;
}
bool RPFlaxBounds::TryContains(const IRenderPipelineWorldBounds& other,bool& result) const
{
    const auto* rhs=dynamic_cast<const RPFlaxBounds*>(&other);
    if (!rhs) return false;
    result=Value.Contains(rhs->Value)==ContainmentType::Contains;
    return true;
}
bool RPFlaxBounds::TryIntersects(const IRenderPipelineWorldBounds& other,bool& result) const
{
    const auto* rhs=dynamic_cast<const RPFlaxBounds*>(&other);
    if (!rhs) return false;
    result=Value.Intersects(rhs->Value);
    return true;
}
bool RPFlaxBounds::TryContains(const BoundingFrustum& frustum,const IRenderPipelineWorldTransform& origin,bool& result) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&origin);
    if (!rhs) return false;
    Vector3 corners[8]; frustum.GetCorners(corners);
    result=true;
    for (const auto& corner:corners) result &= Value.Contains(corner+rhs->Value.Translation)!=ContainmentType::Disjoint;
    return true;
}
bool RPFlaxBounds::TryIntersects(const BoundingFrustum& frustum,const IRenderPipelineWorldTransform& origin,bool& result) const
{
    const auto* rhs=dynamic_cast<const RPFlaxTransform*>(&origin);
    if (!rhs) return false;
    result=frustum.Intersects(BoundingBox(Value.Minimum-rhs->Value.Translation,Value.Maximum-rhs->Value.Translation));
    return true;
}
bool RPFlaxBounds::TryGetBoundingBox(BoundingBox& result) const
{
    for (int32 i=0;i<3;i++)
        if (!std::isfinite(Value.Minimum.Raw[i]) || !std::isfinite(Value.Maximum.Raw[i])) return false;
    result=Value;
    return true;
}
