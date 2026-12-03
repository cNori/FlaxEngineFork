// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"
#include "Engine/Serialization/JsonTools.h"
#include "Engine/Core/Math/Math.h"
#include <cmath>
namespace
{
    float Number(const JsonTools::Value& v,const char* key,float fallback=0)
    {
        if(!v.IsObject()||!v.HasMember(key)||!v[key].IsNumber())return fallback;
        float result=v[key].GetFloat();return std::isfinite(result)?result:fallback;
    }
    Float2 PointValue(const JsonTools::Value& p,const char* name)
    {
        if(!p.IsObject()||!p.HasMember(name))return Float2::Zero;
        return Float2(Number(p[name],"X"),Number(p[name],"Y"));
    }
    String F(float x){return MaterialValue(x).Value;}
}
void MaterialGenerator::ProcessBlenderCurve(Box* box,Node* node,Value& value)
{
    value=Value::Zero;
    const bool ramp=node->TypeID==2057;
    if(node->Values.Count()<(ramp?5:3)){OnError(node,box,TEXT("Invalid curve data."));return;}
    JsonTools::Document data;data.Parse(StringAnsi((StringView)node->Values[0]).Get());
    if(data.HasParseError()||!data.IsObject()){OnError(node,box,TEXT("Invalid control points."));return;}
    _includes.Add(TEXT("./Flax/Math/BlenderUtility.hlsl"));
    const String name=String::Format(TEXT("BlenderCurve_{0}_{1}"),_treeLayer->ID.ToString(Guid::FormatType::N),node->ID);
    String definition;
    if(ramp)
    {
        if(!data.HasMember("Stops")||!data["Stops"].IsArray()||data["Stops"].Size()<1||data["Stops"].Size()>32){OnError(node,box,TEXT("A Color Ramp needs between 1 and 32 stops."));return;}
        const auto& stops=data["Stops"];Array<Float4> colors;Array<float> positions;
        for(const auto& stop:stops.GetArray())
        {
            if(!stop.IsObject()||!stop.HasMember("Color")||!stop["Color"].IsObject()){OnError(node,box,TEXT("Invalid colour ramp stop."));return;}
            const auto& c=stop["Color"];positions.Add(Math::Saturate(Number(stop,"Position")));colors.Add(Float4(Number(c,"R"),Number(c,"G"),Number(c,"B"),Number(c,"A",1)));
        }
        // Stable insertion sort preserves the authored order of coincident stops.
        for(int i=1;i<positions.Count();i++)for(int j=i;j>0&&positions[j]<positions[j-1];j--){Swap(positions[j],positions[j-1]);Swap(colors[j],colors[j-1]);}
        const int interpolation=(int32)node->Values[1],mode=(int32)node->Values[2],hue=(int32)node->Values[3];
        auto color=[&](int i){i=Math::Clamp(i,0,colors.Count()-1);const auto& c=colors[i];return String::Format(TEXT("float4({0},{1},{2},{3})"),F(c.X),F(c.Y),F(c.Z),F(c.W));};
        definition=TEXT("float4 ")+name+TEXT("(float x) {\n");
        definition+=String::Format(TEXT("if(x<={0}) return {1};\n"),F(positions[0]),color(0));
        for(int i=1;i<positions.Count();i++)
        {
            definition+=String::Format(TEXT("if(x<{0}) return BU_Ramp({1},{2},{3},{4},saturate((x-{5})/max({6},1e-20)),{7},{8},{9});\n"),F(positions[i]),color(i-2),color(i-1),color(i),color(i+1),F(positions[i-1]),F(positions[i]-positions[i-1]),interpolation,mode,hue);
        }
        definition+=TEXT("return ")+color(colors.Count()-1)+TEXT(";}\n");
        const auto fac=tryGetValue(node->TryGetBox(0),4,Value(.5f)).AsFloat();
        value=writeLocal(ValueType::Float4,String::Format(TEXT("{0}({1})"),name,fac.Value),node);
        if(box->ID==65)value=value.GetW();
    }
    else
    {
        const uint32 curveCount=node->TypeID==2060?1:node->TypeID==2088?3:4;
        if(!data.HasMember("Curves")||!data["Curves"].IsArray()||data["Curves"].Size()<curveCount){OnError(node,box,TEXT("Missing curve control points."));return;}
        const bool extrapolate=!data.HasMember("Extrapolate")||!data["Extrapolate"].IsBool()||data["Extrapolate"].GetBool();
        for(uint32 c=0;c<curveCount;c++)
        {
            const auto& curve=data["Curves"][c];
            if(!curve.IsObject()||!curve.HasMember("Points")||!curve["Points"].IsArray()||curve["Points"].Size()<2||curve["Points"].Size()>64){OnError(node,box,TEXT("A curve needs between 2 and 64 points."));return;}
            const auto& points=curve["Points"];definition+=String::Format(TEXT("float {0}_{1}(float x) {{\n"),name,c);
            auto first=PointValue(points[0],"Position"),left=PointValue(points[0],"Left");
            float slope=extrapolate&&first.X!=left.X?(first.Y-left.Y)/(first.X-left.X):0;
            definition+=String::Format(TEXT("if(x<={0})return {1}+(x-{0})*{2};\n"),F(first.X),F(first.Y),F(slope));
            for(uint32 i=1;i<points.Size();i++)
            {
                auto a=PointValue(points[i-1],"Position"),b=PointValue(points[i],"Position"),ha=PointValue(points[i-1],"Right"),hb=PointValue(points[i],"Left");
                if(b.X<=a.X){OnError(node,box,TEXT("Curve point X coordinates must increase."));return;}
                ha.X=Math::Clamp(ha.X,a.X,b.X);hb.X=Math::Clamp(hb.X,a.X,b.X);
                definition+=String::Format(TEXT("if(x<{0})return BU_Bezier(x,float2({1},{2}),float2({3},{4}),float2({5},{6}),float2({0},{7}));\n"),F(b.X),F(a.X),F(a.Y),F(ha.X),F(ha.Y),F(hb.X),F(hb.Y),F(b.Y));
            }
            auto last=PointValue(points[points.Size()-1],"Position"),right=PointValue(points[points.Size()-1],"Right");
            slope=extrapolate&&last.X!=right.X?(right.Y-last.Y)/(right.X-last.X):0;
            definition+=String::Format(TEXT("return {1}+(x-{0})*{2};}}\n"),F(last.X),F(last.Y),F(slope));
        }
        const auto fac=tryGetValue(node->TryGetBox(0),1,Value::One).AsFloat();
        auto input=tryGetValue(node->TryGetBox(1),2,Value::One);
        if(node->TypeID==2060)
        {
            input=input.AsFloat();value=writeLocal(ValueType::Float,String::Format(TEXT("lerp({0},{1}_0({0}),{2})"),input.Value,name,fac.Value),node);
        }
        else
        {
            input=input.Cast(node->TypeID==2054?ValueType::Float4:ValueType::Float3);
            String expression=node->TypeID==2054?String::Format(TEXT("float4({0}_3({0}_0({1}.r)),{0}_3({0}_1({1}.g)),{0}_3({0}_2({1}.b)),{1}.a)"),name,input.Value):String::Format(TEXT("float3({0}_0({1}.x),{0}_1({1}.y),{0}_2({1}.z))"),name,input.Value);
            value=writeLocal(input.Type,String::Format(TEXT("lerp({0},{1},{2})"),input.Value,expression,fac.Value),node);
        }
    }
    if(!_structureDefinitions.ContainsKey(name))_structureDefinitions.Add(name,definition);
}
#endif
