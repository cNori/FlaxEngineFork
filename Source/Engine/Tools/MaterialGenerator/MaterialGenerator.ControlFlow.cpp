// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"

void MaterialGenerator::InvalidateExecutionCache()
{
    // A cached expression may have read a temp that was just assigned, or may name
    // a local declared inside a branch that has ended. Re-evaluate in the new scope.
    clearCache();
    for (auto& result : _shaderResults) result.Key->Cache = result.Value;
    if (_treeLayer) _treeLayer->Usage[0].VarName = _treeLayerVarName;
}

void MaterialGenerator::ProcessSurfaceShader(Box* box, Node* node, Value& value)
{
    value = writeLocal(Value::InitForZero(ValueType::Void), node);
    {
        ExecutionScope execution(*this, node);
        if (_treeType == MaterialTreeType::PixelShader)
        {
            const int32 fields[] = {3, 8, 1, 4, 5, 7, 6, 9, 10, 14, 2};
            const int32 defaults[] = {-1, 0, 10, 9, 3, 4, 5, 6, 7, 8, 11, -1, -1, -1, 12};
            for (int32 i : fields)
            {
                auto& mapping = MaterialGraphBoxesMappings[i];
                if (mapping.TreeType != _treeType) continue;
                Value fallback = mapping.DefaultValue;
                if (i == 1) fallback = node->Values.Count() ? Value(node->Values[0]) : Value(Float3(0.8f));
                // Principled input defaults live on the node, so sockets can be edited
                // directly as well as connected. Legacy node value indices stay intact.
                const auto input = (node->TypeID == 60 ? tryGetValue(node->TryGetBox(i), defaults[i], fallback) :
                    tryGetValue(node->TryGetBox(i), fallback)).Cast(mapping.DefaultValue.Type);
                _writer.Write(TEXT("\t{0}.{1} = {2};\n"), value.Value, mapping.SubName, input.Value);
            }
            if (EnumHasNoneFlags(_treeLayer->FeaturesFlags, MaterialFeaturesFlags::MaterialSettings) && node->Values.Count() > 1 && (int32)node->Values[1] == 2) _treeLayer->UsageFlags |= MaterialUsageFlags::UseMask;
            if (EnumHasAnyFlags(_treeLayer->FeaturesFlags, MaterialFeaturesFlags::MaterialSettings))
                if (const auto* alpha = node->TryGetBox(9))
                    if (alpha->HasConnection()) _treeLayer->UsageFlags |= MaterialUsageFlags::UseMask;
            if (node->TypeID == 60)
            {
                if (node->Values.Count() > 8 && (float)node->Values[8] != 1.0f) _treeLayer->UsageFlags |= MaterialUsageFlags::UseMask;
                if (node->Values.Count() > 9 && (Float3)node->Values[9] != Float3::Zero) _treeLayer->UsageFlags |= MaterialUsageFlags::UseEmissive;
                if (node->Values.Count() > 10 && (float)node->Values[10] != 1.0f) _treeLayer->UsageFlags |= MaterialUsageFlags::UseMask;
                if (node->Values.Count() > 7 && (Float3)node->Values[7] != Float3(0, 0, 1)) _treeLayer->UsageFlags |= MaterialUsageFlags::UseNormal;
                if (node->Values.Count() > 11 && (float)node->Values[11] != 1.0f) _treeLayer->UsageFlags |= MaterialUsageFlags::UseRefraction;
            }
            const struct { int32 Box; MaterialUsageFlags Flag; } features[] = {
                {3, MaterialUsageFlags::UseEmissive}, {8, MaterialUsageFlags::UseNormal},
                {2, MaterialUsageFlags::UseMask}, {10, MaterialUsageFlags::UseRefraction},
            };
            for (const auto& feature : features)
                if (const auto* input = node->TryGetBox(feature.Box))
                    if (input->HasConnection()) _treeLayer->UsageFlags |= feature.Flag;
        }
    }
    _shaderResults.Remove(box); _shaderResults.Add(box, value);
}

void MaterialGenerator::WriteShaderDefaults(const Value& value, bool transparent)
{
    if (_treeType != MaterialTreeType::PixelShader) return;
    // A shader with no contribution has zero opacity, but neutral mask/AO and a
    // valid normal. Zeroing every field would apply coverage twice when mixed.
    for (int32 i = 1; i < (int32)MaterialGraphBoxes::MAX; i++)
    {
        const auto& field = MaterialGraphBoxesMappings[i];
        if (field.TreeType == _treeType)
            _writer.Write(TEXT("\t{0}.{1} = {2};\n"), value.Value, field.SubName, field.DefaultValue.Value);
    }
    _writer.Write(TEXT("\t{0}.Specular = 0;\n"), value.Value);
    if (transparent) _writer.Write(TEXT("\t{0}.Opacity = 0;\n"), value.Value);
}

void MaterialGenerator::ProcessSimpleShader(Box* box, Node* node, Value& value)
{
    value = writeLocal(Value::InitForZero(ValueType::Void), node);
    {
        ExecutionScope execution(*this, node);
        if (_treeType == MaterialTreeType::PixelShader)
        {
            WriteShaderDefaults(value, node->TypeID == 62);
            if (node->TypeID == 64)
            {
                const auto color = tryGetValue(node->TryGetBox(1), 0, Value(Float3(0.5f))).AsFloat3();
                const auto density = tryGetValue(node->TryGetBox(2), 1, Value::One).AsFloat();
                const auto emission = tryGetValue(node->TryGetBox(3), 2, Value(Float3::Zero)).AsFloat3();
                const auto strength = tryGetValue(node->TryGetBox(4), 3, Value::One).AsFloat();
                _writer.Write(TEXT("\t{0}.Color = saturate({1});\n"), value.Value, color.Value);
                _writer.Write(TEXT("\t{0}.Opacity = max({1}, 0.0);\n"), value.Value, density.Value);
                _writer.Write(TEXT("\t{0}.Emissive = {1} * max({2}, 0.0);\n"), value.Value, emission.Value, strength.Value);
                _treeLayer->UsageFlags |= MaterialUsageFlags::UseEmissive;
            }
            else if (node->TypeID == 65)
            {
                const auto color = tryGetValue(node->TryGetBox(1), 0, Value(Float3::One)).AsFloat3();
                const auto alpha = tryGetValue(node->TryGetBox(2), 1, Value::One).AsFloat();
                _writer.Write(TEXT("\t{0}.Emissive = {1};\n"), value.Value, color.Value);
                _writer.Write(TEXT("\t{0}.Opacity = saturate({1});\n"), value.Value, alpha.Value);
                _treeLayer->UsageFlags |= MaterialUsageFlags::UseEmissive;
                if (node->GetBox(2)->HasConnection() || (node->Values.Count() > 1 && (float)node->Values[1] != 1.0f))
                    _treeLayer->UsageFlags |= MaterialUsageFlags::UseMask;
            }
            else if (node->TypeID == 61)
            {
                const auto color = tryGetValue(node->TryGetBox(1), 0, Value(Float3::One)).AsFloat3();
                const auto strength = tryGetValue(node->TryGetBox(2), 1, Value::One).AsFloat();
                _writer.Write(TEXT("\t{0}.Emissive = {1} * max({2}, 0.0);\n"), value.Value, color.Value, strength.Value);
                _treeLayer->UsageFlags |= MaterialUsageFlags::UseEmissive;
            }
            else
            {
                _treeLayer->UsageFlags |= MaterialUsageFlags::UseMask;
            }
        }
    }
    _shaderResults.Remove(box);
    _shaderResults.Add(box, value);
}

void MaterialGenerator::ProcessMixShader(Box* box, Node* node, Value& value)
{
    value = writeLocal(Value::InitForZero(ValueType::Void), node);
    {
        ExecutionScope execution(*this, node);
        const bool add = node->TypeID == 63;
        Value factor = Value::Half;
        if (!add)
        {
            const auto input = tryGetValue(node->GetBox(0), 0, Value::Half).AsFloat();
            factor = writeLocal(ValueType::Float, String::Format(TEXT("saturate({0})"), input.Value), node);
        }
        // Run A then B exactly once. Shader Properties can read either cached block.
        const auto readShader = [&](int32 input)
        {
            auto* socket = node->GetBox(input);
            if (socket->HasConnection()) return tryGetValue(socket, Value::InitForZero(ValueType::Void));
            const auto empty = writeLocal(Value::InitForZero(ValueType::Void), node);
            WriteShaderDefaults(empty, true);
            return empty;
        };
        const auto a = readShader(1);
        const auto b = readShader(2);
        if (a.Type != ValueType::Void || b.Type != ValueType::Void)
        {
            OnError(node, nullptr, TEXT("Shader combination requires two shader parameter blocks."));
            return;
        }
        MaterialInfo aInfo = {}, bInfo = {};
        aInfo.FeaturesFlags = bInfo.FeaturesFlags = _treeLayer->FeaturesFlags;
        aInfo.ShadingModel = bInfo.ShadingModel = MaterialShadingModel::Unlit;
        // An unconnected shader socket contributes no scattering and zero alpha.
        if (_treeType == MaterialTreeType::PixelShader && (!node->GetBox(1)->HasConnection() || !node->GetBox(2)->HasConnection()))
            _treeLayer->UsageFlags |= MaterialUsageFlags::UseMask;
        if (node->GetBox(1)->HasConnection()) ResolveShaderDeclaration(node->GetBox(1)->FirstConnection(), aInfo);
        if (node->GetBox(2)->HasConnection()) ResolveShaderDeclaration(node->GetBox(2)->FirstConnection(), bInfo);
        if (aInfo.ShadingModel == MaterialShadingModel::CustomLit || bInfo.ShadingModel == MaterialShadingModel::CustomLit)
        {
            _extendedLighting = true;
            if (aInfo.ShadingModel != MaterialShadingModel::CustomLit && aInfo.ShadingModel != MaterialShadingModel::Unlit)
                _writer.Write(TEXT("\t{0}.Emissive = BE_StandardRadiance(input,{0},{1});\n"), a.Value, (int32)aInfo.ShadingModel);
            if (bInfo.ShadingModel != MaterialShadingModel::CustomLit && bInfo.ShadingModel != MaterialShadingModel::Unlit)
                _writer.Write(TEXT("\t{0}.Emissive = BE_StandardRadiance(input,{0},{1});\n"), b.Value, (int32)bInfo.ShadingModel);
        }
        if(_volumeOutput && _treeType==MaterialTreeType::PixelShader)
        {
            for(const auto& shader:{a,b})
                _writer.Write(TEXT("\tif({0}.HasVolumeCoefficients==0){{{0}.VolumeScattering=saturate({0}.Color)*max({0}.Opacity,0);{0}.VolumeAbsorption=max({0}.Opacity-{0}.VolumeScattering,0);{0}.VolumeEmission=max({0}.Emissive,0)*max({0}.Opacity,0);}}\n"),shader.Value);
            for(const Char* field:{TEXT("VolumeScattering"),TEXT("VolumeAbsorption"),TEXT("VolumeEmission")})
                _writer.Write(TEXT("\t{0}.{1}={2};\n"),value.Value,field,add?String::Format(TEXT("{0}.{2}+{1}.{2}"),a.Value,b.Value,field):String::Format(TEXT("lerp({0}.{3},{1}.{3},{2})"),a.Value,b.Value,factor.Value,field));
            _writer.Write(TEXT("\t{0}.HasVolumeCoefficients=1;{0}.VolumeAnisotropy=lerp({1}.VolumeAnisotropy,{2}.VolumeAnisotropy,{3});\n"),value.Value,a.Value,b.Value,factor.Value);
        }
        const bool aLit = aInfo.ShadingModel != MaterialShadingModel::Unlit;
        const bool bLit = bInfo.ShadingModel != MaterialShadingModel::Unlit;
        const auto wa = writeLocal(ValueType::Float, String::Format(add ? TEXT("saturate({0}.Opacity)") : TEXT("(1.0 - {1}) * saturate({0}.Opacity)"), a.Value, factor.Value), node);
        const auto wb = writeLocal(ValueType::Float, String::Format(add ? TEXT("saturate({0}.Opacity)") : TEXT("{1} * saturate({0}.Opacity)"), b.Value, factor.Value), node);
        const auto opacity = writeLocal(ValueType::Float, String::Format(add ? TEXT("max({0}, {1})") : TEXT("{0} + {1}"), wa.Value, wb.Value), node);
        // Parameters store straight color; alpha is applied once by coverage/blending.
        // A transparent branch must not darken the surviving branch a second time.
        const auto coverageB = writeLocal(ValueType::Float, String::Format(TEXT("{0} / max({1} + {0}, 0.000001)"), wb.Value, wa.Value), node);
        const auto scatteringB = aLit && bLit ? coverageB : bLit ? Value::One : aLit ? Value::Zero : coverageB;
        for (int32 i = 1; i < (int32)MaterialGraphBoxes::MAX; i++)
        {
            const auto& field = MaterialGraphBoxesMappings[i];
            if (field.TreeType != _treeType) continue;
            if (i == 9)
                _writer.Write(TEXT("\t{0}.Opacity = {1};\n"), value.Value, opacity.Value);
            else if (i == 1 || i == 3 || i == 5)
                _writer.Write(TEXT("\t{0}.{1} = ({2}.{1} * {4} + {3}.{1} * {5}) / max({6}, 0.000001);\n"), value.Value, field.SubName, a.Value, b.Value, wa.Value, wb.Value, opacity.Value);
            else if (i == 2)
                _writer.Write(TEXT("\t{0}.Mask = {1};\n"), value.Value, add ? String::Format(TEXT("max({0}.Mask, {1}.Mask)"), a.Value, b.Value) : String::Format(TEXT("lerp({0}.Mask, {1}.Mask, {2})"), a.Value, b.Value, factor.Value));
            else if (i == 8)
            {
                // Antiparallel inputs can cancel: avoid normalize(0) and NaNs.
                const auto normal = writeLocal(ValueType::Float3, String::Format(TEXT("lerp({0}.TangentNormal, {1}.TangentNormal, {2})"), a.Value, b.Value, scatteringB.Value), node);
                _writer.Write(TEXT("\t{0}.TangentNormal = dot({1}, {1}) > 0.000001 ? {1} * rsqrt(max(dot({1}, {1}), 0.000001)) : float3(0, 0, 1);\n"), value.Value, normal.Value);
            }
            else
                writeBlending((MaterialGraphBoxes)i, value, a, b, scatteringB);
        }
    }
    _shaderResults.Remove(box);
    _shaderResults.Add(box, value);
}

void MaterialGenerator::ResolveShaderDeclaration(Box* box, MaterialInfo& info, int32 depth)
{
    if (!box) return;
    auto* node = box->GetParent<Node>();
    if (depth >= 32) { OnError(node, box, TEXT("Shader declaration is recursive or too deep.")); return; }
    if (node->GroupID == 1 && node->TypeID >= 2400 && node->TypeID <= 2419)
    {
        info.ShadingModel = node->TypeID == 2400 || node->TypeID >= 2416 ? MaterialShadingModel::Unlit : MaterialShadingModel::CustomLit;
        if (node->TypeID == 2402 || node->TypeID == 2408 || node->TypeID == 2413 || node->TypeID == 2407) info.BlendMode = MaterialBlendMode::Transparent;
        if(node->TypeID==2412&&((node->TryGetBox(4)&&node->GetBox(4)->HasConnection())||(node->Values.Count()>4&&(float)node->Values[4]>0)))info.BlendMode=MaterialBlendMode::Transparent;
        if(node->TypeID==2402||node->TypeID==2408)info.FeaturesFlags|=MaterialFeaturesFlags::DisableDistortion;
    }
    else if(node->Type==GRAPH_NODE_MAKE_TYPE(1,2430))
    {
        if(node->TryGetBox(1)&&node->GetBox(1)->HasConnection())ResolveShaderDeclaration(node->GetBox(1)->FirstConnection(),info,depth+1);
        info.BlendMode=MaterialBlendMode::Transparent;
    }
    else if (node->Type == GRAPH_NODE_MAKE_TYPE(1, 54))
    {
        const int32 coverage = node->Values.Count() > 1 ? (int32)node->Values[1] : 0;
        if (coverage < 0 || coverage > 5) OnError(node, box, TEXT("Invalid shader surface type."));
        if (EnumHasNoneFlags(info.FeaturesFlags, MaterialFeaturesFlags::MaterialSettings))
        {
            if (coverage == 1 || coverage == 2) info.BlendMode = MaterialBlendMode::Opaque;
            if (coverage == 3) info.BlendMode = MaterialBlendMode::Transparent;
            if (coverage == 4) info.BlendMode = MaterialBlendMode::Additive;
            if (coverage == 5) info.BlendMode = MaterialBlendMode::Multiply;
        }
        const int32 selectedModel = node->Values.Count() > 2 ? (int32)node->Values[2] : (int32)info.ShadingModel;
        const int32 model = selectedModel == 4 ? 5 : selectedModel;
        if (model != 0 && model != 1 && model != 2 && model != 3 && model != 5)
            OnError(node, box, TEXT("This shading model has no material compiler implementation."));
        else info.ShadingModel = (MaterialShadingModel)model;
    }
    else if (node->Type == GRAPH_NODE_MAKE_TYPE(1, 60))
    {
        info.ShadingModel = MaterialShadingModel::Lit;
    }
    else if (node->Type == GRAPH_NODE_MAKE_TYPE(1, 61) || node->Type == GRAPH_NODE_MAKE_TYPE(1, 62) || node->Type == GRAPH_NODE_MAKE_TYPE(1, 64) || node->Type == GRAPH_NODE_MAKE_TYPE(1, 65))
    {
        info.ShadingModel = MaterialShadingModel::Unlit;
        if (node->TypeID == 62 && EnumHasNoneFlags(info.FeaturesFlags, MaterialFeaturesFlags::MaterialSettings))
            info.BlendMode = MaterialBlendMode::Transparent;
    }
    else if (node->Type == GRAPH_NODE_MAKE_TYPE(1, 59) || node->Type == GRAPH_NODE_MAKE_TYPE(1, 63))
    {
        MaterialInfo a = info, b = info;
        if (!node->GetBox(1)->HasConnection())
        {
            a.ShadingModel = MaterialShadingModel::Unlit;
            if (node->TypeID == 59 && EnumHasNoneFlags(info.FeaturesFlags, MaterialFeaturesFlags::MaterialSettings)) a.BlendMode = MaterialBlendMode::Transparent;
        }
        if (!node->GetBox(2)->HasConnection())
        {
            b.ShadingModel = MaterialShadingModel::Unlit;
            if (node->TypeID == 59 && EnumHasNoneFlags(info.FeaturesFlags, MaterialFeaturesFlags::MaterialSettings)) b.BlendMode = MaterialBlendMode::Transparent;
        }
        if (node->GetBox(1)->HasConnection()) ResolveShaderDeclaration(node->GetBox(1)->FirstConnection(), a, depth + 1);
        if (node->GetBox(2)->HasConnection()) ResolveShaderDeclaration(node->GetBox(2)->FirstConnection(), b, depth + 1);
        if (a.ShadingModel != b.ShadingModel && a.ShadingModel != MaterialShadingModel::Unlit && b.ShadingModel != MaterialShadingModel::Unlit && a.ShadingModel != MaterialShadingModel::CustomLit && b.ShadingModel != MaterialShadingModel::CustomLit)
            OnError(node, box, TEXT("These scattering models cannot be represented by one material parameter block."));
        info.ShadingModel = a.ShadingModel == MaterialShadingModel::CustomLit || b.ShadingModel == MaterialShadingModel::CustomLit ? MaterialShadingModel::CustomLit : a.ShadingModel == MaterialShadingModel::Unlit ? b.ShadingModel : a.ShadingModel;
        // A dynamic factor may select either shader. Route the combined draw conservatively.
        if (a.BlendMode == b.BlendMode) info.BlendMode = a.BlendMode;
        else if (a.BlendMode == MaterialBlendMode::Opaque || b.BlendMode == MaterialBlendMode::Opaque)
            info.BlendMode = a.BlendMode == MaterialBlendMode::Opaque ? b.BlendMode : a.BlendMode;
        else OnError(node, box, TEXT("Mix Shader cannot combine different transparent blend operations in one draw."));
        if (!node->GetBox(1)->HasConnection() && !node->GetBox(2)->HasConnection() && EnumHasNoneFlags(info.FeaturesFlags, MaterialFeaturesFlags::MaterialSettings))
            info.BlendMode = MaterialBlendMode::Transparent;
    }
    else if (node->GroupID == 1 && node->TypeID >= 2204 && node->TypeID <= 2215)
    {
        ResolveUtilityShaderDeclaration(box, info, depth + 1);
    }
    else if (node->Type == GRAPH_NODE_MAKE_TYPE(7, 29))
    {
        if (node->GetBox(0)->HasConnection()) ResolveShaderDeclaration(node->GetBox(0)->FirstConnection(), info, depth + 1);
    }
    else if (node->Type == GRAPH_NODE_MAKE_TYPE(8, 1))
    {
        if (auto* layer = GetLayer((Guid)node->Values[0], node))
        {
            info.BlendMode = layer->BlendMode; info.ShadingModel = layer->ShadingModel;
            auto* source = layer->Root->GetBox(layer->Root->Type == MATERIAL_OUTPUT_NODE_TYPE && layer->Domain == MaterialDomain::VolumeParticle ? 15 : 0);
            if (source->HasConnection()) ResolveShaderDeclaration(source->FirstConnection(), info, depth + 1);
        }
    }
}

#endif
