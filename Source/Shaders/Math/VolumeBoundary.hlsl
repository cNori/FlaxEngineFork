// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef __VOLUME_BOUNDARY__
#define __VOLUME_BOUNDARY__

// Included only when a graph reads the mesh volume's own signed distance.
// Other materials do not pay for boundary distance conversion or gradients.
#define MATERIAL_VOLUME_BOUNDARY 1

float VolumeBoundaryFade(float signedDistance, float depth)
{
    float inside = max(-signedDistance, 0);
    return depth > 0.00001f ? saturate(inside / depth) : (inside > 0 ? 1.0f : 0.0f);
}

#endif
