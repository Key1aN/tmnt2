// TMNT2 Cool Lighting - stage mood, light shafts, filmic tone curve with eye adaptation (ps_3_0).
// c0 = exposure, adaptation strength, tone curve strength, light shaft intensity
// c1 = light shaft colour (rgb)
// c2 = mood tint (rgb), mood strength (w)
// c3 = min exposure, max exposure, target luminance, shoulder start
// The game is LDR, so the "filmic" curve keeps mid grey where it is: a soft shoulder above
// c3.w instead of a hard clip, then an S-shaped contrast curve (toe + roll-off).
sampler2D sScene : register(s0);
sampler2D sRays  : register(s1);
sampler2D sLum   : register(s2);
float4 cExp   : register(c0);
float4 cRay   : register(c1);
float4 cMood  : register(c2);
float4 cCurve : register(c3);

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float3 col = tex2D(sScene, uv).rgb;
    col *= lerp(float3(1.0, 1.0, 1.0), cMood.rgb, cMood.w);

    // shafts: squared so only real streaks show, not a haze over every bright surface
    float3 rays = tex2D(sRays, uv).rgb;
    col += rays * rays * 1.6 * cRay.rgb * cExp.w;

    float lum = max(tex2D(sLum, float2(0.5, 0.5)).r, 0.02);
    float e = cExp.x * clamp(pow(cCurve.z / lum, cExp.y), cCurve.x, cCurve.y);
    float3 x = col * e;

    // soft shoulder: values above c3.w roll off toward 1 instead of clipping
    float s0 = cCurve.w;
    float3 t = max(x - s0, 0.0);
    float3 xs = x - t + (1.0 - s0) * (1.0 - exp(-t / (1.0 - s0)));
    xs = saturate(xs);

    // S-curve contrast: mid grey stays, shadows a little deeper, highlights a little brighter
    float3 sc = xs * xs * (3.0 - 2.0 * xs);
    float3 curve = lerp(xs, sc, 0.55);

    float3 outc = lerp(saturate(x), curve, cExp.z);
    return float4(outc, 1.0);
}
