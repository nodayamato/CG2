#pragma once

#include <d3d12.h>
#include <wrl.h>

class DirectXCommon;

// =====================================
// ポストエフェクト
// =====================================
class PostEffect {
public:

    /// <summary>
    /// ポストエフェクトを初期化する
    /// </summary>
    /// <param name="dxCommon">DirectX共通処理</param>
    void Initialize(DirectXCommon* dxCommon);

    /// <summary>
    /// 画面全体に描画する
    /// </summary>
    /// <param name="srvHandle">RenderTextureのSRV</param>
    void Draw(D3D12_GPU_DESCRIPTOR_HANDLE srvHandle);

    /// <summary>
    /// ポストエフェクトを解放する
    /// </summary>
    void Finalize();

private:

    /// <summary>
    /// RootSignatureを生成する
    /// </summary>
    void CreateRootSignature();

    /// <summary>
    /// PipelineStateを生成する
    /// </summary>
    void CreatePipelineState();

private:

    // -------------------------------------
    // 外部クラス
    // -------------------------------------

    DirectXCommon* dxCommon_ = nullptr;

    // -------------------------------------
    // Pipeline
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState_;
};