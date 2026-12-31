// =====================================
// VertexShader出力
// =====================================

struct VertexShaderOutput
{
    // 頂点座標
    float4 position : SV_POSITION;

    // UV座標
    float2 texcoord : TEXCOORD0;
};