// Copyright (c) Wojciech Figat. All rights reserved.
META_GS(true, FEATURE_LEVEL_SM5)
[maxvertexcount(3)]
void GS_MaterialWireframe(triangle VertexOutput vertices[3], inout TriangleStream<VertexOutput> stream)
{
    float3 a = vertices[1].Geometry.WorldPosition - vertices[0].Geometry.WorldPosition;
    float3 b = vertices[2].Geometry.WorldPosition - vertices[0].Geometry.WorldPosition;
    float area2 = length(cross(a, b));
    float3 lengths =
        float3(length(vertices[2].Geometry.WorldPosition - vertices[1].Geometry.WorldPosition), length(b), length(a));
    float3 heights = area2 / max(lengths, 1e-10);
    [unroll] for (uint i = 0; i < 3; i++)
    {
        VertexOutput output = vertices[i];
        output.Geometry.TriangleBarycentrics = i == 0 ? float3(1, 0, 0) : i == 1 ? float3(0, 1, 0) : float3(0, 0, 1);
        output.Geometry.TriangleHeights = heights;
        stream.Append(output);
    }
    stream.RestartStrip();
}
