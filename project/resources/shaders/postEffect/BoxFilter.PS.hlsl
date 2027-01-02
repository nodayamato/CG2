#include "Fullscreen.hlsli"

// -------------------------------------
// BoxFilter
// -------------------------------------

struct BoxFilterParameter
{
    // カーネルの半径
    int k;

    // パディング
    float3 padding;
};

// -------------------------------------
// Resource
// -------------------------------------

// RenderTexture
Texture2D<float4> gTexture : register(t0);

// Sampler
SamplerState gSampler : register(s0);

// BoxFilterのパラメータ
ConstantBuffer<BoxFilterParameter> gBoxFilter : register(b0);

/// <summary>
/// ボックスフィルターを適用する
/// </summary>
/// <param name="input">頂点情報</param>
/// <returns>出力色</returns>
float4 main(VertexShaderOutput input) : SV_TARGET0
{
    // -------------------------------------
    // Texture
    // -------------------------------------

    // テクスチャの幅と高さ
    uint width;
    uint height;

    // テクスチャのサイズを取得する
    gTexture.GetDimensions(width, height);

    // 1テクセル分のUV座標を計算する
    float2 uvStepSize = float2(rcp(float(width)), rcp(float(height)));

    // -------------------------------------
    // Kernel
    // -------------------------------------

    // カーネルの半径を取得する
    int k = clamp(gBoxFilter.k, 1, 2);

    // カーネルのサイズを計算する
    int kernelSize = k * 2 + 1;

    // テクセルの取得数を計算する
    int sampleCount = kernelSize * kernelSize;

    // 各テクセルの重みを計算する
    float weight = rcp(float(sampleCount));

    // 出力色を初期化する
    float4 outputColor = float4(0.0f, 0.0f, 0.0f, 1.0f);

    // -------------------------------------
    // BoxFilter
    // -------------------------------------

    for (int y = -k; y <= k; ++y)
    {
        for (int x = -k; x <= k; ++x)
        {
            // 周囲のUV座標を計算する
            float2 texcoord = input.texcoord + float2(x, y) * uvStepSize;

            // テクセルの色を取得する
            float3 fetchColor = gTexture.SampleLevel(gSampler, texcoord, 0.0f).rgb;

            // 重みを掛けて色を加算する
            outputColor.rgb += fetchColor * weight;
        }
    }

    // 平均色を出力する
    return outputColor;
}