# Volume profiles

PostFxVolume contributes only an assigned VolumeProfile. With no profile it contributes no effects. The actor inspector and profile asset editor share an Add/Remove Override component inspector. Editing a shared profile affects all volumes using it.

Graphics Settings references one Default Volume Profile. It is blended first, followed by scene profiles sorted by priority and weighted by bounds, layer, blend radius and blend weight. With no profiles, optional image effects are disabled.

GI settings, reflection fallback mode and anti-aliasing mode/quality are global Graphics Settings. They are not volume overrides. Old GI and AA profile entries are ignored and excluded from Add Override. The world GI and AA graph stages still execute at their graph positions.

SSR is an independent screen-space producer and can remain active with GI disabled. Volume SSR settings configure its image-space tracing; selecting DDGI as the global reflection fallback requires the global GI cache to be active. ReflectionsStage captures environment probes only when EnvironmentProbes is selected.

The per-view VolumeStack owns resolved runtime component clones. Shared profile instances hold authoring data, not view history. Custom image components run before/after image processing or as a final overlay; world rendering remains in world stages.
