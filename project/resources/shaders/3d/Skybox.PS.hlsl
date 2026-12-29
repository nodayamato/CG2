#include "Skybox.hlsli"

// CubemapとSampler
TextureCube<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

/// <summary>
/// Cubemapから背景色を取得する
/// </summary>
/// <param name="input">入力頂点</param>
/// <returns>描画する色</returns>
float4 main(VertexShaderOutput input) : SV_TARGET0
{

    // 方向からCubemapの色を取得する
    float4 textureColor = gTexture.Sample(gSampler, input.texcoord);

    // 背景色を返す
    return textureColor * gSkybox.color;
}