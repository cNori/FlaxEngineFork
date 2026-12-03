// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Scripting/ScriptingType.h"
#include "Engine/Graphics/Enums.h"

/// <summary>Selects particle contributions collected by a renderer stage.</summary>
enum class ParticleDrawTargets : uint8 { Geometry = 1, Lights = 2, Volumes = 4, All = 7 };
DECLARE_ENUM_OPERATORS(ParticleDrawTargets);
class TaskGraphSystem;
struct RenderContextBatch;
struct RenderView;
class ParticleEmitter;
class ParticleSystemInstance;
class ParticleEffect;
class ParticleSystem;
class ParticleBuffer;
class SceneRenderTask;
class Actor;
class Model;
struct DrawCall;
struct Matrix;
struct BoundingBox;

/// <summary>
/// The particles simulation service.
/// </summary>
API_CLASS(Static) class FLAXENGINE_API Particles
{
    DECLARE_SCRIPTING_TYPE_NO_SPAWN(Particles);

    /// <summary>
    /// The system for Particles update.
    /// </summary>
    API_FIELD(ReadOnly) static TaskGraphSystem* System;

    // Data access locker for particles data.
    static ReadWriteLock SystemLocker;

public:
    /// <summary>
    /// Updates the effect during next particles simulation tick.
    /// </summary>
    /// <param name="effect">The effect.</param>
    static void UpdateEffect(ParticleEffect* effect);

    /// <summary>
    /// Called when effect gets removed from gameplay. All references to it should be cleared.
    /// </summary>
    /// <param name="effect">The effect.</param>
    static void OnEffectDestroy(ParticleEffect* effect);

public:
    /// <summary>
    /// Draws the particles.
    /// </summary>
    /// <param name="renderContextBatch">The rendering context.</param>
    /// <param name="effect">The owning actor.</param>
    /// <param name="drawModes">The drawing modes.</param>
    static void DrawParticles(RenderContextBatch& renderContextBatch, ParticleEffect* effect, DrawPass drawModes, ParticleDrawTargets targets = ParticleDrawTargets::All);

    /// <summary>Gets the shape model selected by a Mesh Volume Rendering module.</summary>
    static Model* GetVolumeModel(const DrawCall& draw);
    /// <summary>Gets the non-negative world-space blend radius of a volume module.</summary>
    static float GetVolumeBlendRadius(const DrawCall& draw);
    /// <summary>Gets the transformed SDF bounds of one CPU mesh-volume particle.</summary>
    static bool GetVolumeParticleBounds(ParticleBuffer* buffer, int32 index, Model* model, const Matrix& emitterWorld, BoundingBox& bounds);

#if USE_EDITOR
    /// <summary>
    /// Draws the particles debug shapes.
    /// </summary>
    /// <param name="effect">The owning actor.</param>
    static void DebugDraw(ParticleEffect* effect);
#endif

public:
    /// <summary>
    /// Enables or disables particle buffer pooling.
    /// </summary>
    static bool EnableParticleBufferPooling;

    /// <summary>
    /// The particle buffer recycle timeout (in seconds).
    /// </summary>
    static float ParticleBufferRecycleTimeout;

    /// <summary>
    /// Acquires the free particle buffer for the emitter instance data.
    /// </summary>
    /// <param name="emitter">The emitter.</param>
    /// <returns>The particle buffer.</returns>
    static ParticleBuffer* AcquireParticleBuffer(ParticleEmitter* emitter);

    /// <summary>
    /// Recycles the used particle buffer.
    /// </summary>
    /// <param name="buffer">The particle buffer.</param>
    static void RecycleParticleBuffer(ParticleBuffer* buffer);

    /// <summary>
    /// Called when emitter gets unloaded. Particle buffers using this emitter has to be cleared.
    /// </summary>
    /// <param name="emitter">The emitter.</param>
    static void OnEmitterUnload(ParticleEmitter* emitter);
};
