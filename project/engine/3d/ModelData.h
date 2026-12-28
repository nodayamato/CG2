#pragma once

#include "engine/3d/MaterialData.h"
#include "engine/3d/AnimationData.h"
#include "engine/base/Math.h"

#include <vector>
#include <string>
#include <cstdint>
#include <map>

// =====================================
// Node情報
// =====================================
struct Node {

    // Nodeの変換情報
    QuaternionTransform transform{
        { 1.0f, 1.0f, 1.0f },
        { 0.0f, 0.0f, 0.0f, 1.0f },
        { 0.0f, 0.0f, 0.0f }
    };

    // Nodeのローカル行列
    Matrix4x4 localMatrix;

    // Nodeの名前
    std::string name;

    // 子Node
    std::vector<Node> children;
};

// =====================================
// Skinning用データ
// =====================================

// 頂点ごとのWeight
struct VertexWeightData {
    float weight;
    uint32_t vertexIndex;
};

// JointごとのWeight
struct JointWeightData {
    Matrix4x4 inverseBindPoseMatrix{};
    std::vector<VertexWeightData> vertexWeights;
};

// =====================================
// モデルデータ
// =====================================
struct ModelData {

    // 頂点データ
    std::vector<VertexData> vertices;

    // Indexデータ
    std::vector<uint32_t> indices;

    // JointごとのSkinning情報
    std::map<std::string, JointWeightData> skinClusterData;

    // Material
    MaterialData material;

    // RootNode
    Node rootNode;

    // Animation
    Animation animation;

    // 骨格付きMeshか
    bool hasSkin = false;
};

/// <summary>
/// モデルファイルを読み込む
/// </summary>
/// <param name="directoryPath">ディレクトリパス</param>
/// <param name="filename">ファイル名</param>
/// <returns>モデルデータ</returns>
ModelData LoadModelFile(const std::string& directoryPath, const std::string& filename);