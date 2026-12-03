// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "../RenderPipeline.h"

/// <summary>Producer-owned registration token. The pipeline owns the proxy itself.</summary>
class RenderPipelineProxyRegistration
{
    ScriptingObjectReference<RenderPipeline> Owner;
    uint64 ID = 0;
public:
    RenderPipelineProxyRegistration() = default;
    NON_COPYABLE(RenderPipelineProxyRegistration);
    ~RenderPipelineProxyRegistration() { Reset(); }
    RenderTransformID GetTransformID() const { return Owner && ID ? Owner->GetProxyTransformID(ID) : RenderTransformID(); }
    void UpdateTransform() { if (Owner && ID) Owner->UpdateProxyTransform(ID); }
    void Notify(RenderPipelineProxyChange flags) { if (Owner && ID) Owner->OnProxyEdited(ID, (uint32)flags); }
    void Reset()
    {
        if (Owner && ID) Owner->UnRegister(ID);
        Owner=nullptr;
        ID=0;
    }
    void Register(RenderPipeline* pipeline,IRenderPipelineDataProxy* proxy)
    {
        Reset();
        Owner=pipeline;
        if (pipeline) pipeline->Register(proxy,ID);
        else if (proxy) Delete(proxy);
    }
};
