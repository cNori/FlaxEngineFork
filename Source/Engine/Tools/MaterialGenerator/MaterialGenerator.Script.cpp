// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"
#include "Engine/Serialization/JsonTools.h"

namespace
{
    bool ScriptIdentifier(const String& name)
    {
        if (name.IsEmpty() || name.Length() > 128) return false;
        for (int32 i=0;i<name.Length();i++)
        {
            const auto c=name[i];
            if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'||(i>0&&c>='0'&&c<='9'))) return false;
        }
        return true;
    }
}
void MaterialGenerator::ProcessExternalScript(Box* box, Node* node, Value& value)
{
    value=Value::Zero;
    if (node->Values.Count()<20) {OnError(node,box,TEXT("Invalid external HLSL script declaration."));return;}
    String path((StringView)node->Values[0]),entry((StringView)node->Values[1]);
    path.Replace('\\','/');
    if (path.IsEmpty() || path.Contains(TEXT("\"")) || path.Contains(TEXT("\n")) || path.Contains(TEXT("\r")) || !ScriptIdentifier(entry))
    {OnError(node,box,TEXT("Choose an HLSL file and a valid function identifier."));return;}
    JsonTools::Document schema;schema.Parse(StringAnsi((StringView)node->Values[2]).Get());
    if (schema.HasParseError() || !schema.IsObject() || !schema.HasMember("Inputs") || !schema["Inputs"].IsArray() || !schema.HasMember("Outputs") || !schema["Outputs"].IsArray())
    {OnError(node,box,TEXT("Invalid HLSL script input/output declaration."));return;}
    const auto& inputs=schema["Inputs"];const auto& outputs=schema["Outputs"];
    if (inputs.Size()>16 || outputs.Size()==0 || outputs.Size()>16) {OnError(node,box,TEXT("HLSL Script supports up to 16 inputs and 1 to 16 outputs."));return;}
    static const ValueType types[]={ValueType::Float,ValueType::Float2,ValueType::Float3,ValueType::Float4,ValueType::Int,ValueType::Int2,ValueType::Int3,ValueType::Int4,ValueType::Uint,ValueType::Bool,ValueType::Void};
    Array<Value> results;
    for (uint32 i=0;i<outputs.Size();i++)
    {
        if (!outputs[i].IsObject()) {OnError(node,box,TEXT("Invalid HLSL output."));return;}
        const int32 type=JsonTools::GetInt(outputs[i],"Type",-1);
        if (type<0 || type>=ARRAY_COUNT(types)) {OnError(node,box,TEXT("Unsupported HLSL output type."));return;}
        results.Add(writeLocal(Value::InitForZero(types[type]),node));
    }
    const String include=TEXT("#include \"")+path+TEXT("\"\n");
    const String key=TEXT("HLSLScript:")+path;
    if (!_structureDefinitions.ContainsKey(key)) _structureDefinitions.Add(key,include);
    {
        ExecutionScope execution(*this,node);
        String arguments;
        for (uint32 i=0;i<inputs.Size();i++)
        {
            if (!inputs[i].IsObject()) {OnError(node,box,TEXT("Invalid HLSL input."));return;}
            const int32 type=JsonTools::GetInt(inputs[i],"Type",-1);
            if (type<0 || type>=ARRAY_COUNT(types)) {OnError(node,box,TEXT("Unsupported HLSL input type."));return;}
            const auto input=tryGetValue(node->TryGetBox(i),4+i,Value::InitForZero(types[type])).Cast(types[type]);
            if (arguments.HasChars()) arguments+=TEXT(", ");arguments+=input.Value;
        }
        for (const auto& result:results) {if(arguments.HasChars()) arguments+=TEXT(", ");arguments+=result.Value;}
        _writer.Write(TEXT("\t{0}({1});\n"),entry,arguments);
    }
    for (int32 i=0;i<results.Count();i++)
    {
        auto* output=node->TryGetBox(64+i);if (!output) continue;
        output->Cache=results[i];_shaderResults.Remove(output);_shaderResults.Add(output,results[i]);
    }
    value=box->Cache;
}
#endif
