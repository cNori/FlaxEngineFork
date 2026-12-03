// Copyright (c) Wojciech Figat. All rights reserved.
#if USE_EDITOR
#include "ShaderGraph.h"
#include "Engine/Graphics/Shaders/GPUBufferLayout.h"

void ShaderGenerator::ProcessBufferRead(Box*, Node* node, Value& value)
{
    value = Value::Zero;
    const auto buffer = tryGetValue(node->GetBox(0), Value::Zero);
    auto* parameter = findParam(buffer.Value);
    if (!parameter || (parameter->Type != MaterialParameterType::GPUBuffer && parameter->Type != MaterialParameterType::GPUBufferRaw))
    {OnError(node, node->GetBox(0), TEXT("Connect a GPUBuffer parameter. Typed field reads require a raw shader-resource buffer."));return;}
    String definition;
    auto* source = node->GetBox(0)->HasConnection() ? node->GetBox(0)->FirstConnection()->GetParent<Node>() : nullptr;
    int redirects = 0;
    while (source && source->Type == GRAPH_NODE_MAKE_TYPE(7, 29) && source->GetBox(0)->HasConnection() && redirects++ < 32)
        source = source->GetBox(0)->FirstConnection()->GetParent<Node>();
    if (source && source->Type == GRAPH_NODE_MAKE_TYPE(6, 1) && source->Values.HasItems() && _graphStack.HasItems())
        for (const auto& param : _graphStack.Peek()->Parameters)
            if (param.Identifier == (Guid)source->Values[0])
                if (const auto* schema = param.Meta.GetEntry(VISJECT_META_GPU_BUFFER_LAYOUT))
                    if (schema->IsLoaded && schema->Data.HasItems())
                        definition = String(StringAnsi((const char*)schema->Data.Get(), schema->Data.Count()));
    auto* layoutInput = node->GetBox(1);
    if (definition.IsEmpty() && layoutInput->HasConnection())
    {
        // Compatibility with existing graphs: new reads obtain this from the
        // parameter directly and no longer require an extra layout wire.
        auto* legacy = layoutInput->FirstConnection()->GetParent<Node>();
        redirects = 0;
        while (legacy->Type == GRAPH_NODE_MAKE_TYPE(7, 29) && legacy->GetBox(0)->HasConnection() && redirects++ < 32)
            legacy = legacy->GetBox(0)->FirstConnection()->GetParent<Node>();
        if (legacy->Type == GRAPH_NODE_MAKE_TYPE(7, 40) && legacy->Values.HasItems()) definition = String((StringView)legacy->Values[0]);
    }
    if (definition.IsEmpty()) {OnError(node, node->GetBox(0), TEXT("Define the buffer record type on the GPUBuffer parameter."));return;}
    GPUBufferLayout layout; String error;
    if (!GPUBufferLayout::Parse(definition, layout, error)) {OnError(node, node->GetBox(0), error);return;}
    const String fieldName = node->Values.Count() ? String((StringView)node->Values[0]) : String::Empty;
    const GPUBufferLayoutField* field = nullptr;
    for (const auto& item : layout.Fields) if (item.Name == fieldName) {field = &item;break;}
    if (!field) {OnError(node, layoutInput, TEXT("The requested field is not defined in this buffer layout."));return;}

    parameter->Type = MaterialParameterType::GPUBufferRaw;

    String declaration = String::Format(TEXT("// Buffer layout {0}, stride {1} bytes\nstruct {0}\n{{\n"), layout.Name, layout.Stride);
    for (const auto& item : layout.Fields)
        declaration += String::Format(TEXT("    {0} {1}; // byte offset {2}\n"), GPUBufferLayout::GetFieldTypeName(item.Type), item.Name, item.Offset);
    declaration += TEXT("};\n");
    if (const auto* prior = _structureDefinitions.TryGet(layout.Name))
    {
        if (*prior != declaration) {OnError(node, layoutInput, TEXT("This layout name is already used by a different definition."));return;}
    }
    else _structureDefinitions.Add(layout.Name, declaration);

    static const ValueType types[] = {ValueType::Float,ValueType::Float2,ValueType::Float3,ValueType::Float4,ValueType::Int,ValueType::Int2,ValueType::Int3,ValueType::Int4,ValueType::Uint,ValueType::Bool};
    const auto type = types[(int32)field->Type];
    value = writeLocal(Value::InitForZero(type), node);
    const auto index = writeLocal(tryGetValue(node->GetBox(2), 1, Value(0)).AsInt(), node);
    const auto bytes = writeLocal(ValueType::Uint, node);
    _writer.Write(TEXT("\t{0}.GetDimensions({1});\n"), buffer.Value, bytes.Value);
    const int32 components = field->GetSize() / 4;
    const String load = String::Format(TEXT("{0}.Load{1}((uint){2} * {3} + {4})"), buffer.Value,
        components == 1 ? String::Empty : StringUtils::ToString(components), index.Value, layout.Stride, field->Offset);
    String decoded = load;
    if ((int32)field->Type <= 3) decoded = TEXT("asfloat(") + load + TEXT(")");
    else if ((int32)field->Type <= 7) decoded = TEXT("asint(") + load + TEXT(")");
    else if (field->Type == GPUBufferFieldType::Bool) decoded = TEXT("(") + load + TEXT(" != 0)");
    // Missing resources, incomplete records and invalid indices produce zero, without speculative out-of-bounds loads.
    _writer.Write(TEXT("\tif ({0} >= 0 && {1} % {2} == 0 && (uint){0} < {1} / {2})\n\t{{\n\t    {3} = {4};\n\t}}\n"),
        index.Value, bytes.Value, layout.Stride, value.Value, decoded);
}
#endif
