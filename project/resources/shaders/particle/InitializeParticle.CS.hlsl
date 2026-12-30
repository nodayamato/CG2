#include "GPUParticle.hlsli"

// =====================================
// Resource
// =====================================

// パーティクル情報
RWStructuredBuffer<Particle> gParticles : register(u0);

// 未使用のParticle番号
RWStructuredBuffer<int> gFreeCounter : register(u1);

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

    // Counterは0番のスレッドで初期化する
    if (particleIndex == 0)
    {
        gFreeCounter[0] = 0;
    }
}