// =====================================
// Skyboxの定数バッファ
// =====================================
struct SkyboxConstants
{

    // ワールドビュー射影行列
    row_major float4x4 WVP;

    // 背景色に掛ける色
    float4 color;
};

ConstantBuffer<SkyboxConstants> gSkybox : register(b0);

// =====================================
// 頂点シェーダー出力
// =====================================
struct VertexShaderOutput
{

    // 描画座標
    float4 position : SV_POSITION;

    // Cubemapを参照する方向
    float3 texcoord : TEXCOORD0;
};