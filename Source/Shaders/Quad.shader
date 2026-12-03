// Copyright (c) Wojciech Figat. All rights reserved.

#include "./Flax/Common.hlsl"

// Interpolants passed from the vertex shader to the PostFx material pixel shader
struct MaterialVertexOutput
{
	float4 Position      : SV_Position;
	float3 WorldPosition : TEXCOORD0;
	float2 TexCoord      : TEXCOORD1;
};

META_CB_BEGIN(0, Data)
float4 Color;
META_CB_END

META_CB_BEGIN(2, CompositePosition)
float4 CompositeRect;
META_CB_END

META_CB_BEGIN(3, WireframeData)
float4 ColorNear;
float4 ColorFar;
META_CB_END

// Vertex Shader for screen space quad rendering
META_VS(true, FEATURE_LEVEL_ES2)
Quad_VS2PS VS(float2 Position : POSITION0, float2 TexCoord : TEXCOORD0)
{
	Quad_VS2PS output;
	output.Position = float4(Position, DEPTH_RANGE_MIN, 1);
	output.TexCoord = TexCoord;
	return output;
}

// Vertex Shader function for postFx materials rendering
META_VS(true, FEATURE_LEVEL_ES2)
MaterialVertexOutput VS_PostFx(float2 Position : POSITION0, float2 TexCoord : TEXCOORD0)
{
	MaterialVertexOutput output;
	output.Position = float4(Position, DEPTH_RANGE_MIN, 1);
	output.WorldPosition = output.Position.xyz;
	output.TexCoord = TexCoord;
	return output;
}

#ifdef _PS_CopyLinear

Texture2D Source : register(t0);

// Pixel Shader for screen space quad rendering for image copy (linear sampling)
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_CopyLinear(Quad_VS2PS input) : SV_Target
{
	return Source.SampleLevel(SamplerLinearClamp, input.TexCoord, 0);
}

#endif

#ifdef _PS_CopyDither

#include "./Flax/PostFX/GammaCorrectionCommon.hlsl"

Texture2D Source : register(t0);

// Only used at the final UNorm conversion, after all HDR rendering and anti-aliasing.
// Color.x is one output code value; Color.y selects an sRGB render-target view.
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_CopyDither(Quad_VS2PS input) : SV_Target
{
    float4 value = Source.SampleLevel(SamplerLinearClamp, input.TexCoord, 0);
    float3 encoded = Color.y > 0.5f ? LinearToSrgb(max(value.rgb, 0)) : value.rgb;
    // Static screen-space noise avoids temporal shimmer and preserves RGB hue.
    float noise = frac(52.9829189f * frac(dot(floor(input.Position.xy), float2(0.06711056f, 0.00583715f)))) - 0.5f;
    // Resolve the quantization here so hardware UNorm/sRGB rounding cannot bias the noise.
    float3 quantized = floor(saturate(encoded) / Color.x + noise + 0.5f) * Color.x;
    encoded = select(encoded >= 1, 1, quantized);
    if (Color.y > 0.5f)
        encoded = select(encoded <= 0.04045f, encoded / 12.92f, pow((encoded + 0.055f) / 1.055f, 2.4f));
    return float4(encoded, value.a);
}

#endif

#ifdef _PS_DepthPreview

Texture2D Source : register(t0);

// Display hardware depth as opaque grayscale. Boost contrast so reversed-Z values
// remain visible at scene distances instead of quantizing to black in an LDR output.
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_DepthPreview(Quad_VS2PS input) : SV_Target
{
    float depth = SAMPLE_RT_DEPTH(Source, input.TexCoord);
#if !REVERSE_Z
    depth = 1.0 - depth;
#endif
    float proximity = pow(saturate(depth), 0.125);
    return float4(proximity.xxx, 1);
}

#endif

// Pixel Shader for clearing a render target with a solid color
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_Clear(Quad_VS2PS input) : SV_Target
{
	return Color;
}

// Pixel Shader for clearing depth buffer
META_PS(true, FEATURE_LEVEL_ES2)
float PS_DepthClear(Quad_VS2PS input) : SV_Depth
{
	return Color.r;
}

#ifdef _PS_DepthCopy

Texture2D Source : register(t0);

// Pixel Shader for copying depth buffer
META_PS(true, FEATURE_LEVEL_ES2)
float PS_DepthCopy(Quad_VS2PS input) : SV_Depth
{
    return SAMPLE_RT_DEPTH(Source, input.TexCoord * Color.xy + Color.zw);
}

#endif

float4 yuv2rgb(int y, int u, int v)
{
    u -= 128;
    v -= 128;
    float r = y + 1.402 * v;
    float g = y - 0.34414 * u - 0.71414 * v;
    float b = y + 1.772 * u;
    return float4(r, g, b, 256.0f) / 256.0f;
}

#ifdef _PS_DecodeYUY2

// Raw memory with texture of format YUY2 and size passed in Color.xy
Buffer<uint> SourceYUY2 : register(t0);

META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_DecodeYUY2(Quad_VS2PS input) : SV_Target
{
    // Read YUY2 pixel
    uint p = (uint)input.Position.y * (uint)Color.x + (uint)input.Position.x;
    uint data = SourceYUY2[p / 2];

    // Unpack YUY components
    int v = ((data & 0xff000000) >> 24);
    int y1 = (data & 0xff0000) >> 16;
    int u = ((data & 0xff00) >> 8);
    int y0 = data & 0xff;
    int y = p % 2 == 0 ? y0: y1;

    // Convert yuv to rgb
    return yuv2rgb(y, u, v);
}

#endif

#ifdef _PS_DecodeNV12

// Raw memory with texture of format NV12 and size passed in Color.xy
Buffer<uint> SourceNV12 : register(t0);

META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_DecodeNV12(Quad_VS2PS input) : SV_Target
{
    // Read NV12 pixel (Y plane of size w*h, followed by interleaved UV plane is of size w*h/2)
    uint size = (uint)(Color.x * Color.y);
    uint p = (uint)input.Position.y * (uint)Color.x + (uint)input.Position.x;
    uint y = (SourceNV12[p / 4] >> ((p % 4) * 8)) & 0xff;
    p = (uint)(input.Position.y * 0.5f) * (uint)Color.x + (uint)input.Position.x;
    p = (p / 2) * 2;
    uint u = (SourceNV12[size / 4 + p / 4] >> ((p % 4) * 8)) & 0xff;
    p = (uint)(input.Position.y * 0.5f) * (uint)Color.x + (uint)input.Position.x;
    p = (p / 2) * 2 + 1;
    uint v = (SourceNV12[size / 4 + p / 4] >> ((p % 4) * 8)) & 0xff;

    // Convert yuv to rgb
    return yuv2rgb(y, u, v);
}

#endif

#ifdef _PS_Wireframe


// Pixel Shader function for wireframe debug view
META_PS(true, FEATURE_LEVEL_ES2)
META_FLAG(DevelopmentOnly)
float4 PS_Wireframe(float4 SvPosition : SV_Position) : SV_Target0
{
    // Depth-based gradient
    float alpha = saturate(SvPosition.w * UNITS_TO_METERS_SCALE * 0.1f);
#if VULKAN || defined(WGSL)
    alpha = 1 - alpha;
#endif
    return lerp(ColorNear, ColorFar, alpha);
}

#endif

#if defined(_VS_TransformID) || defined(_PS_TransformID)
#include "./Flax/RendererV2/RenderTransforms.hlsl"
META_CB_BEGIN(1, TransformIDDebugData)
row_major float4x4 IDViewProjection;
uint IDTransformBase;
uint IDTransformIndex;
uint IDTransformGeneration;
uint IDPadding;
META_CB_END
struct TransformIDVertexOutput
{
    float4 Position : SV_Position;
    nointerpolation float4 IDColor : COLOR0;
};
#endif
#ifdef _VS_TransformID
StructuredBuffer<RenderTransformData> IDTransforms : register(t0);
META_VS(true, FEATURE_LEVEL_SM5)
META_VS_IN_ELEMENT(POSITION, 0, R32G32B32_FLOAT, 0, 0, PER_VERTEX, 0, true)
TransformIDVertexOutput VS_TransformID(float3 position : POSITION0)
{
    TransformIDVertexOutput output;
    RenderTransformData transform = IDTransforms[IDTransformBase + IDTransformIndex];
    output.Position = mul(mul(float4(position, 1), transform.LocalToWorld), IDViewProjection);
    if (!IsRenderTransformValid(transform, uint2(IDTransformIndex, IDTransformGeneration)))
        output.Position = float4(0, 0, -1, 0);
    uint hash = IDTransformIndex ^ (IDTransformGeneration * 0x9e3779b9u);
    hash ^= hash >> 16; hash *= 0x7feb352du; hash ^= hash >> 15; hash *= 0x846ca68bu; hash ^= hash >> 16;
    output.IDColor = float4(0.2 + 0.8 * float3(hash & 255u, (hash >> 8) & 255u, (hash >> 16) & 255u) / 255.0, 1);
    return output;
}
#endif
#ifdef _PS_TransformID
META_PS(true, FEATURE_LEVEL_SM5)
float4 PS_TransformID(TransformIDVertexOutput input) : SV_Target
{
    return input.IDColor;
}
#endif

#ifdef _PS_TextureComposite
Texture2D CompositeSource : register(t0);
// Color: opacity, depth preview, point sampling, force opaque output.
META_PS(true, FEATURE_LEVEL_ES2)
float4 PS_TextureComposite(Quad_VS2PS input) : SV_Target
{
    float2 uv = (input.TexCoord - CompositeRect.xy) / CompositeRect.zw;
    clip(min(uv, 1.0 - uv));
    float4 value;
    if (Color.y > 0.5)
    {
        float depth = SAMPLE_RT_DEPTH(CompositeSource, uv);
#if !REVERSE_Z
        depth = 1.0 - depth;
#endif
        value = float4(pow(saturate(depth), 0.125).xxx, 1);
    }
    else
        value = Color.z > 0.5 ? CompositeSource.SampleLevel(SamplerPointClamp, uv, 0)
                             : CompositeSource.SampleLevel(SamplerLinearClamp, uv, 0);
    value.a = Color.w > 0.5 ? 1 : saturate(value.a * Color.x);
    return value;
}
#endif

#ifdef _PS_ShadowDepthReduce
Texture2DArray<float> ShadowReduceSource : register(t0);
// Color holds the source tile's inner rectangle in pixels. Conservative reduction keeps the closest blocker.
META_PS(true, FEATURE_LEVEL_SM5)
float PS_ShadowDepthReduce(Quad_VS2PS input) : SV_Depth
{
    float2 p = input.Position.xy - CompositeRect.xy;
    if (all(Color.xy == CompositeRect.zw))
        return ShadowReduceSource.Load(int4(int2(Color.zw + floor(p)), (int)ColorNear.x, 0));
    int2 first = int2(floor(Color.zw + (p - 0.5) / CompositeRect.zw * Color.xy));
    int2 last = int2(ceil(Color.zw + (p + 0.5) / CompositeRect.zw * Color.xy));
    first = max(first, int2(Color.zw));
    last = min(last, int2(ceil(Color.zw + Color.xy)));
    float depth = DEPTH_RANGE_MAX;
    for (int y = first.y; y < last.y; y++)
        for (int x = first.x; x < last.x; x++)
        {
            float sampleDepth = ShadowReduceSource.Load(int4(x, y, (int)ColorNear.x, 0));
#if REVERSE_Z
            depth = max(depth, sampleDepth);
#else
            depth = min(depth, sampleDepth);
#endif
        }
    return depth;
}
#endif

#ifdef _PS_TextureCompositeArray
Texture2DArray CompositeArray : register(t0);
Buffer<uint> CompositeArrayMask : register(t1);
META_PS(true, FEATURE_LEVEL_SM5)
float4 PS_TextureCompositeArray(Quad_VS2PS input) : SV_Target
{
    float2 uv = (input.TexCoord - CompositeRect.xy) / CompositeRect.zw;
    clip(min(uv, 1.0 - uv));
    uint width, height, layers;
    CompositeArray.GetDimensions(width, height, layers);
    float layer = ColorNear.x;
    if (layer < 0)
    {
        float columns = ceil(sqrt((float)layers));
        float rows = ceil(layers / columns);
        float2 tile = uv * float2(columns, rows);
        layer = floor(tile.x) + floor(tile.y) * columns;
        uv = frac(tile);
    }
    if (layer >= layers)
        return ColorNear.y > 0.5 ? float4(1, 0, 0, Color.x) : float4(0, 0, 0, Color.x);
    if (ColorNear.y > 0.5 && CompositeArrayMask[(uint)layer] == 0)
        return float4(1, 0, 0, Color.x);
    float4 value = Color.z > 0.5 ? CompositeArray.SampleLevel(SamplerPointClamp, float3(uv, layer), 0)
                                : CompositeArray.SampleLevel(SamplerLinearClamp, float3(uv, layer), 0);
    if (Color.y > 0.5)
    {
        float depth = value.r;
#if !REVERSE_Z
        depth = 1.0 - depth;
#endif
        value = float4(pow(saturate(depth), 0.125).xxx, 1);
    }
    value.a = Color.w > 0.5 ? 1 : saturate(value.a * Color.x);
    return value;
}
#endif
