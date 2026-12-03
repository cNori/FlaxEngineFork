// Copyright (c) Wojciech Figat. All rights reserved.
namespace FlaxEngine
{
    public partial struct ParticleFieldSettings
    {
        [HideInEditor, NoSerialize] public bool IsForce => Type == ParticleFieldType.Force;
        [HideInEditor, NoSerialize] public bool IsDrag => Type == ParticleFieldType.Drag;
        [HideInEditor, NoSerialize] public bool IsTube => Falloff == ParticleFieldFalloff.Tube;
        [HideInEditor, NoSerialize] public bool IsCone => Falloff == ParticleFieldFalloff.Cone;
        [HideInEditor, NoSerialize] public bool HasRadialFalloff => IsTube || IsCone;
    }
}
