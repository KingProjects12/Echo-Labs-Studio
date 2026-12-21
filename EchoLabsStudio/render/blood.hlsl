// BGRA textures use normalized RGBA channels in HLSL. Ink is premultiplied.
Texture2D<float4> paper : register(t0);
Texture2D<float4> ink   : register(t1);
cbuffer Light : register(b0) {
    float2 tip;
    float glow;
    float fade;
    float pixelScale;
    float3 lightTint;
};
float4 vsMain(uint id : SV_VertexID) : SV_POSITION {
    return float4(id == 2 ? 3 : -1, id == 1 ? 3 : -1, 0, 1);
}
float4 psMain(float4 pos : SV_POSITION) : SV_TARGET {
    int3 xy = int3(int2(pos.xy), 0);
    float4 main = ink.Load(xy);
    float3 bg = paper.Load(xy).rgb;
    float r = length(pos.xy / pixelScale - tip) / 227.0;
    float bloom = saturate(1-r);
    float3 color = bg * (1-main.a) + main.rgb;
    color += lightTint * glow * bloom * bloom;
    return float4(saturate(color) * fade,1);
}
