// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/RendererV2/RenderPipeline.h"

void MaterialGenerator::ProcessBlenderInput(Box* box, Node* node, Value& value)
{
    // Availability is owned by the active pipeline. Keep this check identical
    // to the editor query; the lowering below still validates actual bindings.
    auto* pipeline = Renderer::GetPipeline();
    const auto support = pipeline ? pipeline->GetMaterialInputSupportReason(node->TypeID, 1, box->ID) :
        RenderPipeline::GetDefaultMaterialInputSupportReason(node->TypeID, 1, box->ID);
    if (support.HasChars())
    {
        _unsupportedInput = true;
        OnError(node, box, support);
        value = Value::Zero;
        return;
    }
    if(node->TypeID==2107 && EnumHasAnyFlags(GetRootLayer()->FeaturesFlags,MaterialFeaturesFlags::LightProfile))
    {
        if(box->ID==64){GetRootLayer()->FeaturesFlags|=MaterialFeaturesFlags::LightInfoColor;value=Value(ValueType::Float4,TEXT("float4(ProfileLightColor,1)"));}
        else if(box->ID==65){GetRootLayer()->FeaturesFlags|=MaterialFeaturesFlags::LightInfoPower;value=Value(ValueType::Float,TEXT("ProfileLightPower"));}
        else {GetRootLayer()->FeaturesFlags|=MaterialFeaturesFlags::LightInfoPosition;value=Value(ValueType::Float3,TEXT("ProfileLightPosition"));}
        return;
    }
    if(_lightEvaluationContext&&(node->TypeID==2106||node->TypeID==2107||node->TypeID==2109))
    {
        _extendedLighting=true;
        if(node->TypeID==2107)
        {
            if(box->ID==64)value=Value(ValueType::Float4,TEXT("float4(BE_Light(BE_ActiveLight).Color/max(Luminance(BE_Light(BE_ActiveLight).Color),.000001),1)"));
            else if(box->ID==65)value=Value(ValueType::Float,TEXT("Luminance(BE_Light(BE_ActiveLight).Color)"));
            else value=Value(ValueType::Float3,TEXT("BE_Light(BE_ActiveLight).Position+WorldOrigin"));
            return;
        }
        auto position=tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,TEXT("input.WorldPosition"))).AsFloat3();
        auto normal=node->TypeID==2109?getNormal:tryGetValue(node->TryGetBox(1),getNormal).AsFloat3();
        auto rough=node->TypeID==2109?Value(.5f):tryGetValue(node->TryGetBox(2),8,Value(.5f));
        auto evaluated=writeLocal(ValueType::Float4,String::Format(TEXT("BE_EvaluateLight(input,{0},{1},{2},{3})"),position.Value,normal.Value,rough.Value,node->TypeID==2106?(int32)node->Values[0]:0),node);
        if(node->TypeID==2109)value=writeLocal(ValueType::Float4,String::Format(TEXT("float4({0}.yyy,1)"),evaluated.Value),node);
        else if(box->ID==64)value=evaluated.GetX();
        else if(box->ID==65)value=evaluated.GetY();
        else if(box->ID==66)value=Value(ValueType::Float3,String::Format(TEXT("BE_LightVector(BE_ActiveLight,{0})"),position.Value));
        else value=evaluated.GetZ();
        return;
    }
    // This pass ports node interfaces. Renderer-dependent inputs must never
    // silently compile to zero, white, an unrelated UV channel or another input.
    const Char* name = nullptr;
    const Char* context = nullptr;
    switch (node->TypeID)
    {
    case 2000: name = TEXT("Ambient Occlusion"); context = TEXT("ambient occlusion queries"); break;
    case 2001: name = TEXT("Attribute"); context = TEXT("attribute bindings"); break;
    case 2002: name = TEXT("Bevel"); context = TEXT("bevel normal queries"); break;
    case 2005: name = TEXT("Curves Info"); context = TEXT("curve and strand data"); break;
    case 2009: name = TEXT("Light Path"); context = TEXT("ray path state"); break;
    case 2011:
    {
        const bool volume = _treeLayer->Domain == MaterialDomain::Surface && _volumeOutput && _treeType == MaterialTreeType::PixelShader;
        if (_treeLayer->Domain != MaterialDomain::Particle && _treeLayer->Domain != MaterialDomain::VolumeParticle && !volume)
        {
            name = TEXT("Particle Info"); context = TEXT("a particle render context");
            break;
        }
        if (volume) _includes.Add(TEXT("./Flax/Math/VolumeParticle.hlsl"));
        switch (box->ID)
        {
        case 64: value = AccessParticleAttribute(node, TEXT("Index"), ParticleAttributeValueTypes::Uint).Cast(ValueType::Float); return;
        case 65: value = AccessParticleAttribute(node, TEXT("Random"), ParticleAttributeValueTypes::Float); return;
        case 66: value = AccessParticleAttribute(node, TEXT("Age"), ParticleAttributeValueTypes::Float); return;
        case 67: value = AccessParticleAttribute(node, TEXT("Lifetime"), ParticleAttributeValueTypes::Float); return;
        case 68: value = AccessParticleAttribute(node, TEXT("Position"), ParticleAttributeValueTypes::Float3, nullptr, ParticleAttributeSpace::LocalPosition); return;
        case 69: value = AccessParticleAttribute(node, TEXT("Size"), ParticleAttributeValueTypes::Float); return;
        case 70: value = AccessParticleAttribute(node, TEXT("Velocity"), ParticleAttributeValueTypes::Float3, nullptr, ParticleAttributeSpace::LocalDirection); return;
        case 71: value = AccessParticleAttribute(node, TEXT("AngularVelocity"), ParticleAttributeValueTypes::Float3); return;
        }
        name = TEXT("Particle Info"); context = TEXT("a valid particle output socket");
        break;
    }
    case 2012: name = TEXT("Point Info"); context = TEXT("point cloud attributes"); break;
    case 2014:
    {
        if(node->Values.Count()<3||_volumeOutput){OnError(node,box,TEXT("Tangent requires mesh surface coordinates."));_unsupportedInput=true;value=Value::Zero;return;}
        int mode=(int32)node->Values[0],axis=(int32)node->Values[1];
        _includes.Add(TEXT("./Flax/Math/MaterialMeshInputs.hlsl"));
        if(mode==0)
        {
            if(axis<0||axis>2){OnError(node,box,TEXT("Invalid tangent axis."));_unsupportedInput=true;value=Value::Zero;return;}
            value=writeLocal(ValueType::Float3,String::Format(TEXT("MaterialRadialTangent(input.WorldPosition,input.TBN[2],input.Object.WorldMatrix,input.Object.GeometrySize,{0})"),axis),node);
        }
        else if(mode==1)
        {
            String name((StringView)node->Values[2]);int uv=-1;
            if(name.IsEmpty()||name==TEXT("UVMap")||name==TEXT("UV0"))uv=0;
            for(int i=1;i<4;i++)if(name==String::Format(TEXT("UV{0}"),i))uv=i;
            if(uv<0){OnError(node,box,TEXT("This mesh binding exposes UV0 through UV3. Imported UV names are not retained; use an empty name or UV0 for its authored tangent."));_unsupportedInput=true;value=Value::Zero;return;}
            if(uv==0)value=Value(ValueType::Float3,TEXT("MaterialSurfaceTangent(input.TBN[0],input.TBN[2])"));
            else if(_treeType!=MaterialTreeType::PixelShader){OnError(node,box,TEXT("Secondary UV tangents require pixel derivatives."));_unsupportedInput=true;value=Value::Zero;return;}
            else value=writeLocal(ValueType::Float3,String::Format(TEXT("MaterialUVTangent(input.WorldPosition,input.TBN[2],input.TBN[0],input.TexCoords[{0}])"),uv),node);
        }
        else{OnError(node,box,TEXT("Invalid tangent mode."));_unsupportedInput=true;value=Value::Zero;}
        return;
    }
    case 2019: name = TEXT("Volume Info"); context = TEXT("volume grid attributes"); break;
    case 2020:
    {
        if(node->Values.Count()<7||_volumeOutput||_treeType!=MaterialTreeType::PixelShader||GetRootLayer()->Domain!=MaterialDomain::Surface||
           EnumHasAnyFlags(GetRootLayer()->FeaturesFlags,MaterialFeaturesFlags::WorldOutput|MaterialFeaturesFlags::LightProfile))
        {OnError(node,box,TEXT("Wireframe requires a triangle mesh surface pixel shader."));_unsupportedInput=true;value=Value::Zero;return;}
        GetRootLayer()->FeaturesFlags|=MaterialFeaturesFlags::WireframeNode;
        auto size=tryGetValue(node->TryGetBox(0),6,Value(.01f)).AsFloat();
        value=writeLocal(ValueType::Float,String::Format(TEXT("MaterialWireframe(input,{0},{1})"),size.Value,(bool)node->Values[0]?1:0),node);
        return;
    }
    case 2105:
        GetRootLayer()->FeaturesFlags |= MaterialFeaturesFlags::SceneTime;
        if(box->ID==64)value=getScaledTime;
        else if(box->ID==65)value=Value(ValueType::Float,TEXT("(ScaledTimeParam * SceneFrameRate)"));
        else {OnError(node,box,TEXT("Invalid Scene Time output."));_unsupportedInput=true;value=Value::Zero;}
        return;
    case 2106: name = TEXT("Light Evaluation"); context = TEXT("light accumulation context"); break;
    case 2107:
        _unsupportedInput=true;OnError(node,box,TEXT("Light Info requires Light Output, or an input branch of Light Accumulation. A standalone surface/volume preview has no current light."));value=Value::Zero;return;
    case 2108: name = TEXT("Raycast"); context = TEXT("ray intersection queries"); break;
    case 2109: name = TEXT("Shadow Raycast"); context = TEXT("light accumulation and shadow queries"); break;
    case 2110:
        value = Value(ValueType::Int, TEXT("MATERIAL_PLATFORM"));
        return;
    case 2100: // Boolean, Integer and Vector are literal values, not renderer inputs.
    case 2101:
    case 2104:
    {
        if (box->ID != 64 || node->Values.Count() < 7)
        {
            _unsupportedInput = true;
            OnError(node, box, TEXT("Invalid Blender constant node."));
            value = Value::Zero;
            return;
        }
        const auto type = node->TypeID == 2100 ? ValueType::Bool : node->TypeID == 2101 ? ValueType::Int : ValueType::Float3;
        value = tryGetValue(node->TryGetBox(0), 6, Value(node->Values[6])).Cast(type);
        return;
    }
    case 2004:
        if (node->Values.HasItems() && node->Values[0].Type.Type == VariantType::String && !((StringView)node->Values[0]).IsEmpty())
        {
            name = TEXT("Color Attribute"); context = TEXT("named colour layers");
        }
        break;
    case 2007:
        if (box->ID == 69 || box->ID == 71 || box->ID == 72)
        {
            name = TEXT("Geometry"); context = TEXT("triangle parametric, pointiness or island attributes");
        }
        break;
    case 2010:
        if (box->ID >= 65 && box->ID <= 68)
        {
            name = TEXT("Object Info"); context = TEXT("object colour and pass indices");
        }
        break;
    case 2015:
        if (node->Values.Count() >= 2 &&
            ((node->Values[0].Type.Type == VariantType::Guid && (Guid)node->Values[0] != Guid::Empty) ||
             (node->Values[1].Type.Type == VariantType::Bool && (bool)node->Values[1])))
        {
            name = TEXT("Texture Coordinate"); context = TEXT("object and instancer coordinate bindings");
        }
        break;
    case 2017:
        if (node->Values.Count() >= 2 &&
            ((node->Values[0].Type.Type == VariantType::Bool && (bool)node->Values[0]) ||
             (node->Values[1].Type.Type == VariantType::String && !((StringView)node->Values[1]).IsEmpty())))
        {
            name = TEXT("UV Map"); context = TEXT("named UV and instancer bindings");
        }
        break;
    case 2003:
    case 2006:
    case 2008:
    case 2013:
    case 2018:
        break;
    default:
        _unsupportedInput = true;
        OnError(node, box, TEXT("Unregistered material Input node."));
        value = Value::Zero;
        return;
    }
    if (name)
    {
        _unsupportedInput = true;
        OnError(node, box, String::Format(TEXT("Input node '{0}' is unsupported by this material renderer (requires {1}). The node interface is available; renderer implementation is pending."), name, context));
        value = Value::Zero; // Error recovery only: Generate fails, so this never becomes a shader result.
        return;
    }
    ProcessBlenderUtility(box, node, value);
}
#endif
