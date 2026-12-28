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

    // 初期姿勢の逆行列
    std::vector<Matrix4x4> inverseBindPoseMatrices;

    // Influence用リソース
    Microsoft::WRL::ComPtr<ID3D12Resource> influenceResource;

    // Influence用VertexBufferView
    D3D12_VERTEX_BUFFER_VIEW influenceBufferView{};

    // MatrixPalette用リソース
    Microsoft::WRL::ComPtr<ID3D12Resource> paletteResource;

    // GPUへ書き込む行列
    std::span<WellForGPU> mappedPalette;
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