#include "GPUParticle.hlsli"

// =====================================
// パーティクル設定
// =====================================

// 最大パーティクル数
static const uint kMaxParticles = 1024;

// 書き込み用バッファ
RWStructuredBuffer<Particle> gParticles : register(u0);

// =====================================
// 初期化
// =====================================

[numthreads(1024, 1, 1)]
void main(uint3 DTid : SV_DispatchThreadID)
{
    // パーティクル番号を取得する
    uint particleIndex = DTid.x;

    // 最大数を超えたら処理しない
    if (particleIndex >= kMaxParticles)
    {
        return;
    }

    // 全要素を0で初期化する
    gParticles[particleIndex] = (Particle) 0;

    // 確認用の大きさを設定する
    gParticles[particleIndex].scale = float3(0.5f, 0.5f, 0.5f);

    // 確認用の白色を設定する
    gParticles[particleIndex].color = float4(1.0f, 1.0f, 1.0f, 1.0f);
}