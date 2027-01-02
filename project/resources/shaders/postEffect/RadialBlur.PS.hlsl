#include "Fullscreen.hlsli"

// -------------------------------------
// ConstantBuffer
// -------------------------------------

struct RadialBlurParameter
{
    float2 center;
    float blurWidth;
    int numSamples;
};

// ラジアルブラーの設定
ConstantBuffer<RadialBlurParameter> gRadialBlur : register(b0);

// -------------------------------------
// Texture
// -------------------------------------

Texture2D<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

/// <summary>
/// ラジアルブラーを適用する
/// </summary>
/// <param name="input">頂点シェーダーからの入力</param>
/// <returns>ぼかした色</returns>
float4 main(VertexShaderOutput input) : SV_TARGET0
{

    // -------------------------------------
    // Parameter
    // -------------------------------------

    // サンプリング回数を制限する
    int numSamples = clamp(gRadialBlur.numSamples, 1, 32);

    // ぼかしの幅を取得する
    float blurWidth = gRadialBlur.blurWidth;

    // -------------------------------------
    // Direction
    // -------------------------------------

    // 中心から現在のUV座標への方向を求める
    float2 direction = input.texcoord - gRadialBlur.center;

    // -------------------------------------
    // RadialBlur
    // -------------------------------------

    // 出力色を初期化する
    float3 outputColor = float3(0.0f, 0.0f, 0.0f);

    // 放射状にピクセルを取得する
    for (int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
    {

        // サンプリングするUV座標を計算する
        float2 texcoord = input.texcoord + direction * blurWidth * float(sampleIndex);

        // ピクセルの色を加算する
        outputColor += gTexture.SampleLevel(gSampler, texcoord, 0.0f).rgb;
    }

    // サンプリングした色を平均化する
    outputColor *= rcp(float(numSamples));

    // 出力色を返す
    return float4(outputColor, 1.0f);
}