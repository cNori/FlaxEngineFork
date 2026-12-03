// Copyright (c) Wojciech Figat. All rights reserved.

#if COMPILE_WITH_MATERIAL_GRAPH

#include "MaterialGenerator.h"
#include "Engine/Visject/ShaderGraphUtilities.h"
#include "Engine/Platform/File.h"
#include "Engine/Platform/FileSystem.h"
#include "Engine/Graphics/Materials/MaterialShader.h"
#include "Engine/Graphics/Materials/MaterialShaderFeatures.h"
#include "Engine/Engine/Globals.h"
#include "Engine/Threading/Threading.h"

/// <summary>
/// Material shader source code template has special marks for generated code.
/// Each starts with '@' char and index of the mapped string.
/// </summary>
enum MaterialTemplateInputsMapping
{
    In_VersionNumber = 0,
    In_Constants = 1,
    In_ShaderResources = 2,
    In_Defines = 3,
    In_GetMaterialPS = 4,
    In_GetMaterialVS = 5,
    In_GetMaterialDS = 6,
    In_Includes = 7,
    In_Utilities = 8,
    In_Shaders = 9,

    In_MAX
};

/// <summary>
/// Material shader feature source code template has special marks for generated code. Each starts with '@' char and index of the mapped string.
/// </summary>
enum class FeatureTemplateInputsMapping
{
    Defines = 0,
    Includes = 1,
    Constants = 2,
    Resources = 3,
    Utilities = 4,
    Shaders = 5,
    MAX
};

struct FeatureData
{
    MaterialShaderFeature::GeneratorData Data;
    DateTime FileTime;
    String Inputs[(int32)FeatureTemplateInputsMapping::MAX];

    bool Init();
    void CheckReload();
};

namespace
{
    // Loaded and parsed features data cache
    Dictionary<StringAnsi, FeatureData> Features;
    CriticalSection FeaturesLock;
}

bool FeatureData::Init()
{
    // Load template file
    const String path = Globals::EngineContentFolder / TEXT("Editor/MaterialTemplates/") + Data.Template;
    String contents;
    if (File::ReadAllText(path, contents))
    {
        LOG(Error, "Cannot open file {0}", path);
        return true;
    }
    FileTime = FileSystem::GetFileLastEditTime(path);

    int32 i = 0;
    const int32 length = contents.Length();

    // Skip until input start
    for (; i < length; i++)
    {
        if (contents[i] == '@')
            break;
    }

    // Load all inputs
    do
    {
        // Parse input type
        i++;
        const int32 inIndex = contents[i++] - '0';
        ASSERT_LOW_LAYER(Math::IsInRange(inIndex, 0, (int32)FeatureTemplateInputsMapping::MAX - 1));

        // Read until next input start
        const Char* start = &contents[i];
        for (; i < length; i++)
        {
            const auto c = contents[i];
            if (c == '@')
                break;
        }
        const Char* end = contents.Get() + i;

        // Set input
        Inputs[inIndex].Set(start, (int32)(end - start));
    } while (i < length);

    return false;
}

void FeatureData::CheckReload()
{
#if COMPILE_WITH_DEV_ENV
    // Reload if template has been modified
    const String path = Globals::EngineContentFolder / TEXT("Editor/MaterialTemplates/") + Data.Template;
    if (FileTime < FileSystem::GetFileLastEditTime(path))
    {
        for (auto& e : Inputs)
            e.Clear();
        Init();
    }
#endif
}

MaterialValue MaterialGenerator::getUVs(VariantType::Float2, TEXT("input.TexCoord"));
MaterialValue MaterialGenerator::getTime(VariantType::Float, TEXT("TimeParam"));
MaterialValue MaterialGenerator::getScaledTime(VariantType::Float, TEXT("ScaledTimeParam"));
MaterialValue MaterialGenerator::getNormal(VariantType::Float3, TEXT("input.TBN[2]"));
MaterialValue MaterialGenerator::getNormalZero(VariantType::Float3, TEXT("float3(0, 0, 1)"));
MaterialValue MaterialGenerator::getVertexColor(VariantType::Float4, TEXT("GetVertexColor(input)"));

MaterialGenerator::MaterialGenerator()
{
    // Register per group type processing events
    // Note: index must match group id
    _perGroupProcessCall[1].Bind<MaterialGenerator, &MaterialGenerator::ProcessGroupMaterial>(this);
    _perGroupProcessCall[3].Bind<MaterialGenerator, &MaterialGenerator::ProcessGroupMath>(this);
    _perGroupProcessCall[5].Bind<MaterialGenerator, &MaterialGenerator::ProcessGroupTextures>(this);
    _perGroupProcessCall[6].Bind<MaterialGenerator, &MaterialGenerator::ProcessGroupParameters>(this);
    _perGroupProcessCall[7].Bind<MaterialGenerator, &MaterialGenerator::ProcessGroupTools>(this);
    _perGroupProcessCall[8].Bind<MaterialGenerator, &MaterialGenerator::ProcessGroupLayers>(this);
    _perGroupProcessCall[14].Bind<MaterialGenerator, &MaterialGenerator::ProcessGroupParticles>(this);
    _perGroupProcessCall[16].Bind<MaterialGenerator, &MaterialGenerator::ProcessGroupFunction>(this);
}

MaterialGenerator::~MaterialGenerator()
{
    _layers.ClearDelete();
}

bool MaterialGenerator::Generate(WriteStream& source, MaterialInfo& materialInfo, BytesContainer& parametersData)
{
    ASSERT_LOW_LAYER(_layers.Count() > 0);

    // These flags describe generated code, not editable material settings.
    // Recompute them after a node is disconnected or removed.
    const auto derivedFeatures = MaterialFeaturesFlags::MaterialRayQueries | MaterialFeaturesFlags::MaterialAOV | MaterialFeaturesFlags::LightProfile | MaterialFeaturesFlags::WorldOutput | MaterialFeaturesFlags::WireframeNode | MaterialFeaturesFlags::LightInfoColor | MaterialFeaturesFlags::LightInfoPower | MaterialFeaturesFlags::LightInfoPosition | MaterialFeaturesFlags::SceneTime;
    materialInfo.FeaturesFlags &= ~derivedFeatures;
    for (auto* layer : _layers)
        layer->FeaturesFlags &= ~derivedFeatures;

    String inputs[In_MAX];
    Array<StringAnsiView, FixedAllocation<8>> features;

    // Setup and prepare layers
    _unsupportedInput = false;
    _repeatStack.Clear();
    _utilityBundles.Clear();
    _utilityClosures.Clear();
    _utilityCalls.Clear();
    _writer.Clear();
    _includes.Clear();
    _structureDefinitions.Clear();
    _callStack.Clear();
    _parameters.Clear();
    _localIndex = 0;
    _vsToPsInterpolants.Clear();
    _treeLayer = nullptr;
    _graphStack.Clear();
    for (int32 i = 0; i < _layers.Count(); i++)
    {
        auto layer = _layers[i];

        // Prepare
        layer->Prepare();
        int outputs=0;
        for(auto& node:layer->Graph.Nodes)
            if(node.Type==MATERIAL_OUTPUT_NODE_TYPE||node.Type==GRAPH_NODE_MAKE_TYPE(1,2426)||node.Type==GRAPH_NODE_MAKE_TYPE(1,2428))outputs++;
        if(outputs!=1){OnError(layer->Root,nullptr,TEXT("A material graph must contain exactly one Material, World or Light Output. Use its Output kind selector."));return true;}
        if(layer->Root->Values.Count()>2&&((int32)layer->Root->Values[2]<0||(int32)layer->Root->Values[2]>2))
        {OnError(layer->Root,nullptr,TEXT("Invalid output kind."));return true;}
        prepareLayer(_layers[i], true);

        // Assign layer variable name for initial layers
        layer->Usage[0].VarName = TEXT("material");
        if (i != 0)
            layer->Usage[0].VarName += StringUtils::ToString(i);
    }
    inputs[In_VersionNumber] = StringUtils::ToString(MATERIAL_GRAPH_VERSION);

    // Cache data
    MaterialLayer* baseLayer = GetRootLayer();
    auto* baseNode = baseLayer->Root;
    _treeLayerVarName = baseLayer->GetVariableName(nullptr);
    _treeLayer = baseLayer;
    _graphStack.Add(&_treeLayer->Graph);
    if (baseLayer->Domain == MaterialDomain::Surface && baseNode->Type == MATERIAL_OUTPUT_NODE_TYPE &&
        (!baseNode->TryGetBox(15) || !baseNode->GetBox(15)->HasConnection()))
    {
        Array<Node*> pending, visited;
        pending.Add(baseNode);
        while (pending.HasItems())
        {
            auto* current = pending.Pop();
            if (visited.Contains(current)) continue;
            visited.Add(current);
            if (current->Type == GRAPH_NODE_MAKE_TYPE(1, 2011))
            {
                materialInfo.Domain = baseLayer->Domain = MaterialDomain::Particle;
                break;
            }
            for (auto& socket : current->Boxes)
                for (auto* connection : socket.Connections)
                    pending.Add(connection->GetParent<Node>());
        }
    }
    if(EnumHasAnyFlags(baseLayer->FeaturesFlags,MaterialFeaturesFlags::WorldOutput))
    {
        materialInfo.Domain=MaterialDomain::Surface;
        materialInfo.FeaturesFlags|=MaterialFeaturesFlags::WorldOutput;
    }
    const bool lightProfile = EnumHasAnyFlags(baseLayer->FeaturesFlags, MaterialFeaturesFlags::LightProfile);
    if (lightProfile)
    {
        materialInfo.Domain = MaterialDomain::Surface;
        materialInfo.FeaturesFlags |= MaterialFeaturesFlags::LightProfile;
        // A light emits radiance. Lit closures would depend recursively on the
        // scene lighting, which is not available during a cached profile bake.
        Array<Node*> pending, visited;
        pending.Add(baseNode);
        while(pending.HasItems())
        {
            auto* node=pending.Pop();
            if(visited.Contains(node))continue;
            visited.Add(node);
            if(node!=baseNode&&node->GroupID==1&&((node->TypeID>=2401&&node->TypeID<=2419)||node->TypeID==60||node->TypeID==54||node->TypeID==2421||node->TypeID==64))
            {
                OnError(node,nullptr,TEXT("Light Output requires emission/unlit shaders, not a surface-lighting closure."));
                return true;
            }
            for(auto& socket:node->Boxes)if(socket.ID<64||socket.ID==127)
                for(auto* connection:socket.Connections)pending.Add(connection->GetParent<Node>());
        }
    }
    _volumeOutput = baseLayer->Domain == MaterialDomain::VolumeParticle;
    const MaterialGraphBox* layerInputBox = baseLayer->Root->TryGetBox(baseLayer->Root->Type == MATERIAL_OUTPUT_NODE_TYPE && baseLayer->Domain == MaterialDomain::VolumeParticle ? 15 : 0);
    const bool isLayered = layerInputBox && layerInputBox->HasConnection();
    const bool surfaceOutput = baseNode->Type == MATERIAL_OUTPUT_NODE_TYPE;
    const bool separateGeometry = surfaceOutput && (baseNode->Values.IsEmpty() || (bool)baseNode->Values[0]);
    const bool legacyDisplacement = surfaceOutput && baseNode->Values.Count() > 1 && (bool)baseNode->Values[1];

    if (surfaceOutput && layerInputBox && layerInputBox->HasConnection())
    {
        ResolveShaderDeclaration(layerInputBox->FirstConnection(), materialInfo);
        baseLayer->BlendMode = materialInfo.BlendMode;
        baseLayer->ShadingModel = materialInfo.ShadingModel;
    }

    _extendedLighting = false;
    _extendedRayQueries = false;
    _lightEvaluationContext = false;

    // Initialize features
#define ADD_FEATURE(type) \
    { \
        StringAnsiView typeName(#type, ARRAY_COUNT(#type) - 1); \
        features.Add(typeName); \
        if (!Features.ContainsKey(typeName)) \
        { \
            ScopeLock lock(FeaturesLock); \
            auto& feature = Features[typeName]; \
            type::Generate(feature.Data); \
            if (feature.Init()) \
                return true; \
        } else if (COMPILE_WITH_DEV_ENV) Features[typeName].CheckReload(); \
    }
    const bool isOpaque = materialInfo.BlendMode == MaterialBlendMode::Opaque;
    switch (baseLayer->Domain)
    {
    case MaterialDomain::Surface:
        if (materialInfo.TessellationMode != TessellationMethod::None)
            ADD_FEATURE(TessellationFeature);
        if (isOpaque)
            ADD_FEATURE(MotionVectorsFeature);
        if (isOpaque)
            ADD_FEATURE(LightmapFeature);
        if (isOpaque)
            ADD_FEATURE(DeferredShadingFeature);
        if (!isOpaque && (materialInfo.FeaturesFlags & MaterialFeaturesFlags::DisableDistortion) == MaterialFeaturesFlags::None)
            ADD_FEATURE(DistortionFeature);
        if (!isOpaque && EnumHasAnyFlags(materialInfo.FeaturesFlags, MaterialFeaturesFlags::GlobalIllumination))
        {
            ADD_FEATURE(GlobalIlluminationFeature);

            // SDF Reflections is only valid when both GI and SSR are enabled
            if (EnumHasAnyFlags(materialInfo.FeaturesFlags, MaterialFeaturesFlags::ScreenSpaceReflections))
                ADD_FEATURE(SDFReflectionsFeature);
        }
        if (materialInfo.BlendMode != MaterialBlendMode::Opaque || materialInfo.ShadingModel == MaterialShadingModel::CustomLit)
            ADD_FEATURE(ForwardShadingFeature);
        break;
    case MaterialDomain::Terrain:
        if (materialInfo.TessellationMode != TessellationMethod::None)
            ADD_FEATURE(TessellationFeature);
        ADD_FEATURE(LightmapFeature);
        ADD_FEATURE(DeferredShadingFeature);
        break;
    case MaterialDomain::Particle:
        if (!isOpaque && (materialInfo.FeaturesFlags & MaterialFeaturesFlags::DisableDistortion) == MaterialFeaturesFlags::None)
            ADD_FEATURE(DistortionFeature);
        if (!isOpaque && EnumHasAnyFlags(materialInfo.FeaturesFlags, MaterialFeaturesFlags::GlobalIllumination))
            ADD_FEATURE(GlobalIlluminationFeature);
        ADD_FEATURE(ForwardShadingFeature);
        break;
    case MaterialDomain::Deformable:
        if (materialInfo.TessellationMode != TessellationMethod::None)
            ADD_FEATURE(TessellationFeature);
        if (isOpaque)
            ADD_FEATURE(DeferredShadingFeature);
        if (!isOpaque && (materialInfo.FeaturesFlags & MaterialFeaturesFlags::DisableDistortion) == MaterialFeaturesFlags::None)
            ADD_FEATURE(DistortionFeature);
        if (!isOpaque)
            ADD_FEATURE(ForwardShadingFeature);
        break;
    default:
        break;
    }
#undef ADD_FEATURE

    // Check if material is using special features and update the metadata flags
    if (!isLayered || surfaceOutput)
    {
        baseLayer->UpdateFeaturesFlags();
    }

    // Pixel Shader
    _treeType = MaterialTreeType::PixelShader;
    _shaderResults.Clear();
    _temporaryValues.Clear();
    _loopIndices.Clear();
    _temporaryGraph = nullptr;
    Value materialVarPS;
    if (isLayered)
    {
        materialVarPS = eatBox(baseNode, layerInputBox->FirstConnection());
    }
    else
    {
        materialVarPS = Value(VariantType::Void, baseLayer->GetVariableName(nullptr));
        _writer.Write(TEXT("\tMaterial {0} = (Material)0;\n"), materialVarPS.Value);
        if (baseLayer->Domain == MaterialDomain::Surface || baseLayer->Domain == MaterialDomain::Terrain || baseLayer->Domain == MaterialDomain::Particle || baseLayer->Domain == MaterialDomain::Deformable)
        {
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Emissive);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Normal);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Color);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Metalness);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Specular);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::AmbientOcclusion);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Roughness);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Opacity);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Refraction);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::SubsurfaceColor);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Mask);
        }
        else if (baseLayer->Domain == MaterialDomain::Decal)
        {
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Emissive);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Normal);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Color);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Metalness);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Specular);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Roughness);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Opacity);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Mask);

            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::AmbientOcclusion);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Refraction);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::SubsurfaceColor);
        }
        else if (baseLayer->Domain == MaterialDomain::PostProcess)
        {
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Emissive);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Opacity);

            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Normal);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Color);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Metalness);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Specular);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::AmbientOcclusion);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Roughness);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Refraction);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Mask);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::SubsurfaceColor);
        }
        else if (baseLayer->Domain == MaterialDomain::GUI)
        {
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Emissive);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Opacity);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Mask);

            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Normal);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Color);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Metalness);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Specular);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::AmbientOcclusion);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Roughness);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Refraction);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::SubsurfaceColor);
        }
        else if (baseLayer->Domain == MaterialDomain::VolumeParticle)
        {
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Emissive);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Opacity);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Mask);
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::Color);

            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Normal);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Metalness);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Specular);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::AmbientOcclusion);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Roughness);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::Refraction);
            eatMaterialGraphBoxWithDefault(baseLayer, MaterialGraphBoxes::SubsurfaceColor);
        }
        else
        {
            CRASH;
        }
    }
    {
        if(!lightProfile&&WriteBlenderOutputs(baseLayer,materialVarPS))materialInfo.FeaturesFlags|=MaterialFeaturesFlags::MaterialAOV;
        // Flip normal for inverted triangles (used by two sided materials)
        _writer.Write(TEXT("\t{0}.TangentNormal *= input.TwoSidedSign;\n"), materialVarPS.Value);

        // Normalize and transform to world space if need to
        _writer.Write(TEXT("\t{0}.TangentNormal = normalize({0}.TangentNormal);\n"), materialVarPS.Value);
        if (EnumHasAllFlags(baseLayer->FeaturesFlags, MaterialFeaturesFlags::InputWorldSpaceNormal))
        {
            _writer.Write(TEXT("\t{0}.WorldNormal = {0}.TangentNormal;\n"), materialVarPS.Value);
            _writer.Write(TEXT("\t{0}.TangentNormal = normalize(TransformWorldVectorToTangent(input, {0}.WorldNormal));\n"), materialVarPS.Value);
        }
        else
        {
            _writer.Write(TEXT("\t{0}.WorldNormal = normalize(TransformTangentVectorToWorld(input, {0}.TangentNormal));\n"), materialVarPS.Value);
        }

        // Clamp values
        _writer.Write(TEXT("\t{0}.Metalness = saturate({0}.Metalness);\n"), materialVarPS.Value);
        _writer.Write(TEXT("\t{0}.Roughness = max(0.04, {0}.Roughness);\n"), materialVarPS.Value);
        _writer.Write(TEXT("\t{0}.AO = saturate({0}.AO);\n"), materialVarPS.Value);
        _writer.Write(TEXT("\t{0}.Opacity = saturate({0}.Opacity);\n"), materialVarPS.Value);

        if ((baseLayer->Domain == MaterialDomain::Surface || baseLayer->Domain == MaterialDomain::Terrain ||
             baseLayer->Domain == MaterialDomain::Particle || baseLayer->Domain == MaterialDomain::Deformable) &&
            EnumHasAllFlags(materialInfo.FeaturesFlags, MaterialFeaturesFlags::MaterialSettings | MaterialFeaturesFlags::DitheredTransparency))
        {
            _writer.Write(TEXT("#if MATERIAL_MASKED\n"));
            _writer.Write(TEXT("\tif (ViewPadding0 < 0.5)\n\t{{\n\t    clip({0}.Mask * {0}.Opacity - MaterialDitherThreshold(input.SvPosition.xy, input.WorldPosition));\n\t    {0}.Mask = 1;\n\t    {0}.Opacity = 1;\n\t}}\n"), materialVarPS.Value);
            _writer.Write(TEXT("#endif\n"));
        }
        // Return result
        _writer.Write(TEXT("\treturn {0};"), materialVarPS.Value);
    }
    inputs[In_GetMaterialPS] = _writer.ToString();
    _writer.Clear();
    clearCache();

    // Volume is a separate shader result. It shares declared parameters/resources,
    // but never inherits surface alpha clipping, normal processing or density clamps.
    String volumeShader;
    {
        _volumeOutput = true;
        _treeType = MaterialTreeType::PixelShader;
        _shaderResults.Clear();
        _temporaryValues.Clear();
        _loopIndices.Clear();
        _temporaryGraph = nullptr;
        baseLayer->Usage[0].VarName = TEXT("material");
        _treeLayerVarName = baseLayer->Usage[0].VarName;
        const auto* volume = surfaceOutput ? baseNode->TryGetBox(15) : nullptr;
        if (volume && volume->HasConnection())
        {
            const auto result = eatBox(baseNode, volume->FirstConnection());
            _writer.Write(TEXT("\treturn {0};\n"), result.Value);
        }
        else if (!surfaceOutput && baseLayer->Domain == MaterialDomain::VolumeParticle)
        {
            _writer.Write(TEXT("\treturn GetMaterialPS(input);\n"));
        }
        else
        {
            const auto empty = writeLocal(Value::InitForZero(ValueType::Void), baseNode);
            WriteShaderDefaults(empty, true);
            _writer.Write(TEXT("\treturn {0};\n"), empty.Value);
        }
        const String volumeBody = _writer.ToString();
        // Object/Generated coordinates belong to the combined emitter volume.
        // Only Particle Info (or an opaque custom helper) requires evaluating
        // and blending the material separately for particle identities.
        String dependencyBody = volumeBody;
        for (const Char* helper : {TEXT("GetObjectPosition(input)"), TEXT("GetObjectScale(input)"), TEXT("GetObjectSize(input)"), TEXT("GetPerInstanceRandom(input)"), TEXT("GetVertexColor(input)")})
            dependencyBody.Replace(helper, TEXT(""));
        const bool instanceDependent = dependencyBody.Contains(TEXT("GetParticle")) || dependencyBody.Contains(TEXT("input.Particle")) ||
            dependencyBody.Contains(TEXT("input,")) || dependencyBody.Contains(TEXT("input)"));
        volumeShader = String::Format(TEXT("#define MATERIAL_VOLUME_INSTANCE_INVARIANT {0}\n"), instanceDependent ? 0 : 1) +
            TEXT("Material GetMaterialVolumePS(MaterialInput input)\n{\n") + volumeBody + TEXT("}\n");
        _writer.Clear();
        clearCache();
        _volumeOutput = false;
    }

    // Domain Shader
    _treeType = MaterialTreeType::DomainShader;
    _shaderResults.Clear();
    _temporaryValues.Clear();
    _loopIndices.Clear();
    _temporaryGraph = nullptr;
    if (isLayered && !separateGeometry)
    {
        const Value layer = eatBox(baseNode, layerInputBox->FirstConnection());
        _writer.Write(TEXT("\treturn {0};"), layer.Value);
    }
    else
    {
        _writer.Write(TEXT("\tMaterial material = (Material)0;\n"));
        eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::WorldDisplacement);
        _writer.Write(TEXT("\treturn material;"));
    }
    inputs[In_GetMaterialDS] = _writer.ToString();
    _writer.Clear();
    clearCache();

    // Vertex Shader
    _treeType = MaterialTreeType::VertexShader;
    _shaderResults.Clear();
    _temporaryValues.Clear();
    _loopIndices.Clear();
    _temporaryGraph = nullptr;
    if (isLayered && !separateGeometry)
    {
        const Value layer = eatBox(baseNode, layerInputBox->FirstConnection());
        _writer.Write(TEXT("\treturn {0};"), layer.Value);
    }
    else
    {
        _writer.Write(TEXT("\tMaterial material = (Material)0;\n"));
        if (surfaceOutput && !legacyDisplacement && baseLayer->Root->GetBox(13)->HasConnection() && materialInfo.TessellationMode == TessellationMethod::None)
            eatMaterialGraphBox(_treeLayerVarName, baseLayer->Root->GetBox(13), MaterialGraphBoxes::PositionOffset);
        else
            eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::PositionOffset);
        eatMaterialGraphBox(baseLayer, MaterialGraphBoxes::TessellationMultiplier);
        for (int32 i = 0; i < _vsToPsInterpolants.Count(); i++)
        {
            const auto value = tryGetValue(_vsToPsInterpolants[i], Value::Zero).AsFloat4().Value;
            _writer.Write(TEXT("\tmaterial.CustomVSToPS[{0}] = {1};\n"), i, value);
        }
        _writer.Write(TEXT("\treturn material;"));
    }
    inputs[In_GetMaterialVS] = _writer.ToString();
    _writer.Clear();
    clearCache();

    // Update material usage based on material generator outputs
    const auto outputMask = MaterialUsageFlags::SurfaceOutput | MaterialUsageFlags::VolumeOutput |
        MaterialUsageFlags::DisplacementOutput | MaterialUsageFlags::ExplicitOutputs;
    materialInfo.UsageFlags = baseLayer->UsageFlags & ~outputMask;
    if (surfaceOutput)
    {
        materialInfo.UsageFlags |= MaterialUsageFlags::ExplicitOutputs;
        const auto connected = [&](int32 pin)
        {
            const auto* input = baseNode->TryGetBox(pin);
            return input && input->HasConnection();
        };
        if (connected(0)) materialInfo.UsageFlags |= MaterialUsageFlags::SurfaceOutput;
        if (connected(15)) materialInfo.UsageFlags |= MaterialUsageFlags::VolumeOutput;
        if (connected(13)) materialInfo.UsageFlags |= MaterialUsageFlags::DisplacementOutput;
    }

    // Find all Custom Global Code nodes
    Array<const MaterialGraph::Node*, InlinedAllocation<8>> customGlobalCodeNodes;
    Array<Graph*, InlinedAllocation<8>> graphs;
    _functions.GetValues(graphs);
    for (MaterialLayer* layer : _layers)
        graphs.Add(&layer->Graph);
    for (Graph* graph : graphs)
    {
        for (MaterialGraph::Node& node : graph->Nodes)
        {
            if (node.Type == GRAPH_NODE_MAKE_TYPE(1, 38) && (bool)node.Values[1])
            {
                if (node.Values.Count() == 2)
                    node.Values.Add(In_Utilities); // Upgrade old node data
                customGlobalCodeNodes.Add(&node);
            }
        }
    }

#define WRITE_FEATURES(input) FeaturesLock.Lock(); for (auto f : features) _writer.Write(Features[f].Inputs[(int32)FeatureTemplateInputsMapping::input]); FeaturesLock.Unlock();
    if (_extendedLighting)
    {
        materialInfo.ShadingModel = baseLayer->ShadingModel = MaterialShadingModel::CustomLit;
        const StringAnsiView featureName("ForwardShadingFeature");
        if (!features.Contains(featureName))
        {
            features.Add(featureName);
            ScopeLock lock(FeaturesLock);
            if (!Features.ContainsKey(featureName))
            {
                auto& feature = Features[featureName];
                ForwardShadingFeature::Generate(feature.Data);
                if (feature.Init()) return true;
            }
        }
    }

    if(_extendedRayQueries)
    {
        materialInfo.FeaturesFlags|=MaterialFeaturesFlags::MaterialRayQueries;
        const StringAnsiView featureName("SDFReflectionsFeature");
        if(!features.Contains(featureName))
        {
            features.Add(featureName);ScopeLock lock(FeaturesLock);
            if(!Features.ContainsKey(featureName)){auto& feature=Features[featureName];SDFReflectionsFeature::Generate(feature.Data);if(feature.Init())return true;}
        }
    }
    // Defines
    {
        for (const auto& node : baseLayer->Graph.Nodes)
            if (node.Type == GRAPH_NODE_MAKE_TYPE(1, 2095) && node.Values.Count() > 7 && (bool)node.Values[7])
                _writer.Write(TEXT("#define MATERIAL_TEXTURE_BAKE 1\n"));
        if(EnumHasAnyFlags(baseLayer->FeaturesFlags,MaterialFeaturesFlags::WireframeNode))
        {
            materialInfo.FeaturesFlags|=MaterialFeaturesFlags::WireframeNode;
            _writer.Write(TEXT("#define MATERIAL_WIREFRAME_NODE 1\n"));
        }
        const auto lightInfoFlags=MaterialFeaturesFlags::LightInfoColor|MaterialFeaturesFlags::LightInfoPower|MaterialFeaturesFlags::LightInfoPosition|MaterialFeaturesFlags::SceneTime;
        materialInfo.FeaturesFlags |= baseLayer->FeaturesFlags & lightInfoFlags;
        if(lightProfile) _writer.Write(TEXT("#define MATERIAL_LIGHT_PROFILE 1\n"));
        if (_extendedLighting) _writer.Write(TEXT("#define MATERIAL_NODE_CLOSURES 1\n"));
        if (_extendedRayQueries) _writer.Write(TEXT("#define MATERIAL_RAY_QUERIES 1\n"));
        _writer.Write(TEXT("#define MATERIAL_MASK_THRESHOLD ({0})\n"), baseLayer->MaskThreshold);
        _writer.Write(TEXT("#define CUSTOM_VERTEX_INTERPOLATORS_COUNT ({0})\n"), _vsToPsInterpolants.Count());
        _writer.Write(TEXT("#define MATERIAL_OPACITY_THRESHOLD ({0})\n"), baseLayer->OpacityThreshold);
        if (materialInfo.BlendMode != MaterialBlendMode::Opaque && !(materialInfo.FeaturesFlags & MaterialFeaturesFlags::DisableReflections) && EnumHasAnyFlags(materialInfo.FeaturesFlags, MaterialFeaturesFlags::ScreenSpaceReflections))
        {
            // Inject depth and color buffers for Screen Space Reflections used by transparent material
            auto sceneDepthTexture = findOrAddSceneTexture(MaterialSceneTextures::SceneDepth);
            auto sceneColorTexture = findOrAddSceneTexture(MaterialSceneTextures::SceneColor);
            _writer.Write(TEXT("#define MATERIAL_REFLECTIONS_SSR_DEPTH ({0})\n"), sceneDepthTexture.ShaderName);
            _writer.Write(TEXT("#define MATERIAL_REFLECTIONS_SSR_COLOR ({0})\n"), sceneColorTexture.ShaderName);
        }
        WRITE_FEATURES(Defines);
        WriteCustomGlobalCode(customGlobalCodeNodes, In_Defines);
        inputs[In_Defines] = _writer.ToString();
        _writer.Clear();
    }

    // Includes
    {
        for (auto& include : _includes)
            _writer.Write(TEXT("#include \"{0}\"\n"), include.Item);
        if(lightProfile) _writer.Write(TEXT("META_CB_BEGIN(3, LightProfileContext)\nfloat3 ProfileLightColor;\nfloat ProfileLightPower;\nfloat3 ProfileLightPosition;\nfloat ProfileLightPadding;\nMETA_CB_END\n"));
        WRITE_FEATURES(Includes);
        WriteCustomGlobalCode(customGlobalCodeNodes, In_Includes);
        inputs[In_Includes] = _writer.ToString();
        _writer.Clear();
    }

    // Constants
    {
        WRITE_FEATURES(Constants);
        if (_parameters.HasItems())
            ShaderGraphUtilities::GenerateShaderConstantBuffer(_writer, _parameters);
        WriteCustomGlobalCode(customGlobalCodeNodes, In_Constants);
        inputs[In_Constants] = _writer.ToString();
        _writer.Clear();
    }

    // Resources
    {
        int32 srv = 0, sampler = GPU_STATIC_SAMPLERS_COUNT;
        switch (baseLayer->Domain)
        {
        case MaterialDomain::Surface:
            srv = EnumHasAnyFlags(materialInfo.GetOutputFlags(), MaterialOutputFlags::Volume) ? 3 : 2; // Volume reserves t2 for its mesh SDF.
            break;
        case MaterialDomain::Decal:
            srv = 2; // Depth buffer + Stencil buffer
            break;
        case MaterialDomain::Terrain:
            srv = 3; // Heightmap + 2 splatmaps
            break;
        case MaterialDomain::Particle:
            srv = 2; // Particles data + Sorted indices/Ribbon segments
            break;
        case MaterialDomain::Deformable:
            srv = 1; // Mesh deformation buffer
            break;
        case MaterialDomain::VolumeParticle:
            srv = 1; // Particles data
            break;
        }
        for (auto f : features)
        {
            // Process SRV slots used in template
            const auto& text = Features[f].Inputs[(int32)FeatureTemplateInputsMapping::Resources];
            const Char* str = text.Get();
            int32 prevIdx = 0, idx = 0;
            while (true)
            {
                idx = text.Find(TEXT("__SRV__"), StringSearchCase::CaseSensitive, prevIdx);
                if (idx == -1)
                    break;
                int32 len = idx - prevIdx;
                _writer.Write(StringView(str, len));
                str += len;
                _writer.Write(StringUtils::ToString(srv));
                srv++;
                str += ARRAY_COUNT("__SRV__") - 1;
                prevIdx = idx + ARRAY_COUNT("__SRV__") - 1;
            }
            _writer.Write(StringView(str));
        }
        if (_parameters.HasItems())
        {
            auto error = ShaderGraphUtilities::GenerateShaderResources(_writer, _parameters, srv);
            if (!error)
                error = ShaderGraphUtilities::GenerateSamplers(_writer, _parameters, sampler);
            if (error)
            {
                OnError(nullptr, nullptr, error);
                return true;
            }
        }
        WriteCustomGlobalCode(customGlobalCodeNodes, In_ShaderResources);
        inputs[In_ShaderResources] = _writer.ToString();
        _writer.Clear();
    }

    // Utilities
    {
        WRITE_FEATURES(Utilities);
        for (const auto& structure : _structureDefinitions) _writer.Write(structure.Value);
        if (_extendedLighting)
        {
            String lighting;
            if (File::ReadAllText(Globals::EngineContentFolder / TEXT("Editor/MaterialTemplates/ExtendedLighting.hlsl"), lighting)) return true;
            _writer.Write(lighting);
        }
        WriteCustomGlobalCode(customGlobalCodeNodes, In_Utilities);
        inputs[In_Utilities] = _writer.ToString();
        _writer.Clear();
    }

    // Shaders
    {
        _writer.Write(volumeShader);
        if (materialInfo.Domain == MaterialDomain::Surface && EnumHasAnyFlags(materialInfo.GetOutputFlags(), MaterialOutputFlags::Volume))
        {
            // Shader metadata is parsed from the material source, not HLSL
            // includes. Inline entry points just like the other feature templates.
            String volumeTemplate;
            const String path = Globals::EngineContentFolder / TEXT("Editor/MaterialTemplates/MaterialVolume.shader");
            if (File::ReadAllText(path, volumeTemplate))
            {
                LOG(Error, "Cannot open file {0}", path);
                return true;
            }
            _writer.Write(volumeTemplate);
        }
        WRITE_FEATURES(Shaders);
        WriteCustomGlobalCode(customGlobalCodeNodes, In_Shaders);
        inputs[In_Shaders] = _writer.ToString();
        _writer.Clear();
    }

    // Bake entry points are appended only to isolated temporary bake materials.
    // The shader metadata parser does not use HLSL conditional compilation to hide entry points.
    for (const auto& node : baseLayer->Graph.Nodes)
    {
        if (node.Type != GRAPH_NODE_MAKE_TYPE(1, 2095) || node.Values.Count() <= 7 || !(bool)node.Values[7]) continue;
        String bakeTemplate;
        if (materialInfo.Domain != MaterialDomain::Surface || File::ReadAllText(Globals::EngineContentFolder / TEXT("Editor/MaterialTemplates/TextureBake.shader"), bakeTemplate)) return true;
        inputs[In_Shaders] += bakeTemplate;
        break;
    }

    if(EnumHasAnyFlags(materialInfo.FeaturesFlags,MaterialFeaturesFlags::WireframeNode))
    {
        String wireframeTemplate;
        if(File::ReadAllText(Globals::EngineContentFolder / TEXT("Editor/MaterialTemplates/MaterialWireframe.shader"),wireframeTemplate))return true;
        inputs[In_Shaders]+=wireframeTemplate;
    }
    if(lightProfile)
    {
        String profileTemplate;
        if(File::ReadAllText(Globals::EngineContentFolder / TEXT("Editor/MaterialTemplates/LightProfile.shader"),profileTemplate))return true;
        inputs[In_Shaders] += profileTemplate;
    }

    // Unsupported renderer inputs must not produce a usable shader with recovery values.
    if (_unsupportedInput)
    {
        parametersData.Release();
        return true;
    }

    // Save material parameters data
    if (_parameters.HasItems())
        MaterialParams::Save(parametersData, &_parameters);
    else
        parametersData.Release();
    _parameters.Clear();

    // Create source code
    {
        // Open template file
        String path = Globals::EngineContentFolder / TEXT("Editor/MaterialTemplates/");
        switch (materialInfo.Domain)
        {
        case MaterialDomain::Surface:
            path /= TEXT("Surface.shader");
            break;
        case MaterialDomain::PostProcess:
            path /= TEXT("PostProcess.shader");
            break;
        case MaterialDomain::GUI:
            path /= TEXT("GUI.shader");
            break;
        case MaterialDomain::Decal:
            path /= TEXT("Decal.shader");
            break;
        case MaterialDomain::Terrain:
            path /= TEXT("Terrain.shader");
            break;
        case MaterialDomain::Particle:
            path /= TEXT("Particle.shader");
            break;
        case MaterialDomain::Deformable:
            path /= TEXT("Deformable.shader");
            break;
        case MaterialDomain::VolumeParticle:
            path /= TEXT("VolumeParticle.shader");
            break;
        default:
            LOG(Warning, "Unknown material domain.");
            return true;
        }
        auto file = FileReadStream::Open(path);
        if (file == nullptr)
        {
            LOG(Error, "Cannot open file {0}", path);
            return true;
        }

        // Format template
        const uint32 length = file->GetLength();
        Array<char> tmp;
        for (uint32 i = 0; i < length; i++)
        {
            char c = file->ReadByte();

            if (c != '@')
            {
                source.WriteByte(c);
            }
            else
            {
                i++;
                int32 inIndex = file->ReadByte() - '0';
                ASSERT_LOW_LAYER(Math::IsInRange(inIndex, 0, In_MAX - 1));

                const String& in = inputs[inIndex];
                if (in.Length() > 0)
                {
                    tmp.EnsureCapacity(in.Length() + 1, false);
                    StringUtils::ConvertUTF162ASCII(*in, tmp.Get(), in.Length());
                    source.WriteBytes(tmp.Get(), in.Length());
                    tmp.Clear();
                }
            }
        }

        // Close file
        Delete(file);

        // Ensure to have null-terminated source code
        source.WriteByte(0);
    }

    return false;
}

void MaterialGenerator::clearCache()
{
    for (int32 i = 0; i < _layers.Count(); i++)
        _layers[i]->ClearCache();
    for (auto& e : _functions)
    {
        for (auto& node : e.Value->Nodes)
        {
            for (int32 j = 0; j < node.Boxes.Count(); j++)
                node.Boxes[j].Cache.Clear();
        }
    }
    _ddx = Value();
    _ddy = Value();
    _cameraVector = Value();
}

void MaterialGenerator::writeBlending(MaterialGraphBoxes box, Value& result, const Value& bottom, const Value& top, const Value& alpha)
{
    const auto& boxInfo = GetMaterialRootNodeBox(box);
    _writer.Write(TEXT("\t{0}.{1} = lerp({2}.{1}, {3}.{1}, {4});\n"), result.Value, boxInfo.SubName, bottom.Value, top.Value, alpha.Value);
    if (box == MaterialGraphBoxes::Normal)
    {
        _writer.Write(TEXT("\t{0}.{1} = normalize({0}.{1});\n"), result.Value, boxInfo.SubName);
    }
}

SerializedMaterialParam* MaterialGenerator::findParam(const Guid& id, MaterialLayer* layer)
{
    // Use per material layer params mapping
    return findParam(layer->GetMappedParamId(id));
}

MaterialGraphParameter* MaterialGenerator::findGraphParam(const Guid& id)
{
    MaterialGraphParameter* result = nullptr;

    for (int32 i = 0; i < _layers.Count(); i++)
    {
        result = _layers[i]->Graph.GetParameter(id);
        if (result)
            break;
    }

    return result;
}

void MaterialGenerator::createGradients(Node* caller)
{
    if (_ddx.IsInvalid())
        _ddx = writeLocal(VariantType::Float2, TEXT("ddx(input.TexCoord.xy)"), caller);
    if (_ddy.IsInvalid())
        _ddy = writeLocal(VariantType::Float2, TEXT("ddy(input.TexCoord.xy)"), caller);
}

MaterialGenerator::Value MaterialGenerator::getCameraVector(Node* caller)
{
    if (_cameraVector.IsInvalid())
        _cameraVector = writeLocal(VariantType::Float3, TEXT("normalize(ViewPos.xyz - input.WorldPosition.xyz)"), caller);
    return _cameraVector;
}

void MaterialGenerator::eatMaterialGraphBox(String& layerVarName, MaterialGraphBox* nodeBox, MaterialGraphBoxes box)
{
    // Cache data
    auto& boxInfo = GetMaterialRootNodeBox(box);

    // Get value
    const auto value = Value::Cast(tryGetValue(nodeBox, boxInfo.DefaultValue), boxInfo.DefaultValue.Type);

    // Write formatted value
    _writer.WriteLine(TEXT("\t{0}.{1} = {2};"), layerVarName, boxInfo.SubName, value.Value);
}

void MaterialGenerator::eatMaterialGraphBox(MaterialLayer* layer, MaterialGraphBoxes box)
{
    auto& boxInfo = GetMaterialRootNodeBox(box);
    const auto nodeBox = layer->Root->TryGetBox(boxInfo.ID);
    eatMaterialGraphBox(_treeLayerVarName, nodeBox, box);
}

void MaterialGenerator::eatMaterialGraphBoxWithDefault(MaterialLayer* layer, MaterialGraphBoxes box)
{
    auto& boxInfo = GetMaterialRootNodeBox(box);
    _writer.WriteLine(TEXT("\t{0}.{1} = {2};"), _treeLayerVarName, boxInfo.SubName, boxInfo.DefaultValue.Value);
}

void MaterialGenerator::ProcessGroupMath(Box* box, Node* node, Value& value)
{
    switch (node->TypeID)
    {
    // Vector Transform
    case 30:
    {
        // Get input vector
        auto v = tryGetValue(node->GetBox(0), Value::InitForZero(VariantType::Float3));

        // Select transformation spaces
        ASSERT(node->Values[0].Type == VariantType::Int && node->Values[1].Type == VariantType::Int);
        ASSERT(Math::IsInRange(node->Values[0].AsInt, 0, (int32)TransformCoordinateSystem::MAX - 1));
        ASSERT(Math::IsInRange(node->Values[1].AsInt, 0, (int32)TransformCoordinateSystem::MAX - 1));
        auto inputType = static_cast<TransformCoordinateSystem>(node->Values[0].AsInt);
        auto outputType = static_cast<TransformCoordinateSystem>(node->Values[1].AsInt);
        if (inputType == outputType)
        {
            // No space change at all
            value = v;
        }
        else
        {
            // Switch by source space type
            const Char* format = nullptr;
            switch (inputType)
            {
            case TransformCoordinateSystem::Tangent:
                switch (outputType)
                {
                case TransformCoordinateSystem::Tangent:
                    format = TEXT("{0}");
                    break;
                case TransformCoordinateSystem::World:
                    format = TEXT("TransformTangentVectorToWorld(input, {0})");
                    break;
                case TransformCoordinateSystem::View:
                    format = TEXT("TransformWorldVectorToView(input, TransformTangentVectorToWorld(input, {0}))");
                    break;
                case TransformCoordinateSystem::Local:
                    format = TEXT("TransformWorldVectorToLocal(input, TransformTangentVectorToWorld(input, {0}))");
                    break;
                }
                break;
            case TransformCoordinateSystem::World:
                switch (outputType)
                {
                case TransformCoordinateSystem::Tangent:
                    format = TEXT("TransformWorldVectorToTangent(input, {0})");
                    break;
                case TransformCoordinateSystem::World:
                    format = TEXT("{0}");
                    break;
                case TransformCoordinateSystem::View:
                    format = TEXT("TransformWorldVectorToView(input, {0})");
                    break;
                case TransformCoordinateSystem::Local:
                    format = TEXT("TransformWorldVectorToLocal(input, {0})");
                    break;
                }
                break;
            case TransformCoordinateSystem::View:
                switch (outputType)
                {
                case TransformCoordinateSystem::Tangent:
                    format = TEXT("TransformWorldVectorToTangent(input, TransformViewVectorToWorld(input, {0}))");
                    break;
                case TransformCoordinateSystem::World:
                    format = TEXT("TransformViewVectorToWorld(input, {0})");
                    break;
                case TransformCoordinateSystem::View:
                    format = TEXT("{0}");
                    break;
                case TransformCoordinateSystem::Local:
                    format = TEXT("TransformWorldVectorToLocal(input, TransformViewVectorToWorld(input, {0}))");
                    break;
                }
                break;
            case TransformCoordinateSystem::Local:
                switch (outputType)
                {
                case TransformCoordinateSystem::Tangent:
                    format = TEXT("TransformWorldVectorToTangent(input, TransformLocalVectorToWorld(input, {0}))");
                    break;
                case TransformCoordinateSystem::World:
                    format = TEXT("TransformLocalVectorToWorld(input, {0})");
                    break;
                case TransformCoordinateSystem::View:
                    format = TEXT("TransformWorldVectorToView(input, TransformLocalVectorToWorld(input, {0}))");
                    break;
                case TransformCoordinateSystem::Local:
                    format = TEXT("{0}");
                    break;
                }
                break;
            }
            ASSERT(format != nullptr);

            // Write operation
            value = writeLocal(VariantType::Float3, String::Format(format, v.Value), node);
        }
        break;
    }
    default:
        ShaderGenerator::ProcessGroupMath(box, node, value);
        break;
    }
}

void MaterialGenerator::WriteCustomGlobalCode(const Array<const MaterialGraph::Node*, InlinedAllocation<8>>& nodes, int32 templateInputsMapping)
{
    for (const MaterialGraph::Node* node : nodes)
    {
        if ((int32)node->Values[2] == templateInputsMapping)
        {
            _writer.Write(TEXT("\n"));
            _writer.Write((StringView)node->Values[0]);
            _writer.Write(TEXT("\n"));
        }
    }
}

ShaderGenerator::Value MaterialGenerator::VsToPs(Node* node, Box* input)
{
    // If used in VS then pass the value from the input box
    if (_treeType == MaterialTreeType::VertexShader)
    {
        return tryGetValue(input, Value::Zero).AsFloat4();
    }

    // Check if can use more interpolants
    if (_vsToPsInterpolants.Count() == 16)
    {
        OnError(node, input, TEXT("Too many VS to PS interpolants used."));
        return Value::Zero;
    }

    // Check if can use interpolants
    const auto layer = GetRootLayer();
    if (!layer || layer->Domain == MaterialDomain::Decal || layer->Domain == MaterialDomain::PostProcess)
    {
        OnError(node, input, TEXT("VS to PS interpolants are not supported in Decal or Post Process materials."));
        return Value::Zero;
    }

    // Indicate the interpolator slot usage
    _vsToPsInterpolants.Add(input);
    return Value(VariantType::Float4, String::Format(TEXT("input.CustomVSToPS[{0}]"), _vsToPsInterpolants.Count() - 1));
}

#endif
