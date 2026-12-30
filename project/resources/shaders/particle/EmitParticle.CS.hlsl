#include "GPUParticle.hlsli"
#include "RandomGenerator.hlsli"

// =====================================
// Resource
// =====================================

// パーティクル情報
RWStructuredBuffer<Particle> gParticles : register(u0);

// 未使用のParticle番号
RWStructuredBuffer<int> gFreeCounter : register(u1);

// Emitter情報
ConstantBuffer<EmitterSphere> gEmitter : register(b0);

// フレーム情報
ConstantBuffer<PerFrame> gPerFrame : register(b1);

// =====================================
// Particle発生
// =====================================

[numthreads(1, 1, 1)]
void main(uint3 DTid : SV_DispatchThreadID)
{
    // 発生許可がなければ処理しない
    if (gEmitter.emit == 0)
    {
        return;
    }

    // -------------------------------------
    // RandomGenerator
    // -------------------------------------

    RandomGenerator generator;

    // 時間を利用して乱数の種を設定する
    generator.seed = asuint(gPerFrame.time) ^ ((DTid.x + 1u) * 747796405u);

    // 種が0にならないようにする
    if (generator.seed == 0)
    {
        generator.seed = 1;
    }

    // -------------------------------------
    // Particle発生
    // -------------------------------------

    // 発生数を最大数以下に制限する
    uint emitCount = min(gEmitter.count, kMaxParticles);

    for (uint countIndex = 0; countIndex < emitCount; ++countIndex)
    {
        // 未使用のParticle番号
        int particleIndex;

        // Counterを加算して番号を取得する
        InterlockedAdd(gFreeCounter[0], 1, particleIndex);

        // 最大数を超えた場合
        if (particleIndex >= int(kMaxParticles))
        {
            // 取得できなかった分を戻す
            int previousValue;
            InterlockedAdd(gFreeCounter[0], -1, previousValue);

            break;
        }

        // Particleを初期化する
        Particle particle = (Particle) 0;

        // -------------------------------------
        // Scale
        // -------------------------------------

        // ランダムな大きさを求める
        float scale = generator.Generate1d() * 0.2f + 0.1f;

        particle.scale = float3(scale, scale, scale);

        // -------------------------------------
        // Translate
        // -------------------------------------

        // 球の内部にランダムな座標を作る
        float3 randomValue = generator.Generate3d();

        float z = randomValue.x * 2.0f - 1.0f;
        float theta = randomValue.y * 6.2831853f;

        // 中心からの距離を求める
        float radius = gEmitter.radius * pow(randomValue.z, 1.0f / 3.0f);

        // 球面上の方向を求める
        float radial = sqrt(max(0.0f, 1.0f - z * z));

        float3 direction = float3(
            radial * cos(theta),
            radial * sin(theta),
            z
        );

        // Emitterの位置を反映する
        particle.translate = gEmitter.translate + direction * radius;

        // -------------------------------------
        // Velocity
        // -------------------------------------

        // ランダムな移動速度を設定する
        particle.velocity = generator.Generate3d() * 2.0f - 1.0f;

        // -------------------------------------
        // Color
        // -------------------------------------

        // ランダムな色を設定する
        particle.color.rgb = generator.Generate3d() * 0.7f + 0.3f;

        // 光の強さを抑える
        particle.color.a = 0.5f;

        // -------------------------------------
        // LifeTime
        // -------------------------------------

        // 寿命を1秒から3秒にする
        particle.lifeTime = generator.Generate1d() * 2.0f + 1.0f;

        // 経過時間を初期化する
        particle.currentTime = 0.0f;

        // -------------------------------------
        // 保存
        // -------------------------------------

        // GPU上のParticleに書き込む
        gParticles[particleIndex] = particle;
    }
}