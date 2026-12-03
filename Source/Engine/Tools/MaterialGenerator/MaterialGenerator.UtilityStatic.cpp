// Copyright (c) Wojciech Figat. All rights reserved.
#if COMPILE_WITH_MATERIAL_GRAPH
#include "MaterialGenerator.h"

bool MaterialGenerator::UtilityStaticExpression(Box* source, String& expression, int32 depth)
{
    if (!source || depth >= 32)
        return false;
    auto* node = source->GetParent<Node>();
    auto literal = [&](const Variant& v)
    {
        if (v.Type.Type != ValueType::Bool && v.Type.Type != ValueType::Int)
            return false;
        expression = Value(v.Type.Type == ValueType::Bool ? Variant((int32)(bool)v) : v).Value;
        return true;
    };
    auto input = [&](int32 id, int32 index, String& text)
    {
        auto* socket = node->TryGetBox(id);
        if (socket && socket->HasConnection())
            return UtilityStaticExpression(socket->FirstConnection(), text, depth + 1);
        if (index >= node->Values.Count())
            return false;
        const auto& v = node->Values[index];
        if (v.Type.Type != ValueType::Bool && v.Type.Type != ValueType::Int)
            return false;
        text = Value(v.Type.Type == ValueType::Bool ? Variant((int32)(bool)v) : v).Value;
        return true;
    };
    if (node->Type == GRAPH_NODE_MAKE_TYPE(1, 2110))
    {
        expression = TEXT("MATERIAL_PLATFORM");
        return true;
    }
    if (node->GroupID == 2 && (node->TypeID == 1 || node->TypeID == 2))
        return node->Values.HasItems() && literal(node->Values[0]);
    if (node->GroupID == 1 && (node->TypeID == 2100 || node->TypeID == 2101))
        return input(0, 6, expression);
    if (node->GroupID == 12 && node->TypeID >= 1 && node->TypeID <= 6)
    {
        String a, b;
        if (!input(0, 0, a) || !input(1, 1, b))
            return false;
        const Char* operations[] = { TEXT("=="), TEXT("!="), TEXT(">"), TEXT("<"), TEXT("<="), TEXT(">=") };
        int32 x, y;
        if (!StringUtils::Parse(*a, &x) && !StringUtils::Parse(*b, &y))
        {
            bool result = node->TypeID == 1 ? x == y : node->TypeID == 2 ? x != y : node->TypeID == 3 ? x > y : node->TypeID == 4 ? x < y : node->TypeID == 5 ? x <= y : x >= y;
            expression = result ? TEXT("1") : TEXT("0");
        }
        else
            expression = String::Format(TEXT("(({0}) {1} ({2}))"), a, operations[node->TypeID - 1], b);
        return true;
    }
    if (node->Type == GRAPH_NODE_MAKE_TYPE(1, 2200))
    {
        String a, b;
        const int32 op = (int32)node->Values[0];
        if (!input(0, 6, a) || (op != 2 && !input(1, 7, b)))
            return false;
        const Char* expressions[] = { TEXT("(({0}) && ({1}))"), TEXT("(({0}) || ({1}))"), TEXT("!({0})"),
            TEXT("!(({0}) && ({1}))"), TEXT("!(({0}) || ({1}))"), TEXT("(({0}) == ({1}))"),
            TEXT("(({0}) != ({1}))"), TEXT("(!({0}) || ({1}))"), TEXT("(({0}) && !({1}))") };
        if (op < 0 || op >= ARRAY_COUNT(expressions))
            return false;
        expression = String::Format(expressions[op], a, b);
        return true;
    }
    return false;
}
#endif
