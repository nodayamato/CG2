#include "engine/3d/Model.h"

#include "engine/base/DirectXCommon.h"
#include "engine/2d/TextureManager.h"

#include <utility>
#include <cassert>
#include <cstring>
#include <limits>

// =====================================
// 初期化
// =====================================
void Model::Initialize(
    DirectXCommon* dxCommon,
    TextureManager* textureManager,
    const std::string& directoryPath,
    const std::string& filename
) {
    assert(dxCommon != nullptr);
    assert(textureManager != nullptr);

    dxCommon_ = dxCommon;
    textureManager_ = textureManager;

    // ---------------------------------
    // モデルファイルを読み込む
    // ---------------------------------
    modelData_ = LoadModelFile(
        directoryPath,
        filename
    );

    assert(!modelData_.vertices.empty());

    assert(
        modelData_.vertices.size() <=
        (std::numeric_limits<uint32_t>::max)()
    );

    vertexCount_ = static_cast<uint32_t>(
        modelData_.vertices.size()
        );

    // 頂点リソース生成
    CreateVertexBuffer();

    // Indexリソース生成
    CreateIndexBuffer();

    // Materialリソース生成
    CreateMaterialResource();

    // -------------------------------------
    // テクスチャ読み込み
    // -------------------------------------
    
    // テクスチャが設定されていない場合
    if (modelData_.material.textureFilePath.empty()) {

        // 白色のテクスチャを使用
        modelData_.material.textureFilePath = "resources/white.png";
    }

    // テクスチャを読み込む
    textureIndex_ = textureManager_->LoadTexture(modelData_.material.textureFilePath);
}

// =====================================
// 生成済みモデルデータから初期化
// =====================================
void Model::InitializeFromData(
    DirectXCommon* dxCommon,
    TextureManager* textureManager,
    ModelData modelData,
    uint32_t textureIndex
) {
    assert(dxCommon != nullptr);
    assert(textureManager != nullptr);
    assert(!modelData.vertices.empty());

    dxCommon_ = dxCommon;
    textureManager_ = textureManager;

    // 生成済みの頂点データを受け取る
    modelData_ = std::move(modelData);

    // 球などの生成モデルはNode変換なし
    modelData_.rootNode.localMatrix =
        MakeIdentity4x4();

    vertexCount_ = static_cast<uint32_t>(
        modelData_.vertices.size()
        );

    // GPU用頂点バッファ作成
    CreateVertexBuffer();

    // GPU用Indexバッファ作成
    CreateIndexBuffer();

    // GPU用Material作成
    CreateMaterialResource();

    // 既存のTextureManagerの番号を使用
    textureIndex_ = textureIndex;
}

/// <summary>
/// 頂点バッファ作成
/// </summary>
void Model::CreateVertexBuffer() {

    assert(dxCommon_ != nullptr);
    assert(vertexCount_ > 0);

    // ---------------------------------
    // 頂点リソース生成
    // ---------------------------------
    size_t bufferSize =
        sizeof(VertexData) * vertexCount_;

    vertexResource_ =
        dxCommon_->CreateBufferResource(
            bufferSize
        );

    assert(vertexResource_ != nullptr);

    // ---------------------------------
    // 頂点バッファビュー
    // ---------------------------------
    vertexBufferView_.BufferLocation =
        vertexResource_->GetGPUVirtualAddress();

    vertexBufferView_.SizeInBytes =
        static_cast<UINT>(bufferSize);

    vertexBufferView_.StrideInBytes =
        sizeof(VertexData);

    // ---------------------------------
    // 頂点データを書き込む
    // ---------------------------------
    HRESULT hr = vertexResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&vertexData_)
    );

    assert(SUCCEEDED(hr));

    std::memcpy(
        vertexData_,
        modelData_.vertices.data(),
        bufferSize
    );
}

/// <summary>
/// Indexバッファを作成する
/// </summary>
void Model::CreateIndexBuffer() {

    assert(dxCommon_ != nullptr);
    assert(vertexCount_ > 0);

    // -------------------------------------
    // Indexが存在しない場合
    // -------------------------------------

    // 生成モデル用のIndexを作成する
    if (modelData_.indices.empty()) {

        // 頂点数だけ確保する
        modelData_.indices.resize(vertexCount_);

        // 順番にIndexを設定する
        for (uint32_t i = 0; i < vertexCount_; ++i) {
            modelData_.indices[i] = i;
        }
    }

    // -------------------------------------
    // Indexリソース生成
    // -------------------------------------

    // IndexBufferのサイズを確認する
    assert(modelData_.indices.size() <= (std::numeric_limits<UINT>::max)() / sizeof(uint32_t));

    // Index数を取得する
    indexCount_ = static_cast<uint32_t>(modelData_.indices.size());

    // バッファのサイズを計算する
    size_t bufferSize = sizeof(uint32_t) * indexCount_;

    // Indexリソースを作成する
    indexResource_ = dxCommon_->CreateBufferResource(bufferSize);

    assert(indexResource_ != nullptr);

    // -------------------------------------
    // Indexバッファビュー
    // -------------------------------------

    // GPU上のアドレスを設定する
    indexBufferView_.BufferLocation = indexResource_->GetGPUVirtualAddress();

    // バッファのサイズを設定する
    indexBufferView_.SizeInBytes = static_cast<UINT>(bufferSize);

    // 32bitのIndexを使用する
    indexBufferView_.Format = DXGI_FORMAT_R32_UINT;

    // -------------------------------------
    // Indexデータを書き込む
    // -------------------------------------

    uint32_t* indexData = nullptr;

    // リソースを書き込めるようにする
    HRESULT hr = indexResource_->Map(0, nullptr, reinterpret_cast<void**>(&indexData));

    assert(SUCCEEDED(hr));

    // Indexデータをコピーする
    std::memcpy(indexData, modelData_.indices.data(), bufferSize);

    // Mapを解除する
    indexResource_->Unmap(0, nullptr);
}

/// <summary>
/// Materialリソース作成
/// </summary>
void Model::CreateMaterialResource() {

    assert(dxCommon_ != nullptr);

    // CBV用に256バイト境界で確保
    const size_t bufferSize =
        (sizeof(Material) + 255) &
        ~size_t(255);

    materialResource_ =
        dxCommon_->CreateBufferResource(
            bufferSize
        );

    assert(materialResource_ != nullptr);

    // ---------------------------------
    // Materialを書き込めるようにする
    // ---------------------------------
    HRESULT hr = materialResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&materialData_)
    );

    assert(SUCCEEDED(hr));

    // ---------------------------------
    // 初期値
    // ---------------------------------
    *materialData_ = {};

    materialData_->color = {
        1.0f, 1.0f, 1.0f, 1.0f
    };

    // 3Dモデルなのでライティングを有効化
    materialData_->enableLighting = true;

    materialData_->shininess = 32.0f;

    // 環境マップの映り込みを無効にする
    materialData_->environmentCoefficient = 0.0f;

    materialData_->uvTransform =
        MakeIdentity4x4();
}

// =====================================
// ライティング設定
// =====================================
void Model::SetEnableLighting(
    bool enableLighting
) {
    assert(materialData_ != nullptr);

    materialData_->enableLighting =
        enableLighting;
}

// =====================================
// 色設定
// =====================================
void Model::SetColor(
    const Vector4& color
) {
    assert(materialData_ != nullptr);

    materialData_->color = color;
}

/// <summary>
/// 環境マップの映り込みの強さを設定する
/// </summary>
/// <param name="coefficient">映り込みの強さ</param>
void Model::SetEnvironmentCoefficient(float coefficient) {

    assert(materialData_ != nullptr);

    // 映り込みの強さを設定する
    materialData_->environmentCoefficient = coefficient;
}

/// <summary>
/// モデルを描画する
/// </summary>
/// <param name="skinnedVertexBufferView">Skinning後の頂点情報</param>
void Model::Draw(const D3D12_VERTEX_BUFFER_VIEW* skinnedVertexBufferView) {

    assert(dxCommon_ != nullptr);
    assert(textureManager_ != nullptr);
    assert(vertexResource_ != nullptr);
    assert(indexResource_ != nullptr);
    assert(materialResource_ != nullptr);

    // コマンドリストを取得する
    ID3D12GraphicsCommandList* commandList = dxCommon_->GetCommandList();

    assert(commandList != nullptr);

    // -------------------------------------
    // VertexBuffer
    // -------------------------------------

    // Skinning後の頂点を使用する場合
    if (skinnedVertexBufferView != nullptr) {

        // 変形後の頂点バッファを設定する
        commandList->IASetVertexBuffers(0, 1, skinnedVertexBufferView);
    }
    else {

        // 通常の頂点バッファを設定する
        commandList->IASetVertexBuffers(0, 1, &vertexBufferView_);
    }

    // -------------------------------------
    // IndexBuffer
    // -------------------------------------

    // Indexバッファを設定する
    commandList->IASetIndexBuffer(&indexBufferView_);

    // -------------------------------------
    // Material
    // -------------------------------------

    // Materialを設定する
    commandList->SetGraphicsRootConstantBufferView(0, materialResource_->GetGPUVirtualAddress());

    // -------------------------------------
    // Texture
    // -------------------------------------

    // テクスチャを設定する
    commandList->SetGraphicsRootDescriptorTable(2, textureManager_->GetGPUHandle(textureIndex_));

    // -------------------------------------
    // Draw
    // -------------------------------------

    // Indexを使用して描画する
    commandList->DrawIndexedInstanced(indexCount_, 1, 0, 0, 0);
}

// =====================================
// 終了処理
// =====================================
void Model::Finalize() {

    // ---------------------------------
    // Map解除
    // ---------------------------------
    if (vertexResource_ != nullptr &&
        vertexData_ != nullptr) {

        vertexResource_->Unmap(0, nullptr);
        vertexData_ = nullptr;
    }

    if (materialResource_ != nullptr &&
        materialData_ != nullptr) {

        materialResource_->Unmap(0, nullptr);
        materialData_ = nullptr;
    }

    // ---------------------------------
    // GPUリソース解放
    // ---------------------------------
    vertexResource_.Reset();
    indexResource_.Reset();
    materialResource_.Reset();

    // -------------------------------------
    // CPU側データ初期化
    // -------------------------------------

    // モデルデータを初期化する
    modelData_ = {};

    // 頂点数とIndex数を初期化する
    vertexCount_ = 0;
    indexCount_ = 0;

    // テクスチャ番号を初期化する
    textureIndex_ = 0;

    // 所有していないポインタを解除する
    dxCommon_ = nullptr;
    textureManager_ = nullptr;
}