// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"
#include "Engine/Content/Assets/IESProfile.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/RendererV2/RenderPipeline.h"
#include <cmath>
namespace
{
#include "SkyModelData.inl"
struct ExtendedNodeSpec
{
    int Type, Properties;
    const Char *InputNames[32];
    const Char *PropertyNames[20];
};
const ExtendedNodeSpec ExtendedSpecs[] = {
    {2400, 0, {TEXT("Color"), TEXT("Strength"), TEXT("Weight")}, {}},
    {2401, 0, {TEXT("Color"), TEXT("Roughness"), TEXT("Normal"), TEXT("Weight")}, {}},
    {2402,
     1,
     {TEXT("Color"), TEXT("Roughness"), TEXT("Anisotropy"), TEXT("Rotation"), TEXT("IOR"), TEXT("Normal"),
      TEXT("Tangent"), TEXT("Weight"), TEXT("Thin Film Thickness"), TEXT("Thin Film IOR")},
     {TEXT("distribution")}},
    {2403,
     1,
     {TEXT("Color"), TEXT("Roughness"), TEXT("Anisotropy"), TEXT("Rotation"), TEXT("Normal"), TEXT("Tangent"),
      TEXT("Weight")},
     {TEXT("distribution")}},
    {2404,
     1,
     {TEXT("Color"), TEXT("Offset"), TEXT("RoughnessU"), TEXT("RoughnessV"), TEXT("Tangent"), TEXT("Weight")},
     {TEXT("component")}},
    {2405,
     2,
     {TEXT("Color"), TEXT("Melanin"), TEXT("Melanin Redness"), TEXT("Tint"), TEXT("Absorption Coefficient"),
      TEXT("Aspect Ratio"), TEXT("Roughness"), TEXT("Radial Roughness"), TEXT("Coat"), TEXT("IOR"), TEXT("Offset"),
      TEXT("Random Color"), TEXT("Random Roughness"), TEXT("Random"), TEXT("Weight"), TEXT("Reflection"),
      TEXT("Transmission"), TEXT("Secondary Reflection")},
     {TEXT("model"), TEXT("parametrization")}},
    {2406,
     2,
     {TEXT("Base Color"), TEXT("Edge Tint"), TEXT("IOR"), TEXT("Extinction"), TEXT("Roughness"), TEXT("Anisotropy"),
      TEXT("Rotation"), TEXT("Normal"), TEXT("Tangent"), TEXT("Weight"), TEXT("Thin Film Thickness"),
      TEXT("Thin Film IOR")},
     {TEXT("distribution"), TEXT("fresnel_type")}},
    {2407, 0, {TEXT("Color"), TEXT("Position"), TEXT("Direction"), TEXT("Weight")}, {}},
    {2408, 1, {TEXT("Color"), TEXT("Roughness"), TEXT("IOR"), TEXT("Normal"), TEXT("Weight")}, {TEXT("distribution")}},
    {2409, 1, {TEXT("Color"), TEXT("Roughness"), TEXT("Normal"), TEXT("Weight")}, {TEXT("distribution")}},
    {2410, 1, {TEXT("Color"), TEXT("Size"), TEXT("Smooth"), TEXT("Normal"), TEXT("Weight")}, {TEXT("component")}},
    {2411, 0, {TEXT("Color"), TEXT("Normal"), TEXT("Weight")}, {}},
    {2412,
     0,
     {TEXT("Base Color"), TEXT("Specular"), TEXT("Roughness"), TEXT("Emissive Color"), TEXT("Transparency"),
      TEXT("Normal"), TEXT("Clear Coat"), TEXT("Clear Coat Roughness"), TEXT("Clear Coat Normal"), TEXT("Weight")},
     {}},
    {2413, 0, {TEXT("Weight")}, {}},
    {2414,
     0,
     {TEXT("LightIndex"), TEXT("Diffuse Light"), TEXT("Diffuse Color"), TEXT("Glossy Light"), TEXT("Glossy Color"),
      TEXT("Transmission Light"), TEXT("Transmission Color"), TEXT("Weight")},
     {}},
    {2415,
     1,
     {TEXT("Color"), TEXT("Scale"), TEXT("Radius"), TEXT("IOR"), TEXT("Roughness"), TEXT("Anisotropy"), TEXT("Normal"),
      TEXT("Weight")},
     {TEXT("falloff")}},
    {2416, 0, {TEXT("Color"), TEXT("Density"), TEXT("Weight")}, {}},
    {2417,
     1,
     {TEXT("Weight"), TEXT("Absorption Coefficients"), TEXT("Scatter Coefficients"), TEXT("Anisotropy"), TEXT("IOR"),
      TEXT("Backscatter"), TEXT("Alpha"), TEXT("Diameter"), TEXT("Emission Coefficients")},
     {TEXT("phase")}},
    {2418,
     0,
     {TEXT("Color"), TEXT("Color Attribute"), TEXT("Density"), TEXT("Density Attribute"), TEXT("Anisotropy"),
      TEXT("Absorption Color"), TEXT("Emission Strength"), TEXT("Emission Color"), TEXT("Blackbody Intensity"),
      TEXT("Blackbody Tint"), TEXT("Temperature"), TEXT("Temperature Attribute"), TEXT("Weight")},
     {}},
    {2419,
     1,
     {TEXT("Color"), TEXT("Density"), TEXT("Anisotropy"), TEXT("IOR"), TEXT("Backscatter"), TEXT("Alpha"),
      TEXT("Diameter"), TEXT("Weight")},
     {TEXT("phase")}},
    {2420, 0, {TEXT("Strength"), TEXT("Smooth")}, {}},
    {2421, 0, {TEXT("Shader")}, {}},
    {2422,
     1,
     {TEXT("Vector"), TEXT("Scale"), TEXT("Frequency"), TEXT("Anisotropy"), TEXT("Orientation"), TEXT("Orientation")},
     {TEXT("gabor_type")}},
    {2423, 1, {TEXT("Vector"), TEXT("Strength")}, {TEXT("profile")}},
    {2424,
     13,
     {TEXT("Vector")},
     {TEXT("sky_type"), TEXT("sun_disc"), TEXT("sun_size"), TEXT("sun_intensity"), TEXT("sun_elevation"),
      TEXT("sun_rotation"), TEXT("altitude"), TEXT("air_density"), TEXT("aerosol_density"), TEXT("ozone_density"),
      TEXT("sun_direction"), TEXT("turbidity"), TEXT("ground_albedo")}},
    {2425, 1, {TEXT("Color"), TEXT("Value")}, {TEXT("aov_name")}},
    {2426, 2, {TEXT("Surface")}, {TEXT("is_active_output"), TEXT("target")}},
    {2427,
     5,
     {TEXT("Color"), TEXT("Color Fac"), TEXT("Alpha"), TEXT("Alpha Fac")},
     {TEXT("is_active_output"), TEXT("target"), TEXT("blend_type"), TEXT("use_alpha"), TEXT("use_clamp")}},
    {2428, 2, {TEXT("Surface"), TEXT("Volume")}, {TEXT("is_active_output"), TEXT("target")}},
    {2429, 1, {}, {TEXT("use_tips")}},
    {2430, 1, {TEXT("Enable"), TEXT("Value")}, {TEXT("data_type")}},
    {2431, 2, {TEXT("Show")}, {TEXT("warning_type"), TEXT("message")}},
};
} // namespace

void MaterialGenerator::ProcessBlenderExtended(Box *box, Node *node, Value &value)
{
    const ExtendedNodeSpec *spec = nullptr;
    for (const auto &item : ExtendedSpecs)
        if (item.Type == node->TypeID)
        {
            spec = &item;
            break;
        }
    auto error = [&](const Char *message) {
        _unsupportedInput = true;
        OnError(node, box, message);
        value = Value::Zero;
    };
    if (!spec)
    {
        error(TEXT("Unknown extended Blender node."));
        return;
    }
    auto index = [&](const Char *name) {
        for (int i = 0; i < 32 && spec->InputNames[i]; i++)
            if (StringUtils::Compare(name, spec->InputNames[i]) == 0)
                return i;
        return -1;
    };
    auto property = [&](const Char *name) {
        for (int i = 0; i < spec->Properties; i++)
            if (StringUtils::Compare(name, spec->PropertyNames[i]) == 0)
                return i;
        return -1;
    };
    auto read = [&](const Char *name, const Value &fallback) {
        int i = index(name);
        return i < 0 ? fallback : tryGetValue(node->TryGetBox(i), spec->Properties + i, fallback).Cast(fallback.Type);
    };
    auto scalar = [&](const Char *name, float fallback) { return read(name, Value(fallback)).AsFloat(); };
    auto vector = [&](const Char *name, Float3 fallback) { return read(name, Value(fallback)).AsFloat3(); };
    auto integer = [&](const Char *name, int fallback) {
        int i = property(name);
        return i < 0 ? fallback : (int32)node->Values[i];
    };
    auto propFloat = [&](const Char *name, float fallback) {
        int i = property(name);
        return i < 0 ? Value(fallback) : Value(node->Values[i]).AsFloat();
    };
    auto propVector = [&](const Char *name, Float3 fallback) {
        int i = property(name);
        return i < 0 ? Value(fallback) : Value(node->Values[i]).AsFloat3();
    };
    _includes.Add(TEXT("./Flax/Math/BlenderExtendedTextures.hlsl"));
    if ((node->TypeID == 2417 || node->TypeID == 2419) && integer(TEXT("phase"), 0) != 0)
    {
        error(TEXT("V2 currently supports the Henyey-Greenstein volume phase function."));
        return;
    }
    if (node->TypeID == 2405 && integer(TEXT("model"), 0) != 0)
    {
        error(TEXT("V2 hair uses its realtime tangent-lobe model; Huang strand tracing is not available."));
        return;
    }
    if (index(TEXT("Thin Film Thickness")) >= 0)
    {
        int i = index(TEXT("Thin Film Thickness"));
        if ((node->TryGetBox(i) && node->GetBox(i)->HasConnection()) ||
            (node->Values.Count() > spec->Properties + i && (float)node->Values[spec->Properties + i] > 0))
        {
            error(TEXT("Thin-film interference is not implemented by V2 yet."));
            return;
        }
    }

    if (node->TypeID == 2422)
    {
        Value generated(ValueType::Float3, GetRootLayer()->Domain == MaterialDomain::Surface
                                               ? TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object."
                                                      "WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5")
                                               : TEXT("float3(input.TexCoord,0)"));
        auto p = tryGetValue(node->TryGetBox(0), generated).AsFloat3();
        auto scale = scalar(TEXT("Scale"), 5), frequency = scalar(TEXT("Frequency"), 2),
             aniso = scalar(TEXT("Anisotropy"), 1);
        auto angle = read(TEXT("Orientation"), Value(.78539816f));
        auto orientation =
            tryGetValue(node->TryGetBox(5), spec->Properties + 5, Value(Float3(1.41421356f, 1.41421356f, 0)))
                .AsFloat3();
        auto result = writeLocal(ValueType::Float3,
                                 String::Format(TEXT("BE_Gabor({0}*{1},{2},{3},{4},{5},{6})"), p.Value, scale.Value,
                                                integer(TEXT("gabor_type"), 0), frequency.Value, aniso.Value,
                                                angle.AsFloat().Value, orientation.Value),
                                 node);
        value = box->ID == 64 ? result.GetX() : box->ID == 65 ? result.GetY() : result.GetZ();
        return;
    }
    if (node->TypeID == 2423)
    {
        Guid profile = (Guid)node->Values[0];
        if (!profile.IsValid())
        {
            error(TEXT("IES Texture requires an imported IES Profile asset."));
            return;
        }
        auto asset = Assets.Load<IESProfile>(profile);
        if (!asset || asset->WaitForLoaded())
        {
            error(TEXT("Cannot load the IES profile."));
            return;
        }
        auto texture = findOrAddTexture(profile);
        auto direction = tryGetValue(node->TryGetBox(0), getNormal).AsFloat3();
        auto strength = scalar(TEXT("Strength"), 1);
        value = writeLocal(ValueType::Float,
                           String::Format(TEXT("{0}.SampleLevel(SamplerLinearClamp,float2(asin(clamp(BU_Normalize({1})."
                                               "z,-1,1))/PI+.5,0),0).r*max({2},0)*{3}"),
                                          texture.ShaderName, direction.Value, strength.Value,
                                          Value(asset->TextureMultiplier).Value),
                           node);
        return;
    }
    if (node->TypeID == 2424)
    {
        int model = integer(TEXT("sky_type"), 1);
        auto direction =
            tryGetValue(node->TryGetBox(0), Value(ValueType::Float3, TEXT("BU_Normalize(input.WorldPosition-ViewPos)")))
                .AsFloat3();
        auto sun = propVector(TEXT("sun_direction"), Float3(0, 0, 1));
        auto turbidity = propFloat(TEXT("turbidity"), 2.2f), albedo = propFloat(TEXT("ground_albedo"), .3f);
        if (model == 3)
        {
            Float3 sunDirection = (Float3)node->Values[property(TEXT("sun_direction"))];
            sunDirection.Normalize();
            double haze = Math::Clamp((double)(float)node->Values[property(TEXT("turbidity"))], 1.0, 10.0);
            double ground = Math::Clamp((double)(float)node->Values[property(TEXT("ground_albedo"))], 0.0, 1.0);
            double elevation =
                std::pow(Math::Max(std::asin(Math::Clamp((double)sunDirection.Z, 0.0, 1.0)) / (PI * .5), 0.0), 1.0 / 3);
            int lower = Math::Min((int)haze - 1, 8);
            double fraction = haze - (lower + 1);
            Float3 coefficients[10] = {};
            int binomial[] = {1, 5, 10, 10, 5, 1};
            for (int channel = 0; channel < 3; channel++)
                for (int k = 0; k < 10; k++)
                {
                    const double *dataset = k == 9 ? datasetsRGBRad[channel] : datasetsRGB[channel];
                    int stride = k == 9 ? 6 : 54;
                    double result = 0;
                    for (int albedoIndex = 0; albedoIndex < 2; albedoIndex++)
                        for (int t = 0; t < 2; t++)
                            for (int j = 0; j < 6; j++)
                            {
                                double weight = (albedoIndex ? ground : 1 - ground) * (t ? fraction : 1 - fraction) *
                                                binomial[j] * std::pow(elevation, j) * std::pow(1 - elevation, 5 - j);
                                result += weight * dataset[(albedoIndex * 10 + lower + t) * stride +
                                                           j * (k == 9 ? 1 : 9) + (k == 9 ? 0 : k)];
                            }
                    coefficients[k].Raw[channel] = (float)result;
                }
            value = writeLocal(
                ValueType::Float4,
                String::Format(TEXT("float4(BE_Hosek({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11}),1)"),
                               direction.Value, sun.Value, Value(coefficients[0]).Value, Value(coefficients[1]).Value,
                               Value(coefficients[2]).Value, Value(coefficients[3]).Value, Value(coefficients[4]).Value,
                               Value(coefficients[5]).Value, Value(coefficients[6]).Value, Value(coefficients[7]).Value,
                               Value(coefficients[8]).Value, Value(coefficients[9]).Value),
                node);
        }
        else if (model == 2)
            value = writeLocal(ValueType::Float4,
                               String::Format(TEXT("float4(BE_Preetham({0},{1},{2},{3}),1)"), direction.Value,
                                              sun.Value, turbidity.Value, albedo.Value),
                               node);
        else
            value = writeLocal(
                ValueType::Float4,
                String::Format(TEXT("float4(BE_Atmosphere({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10}),1)"),
                               direction.Value, propFloat(TEXT("sun_elevation"), .261799f).Value,
                               propFloat(TEXT("sun_rotation"), 0).Value, propFloat(TEXT("altitude"), 100).Value,
                               propFloat(TEXT("air_density"), 1).Value, propFloat(TEXT("aerosol_density"), 1).Value,
                               propFloat(TEXT("ozone_density"), 1).Value, propFloat(TEXT("sun_size"), .009512f).Value,
                               propFloat(TEXT("sun_intensity"), 1).Value, integer(TEXT("sun_disc"), 1), model),
                node);
        return;
    }
    if (node->TypeID == 2420)
    {
        if (!_lightEvaluationContext)
        {
            error(TEXT("Light Falloff must be evaluated inside Light Accumulation."));
            return;
        }
        auto s = scalar(TEXT("Strength"), 100), smooth = scalar(TEXT("Smooth"), 0);
        value = writeLocal(
            ValueType::Float,
            String::Format(TEXT("BE_Falloff({0},{1},{2},BE_LightDistance(BE_ActiveLight,input.WorldPosition))"),
                           box->ID - 64, s.Value, smooth.Value),
            node);
        return;
    }
    if (node->TypeID == 2421)
    {
        auto *shaderInput = node->TryGetBox(0);
        if (!shaderInput || !shaderInput->HasConnection())
        {
            value = box->ID == 65 ? Value::Zero : Value(Float4::Zero);
            return;
        }
        auto shader = tryGetValue(shaderInput, Value::InitForZero(ValueType::Void));
        if (shader.Type != ValueType::Void)
        {
            error(TEXT("Shader to RGB requires a shader input."));
            return;
        }
        MaterialInfo declaration = {};
        declaration.ShadingModel = MaterialShadingModel::Unlit;
        if (node->GetBox(0)->HasConnection())
            ResolveShaderDeclaration(node->GetBox(0)->FirstConnection(), declaration);
        String color = shader.Value + TEXT(".Emissive");
        if (declaration.ShadingModel != MaterialShadingModel::Unlit &&
            declaration.ShadingModel != MaterialShadingModel::CustomLit)
        {
            _extendedLighting = true;
            color = String::Format(TEXT("BE_StandardRadiance(input,{0},{1})"), shader.Value,
                                   (int32)declaration.ShadingModel);
        }
        value = box->ID == 65 ? Value(ValueType::Float, shader.Value + TEXT(".Opacity"))
                              : writeLocal(ValueType::Float4,
                                           String::Format(TEXT("float4({0},{1}.Opacity)"), color, shader.Value), node);
        return;
    }
    if (node->TypeID == 2413)
    {
        error(TEXT("Holdout needs a film/matte compositing output, which this pipeline does not provide."));
        return;
    }
    if (node->TypeID == 2430)
    {
        auto enabled = tryGetValue(node->TryGetBox(0), 0 + spec->Properties, Value(false)).Cast(ValueType::Bool);
        auto payload = ConvertUtilityValue(ReadUtilityValue(node->TryGetBox(1), spec->Properties + 1, box->Type.Type),
                                           box->Type.Type, node);
        value = SelectUtilityValue(enabled, DefaultUtilityValue(payload.Type), payload, node);
        return;
    }
    if (node->TypeID == 2431)
    {
        value = tryGetValue(node->TryGetBox(0), 2, Value(true)).Cast(ValueType::Bool);
        if (!node->GetBox(0)->HasConnection() && (bool)node->Values[2] && ((StringView)node->Values[1]).HasChars())
        {
            if ((int32)node->Values[0] == 0)
            {
                error(String((StringView)node->Values[1]).Get());
                return;
            }
            LOG(Warning, "Material graph: {0}", String((StringView)node->Values[1]));
        }
        return;
    }
    if (node->TypeID >= 2425)
    {
        error(TEXT("This node requires an output/attribute binding supplied by the active pipeline."));
        return;
    }

    if ((_volumeOutput && node->TypeID < 2416) || (!_volumeOutput && node->TypeID >= 2416 && node->TypeID <= 2419))
    {
        error(
            TEXT("Connect volume closures to Material Output Volume and surface closures to Material Output Surface."));
        return;
    }
    value = writeLocal(Value::InitForZero(ValueType::Void), node);
    {
        ExecutionScope execution(*this, node);
        if (_treeType == MaterialTreeType::PixelShader)
        {
            WriteShaderDefaults(value, false);
            if (node->TypeID == 2407)
            {
                if (GetRootLayer()->Domain != MaterialDomain::Surface)
                {
                    error(TEXT("Ray Portal requires a surface draw with world-query inputs."));
                    return;
                }
                _extendedLighting = _extendedRayQueries = true;
                auto color = vector(TEXT("Color"), Float3::One);
                auto position =
                    tryGetValue(node->TryGetBox(1), Value(ValueType::Float3, TEXT("input.WorldPosition"))).AsFloat3();
                auto direction =
                    tryGetValue(node->TryGetBox(2),
                                Value(ValueType::Float3, TEXT("BU_Normalize(input.WorldPosition-ViewPos)")))
                        .AsFloat3();
                _writer.Write(TEXT("\t{0}.Emissive=BE_Portal({1},{2})*{3};\n"), value.Value, position.Value,
                              direction.Value, color.Value);
            }
            else if (node->TypeID == 2400)
            {
                auto color = vector(TEXT("Color"), Float3(.8f)), strength = scalar(TEXT("Strength"), 1);
                _writer.Write(TEXT("\t{0}.Emissive={1}*max({2},0);\n"), value.Value, color.Value, strength.Value);
            }
            else if (node->TypeID == 2413)
            {
                _writer.Write(TEXT("\t{0}.Color=0;{0}.Opacity=0;{0}.Mask=0;\n"), value.Value);
                _treeLayer->UsageFlags |= MaterialUsageFlags::UseMask;
            }
            else if (node->TypeID >= 2416 && node->TypeID <= 2419)
            {
                auto color = vector(TEXT("Color"), Float3(.5f)), density = scalar(TEXT("Density"), 1);
                auto scattering = color, absorption = Value(Float3::Zero), emission = Value(Float3::Zero);
                if (node->TypeID == 2416)
                {
                    absorption = writeLocal(
                        ValueType::Float3,
                        String::Format(TEXT("(1-saturate({0}))*max({1},0)"), color.Value, density.Value), node);
                    scattering = Value(Float3::Zero);
                }
                else if (node->TypeID == 2417)
                {
                    scattering = vector(TEXT("Scatter Coefficients"), Float3::One);
                    absorption = vector(TEXT("Absorption Coefficients"), Float3::One);
                    emission = vector(TEXT("Emission Coefficients"), Float3::Zero);
                }
                else
                {
                    scattering =
                        writeLocal(ValueType::Float3,
                                   String::Format(TEXT("saturate({0})*max({1},0)"), color.Value, density.Value), node);
                    if (node->TypeID == 2418)
                    {
                        auto ac = vector(TEXT("Absorption Color"), Float3::Zero);
                        absorption =
                            writeLocal(ValueType::Float3,
                                       String::Format(TEXT("max(1-saturate({0}),0)*max({1},0)*(1-saturate({2}))"),
                                                      color.Value, density.Value, ac.Value),
                                       node);
                        auto strength = scalar(TEXT("Emission Strength"), 0),
                             e = vector(TEXT("Emission Color"), Float3::One);
                        emission = writeLocal(ValueType::Float3,
                                              String::Format(TEXT("{0}*max({1},0)"), e.Value, strength.Value), node);
                        auto temperature = scalar(TEXT("Temperature"), 1000),
                             blackbody = scalar(TEXT("Blackbody Intensity"), 0),
                             tint = vector(TEXT("Blackbody Tint"), Float3::One);
                        _includes.Add(TEXT("./Flax/Math/BlenderUtility.hlsl"));
                        emission =
                            writeLocal(ValueType::Float3,
                                       String::Format(TEXT("{0}+max(svm_math_blackbody_color_rec709({1}),0)*{2}*max({3}"
                                                           ",0)*pow(max({1},0)/1000,4)"),
                                                      emission.Value, temperature.Value, tint.Value, blackbody.Value),
                                       node);
                    }
                }
                auto phase = scalar(TEXT("Anisotropy"), 0);
                _writer.Write(
                    TEXT("\t{0}.VolumeScattering=max({1},0);{0}.VolumeAbsorption=max({2},0);{0}.VolumeEmission=max({3},"
                         "0);{0}.VolumeAnisotropy=clamp({4},-.99,.99);{0}.HasVolumeCoefficients=1;\n"),
                    value.Value, scattering.Value, absorption.Value, emission.Value, phase.Value);
                _writer.Write(
                    TEXT("\t{0}.Opacity=max(Luminance({0}.VolumeScattering+{0}.VolumeAbsorption),0);{0}.Color={0}."
                         "VolumeScattering/max({0}.Opacity,.000001);{0}.Emissive={0}.VolumeEmission/"
                         "max({0}.Opacity,.000001);\n"),
                    value.Value);
            }
            else if (node->TypeID == 2414)
            {
                _extendedLighting = true;
                auto previous = writeLocal(ValueType::Int, TEXT("BE_ActiveLight"), node);
                _writer.Write(TEXT("\t{0}.Emissive=0;\n\tfor(BE_ActiveLight=-1;BE_ActiveLight<(int)GetLocalLightsCount("
                                   ");BE_ActiveLight++)\n\t{{\n\tif(!BE_HasLight(BE_ActiveLight))continue;\n"),
                              value.Value);
                auto shaders = _shaderResults;
                _shaderResults.Clear();
                clearCache();
                bool oldContext = _lightEvaluationContext;
                _lightEvaluationContext = true;
                auto diffuseLight = vector(TEXT("Diffuse Light"), Float3::Zero),
                     diffuseColor = vector(TEXT("Diffuse Color"), Float3::One);
                auto glossyLight = vector(TEXT("Glossy Light"), Float3::Zero),
                     glossyColor = vector(TEXT("Glossy Color"), Float3::One);
                auto transmissionLight = vector(TEXT("Transmission Light"), Float3::Zero),
                     transmissionColor = vector(TEXT("Transmission Color"), Float3::One);
                _writer.Write(TEXT("\t{0}.Emissive+={1}*{2}+{3}*{4}+{5}*{6};\n\t}}\n\tBE_ActiveLight={7};\n"),
                              value.Value, diffuseLight.Value, diffuseColor.Value, glossyLight.Value, glossyColor.Value,
                              transmissionLight.Value, transmissionColor.Value, previous.Value);
                _lightEvaluationContext = oldContext;
                _shaderResults = MoveTemp(shaders);
                InvalidateExecutionCache();
            }
            else
            {
                if (GetRootLayer()->Domain != MaterialDomain::Surface)
                {
                    error(TEXT("This closure requires a V2 surface lighting context."));
                    return;
                }
                _extendedLighting = true;
                auto color = vector(TEXT("Color"), Float3(.8f));
                if (index(TEXT("Base Color")) >= 0)
                    color = vector(TEXT("Base Color"), Float3(.8f));
                auto roughness = scalar(TEXT("Roughness"), .5f), anisotropy = scalar(TEXT("Anisotropy"), 0),
                     ior = scalar(TEXT("IOR"), 1.5f), size = scalar(TEXT("Size"), .5f),
                     smooth = scalar(TEXT("Smooth"), 0), rotation = scalar(TEXT("Rotation"), 0);
                auto normal = tryGetValue(node->TryGetBox(index(TEXT("Normal"))), getNormal).AsFloat3();
                auto tangent =
                    tryGetValue(node->TryGetBox(index(TEXT("Tangent"))), Value(ValueType::Float3, TEXT("input.TBN[0]")))
                        .AsFloat3();
                auto eta = vector(TEXT("IOR"), Float3(1.5f)), extinction = vector(TEXT("Extinction"), Float3::Zero);
                int closureKind = node->TypeID - 2400;
                if (node->TypeID == 2404)
                {
                    roughness = scalar(TEXT("RoughnessU"), .1f);
                    anisotropy = scalar(TEXT("RoughnessV"), 1);
                    rotation = scalar(TEXT("Offset"), 0);
                    if (integer(TEXT("component"), 0) == 1)
                        closureKind = 44;
                }
                if (node->TypeID == 2405)
                {
                    auto melanin = scalar(TEXT("Melanin"), .8f), redness = scalar(TEXT("Melanin Redness"), 1),
                         tint = vector(TEXT("Tint"), Float3::One),
                         absorb = vector(TEXT("Absorption Coefficient"), Float3(.2f));
                    color = writeLocal(ValueType::Float3,
                                       String::Format(TEXT("BE_HairColor({0},{1},{2},{3},{4},{5})"),
                                                      integer(TEXT("parametrization"), 2), color.Value, melanin.Value,
                                                      redness.Value, tint.Value, absorb.Value),
                                       node);
                    anisotropy = scalar(TEXT("Radial Roughness"), .3f);
                    rotation = scalar(TEXT("Offset"), .035f);
                    eta = writeLocal(ValueType::Float3,
                                     String::Format(TEXT("float3({0},{1},{2})"), scalar(TEXT("Reflection"), 1).Value,
                                                    scalar(TEXT("Transmission"), 1).Value,
                                                    scalar(TEXT("Secondary Reflection"), 1).Value),
                                     node);
                    auto random =
                        tryGetValue(node->TryGetBox(13), Value(ValueType::Float, TEXT("GetPerInstanceRandom(input)")))
                            .AsFloat();
                    auto randomRoughness = scalar(TEXT("Random Roughness"), 0),
                         randomColor = scalar(TEXT("Random Color"), 0);
                    roughness = writeLocal(ValueType::Float,
                                           String::Format(TEXT("saturate({0}*(1+{1}*(2*saturate({2})-1)))"),
                                                          roughness.Value, randomRoughness.Value, random.Value),
                                           node);
                    anisotropy = writeLocal(ValueType::Float,
                                            String::Format(TEXT("saturate({0}*(1+{1}*(2*saturate({2})-1)))"),
                                                           anisotropy.Value, randomRoughness.Value, random.Value),
                                            node);
                    color = writeLocal(ValueType::Float3,
                                       String::Format(TEXT("saturate({0}*(1+{1}*(2*saturate({2})-1)))"), color.Value,
                                                      randomColor.Value, random.Value),
                                       node);
                    smooth = scalar(TEXT("Coat"), 0);
                    size = scalar(TEXT("Aspect Ratio"), 1);
                }
                if (node->TypeID == 2406 && integer(TEXT("fresnel_type"), 1) == 1)
                {
                    eta = vector(TEXT("Edge Tint"), Float3::One);
                    extinction = Value(Float3::Zero);
                }
                if (node->TypeID == 2410 && integer(TEXT("component"), 0) == 1)
                    closureKind = 110;
                if (node->TypeID == 2415)
                {
                    eta = vector(TEXT("Radius"), Float3(1, .2f, .1f));
                    size = scalar(TEXT("Scale"), .05f);
                }
                if (node->TypeID == 2402 || node->TypeID == 2403 || node->TypeID == 2406)
                    size = Value(10 + integer(TEXT("distribution"), 1));

                _writer.Write(TEXT("\t{0}.Color={1};{0}.Roughness=saturate({2});{0}.TangentNormal="
                                   "TransformWorldVectorToTangent(input,{3});\n"),
                              value.Value, color.Value, roughness.Value, normal.Value);
                _writer.Write(TEXT("\t{0}.Emissive=BE_ClosureRadiance(input,{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{"
                                   "11},{12});\n"),
                              value.Value, closureKind, color.Value, roughness.Value, anisotropy.Value, normal.Value,
                              tangent.Value, eta.Value, extinction.Value, ior.Value, size.Value, smooth.Value,
                              rotation.Value);
                if (node->TypeID == 2412)
                {
                    auto specular = vector(TEXT("Specular"), Float3(.5f)),
                         emitted = vector(TEXT("Emissive Color"), Float3::Zero), coat = scalar(TEXT("Clear Coat"), 0),
                         coatRoughness = scalar(TEXT("Clear Coat Roughness"), .03f);
                    auto transparency = scalar(TEXT("Transparency"), 0);
                    _writer.Write(TEXT("\t{0}.Specular=Luminance({1});{0}.Emissive={2}+BE_ClosureRadiance(input,1,{3},{"
                                       "4},0,{5},{6},1.5,0,1.5,.5,0,0)+BE_ClosureRadiance(input,3,{1},{4},0,{5},{6},1."
                                       "5,0,1.5,.5,0,0)+max({7},0)*BE_ClosureRadiance(input,3,float3(.04,.04,.04),{8},"
                                       "0,{5},{6},1.5,0,1.5,.5,0,0);{0}.Opacity=1-saturate({9});\n"),
                                  value.Value, specular.Value, emitted.Value, color.Value, roughness.Value,
                                  normal.Value, tangent.Value, coat.Value, coatRoughness.Value, transparency.Value);
                }
                if (node->TypeID == 2402 || node->TypeID == 2408)
                {
                    if (node->TypeID == 2408)
                        _writer.Write(TEXT("\t{0}.Emissive=0;\n"), value.Value);
                    auto scene = findOrAddSceneTexture(MaterialSceneTextures::SceneColor);
                    _writer.Write(TEXT("\t{0}.Emissive+=BE_Transmission(input,{1},{2},{3},{4},{5},{6});{0}.Opacity=1;{"
                                       "0}.Refraction=1;\n"),
                                  value.Value, scene.ShaderName, color.Value, normal.Value, ior.Value,
                                  node->TypeID - 2400, roughness.Value);
                }
            }
            _treeLayer->UsageFlags |= MaterialUsageFlags::UseEmissive | MaterialUsageFlags::UseNormal;
        }
    }
    _shaderResults.Remove(box);
    _shaderResults.Add(box, value);
}
bool MaterialGenerator::WriteBlenderOutputs(MaterialLayer *layer, const Value &material)
{
    bool aov = false;
    bool slots[3] = {};
    const auto *pipeline = Renderer::GetPipeline();
    for (auto &node : layer->Graph.Nodes)
    {
        if (node.Type == GRAPH_NODE_MAKE_TYPE(1, 2431))
        {
            Value ignored;
            ProcessBlenderExtended(node.TryGetBox(64), &node, ignored);
        }
        if (node.Type != GRAPH_NODE_MAKE_TYPE(1, 2425))
            continue;
        auto *color = node.TryGetBox(0);
        auto *scalar = node.TryGetBox(1);
        if ((!color || !color->HasConnection()) && (!scalar || !scalar->HasConnection()))
            continue;
        if (layer->Domain != MaterialDomain::Surface || layer->BlendMode != MaterialBlendMode::Opaque)
        {
            _unsupportedInput = true;
            OnError(&node, nullptr, TEXT("AOV Output requires an opaque V2 surface draw."));
            continue;
        }
        const String name((StringView)node.Values[0]);
        int slot = -1;
        for (int i = 0; i < 3; i++)
        {
            const String expected = pipeline && pipeline->MaterialAOVs.Count() > i ? pipeline->MaterialAOVs[i]
                                                                                   : String::Format(TEXT("AOV{0}"), i);
            if (name == expected)
                slot = i;
        }
        if (slot < 0 || slots[slot])
        {
            _unsupportedInput = true;
            OnError(&node, nullptr,
                    TEXT("AOV name must select a unique configured pipeline attachment (default AOV0/AOV1/AOV2)."));
            continue;
        }
        slots[slot] = true;
        aov = true;
        if (color && color->HasConnection())
        {
            auto v = tryGetValue(color, Value(Float4::Zero)).AsFloat4();
            _writer.Write(TEXT("\t{0}.AOV{1}={2};\n"), material.Value, slot, v.Value);
        }
        else
        {
            auto v = tryGetValue(scalar, Value::Zero).AsFloat();
            _writer.Write(TEXT("\t{0}.AOV{1}=float4({2},0,0,1);\n"), material.Value, slot, v.Value);
        }
    }
    return aov;
}
#endif
