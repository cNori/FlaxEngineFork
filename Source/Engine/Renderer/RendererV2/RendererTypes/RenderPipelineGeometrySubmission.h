// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
class RenderPipeline;
class IRenderPipelineDataProxy;
class IRenderPipelineMeshDataProxy;
struct RenderContext;
struct Matrix;

/// <summary>Shared producer submission for opaque, forward, depth and diagnostic lists. Does not collect scenes or execute draws.</summary>
namespace RenderPipelineGeometrySubmission
{
    FLAXENGINE_API bool GetWorld(RenderPipeline& pipeline, const IRenderPipelineDataProxy& proxy, Matrix& world);
    FLAXENGINE_API bool TracksTransform(IRenderPipelineDataProxy& proxy);
    FLAXENGINE_API int Submit(RenderPipeline& pipeline, IRenderPipelineDataProxy& proxy, RenderContext& context, const Matrix* previousWorld = nullptr);
    FLAXENGINE_API int SubmitMesh(const IRenderPipelineMeshDataProxy& mesh, const Matrix& world, RenderContext& context,
                                 const Matrix* previousWorld = nullptr, bool shadowCasting = false, const RenderPipeline* pipeline = nullptr);
}
