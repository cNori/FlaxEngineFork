// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "IRenderPipelineDataProxy.h"
#include "Engine/Core/Math/Transform.h"
#include "Engine/Core/Math/BoundingBox.h"
#include "Engine/Core/Math/BoundingSphere.h"
#include "Engine/Core/Math/Vector4.h"
#include "Engine/Level/Types.h"
#include "Engine/Content/Assets/ModelBase.h"
struct RenderContext;
class GPUTexture;
struct RenderPipelineSDFObject
{
    const ModelBase::SDFData* SDF = nullptr;
    Transform World;
    BoundingBox Bounds;
    StaticFlags Flags = StaticFlags::None;
};
struct RenderPipelineHeightfield
{
    GPUTexture* Texture = nullptr;
    Transform World;
    BoundingBox Bounds;
    Float4 LocalToUV;
    StaticFlags Flags = StaticFlags::None;
};
struct RenderPipelineGeometrySurface
{
    void* Key = nullptr;
    Transform World;
    BoundingBox LocalBounds;
    BoundingSphere Bounds;
    StaticFlags Flags = StaticFlags::None;
    uint32 TilesMask = MAX_uint32;
    bool UseVisibility = true;
    float Quality = 1.0f;
};
/// <summary>Submits non-mesh geometry to the active stage, without scene collection.</summary>
class IRenderPipelineGeometryDataProxy : public IRenderPipelineDataProxy
{
public:
    virtual uint64 GetGeometryVersion() const { return 0; }
    virtual int32 GetSDFObjectCount() const { return 0; }
    virtual bool GetSDFObject(int32 index, RenderPipelineSDFObject& data) const { return false; }
    virtual int32 GetHeightfieldCount() const { return 0; }
    virtual bool GetHeightfield(int32 index, RenderPipelineHeightfield& data) const { return false; }
    virtual int32 GetSurfaceCount() const { return 0; }
    virtual bool GetSurface(int32 index, RenderPipelineGeometrySurface& data) const { return false; }
    virtual void SubmitSurface(int32 index, RenderContext& context) {}
    virtual void SubmitGeometry(RenderContext& context) = 0;
    virtual void SubmitLighting(RenderContext& context) {}
    virtual void SubmitVolumes(RenderContext& context) {}
};
