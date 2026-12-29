#include "Skybox.hlsli"

// =====================================
// 頂点シェーダー入力
// =====================================
struct VertexShaderInput
{

    // 箱の頂点座標
    float4 position : POSITION0;
};

/// <summary>
/// Skyboxの頂点を変換する
/// </summary>
/// <param name="input">入力頂点</param>
/// <returns>ピクセルシェーダーに渡す頂点</returns>
VertexShaderOutput main(VertexShaderInput input)
{

    VertexShaderOutput output;

    // 頂点を描画座標に変換する
    float4 position = mul(input.position, gSkybox.WVP);

    // 深度を最遠の1にする
    output.position = position.xyww;

    // 箱の中心からの方向を渡す
    output.texcoord = input.position.xyz;

    return output;
}