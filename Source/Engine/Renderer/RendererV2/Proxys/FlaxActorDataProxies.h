// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
class Camera;
class StaticModel;
class SceneRenderTask;
class IRenderPipelineDataProxy;
IRenderPipelineDataProxy* CreateRenderPipelineCameraProxy(Camera* actor);
IRenderPipelineDataProxy* CreateRenderPipelineMeshProxy(StaticModel* actor);
IRenderPipelineDataProxy* CreateRenderPipelineViewProxy(SceneRenderTask* task);

class DirectionalLight;
IRenderPipelineDataProxy* CreateRenderPipelineLightProxy(DirectionalLight* actor);

class PointLight;
IRenderPipelineDataProxy* CreateRenderPipelineLightProxy(PointLight* actor);

class SpotLight;
IRenderPipelineDataProxy* CreateRenderPipelineLightProxy(SpotLight* actor);

class SkyLight;
IRenderPipelineDataProxy* CreateRenderPipelineLightProxy(SkyLight* actor);

class EnvironmentProbe;
IRenderPipelineDataProxy* CreateRenderPipelineReflectionProbeProxy(EnvironmentProbe* actor);

class PostFxVolume;
class ExponentialHeightFog;
IRenderPipelineDataProxy* CreateRenderPipelineSettingsProxy(PostFxVolume* actor);
IRenderPipelineDataProxy* CreateRenderPipelineFogProxy(ExponentialHeightFog* actor);

class Terrain;
class ParticleEffect;
IRenderPipelineDataProxy* CreateRenderPipelineTerrainProxy(Terrain* actor);
IRenderPipelineDataProxy* CreateRenderPipelineParticleEffectProxy(ParticleEffect* actor);

class Sky;
class Skybox;
IRenderPipelineDataProxy* CreateRenderPipelineSkyProxy(Sky* actor);
IRenderPipelineDataProxy* CreateRenderPipelineSkyProxy(Skybox* actor);

class AnimatedModel;
IRenderPipelineDataProxy* CreateRenderPipelineAnimatedModelProxy(AnimatedModel* actor);

class SplineModel;
IRenderPipelineDataProxy* CreateRenderPipelineSplineModelProxy(SplineModel* actor);

class Foliage;
IRenderPipelineDataProxy* CreateRenderPipelineFoliageProxy(Foliage* actor);

class SpriteRender;
IRenderPipelineDataProxy* CreateRenderPipelineSpriteRenderProxy(SpriteRender* actor);

class TextRender;
IRenderPipelineDataProxy* CreateRenderPipelineTextRenderProxy(TextRender* actor);

class Cloth;
IRenderPipelineDataProxy* CreateRenderPipelineClothProxy(Cloth* actor);

class Decal;
IRenderPipelineDataProxy* CreateRenderPipelineDecalProxy(Decal* actor);
