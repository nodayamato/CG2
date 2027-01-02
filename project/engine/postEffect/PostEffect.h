#pragma once

#include "engine/base/Math.h"

#include <d3d12.h>
#include <wrl.h>
#include <array>
#include <cstddef>
#include <cstdint>

class DirectXCommon;
class SrvManager;
class Camera;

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
        LuminanceBasedOutline,
        DepthBasedOutline,
        RadialBlur,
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

    // -------------------------------------
    // LuminanceBasedOutline
    // -------------------------------------

    struct LuminanceOutlineParameter {
        float strength = 6.0f;
        int32_t showEdge = 0;
        float padding[2]{};
    };

    // -------------------------------------
    // DepthBasedOutline
    // -------------------------------------

    struct DepthOutlineParameter {
        Matrix4x4 projectionInverse{};
        float strength = 1.0f;
        int32_t showEdge = 0;
        float padding[2]{};
    };

    // -------------------------------------
    // RadialBlur
    // -------------------------------------

    struct RadialBlurParameter {

        // ぼかしの中心座標
        float center[2] = { 0.5f, 0.5f };

        // ぼかしの幅
        float blurWidth = 0.01f;

        // サンプリング回数
        int32_t numSamples = 10;
    };

public:

    /// <summary>
    /// ポストエフェクトを初期化する
    /// </summary>
    /// <param name="dxCommon">DirectX共通処理</param>
    /// <param name="srvManager">SRV管理クラス</param>
    void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager);

    /// <summary>
    /// ポストエフェクトを更新する
    /// </summary>
    void Update();

    /// <summary>
    /// 画面全体に描画する
    /// </summary>
    /// <param name="srvHandle">RenderTextureのSRV</param>
    /// <param name="camera">使用中のカメラ</param>
    void Draw(D3D12_GPU_DESCRIPTOR_HANDLE srvHandle, Camera* camera = nullptr);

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
    /// 各エフェクトのリソースを生成する
    /// </summary>
    void CreateResources();

    /// <summary>
    /// ConstantBufferを生成する
    /// </summary>
    /// <typeparam name="T">設定データの型</typeparam>
    /// <param name="resource">生成するリソース</param>
    /// <param name="data">書き込み先</param>
    /// <param name="name">リソース名</param>
    template<typename T>
    void CreateParameterResource(Microsoft::WRL::ComPtr<ID3D12Resource>& resource, T*& data, const wchar_t* name);

    /// <summary>
    /// ConstantBufferを解放する
    /// </summary>
    /// <typeparam name="T">設定データの型</typeparam>
    /// <param name="resource">解放するリソース</param>
    /// <param name="data">書き込み先</param>
    template<typename T>
    void ReleaseParameterResource(Microsoft::WRL::ComPtr<ID3D12Resource>& resource, T*& data);

    /// <summary>
    /// 深度テクスチャ用SRVを生成する
    /// </summary>
    /// <param name="srvManager">SRV管理クラス</param>
    void CreateDepthSRV(SrvManager* srvManager);

    /// <summary>
    /// DepthBufferの状態を変更する
    /// </summary>
    /// <param name="before">変更前の状態</param>
    /// <param name="after">変更後の状態</param>
    void TransitionDepthResource(D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);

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

    // -------------------------------------
    // LuminanceBasedOutline
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> luminanceOutlineResource_;
    LuminanceOutlineParameter* luminanceOutlineData_ = nullptr;

    // -------------------------------------
    // DepthBasedOutline
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> depthOutlineResource_;
    DepthOutlineParameter* depthOutlineData_ = nullptr;

    // -------------------------------------
    // RadialBlur
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> radialBlurResource_;
    RadialBlurParameter* radialBlurData_ = nullptr;

    // -------------------------------------
    // Depth SRV
    // -------------------------------------

    uint32_t depthSrvIndex_ = 0;
    D3D12_GPU_DESCRIPTOR_HANDLE depthSrvGPUHandle_{};
};