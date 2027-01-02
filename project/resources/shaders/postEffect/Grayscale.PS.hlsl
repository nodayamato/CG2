#include "Fullscreen.hlsli"

// -------------------------------------
// Resource
// -------------------------------------

// RenderTexture
Texture2D<float4> gTexture : register(t0);

// Sampler
SamplerState gSampler : register(s0);

/// <summary>
/// グレースケールを適用する
/// </summary>
/// <param name="input">頂点情報</param>
/// <returns>出力色</returns>
float4 main(VertexShaderOutput input) : SV_TARGET0
{
    // RenderTextureの色を取得する
    float4 textureColor = gTexture.Sample(gSampler, input.texcoord);

    // RGBから輝度を計算する
    float value = dot(textureColor.rgb, float3(0.2125f, 0.7154f, 0.0721f));

    // RGBを同じ値にする
    textureColor.rgb = float3(value, value, value);

    // グレースケールの色を出力する
    return textureColor;
}