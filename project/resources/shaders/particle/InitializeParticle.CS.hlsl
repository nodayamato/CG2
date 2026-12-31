#include "GPUParticle.hlsli"

// =====================================
// Resource
// =====================================

// パーティクル情報
RWStructuredBuffer<Particle> gParticles : register(u0);

// FreeListの末尾番号
RWStructuredBuffer<int> gFreeListIndex : register(u1);

// 使用可能なパーティクル番号
RWStructuredBuffer<uint> gFreeList : register(u2);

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

    // -------------------------------------
    // Particle
    // -------------------------------------

    // 全要素を0で初期化する
    gParticles[particleIndex] = (Particle) 0;

    // -------------------------------------
    // FreeList
    // -------------------------------------

    // 使用可能な番号を登録する
    gFreeList[particleIndex] = particleIndex;

    // -------------------------------------
    // FreeListIndex
    // -------------------------------------

    // 最初のスレッドだけ初期化する
    if (particleIndex == 0)
    {
        // FreeListの末尾番号を設定する
        gFreeListIndex[0] = int(kMaxParticles) - 1;
    }
}