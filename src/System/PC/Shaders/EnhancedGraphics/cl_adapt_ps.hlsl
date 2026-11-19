// TMNT2 Cool Lighting - eye adaptation: move the adapted luminance toward the current one (ps_3_0).
// c0.x = blend factor for this frame (0..1)
sampler2D sCur  : register(s0);
sampler2D sPrev : register(s1);
float4 cParam : register(c0);

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float cur  = tex2D(sCur,  float2(0.5, 0.5)).r;
    float prev = tex2D(sPrev, float2(0.5, 0.5)).r;
    float a = lerp(prev, cur, saturate(cParam.x));
    return float4(a, a, a, 1.0);
}
