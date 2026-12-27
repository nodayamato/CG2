#pragma once

#include "engine/3d/ModelData.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

// =====================================
// Joint（関節）
// =====================================

struct Joint {

    // 変換情報
    QuaternionTransform transform{};

    // 親から見た変換行列
    Matrix4x4 localMatrix{};

    // Skeleton内での変換行列
    Matrix4x4 skeletonSpaceMatrix{};

    // Jointの名前
    std::string name;

    // 子Jointの番号
    std::vector<int32_t> children;

    // 自身の番号
    int32_t index = 0;

    // 親Jointの番号
    std::optional<int32_t> parent;
};

// =====================================
// Skeleton（骨格）
// =====================================

struct Skeleton {

    // RootJointの番号
    int32_t root = 0;

    // Joint名と番号の対応表
    std::map<std::string, int32_t> jointMap;

    // すべてのJoint
    std::vector<Joint> joints;
};

/// <summary>
/// NodeからJointを再帰的に作る
/// </summary>
/// <param name="node">変換するNode</param>
/// <param name="parent">親Jointの番号</param>
/// <param name="joints">Jointの配列</param>
/// <returns>作成したJointの番号</returns>
int32_t CreateJoint(const Node& node, std::optional<int32_t> parent, std::vector<Joint>& joints);

/// <summary>
/// RootNodeからSkeletonを作る
/// </summary>
/// <param name="rootNode">ルートNode</param>
/// <returns>作成したSkeleton</returns>
Skeleton CreateSkeleton(const Node& rootNode);

/// <summary>
/// Skeletonの変換行列を更新する
/// </summary>
/// <param name="skeleton">更新するSkeleton</param>
void UpdateSkeleton(Skeleton& skeleton);

/// <summary>
/// Skeletonにアニメーションを適用する
/// </summary>
/// <param name="skeleton">適用するSkeleton</param>
/// <param name="animation">アニメーションデータ</param>
/// <param name="animationTime">再生時間</param>
void ApplyAnimation(Skeleton& skeleton, const Animation& animation, float animationTime);