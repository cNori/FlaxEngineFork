// Copyright (c) Wojciech Figat. All rights reserved.
#include "../RenderPipeline.h"
#include "Engine/Serialization/Serialization.h"
#include "Engine/Core/Log.h"
#include "Engine/Graphics/RenderTask.h"
#include <cmath>

namespace
{
    String Key(const String& compositor,const String& name) { return String::Format(TEXT("{0}:{1}:{2}"),compositor.Length(),compositor,name); }
    bool Normalize(const RenderPipelineCompositorParameter& parameter,const Variant& input,Variant& output)
    {
        const auto type=input.Type.Type;
        if (type!=VariantType::Bool && type!=VariantType::Int && type!=VariantType::Uint && type!=VariantType::Int64 && type!=VariantType::Uint64 && type!=VariantType::Float && type!=VariantType::Double) return false;
        const double number=(double)input;
        if (!std::isfinite(number)) return false;
        switch (parameter.Type)
        {
        case RenderPipelineParameterType::Boolean: output=Variant(number!=0); return true;
        case RenderPipelineParameterType::Enum:
            if (number<0 || number>=parameter.Options.Count() || number!=Math::Floor(number)) return false;
            output=Variant((int32)number); return true;
        case RenderPipelineParameterType::Integer:
            if (number<MIN_int32 || number>MAX_int32 || number!=Math::Floor(number)) return false;
            output=Variant((int32)number); return true;
        case RenderPipelineParameterType::Float:
            if (number < -MAX_float || number > MAX_float) return false;
            output=Variant((float)number); return true;
        }
        return false;
    }
}
const RenderPipelineCompositorParameter* RenderPipeline::FindCompositorParameter(const String& compositorName,const String& name) const
{
    for (const auto& compositor : Compositors)
        if (compositor.Graph.Name==compositorName)
            for (const auto& parameter : compositor.Graph.Parameters)
                if (parameter.Name==name) return &parameter;
    return nullptr;
}
Array<RenderPipelineCompositorParameter> RenderPipeline::GetCompositorParameters(const String& name) const
{
    for (const auto& compositor : Compositors) if (compositor.Graph.Name==name) return compositor.Graph.Parameters;
    return {};
}
Array<RenderPipelineCompositorParameterGroup> RenderPipeline::GetCompositorParameterGroups(const String& name) const
{
    for (const auto& compositor : Compositors) if (compositor.Graph.Name==name) return compositor.Graph.ParameterGroups;
    return {};
}
Variant RenderPipeline::GetCompositorParameterValue(const String& compositor,const String& name,SceneRenderTask* task) const
{
    const auto* parameter=FindCompositorParameter(compositor,name);
    if (!parameter) return Variant();
    Variant normalized;
    if (task)
        if (const auto* value=task->_compositorParameters.TryGet(Key(compositor,name)))
            if (Normalize(*parameter,*value,normalized)) return normalized;
    return Normalize(*parameter,parameter->DefaultValue,normalized) ? normalized : Variant();
}
bool RenderPipeline::SetCompositorParameter(SceneRenderTask* task,const String& compositor,const String& name,const Variant& value)
{
    const auto* parameter=FindCompositorParameter(compositor,name);
    Variant normalized;
    if (Executing || !task || !parameter || !Normalize(*parameter,value,normalized)) return false;
    if ((parameter->Type==RenderPipelineParameterType::Float || parameter->Type==RenderPipelineParameterType::Integer) &&
        parameter->Maximum>parameter->Minimum && ((double)normalized<parameter->Minimum || (double)normalized>parameter->Maximum)) return false;
    if (parameter->Type==RenderPipelineParameterType::Enum && name==TEXT("ViewMode") &&
        (int32)GetCompositorParameterValue(compositor,name,task)!=(int32)normalized)
        LOG(Info,"Compositor display selected: {0} / {1}, view {2}",compositor,parameter->Options[(int32)normalized],task->GetID());
    task->_compositorParameters[Key(compositor,name)]=normalized;
    return true;
}
void RenderPipeline::ResetCompositorParameters(SceneRenderTask* task,const String& compositor)
{
    if (Executing || !task) return;
    for (const auto& parameter : GetCompositorParameters(compositor)) task->_compositorParameters.Remove(Key(compositor,parameter.Name));
}
Array<RenderStageResource> RenderPipeline::GetParameterResourceTypes(int32 index) const
{
    Array<RenderStageResource> result;
    if (index<0 || index>=Compositors.Count()) return result;
    for (const auto& parameter : Compositors[index].Graph.Parameters)
    {
        Variant normalized;
        if (parameter.Name.IsEmpty() || !Normalize(parameter,parameter.DefaultValue,normalized)) continue;
        auto& port=result.AddOne(); port.Name=parameter.Name;
        port.DisplayName=parameter.DisplayName.HasChars()?parameter.DisplayName:parameter.Name;
        if (parameter.Group.HasChars()) port.DisplayName=parameter.Group+TEXT(" / ")+port.DisplayName;
        port.Type=parameter.Type==RenderPipelineParameterType::Boolean ? RenderGraphResourceType::Boolean :
            parameter.Type==RenderPipelineParameterType::Float ? RenderGraphResourceType::Float : RenderGraphResourceType::Integer;
        port.SharedResourceName=String::Format(TEXT("Compositor.{0}.Parameters.{1}"),index,parameter.Name);
    }
    return result;
}
Variant RenderPipeline::GetSharedValue(const String& name) const
{
    const int32 index=OverrideCompositorIndex>=0 ? OverrideCompositorIndex : SelectedCompositorIndex;
    if (index<0 || index>=Compositors.Count()) return Variant();
    const auto& compositor=Compositors[index];
    for (const auto& parameter : compositor.Graph.Parameters)
        if (name==String::Format(TEXT("Compositor.{0}.Parameters.{1}"),index,parameter.Name))
            return GetCompositorParameterValue(compositor.Graph.Name,parameter.Name,ActiveRenderTask);
    for (int32 i=0;i<compositor.Stages.Count();i++)
        if (compositor.StageStates[i].Completed)
            for (const auto& port : compositor.Stages[i]->GetOutputs())
                if (port.SharedResourceName==name) return compositor.Stages[i]->GetOutputValue(port.Name);
    return Variant();
}

void RenderPipelineCompositorParameter::Serialize(SerializeStream& stream, const void* otherObj)
{
    SERIALIZE_GET_OTHER_OBJ(RenderPipelineCompositorParameter);
    SERIALIZE(Name);
    SERIALIZE(DisplayName);
    SERIALIZE(Group);
    SERIALIZE(Tooltip);
    SERIALIZE(Type);
    SERIALIZE(DefaultValue);
    SERIALIZE(Options);
    SERIALIZE(InlineOptions);
    SERIALIZE(GroupedOptionsMask);
    SERIALIZE(Minimum);
    SERIALIZE(Maximum);
    SERIALIZE(Step);
}

void RenderPipelineCompositorParameter::Deserialize(DeserializeStream& stream, ISerializeModifier* modifier)
{
    if (!stream.IsObject()) return;
    DESERIALIZE(Name);
    DESERIALIZE(DisplayName);
    DESERIALIZE(Group);
    DESERIALIZE(Tooltip);
    DESERIALIZE(Type);
    const auto defaultValue = stream.FindMember("DefaultValue");
    if (defaultValue != stream.MemberEnd())
    {
        auto& value = defaultValue->value;
        // Native serialization wraps Variant values; the managed asset editor
        // writes the numeric/bool object directly. Accept both saved formats.
        if (value.IsObject()) Serialization::Deserialize(value, DefaultValue, modifier);
        else if (value.IsBool()) DefaultValue = Variant(value.GetBool());
        else if (value.IsInt64()) DefaultValue = Variant(value.GetInt64());
        else if (value.IsUint64()) DefaultValue = Variant(value.GetUint64());
        else if (value.IsDouble()) DefaultValue = Variant(value.GetDouble());
    }
    DESERIALIZE(Options);
    DESERIALIZE(InlineOptions);
    DESERIALIZE(GroupedOptionsMask);
    DESERIALIZE(Minimum);
    DESERIALIZE(Maximum);
    DESERIALIZE(Step);
}

bool RenderPipelineCompositorParameter::ShouldSerialize(const void* otherObj) const
{
    SERIALIZE_GET_OTHER_OBJ(RenderPipelineCompositorParameter);
    bool result = false;
    result |= Serialization::ShouldSerialize(Name, &other->Name);
    result |= Serialization::ShouldSerialize(DisplayName, &other->DisplayName);
    result |= Serialization::ShouldSerialize(Group, &other->Group);
    result |= Serialization::ShouldSerialize(Tooltip, &other->Tooltip);
    result |= Serialization::ShouldSerialize(Type, &other->Type);
    result |= Serialization::ShouldSerialize(DefaultValue, &other->DefaultValue);
    result |= Serialization::ShouldSerialize(Options, &other->Options);
    result |= Serialization::ShouldSerialize(InlineOptions, &other->InlineOptions);
    result |= Serialization::ShouldSerialize(GroupedOptionsMask, &other->GroupedOptionsMask);
    result |= Serialization::ShouldSerialize(Minimum, &other->Minimum);
    result |= Serialization::ShouldSerialize(Maximum, &other->Maximum);
    result |= Serialization::ShouldSerialize(Step, &other->Step);
    return result;
}
