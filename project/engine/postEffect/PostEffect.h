#pragma once

#include <d3d12.h>
#include <wrl.h>
#include <array>
#include <cstddef>
#include <cstdint>

class DirectXCommon;

// =====================================
// ポストエフェクト
// =====================================

class PostEffect {
public:

    // -------------------------------------
    // エフェクトの種類
    // -------------------------------------

    enum class Mode {
        CopyImage,
        Grayscale,
        Sepia,
        Vignette,
        BoxFilter,
        GaussianFilter,
        Count
    };

    // -------------------------------------
    // Vignette
    // -------------------------------------

    struct VignetteParameter {
        float scale = 16.0f;
        float power = 0.8f;
        float padding[2]{};
    };

    // -------------------------------------
    // BoxFilter
    // -------------------------------------

    struct BoxFilterParameter {
        int32_t k = 1;
        float padding[3]{};
    };

    // -------------------------------------
    // GaussianFilter
    // -------------------------------------

    struct GaussianFilterParameter {
        float sigma = 2.0f;
        float padding[3]{};
    };

public:

    /// <summary>
    /// ポストエフェクトを初期化する
    /// </summary>
    /// <param name="dxCommon">DirectX共通処理</param>
    void Initialize(DirectXCommon* dxCommon);

    /// <summary>
    /// ポストエフェクトを更新する
    /// </summary>
    void Update();

    /// <summary>
    /// 画面全体に描画する
    /// </summary>
    /// <param name="srvHandle">RenderTextureのSRV</param>
    void Draw(D3D12_GPU_DESCRIPTOR_HANDLE srvHandle);

    /// <summary>
    /// ポストエフェクトを解放する
    /// </summary>
    void Finalize();

    /// <summary>
    /// エフェクトの種類を設定する
    /// </summary>
    /// <param name="mode">エフェクトの種類</param>
    void SetMode(Mode mode) {

        // 有効な種類だけ設定する
        if (mode >= Mode::CopyImage && mode < Mode::Count) {
            mode_ = mode;
        }
    }

    /// <summary>
    /// エフェクトの種類を取得する
    /// </summary>
    /// <returns>エフェクトの種類</returns>
    Mode GetMode() const { return mode_; }

private:

    /// <summary>
    /// RootSignatureを生成する
    /// </summary>
    void CreateRootSignature();

    /// <summary>
    /// PipelineStateを生成する
    /// </summary>
    void CreatePipelineStates();

    /// <summary>
    /// Vignette用リソースを生成する
    /// </summary>
    void CreateVignetteResource();

    /// <summary>
    /// BoxFilter用リソースを生成する
    /// </summary>
    void CreateBoxFilterResource();

    /// <summary>
    /// GaussianFilter用リソースを生成する
    /// </summary>
    void CreateGaussianFilterResource();

private:

    // -------------------------------------
    // 外部クラス
    // -------------------------------------

    DirectXCommon* dxCommon_ = nullptr;

    // -------------------------------------
    // Pipeline
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;

    std::array<
        Microsoft::WRL::ComPtr<ID3D12PipelineState>,
        static_cast<std::size_t>(Mode::Count)
    > pipelineStates_{};

    // -------------------------------------
    // エフェクトの種類
    // -------------------------------------

    Mode mode_ = Mode::CopyImage;

    // -------------------------------------
    // Vignette
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> vignetteResource_;
    VignetteParameter* vignetteData_ = nullptr;

    // -------------------------------------
    // BoxFilter
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> boxFilterResource_;
    BoxFilterParameter* boxFilterData_ = nullptr;

    // -------------------------------------
    // GaussianFilter
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> gaussianFilterResource_;
    GaussianFilterParameter* gaussianFilterData_ = nullptr;
};