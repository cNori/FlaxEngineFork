// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Level/Actor.h"
#include "Engine/Graphics/RenderTask.h"
/// <summary>Shared actor scope checks, including children of custom prefab/preview roots.</summary>
inline bool IsRenderPipelineActorVisible(const Actor* actor, const SceneRenderTask* task, bool staticFlags = false, const LayersMask* layerMask = nullptr)
{
    if (!actor || !actor->IsActiveInHierarchy()) return false;
    if (!task) return actor->GetScene() != nullptr;
    if (!((layerMask ? layerMask->Mask : task->View.RenderLayersMask.Mask) & actor->GetLayerMask())) return false;
    if (staticFlags && (actor->GetStaticFlags() & task->View.StaticFlagsMask) != task->View.StaticFlagsCompare) return false;
    if (actor->GetScene() && ((EnumHasAnyFlags(task->ActorsSource, ActorsSources::Scenes)) ||
        (EnumHasAnyFlags(task->ActorsSource, ActorsSources::CustomScenes) && task->CustomScenes.Contains(actor->GetScene())))) return true;
    if (EnumHasAnyFlags(task->ActorsSource, ActorsSources::CustomActors))
        for (auto* current = actor; current; current = current->GetParent())
            if (task->CustomActors.Contains(const_cast<Actor*>(current))) return true;
    return false;
}
