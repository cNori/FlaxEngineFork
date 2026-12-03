// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/ISerializable.h"
#include "Engine/Core/Types/LayersMask.h"

/// <summary>Forces supported by particle effector actors.</summary>
API_ENUM() enum class ParticleFieldType
{
    /// <summary>Radial acceleration. Negative strength attracts particles.</summary>
    Force,
    /// <summary>Acceleration along the actor's local positive Z axis.</summary>
    Wind,
    /// <summary>Tangential acceleration around the actor's local positive Z axis.</summary>
    Vortex,
    /// <summary>Exponential velocity damping.</summary>
    Drag,
    /// <summary>A smooth, seeded spatial noise force.</summary>
    Turbulence,
};

/// <summary>Geometry defining the force direction.</summary>
API_ENUM() enum class ParticleFieldShape
{
    /// <summary>Radial from the actor origin.</summary>
    Point,
    /// <summary>Radial from the actor's local Z axis.</summary>
    Line,
    /// <summary>Normal to the actor's local XY plane.</summary>
    Plane,
};
/// <summary>Shape of the field influence region.</summary>
API_ENUM() enum class ParticleFieldFalloff
{
    /// <summary>Distance from the actor origin.</summary>
    Sphere,
    /// <summary>Independent axial and radial distances.</summary>
    Tube,
    /// <summary>Axial distance and angle from the local Z axis.</summary>
    Cone,
};
/// <summary>Which side of the actor's XY plane is affected.</summary>
API_ENUM() enum class ParticleFieldZDirection
{
    /// <summary>Both sides.</summary>
    Both,
    /// <summary>Positive local Z only.</summary>
    Positive,
    /// <summary>Negative local Z only.</summary>
    Negative,
};
/// <summary>Distance attenuation profile.</summary>
API_ENUM() enum class ParticleFieldFalloffProfile
{
    /// <summary>Smoothly falls to zero at the maximum distance.</summary>
    Smooth,
    /// <summary>Inverse distance power after the minimum distance, with a one metre reference distance.</summary>
    InversePower,
};

/// <summary>Particle field configuration. Acceleration is in centimetres per second squared.</summary>
API_STRUCT() struct FLAXENGINE_API ParticleFieldSettings : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(ParticleFieldSettings);
    API_AUTO_SERIALIZATION();
    /// <summary>Type of effector.</summary>
    API_FIELD(Attributes="EditorOrder(0)") ParticleFieldType Type = ParticleFieldType::Force;
    /// <summary>Acceleration for force/wind/vortex, or damping per second for drag. Negative radial strength attracts.</summary>
    API_FIELD() float Strength = 100.0f;
    /// <summary>Point, line or plane used to calculate radial force direction.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Field\"), VisibleIf(nameof(IsForce))") ParticleFieldShape Shape = ParticleFieldShape::Point;
    /// <summary>Disable force and drag influence without disabling the actor.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Field\")") bool AffectLocation = true;
    /// <summary>Additional linear air resistance per second. Strength/Flow determines the steady flow speed.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Field\"), Limit(0)") float Flow = 0.0f;
    /// <summary>Amplitude of smooth seeded strength modulation. Zero disables modulation.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Noise\"), Limit(0)") float NoiseAmount = 0.0f;
    /// <summary>Repeatable spatial noise seed.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Noise\")") int32 Seed = 0;
    /// <summary>Spatial scale of noise in centimetres.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Noise\"), Limit(0.001f)") float NoiseSize = 100.0f;
    /// <summary>Noise animation speed. Zero makes the field static.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Noise\"), Limit(0)") float NoiseSpeed = 1.0f;
    /// <summary>Linear resistance multiplier for Drag fields. Strength supplies the base resistance.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Drag\"), Limit(0), VisibleIf(nameof(IsDrag))") float LinearDrag = 1.0f;
    /// <summary>Speed-squared resistance in seconds per centimetre for Drag fields.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Drag\"), Limit(0), VisibleIf(nameof(IsDrag))") float QuadraticDrag = 0.0f;
    /// <summary>Sphere, tube or cone influence region.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Falloff\")") ParticleFieldFalloff Falloff = ParticleFieldFalloff::Sphere;
    /// <summary>Positive Z, negative Z or both sides of the actor.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Falloff\")") ParticleFieldZDirection ZDirection = ParticleFieldZDirection::Both;
    /// <summary>Smooth bounded attenuation or inverse distance power.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Falloff\")") ParticleFieldFalloffProfile Profile = ParticleFieldFalloffProfile::Smooth;
    /// <summary>Enable a full-strength inner distance.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Falloff\")") bool UseMinimumDistance = false;
    /// <summary>Full strength up to this distance in centimetres.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Falloff\"), Limit(0), VisibleIf(nameof(UseMinimumDistance))") float MinimumDistance = 0.0f;
    /// <summary>Limit axial or spherical influence to Radius. Zero Radius remains unbounded.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Falloff\")") bool UseMaximumDistance = true;
    /// <summary>Full radial strength up to this distance for Tube falloff.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Radial Falloff\"), Limit(0), VisibleIf(nameof(IsTube))") float RadialMinimum = 0.0f;
    /// <summary>Maximum tube radius in centimetres. Zero disables the radial cutoff.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Radial Falloff\"), Limit(0), VisibleIf(nameof(IsTube))") float RadialMaximum = 500.0f;
    /// <summary>Radial or cone attenuation exponent.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Radial Falloff\"), Limit(0), VisibleIf(nameof(HasRadialFalloff))") float RadialPower = 2.0f;
    /// <summary>Cone half angle in degrees.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Radial Falloff\"), Limit(0.1f, 89.9f), VisibleIf(nameof(IsCone))") float ConeAngle = 45.0f;
    /// <summary>World-space influence radius in centimetres. Zero means unbounded.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Falloff\", \"Maximum Distance\"), Limit(0), VisibleIf(nameof(UseMaximumDistance))") float Radius = 500.0f;
    /// <summary>Falloff exponent: influence is (1-distance/radius)^power. Zero gives constant influence inside the radius.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Falloff\", \"Power\"), Limit(0)") float FalloffPower = 2.0f;
};

/// <summary>Per-emitter field influence. Field actor layers select groups of effectors.</summary>
API_STRUCT() struct FLAXENGINE_API ParticleFieldWeights : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(ParticleFieldWeights);
    API_AUTO_SERIALIZATION();
    /// <summary>Layers containing effector actors to accept.</summary>
    API_FIELD() LayersMask Layers;
    /// <summary>Global multiplier. Zero disables all effectors for this emitter.</summary>
    API_FIELD(Attributes="Limit(0)") float All = 1.0f;
    /// <summary>Radial force weight.</summary>
    API_FIELD(Attributes="Limit(0)") float Force = 1.0f;
    /// <summary>Wind weight.</summary>
    API_FIELD(Attributes="Limit(0)") float Wind = 1.0f;
    /// <summary>Vortex weight.</summary>
    API_FIELD(Attributes="Limit(0)") float Vortex = 1.0f;
    /// <summary>Drag weight.</summary>
    API_FIELD(Attributes="Limit(0)") float Drag = 1.0f;
    /// <summary>Turbulence weight.</summary>
    API_FIELD(Attributes="Limit(0)") float Turbulence = 1.0f;
};
