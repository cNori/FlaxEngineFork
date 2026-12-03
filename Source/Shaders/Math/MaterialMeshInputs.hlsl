// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef __MATERIAL_MESH_INPUTS__
#define __MATERIAL_MESH_INPUTS__
#include "./Flax/Math/BlenderUtility.hlsl"
float3 MaterialSurfaceTangent(float3 tangent, float3 normal)
{
    normal = BU_Normalize(normal);
    tangent -= normal * dot(tangent, normal);
    if (dot(tangent, tangent) < 1e-12)
        tangent = cross(abs(normal.z) < .9 ? float3(0, 0, 1) : float3(0, 1, 0), normal);
    return BU_Normalize(tangent);
}
float3 MaterialRadialTangent(float3 world, float3 normal, float4x4 objectMatrix, float3 geometrySize, int axis)
{
    float3 local = BU_Div(BU_Transform(world, 0, 0, 1, objectMatrix, (float4x4)0), max(abs(geometrySize), 1e-6));
    float3 around = axis == 0 ? float3(1, 0, 0) : axis == 1 ? float3(0, 1, 0) : float3(0, 0, 1);
    float3 tangent = mul(cross(around, local), (float3x3)objectMatrix);
    return MaterialSurfaceTangent(tangent, normal);
}
float3 MaterialUVTangent(float3 world, float3 normal, float3 fallback, float2 uv)
{
    float3 dx = ddx(world), dy = ddy(world);
    float2 tx = ddx(uv), ty = ddy(uv);
    float determinant = tx.x * ty.y - tx.y * ty.x;
    float3 tangent = abs(determinant) > 1e-12 ? (dx * ty.y - dy * tx.y) / determinant : fallback;
    return MaterialSurfaceTangent(tangent, normal);
}
#endif
