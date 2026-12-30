#ifndef GPU_PARTICLE_HLSLI
#define GPU_PARTICLE_HLSLI

// =====================================
// 定数
// =====================================

// 最大パーティクル数
static const uint kMaxParticles = 1024;

// =====================================
// パーティクル情報
// =====================================

struct Particle
{
    float3 translate;
    float3 scale;
    float lifeTime;
    float3 velocity;
    float currentTime;
    float4 color;
};

// =====================================
// カメラ情報
// =====================================

struct PerView
{
    row_major float4x4 viewProjection;
    row_major float4x4 billboardMatrix;
};

// =====================================
// フレーム情報
// =====================================

struct PerFrame
{
    // 開始時からの経過時間
    float time;

    // 1フレームの経過時間
    float deltaTime;

    // アライメント調整
    float2 padding;
};

// =====================================
// Emitter
// =====================================

struct EmitterSphere
{
    // 発生位置
    float3 translate;

    // 発生半径
    float radius;

    // 発生数
    uint count;

    // 発生間隔
    float frequency;

    // 発生間隔調整用時間
    float frequencyTime;

    // 発生許可
    uint emit;
};

// =====================================
// VertexShader入力
// =====================================

struct VertexShaderInput
{
    float4 position : POSITION0;
    float2 texcoord : TEXCOORD0;
};

// =====================================
// VertexShader出力
// =====================================

struct VertexShaderOutput
{
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD0;
    float4 color : COLOR0;
};

#endif