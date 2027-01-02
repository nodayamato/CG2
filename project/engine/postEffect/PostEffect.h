#pragma once

#include "engine/base/Math.h"

#include <d3d12.h>
#include <wrl.h>
#include <array>
#include <cstddef>
#include <cstdint>

class DirectXCommon;
class SrvManager;
class TextureManager;
class Camera;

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
        Dissolve,
        Count
    };

    // -------------------------------------
    // エフェクトのパラメータ
    // -------------------------------------

    // Vignette
    struct VignetteParameter {
        float scale = 16.0f;
        float power = 0.8f;
        float padding[2]{};
    };

    // BoxFilter
    struct BoxFilterParameter {
        int32_t k = 1;
        float padding[3]{};
    };

    // GaussianFilter
    struct GaussianFilterParameter {
        float sigma = 2.0f;
        float padding[3]{};
    };

    // LuminanceBasedOutline
    struct LuminanceOutlineParameter {
        float strength = 6.0f;
        int32_t showEdge = 0;
        float padding[2]{};
    };

    // DepthBasedOutline
    struct DepthOutlineParameter {
        Matrix4x4 projectionInverse{};
        float strength = 1.0f;
        int32_t showEdge = 0;
        float padding[2]{};
    };

    // RadialBlur
    struct RadialBlurParameter {
        float center[2] = { 0.5f, 0.5f };
        float blurWidth = 0.01f;
        int32_t numSamples = 10;
    };

    // Dissolve
    struct DissolveParameter {

        // 境界の色
        float edgeColor[3] = { 1.0f, 0.4f, 0.1f };

        // 閾値
        float threshold = 0.0f;

        // 境界の検出範囲
        float edgeRange = 0.03f;

        // サイズ調整
        float padding[3]{};
    };

public:

    /// <summary>
    /// ポストエフェクトを初期化する
    /// </summary>
    /// <param name="dxCommon">DirectX共通処理</param>
    /// <param name="srvManager">SRV管理クラス</param>
    /// <param name="textureManager">テクスチャ管理クラス</param>
    void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager, TextureManager* textureManager);

    /// <summary>
    /// ポストエフェクトを更新する
    /// </summary>
    /// <param name="deltaTime">経過時間</param>
    void Update(float deltaTime = 1.0f / 60.0f);

    /// <summary>
    /// ポストエフェクトを描画する
    /// </summary>
    /// <param name="srvHandle">描画するテクスチャ</param>
    /// <param name="camera">カメラ</param>
    void Draw(D3D12_GPU_DESCRIPTOR_HANDLE srvHandle, Camera* camera = nullptr);

    /// <summary>
    /// 終了処理を行う
    /// </summary>
    void Finalize();

    /// <summary>
    /// エフェクトを変更する
    /// </summary>
    /// <param name="mode">エフェクトの種類</param>
    void SetMode(Mode mode) {
        if (mode >= Mode::CopyImage && mode < Mode::Count) {
            mode_ = mode;
        }
    }

    /// <summary>
    /// 現在のエフェクトを取得する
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
    /// 各エフェクトのResourceを生成する
    /// </summary>
    void CreateResources();

    /// <summary>
    /// パラメータ用Resourceを生成する
    /// </summary>
    /// <typeparam name="T">パラメータの型</typeparam>
    /// <param name="resource">Resource</param>
    /// <param name="data">パラメータ</param>
    /// <param name="name">Resourceの名前</param>
    template<typename T>
    void CreateParameterResource(Microsoft::WRL::ComPtr<ID3D12Resource>& resource, T*& data, const wchar_t* name);

    /// <summary>
    /// パラメータ用Resourceを解放する
    /// </summary>
    /// <typeparam name="T">パラメータの型</typeparam>
    /// <param name="resource">Resource</param>
    /// <param name="data">パラメータ</param>
    template<typename T>
    void ReleaseParameterResource(Microsoft::WRL::ComPtr<ID3D12Resource>& resource, T*& data);

    /// <summary>
    /// 深度テクスチャ用SRVを生成する
    /// </summary>
    /// <param name="srvManager">SRV管理クラス</param>
    void CreateDepthSRV(SrvManager* srvManager);

    /// <summary>
    /// 深度Resourceの状態を変更する
    /// </summary>
    /// <param name="before">変更前の状態</param>
    /// <param name="after">変更後の状態</param>
    void TransitionDepthResource(D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);

    /// <summary>
    /// Dissolve用マスクを読み込む
    /// </summary>
    /// <param name="textureManager">テクスチャ管理クラス</param>
    void LoadDissolveMask(TextureManager* textureManager);

private:

    // -------------------------------------
    // 共通処理
    // -------------------------------------

    // DirectX共通処理
    DirectXCommon* dxCommon_ = nullptr;

    // RootSignature
    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;

    // PipelineState一覧
    std::array<
        Microsoft::WRL::ComPtr<ID3D12PipelineState>,
        static_cast<std::size_t>(Mode::Count)
    > pipelineStates_{};

    // 現在のエフェクト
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

    // 深度テクスチャのSRV番号
    uint32_t depthSrvIndex_ = 0;

    // 深度テクスチャのGPUハンドル
    D3D12_GPU_DESCRIPTOR_HANDLE depthSrvGPUHandle_{};

    // -------------------------------------
    // RadialBlur
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> radialBlurResource_;
    RadialBlurParameter* radialBlurData_ = nullptr;

    // -------------------------------------
    // Dissolve
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> dissolveResource_;
    DissolveParameter* dissolveData_ = nullptr;

    // マスクテクスチャのGPUハンドル
    D3D12_GPU_DESCRIPTOR_HANDLE dissolveMaskGPUHandle_{};

    // 自動再生
    bool isDissolvePlaying_ = false;

    // 消える速度
    float dissolveSpeed_ = 0.25f;
};