#include "CopyImage.hlsli"

// =====================================
// 定数
// =====================================

// 頂点数
static const uint kNumVertex = 3;

// -------------------------------------
// 頂点座標
// -------------------------------------

static const float4 kPositions[kNumVertex] =
{
    { -1.0f, 1.0f, 0.0f, 1.0f },
    { 3.0f, 1.0f, 0.0f, 1.0f },
    { -1.0f, -3.0f, 0.0f, 1.0f }
};

// -------------------------------------
// UV座標
// -------------------------------------

static const float2 kTexcoords[kNumVertex] =
{
    { 0.0f, 0.0f },
    { 2.0f, 0.0f },
    { 0.0f, 2.0f }
};

// =====================================
// VertexShader
// =====================================

VertexShaderOutput main(uint vertexId : SV_VertexID)
{
    VertexShaderOutput output;

    // 頂点座標を取得する
    output.position = kPositions[vertexId];

    // UV座標を取得する
    output.texcoord = kTexcoords[vertexId];

    return output;
}