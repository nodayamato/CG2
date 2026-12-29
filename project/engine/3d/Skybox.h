#pragma once

#include "engine/base/Math.h"

#include <d3d12.h>
#include <wrl.h>
#include <cstdint>
#include <string>

class DirectXCommon;
class TextureManager;

// =====================================
// Skybox
// =====================================
class Skybox {
public:

    /// <summary>
    /// Skyboxを初期化する
    /// </summary>
    /// <param name="dxCommon">DirectX共通処理</param>
    /// <param name="textureManager">テクスチャ管理</param>
    /// <param name="filePath">テクスチャのファイルパス</param>
    void Initialize(DirectXCommon* dxCommon, TextureManager* textureManager, const std::string& filePath);

    /// <summary>
    /// Skyboxを更新する
    /// </summary>
    /// <param name="viewMatrix">ビュー行列</param>
    /// <param name="projectionMatrix">射影行列</param>
    void Update(const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix);

    /// <summary>
    /// Skyboxを描画する
    /// </summary>
    void Draw();

    /// <summary>
    /// Skyboxの色を設定する
    /// </summary>
    /// <param name="color">背景色</param>
    void SetColor(const Vector4& color);

    /// <summary>
    /// Cubemapのテクスチャ番号を取得する
    /// </summary>
    /// <returns>テクスチャ番号</returns>
    uint32_t GetTextureIndex() const {
        return textureIndex_;
    }

    /// <summary>
    /// Skyboxを解放する
    /// </summary>
    void Finalize();

private:

    /// <summary>
    /// RootSignatureを生成する
    /// </summary>
    void CreateRootSignature();

    /// <summary>
    /// PSOを生成する
    /// </summary>
    void CreateGraphicsPipeline();

    /// <summary>
    /// 箱の頂点とIndexを生成する
    /// </summary>
    void CreateMesh();

    /// <summary>
    /// 定数バッファを生成する
    /// </summary>
    void CreateConstantBuffer();

private:

    // -------------------------------------
    // 構造体
    // -------------------------------------

    // Skybox用の頂点データ
    struct SkyboxVertex {
        Vector4 position;
    };

    // GPUに渡す定数データ
    struct SkyboxConstants {
        Matrix4x4 WVP;
        Vector4 color;
    };

    // 構造体のサイズ確認
    static_assert(sizeof(SkyboxVertex) == 16);
    static_assert(sizeof(SkyboxConstants) == 80);

    // -------------------------------------
    // 外部クラス
    // -------------------------------------

    DirectXCommon* dxCommon_ = nullptr;
    TextureManager* textureManager_ = nullptr;

    // -------------------------------------
    // 描画設定
    // -------------------------------------

    // RootSignature
    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;

    // PSO
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState_;

    // -------------------------------------
    // GPUリソース
    // -------------------------------------

    // 頂点リソース
    Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;

    // Indexリソース
    Microsoft::WRL::ComPtr<ID3D12Resource> indexResource_;

    // 定数バッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> constantResource_;

    // -------------------------------------
    // BufferView
    // -------------------------------------

    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
    D3D12_INDEX_BUFFER_VIEW indexBufferView_{};

    // -------------------------------------
    // 描画データ
    // -------------------------------------

    // 定数バッファへのポインタ
    SkyboxConstants* constantData_ = nullptr;

    // Index数
    uint32_t indexCount_ = 0;

    // CubemapのSRV番号
    uint32_t textureIndex_ = 0;
};