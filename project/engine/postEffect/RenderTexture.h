#pragma once

#include <d3d12.h>
#include <wrl.h>
#include <cstdint>

class DirectXCommon;
class SrvManager;

// =====================================
// RenderTexture
// =====================================
class RenderTexture {
public:

    /// <summary>
    /// RenderTextureを初期化する
    /// </summary>
    /// <param name="dxCommon">DirectX共通処理</param>
    /// <param name="srvManager">SRV管理クラス</param>
    void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager);

    /// <summary>
    /// RenderTextureへの描画を開始する
    /// </summary>
    void PreDraw();

    /// <summary>
    /// RenderTextureへの描画を終了する
    /// </summary>
    void PostDraw();

    /// <summary>
    /// RenderTextureを解放する
    /// </summary>
    void Finalize();

    /// <summary>
    /// SRVのGPUハンドルを取得する
    /// </summary>
    /// <returns>GPUハンドル</returns>
    D3D12_GPU_DESCRIPTOR_HANDLE GetSRVGPUHandle() const {
        return srvGPUHandle_;
    }

private:

    /// <summary>
    /// RenderTexture用Resourceを生成する
    /// </summary>
    void CreateResource();

    /// <summary>
    /// RTVとSRVを生成する
    /// </summary>
    /// <param name="srvManager">SRV管理クラス</param>
    void CreateViews(SrvManager* srvManager);

    /// <summary>
    /// Resourceの状態を変更する
    /// </summary>
    /// <param name="before">変更前の状態</param>
    /// <param name="after">変更後の状態</param>
    void TransitionResource(D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);

private:

    // -------------------------------------
    // 外部クラス
    // -------------------------------------

    DirectXCommon* dxCommon_ = nullptr;

    // -------------------------------------
    // Resource
    // -------------------------------------

    // RenderTexture用Resource
    Microsoft::WRL::ComPtr<ID3D12Resource> resource_;

    // -------------------------------------
    // Descriptor
    // -------------------------------------

    // RTVハンドル
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle_{};

    // SRVハンドル
    D3D12_GPU_DESCRIPTOR_HANDLE srvGPUHandle_{};

    // SRV番号
    uint32_t srvIndex_ = 0;

    // -------------------------------------
    // 定数
    // -------------------------------------

    // テクスチャのフォーマット
    static constexpr DXGI_FORMAT kFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    // クリア色
    static constexpr float kClearColor[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
};