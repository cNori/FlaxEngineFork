// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"
void MaterialGenerator::ProcessBlenderUtility(Box* box, Node* node, Value& value)
{
    if(node->TypeID==2054||node->TypeID==2057||node->TypeID==2060||node->TypeID==2088){ProcessBlenderCurve(box,node,value);return;}
    if(node->TypeID==2072||node->TypeID==2075||node->TypeID==2095){ProcessBlenderImage(box,node,value);return;}
    _includes.Add(TEXT("./Flax/Math/BlenderUtility.hlsl"));
    switch(node->TypeID==2216?2061:node->TypeID==2217?2063:node->TypeID)
    {
    case 2003: // CameraData
    {
        if(node->Values.Count() < 6) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String(TEXT("BU_Normalize(mul(float4(input.WorldPosition,1),ViewMatrix).xyz)"));}
        if(box->ID==65) {type=ValueType::Float;expression=String(TEXT("mul(float4(input.WorldPosition,1),ViewMatrix).z"));}
        if(box->ID==66) {type=ValueType::Float;expression=String(TEXT("distance(ViewPos,input.WorldPosition)"));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2004: // VertexColor
    {
        if(node->Values.Count() < 6) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        String expression;
        ValueType type=ValueType::Float;
        _treeLayer->UsageFlags |= MaterialUsageFlags::UseVertexColor;
        if(box->ID==64) {type=ValueType::Float4;expression=String(TEXT("GetVertexColor(input)"));}
        if(box->ID==65) {type=ValueType::Float;expression=String(TEXT("GetVertexColor(input).a"));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2006: // Fresnel
    {
        if(node->Values.Count() < 8) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),Value(ValueType::Float3,TEXT("input.TBN[2]"))).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("BU_Fresnel(input.TwoSidedSign<0?1/max({0},1e-5):{0},dot(BU_Normalize({1}),BU_Normalize(ViewPos-input.WorldPosition)))"),a0.Value,a1.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2007: // NewGeometry
    {
        if(node->Values.Count() < 6) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        String expression;
        ValueType type=ValueType::Float;
        if(box->ID==69||box->ID==72) {OnError(node,box,TEXT("Triangle parametric coordinates / random per island require mesh attribute bindings."));value=Value::Zero;return;}
        if(box->ID==64) {type=ValueType::Float3;expression=String(_volumeOutput && EnumHasAnyFlags(GetRootLayer()->FeaturesFlags,MaterialFeaturesFlags::WorldOutput) ? TEXT("input.WorldPosition-GetObjectPosition(input)") : TEXT("input.WorldPosition"));}
        if(box->ID==65) {type=ValueType::Float3;expression=String(TEXT("input.TBN[2]"));}
        if(box->ID==66) {type=ValueType::Float3;expression=String(TEXT("input.TBN[0]"));}
        if(box->ID==67) {type=ValueType::Float3;expression=String(TEXT("BU_Normalize(cross(ddx(input.WorldPosition),ddy(input.WorldPosition)))*input.TwoSidedSign"));}
        if(box->ID==68) {type=ValueType::Float3;expression=String(TEXT("BU_Normalize(ViewPos-input.WorldPosition)"));}
        if(box->ID==69) {type=ValueType::Float3;expression=String(TEXT("float3(input.TexCoords[0],0)"));}
        if(box->ID==70) {type=ValueType::Float;expression=String(TEXT("input.TwoSidedSign<0?1.0:0.0"));}
        if(box->ID==71) {type=ValueType::Float;expression=String(TEXT("0.0"));}
        if(box->ID==72) {type=ValueType::Float;expression=String(TEXT("0.0"));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2008: // LayerWeight
    {
        if(node->Values.Count() < 8) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),Value(ValueType::Float3,TEXT("input.TBN[2]"))).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("BU_Fresnel(max(1-{0},1e-5),dot(BU_Normalize({1}),BU_Normalize(ViewPos-input.WorldPosition)))"),a0.Value,a1.Value);}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("BU_Facing({0},dot(BU_Normalize({1}),BU_Normalize(ViewPos-input.WorldPosition)))"),a0.Value,a1.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2010: // ObjectInfo
    {
        if(node->Values.Count() < 6) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        String expression;
        ValueType type=ValueType::Float;
        if(box->ID>=65&&box->ID<=68) {OnError(node,box,TEXT("Object colour and pass indices require renderer attribute bindings."));value=Value::Zero;return;}
        if(box->ID==64) {type=ValueType::Float3;expression=String(TEXT("GetObjectPosition(input)"));}
        if(box->ID==65) {type=ValueType::Float4;expression=String(TEXT("float4(1,1,1,1)"));}
        if(box->ID==66) {type=ValueType::Float;expression=String(TEXT("1.0"));}
        if(box->ID==67) {type=ValueType::Float;expression=String(TEXT("0.0"));}
        if(box->ID==68) {type=ValueType::Float;expression=String(TEXT("0.0"));}
        if(box->ID==69) {type=ValueType::Float;expression=String(TEXT("GetPerInstanceRandom(input)"));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2013: // RGB
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("{0}"),a0.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2015: // TexCoord
    {
        if(node->Values.Count() < 6) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String(TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"));}
        if(box->ID==65) {type=ValueType::Float3;expression=String(TEXT("BU_Transform(input.TBN[2],2,0,1,input.Object.WorldMatrix,ViewMatrix)"));}
        if(box->ID==66) {type=ValueType::Float3;expression=String(TEXT("float3(input.TexCoords[0],0)"));}
        if(box->ID==67) {type=ValueType::Float3;expression=String(TEXT("BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix)"));}
        if(box->ID==68) {type=ValueType::Float3;expression=String(TEXT("mul(float4(input.WorldPosition,1),ViewMatrix).xyz"));}
        if(box->ID==69) {type=ValueType::Float3;expression=String(TEXT("float3(input.SvPosition.xy*ScreenSize.zw,0)"));}
        if(box->ID==70) {type=ValueType::Float3;expression=String(TEXT("reflect(BU_Normalize(input.WorldPosition-ViewPos),input.TBN[2])"));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2017: // UVMap
    {
        if(node->Values.Count() < 6) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String(TEXT("float3(input.TexCoords[0],0)"));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2018: // Value
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("{0}"),a0.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2048: // BrightContrast
    {
        if(node->Values.Count() < 9) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("BU_BrightContrast({0},{1},{2})"),a0.Value,a1.Value,a2.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2049: // Gamma
    {
        if(node->Values.Count() < 8) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("BU_Gamma({0},{1})"),a0.Value,a1.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2050: // HueSaturation
    {
        if(node->Values.Count() < 11) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a3=tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a4=tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("BU_Hue({0},{1},{2},{3},{4})"),a4.Value,a0.Value,a1.Value,a2.Value,a3.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2051: // Invert
    {
        if(node->Values.Count() < 8) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("float4(lerp(({1}).rgb,1-({1}).rgb,{0}),({1}).a)"),a0.Value,a1.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2053: // Mix
    {
        if(node->Values.Count() < 16) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p1=(int32)node->Values[1];
        if(p1<0||p1>=2) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p2=(int32)node->Values[2];
        if(p2<0||p2>=19) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const bool p3=(bool)node->Values[3];
        const bool p4=(bool)node->Values[4];
        const auto a0=(box->ID!=65||p1==0) ? tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a1=(box->ID==65&&p1!=0) ? tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a2=(box->ID==64) ? tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a3=(box->ID==64) ? tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a4=(box->ID==65) ? tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a5=(box->ID==65) ? tryGetValue(node->TryGetBox(5),11,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a6=(box->ID==66) ? tryGetValue(node->TryGetBox(6),12,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4) : Value::InitForZero(ValueType::Float4);
        const auto a7=(box->ID==66) ? tryGetValue(node->TryGetBox(7),13,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4) : Value::InitForZero(ValueType::Float4);
        const auto a8=(box->ID==67) ? tryGetValue(node->TryGetBox(8),14,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a9=(box->ID==67) ? tryGetValue(node->TryGetBox(9),15,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("lerp({1},{2},{0})"),p3?String::Format(TEXT("saturate({0})"),a0.Value):a0.Value,a2.Value,a3.Value);}
        if(box->ID==65) {type=ValueType::Float3;expression=String::Format(TEXT("lerp({1},{2},{0})"),p1==0?(p3?String::Format(TEXT("saturate({0})"),a0.Value):a0.Value):(p3?String::Format(TEXT("saturate({0})"),a1.Value):a1.Value),a4.Value,a5.Value);}
        if(box->ID==66) {type=ValueType::Float4;expression=String::Format(TEXT("BU_MixColor({1},{2},{0},{3},{4})"),p3?String::Format(TEXT("saturate({0})"),a0.Value):a0.Value,a6.Value,a7.Value,p2,p4?1:0);}
        if(box->ID==67) {type=ValueType::Float3;expression=String::Format(TEXT("BU_RotateMix({0},{1},{2})"),a8.Value,a9.Value,a0.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2055: // Blackbody
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("float4(max(svm_math_blackbody_color_rec709({0}),0),1)"),a0.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2056: // Clamp
    {
        if(node->Values.Count() < 9) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=2) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=p0==0 ? String::Format(TEXT("clamp({0},{1},{2})"),a0.Value,a1.Value,a2.Value) : String::Format(TEXT("clamp({0},min({1},{2}),max({1},{2}))"),a0.Value,a1.Value,a2.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2058: // CombineColor
    {
        if(node->Values.Count() < 9) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=3) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("float4(BU_CombineColor(float3({0},{1},{2}),{3}),1)"),a0.Value,a1.Value,a2.Value,p0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2059: // CombineXYZ
    {
        if(node->Values.Count() < 9) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("float3({0},{1},{2})"),a0.Value,a1.Value,a2.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2061: // MapRange
    {
        if(node->Values.Count() < 18) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p1=(int32)node->Values[1];
        if(p1<0||p1>=2) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const bool p2=(bool)node->Values[2];
        const auto a0=(box->ID==64) ? tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a1=(box->ID==64) ? tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a2=(box->ID==64) ? tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a3=(box->ID==64) ? tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a4=(box->ID==64) ? tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a5=(box->ID==64) ? tryGetValue(node->TryGetBox(5),11,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a6=(box->ID==65) ? tryGetValue(node->TryGetBox(6),12,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a7=(box->ID==65) ? tryGetValue(node->TryGetBox(7),13,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a8=(box->ID==65) ? tryGetValue(node->TryGetBox(8),14,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a9=(box->ID==65) ? tryGetValue(node->TryGetBox(9),15,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a10=(box->ID==65) ? tryGetValue(node->TryGetBox(10),16,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a11=(box->ID==65) ? tryGetValue(node->TryGetBox(11),17,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("BU_Map({0},{1},{2},{3},{4},{5},{6},{7})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,p0,p2?1:0);}
        if(box->ID==65) {type=ValueType::Float3;expression=String::Format(TEXT("BU_Map({0},{1},{2},{3},{4},{5},{6},{7})"),a6.Value,a7.Value,a8.Value,a9.Value,a10.Value,a11.Value,p0,p2?1:0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2062: // Math
    {
        if(node->Values.Count() < 9) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=41) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const bool p1=(bool)node->Values[1];
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=(!(p0==7||p0==8||p0==9||p0==10||p0==15||(p0>=19&&p0<=23)||(p0>=29&&p0!=35))) ? tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a2=(p0==4||p0==16||p0==17||p0==18||p0==26) ? tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;
        if(p1) { /* clamp below after evaluating */ }
        if(box->ID==64) {type=ValueType::Float;expression=p1 ? String::Format(TEXT("saturate(BU_Math({0},{1},{2},{3}))"),p0,a0.Value,a1.Value,a2.Value) : String::Format(TEXT("BU_Math({0},{1},{2},{3})"),p0,a0.Value,a1.Value,a2.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2064: // RGBToBW
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("dot(({0}).rgb,float3(0.2126,0.7152,0.0722))"),a0.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2065: // SeparateColor
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=3) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("BU_SeparateColor(({0}).rgb,{1}).x"),a0.Value,p0);}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("BU_SeparateColor(({0}).rgb,{1}).y"),a0.Value,p0);}
        if(box->ID==66) {type=ValueType::Float;expression=String::Format(TEXT("BU_SeparateColor(({0}).rgb,{1}).z"),a0.Value,p0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2066: // SeparateXYZ
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("({0}).x"),a0.Value);}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("({0}).y"),a0.Value);}
        if(box->ID==66) {type=ValueType::Float;expression=String::Format(TEXT("({0}).z"),a0.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2068: // VectorMath
    {
        if(node->Values.Count() < 10) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=27) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        const auto a1=(!(p0==12||p0==13||p0==14||p0==15||p0==18||p0==19||p0==20||p0>=24)) ? tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a2=(p0==4||p0==9||p0==22) ? tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a3=(p0==8||p0==13) ? tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("BU_VectorMath({0},{1},{2},{3},{4})"),p0,a0.Value,a1.Value,a2.Value,a3.Value);}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("BU_VectorMath({0},{1},{2},{3},{4}).x"),p0,a0.Value,a1.Value,a2.Value,a3.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2069: // Wavelength
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("float4(BU_Wavelength({0}),1)"),a0.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2070: // TexBrick
    {
        if(node->Values.Count() < 16) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto property0=tryGetValue(node->TryGetBox(32),0,Value::Zero).Cast(ValueType::Float);
        const auto p0=property0.Value;
        const auto property1=tryGetValue(node->TryGetBox(33),1,Value::Zero).Cast(ValueType::Int);
        const auto p1=property1.Value;
        const auto property2=tryGetValue(node->TryGetBox(34),2,Value::Zero).Cast(ValueType::Float);
        const auto p2=property2.Value;
        const auto property3=tryGetValue(node->TryGetBox(35),3,Value::Zero).Cast(ValueType::Int);
        const auto p3=property3.Value;
        const auto a0=tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,(GetRootLayer()->Domain==MaterialDomain::Surface?TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"):TEXT("float3(input.TexCoord,0)")))).Cast(ValueType::Float3);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        const auto a3=tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        const auto a4=tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a5=tryGetValue(node->TryGetBox(5),11,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a6=tryGetValue(node->TryGetBox(6),12,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a7=tryGetValue(node->TryGetBox(7),13,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a8=tryGetValue(node->TryGetBox(8),14,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a9=tryGetValue(node->TryGetBox(9),15,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("float4(({0}).rgb,1)"),String::Format(TEXT("BU_Brick({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12},{13})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,a9.Value,p0,p1,p2,p3));}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("({0}).a"),String::Format(TEXT("BU_Brick({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12},{13})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,a9.Value,p0,p1,p2,p3));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2071: // TexChecker
    {
        if(node->Values.Count() < 10) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,(GetRootLayer()->Domain==MaterialDomain::Surface?TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"):TEXT("float3(input.TexCoord,0)")))).Cast(ValueType::Float3);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        const auto a3=tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("lerp({0},{1},BU_Checker({2},{3}))"),a1.Value,a2.Value,a0.Value,a3.Value);}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("BU_Checker({0},{1})"),a0.Value,a3.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2073: // TexGradient
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=7) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,(GetRootLayer()->Domain==MaterialDomain::Surface?TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"):TEXT("float3(input.TexCoord,0)")))).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("float4(BU_Gradient({0},{1}).xxx,1)"),a0.Value,p0);}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("BU_Gradient({0},{1})"),a0.Value,p0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2076: // TexMagic
    {
        if(node->Values.Count() < 9) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=11) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,(GetRootLayer()->Domain==MaterialDomain::Surface?TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"):TEXT("float3(input.TexCoord,0)")))).Cast(ValueType::Float3);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("float4({0},1)"),String::Format(TEXT("svm_magic({0},{1},{2},{3})"),a0.Value,a1.Value,p0,a2.Value));}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("dot({0},float3(1.0/3,1.0/3,1.0/3))"),String::Format(TEXT("svm_magic({0},{1},{2},{3})"),a0.Value,a1.Value,p0,a2.Value));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2077: // TexNoise
    {
        if(node->Values.Count() < 15) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p1=(int32)node->Values[1];
        if(p1<0||p1>=5) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const bool p2=(bool)node->Values[2];
        const auto a0=(p0!=0) ? tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,(GetRootLayer()->Domain==MaterialDomain::Surface?TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"):TEXT("float3(input.TexCoord,0)")))).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a1=(p0==0||p0==3) ? tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a3=tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a4=tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a5=tryGetValue(node->TryGetBox(5),11,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a6=(p1!=0&&p1!=3) ? tryGetValue(node->TryGetBox(6),12,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a7=(p1==1||p1==2) ? tryGetValue(node->TryGetBox(7),13,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a8=tryGetValue(node->TryGetBox(8),14,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("({0}).a"),String::Format(TEXT("BU_Noise({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,p0,p1,p2?1:0,box->ID==65?1:0));}
        if(box->ID==65) {type=ValueType::Float4;expression=String::Format(TEXT("float4(({0}).rgb,1)"),String::Format(TEXT("BU_Noise({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,p0,p1,p2?1:0,box->ID==65?1:0));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2080: // TexVoronoi
    {
        if(node->Values.Count() < 15) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p1=(int32)node->Values[1];
        if(p1<0||p1>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p2=(int32)node->Values[2];
        if(p2<0||p2>=5) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const bool p3=(bool)node->Values[3];
        const auto a0=(p0!=0) ? tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,(GetRootLayer()->Domain==MaterialDomain::Surface?TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"):TEXT("float3(input.TexCoord,0)")))).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a1=(p0==0||p0==3) ? tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a3=(p2!=4) ? tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a4=(p2!=4) ? tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a5=(p2!=4) ? tryGetValue(node->TryGetBox(5),11,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a6=(p2==2) ? tryGetValue(node->TryGetBox(6),12,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a7=(p1==3&&p0!=0&&p2<3) ? tryGetValue(node->TryGetBox(7),13,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a8=tryGetValue(node->TryGetBox(8),14,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;
        _includes.Add(TEXT("./Flax/Math/BlenderVoronoi.hlsl"));
        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("({0}).Distance"),String::Format(TEXT("BU_Voronoi({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,p0,p1,p2,p3?1:0));}
        if(box->ID==65) {type=ValueType::Float4;expression=String::Format(TEXT("float4(({0}).Color,1)"),String::Format(TEXT("BU_Voronoi({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,p0,p1,p2,p3?1:0));}
        if(box->ID==66) {type=ValueType::Float3;expression=String::Format(TEXT("({0}).Position"),String::Format(TEXT("BU_Voronoi({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,p0,p1,p2,p3?1:0));}
        if(box->ID==67) {type=ValueType::Float;expression=String::Format(TEXT("({0}).W"),String::Format(TEXT("BU_Voronoi({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,p0,p1,p2,p3?1:0));}
        if(box->ID==68) {type=ValueType::Float;expression=String::Format(TEXT("({0}).Radius"),String::Format(TEXT("BU_Voronoi({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,a7.Value,a8.Value,p0,p1,p2,p3?1:0));}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2081: // TexWave
    {
        if(node->Values.Count() < 13) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=2) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p1=(int32)node->Values[1];
        if(p1<0||p1>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p2=(int32)node->Values[2];
        if(p2<0||p2>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p3=(int32)node->Values[3];
        if(p3<0||p3>=3) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,(GetRootLayer()->Domain==MaterialDomain::Surface?TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"):TEXT("float3(input.TexCoord,0)")))).Cast(ValueType::Float3);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a3=tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a4=tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a5=tryGetValue(node->TryGetBox(5),11,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a6=tryGetValue(node->TryGetBox(6),12,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float4;expression=String::Format(TEXT("float4({0}.xxx,1)"),String::Format(TEXT("BU_Wave({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,p0,p1,p2,p3));}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("BU_Wave({0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,a5.Value,a6.Value,p0,p1,p2,p3);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2082: // TexWhiteNoise
    {
        if(node->Values.Count() < 8) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),Value(ValueType::Float3,(GetRootLayer()->Domain==MaterialDomain::Surface?TEXT("BU_Div(BU_Transform(input.WorldPosition,0,0,1,input.Object.WorldMatrix,ViewMatrix),input.Object.GeometrySize)+.5"):TEXT("float3(input.TexCoord,0)")))).Cast(ValueType::Float3);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("BU_White({0},{1},{2})"),a0.Value,a1.Value,p0);}
        if(box->ID==65) {type=ValueType::Float4;expression=String::Format(TEXT("float4(BU_WhiteColor({0},{1},{2}),1)"),a0.Value,a1.Value,p0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2083: // Bump
    {
        if(node->Values.Count() < 10) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const bool p0=(bool)node->Values[0];
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a3=tryGetValue(node->TryGetBox(3),Value(ValueType::Float3,TEXT("input.TBN[2]"))).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("BU_Bump({0},{1},{2},{3},input.WorldPosition,{4})"),a2.Value,a1.Value,a0.Value,a3.Value,p0?1:0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2084: // Displacement
    {
        if(node->Values.Count() < 10) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=2) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a3=tryGetValue(node->TryGetBox(3),Value(ValueType::Float3,TEXT("input.TBN[2]"))).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("BU_Displace(({0}-{1})*{2},{3},{4},(float3x3)input.Object.WorldMatrix)"),a0.Value,a1.Value,a2.Value,a3.Value,p0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2085: // Mapping
    {
        if(node->Values.Count() < 10) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        const auto a3=tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("BU_Mapping({0},{1},{2},{3},{4})"),a0.Value,a1.Value,a2.Value,a3.Value,p0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2086: // Normal
    {
        if(node->Values.Count() < 8) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("{0}"),a1.Value);}
        if(box->ID==65) {type=ValueType::Float;expression=String::Format(TEXT("dot({0},{1})"),a0.Value,a1.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2087: // NormalMap
    {
        if(node->Values.Count() < 8) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=5) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("BU_ApplyNormalMap({0},{1},{2},input.TBN,(float3x3)input.Object.WorldMatrix)"),a0.Value,a1.Value,p0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2089: // VectorDisplacement
    {
        if(node->Values.Count() < 9) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=3) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("BU_VectorDisplace({0},{1},{2},{3},input.TBN,(float3x3)input.Object.WorldMatrix)"),a0.Value,a1.Value,a2.Value,p0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2090: // VectorRotate
    {
        if(node->Values.Count() < 11) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=5) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const bool p1=(bool)node->Values[1];
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        const auto a1=tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        const auto a2=tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        const auto a3=tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float);
        const auto a4=tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("BU_Rotate({0},{1},{2},{3},{4},{5},{6})"),a0.Value,a1.Value,a2.Value,a3.Value,a4.Value,p0,p1?1:0);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2091: // VectorTransform
    {
        if(node->Values.Count() < 7) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=3) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p1=(int32)node->Values[1];
        if(p1<0||p1>=3) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p2=(int32)node->Values[2];
        if(p2<0||p2>=3) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const auto a0=tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float3;expression=String::Format(TEXT("BU_Transform({0},{1},{2},{3},input.Object.WorldMatrix,ViewMatrix)"),a0.Value,p0,p1,p2);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    case 2063: // Mix
    {
        if(node->Values.Count() < 16) {OnError(node,box,TEXT("Invalid Blender node data."));value=Value::Zero;return;}
        const int32 p0=(int32)node->Values[0];
        if(p0<0||p0>=4) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p1=(int32)node->Values[1];
        if(p1<0||p1>=2) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const int32 p2=(int32)node->Values[2];
        if(p2<0||p2>=19) {OnError(node,box,TEXT("Invalid Blender node operation."));value=Value::Zero;return;}
        const bool p3=(bool)node->Values[3];
        const bool p4=(bool)node->Values[4];
        const auto a0=(box->ID!=65||p1==0) ? tryGetValue(node->TryGetBox(0),6,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a1=(box->ID==65&&p1!=0) ? tryGetValue(node->TryGetBox(1),7,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a2=(box->ID==64) ? tryGetValue(node->TryGetBox(2),8,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a3=(box->ID==64) ? tryGetValue(node->TryGetBox(3),9,Value::InitForZero(ValueType::Float)).Cast(ValueType::Float) : Value::InitForZero(ValueType::Float);
        const auto a4=(box->ID==65) ? tryGetValue(node->TryGetBox(4),10,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a5=(box->ID==65) ? tryGetValue(node->TryGetBox(5),11,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a6=(box->ID==66) ? tryGetValue(node->TryGetBox(6),12,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4) : Value::InitForZero(ValueType::Float4);
        const auto a7=(box->ID==66) ? tryGetValue(node->TryGetBox(7),13,Value::InitForZero(ValueType::Float4)).Cast(ValueType::Float4) : Value::InitForZero(ValueType::Float4);
        const auto a8=(box->ID==67) ? tryGetValue(node->TryGetBox(8),14,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        const auto a9=(box->ID==67) ? tryGetValue(node->TryGetBox(9),15,Value::InitForZero(ValueType::Float3)).Cast(ValueType::Float3) : Value::InitForZero(ValueType::Float3);
        String expression;
        ValueType type=ValueType::Float;

        if(box->ID==64) {type=ValueType::Float;expression=String::Format(TEXT("lerp({1},{2},{0})"),p3?String::Format(TEXT("saturate({0})"),a0.Value):a0.Value,a2.Value,a3.Value);}
        if(box->ID==65) {type=ValueType::Float3;expression=String::Format(TEXT("lerp({1},{2},{0})"),p1==0?(p3?String::Format(TEXT("saturate({0})"),a0.Value):a0.Value):(p3?String::Format(TEXT("saturate({0})"),a1.Value):a1.Value),a4.Value,a5.Value);}
        if(box->ID==66) {type=ValueType::Float4;expression=String::Format(TEXT("BU_MixColor({1},{2},{0},{3},{4})"),p3?String::Format(TEXT("saturate({0})"),a0.Value):a0.Value,a6.Value,a7.Value,p2,p4?1:0);}
        if(box->ID==67) {type=ValueType::Float3;expression=String::Format(TEXT("BU_RotateMix({0},{1},{2})"),a8.Value,a9.Value,a0.Value);}
        if(expression.IsEmpty()) {OnError(node,box,TEXT("Invalid Blender node output."));value=Value::Zero;return;}
        value=writeLocal(type,expression,node);
        break;
    }
    default: OnError(node,box,TEXT("This Blender node is not implemented."));value=Value::Zero;break;
    }
}
#endif
