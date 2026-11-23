// TMNT2 Enhanced Graphics - stylized water overlay vertex shader (vs_3_0).
// c0..c3 = columns of (View * Projection), c4.x = vertical lift in world units.
// v1.1.4: c5/c6 and c7/c8 = live UV animation of flow layers 1 and 2 (rows for u' and v'),
// c9.xy = whole-number wave tiling per texture tile of each layer.
float4 cVP0    : register(c0);
float4 cVP1    : register(c1);
float4 cVP2    : register(c2);
float4 cVP3    : register(c3);
float4 cParam  : register(c4);
float4 cAnim0U : register(c5);
float4 cAnim0V : register(c6);
float4 cAnim1U : register(c7);
float4 cAnim1V : register(c8);
float4 cTile   : register(c9);

// att = shore, depth proxy, the stage texture's u, v ; layer = 0 none, 1 or 2 flow layer
struct VSIn  { float3 pos : POSITION; float4 att : TEXCOORD0; float layer : TEXCOORD1; };
struct VSOut { float4 pos : POSITION; float3 wpos : TEXCOORD0; float4 att : TEXCOORD1; float4 flow : TEXCOORD2; float2 sel : TEXCOORD3; };

VSOut main(VSIn i)
{
    VSOut o;
    float4 p = float4(i.pos.x, i.pos.y + cParam.x, i.pos.z, 1.0);
    o.pos  = float4(dot(p, cVP0), dot(p, cVP1), dot(p, cVP2), dot(p, cVP3));
    o.wpos = p.xyz;
    o.att  = float4(i.att.x, i.att.y, 0.0, 0.0);

    float s0 = saturate(1.0 - abs(i.layer - 1.0));
    float s1 = saturate(1.0 - abs(i.layer - 2.0));
    float3 uv1 = float3(i.att.z, i.att.w, 1.0);
    float2 l0 = float2(dot(uv1, cAnim0U.xyz), dot(uv1, cAnim0V.xyz));
    float2 l1 = float2(dot(uv1, cAnim1U.xyz), dot(uv1, cAnim1V.xyz));
    // flow.xy = the texture coordinate the game samples right now, z = wave tiling, w = on a flowing layer
    o.flow = float4(l0 * s0 + l1 * s1, cTile.x * s0 + cTile.y * s1, saturate(s0 + s1));
    o.sel  = float2(s0, s1);
    return o;
}
