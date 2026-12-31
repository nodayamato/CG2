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

// フレーム情報
ConstantBuffer<PerFrame> gPerFrame : register(b1);

// =====================================
// パーティクルの更新
// =====================================

[numthreads(1024, 1, 1)]
void main(uint3 DTid : SV_DispatchThreadID)
{
    // パーティクルの番号を取得する
    uint particleIndex = DTid.x;

    // 最大数を超えていたら処理しない
    if (particleIndex >= kMaxParticles)
    {
        return;
    }

    // パーティクルの情報を取得する
    Particle particle = gParticles[particleIndex];

    // 消滅したパーティクルは更新しない
    if (particle.color.a <= 0.0f || particle.lifeTime <= 0.0f)
    {
        return;
    }

    // -------------------------------------
    // 移動
    // -------------------------------------

    // 速度に応じて移動する
    particle.translate += particle.velocity * gPerFrame.deltaTime;

    // -------------------------------------
    // 経過時間
    // -------------------------------------

    // 経過時間を加算する
    particle.currentTime += gPerFrame.deltaTime;

    // -------------------------------------
    // 透明度
    // -------------------------------------

    // 寿命に応じた透明度を計算する
    float alpha = 1.0f - particle.currentTime / particle.lifeTime;

    // 徐々に透明にする
    particle.color.a = 0.2f * saturate(alpha);

    // -------------------------------------
    // 消滅
    // -------------------------------------

    // 寿命が切れたか確認する
    if (particle.color.a <= 0.0f || particle.currentTime >= particle.lifeTime)
    {
        // 完全に透明にする
        particle.color.a = 0.0f;

        // 大きさを0にする
        particle.scale = float3(0.0f, 0.0f, 0.0f);

        // -------------------------------------
        // FreeList
        // -------------------------------------

        // FreeListの末尾番号を取得する
        int freeListIndex;

        // FreeListIndexを増やす
        InterlockedAdd(gFreeListIndex[0], 1, freeListIndex);

        // 新しい登録先を求める
        int nextFreeListIndex = freeListIndex + 1;

        // FreeListの範囲内か確認する
        if (nextFreeListIndex >= 0 && nextFreeListIndex < int(kMaxParticles))
        {
            // 消滅した番号をFreeListに戻す
            gFreeList[nextFreeListIndex] = particleIndex;
        }
        else
        {
            // 増やした番号を元に戻す
            int previousValue;
            InterlockedAdd(gFreeListIndex[0], -1, previousValue);
        }
    }

    // -------------------------------------
    // 保存
    // -------------------------------------

    // 更新した情報を書き込む
    gParticles[particleIndex] = particle;
}