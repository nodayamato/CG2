#include "GPUParticle.hlsli"

// =====================================
// PixelShader
// =====================================

float4 main(VertexShaderOutput input) : SV_TARGET0
{
    // UV座標の中心を原点にする
    float2 uv = input.texcoord - float2(0.5f, 0.5f);

    // 中心からの距離を求める
    float distance = length(uv) * 2.0f;

    // 中心から外側に向かって透明にする
    float alpha = saturate(1.0f - distance);

    // 輪郭を滑らかにする
    alpha = pow(alpha, 2.0f);

    // パーティクルの色を取得する
    float4 color = input.color;

    // 透明度を反映する
    color.a *= alpha;

    // 透明な部分を描画しない
    if (color.a <= 0.001f)
    {
        discard;
    }

    return color;
}