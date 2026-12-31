#include "GPUParticle.hlsli"

// パーティクルの情報
RWStructuredBuffer<Particle> gParticles : register(u0);

// フレーム情報
ConstantBuffer<PerFrame> gPerFrame : register(b1);

//=====================================
// パーティクルの更新
//=====================================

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

    //-------------------------------------
    // 移動
    //-------------------------------------

    // 速度に応じて移動する
    particle.translate += particle.velocity * gPerFrame.deltaTime;

    //-------------------------------------
    // 経過時間
    //-------------------------------------

    // 経過時間を加算する
    particle.currentTime += gPerFrame.deltaTime;

    //-------------------------------------
    // 透明度
    //-------------------------------------

    // 寿命に応じた透明度を計算する
    float alpha = 1.0f - particle.currentTime / particle.lifeTime;

    // 徐々に透明にする
    particle.color.a = 0.2f * saturate(alpha);

    //-------------------------------------
    // 消滅
    //-------------------------------------

    // 寿命が切れたら消滅させる
    if (particle.currentTime >= particle.lifeTime)
    {
        particle.color.a = 0.0f;
    }

    // 更新した情報を書き込む
    gParticles[particleIndex] = particle;
}