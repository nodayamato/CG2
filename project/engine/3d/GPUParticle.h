#pragma once

#include "engine/base/Math.h"

#include <d3d12.h>
#include <wrl.h>
#include <cstdint>

class DirectXCommon;

// =====================================
// GPUパーティクル
// =====================================
class GPUParticle {
public:

    /// <summary>
    /// GPUパーティクルを初期化する
    /// </summary>
    /// <param name="dxCommon">DirectX共通処理</param>
    void Initialize(DirectXCommon* dxCommon);

    /// <summary>
    /// カメラ行列を更新する
    /// </summary>
    /// <param name="viewProjection">ビュー射影行列</param>
    /// <param name="billboardMatrix">ビルボード行列</param>
    void Update(const Matrix4x4& viewProjection, const Matrix4x4& billboardMatrix);

    /// <summary>
    /// GPUパーティクルを描画する
    /// </summary>
    void Draw();

    /// <summary>
    /// GPUパーティクルを解放する
    /// </summary>
    void Finalize();

private:

    /// <summary>
    /// パーティクル用Resourceを生成する
    /// </summary>
    void CreateParticleResource();

    /// <summary>
    /// SRVとUAVを生成する
    /// </summary>
    void CreateViews();

    /// <summary>
    /// RootSignatureを生成する
    /// </summary>
    void CreateRootSignatures();

    /// <summary>
    /// ComputeShader用PSOを生成する
    /// </summary>
    void CreateComputePipeline();

    /// <summary>
    /// 描画用PSOを生成する
    /// </summary>
    void CreateGraphicsPipeline();

    /// <summary>
    /// パーティクル用の頂点を生成する
    /// </summary>
    void CreateVertexResource();

    /// <summary>
    /// カメラ用Resourceを生成する
    /// </summary>
    void CreatePerViewResource();

    /// <summary>
    /// GPUでパーティクルを初期化する
    /// </summary>
    void InitializeParticles();

private:

    // -------------------------------------
    // パーティクル情報
    // -------------------------------------

    struct ParticleCS {
        Vector3 translate;
        Vector3 scale;
        float lifeTime;
        Vector3 velocity;
        float currentTime;
        Vector4 color;
    };

    // カメラごとの情報
    struct PerView {
        Matrix4x4 viewProjection;
        Matrix4x4 billboardMatrix;
    };

    // パーティクル用頂点
    struct ParticleVertex {
        Vector4 position;
        Vector2 texcoord;
    };

    // HLSLとのサイズを確認する
    static_assert(sizeof(ParticleCS) == 60);
    static_assert(sizeof(PerView) == 128);
    static_assert(sizeof(ParticleVertex) == 24);

    // 最大パーティクル数
    static constexpr uint32_t kMaxParticles = 1024;

    // スレッド数
    static constexpr uint32_t kThreadCount = 1024;

    // -------------------------------------
    // 外部クラス
    // -------------------------------------

    DirectXCommon* dxCommon_ = nullptr;

    // -------------------------------------
    // Resource
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> particleResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> perViewResource_;

    PerView* perViewData_ = nullptr;

    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};

    // -------------------------------------
    // Descriptor
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap_;

    D3D12_CPU_DESCRIPTOR_HANDLE particleSRVCPUHandle_{};
    D3D12_GPU_DESCRIPTOR_HANDLE particleSRVGPUHandle_{};

    D3D12_CPU_DESCRIPTOR_HANDLE particleUAVCPUHandle_{};
    D3D12_GPU_DESCRIPTOR_HANDLE particleUAVGPUHandle_{};

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12RootSignature> computeRootSignature_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> computePipelineState_;

    // -------------------------------------
    // GraphicsShader
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12RootSignature> graphicsRootSignature_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> graphicsPipelineState_;
};