// TMNT2 Enhanced Graphics - stylized water overlay pixel shader (ps_3_0).
// v1.1.2: drawn with modulate-2x blending (dest * 2 * out). 0.5 = leave the game's own water
// pixel unchanged, so the overlay enhances the stage's water texture and lighting instead of
// painting over it: dark corners stay dark, murky water stays murky.
// att.x = shore proximity (1 at the edge of the water mesh), att.y = depth proxy (0 shallow .. 1 deep)
// v1.1.4: the waves follow the stage's own flowing water. On a UV-animated water layer the wave
// noise is laid out in that layer's live texture coordinates (the ones the game samples this
// frame), so it moves exactly as the stage's water texture flows - straight, around a ring,
// outward, whatever the stage animates. Other water keeps a slow drift.
// v1.1.4b: glints and sky reflection are back to the v1.1.2 look (world waves, slow drift).
sampler2D sWave : register(s0);   // rgb = tileable wave normal, a = foam noise
sampler2D sTex0 : register(s1);   // stage water texture, flow layer 0
sampler2D sTex1 : register(s2);   // stage water texture, flow layer 1
float4 cCam     : register(c0);   // camera position, time (s)
float4 cLight   : register(c1);   // direction towards the light, specular power
float4 cShallow : register(c2);   // shallow colour, shallow alpha
float4 cDeep    : register(c3);   // deep colour, deep alpha
float4 cSkyLo   : register(c4);   // horizon colour, reflection amount
float4 cSkyHi   : register(c5);   // zenith colour, specular intensity
float4 cLightC  : register(c6);   // light colour, foam amount
float4 cFog     : register(c7);   // fog colour, fog enable
float4 cWave    : register(c8);   // fog start, fog end, wave uv scale, wave strength
float4 cScroll  : register(c9);   // wave layer 1 offset xy, layer 2 offset xy (wave uv, advected by the flow)
float4 cMisc    : register(c10);  // overall strength, detail layer 0/1, debug: show flow texture 0/1, debug stripes 0/1
float4 cFlow    : register(c11);  // detail layer drift xy (zw unused)

struct PSIn { float3 wpos : TEXCOORD0; float4 att : TEXCOORD1; float4 flow : TEXCOORD2; float2 sel : TEXCOORD3; };

float4 main(PSIn i) : COLOR0
{
    float t = cCam.w;
    float fw = i.flow.w;                                    // 1 on a flowing layer
    float2 uv = lerp(i.wpos.xz * cWave.z, i.flow.xy * i.flow.z, fw);

    float3 toCam = cCam.xyz - i.wpos;
    float dist = length(toCam);
    float3 V = toCam / max(dist, 0.0001);
    float3 LW = float3(0.299, 0.587, 0.114);

    // wave layers; on flowing water they ride the texture, plus a little drift of their own so
    // the surface keeps changing; whole-number tilings stay seamless across texture seams
    float dr = 1.0 - 0.65 * fw;
    float4 n1 = tex2D(sWave, uv - cScroll.xy * dr);
    float4 n2 = tex2D(sWave, uv * (1.73 + 0.27 * fw) - cScroll.zw * dr + 0.37);
    float2 dn = (n1.xy + n2.xy - 1.0) * cWave.w;
    float4 n3 = tex2D(sWave, uv * (4.1 - 0.1 * fw) - cFlow.xy * dr + 0.71);
    dn += (n3.xy * 2.0 - 1.0) * (cWave.w * 0.35 * cMisc.y);

    // the stage texture as mapped (debug view only)
    float3 texA = tex2D(sTex0, i.flow.xy).rgb;
    float3 texB = tex2D(sTex1, i.flow.xy).rgb;

    // v1.1.4b: glints and sky reflection keep the v1.1.2 look - the same wave layers laid on the
    // world with their slow drift (on still water this is the very same normal as below)
    float2 uw = i.wpos.xz * cWave.z;
    float4 w1 = tex2D(sWave, uw - cScroll.xy);
    float4 w2 = tex2D(sWave, uw * 1.73 - cScroll.zw + 0.37);
    float4 w3 = tex2D(sWave, uw * 4.1 - cFlow.xy + 0.71);
    float2 dh = (w1.xy + w2.xy - 1.0) * cWave.w + (w3.xy * 2.0 - 1.0) * (cWave.w * 0.35 * cMisc.y);
    dh *= 1.0 / (1.0 + dist * 0.025);
    float3 NH = normalize(float3(dh.x, 1.0, dh.y));

    // world directions of the texture axes, from the screen-space derivatives
    float2 duvx = ddx(i.flow.xy), duvy = ddy(i.flow.xy);
    float2 dwx = ddx(i.wpos.xz), dwy = ddy(i.wpos.xz);
    float det = duvx.x * duvy.y - duvy.x * duvx.y;
    float inv = det / (det * det + 1e-24);
    float2 Tu = (dwx * duvy.y - dwy * duvx.y) * inv;
    float2 Tv = (dwy * duvx.x - dwx * duvy.x) * inv;
    Tu *= rsqrt(dot(Tu, Tu) + 1e-12);
    Tv *= rsqrt(dot(Tv, Tv) + 1e-12);
    float2 d = dn * (1.0 - fw) + (Tu * dn.x + Tv * dn.y) * fw;
    d *= 1.0 / (1.0 + dist * 0.025);        // calmer far away: no tiling shimmer

    float3 N = normalize(float3(d.x, 1.0, d.y));
    float ndv = saturate(dot(N, V));
    float fres = pow(1.0 - ndv, 4.0);
    float fresT = smoothstep(0.06, 0.45, fres);

    float3 R = reflect(-V, NH);
    float3 sky = lerp(cSkyLo.rgb, cSkyHi.rgb, saturate(R.y * 1.6));
    float sp = pow(saturate(dot(R, cLight.xyz)), cLight.w);
    float spT = smoothstep(0.42, 0.52, sp) * 0.85 + sp * 0.15;

    float shore = saturate(i.att.x);
    float deep  = saturate(i.att.y);

    // gentle hue bias toward the stage's own water colour (hue only, not brightness)
    float3 tint = lerp(cShallow.rgb, cDeep.rgb, deep);
    tint = tint / max(dot(tint, LW), 0.05);
    float3 m = lerp(float3(1.0, 1.0, 1.0), tint, 0.12 + 0.10 * deep);

    // wave shading relative to a flat surface
    m *= 1.0 + (dot(N, cLight.xyz) - cLight.y) * 1.5;

    // sky reflection at grazing angles, as a relative brightening
    float3 skyT = sky / max(dot(sky, LW), 0.05);
    m *= lerp(float3(1.0, 1.0, 1.0), skyT * 1.25, fresT * cSkyLo.w * 0.6);

    // toon glints
    m += cLightC.rgb * (spT * cSkyHi.w * 0.9);

    // shoreline foam (brightens what is there)
    float fn = n1.w * 0.6 + n2.w * 0.4;
    float band = frac(shore * 2.5 - t * 0.25 + fn * 0.35);
    float foamLines = smoothstep(0.80, 0.86, band) * shore * shore;
    float foamEdge = smoothstep(0.80, 0.96, shore + (fn - 0.5) * 0.25);
    float foam = saturate(max(foamLines * 0.8, foamEdge)) * cLightC.w;
    m = lerp(m, float3(1.8, 1.8, 1.8), foam * 0.8);

    // amount: weaker in the shallows, full in open water
    float amt = saturate(lerp(cShallow.w, cDeep.w, deep) * 2.4) * cMisc.x;
    m = lerp(float3(1.0, 1.0, 1.0), m, amt);

    // distance fog: fade toward a slightly darker, fog-tinted neutral
    float f = saturate((cWave.y - dist) / max(cWave.y - cWave.x, 0.001));
    float3 fogN = lerp(float3(1.0, 1.0, 1.0), float3(0.85, 0.85, 0.85) + cFog.rgb * 0.3, cFog.w);
    m = lerp(fogN, m, lerp(1.0, f, cFog.w));

    // debug (TMNT2_WATERFLOW_DEBUG): the flow texture as mapped, drawn opaque by the CPU side
    // (alpha blended in 4-unit stripes when cMisc.w = 1, to line it up against the game's water)
    float split = lerp(1.0, saturate((0.5 - frac(i.wpos.x * 0.125)) * 40.0), cMisc.w);
    return float4(lerp(saturate(m * 0.5), texA * i.sel.x + texB * i.sel.y, cMisc.z), lerp(1.0, split, cMisc.z));
}
