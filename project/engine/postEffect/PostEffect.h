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
        Count
    };

    // -------------------------------------
    // Vignette
    // -------------------------------------

    struct VignetteParameter {

        // 明るさの範囲
        float scale = 16.0f;

        // 暗くなる強さ
        float power = 0.8f;

        // パディング
        float padding[2]{};
    };

    // -------------------------------------
    // BoxFilter
    // -------------------------------------

    struct BoxFilterParameter {

        // カーネルの半径
        int32_t k = 1;

        // パディング
        float padding[3]{};
    };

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

    // -------------------------------------
    // Setter
    // -------------------------------------

    /// <summary>
    /// エフェクトの種類を設定する
    /// </summary>
    /// <param name="mode">エフェクトの種類</param>
    void SetMode(Mode mode) {
        if (mode >= Mode::CopyImage && mode < Mode::Count) {
            mode_ = mode;
        }
    }

    // -------------------------------------
    // Getter
    // -------------------------------------

    /// <summary>
    /// エフェクトの種類を取得する
    /// </summary>
    /// <returns>エフェクトの種類</returns>
    Mode GetMode() const {
        return mode_;
    }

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
    /// Vignette用Resourceを生成する
    /// </summary>
    void CreateVignetteResource();

    /// <summary>
    /// BoxFilter用Resourceを生成する
    /// </summary>
    void CreateBoxFilterResource();

private:

    // -------------------------------------
    // 外部クラス
    // -------------------------------------

    DirectXCommon* dxCommon_ = nullptr;

    // -------------------------------------
    // Pipeline
    // -------------------------------------

    // 共通RootSignature
    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;

    // エフェクトごとのPipelineState
    std::array<
        Microsoft::WRL::ComPtr<ID3D12PipelineState>,
        static_cast<std::size_t>(Mode::Count)
    > pipelineStates_{};

    // -------------------------------------
    // エフェクト
    // -------------------------------------

    // 現在使用しているエフェクト
    Mode mode_ = Mode::CopyImage;

    // -------------------------------------
    // Vignette
    // -------------------------------------

    // 定数バッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> vignetteResource_;

    // 書き込み用データ
    VignetteParameter* vignetteData_ = nullptr;

    // -------------------------------------
    // BoxFilter
    // -------------------------------------

    // 定数バッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> boxFilterResource_;

    // 書き込み用データ
    BoxFilterParameter* boxFilterData_ = nullptr;
};