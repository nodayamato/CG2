#include "Fullscreen.hlsli"

// -------------------------------------
// Texture
// -------------------------------------

// 描画テクスチャ
Texture2D<float4> gTexture : register(t0);

// マスクテクスチャ
Texture2D<float4> gMaskTexture : register(t1);

// Sampler
SamplerState gSampler : register(s0);

// -------------------------------------
// ConstantBuffer
// -------------------------------------

struct DissolveParameter
{

    // 境界の色
    float3 edgeColor;

    // 閾値
    float threshold;

    // 境界の検出範囲
    float edgeRange;

    // サイズ調整
    float3 padding;
};

ConstantBuffer<DissolveParameter> gDissolve : register(b0);

/// <summary>
/// Dissolveを適用する
/// </summary>
/// <param name="input">頂点Shaderからの情報</param>
/// <returns>描画色</returns>
float4 main(VertexShaderOutput input) : SV_TARGET0
{

    // 描画テクスチャを取得する
    float4 color = gTexture.Sample(gSampler, input.texcoord);

    // 閾値が0の場合は通常描画する
    if (gDissolve.threshold <= 0.0f)
    {
        return color;
    }

    // マスクの明るさを取得する
    float mask = gMaskTexture.Sample(gSampler, input.texcoord).r;

    // -------------------------------------
    // Dissolve
    // -------------------------------------

    // 閾値以下のピクセルを消す
    if (mask <= gDissolve.threshold)
    {
        discard;
    }

    // -------------------------------------
    // Edge
    // -------------------------------------

    // 境界の幅が0より大きい場合
    if (gDissolve.edgeRange > 0.0f)
    {

        // 境界の強さを計算する
        float edge = 1.0f - smoothstep(
            gDissolve.threshold,
            gDissolve.threshold + gDissolve.edgeRange,
            mask
        );

        // 境界の色を加算する
        color.rgb += edge * gDissolve.edgeColor;
    }

    return color;
}