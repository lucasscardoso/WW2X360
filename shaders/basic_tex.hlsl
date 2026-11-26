
float4x4 g_WorldViewProj : register(c0);
float4   g_TintColor     : register(c4);

sampler2D g_DiffuseSampler : register(s0);

struct VS_INPUT {
    float3 Pos : POSITION;
    float2 Tex : TEXCOORD0;
};

struct VS_OUTPUT {
    float4 Pos : POSITION;
    float2 Tex : TEXCOORD0;
};

VS_OUTPUT main_vs(VS_INPUT input) {
    VS_OUTPUT output;
    output.Pos = mul(float4(input.Pos, 1.0f), g_WorldViewProj);
    output.Tex = input.Tex;
    return output;
}

float4 main_ps(VS_OUTPUT input) : COLOR0 {
    float4 texColor = tex2D(g_DiffuseSampler, input.Tex);
    return texColor * g_TintColor;
}