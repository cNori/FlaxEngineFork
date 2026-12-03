// Copyright (c) Wojciech Figat. All rights reserved.

#include "../VolumeSettingsStage.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineSettingsDataProxy.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "../../Volumes/VolumeProfile.h"
#include "../../Volumes/VolumeStack.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/Graphics.h"
#include "Engine/Level/Actors/PostFxVolume.h"
#include "Engine/Core/Collections/Sorting.h"

VolumeSettingsStage::VolumeSettingsStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

VolumeSettingsStage::~VolumeSettingsStage()
{
    for (auto* frame : Storage)
    {
        frame->Value.Stack->DeleteObjectNow();
        Delete(frame);
    }
}

void VolumeSettingsStage::Init()
{
    AddInput(TEXT("Volumes"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddOutput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
}

void VolumeSettingsStage::OnBeginFrame(RenderPipeline*)
{
    Frames.Clear();
    for (int32 i = Storage.Count() - 1; i >= 0; i--)
    {
        if (Storage[i]->TaskID != Guid::Empty && !Storage[i]->Task)
        {
            Storage[i]->Value.Stack->DeleteObjectNow();
            Delete(Storage[i]);
            Storage.RemoveAt(i);
        }
    }
}

StageResult VolumeSettingsStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || pipeline->ActiveViewpointIndex < 0)
        return StageResult::Failed;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    const auto* origin = viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    if (!origin)
        return StageResult::Failed;

    const int32 index = pipeline->ActiveViewpointIndex;
    const Guid taskID = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->GetID() : Guid::Empty;
    Frame* frame = nullptr;
    for (auto* existing : Storage)
    {
        if (existing->TaskID == taskID && existing->ViewIndex == index)
        {
            frame = existing;
            break;
        }
    }
    if (!frame)
    {
        frame = New<Frame>();
        frame->Task = pipeline->ActiveRenderTask;
        frame->TaskID = taskID;
        frame->ViewIndex = index;
        frame->Value.Stack = ScriptingObject::NewObject<VolumeStack>();
        Storage.Add(frame);
    }
    while (Frames.Count() <= index)
        Frames.Add(nullptr);
    Frames[index] = frame;
    frame->Valid = false;

    RenderContext context;
    context.Task = pipeline->ActiveRenderTask;
    context.List = RenderList::GetFromPool();
    Matrix inverse;
    Matrix::Invert(viewpoint->View, inverse);
    context.View.WorldPosition = viewpoint->HasVolumeSettings
        ? viewpoint->VolumePosition
        : origin->Value.Translation + Vector3(inverse.GetTranslation());
    context.View.RenderLayersMask = viewpoint->HasVolumeSettings
        ? viewpoint->VolumeLayerMask
        : context.Task ? context.Task->View.RenderLayersMask : LayersMask();
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Volumes")))
        if (auto* volume = proxy ? dynamic_cast<IRenderPipelineSettingsDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            volume->AppendSettings(context);
    Sorting::QuickSort(context.List->Blendable);

    auto* stack = frame->Value.Stack;
    stack->Reset(Graphics::GetNeutralPostProcessSettings());
    if (auto* profile = Graphics::DefaultVolumeProfile.GetInstance())
        profile->Blend(*stack, 1.0f);
    for (auto& blend : context.List->Blendable)
    {
        auto* volume = dynamic_cast<PostFxVolume*>(blend.Provider);
        if (volume && volume->Profile)
        {
            if (auto* profile = volume->Profile.GetInstance())
                profile->Blend(*stack, blend.Weight);
        }
        else
        {
            blend.Provider->Blend(stack->EditSettings(), blend.Weight);
            stack->ImportSettings();
        }
    }
    // World rendering and anti-aliasing quality are global, not volume overrides.
    auto& settings = stack->EditSettings();
    settings.GlobalIllumination = Graphics::GlobalIllumination;
    settings.GlobalIllumination.Reflections = Graphics::Reflections;
    settings.AntiAliasing.Mode = Graphics::AntiAliasing;
    frame->Value.Settings = stack->GetSettings();
    RenderList::ReturnToPool(context.List);
    frame->Valid = true;
    return StageResult::Completed;
}

const RenderPipelineViewSettings* VolumeSettingsStage::GetOutputViewSettings(const String& name, int32 view) const
{
    return name == TEXT("Settings") && view >= 0 && view < Frames.Count() && Frames[view] && Frames[view]->Valid ? &Frames[view]->Value : nullptr;
}

VolumeStack* VolumeSettingsStage::GetStack(int32 view) const
{
    const auto* value = GetOutputViewSettings(TEXT("Settings"), view);
    return value ? value->Stack : nullptr;
}
