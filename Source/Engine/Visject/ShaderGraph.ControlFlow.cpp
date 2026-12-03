// Copyright (c) Wojciech Figat. All rights reserved.
#if USE_EDITOR
#include "ShaderGraph.h"

ShaderGenerator::ExecutionScope::ExecutionScope(ShaderGenerator& owner, Node* shader)
    : Owner(owner), Active((shader->TryGetBox(127) ? shader->GetBox(127) : shader->TryGetBox(15)) && (shader->TryGetBox(127) ? shader->GetBox(127) : shader->GetBox(15))->HasConnection())
{
    if (!Active && owner._graphStack.HasItems())
        for (const auto& node : owner._graphStack.Peek()->Nodes)
            if (node.Type == GRAPH_NODE_MAKE_TYPE(7, 37)) { Active = true; break; }
    if (!Active) return;
    Shaders = owner._shaderResults;
    Temps = owner._temporaryValues; Indices = owner._loopIndices; Stack = owner._executionStack;
    TemporaryGraph = owner._temporaryGraph; Output = owner._executionOutput;
    Completed = owner._executionCompleted; Depth = owner._controlFlowDepth;
    owner._writer.Write(TEXT("	{\n"));
    owner.GenerateExecution(shader);
}
ShaderGenerator::ExecutionScope::~ExecutionScope()
{
    if (!Active) return;
    Owner._shaderResults = MoveTemp(Shaders);
    Owner.InvalidateExecutionCache();
    Owner._writer.Write(TEXT("	}\n"));
    Owner._temporaryValues = MoveTemp(Temps); Owner._loopIndices = MoveTemp(Indices);
    Owner._executionStack = MoveTemp(Stack); Owner._temporaryGraph = TemporaryGraph;
    Owner._executionOutput = Output; Owner._executionCompleted = Completed; Owner._controlFlowDepth = Depth;
}

ShaderGenerator::Node* ShaderGenerator::FindTemporaryDeclaration(const String& name)
{
    if (_graphStack.IsEmpty()) return nullptr;
    Node* result = nullptr;
    for (auto& node : _graphStack.Peek()->Nodes)
        if (node.Type == GRAPH_NODE_MAKE_TYPE(7, 37) && node.Values.HasItems() && String((StringView)node.Values[0]) == name)
        {
            if (result) { OnError(&node, nullptr, TEXT("Temporary names must be unique in this graph.")); return nullptr; }
            result = &node;
        }
    return result;
}

ShaderGenerator::Value ShaderGenerator::EnsureTemporary(const String& name, Node* caller)
{
    if (name.IsEmpty()) { OnError(caller, nullptr, TEXT("Temporary values need a name.")); return Value::Zero; }
    auto* declaration = FindTemporaryDeclaration(name);
    if (!declaration) { OnError(caller, nullptr, TEXT("Select a declared temporary value. Declarations do not need execution connections.")); return Value::Zero; }
    if (_temporaryInitStack.Contains(declaration)) { OnError(declaration, nullptr, TEXT("Temporary initial values contain a dependency cycle.")); return Value::Zero; }
    if (auto* value = _temporaryValues.TryGet(name)) return *value;
    const auto type = GetTemporaryType(declaration);
    _temporaryInitStack.Add(declaration);
    const auto initial = tryGetValue(declaration->TryGetBox(1), 2, Value::InitForZero(type)).Cast(type);
    _temporaryInitStack.RemoveLast();
    const auto value = writeLocal(initial, declaration);
    _temporaryValues.Add(name, value);
    return value;
}

void ShaderGenerator::InitializeTemporaries()
{
    _temporaryInitStack.Clear();
    if (_graphStack.IsEmpty()) return;
    for (auto& node : _graphStack.Peek()->Nodes)
        if (node.Type == GRAPH_NODE_MAKE_TYPE(7, 37) && node.Values.HasItems())
            EnsureTemporary(String((StringView)node.Values[0]), &node);
}

ShaderGenerator::ValueType ShaderGenerator::GetTemporaryType(Node* node)
{
    if ((node->TypeID == 38 || node->TypeID == 39) && node->Values.HasItems())
        if (auto* declaration = FindTemporaryDeclaration(String((StringView)node->Values[0])))
            return GetTemporaryType(declaration);
    static const ValueType types[] = {ValueType::Float, ValueType::Float2, ValueType::Float3, ValueType::Float4, ValueType::Int, ValueType::Bool, ValueType::Int2, ValueType::Int3, ValueType::Int4, ValueType::Uint};
    const int32 index = node->Values.Count() > 1 ? (int32)node->Values[1] : 0;
    if (index < 0 || index >= ARRAY_COUNT(types))
    {
        OnError(node, nullptr, TEXT("Invalid temporary value type."));
        return ValueType::Float;
    }
    return types[index];
}

void ShaderGenerator::InvalidateExecutionCache()
{
    for (auto* graph : _graphStack)
        for (auto& node : graph->Nodes) for (auto& box : node.Boxes) box.Cache.Clear();
    for (auto& graph : _functions)
        for (auto& node : graph.Value->Nodes) for (auto& box : node.Boxes) box.Cache.Clear();
    for (auto& result : _shaderResults) result.Key->Cache = result.Value;
}

void ShaderGenerator::GenerateExecution(Node* shader)
{
    _temporaryValues.Clear();
    _loopIndices.Clear();
    _executionStack.Clear();
    _temporaryGraph = _graphStack.HasItems() ? _graphStack.Peek() : nullptr;
    _executionOutput = nullptr;
    _executionCompleted = false;
    _controlFlowDepth = 0;
    InitializeTemporaries();
    const int32 entry = 0;
    auto* sink = shader->TryGetBox(127) ? shader->GetBox(127) : shader->TryGetBox(15);
    if (!sink || !sink->HasConnection()) return;
    _executionOutput = sink;
    Box* output = sink->FirstConnection();
    Array<Node*> ancestors;
    while (output)
    {
        auto* node = output->GetParent<Node>();
        if (ancestors.Contains(node) || ancestors.Count() >= 256)
        {
            OnError(node, output, TEXT("Execution chain contains a cycle or is too deep."));
            return;
        }
        ancestors.Add(node);
        if (node->Type == GRAPH_NODE_MAKE_TYPE(1, 56))
        {
            if (output->ID != entry)
            {
                OnError(node, output, TEXT("Connect a Material Entry execution output."));
                return;
            }
            EmitExecution(output);
            if (!_executionCompleted) OnError(shader, sink, TEXT("Execution must reach this shader through a Completed/Then path."));
            InvalidateExecutionCache();
            return;
        }
        if (node->GroupID != 7 || (node->TypeID < 35 || node->TypeID > 38) && node->TypeID != 42)
        {
            OnError(node, output, TEXT("Expected a shader execution node."));
            return;
        }
        auto* input = node->TryGetBox(0);
        if (!input || input->Connections.Count() != 1)
        {
            OnError(node, input, TEXT("Execution chain needs one Material Entry connection."));
            return;
        }
        output = input->FirstConnection();
    }
}

void ShaderGenerator::EmitExecution(Box* output)
{
    if (!output || !output->HasConnection()) return;
    if (output->Connections.Count() != 1)
    {
        OnError(output->GetParent<Node>(), output, TEXT("Execution outputs support one successor. Use If/For body and Completed pins for structured flow."));
        return;
    }
    auto* input = output->FirstConnection();
    auto* node = input->GetParent<Node>();
    if (input == _executionOutput)
    {
        if (_controlFlowDepth) OnError(node, input, TEXT("Finish the If/For body and connect its Completed pin to the shader Execute input."));
        else _executionCompleted = true;
        return;
    }
    if (input->ID != 0 || node->GroupID != 7 || (node->TypeID < 35 || node->TypeID > 38) && node->TypeID != 42)
    {
        OnError(node, input, TEXT("Invalid shader execution connection."));
        return;
    }
    if (_executionStack.Contains(node) || _executionStack.Count() >= 256)
    {
        OnError(node, input, TEXT("Execution cycle detected. Use For Loop for repetition."));
        return;
    }
    _executionStack.Add(node);
    switch (node->TypeID)
    {
    case 35: // If: entry 0, condition 1, true 2, false 3, completed 4.
    {
        const auto condition = tryGetValue(node->GetBox(1), 0, Value::False).AsBool();
        const auto outer = _temporaryValues;
        const auto outerShaders = _shaderResults;
        _writer.Write(TEXT("\tif ({0})\n\t{{\n"), condition.Value);
        InvalidateExecutionCache();
        _controlFlowDepth++;
        EmitExecution(node->GetBox(2));
        _controlFlowDepth--;
        _temporaryValues = outer;
        _shaderResults = outerShaders;
        InvalidateExecutionCache();
        _writer.Write(TEXT("\t}\n\telse\n\t{\n"));
        _controlFlowDepth++;
        EmitExecution(node->GetBox(3));
        _controlFlowDepth--;
        _temporaryValues = outer;
        _shaderResults = outerShaders;
        InvalidateExecutionCache();
        _writer.Write(TEXT("\t}\n"));
        EmitExecution(node->GetBox(4));
        break;
    }
    case 36: // Legacy count-based loop (preserve existing graph semantics).
    case 42: // Start/end loop. End is exclusive; no hidden iteration cap.
    {
        const auto start = writeLocal(tryGetValue(node->GetBox(1), 0, Value(0)).AsInt(), node);
        const auto limit = writeLocal(tryGetValue(node->GetBox(2), 1, Value(4)).AsInt(), node);
        const auto counter = getLocalName(_localIndex++);
        if (node->TypeID == 42)
            _writer.Write(TEXT("\t[loop] for (int {0} = {1}; {0} < {2}; ++{0})\n\t{{\n"), counter, start.Value, limit.Value);
        else
            _writer.Write(TEXT("\t[loop] for (int {0} = 0; {0} < {1}; ++{0})\n\t{{\n"), counter, limit.Value);
        const auto outer = _temporaryValues;
        const auto outerShaders = _shaderResults;
        InvalidateExecutionCache();
        const auto index = node->TypeID == 42 ? Value(ValueType::Int, counter) :
            writeLocal(ValueType::Int, String::Format(TEXT("{0} + {1}"), start.Value, counter), node);
        _loopIndices.Add(node, index);
        _controlFlowDepth++;
        EmitExecution(node->GetBox(3));
        _controlFlowDepth--;
        _loopIndices.Remove(node);
        _temporaryValues = outer;
        _shaderResults = outerShaders;
        InvalidateExecutionCache();
        _writer.Write(TEXT("\t}\n"));
        EmitExecution(node->GetBox(4));
        break;
    }
    case 37: // Declare Temp: entry 0, initial 1, then 2. Values: name, type, initial.
    case 38: // Set Temp: entry 0, value 1, then 2. Values: name, type, default.
    {
        const String name = node->Values.Count() ? String((StringView)node->Values[0]) : String::Empty;
        if (name.IsEmpty())
        {
            OnError(node, input, TEXT("Temporary value needs a name."));
            break;
        }
        const auto type = GetTemporaryType(node);
        const auto initial = tryGetValue(node->GetBox(1), 2, Value::InitForZero(type)).Cast(type);
        // New declarations are graph metadata initialized on shader entry. A
        // legacy Declare execution connection remains an explicit reset point.
        auto* temp = _temporaryValues.TryGet(name);
        if (!temp || temp->Type != type)
        {
            OnError(node, input, TEXT("Select a declared temporary value."));
            break;
        }
        _writer.Write(TEXT("\t{0} = {1};\n"), temp->Value, initial.Value);
        InvalidateExecutionCache();
        EmitExecution(node->GetBox(2));
        break;
    }
    }
    _executionStack.RemoveLast();
}

void ShaderGenerator::ProcessControlFlowValue(Box* box, Node* node, Value& value)
{
    value = Value::Zero;
    if ((node->TypeID == 36 || node->TypeID == 42) && box->ID == 5)
    {
        if (const auto* index = _loopIndices.TryGet(node)) value = *index;
        else OnError(node, box, TEXT("For Loop Index is only available inside that loop's Body."));
        return;
    }
    if (node->TypeID == 39)
    {
        const String name = node->Values.Count() ? String((StringView)node->Values[0]) : String::Empty;
        if (_graphStack.IsEmpty() || _graphStack.Peek() != _temporaryGraph)
            OnError(node, box, TEXT("Temporary values are local to their shader graph invocation."));
        else value = EnsureTemporary(name, node);
        return;
    }
    OnError(node, box, TEXT("Execution pins cannot be read as material values."));
}

#endif
