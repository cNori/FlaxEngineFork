// Copyright (c) Wojciech Figat. All rights reserved.
#if USE_EDITOR
#include "ShaderGraph.h"

void ShaderGenerator::ProcessCustomCode(Box* box, Node* node, Value& value)
{
    // Keep the HLSL source intact. Replacing socket names in the text also changed
    // longer identifiers, comments and string literals. Block locals avoid that.
    Value inputs[8], outputs[4];
    for (int32 i = 0; i < 8; i++)
        inputs[i] = tryGetValue(node->TryGetBox(i), Value::InitForZero(ValueType::Float4)).AsFloat4();
    for (int32 i = 0; i < 4; i++)
        outputs[i] = writeLocal(Value::InitForZero(ValueType::Float4), node);
    _writer.Write(TEXT("{\n"));
    for (int32 i = 0; i < 8; i++)
    {
        const auto local = writeLocal(ValueType::Float4, node, TEXT("Input") + StringUtils::ToString(i));
        _writer.Write(TEXT("\t{0} = {1};\n"), local.Value, inputs[i].Value);
    }
    for (int32 i = 0; i < 4; i++)
    {
        const auto local = writeLocal(ValueType::Float4, node, TEXT("Output") + StringUtils::ToString(i));
        _writer.Write(TEXT("\t{0} = 0;\n"), local.Value);
    }
    if (node->Values.HasItems()) _writer.Write((StringView)node->Values[0]);
    _writer.Write(TEXT("\n"));
    for (int32 i = 0; i < 4; i++)
        _writer.Write(TEXT("\t{0} = Output{1};\n"), outputs[i].Value, i);
    _writer.Write(TEXT("}\n"));
    for (int32 i = 0; i < 4; i++)
        if (auto* output = node->TryGetBox(8 + i)) output->Cache = outputs[i];
    value = box->Cache;
}
#endif
