// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once
#include "Engine/Level/Types.h"

#include "IRenderPipelineDataProxy.h"
#include "Engine/Graphics/Enums.h"
#include "Engine/Content/Assets/ModelBase.h"

struct RenderContext;
struct Matrix;
class Mesh;
class MaterialBase;

/// <summary>Resolves the current resident mesh and material for renderer submission.</summary>
/// <remarks>Implementations retain the owning assets. Returned pointers are borrowed for the draw.</remarks>
class IRenderPipelineMeshDataProxy : public IRenderPipelineDataProxy
{
public:
    StringView GetTypeID() const override { return TEXT("Mesh"); }
    /// <summary>Optional complete submission path for producer-specific deformation and draw metadata.</summary>
    virtual bool SubmitDraws(RenderContext& context, const Matrix& world, const Matrix* previousWorld = nullptr) const { return false; }
    virtual DrawPass GetDrawModes() const { return DrawPass::Default; }
    virtual const ModelBase::SDFData* GetSDF() const { return nullptr; }
    virtual StaticFlags GetStaticFlags() const { return StaticFlags::None; }
    virtual uint64 GetGeometryVersion() const { return 0; }
    virtual bool CanCastShadow(int32 section, bool offline) const { return true; }
    virtual int32 GetMeshCount() const { return 1; }
    virtual const Mesh* GetMesh(int32 index) const = 0;
    virtual MaterialBase* GetMaterial(int32 index) const = 0;
    virtual float GetPerInstanceRandom() const { return 0.0f; }
};
