// TMNT2 Cool Lighting - luminance downsample for eye adaptation (ps_3_0).
// Each output pixel averages a 4x4 grid of bilinear taps spread over its source block.
// c0.xy = output pixel size in source UV (block size), c0.z = 1 on the first pass (RGB -> luma)
// (taps written out: the shader compiler used here cannot unroll loops)
sampler2D sSrc : register(s0);
float4 cParam : register(c0);

float Luma(float3 c)
{
    return lerp(c.r, dot(c, float3(0.299, 0.587, 0.114)), cParam.z);
}

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float2 b = cParam.xy;
    float sum = 0.0;
    sum += Luma(tex2D(sSrc, uv + float2(-0.375, -0.375) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(-0.125, -0.375) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(0.125, -0.375) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(0.375, -0.375) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(-0.375, -0.125) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(-0.125, -0.125) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(0.125, -0.125) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(0.375, -0.125) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(-0.375, 0.125) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(-0.125, 0.125) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(0.125, 0.125) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(0.375, 0.125) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(-0.375, 0.375) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(-0.125, 0.375) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(0.125, 0.375) * b).rgb);
    sum += Luma(tex2D(sSrc, uv + float2(0.375, 0.375) * b).rgb);
    float a = sum * 0.0625;
    return float4(a, a, a, 1.0);
}
