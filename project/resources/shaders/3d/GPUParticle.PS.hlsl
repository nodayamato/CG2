#include "GPUParticle.hlsli"

// =====================================
// PixelShader
// =====================================

float4 main(VertexShaderOutput input) : SV_TARGET0
{
    // UV座標の中心を原点にする
    float2 uv = input.texcoord - float2(0.5f, 0.5f);

    // 中心からの距離を求める
    float distance = length(uv);

    // 円の外側を描画しない
    if (distance > 0.5f)
    {
        discard;
    }

    // 透明なパーティクルを描画しない
    if (input.color.a <= 0.0f)
    {
        discard;
    }

    // パーティクルの色を返す
    return input.color;
}