#pragma once

#include "engine/3d/Skeleton.h"

#include <d3d12.h>
#include <wrl.h>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

class DirectXCommon;

// 1頂点に影響するJointの最大数
inline constexpr uint32_t kNumMaxInfluence = 4;

// =====================================
// 頂点ごとの影響情報
// =====================================
struct VertexInfluence {

    // Jointの影響度
    std::array<float, kNumMaxInfluence> weights{};

    // Jointの番号
    std::array<int32_t, kNumMaxInfluence> jointIndices{};
};

// =====================================
// GPU用Joint行列
// =====================================
struct WellForGPU {

    // 頂点変換行列
    Matrix4x4 skeletonSpaceMatrix{};

    // 法線変換行列
    Matrix4x4 skeletonSpaceInverseTransposeMatrix{};
};

// =====================================
// GPU用Skinning情報
// =====================================
struct SkinningInformation {

    // 頂点数
    uint32_t numVertices;

    // 16byte境界合わせ
    uint32_t padding[3];
};

// -------------------------------------
// サイズ確認
// -------------------------------------

// Influenceのサイズを確認する
static_assert(sizeof(VertexInfluence) == 32);

// MatrixPaletteのサイズを確認する
static_assert(sizeof(WellForGPU) == 128);

// =====================================
// SkinCluster
// =====================================
struct SkinCluster {

    // -------------------------------------
    // Influence
    // -------------------------------------

    // 初期姿勢の逆行列
    std::vector<Matrix4x4> inverseBindPoseMatrices;

    // Influence用リソース
    Microsoft::WRL::ComPtr<ID3D12Resource> influenceResource;

    // Influence用VertexBufferView
    D3D12_VERTEX_BUFFER_VIEW influenceBufferView{};

    // -------------------------------------
    // MatrixPalette
    // -------------------------------------

    // MatrixPalette用リソース
    Microsoft::WRL::ComPtr<ID3D12Resource> paletteResource;

    // GPUへ書き込む行列
    std::span<WellForGPU> mappedPalette;

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // Skinning後の頂点リソース
    Microsoft::WRL::ComPtr<ID3D12Resource> outputVertexResource;

    // Skinning後のVertexBufferView
    D3D12_VERTEX_BUFFER_VIEW outputVertexBufferView{};

    // Skinning情報用リソース
    Microsoft::WRL::ComPtr<ID3D12Resource> skinningInformationResource;

    // 頂点数
    uint32_t vertexCount = 0;
};

/// <summary>
/// SkinClusterを作成する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
/// <param name="skeleton">骨格</param>
/// <param name="modelData">モデルデータ</param>
/// <returns>生成したSkinCluster</returns>
SkinCluster CreateSkinCluster(DirectXCommon* dxCommon, const Skeleton& skeleton, const ModelData& modelData);

/// <summary>
/// SkinClusterの行列を更新する
/// </summary>
/// <param name="skinCluster">更新するSkinCluster</param>
/// <param name="skeleton">現在の骨格</param>
void UpdateSkinCluster(SkinCluster& skinCluster, const Skeleton& skeleton);

/// <summary>
/// Skinning用Bufferを設定する
/// </summary>
/// <param name="skinCluster">使用するSkinCluster</param>
/// <param name="commandList">コマンドリスト</param>
void BindSkinCluster(const SkinCluster& skinCluster, ID3D12GraphicsCommandList* commandList);

/// <summary>
/// SkinClusterを解放する
/// </summary>
/// <param name="skinCluster">解放するSkinCluster</param>
void FinalizeSkinCluster(SkinCluster& skinCluster);

/// <summary>
/// Skinning後の頂点リソースの状態を変更する
/// </summary>
/// <param name="skinCluster">SkinCluster</param>
/// <param name="commandList">コマンドリスト</param>
/// <param name="beforeState">変更前の状態</param>
/// <param name="afterState">変更後の状態</param>
void TransitionSkinningOutput(
    const SkinCluster& skinCluster,
    ID3D12GraphicsCommandList* commandList,
    D3D12_RESOURCE_STATES beforeState,
    D3D12_RESOURCE_STATES afterState
);