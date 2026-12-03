// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "DDGIRenderer.h"
#include "Engine/Core/Math/BoundingFrustum.h"
#include "Engine/Renderer/RenderList.h"

namespace DDGIDebugProbes
{
    // Destination indices are local to each bounded upload; probe IDs remain global.
    inline void StoreBatch(const Array<int32>& indices, int32 first, int32 count,
                           const DrawCall& templateCall, ShaderObjectData* instances)
    {
        DrawCall call = templateCall;
        for (int32 instance = 0; instance < count; instance++)
        {
            call.PerInstanceRandom = (float)indices[first + instance];
            instances[instance].Store(call);
        }
    }

    // Match the debug material's logical grid indices before texture scrolling.
    // GPU relocation is SNORM XYZ * spacing, so retain the complete relocation
    // cell plus the debug sphere. No GPU readback or previous-frame data needed.
    inline void CollectVisible(const DDGIRenderer::ConstantsData& data, const BoundingFrustum& frustum,
                               float meshRadius, bool disableCulling, Array<int32>& indices)
    {
        indices.Clear();
        const int32 nx = (int32)data.ProbesCounts[0], ny = (int32)data.ProbesCounts[1], nz = (int32)data.ProbesCounts[2];
        if (nx <= 0 || ny <= 0 || nz <= 0) return;
        const int32 count = nx * ny * nz;
        for (uint32 cascade = 0; cascade < data.CascadesCount; cascade++)
        {
            const auto& originSpacing = data.ProbesOriginAndSpacing[cascade];
            const auto& scroll = data.ProbesScrollOffsets[cascade];
            const float spacing = originSpacing.W;
            const Float3 center = Float3(originSpacing) + Float3((float)scroll.X, (float)scroll.Y, (float)scroll.Z) * spacing;
            const Float3 halfGrid = Float3((float)(nx - 1), (float)(ny - 1), (float)(nz - 1)) * (spacing * 0.5f);
            // The material scales vertex offsets by lerp(-2, 10, cascade/4).
            // Include both that displacement and the original sphere geometry.
            const float sphereRadius = meshRadius * (1.0f + Math::Abs(3.0f * cascade - 2.0f));
            const Float3 extent(spacing + sphereRadius + 0.1f);
            if (!disableCulling && !frustum.Intersects(BoundingBox(Vector3(center - halfGrid - extent), Vector3(center + halfGrid + extent))))
                continue;
            const Float3 start = center - halfGrid;
            for (int32 y = 0; y < ny; y++)
                for (int32 z = 0; z < nz; z++)
                    for (int32 x = 0; x < nx; x++)
                    {
                        const Float3 position = start + Float3((float)x, (float)y, (float)z) * spacing;
                        if (disableCulling || frustum.Intersects(BoundingBox(Vector3(position - extent), Vector3(position + extent))))
                            indices.Add((int32)cascade * count + y * nx * nz + z * nx + x);
                    }
        }
    }
}
