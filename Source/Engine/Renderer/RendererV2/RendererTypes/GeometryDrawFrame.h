// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Renderer/RenderList.h"
/// <summary>Frame-local opaque submissions retained until the graph finalizes motion vectors.</summary>
class GeometryDrawFrame : public RenderBuffers::CustomBuffer
{
public:
    Array<RenderList*> Lists;
    bool NonReceiversDrawn = false;
    bool Borrowed = false;
    void DrawNonReceivers(RenderContext& context)
    {
        if (NonReceiversDrawn) return;
        auto* original = context.List;
        for (auto* list : Lists)
        {
            context.List = list;
            list->ExecuteDrawCalls(context, DrawCallsListType::GBufferNoDecals);
        }
        context.List = original;
        NonReceiversDrawn = true;
    }
    ~GeometryDrawFrame() override { Reset(); }
    void Reset()
    {
        if (!Borrowed) for (auto* list : Lists) RenderList::ReturnToPool(list);
        Lists.Clear();
        Borrowed = false;
        NonReceiversDrawn = false;
    }
};
