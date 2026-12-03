// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Scripting/ScriptingObject.h"
#include "Engine/Core/Collections/Array.h"
#include "Engine/Core/ISerializable.h"
#include "Engine/Graphics/GPUResource.h"
#include "StageResult.h"
#include "Engine/Core/Types/Variant.h"

class RenderPipeline;
class RenderBuffers;
class IRenderPipelineDataProxy;
struct RenderPipelineViewpoint;
struct RenderPipelineShadowData;
struct RenderPipelineLightVisibility;
struct RenderPipelineGeometryVisibility;
struct RenderPipelineDrawCommands;
struct RenderPipelineWorldResources;
struct RenderPipelineViewSettings;
struct RenderPipelineDebugDrawData;

/// <summary>The resource kinds that can travel between compositor nodes.</summary>
API_ENUM() enum class RenderGraphResourceType
{
    RenderTarget = 0,
    Texture = 1,
    CubeTexture = 2,
    VolumeTexture = 3,
    Buffer = 4,
    DataProxies = 16,
    Viewpoint = 21,
    GBuffer = 22,
    Shadows = 23,
    ViewSettings = 24,
    WorldLighting = 25,
    DebugDraw = 26,
    LightVisibility = 27,
    GeometryVisibility = 28,
    SelectedGeometry = 30,
    DrawBatches = 31,
    Boolean = 32,
    Integer = 33,
    Float = 34,
};

/// <summary>Maps a typed graph port to a resource in the pipeline's shared pool.</summary>
API_STRUCT() struct FLAXENGINE_API RenderStageResource : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderStageResource);
    API_AUTO_SERIALIZATION();

    API_FIELD() String Name;
    API_FIELD() String DisplayName;
    API_FIELD() RenderGraphResourceType Type = RenderGraphResourceType::DataProxies;
    API_FIELD() String SharedResourceName;

    /// <summary>Pipeline-defined collection type for DataProxies ports. Empty accepts any proxy collection.</summary>
    API_FIELD() String TypeTag;

    bool MatchesGPUResource(const GPUResource* resource) const;
};

/// <summary>
/// Processes submitted visual data for a rendering stage.
/// </summary>
API_CLASS() class FLAXENGINE_API RenderPipelineStage : public ScriptingObject
{
    DECLARE_SCRIPTING_TYPE(RenderPipelineStage);
private:
    friend class RenderPipeline;
    String NameTag;
    Array<RenderStageResource> Inputs;
    Array<RenderStageResource> Outputs;
public:
    /// <summary>
    /// The runtime routing name, derived from its implementation type name for asset-created stages.
    /// </summary>
    API_PROPERTY() String GetNameTag() const;
public:
    virtual ~RenderPipelineStage() = default;

    /// <summary>Applies saved, stage-specific graph settings before declaring ports.</summary>
    API_FUNCTION() virtual void Configure(const String& settings) {}

    /// <summary>Declares the stage's resource ports before execution.</summary>
    API_FUNCTION() virtual void Init();

    /// <summary>Declares a required input with a stage-local name and a shared pool name.</summary>
    API_FUNCTION() bool AddInput(const String& name, RenderGraphResourceType type, const String& sharedResourceName, const String& typeTag = String::Empty);

    /// <summary>An unavailable producer may supply null/empty data to this input without skipping this stage.</summary>
    API_FUNCTION() virtual bool IsInputOptional(const String& name) const { return false; }

    /// <summary>Declares an output with a stage-local name and a shared pool name.</summary>
    API_FUNCTION() bool AddOutput(const String& name, RenderGraphResourceType type, const String& sharedResourceName, const String& typeTag = String::Empty);

    API_PROPERTY() const Array<RenderStageResource>& GetInputs() const { return Inputs; }
    API_PROPERTY() const Array<RenderStageResource>& GetOutputs() const { return Outputs; }

    /// <summary>Looks up an input by its local name. Returns null for missing or mismatched resources.</summary>
    API_FUNCTION() GPUResource* GetInputResource(const RenderPipeline* pipeline, const String& name) const;

    /// <summary>Looks up an output target that is already in the shared pool.</summary>
    API_FUNCTION() GPUResource* GetOutputResource(const RenderPipeline* pipeline, const String& name) const;

    /// <summary>Publishes a resource of the declared output type under the output's shared name.</summary>
    API_FUNCTION() bool SetOutputResource(RenderPipeline* pipeline, const String& name, GPUResource* resource);

    /// <summary>Reads the proxy collection declared by this input.</summary>
    Array<IRenderPipelineDataProxy*> GetInputDataProxies(const RenderPipeline* pipeline, const String& name) const;

    /// <summary>Returns borrowed proxies published by this stage's named output.</summary>
    virtual Array<IRenderPipelineDataProxy*> GetOutputDataProxies(const String& name) const { return {}; }

    /// <summary>Reads a borrowed GBuffer bundle owned by its producing stage.</summary>
    RenderBuffers* GetInputRenderBuffers(const RenderPipeline* pipeline, const String& name) const;
    virtual RenderBuffers* GetOutputRenderBuffers(const String& name, int32 viewpointIndex) const { return nullptr; }

    RenderPipelineDrawCommands* GetInputDrawCommands(const RenderPipeline* pipeline, const String& name) const;
    virtual RenderPipelineDrawCommands* GetOutputDrawCommands(const String& name, int32 view) const { return nullptr; }

    const RenderPipelineGeometryVisibility* GetInputGeometryVisibility(const RenderPipeline* pipeline, const String& name) const;
    virtual const RenderPipelineGeometryVisibility* GetOutputGeometryVisibility(const String& name, int32 viewpointIndex) const { return nullptr; }

    const RenderPipelineLightVisibility* GetInputLightVisibility(const RenderPipeline* pipeline, const String& name) const;
    virtual const RenderPipelineLightVisibility* GetOutputLightVisibility(const String& name, int32 viewpointIndex) const { return nullptr; }

    RenderPipelineShadowData* GetInputShadows(const RenderPipeline* pipeline, const String& name) const;
    virtual RenderPipelineShadowData* GetOutputShadows(const String& name, int32 viewpointIndex) const { return nullptr; }

    const RenderPipelineViewpoint* GetInputViewpoint(const RenderPipeline* pipeline, const String& name) const;

    /// <summary>Returns a borrowed GPU resource for the selected viewpoint.</summary>
    virtual GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const { return nullptr; }

    virtual const RenderPipelineViewpoint* GetOutputViewpoint(const String& name, int32 viewpointIndex) const { return nullptr; }

    /// <summary>Returns the number of views produced, or -1 for a stage that does not dispatch views.</summary>
    virtual int32 GetViewpointCount() const { return -1; }

    const RenderPipelineViewSettings* GetInputViewSettings(const RenderPipeline* pipeline, const String& name) const;
    const RenderPipelineWorldResources* GetInputWorldResources(const RenderPipeline* pipeline, const String& name) const;
    virtual const RenderPipelineViewSettings* GetOutputViewSettings(const String& name, int32 view) const { return nullptr; }
    virtual const RenderPipelineWorldResources* GetOutputWorldResources(const String& name, int32 view) const { return nullptr; }
    const RenderPipelineDebugDrawData* GetInputDebugDrawData(const RenderPipeline* pipeline, const String& name) const;
    virtual const RenderPipelineDebugDrawData* GetOutputDebugDrawData(const String& name, int32 view) const { return nullptr; }
    /// <summary>Reads a scalar pin. The fallback applies only to an unconnected pin.</summary>
    API_FUNCTION() Variant GetInputValue(const RenderPipeline* pipeline, const String& name, const Variant& fallback) const;
    virtual Variant GetOutputValue(const String& name) const { return Variant(); }
    virtual void OnBeginFrame(RenderPipeline* RefRenderPipeline);
    virtual StageResult Render(RenderPipeline* RefRenderPipeline);
    virtual void OnEndFrame(RenderPipeline* RefRenderPipeline);
};
