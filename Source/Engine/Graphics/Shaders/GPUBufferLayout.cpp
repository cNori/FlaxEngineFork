// Copyright (c) Wojciech Figat. All rights reserved.
#include "GPUBufferLayout.h"
#include "Engine/Serialization/JsonTools.h"
#include "Engine/Core/Collections/HashSet.h"

int32 GPUBufferLayoutField::GetSize() const
{
    const uint32 type = (uint32)Type;
    return type <= 7 ? ((type % 4) + 1) * 4 : type <= 9 ? 4 : 0;
}
const Char* GPUBufferLayout::GetFieldTypeName(GPUBufferFieldType type)
{
    static const Char* names[] = {TEXT("float"),TEXT("float2"),TEXT("float3"),TEXT("float4"),TEXT("int"),TEXT("int2"),TEXT("int3"),TEXT("int4"),TEXT("uint"),TEXT("bool")};
    return (uint32)type < ARRAY_COUNT(names) ? names[(uint32)type] : nullptr;
}
namespace
{
    bool Identifier(const String& name)
    {
        if (name.IsEmpty() || name.Length() > 128) return false;
        for (int32 i = 0; i < name.Length(); i++)
        {
            const auto c = name[i];
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (i > 0 && c >= '0' && c <= '9'))) return false;
        }
        const Char* reserved[] = {TEXT("struct"),TEXT("float"),TEXT("float2"),TEXT("float3"),TEXT("float4"),TEXT("int"),TEXT("uint"),TEXT("bool"),TEXT("void"),TEXT("if"),TEXT("for"),TEXT("while"),TEXT("return"),TEXT("Material")};
        for (const auto* word : reserved) if (name == word) return false;
        return true;
    }
}
String GPUBufferLayout::GetValidationError() const
{
    if (!Identifier(Name)) return TEXT("Layout name must be an HLSL identifier.");
    if (Stride <= 0 || Stride > 1048576 || Stride % 4) return TEXT("Stride must be a positive multiple of 4 bytes, no larger than 1 MB.");
    if (Fields.IsEmpty() || Fields.Count() > 64) return TEXT("Define between 1 and 64 fields.");
    HashSet<String> names;
    for (int32 i = 0; i < Fields.Count(); i++)
    {
        const auto& field = Fields[i];
        if (!Identifier(field.Name) || !names.Add(field.Name)) return TEXT("Field names must be unique HLSL identifiers.");
        const int32 size = field.GetSize();
        if (!size || field.Offset < 0 || field.Offset % 4 || field.Offset > Stride - size) return TEXT("Field offset/type exceeds the record stride or is not 4-byte aligned.");
        for (int32 j = 0; j < i; j++)
            if (field.Offset < Fields[j].Offset + Fields[j].GetSize() && Fields[j].Offset < field.Offset + size) return TEXT("Buffer fields overlap.");
    }
    return String::Empty;
}
bool GPUBufferLayout::IsCompatible(const GPUBufferDescription& description) const
{
    return GetValidationError().IsEmpty() && EnumHasAllFlags(description.Flags, GPUBufferFlags::RawBuffer | GPUBufferFlags::ShaderResource) &&
        description.Size >= (uint32)Stride && description.Size % (uint32)Stride == 0;
}
GPUBufferDescription GPUBufferLayout::CreateBufferDescription(int32 count) const
{
    if (count <= 0 || GetValidationError().HasChars() || count > MAX_int32 / Stride) return GPUBufferDescription();
    return GPUBufferDescription::Raw(Stride * count, GPUBufferFlags::ShaderResource);
}
bool GPUBufferLayout::Parse(const String& text, GPUBufferLayout& result, String& error)
{
    JsonTools::Document json; json.Parse(StringAnsi(text).Get());
    if (json.HasParseError() || !json.IsObject()) {error = TEXT("Invalid buffer layout JSON.");return false;}
    result.Name = JsonTools::GetString(json, "Name", TEXT("BufferData"));
    result.Stride = JsonTools::GetInt(json, "Stride", 16);
    result.Fields.Clear();
    const auto fields = json.FindMember("Fields");
    if (fields != json.MemberEnd() && fields->value.IsArray())
        for (const auto& value : fields->value.GetArray())
        {
            if (!value.IsObject()) {error = TEXT("Buffer fields must be objects.");return false;}
            auto& field = result.Fields.AddOne();
            field.Name = JsonTools::GetString(value, "Name", String::Empty);
            field.Type = (GPUBufferFieldType)JsonTools::GetInt(value, "Type", 0);
            field.Offset = JsonTools::GetInt(value, "Offset", 0);
        }
    error = result.GetValidationError();
    return error.IsEmpty();
}
