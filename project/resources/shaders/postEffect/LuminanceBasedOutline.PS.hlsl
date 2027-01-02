#include "Fullscreen.hlsli"

// -------------------------------------
// Kernel
// -------------------------------------

// 横方向の差分
static const float kPrewittHorizontalKernel[3][3] =
{
    { -1.0f / 6.0f, 0.0f, 1.0f / 6.0f },
    { -1.0f / 6.0f, 0.0f, 1.0f / 6.0f },
    { -1.0f / 6.0f, 0.0f, 1.0f / 6.0f }
};

// 縦方向の差分
static const float kPrewittVerticalKernel[3][3] =
{
    { -1.0f / 6.0f, -1.0f / 6.0f, -1.0f / 6.0f },
    { 0.0f, 0.0f, 0.0f },
    { 1.0f / 6.0f, 1.0f / 6.0f, 1.0f / 6.0f }
};

// -------------------------------------
// ConstantBuffer
// -------------------------------------

struct LuminanceOutlineParameter
{
    float strength;
    int showEdge;
    float2 padding;
};

ConstantBuffer<LuminanceOutlineParameter> gOutline : register(b0);

// -------------------------------------
// Texture
// -------------------------------------

Texture2D<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

/// <summary>
/// RGBを輝度に変換する
/// </summary>
/// <param name="color">RGBの色</param>
/// <returns>輝度</returns>
float Luminance(float3 color)
{

    // RGBから輝度を計算する
    return dot(color, float3(0.2125f, 0.7154f, 0.0721f));
}

/// <summary>
/// 輝度ベースのOutlineを描画する
/// </summary>
/// <param name="input">頂点シェーダーからの入力</param>
/// <returns>Outlineを適用した色</returns>
float4 main(VertexShaderOutput input) : SV_TARGET0
{

    // -------------------------------------
    // TextureSize
    // -------------------------------------

    uint width;
    uint height;

    // テクスチャのサイズを取得する
    gTexture.GetDimensions(width, height);

    // 1ピクセル分のUV座標を計算する
    float2 uvStepSize = float2(rcp(float(width)), rcp(float(height)));

    // -------------------------------------
    // エッジ検出
    // -------------------------------------

    // 横方向と縦方向の差分
    float2 difference = float2(0.0f, 0.0f);

    // 周囲のピクセルを取得する
    for (int y = 0; y < 3; ++y)
    {
        for (int x = 0; x < 3; ++x)
        {

            // 中心からの距離を計算する
            float2 offset = float2(x - 1, y - 1);

            // サンプリングするUV座標を計算する
            float2 texcoord = input.texcoord + offset * uvStepSize;

            // ピクセルの色を取得する
            float3 fetchColor = gTexture.SampleLevel(gSampler, texcoord, 0.0f).rgb;

            // 色を輝度に変換する
            float luminance = Luminance(fetchColor);

            // 横方向の差分を計算する
            difference.x += luminance * kPrewittHorizontalKernel[y][x];

            // 縦方向の差分を計算する
            difference.y += luminance * kPrewittVerticalKernel[y][x];
        }
    }

    // -------------------------------------
    // Weight
    // -------------------------------------

    // 差分の大きさを計算する
    float weight = length(difference);

    // Outlineの強さを調整する
    weight = saturate(weight * gOutline.strength);

    // -------------------------------------
    // Edge表示
    // -------------------------------------

    // エッジ検出結果だけを表示する
    if (gOutline.showEdge != 0)
    {
        return float4(weight, weight, weight, 1.0f);
    }

    // -------------------------------------
    // 合成
    // -------------------------------------

    // 元画像の色を取得する
    float4 originalColor = gTexture.SampleLevel(gSampler, input.texcoord, 0.0f);

    // エッジ部分を黒くする
    float3 outputColor = (1.0f - weight) * originalColor.rgb;

    return float4(outputColor, 1.0f);
}