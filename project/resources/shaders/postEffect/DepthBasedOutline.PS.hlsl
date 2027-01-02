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

struct DepthOutlineParameter
{
    row_major float4x4 projectionInverse;
    float strength;
    int showEdge;
    float2 padding;
};

ConstantBuffer<DepthOutlineParameter> gOutline : register(b0);

// -------------------------------------
// Texture
// -------------------------------------

// 元画像
Texture2D<float4> gTexture : register(t0);

// 深度テクスチャ
Texture2D<float> gDepthTexture : register(t1);

// 線形補間用Sampler
SamplerState gSamplerLinear : register(s0);

// PointSampling用Sampler
SamplerState gSamplerPoint : register(s1);

/// <summary>
/// NDCのDepthをView空間のZ座標に変換する
/// </summary>
/// <param name="ndcDepth">NDCのDepth</param>
/// <returns>View空間のZ座標</returns>
float GetViewZ(float ndcDepth)
{

    // NDCからView空間に戻す
    float4 viewSpace = mul(float4(0.0f, 0.0f, ndcDepth, 1.0f), gOutline.projectionInverse);

    // 同次座標から通常の座標に変換する
    return viewSpace.z * rcp(viewSpace.w);
}

/// <summary>
/// 深度ベースのOutlineを描画する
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

    // 深度テクスチャのサイズを取得する
    gDepthTexture.GetDimensions(width, height);

    // 1ピクセル分のUV座標を計算する
    float2 uvStepSize = float2(rcp(float(width)), rcp(float(height)));

    // -------------------------------------
    // エッジ検出
    // -------------------------------------

    // 横方向と縦方向の差分
    float2 difference = float2(0.0f, 0.0f);

    // 周囲のDepthを取得する
    for (int y = 0; y < 3; ++y)
    {
        for (int x = 0; x < 3; ++x)
        {

            // 中心からの距離を計算する
            float2 offset = float2(x - 1, y - 1);

            // サンプリングするUV座標を計算する
            float2 texcoord = input.texcoord + offset * uvStepSize;

            // Depthを取得する
            float ndcDepth = gDepthTexture.SampleLevel(gSamplerPoint, texcoord, 0.0f);

            // DepthをView空間に戻す
            float viewZ = GetViewZ(ndcDepth);

            // 横方向の差分を計算する
            difference.x += viewZ * kPrewittHorizontalKernel[y][x];

            // 縦方向の差分を計算する
            difference.y += viewZ * kPrewittVerticalKernel[y][x];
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
    float4 originalColor = gTexture.SampleLevel(gSamplerLinear, input.texcoord, 0.0f);

    // エッジ部分を黒くする
    float3 outputColor = (1.0f - weight) * originalColor.rgb;

    return float4(outputColor, 1.0f);
}