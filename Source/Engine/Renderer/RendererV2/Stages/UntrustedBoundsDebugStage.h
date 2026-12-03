// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "DebugDrawDataStage.h"

/// <summary>Submits magenta bounds and fallback markers for objects that cannot be safely frustum-culled.</summary>
API_CLASS() class FLAXENGINE_API UntrustedBoundsDebugStage : public DebugDrawDataStage
{
    DECLARE_SCRIPTING_TYPE(UntrustedBoundsDebugStage);
    uint32 Count = 0;
    uint32 Unpositioned = 0;
public:
    /// <summary>Enable this diagnostic independently from other editor submissions.</summary>
    API_FIELD() bool Enabled = true;
    /// <summary>Fallback marker size in centimeters for invalid or zero-sized bounds.</summary>
    API_FIELD() float MarkerSize = 50;
    /// <summary>Number of submitted untrusted objects.</summary>
    API_PROPERTY() uint32 GetCount() const { return Count; }
    /// <summary>Objects for which no finite marker position could be recovered.</summary>
    API_PROPERTY() uint32 GetUnpositioned() const { return Unpositioned; }
    void Configure(const String& settings) override;
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
};
