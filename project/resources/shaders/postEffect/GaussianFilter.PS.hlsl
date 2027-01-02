#include "Fullscreen.hlsli"

// -------------------------------------
// 定数
// -------------------------------------

// 円周率
static const float PI = 3.14159265f;

// Kernelのサイズ
static const int kKernelSize = 3;

// Kernelの中心
static const int kKernelCenter = 1;

// -------------------------------------
// ConstantBuffer
// -------------------------------------

struct GaussianFilterParameter
{
    float sigma;
    float3 padding;
};

// ガウシアンフィルターの設定
ConstantBuffer<GaussianFilterParameter> gGaussianFilter : register(b0);

// -------------------------------------
// Texture
// -------------------------------------

Texture2D<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

/// <summary>
/// ガウス関数を計算する
/// </summary>
/// <param name="x">X方向の距離</param>
/// <param name="y">Y方向の距離</param>
/// <param name="sigma">標準偏差</param>
/// <returns>ピクセルの重み</returns>
float gauss(float x, float y, float sigma)
{

    // 指数部分を計算する
    float exponent = -(x * x + y * y) * rcp(2.0f * sigma * sigma);

    // 分母を計算する
    float denominator = 2.0f * PI * sigma * sigma;

    // ガウス関数の結果を返す
    return exp(exponent) * rcp(denominator);
}

/// <summary>
/// ガウシアンフィルターを適用する
/// </summary>
/// <param name="input">頂点シェーダーからの入力</param>
/// <returns>ぼかした色</returns>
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
    // Kernel
    // -------------------------------------

    // 標準偏差の範囲を制限する
    float sigma = clamp(gGaussianFilter.sigma, 0.1f, 5.0f);

    // 重みの合計
    float weight = 0.0f;

    // 3×3のKernel
    float kernel[kKernelSize][kKernelSize];

    // Kernelの重みを計算する
    for (int y = 0; y < kKernelSize; ++y)
    {
        for (int x = 0; x < kKernelSize; ++x)
        {

            // 中心からの距離を計算する
            float offsetX = float(x - kKernelCenter);
            float offsetY = float(y - kKernelCenter);

            // ガウス関数で重みを求める
            kernel[y][x] = gauss(offsetX, offsetY, sigma);

            // 重みを合計する
            weight += kernel[y][x];
        }
    }

    // -------------------------------------
    // GaussianFilter
    // -------------------------------------

    // 出力色を初期化する
    float4 outputColor = float4(0.0f, 0.0f, 0.0f, 1.0f);

    // 周囲のピクセルを取得する
    for (int y = 0; y < kKernelSize; ++y)
    {
        for (int x = 0; x < kKernelSize; ++x)
        {

            // 中心からの距離を計算する
            float2 offset = float2(x - kKernelCenter, y - kKernelCenter);

            // サンプリングするUV座標を計算する
            float2 texcoord = input.texcoord + offset * uvStepSize;

            // ピクセルの色を取得する
            float3 fetchColor = gTexture.SampleLevel(gSampler, texcoord, 0.0f).rgb;

            // 重みを掛けた色を加算する
            outputColor.rgb += fetchColor * kernel[y][x];
        }
    }

    // 重みの合計が1になるように正規化する
    outputColor.rgb *= rcp(weight);

    return outputColor;
}