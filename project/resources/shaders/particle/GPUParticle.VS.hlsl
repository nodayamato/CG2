#include "GPUParticle.hlsli"

// =====================================
// Resource
// =====================================

// パーティクル情報
StructuredBuffer<Particle> gParticles : register(t0);

// カメラ情報
ConstantBuffer<PerView> gPerView : register(b0);

// =====================================
// VertexShader
// =====================================

VertexShaderOutput main(VertexShaderInput input, uint instanceId : SV_InstanceID)
{
    VertexShaderOutput output;

    // パーティクル情報を取得する
    Particle particle = gParticles[instanceId];

    // ビルボード行列を取得する
    float4x4 worldMatrix = gPerView.billboardMatrix;

    // 大きさを反映する
    worldMatrix[0] *= particle.scale.x;
    worldMatrix[1] *= particle.scale.y;
    worldMatrix[2] *= particle.scale.z;

    // 座標を反映する
    worldMatrix[3].xyz = particle.translate;

    // WVP行列を作成する
    float4x4 wvpMatrix = mul(worldMatrix, gPerView.viewProjection);

    // 頂点座標を変換する
    output.position = mul(input.position, wvpMatrix);

    // UV座標を渡す
    output.texcoord = input.texcoord;

    // 色を渡す
    output.color = particle.color;

    return output;
}