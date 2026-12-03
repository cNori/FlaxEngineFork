// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
class ParticleBuffer;
/// <summary>Borrowed particle stream for evaluation of a generic Volume material.</summary>
struct MaterialVolumeParticleData
{
    ParticleBuffer* Buffer = nullptr;
};
