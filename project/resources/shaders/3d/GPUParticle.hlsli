#ifndef GPU_PARTICLE_HLSLI
#define GPU_PARTICLE_HLSLI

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