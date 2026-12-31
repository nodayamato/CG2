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
    /// GPUパーティクルを更新する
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
    /// UAV用Resourceを生成する
    /// </summary>
    /// <param name="size">バッファサイズ</param>
    /// <returns>生成したResource</returns>
    Microsoft::WRL::ComPtr<ID3D12Resource> CreateUAVResource(uint64_t size);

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
    /// Emitterと時間用Resourceを生成する
    /// </summary>
    void CreateEmitterResources();

    /// <summary>
    /// GPUでパーティクルを初期化する
    /// </summary>
    void InitializeParticles();

    /// <summary>
    /// Emitterの発生間隔を更新する
    /// </summary>
    void UpdateEmitter();

    /// <summary>
    /// GPUでパーティクルを発生させる
    /// </summary>
    void EmitParticles();

    /// <summary>
    /// パーティクルを更新する
    /// </summary>
    void UpdateParticles();

    /// <summary>
    /// Resourceの状態を変更する
    /// </summary>
    /// <param name="resource">変更するResource</param>
    /// <param name="before">変更前の状態</param>
    /// <param name="after">変更後の状態</param>
    void TransitionResource(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);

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

    // フレームごとの情報
    struct PerFrame {
        float time;
        float deltaTime;
        float padding[2];
    };

    // 球状の発生範囲
    struct EmitterSphere {

        // 発生位置
        Vector3 translate;

        // 発生半径
        float radius;

        // 発生数
        uint32_t count;

        // 発生間隔
        float frequency;

        // 発生間隔調整用時間
        float frequencyTime;

        // 発生許可
        uint32_t emit;
    };

    // パーティクル用頂点
    struct ParticleVertex {
        Vector4 position;
        Vector2 texcoord;
    };

    // HLSLとのサイズを確認する
    static_assert(sizeof(ParticleCS) == 60);
    static_assert(sizeof(PerView) == 128);
    static_assert(sizeof(PerFrame) == 16);
    static_assert(sizeof(EmitterSphere) == 32);
    static_assert(sizeof(ParticleVertex) == 24);

    // -------------------------------------
    // 定数
    // -------------------------------------

    // 最大パーティクル数
    static constexpr uint32_t kMaxParticles = 1024;

    // スレッド数
    static constexpr uint32_t kThreadCount = 1024;

    // 1フレームの経過時間
    static constexpr float kDeltaTime = 1.0f / 60.0f;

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
    Microsoft::WRL::ComPtr<ID3D12Resource> emitterResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> perFrameResource_;

    //-------------------------------------
    // FreeList
    //-------------------------------------

    // 次に使用する空き番号を管理する
    Microsoft::WRL::ComPtr<ID3D12Resource> freeListIndexResource_;
    // 使用可能なパーティクル番号を管理する
    Microsoft::WRL::ComPtr<ID3D12Resource> freeListResource_;

    // CPUから書き込むデータ
    PerView* perViewData_ = nullptr;
    PerFrame* perFrameData_ = nullptr;
    EmitterSphere* emitterData_ = nullptr;

    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};

    // -------------------------------------
    // Descriptor
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap_;

    D3D12_CPU_DESCRIPTOR_HANDLE particleSRVCPUHandle_{};
    D3D12_GPU_DESCRIPTOR_HANDLE particleSRVGPUHandle_{};

    D3D12_CPU_DESCRIPTOR_HANDLE particleUAVCPUHandle_{};
    D3D12_GPU_DESCRIPTOR_HANDLE particleUAVGPUHandle_{};

    // FreeListIndex用UAV
    D3D12_CPU_DESCRIPTOR_HANDLE freeListIndexUAVCPUHandle_{};

    // FreeList用UAV
    D3D12_CPU_DESCRIPTOR_HANDLE freeListUAVCPUHandle_{};

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // ComputeShader用RootSignature
    Microsoft::WRL::ComPtr<ID3D12RootSignature> computeRootSignature_;

    // 初期化用PipelineState
    Microsoft::WRL::ComPtr<ID3D12PipelineState> computePipelineState_;

    // 発生用PipelineState
    Microsoft::WRL::ComPtr<ID3D12PipelineState> emitPipelineState_;

    // 更新用PipelineState
    Microsoft::WRL::ComPtr<ID3D12PipelineState> updatePipelineState_;

    // -------------------------------------
    // GraphicsShader
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12RootSignature> graphicsRootSignature_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> graphicsPipelineState_;
};