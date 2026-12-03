// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Level/Actor.h"
#include "ParticleFieldTypes.h"

/// <summary>Value-only field snapshot used by simulation jobs.</summary>
struct FLAXENGINE_API ParticleFieldData
{
    ParticleFieldSettings Settings;
    Vector3 Position;
    Float3 Axis;
    void Evaluate(const Vector3& position, float weight, Float3& acceleration, float& drag, float* quadraticDrag = nullptr, float time = 0.0f) const;
};

/// <summary>A scene effector for emitter particles. Simulation is independent of rendering and visibility.</summary>
API_CLASS(Attributes="ActorContextMenu(\"New/Visuals/Particle Field\"), ActorToolbox(\"Visuals\")")
class FLAXENGINE_API ParticleField : public Actor
{
    DECLARE_SCENE_OBJECT(ParticleField);
private:
    ParticleFieldSettings _settings;
    void RefreshField();
    void RemoveField();
public:
    /// <summary>Force mode, strength and falloff settings.</summary>
    API_PROPERTY(Attributes="EditorDisplay(\"Particle Field\"), EditorOrder(0)") const ParticleFieldSettings& GetSettings() const { return _settings; }
    API_PROPERTY() void SetSettings(const ParticleFieldSettings& value);
    static Array<ParticleFieldData> Capture(const Scene* scene, const LayersMask& layers);
    void Serialize(SerializeStream& stream, const void* otherObj) override;
    void Deserialize(DeserializeStream& stream, ISerializeModifier* modifier) override;
    void OnDeleteObject() override;
    void OnParentChanged() override;
    void OnLayerChanged() override;
    void OnActiveInTreeChanged() override;
#if USE_EDITOR
    void OnDebugDrawSelected() override;
#endif
protected:
    void OnEnable() override;
    void OnDisable() override;
    void OnTransformChanged() override;
};
