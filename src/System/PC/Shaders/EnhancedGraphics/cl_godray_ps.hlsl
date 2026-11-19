// TMNT2 Cool Lighting - screen-space light shafts: radial blur toward the light (ps_3_0).
// c0.xy = light position in UV, c0.z = shaft length (fraction of the way to the light), c0.w = decay
// c1.x = output weight. 12 taps written out (no loop unrolling in this compiler).
sampler2D sSrc : register(s0);
float4 cParam : register(c0);
float4 cWeight : register(c1);

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float2 d = (cParam.xy - uv) * (cParam.z / 12.0);
    float2 p = uv;
    float w = 1.0;
    float3 acc = tex2D(sSrc, uv).rgb;
    float wsum = 1.0;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    p += d; w *= cParam.w; acc += tex2D(sSrc, p).rgb * w; wsum += w;
    return float4(acc / wsum * cWeight.x, 1.0);
}
