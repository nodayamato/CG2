#include "Fullscreen.hlsli"

// -------------------------------------
// Vignette
// -------------------------------------

struct VignetteParameter
{
    // 明るさの範囲
    float scale;

    // 暗くなる強さ
    float power;

    // パディング
    float2 padding;
};

// -------------------------------------
// Resource
// -------------------------------------

// RenderTexture
Texture2D<float4> gTexture : register(t0);

// Sampler
SamplerState gSampler : register(s0);

// Vignetteのパラメータ
ConstantBuffer<VignetteParameter> gVignette : register(b0);

/// <summary>
/// ヴィネットを適用する
/// </summary>
/// <param name="input">頂点情報</param>
/// <returns>出力色</returns>
float4 main(VertexShaderOutput input) : SV_TARGET0
{
    // RenderTextureの色を取得する
    float4 textureColor = gTexture.Sample(gSampler, input.texcoord);

    // 画面の端が0になるように計算する
    float2 correct = input.texcoord * (1.0f - input.texcoord.yx);

    // 中心が明るくなるように計算する
    float vignette = correct.x * correct.y * gVignette.scale;

    // 暗くなる強さを調整する
    vignette = saturate(pow(vignette, gVignette.power));

    // RGBにヴィネットを適用する
    textureColor.rgb *= vignette;

    return textureColor;
}