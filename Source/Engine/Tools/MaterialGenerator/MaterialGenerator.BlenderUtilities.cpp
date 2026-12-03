// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"
#include "Engine/Serialization/JsonTools.h"

namespace
{
    struct UtilityItem
    {
        int32 Slot;
        int32 Direction;
        int32 EnumValue;
        String Name;
    };

    bool UtilityItems(ShaderGenerator::Node* node, Array<UtilityItem>& items)
    {
        if (node->Values.Count() < 2 || node->Values[1].Type.Type != VariantType::String)
            return false;
        JsonTools::Document data;
        data.Parse(StringAnsi((StringView)node->Values[1]).Get());
        if (data.HasParseError() || !data.IsObject() || !data.HasMember("Items") || !data["Items"].IsArray())
            return false;
        if (data["Items"].Size() > 24)
            return false;
        for (const auto& entry : data["Items"].GetArray())
        {
            if (!entry.IsObject() || !entry.HasMember("Slot") || !entry["Slot"].IsInt())
                return false;
            UtilityItem item;
            item.Slot = entry["Slot"].GetInt();
            if (item.Slot < 0 || item.Slot >= 24)
                return false;
            for (const auto& previous : items)
                if (previous.Slot == item.Slot) return false;
            if (entry.HasMember("Name") && entry["Name"].IsString())
                item.Name.SetUTF8(entry["Name"].GetString(), entry["Name"].GetStringLength());
            item.Direction = entry.HasMember("Direction") && entry["Direction"].IsInt() ? entry["Direction"].GetInt() : 2;
            item.EnumValue = entry.HasMember("EnumValue") && entry["EnumValue"].IsInt() && entry["EnumValue"].GetInt() != MIN_int32 ? entry["EnumValue"].GetInt() : item.Slot;
            items.Add(item);
        }
        return true;
    }
}

void MaterialGenerator::ProcessBlenderUtilities(Box* box, Node* node, Value& value)
{
    auto reject = [&](const Char* message)
    {
        _unsupportedInput = true;
        OnError(node, box, message);
        value = Value::Zero;
    };
    if (node->Values.Count() < 6)
    {
        reject(TEXT("Invalid Blender Utilities node data."));
        return;
    }
    if (node->TypeID >= 2220 && node->TypeID <= 2231)
    {
        reject(TEXT("Text nodes have been removed from material graphs."));
        return;
    }
    auto read = [&](int32 id, ValueType type)
    {
        const auto result = ReadUtilityValue(node->TryGetBox(id), 6 + id, type);
        return ConvertUtilityValue(result, type, node);
    };
    if (node->TypeID == 2200)
    {
        const int32 op = (int32)node->Values[0];
        const auto a = read(0, ValueType::Bool);
        if (op == 2)
            value = writeLocal(ValueType::Bool, String::Format(TEXT("!({0})"), a.Value), node);
        else
        {
            const auto b = read(1, ValueType::Bool);
            const Char* expressions[] = {
                TEXT("({0}) && ({1})"), TEXT("({0}) || ({1})"), nullptr,
                TEXT("!(({0}) && ({1}))"), TEXT("!(({0}) || ({1}))"),
                TEXT("({0}) == ({1})"), TEXT("({0}) != ({1})"),
                TEXT("!({0}) || ({1})"), TEXT("({0}) && !({1})")
            };
            if (op < 0 || op >= ARRAY_COUNT(expressions))
            {
                reject(TEXT("Unknown Boolean Math operation."));
                return;
            }
            value = writeLocal(ValueType::Bool, String::Format(expressions[op], a.Value, b.Value), node);
        }
        return;
    }
    if (node->TypeID == 2201)
    {
        const int32 op = (int32)node->Values[0];
        if (op < 0 || op >= 18)
        {
            reject(TEXT("Unknown Integer Math operation."));
            return;
        }
        const auto a = read(0, ValueType::Int);
        const auto b = op == 5 || op == 6 || op == 10 ? Value(0) : read(1, ValueType::Int);
        const auto c = op == 4 ? read(2, ValueType::Int) : Value(0);
        _includes.Add(TEXT("./Flax/Math/BlenderUtilitiesRuntime.hlsl"));
        value = writeLocal(ValueType::Int, String::Format(TEXT("BU2_Integer({0}, {1}, {2}, {3})"), op, a.Value, b.Value, c.Value), node);
        return;
    }
    if (node->TypeID == 2202)
    {
        const auto vector = read(0, ValueType::Float3);
        const auto index = read(1, ValueType::Int);
        value = writeLocal(ValueType::Float, String::Format(TEXT("(({1}) >= 0 && ({1}) < 3) ? ({0})[clamp({1}, 0, 2)] : 0.0"), vector.Value, index.Value), node);
        return;
    }
    if (node->TypeID == 2203)
    {
        const auto vector = read(0, ValueType::Float3);
        const auto sides = read(1, ValueType::Float);
        const auto roundness = read(2, ValueType::Float);
        _includes.Add(TEXT("./Flax/Math/BlenderRadialTiling.hlsl"));
        if (box->ID == 65)
            value = writeLocal(ValueType::Float, String::Format(TEXT("BU2_Radial_out_segment_id(max({0}, 2.0), ({1}).xy)"), sides.Value, vector.Value), node);
        else
        {
            const auto result = writeLocal(ValueType::Float4, String::Format(TEXT("BU2_Radial_out_variables({0}, {1}, {2}, max({3}, 2.0), saturate({4}), ({5}).xy)"), box->ID == 64 ? TEXT("true") : TEXT("false"), box->ID == 66 ? TEXT("true") : TEXT("false"), (bool)node->Values[0] ? TEXT("true") : TEXT("false"), sides.Value, roundness.Value, vector.Value), node);
            value = box->ID == 64 ? Value(ValueType::Float3, String::Format(TEXT("float3(({0}).y, ({0}).x, 0)"), result.Value)) : box->ID == 66 ? result.GetZ() : result.GetW();
        }
        return;
    }
    if (node->TypeID == 2204)
    {
        const int32 target = (int32)node->Values[1];
        const ValueType types[] = { ValueType::Float, ValueType::Int, ValueType::Bool, ValueType::Float3, ValueType::Color,
            ValueType::String, ValueType::Void, ValueType::Structure, ValueType::Structure, ValueType::Int };
        if (target < 0 || target >= ARRAY_COUNT(types) || (int32)node->Values[0] == 5)
        {
            reject(TEXT("Invalid conversion type. Text is not supported in material graphs."));
            return;
        }
        value = ConvertUtilityValue(tryGetValue(node->TryGetBox(0), 6, Value::Zero), types[target], node);
        return;
    }
    if (node->TypeID == 2205 || node->TypeID == 2206 || node->TypeID == 2207)
    {
        if ((int32)node->Values[0] == 5)
        {
            reject(TEXT("Text is not supported in material switches."));
            return;
        }
        const auto type = box->Type.Type == ValueType::Color ? ValueType::Float4 : box->Type.Type;
        const bool compileTime = node->Values[5].Type.Type == ValueType::Bool && (bool)node->Values[5];
        if (compileTime)
        {
            String selector;
            auto* input = node->TryGetBox(0);
            if (input && input->HasConnection())
            {
                if (!UtilityStaticExpression(input->FirstConnection(), selector))
                {
                    reject(TEXT("Compile Time switches require a constant Boolean/integer, Platform, or a compile-time comparison. A varying shader value cannot select a compile-time branch."));
                    return;
                }
            }
            else
            {
                selector = node->TypeID == 2207 ? ((bool)node->Values[6] ? TEXT("1") : TEXT("0")) :
                    Value((int32)node->Values[node->TypeID == 2206 ? 2 : 6]).Value;
            }
            if (node->TypeID == 2207)
            {
                int32 boolean;
                selector = !StringUtils::Parse(*selector, &boolean) ? Value(boolean != 0 ? 1 : 0).Value :
                    String::Format(TEXT("(({0}) != 0)"), selector);
            }
            Array<UtilityItem> cases;
            if (node->TypeID == 2207)
            {
                cases.Add({ -15, 0, 0, String::Empty });
                cases.Add({ -14, 0, 1, String::Empty });
            }
            else if (!UtilityItems(node, cases))
            {
                reject(TEXT("Invalid compile-time switch cases."));
                return;
            }
            if (node->TypeID == 2206 && (!input || !input->HasConnection()))
                for (const auto& item : cases)
                    if (item.Slot == (int32)node->Values[2]) selector = Value(item.EnumValue).Value;
            for (int32 i = 0; i < cases.Count(); i++)
                for (int32 j = 0; j < i; j++)
                    if (node->TypeID == 2206 && cases[i].EnumValue == cases[j].EnumValue)
                    {
                        reject(TEXT("Enum Switch case values must be unique."));
                        return;
                    }
            if (box->ID >= 96 && node->TypeID == 2206)
            {
                for (const auto& item : cases)
                    if (item.Slot == box->ID - 96) { value = Value(ValueType::Bool, String::Format(TEXT("(({0}) == {1})"), selector, item.EnumValue)); return; }
                reject(TEXT("Unknown enum case output."));
                return;
            }
            int32 constant;
            if (!StringUtils::Parse(*selector, &constant))
            {
                for (int32 i = 0; i < cases.Count(); i++)
                    if ((node->TypeID == 2205 ? i : cases[i].EnumValue) == constant)
                    {
                        const int32 id = 16 + cases[i].Slot;
                        const int32 index = node->TypeID == 2207 ? 6 + id : 8 + cases[i].Slot;
                        value = ConvertUtilityValue(ReadUtilityValue(node->TryGetBox(id), index, type), type, node);
                        return;
                    }
                value = DefaultUtilityValue(type);
                return;
            }
            if (type == ValueType::Structure || type == ValueType::String)
            {
                reject(TEXT("Platform-dependent switches must select evaluated numeric or shader results, rather than graph bundles/closures."));
                return;
            }
            value = writeLocal(type, node);
            auto outer = _shaderResults;
            for (int32 i = 0; i < cases.Count(); i++)
            {
                _writer.Write(i == 0 ? TEXT("\n#if ({0}) == {1}\n") : TEXT("\n#elif ({0}) == {1}\n"), selector, node->TypeID == 2205 ? i : cases[i].EnumValue);
                _shaderResults = outer;
                InvalidateExecutionCache();
                const int32 id = 16 + cases[i].Slot;
                const auto branch = ConvertUtilityValue(ReadUtilityValue(node->TryGetBox(id), node->TypeID == 2207 ? 6 + id : 8 + cases[i].Slot, type), type, node);
                _writer.Write(TEXT("\t{0} = {1};\n"), value.Value, branch.Value);
            }
            if (cases.HasItems()) _writer.Write(TEXT("\n#else\n"));
            _writer.Write(TEXT("\t{0} = {1};\n"), value.Value, DefaultUtilityValue(type).Value);
            if (cases.HasItems()) _writer.Write(TEXT("\n#endif\n"));
            _shaderResults = outer;
            InvalidateExecutionCache();
            return;
        }
        if (node->TypeID == 2207)
        {
            const auto condition = read(0, ValueType::Bool);
            const auto a = read(1, type), b = read(2, type);
            value = SelectUtilityValue(condition, a, b, node);
            return;
        }
        Array<UtilityItem> items;
        if (!UtilityItems(node, items))
        {
            reject(TEXT("Invalid switch cases."));
            return;
        }
        const bool enumeration = node->TypeID == 2206;
        // An unconnected enum uses the selected case, retaining its authored integer value.
        int32 selected = (int32)node->Values[2];
        if (enumeration)
            for (const auto& item : items)
                if (item.Slot == selected) { selected = item.EnumValue; break; }
        auto selector = enumeration ? tryGetValue(node->TryGetBox(0), Value(selected)) : read(0, ValueType::Int);
        if (selector.Type != ValueType::Int)
        {
            reject(TEXT("Switch index/enum must be an integer value."));
            return;
        }
        for (int32 i = 0; i < items.Count(); i++)
        {
            const auto& item = items[i];
            const int32 key = enumeration ? item.EnumValue : i;
            for (int32 j = 0; enumeration && j < i; j++)
                if (items[j].EnumValue == key) { reject(TEXT("Enum Switch case values must be unique.")); return; }
            if (box->ID >= 96 && enumeration && item.Slot == box->ID - 96)
            {
                value = Value(ValueType::Bool, String::Format(TEXT("({0}) == {1}"), selector.Value, key));
                return;
            }
        }
        if (box->ID != 64)
        {
            reject(TEXT("Unknown switch output."));
            return;
        }
        int32 constant;
        if (!StringUtils::Parse(*selector.Value, &constant))
        {
            for (int32 i = 0; i < items.Count(); i++)
                if ((enumeration ? items[i].EnumValue : i) == constant)
                {
                    value = ConvertUtilityValue(ReadUtilityValue(node->TryGetBox(16 + items[i].Slot), 8 + items[i].Slot, type), type, node);
                    return;
                }
            value = DefaultUtilityValue(type);
            return;
        }
        value = DefaultUtilityValue(type);
        // Runtime index selection emits only comparisons and value selection; no ray/renderer dependency.
        for (int32 i = items.Count() - 1; i >= 0; i--)
        {
            const auto& item = items[i];
            const auto candidate = ConvertUtilityValue(ReadUtilityValue(node->TryGetBox(16 + item.Slot), 8 + item.Slot, type), type, node);
            value = SelectUtilityValue(Value(ValueType::Bool, String::Format(TEXT("({0}) == {1}"), selector.Value, enumeration ? item.EnumValue : i)), value, candidate, node);
        }
        return;
    }
    if (node->TypeID >= 2210 && node->TypeID <= 2215)
    {
        Array<UtilityItem> items;
        if (node->TypeID != 2214 && !UtilityItems(node, items))
        {
            reject(TEXT("Invalid bundle or closure interface."));
            return;
        }
        if (node->TypeID == 2210)
        {
            if (const auto* bound = _shaderResults.TryGet(box)) value = *bound;
            else reject(TEXT("Closure arguments can only be read during Evaluate Closure."));
            return;
        }
        if (node->TypeID == 2211)
        {
            const String key = String::Format(TEXT("utilityClosure{0}"), _localIndex++);
            UtilityClosure closure;
            closure.Output = node;
            closure.Captures = _shaderResults;
            _utilityClosures.Add(key, closure);
            value = Value(ValueType::Structure, key);
            return;
        }
        if (node->TypeID == 2212)
        {
            const auto handle = tryGetValue(node->TryGetBox(0), Value());
            const auto* found = _utilityClosures.TryGet(handle.Value);
            if (!found || _utilityCalls.Contains(found->Output) || _utilityCalls.Count() >= 32)
            {
                reject(TEXT("Evaluate Closure requires a valid, non-recursive callable closure."));
                return;
            }
            const auto closure = *found;
            auto* output = closure.Output;
            Node* input = nullptr;
            for (auto& candidate : _graphStack.Peek()->Nodes)
                if (candidate.ID == (uint32)(int32)output->Values[3] && candidate.Type == GRAPH_NODE_MAKE_TYPE(1, 2210)) input = &candidate;
            Array<UtilityItem> signature;
            if (!input || input->Values.Count() <= 3 || (uint32)(int32)input->Values[3] != output->ID || !UtilityItems(output, signature))
            {
                reject(TEXT("Closure requires its paired input node in this graph."));
                return;
            }
            Dictionary<Box*, Value> arguments;
            const UtilityItem* result = nullptr;
            for (const auto& field : signature)
            {
                const UtilityItem* actual = nullptr;
                for (const auto& item : items) if (item.Name == field.Name) actual = &item;
                if (field.Direction != 1)
                {
                    auto* socket = input->TryGetBox(96 + field.Slot);
                    if (!socket) { reject(TEXT("Closure input interface is inconsistent.")); return; }
                    const auto argument = actual ? ReadUtilityValue(node->TryGetBox(16 + actual->Slot), 8 + actual->Slot, socket->Type.Type) : DefaultUtilityValue(socket->Type.Type);
                    arguments.Add(socket, ConvertUtilityValue(argument, socket->Type.Type, node));
                }
                if (field.Direction != 0 && actual && box->ID == 96 + actual->Slot) result = &field;
            }
            if (!result)
            {
                reject(TEXT("The closure has no result with this name."));
                return;
            }
            auto outer = _shaderResults;
            _shaderResults = closure.Captures;
            for (const auto& argument : arguments) { _shaderResults.Remove(argument.Key); _shaderResults.Add(argument.Key, argument.Value); }
            InvalidateExecutionCache();
            _utilityCalls.Add(output);
            value = ReadUtilityValue(output->TryGetBox(16 + result->Slot), 8 + result->Slot, box->Type.Type);
            _utilityCalls.RemoveLast();
            _shaderResults = outer;
            InvalidateExecutionCache();
            value = ConvertUtilityValue(value, box->Type.Type, node);
            return;
        }
        if (node->TypeID == 2213 || node->TypeID == 2214)
        {
            Array<UtilityField> fields;
            if (node->TypeID == 2213)
            {
                for (const auto& item : items)
                {
                    for (const auto& previous : fields)
                        if (previous.Name == item.Name) { reject(TEXT("Bundle fields must have unique names.")); return; }
                    auto* input = node->TryGetBox(16 + item.Slot);
                    if (!input) { reject(TEXT("Bundle field socket is missing.")); return; }
                    const auto data = ReadUtilityValue(input, 8 + item.Slot, input->Type.Type);
                    if (data.Type == ValueType::String) { reject(TEXT("Text is not supported in material bundles.")); return; }
                    fields.Add({ item.Name, data });
                }
            }
            else if (auto* input = node->TryGetBox(0))
            {
                for (auto* connection : input->Connections)
                {
                    const auto handle = eatBox(node, (Box*)connection);
                    const auto* source = _utilityBundles.TryGet(handle.Value);
                    if (!source) { reject(TEXT("Join Bundle expects bundle values.")); return; }
                    for (const auto& field : *source)
                    {
                        bool exists = false;
                        for (const auto& previous : fields) exists |= previous.Name == field.Name;
                        if (!exists) fields.Add(field);
                    }
                }
            }
            const String key = String::Format(TEXT("utilityBundle{0}"), _localIndex++);
            _utilityBundles.Add(key, fields);
            value = Value(ValueType::Structure, key);
            return;
        }
        const auto handle = tryGetValue(node->TryGetBox(0), Value());
        const auto* fields = _utilityBundles.TryGet(handle.Value);
        if (!fields && node->TryGetBox(0) && node->GetBox(0)->HasConnection())
        {
            reject(TEXT("Separate Bundle expects a bundle value."));
            return;
        }
        for (const auto& item : items)
            if (box->ID == 96 + item.Slot)
            {
                if (fields)
                    for (const auto& field : *fields)
                        if (field.Name == item.Name) { value = ConvertUtilityValue(field.Data, box->Type.Type, node); return; }
                value = DefaultUtilityValue(box->Type.Type);
                return;
            }
        reject(TEXT("Unknown bundle result."));
        return;
    }
    if (node->TypeID == 2216 || node->TypeID == 2217)
    {
        ProcessBlenderUtility(box, node, value);
        return;
    }
    if (node->TypeID == 2208)
    {
        if (const auto* bound = _shaderResults.TryGet(box))
        {
            value = *bound;
            return;
        }
        reject(TEXT("Repeat input values and Iteration are only valid inside their loop. Read the result through the paired Repeat Output."));
        return;
    }
    if (node->TypeID == 2209)
    {
        if (_repeatStack.Contains(node))
        {
            reject(TEXT("A Repeat body cannot read its own completed output. Read current values from Repeat Input."));
            return;
        }
        if (const auto* cached = _shaderResults.TryGet(box))
        {
            value = *cached;
            return;
        }
        Node* input = nullptr;
        if (node->Values.Count() > 3 && _graphStack.HasItems())
            for (auto& candidate : _graphStack.Peek()->Nodes)
                if (candidate.ID == (uint32)(int32)node->Values[3] && candidate.Type == GRAPH_NODE_MAKE_TYPE(1,2208))
                    input = &candidate;
        if (!input || !input->TryGetBox(64) || input->Values.Count() <= 3 || (uint32)(int32)input->Values[3] != node->ID)
        {
            reject(TEXT("Repeat requires its paired input node in this graph."));
            return;
        }
        Array<Box*, FixedAllocation<24>> results;
        Array<Value, FixedAllocation<24>> states;
        for (auto& result : node->Boxes)
        {
            if (result.ID < 96 || result.ID >= 120) continue;
            const auto type = result.Type.Type == ValueType::Color ? ValueType::Float4 : result.Type.Type;
            if (type != ValueType::Float && type != ValueType::Float2 && type != ValueType::Float3 &&
                type != ValueType::Float4 && type != ValueType::Int && type != ValueType::Bool)
            {
                reject(TEXT("Repeat currently supports numeric, vector, colour and Boolean state. This state type requires additional compiler support."));
                return;
            }
            if (!input->TryGetBox(result.ID) || !node->TryGetBox(16 + result.ID - 96))
            {
                reject(TEXT("Repeat input and output interfaces do not match."));
                return;
            }
            results.Add(&result);
        }
        if (!results.Contains(box))
        {
            reject(TEXT("Invalid Repeat output socket."));
            return;
        }
        const auto count = writeLocal(tryGetValue(input->TryGetBox(0), 6, Value(1)).Cast(ValueType::Int), input);
        for (auto* result : results)
        {
            const int32 slot = result->ID - 96;
            const auto type = result->Type.Type == ValueType::Color ? ValueType::Float4 : result->Type.Type;
            const auto initial = tryGetValue(input->TryGetBox(16+slot), 8+slot, DefaultUtilityValue(type)).Cast(type);
            states.Add(writeLocal(initial,node));
        }
        auto outer = _shaderResults;
        const Value iteration(ValueType::Int,String::Format(TEXT("repeatIndex{0}"),_localIndex++));
        _writer.Write(TEXT("\t[loop] for (int {0} = 0; {0} < max({1}, 0); ++{0})\n\t{{\n"),iteration.Value,count.Value);
        _repeatStack.Add(node);
        _shaderResults.Remove(input->TryGetBox(64));
        _shaderResults.Add(input->TryGetBox(64),iteration);
        for (int32 i=0;i<results.Count();i++)
        {
            auto* source=input->TryGetBox(results[i]->ID);
            _shaderResults.Remove(source); _shaderResults.Add(source,states[i]);
        }
        InvalidateExecutionCache();
        Array<Value, FixedAllocation<24>> next;
        for (int32 i=0;i<results.Count();i++)
        {
            auto* result=results[i];
            const int32 slot=result->ID-96;
            const auto body=tryGetValue(node->TryGetBox(16+slot),8+slot,DefaultUtilityValue(states[i].Type)).Cast(states[i].Type);
            next.Add(writeLocal(body,node));
        }
        // All next values are computed before assigning any state: cross-state
        // dependencies always observe the same iteration, including nested loops.
        for (int32 i=0;i<states.Count();i++) _writer.Write(TEXT("\t{0} = {1};\n"),states[i].Value,next[i].Value);
        _writer.Write(TEXT("\t}\n"));
        _repeatStack.RemoveLast();
        _shaderResults=outer;
        for (int32 i=0;i<results.Count();i++)
        {
            _shaderResults.Remove(results[i]); _shaderResults.Add(results[i],states[i]);
            if (results[i]==box)value=states[i];
        }
        InvalidateExecutionCache();
        return;
    }
    reject(TEXT("This Blender Utilities node has an interface, but its material compiler implementation is not supported yet."));
}
void MaterialGenerator::ResolveUtilityShaderDeclaration(Box* source, MaterialInfo& info, int32 depth)
{
    if (!source || depth >= 32)
    {
        _unsupportedInput = true;
        OnError(nullptr, source, TEXT("Utility shader declaration is recursive or too deep."));
        return;
    }
    auto* node = source->GetParent<Node>();
    Array<Box*> branches;
    auto append = [&](Box* input)
    {
        if (input && input->HasConnection()) branches.Add(input->FirstConnection());
    };
    if (node->TypeID == 2204)
        append(node->TryGetBox(0));
    else if (node->TypeID >= 2205 && node->TypeID <= 2207)
    {
        String expression;
        int32 constant;
        auto* selector = node->TryGetBox(0);
        const bool compileTime = node->Values[5].Type.Type == ValueType::Bool && (bool)node->Values[5];
        bool known = false;
        if (compileTime)
        {
            if (selector && selector->HasConnection())
                known = UtilityStaticExpression(selector->FirstConnection(), expression) && !StringUtils::Parse(*expression, &constant);
            else
            {
                constant = node->TypeID == 2207 ? (int32)(bool)node->Values[6] : (int32)node->Values[node->TypeID == 2206 ? 2 : 6];
                known = true;
            }
        }
        if (node->TypeID == 2207)
        {
            if (known) append(node->TryGetBox(constant != 0 ? 2 : 1));
            else { append(node->TryGetBox(1)); append(node->TryGetBox(2)); }
        }
        else
        {
            Array<UtilityItem> items;
            if (UtilityItems(node, items))
                for (int32 i = 0; i < items.Count(); i++)
                    if (!known || (node->TypeID == 2206 ? (selector && selector->HasConnection() ? items[i].EnumValue : items[i].Slot) : i) == constant)
                        append(node->TryGetBox(16 + items[i].Slot));
        }
    }
    else if (node->TypeID == 2212)
    {
        auto* input = node->TryGetBox(0);
        if (input && input->HasConnection())
        {
            auto* closure = input->FirstConnection()->GetParent<Node>();
            Array<UtilityItem> items, signature;
            if (closure->Type == GRAPH_NODE_MAKE_TYPE(1, 2211) && UtilityItems(node, items) && UtilityItems(closure, signature))
                for (const auto& result : items)
                    if (source->ID == 96 + result.Slot)
                        for (const auto& field : signature)
                            if (field.Name == result.Name) append(closure->TryGetBox(16 + field.Slot));
        }
    }
    else if (node->TypeID == 2215)
    {
        auto* input = node->TryGetBox(0);
        if (input && input->HasConnection())
        {
            auto* bundle = input->FirstConnection()->GetParent<Node>();
            Array<UtilityItem> items, fields;
            if (bundle->Type == GRAPH_NODE_MAKE_TYPE(1, 2213) && UtilityItems(node, items) && UtilityItems(bundle, fields))
                for (const auto& result : items)
                    if (source->ID == 96 + result.Slot)
                        for (const auto& field : fields)
                            if (field.Name == result.Name) append(bundle->TryGetBox(16 + field.Slot));
        }
    }
    if (branches.HasItems())
        info.ShadingModel = MaterialShadingModel::Unlit;
    for (auto* branch : branches)
    {
        MaterialInfo candidate = info;
        candidate.ShadingModel = MaterialShadingModel::Unlit;
        ResolveShaderDeclaration(branch, candidate, depth + 1);
        if (info.ShadingModel == MaterialShadingModel::Unlit) info.ShadingModel = candidate.ShadingModel;
        else if (candidate.ShadingModel != MaterialShadingModel::Unlit && candidate.ShadingModel != info.ShadingModel)
        {
            _unsupportedInput = true;
            OnError(node, source, TEXT("Utility shader branches require compatible scattering models."));
        }
        if (candidate.BlendMode != MaterialBlendMode::Opaque) info.BlendMode = candidate.BlendMode;
    }
}
#endif
