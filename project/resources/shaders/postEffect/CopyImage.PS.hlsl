#include "CopyImage.hlsli"

// =====================================
// Resource
// =====================================

// RenderTexture
Texture2D<float4> gTexture : register(t0);

// Sampler
SamplerState gSampler : register(s0);

// =====================================
// PixelShader
// =====================================

float4 main(VertexShaderOutput input) : SV_TARGET0
{
    // RenderTextureの色を取得する
    float4 textureColor = gTexture.Sample(gSampler, input.texcoord);

    // 色をそのまま出力する
    return textureColor;
}