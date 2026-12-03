META_VS(true, FEATURE_LEVEL_ES2)
META_PERMUTATION_1(USE_INSTANCING=0)
META_VS_IN_ELEMENT(POSITION, 0, R32G32B32_FLOAT,   0, 0,     PER_VERTEX, 0, true)
META_VS_IN_ELEMENT(TEXCOORD, 0, R16G16_FLOAT,      1, 0,     PER_VERTEX, 0, true)
META_VS_IN_ELEMENT(NORMAL,   0, R10G10B10A2_UNORM, 1, ALIGN, PER_VERTEX, 0, true)
META_VS_IN_ELEMENT(TANGENT,  0, R10G10B10A2_UNORM, 1, ALIGN, PER_VERTEX, 0, true)
META_VS_IN_ELEMENT(TEXCOORD, 1, R16G16_FLOAT,      1, ALIGN, PER_VERTEX, 0, true)
META_VS_IN_ELEMENT(COLOR,    0, R8G8B8A8_UNORM,    2, 0,     PER_VERTEX, 0, USE_VERTEX_COLOR)
META_VS_IN_ELEMENT(ATTRIBUTE,0, R32_UINT,          3, 0,     PER_INSTANCE, 1, USE_INSTANCING)
VertexOutput VS_TextureBake(ModelInput input)
{
    VertexOutput output = VS(input);
    uint channel = (uint)ViewInfo.w;
    float2 uv = channel == 1 ? input.TexCoord1 : channel == 2 ? input.TexCoord2 : channel == 3 ? input.TexCoord3 : input.TexCoord0;
    output.Position = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return output;
}
META_VS(true, FEATURE_LEVEL_ES2)
META_PERMUTATION_1(USE_INSTANCING=0)
VertexOutput VS_TextureBakeFlat(uint id : SV_VertexID)
{
    VertexOutput output = (VertexOutput)0;
    float2 uv = float2((id << 1) & 2, id & 2);
    output.Position = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
    output.Geometry.WorldPosition = float3(uv, 0);
    output.Geometry.PrevWorldPosition = output.Geometry.WorldPosition;
    output.Geometry.TexCoords01 = uv.xyxy;
    output.Geometry.TexCoords23 = uv.xyxy;
    output.Geometry.WorldNormal = float3(0, 0, 1);
    output.Geometry.WorldTangent = float4(1, 0, 0, 1);
    return output;
}
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_TextureBake(PixelInput input) : SV_Target
{
    Material material = GetMaterialPS(GetMaterialInput(input));
    return float4(material.Emissive, material.Opacity);
}
