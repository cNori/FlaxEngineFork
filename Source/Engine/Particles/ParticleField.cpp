// Copyright (c) Wojciech Figat. All rights reserved.

#include "ParticleField.h"
#include "Engine/Serialization/Serialization.h"
#include "Engine/Debug/DebugDraw.h"
#include <mutex>
#include <cmath>

namespace
{
    struct FieldEntry
    {
        const ParticleField* Owner;
        const Scene* SceneOwner;
        uint32 Layer;
        ParticleFieldData Data;
    };

    std::mutex FieldsLock;
    Array<FieldEntry> Fields;
}

ParticleField::ParticleField(const SpawnParams& params)
    : Actor(params)
{
    _box = BoundingBox(_transform.Translation - Vector3(50), _transform.Translation + Vector3(50));
    BoundingSphere::FromBox(_box, _sphere);
}

void ParticleField::SetSettings(const ParticleFieldSettings& value)
{
    ParticleFieldSettings settings = value;
    settings.Strength = std::isfinite(value.Strength) ? Math::Clamp(value.Strength, -1000000.0f, 1000000.0f) : 0.0f;
    settings.Radius = std::isfinite(value.Radius) ? Math::Clamp(value.Radius, 0.0f, 100000000.0f) : 500.0f;
    settings.FalloffPower = std::isfinite(value.FalloffPower) ? Math::Clamp(value.FalloffPower, 0.0f, 32.0f) : 2.0f;
    const auto positive = [](float v, float maximum) { return std::isfinite(v) ? Math::Clamp(v, 0.0f, maximum) : 0.0f; };
    settings.Flow = positive(value.Flow, 10000);
    settings.NoiseAmount = positive(value.NoiseAmount, 100);
    settings.NoiseSize = Math::Max(positive(value.NoiseSize, 100000000), 0.001f);
    settings.NoiseSpeed = positive(value.NoiseSpeed, 10000);
    settings.LinearDrag = positive(value.LinearDrag, 10000);
    settings.QuadraticDrag = positive(value.QuadraticDrag, 10000);
    settings.MinimumDistance = positive(value.MinimumDistance, settings.Radius > 0 ? settings.Radius : 100000000);
    settings.RadialMaximum = positive(value.RadialMaximum, 100000000);
    settings.RadialMinimum = positive(value.RadialMinimum, settings.RadialMaximum > 0 ? settings.RadialMaximum : 100000000);
    settings.RadialPower = positive(value.RadialPower, 32);
    settings.ConeAngle = std::isfinite(value.ConeAngle) ? Math::Clamp(value.ConeAngle, .1f, 89.9f) : 45.0f;
    {
        std::lock_guard<std::mutex> guard(FieldsLock);
        _settings = settings;
    }
    RefreshField();
}

void ParticleField::RefreshField()
{
    std::lock_guard<std::mutex> guard(FieldsLock);
    Real radius = Math::Max(_settings.Radius, 50.0f);
    if (_settings.Falloff == ParticleFieldFalloff::Tube)
        radius += _settings.RadialMaximum;
    else if (_settings.Falloff == ParticleFieldFalloff::Cone)
        radius /= Math::Cos(_settings.ConeAngle * (PI / 180.0f));
    _box = BoundingBox(_transform.Translation - Vector3(radius), _transform.Translation + Vector3(radius));
    BoundingSphere::FromBox(_box, _sphere);
    if (!GetScene() || !IsActiveInHierarchy())
    {
        for (int32 i = Fields.Count() - 1; i >= 0; i--)
            if (Fields[i].Owner == this)
                Fields.RemoveAtKeepOrder(i);
        return;
    }

    FieldEntry value;
    value.Owner = this;
    value.SceneOwner = GetScene();
    value.Layer = GetLayerMask();
    value.Data.Settings = _settings;
    value.Data.Position = GetPosition();
    value.Data.Axis = GetOrientation() * Float3::Forward;
    value.Data.Axis.Normalize();
    for (auto& entry : Fields)
    {
        if (entry.Owner == this)
        {
            entry = value;
            return;
        }
    }
    Fields.Add(value);
}

void ParticleField::RemoveField()
{
    std::lock_guard<std::mutex> guard(FieldsLock);
    for (int32 i = Fields.Count() - 1; i >= 0; i--)
        if (Fields[i].Owner == this)
            Fields.RemoveAtKeepOrder(i);
}

Array<ParticleFieldData> ParticleField::Capture(const Scene* scene, const LayersMask& layers)
{
    Array<ParticleFieldData> result;
    if (!scene || !layers.Mask)
        return result;
    // Simulation jobs receive values rather than pointers to actors that can move or be deleted.
    std::lock_guard<std::mutex> guard(FieldsLock);
    for (const auto& entry : Fields)
        if (entry.SceneOwner == scene && (entry.Layer & layers.Mask))
            result.Add(entry.Data);
    return result;
}

namespace
{
    float FieldAttenuation(float distance, float minimum, float maximum, float power, ParticleFieldFalloffProfile profile)
    {
        if (maximum > 0 && distance >= maximum)
            return 0;
        if (distance <= minimum || power == 0)
            return 1;
        if (profile == ParticleFieldFalloffProfile::InversePower)
            return Math::Pow(1.0f + (distance - minimum) / 100.0f, -power);
        if (maximum <= 0)
            return 1;
        return Math::Pow(Math::Saturate(1.0f - (distance - minimum) / Math::Max(maximum - minimum, 0.001f)), power);
    }

    Float3 FieldNoise(const Float3& p, int32 seed, float time)
    {
        // Continuous in space and time; no per-frame random samples or simulation-order dependence.
        const float phase = (float)((uint32)seed % 65521) * .173f;
        return Float3(Math::Sin(p.X * 1.17f + Math::Sin(p.Y * .73f + phase) + time),
                      Math::Sin(p.Y * 1.31f + Math::Sin(p.Z * .91f + phase + 2.1f) + time * .83f),
                      Math::Sin(p.Z * 1.07f + Math::Sin(p.X * .87f + phase + 4.2f) + time * 1.13f));
    }
}

void ParticleFieldData::Evaluate(const Vector3& position, float weight, Float3& acceleration, float& drag, float* quadraticDrag, float time) const
{
    if (!Settings.AffectLocation || !(weight > 0) || !std::isfinite(weight))
        return;
    const Float3 offset = (Float3)(position - Position);
    const float distanceSquared = offset.LengthSquared();
    if (!std::isfinite(distanceSquared))
        return;
    const float z = Float3::Dot(offset, Axis);
    if ((Settings.ZDirection == ParticleFieldZDirection::Positive && z < 0) ||
        (Settings.ZDirection == ParticleFieldZDirection::Negative && z > 0))
        return;
    const Float3 radial = offset - Axis * z;
    const float distance = Settings.Falloff == ParticleFieldFalloff::Sphere ? Math::Sqrt(distanceSquared) : Math::Abs(z);
    const float maximum = Settings.UseMaximumDistance ? Settings.Radius : 0;
    const float minimum = Settings.UseMinimumDistance ? Settings.MinimumDistance : 0;
    float falloff = FieldAttenuation(distance, minimum, maximum, Settings.FalloffPower, Settings.Profile);
    if (Settings.Falloff == ParticleFieldFalloff::Tube)
        falloff *= FieldAttenuation(radial.Length(), Settings.RadialMinimum, Settings.RadialMaximum, Settings.RadialPower, Settings.Profile);
    else if (Settings.Falloff == ParticleFieldFalloff::Cone)
    {
        const float angle = Math::Atan2(radial.Length(), Math::Max(Math::Abs(z), 0.0001f)) * (180.0f / PI);
        falloff *= FieldAttenuation(angle, 0, Settings.ConeAngle, Settings.RadialPower, ParticleFieldFalloffProfile::Smooth);
    }
    if (!(falloff > 0))
        return;
    const float influence = weight * falloff;
    Float3 noise = Float3::Zero;
    if (Settings.NoiseAmount > 0 || Settings.Type == ParticleFieldType::Turbulence)
        noise = FieldNoise(offset / Math::Max(Settings.NoiseSize, .001f), Settings.Seed, time * Settings.NoiseSpeed);
    const float strength = Settings.Strength * influence * (1.0f + Settings.NoiseAmount * noise.X);
    switch (Settings.Type)
    {
    case ParticleFieldType::Force:
    {
        Float3 direction = Settings.Shape == ParticleFieldShape::Line ? radial :
            Settings.Shape == ParticleFieldShape::Plane ? Axis * z : offset;
        const float length = direction.Length();
        if (length > ZeroTolerance)
            acceleration += direction * (strength / length);
        break;
    }
    case ParticleFieldType::Wind:
        acceleration += Axis * strength;
        break;
    case ParticleFieldType::Vortex:
    {
        const Float3 tangent = Float3::Cross(Axis, offset);
        const float length = tangent.Length();
        if (length > ZeroTolerance)
            acceleration += tangent * (strength / length);
        break;
    }
    case ParticleFieldType::Drag:
        drag += Math::Max(strength, 0.0f) * Settings.LinearDrag;
        if (quadraticDrag)
            *quadraticDrag += Math::Max(strength, 0.0f) * Settings.QuadraticDrag;
        break;
    case ParticleFieldType::Turbulence:
        acceleration += noise * strength;
        break;
    }
    drag += Settings.Flow * influence;
}

void ParticleField::OnEnable()
{
    Actor::OnEnable();
    RefreshField();
}

void ParticleField::OnDisable()
{
    RemoveField();
    Actor::OnDisable();
}

void ParticleField::OnDeleteObject()
{
    RemoveField();
    Actor::OnDeleteObject();
}

void ParticleField::OnParentChanged()
{
    RemoveField();
    Actor::OnParentChanged();
    RefreshField();
}

void ParticleField::OnActiveInTreeChanged()
{
    RemoveField();
    Actor::OnActiveInTreeChanged();
    RefreshField();
}

void ParticleField::OnLayerChanged()
{
    Actor::OnLayerChanged();
    RefreshField();
}

void ParticleField::OnTransformChanged()
{
    Actor::OnTransformChanged();
    RefreshField();
}

void ParticleField::Serialize(SerializeStream& stream, const void* otherObj)
{
    Actor::Serialize(stream, otherObj);
    SERIALIZE_GET_OTHER_OBJ(ParticleField);
    SERIALIZE_MEMBER(Settings, _settings);
}

void ParticleField::Deserialize(DeserializeStream& stream, ISerializeModifier* modifier)
{
    Actor::Deserialize(stream, modifier);
    DESERIALIZE_MEMBER(Settings, _settings);
    SetSettings(_settings);
}

#if USE_EDITOR
void ParticleField::OnDebugDrawSelected()
{
    const Color color(0.3f, 0.8f, 1.0f, 1.0f);
    if (_settings.UseMaximumDistance && _settings.Radius > 0)
    {
        if (_settings.Falloff == ParticleFieldFalloff::Sphere)
        {
            DEBUG_DRAW_WIRE_SPHERE(BoundingSphere(GetPosition(), _settings.Radius), color, 0, true);
            if (_settings.UseMinimumDistance && _settings.MinimumDistance > 0)
                DEBUG_DRAW_WIRE_SPHERE(BoundingSphere(GetPosition(), _settings.MinimumDistance), color, 0, true);
        }
        else
        {
            const Vector3 zAxis(GetOrientation() * Float3::Forward);
            const Vector3 xAxis(GetOrientation() * Float3::Right);
            const Vector3 yAxis(GetOrientation() * Float3::Up);
            const float length = _settings.Radius;
            const float radius = _settings.Falloff == ParticleFieldFalloff::Cone ? Math::Tan(_settings.ConeAngle * (PI / 180.0f)) * length : _settings.RadialMaximum;
            for (int32 side = -1; side <= 1; side += 2)
            {
                if ((_settings.ZDirection == ParticleFieldZDirection::Positive && side < 0) ||
                    (_settings.ZDirection == ParticleFieldZDirection::Negative && side > 0))
                    continue;
                const Vector3 center = GetPosition() + zAxis * (length * (float)side);
                for (int32 i = 0; i < 32; i++)
                {
                    const float a = i * (2 * PI / 32), b = (i + 1) * (2 * PI / 32);
                    const Vector3 radial = (xAxis * Math::Cos(a) + yAxis * Math::Sin(a)) * radius;
                    const Vector3 next = (xAxis * Math::Cos(b) + yAxis * Math::Sin(b)) * radius;
                    DEBUG_DRAW_LINE(center + radial, center + next, color, 0, true);
                    if (i % 8 == 0)
                        DEBUG_DRAW_LINE(_settings.Falloff == ParticleFieldFalloff::Cone ? GetPosition() : GetPosition() + radial, center + radial, color, 0, true);
                }
            }
        }
    }
    const Vector3 axis = Vector3(GetOrientation() * Float3::Forward);
    const Vector3 tip = GetPosition() + axis * 100.0f;
    const Vector3 right = Vector3(GetOrientation() * Float3::Right);
    DEBUG_DRAW_LINE(GetPosition(), tip, color, 0, true);
    DEBUG_DRAW_LINE(tip, tip - axis * 20.0f + right * 10.0f, color, 0, true);
    DEBUG_DRAW_LINE(tip, tip - axis * 20.0f - right * 10.0f, color, 0, true);
    Actor::OnDebugDrawSelected();
}
#endif
