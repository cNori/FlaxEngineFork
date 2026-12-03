// Copyright (c) Wojciech Figat. All rights reserved.
// Full sphere in light-local coordinates: U azimuth, V polar angle.
META_VS(true, FEATURE_LEVEL_ES2)
META_PERMUTATION_1(USE_INSTANCING=0)
VertexOutput VS_LightProfile(uint id : SV_VertexID)
{
    VertexOutput output=(VertexOutput)0;
    float2 uv=float2((id<<1)&2,id&2);
    output.Position=float4(uv*float2(2,-2)+float2(-1,1),0,1);
    output.Geometry.TexCoords01=uv.xyxy;
    output.Geometry.TexCoords23=uv.xyxy;
    return output;
}
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_LightProfile(PixelInput input) : SV_Target
{
    float2 uv=input.Geometry.TexCoords01.xy;
    float theta=uv.y*PI,phi=(uv.x-.5)*(2*PI);
    float3 direction=float3(sin(phi)*sin(theta),cos(theta),cos(phi)*sin(theta));
    input.Geometry.WorldPosition=direction;
    input.Geometry.PrevWorldPosition=direction;
    input.Geometry.WorldNormal=-direction;
    input.Geometry.WorldTangent=float4(cos(phi),0,-sin(phi),1);
    Material m=GetMaterialPS(GetMaterialInput(input));
    float3 radiance=m.Emissive;
    radiance=all(isfinite(radiance))?clamp(radiance,0,65504):0;
    return float4(radiance,1);
}
