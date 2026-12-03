// Copyright (c) Wojciech Figat. All rights reserved.

#include "../VolumeProfile.h"
#include "../VolumeStack.h"
#include "Engine/Scripting/Scripting.h"
#include "Engine/Serialization/Json.h"
#include "Engine/Serialization/JsonWriters.h"
#include "Engine/Serialization/JsonTools.h"
#include <cmath>

namespace
{
VolumeComponent* SpawnComponent(const String& name)
{
    const auto type = Scripting::FindScriptingType(StringAnsi(name));
    return type && VolumeComponent::TypeInitializer.IsAssignableFrom(type)
        ? dynamic_cast<VolumeComponent*>(Scripting::NewObject(type))
        : nullptr;
}

void ReadComponent(VolumeComponent* component, const String& data)
{
    if (!component || data.IsEmpty())
        return;
    JsonTools::Document document;
    document.Parse(StringAnsi(data).Get());
    if (!document.HasParseError() && document.IsObject())
        component->Deserialize(document, nullptr);
}
}

VolumeProfile::VolumeProfile(const SpawnParams& params)
    : ScriptingObject(params)
{
}

VolumeProfile::~VolumeProfile()
{
    for (auto* component : Instances)
        if (component)
            component->DeleteObjectNow();
}

void VolumeProfile::Synchronize()
{
    while (Instances.Count() < Entries.Count())
        Instances.Add(nullptr);
    for (int32 i = 0; i < Entries.Count(); i++)
    {
        if (Instances[i])
            continue;
        bool duplicate = false;
        for (int32 j = 0; j < i; j++)
            duplicate |= Entries[j].TypeName == Entries[i].TypeName;
        if (!duplicate)
        {
            Instances[i] = SpawnComponent(Entries[i].TypeName);
            ReadComponent(Instances[i], Entries[i].Data);
        }
    }
}

void VolumeProfile::SetComponents(const Array<VolumeComponentEntry>& value)
{
    // Keep source instances stable while their inspector edits the serialized records.
    for (int32 i = 0; i < Instances.Count(); i++)
    {
        if (Instances[i] && (i >= value.Count() || i >= Entries.Count() || value[i].TypeName != Entries[i].TypeName))
        {
            Instances[i]->DeleteObjectNow();
            Instances[i] = nullptr;
        }
    }
    for (int32 i = 0; i < Math::Min(value.Count(), Instances.Count()); i++)
        if (Instances[i] && value[i].Data != Entries[i].Data)
            ReadComponent(Instances[i], value[i].Data);
    while (Instances.Count() > value.Count())
        Instances.RemoveAt(Instances.Count() - 1);
    Entries = value;
}

int32 VolumeProfile::AddComponent(const String& typeName)
{
    Synchronize();
    for (const auto& entry : Entries)
        if (entry.TypeName == typeName)
            return -1;
    auto* component = SpawnComponent(typeName);
    if (!component)
        return -1;
    VolumeComponentEntry entry;
    entry.TypeName = typeName;
    entry.Data = TEXT("{}");
    Entries.Add(entry);
    Instances.Add(component);
    return Entries.Count() - 1;
}

bool VolumeProfile::RemoveComponent(int32 index)
{
    if (index < 0 || index >= Entries.Count())
        return false;
    if (index < Instances.Count())
    {
        if (Instances[index])
            Instances[index]->DeleteObjectNow();
        Instances.RemoveAt(index);
    }
    Entries.RemoveAt(index);
    return true;
}

VolumeComponent* VolumeProfile::GetComponent(int32 index)
{
    Synchronize();
    return index >= 0 && index < Instances.Count() ? Instances[index] : nullptr;
}

String VolumeProfile::GetComponentData(int32 index)
{
    auto* component = GetComponent(index);
    if (!component)
        return String::Empty;
    rapidjson_flax::StringBuffer buffer;
    CompactJsonWriter writer(buffer);
    writer.StartObject();
    component->Serialize(writer, nullptr);
    writer.EndObject();
    return String(StringAnsiView(buffer.GetString(), (int32)buffer.GetSize()));
}

void VolumeProfile::Blend(VolumeStack& stack, float weight)
{
    if (!std::isfinite(weight) || weight <= 0)
        return;
    Synchronize();
    for (auto* component : Instances)
        if (component && component->Active && !dynamic_cast<GlobalIlluminationVolumeComponent*>(component) &&
            !dynamic_cast<AntiAliasingVolumeComponent*>(component))
            stack.Blend(component, Math::Saturate(weight));
}

void VolumeProfile::BlendSettings(PostProcessSettings& settings, float weight)
{
    Synchronize();
    for (auto* component : Instances)
        if (component && component->Active && !dynamic_cast<GlobalIlluminationVolumeComponent*>(component) &&
            !dynamic_cast<AntiAliasingVolumeComponent*>(component))
            component->BlendSettings(settings, weight);
}

VolumeStack::VolumeStack(const SpawnParams& params)
    : ScriptingObject(params)
{
}

VolumeStack::~VolumeStack()
{
    for (auto* component : Components)
        component->DeleteObjectNow();
}

void VolumeStack::Reset(const PostProcessSettings& defaults)
{
    Settings = defaults;
    for (auto* component : Components)
    {
        component->Active = false;
        component->Reset(defaults);
    }
}

VolumeComponent* VolumeStack::GetComponent(const String& name) const
{
    for (auto* component : Components)
        if (component->GetType().ToString() == name)
            return component;
    return nullptr;
}

void VolumeStack::Blend(VolumeComponent* source, float weight)
{
    if (!source || !source->Active || !std::isfinite(weight) || weight <= 0)
        return;
    auto* result = GetComponent(source->GetType().ToString());
    if (!result)
    {
        result = SpawnComponent(source->GetType().ToString());
        if (!result)
            return;
        Components.Add(result);
        result->Reset(Settings);
    }
    result->Override(source, Math::Saturate(weight));
    result->Active = true;
    result->Order = source->Order;
    result->Apply(Settings);
}

Array<VolumeComponent*> VolumeStack::GetImageEffects(VolumeEffectLocation location) const
{
    Array<VolumeComponent*> result;
    for (auto* component : Components)
        if (component->IsActive() && component->GetLocation() == location)
            result.Add(component);
    // Equal orders retain discovery order. These are image callbacks, not scene draw commands.
    for (int32 i = 1; i < result.Count(); i++)
    {
        auto* value = result[i];
        int32 j = i;
        while (j > 0 && result[j - 1]->Order > value->Order)
        {
            result[j] = result[j - 1];
            j--;
        }
        result[j] = value;
    }
    return result;
}

void VolumeStack::ImportSettings()
{
    for (auto* component : Components)
        component->ImportSettings(Settings);
}
