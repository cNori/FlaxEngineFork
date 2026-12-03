// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"

MaterialGenerator::Value MaterialGenerator::DefaultUtilityValue(ValueType type)
{
    if (type == ValueType::Structure)
    {
        const String key = TEXT("utilityEmptyBundle");
        if (!_utilityBundles.ContainsKey(key))
            _utilityBundles.Add(key, Array<UtilityField>());
        return Value(type, key);
    }
    if (type == ValueType::String)
    {
        _unsupportedInput = true;
        return Value::Zero;
    }
    return Value::InitForZero(type);
}

MaterialGenerator::Value MaterialGenerator::ReadUtilityValue(Box* input, int32 valueIndex, ValueType type)
{
    const auto fallback = DefaultUtilityValue(type);
    return type == ValueType::Void || type == ValueType::Structure ? tryGetValue(input, fallback) : tryGetValue(input, valueIndex, fallback);
}

MaterialGenerator::Value MaterialGenerator::ConvertUtilityValue(const Value& source, ValueType target, Node* caller)
{
    auto reject = [&]()
    {
        _unsupportedInput = true;
        OnError(caller, nullptr, TEXT("These material value types have no implicit conversion."));
        return Value::Zero;
    };
    if (source.Type == ValueType::String || target == ValueType::String)
        return reject();
    if (source.Type == target)
        return source;
    const auto numeric = [](ValueType type)
    {
        return type == ValueType::Float || type == ValueType::Int || type == ValueType::Bool ||
            type == ValueType::Float2 || type == ValueType::Float3 || type == ValueType::Float4 || type == ValueType::Color;
    };
    if (!numeric(source.Type) || !numeric(target))
        return reject();

    Value scalar = source;
    const bool color = source.Type == ValueType::Color || source.Type == ValueType::Float4;
    if (target == ValueType::Bool)
    {
        const String expression = source.Type == ValueType::Float2 || source.Type == ValueType::Float3 || color ?
            String::Format(color ? TEXT("any(({0}).rgb != 0)") : TEXT("any(({0}) != 0)"), source.Value) :
            String::Format(TEXT("(({0}) != 0)"), source.Value);
        return Value(ValueType::Bool, expression);
    }
    if (target == ValueType::Float || target == ValueType::Int)
    {
        if (color)
            scalar = Value(ValueType::Float, String::Format(TEXT("dot(({0}).rgb, float3(0.2126, 0.7152, 0.0722))"), source.Value));
        else if (source.Type == ValueType::Float3)
            scalar = Value(ValueType::Float, String::Format(TEXT("dot({0}, float3(1.0/3, 1.0/3, 1.0/3))"), source.Value));
        else if (source.Type == ValueType::Float2)
            scalar = Value(ValueType::Float, String::Format(TEXT("dot({0}, float2(0.5, 0.5))"), source.Value));
        return scalar.Cast(target);
    }
    if (target == ValueType::Color || target == ValueType::Float4)
    {
        if (color)
            return Value(target, source.Value);
        const auto rgb = source.Cast(ValueType::Float3);
        return Value(target, String::Format(TEXT("float4({0}, 1.0)"), rgb.Value));
    }
    return source.Cast(target);
}

MaterialGenerator::Value MaterialGenerator::SelectUtilityValue(const Value& condition, const Value& a, const Value& b, Node* caller, int32 depth)
{
    if (condition.Value == TEXT("false") || condition.Value == TEXT("0"))
        return a;
    if (condition.Value == TEXT("true") || condition.Value == TEXT("1"))
        return b;
    if (a.Type == ValueType::Structure && b.Type == ValueType::Structure && depth < 32)
    {
        if (a.Value == b.Value)
            return a;
        // Copy before recursion, since registering a nested bundle can relocate the dictionary.
        const auto* first = _utilityBundles.TryGet(a.Value);
        const auto* second = _utilityBundles.TryGet(b.Value);
        if (first && second)
        {
            const auto left = *first, right = *second;
            Array<UtilityField> fields;
            for (const auto& field : left)
            {
                Value other = DefaultUtilityValue(field.Data.Type);
                for (const auto& candidate : right)
                    if (candidate.Name == field.Name) other = ConvertUtilityValue(candidate.Data, field.Data.Type, caller);
                fields.Add({ field.Name, SelectUtilityValue(condition, field.Data, other, caller, depth + 1) });
            }
            for (const auto& field : right)
            {
                bool found = false;
                for (const auto& candidate : left) found |= candidate.Name == field.Name;
                if (!found)
                    fields.Add({ field.Name, SelectUtilityValue(condition, DefaultUtilityValue(field.Data.Type), field.Data, caller, depth + 1) });
            }
            const String key = String::Format(TEXT("utilityBundle{0}"), _localIndex++);
            _utilityBundles.Add(key, fields);
            return Value(ValueType::Structure, key);
        }
    }
    if (a.Type == ValueType::String || a.Type == ValueType::Structure || b.Type == ValueType::Structure || depth >= 32)
    {
        _unsupportedInput = true;
        OnError(caller, nullptr, TEXT("A runtime switch cannot select text or different callable closures. Use a constant enum/index, or switch their evaluated results."));
        return Value::Zero;
    }
    const auto converted = ConvertUtilityValue(b, a.Type, caller);
    if (a.Type == ValueType::Void)
    {
        const auto result = writeLocal(ValueType::Void, caller);
        _writer.Write(TEXT("\tif ({0}) {1} = {2}; else {1} = {3};\n"), condition.Value, result.Value, converted.Value, a.Value);
        return result;
    }
    return writeLocal(a.Type, String::Format(TEXT("({0}) ? ({1}) : ({2})"), condition.Value, converted.Value, a.Value), caller);
}
#endif
