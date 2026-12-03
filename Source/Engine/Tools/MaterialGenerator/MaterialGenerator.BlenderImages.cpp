// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"
#include "Engine/Content/Assets/Texture.h"
void MaterialGenerator::ProcessBlenderImage(Box* box,Node* node,Value& value)
{
    if (node->TypeID == 2095)
    {
        if (node->Values.Count() < 8) { OnError(node, box, TEXT("Invalid Texture Baker data.")); return; }
        const Guid image = (Guid)node->Values[0];
        if (image.IsValid() && !(bool)node->Values[7])
        {
            const auto texture = findOrAddTexture(image);
            const auto uv = GetRootLayer()->Domain == MaterialDomain::Surface ? String::Format(TEXT("input.TexCoords[{0}]"), Math::Clamp((int32)node->Values[2] - 1, 0, 3)) : String(TEXT("input.TexCoord"));
            value = writeLocal(ValueType::Float4, String::Format(_treeType == MaterialTreeType::PixelShader ? TEXT("{0}.Sample(SamplerLinearClamp,{1})") : TEXT("{0}.SampleLevel(SamplerLinearClamp,{1},0)"), texture.ShaderName, uv), node);
        }
        else
        {
            auto r = tryGetValue(node->TryGetBox(0), 3, Value::Zero).AsFloat();
            auto g = tryGetValue(node->TryGetBox(1), 4, Value::Zero).AsFloat();
            auto b = tryGetValue(node->TryGetBox(2), 5, Value::Zero).AsFloat();
            auto a = tryGetValue(node->TryGetBox(3), 6, Value::One).AsFloat();
            value = writeLocal(ValueType::Float4, String::Format(TEXT("float4({0},{1},{2},{3})"), r.Value, g.Value, b.Value, a.Value), node);
        }
        return;
    }
    const bool environment=node->TypeID==2072;
    value=Value::Zero;
    if(node->Values.Count()<(environment?3:5)){OnError(node,box,TEXT("Invalid image texture data."));return;}
    const Guid image=(Guid)node->Values[0];
    if(!image.IsValid()) {value=box->ID==65?Value::One:Value(Float4(1,0,1,1));return;}
    const int32 interpolation=(int32)node->Values[1],projection=(int32)node->Values[2],extension=environment?0:(int32)node->Values[3];
    if(interpolation<0||interpolation>3||projection<0||projection>(environment?1:3)||extension<0||extension>3){OnError(node,box,TEXT("Invalid image sampling mode."));return;}
    _includes.Add(TEXT("./Flax/Math/BlenderUtility.hlsl"));
    _includes.Add(TEXT("./Flax/Math/BlenderImages.hlsl"));
    const auto layer=GetRootLayer();const bool surface=layer&&layer->Domain==MaterialDomain::Surface;
    const String uv=surface?TEXT("float3(input.TexCoords[0],0)"):TEXT("float3(input.TexCoord,0)");
    auto vector=tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,environment?TEXT("input.WorldPosition"):uv)).AsFloat3();
    auto texture=findOrAddTexture(image);
    const auto sourceTexture=Assets.Load<Texture>(image);
    const bool encodedNormal=sourceTexture&&sourceTexture->IsNormalMap();
    String expression;
    const bool derivatives=_treeType==MaterialTreeType::PixelShader;
    if(environment)
        expression=String::Format(TEXT("BU_ImageSample({0},BU_EnvironmentUV({1},{2}),{3},0,{4})"),texture.ShaderName,vector.Value,projection,interpolation,derivatives?1:0);
    else
    {
        const auto blend=tryGetValue(node->TryGetBox(1),4,Value::Zero).AsFloat();
        expression=String::Format(TEXT("BU_Image({0},{1},{2},{3},{4},{5},{6},{7})"),texture.ShaderName,vector.Value,surface?TEXT("input.TBN[2]"):TEXT("float3(0,0,1)"),projection,interpolation,extension,blend.Value,derivatives?1:0);
    }
    auto sampled=writeLocal(ValueType::Float4,expression,node);
    // Flax normal textures can be stored in two-channel formats. Reconstruct
    // the encoded blue component before passing the colour to Normal Map.
    if(encodedNormal)
        sampled=writeLocal(ValueType::Float4,String::Format(TEXT("float4({0}.xy,sqrt(saturate(1-dot({0}.xy*2-1,{0}.xy*2-1)))*.5+.5,{0}.a)"),sampled.Value),node);
    value=box->ID==65?sampled.GetW():sampled;
}
#endif
