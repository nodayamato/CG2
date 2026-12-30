#pragma once

#include "engine/base/BlendMode.h"

#include <d3d12.h>
#include <wrl.h>
#include <array>

class DirectXCommon;
class Camera;
class Model;
struct SkinCluster;

// =====================================
// 3Dオブジェクト共通処理
// =====================================
class Object3dCommon {
public:

    // 初期化
    void Initialize(DirectXCommon* dxCommon);

    // 3D描画前の共通設定
    void CommonDraw(
        BlendMode blendMode = kBlendModeNormal
    );

    /// <summary>
    /// Skinning用PSOに切り替える
    /// </summary>
    /// <param name="useSkinning">Skinningを使用するか</param>
    void SetSkinningPipeline(bool useSkinning);

    /// <summary>
    /// ComputeShaderでSkinningを実行する
    /// </summary>
    /// <param name="skinCluster">SkinCluster</param>
    /// <param name="model">モデル</param>
    void DispatchSkinning(const SkinCluster& skinCluster, const Model& model);

    // 終了処理
    void Finalize();

    // DirectXCommon取得
    DirectXCommon* GetDxCommon() const {
        return dxCommon_;
    }

    // 共通Cameraの設定
    void SetDefaultCamera(Camera* camera) {
        defaultCamera_ = camera;
    }

    // 共通Cameraの取得
    Camera* GetDefaultCamera() const {
        return defaultCamera_;
    }

private:

    // RootSignature生成
    void CreateRootSignature();

    // PSO生成
    void CreateGraphicsPipeline();

    /// <summary>
    /// ComputeShader用のRootSignatureとPSOを作成する
    /// </summary>
    void CreateComputePipeline();

private:

    // DirectXCommon（所有しない）
    DirectXCommon* dxCommon_ = nullptr;

    // 共通カメラ（所有しない）
    Camera* defaultCamera_ = nullptr;

    // RootSignature
    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;

    // ブレンドモードごとのPSO
    std::array<
        Microsoft::WRL::ComPtr<ID3D12PipelineState>,
        kCountOfBlendMode
    > graphicsPipelineStates_;

    // Skinning用PSO
    std::array<Microsoft::WRL::ComPtr<ID3D12PipelineState>, kCountOfBlendMode> skinningPipelineStates_{};

    // 現在のブレンドモード
    BlendMode activeBlendMode_ = kBlendModeNormal;

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // ComputeShader用RootSignature
    Microsoft::WRL::ComPtr<ID3D12RootSignature> computeRootSignature_;

    // ComputeShader用PSO
    Microsoft::WRL::ComPtr<ID3D12PipelineState> computePipelineState_;
};