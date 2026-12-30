#include "engine/3d/SkinCluster.h"
#include "engine/base/DirectXCommon.h"

#include <cassert>
#include <cmath>
#include <cstring>
#include <limits>

/// <summary>
/// Weightの大きい4つのJointを残す
/// </summary>
/// <param name="influence">頂点のInfluence</param>
/// <param name="jointIndex">Jointの番号</param>
/// <param name="weight">Jointの影響度</param>
static void AddInfluence(VertexInfluence& influence, int32_t jointIndex, float weight) {

    // 無効なWeightは使用しない
    if (weight <= 0.0f || !std::isfinite(weight)) {
        return;
    }

    // 最も小さいWeightを探す
    uint32_t minIndex = 0;

    for (uint32_t i = 1; i < kNumMaxInfluence; ++i) {
        if (influence.weights[i] < influence.weights[minIndex]) {
            minIndex = i;
        }
    }

    // 大きいWeightを優先する
    if (weight > influence.weights[minIndex]) {
        influence.weights[minIndex] = weight;
        influence.jointIndices[minIndex] = jointIndex;
    }
}

/// <summary>
/// モデルからInfluenceを作成する
/// </summary>
/// <param name="skinCluster">逆BindPoseの保存先</param>
/// <param name="skeleton">骨格</param>
/// <param name="modelData">モデルデータ</param>
/// <returns>頂点ごとのInfluence</returns>
static std::vector<VertexInfluence> CreateInfluences(SkinCluster& skinCluster, const Skeleton& skeleton, const ModelData& modelData) {

    // 頂点ごとの影響情報を確保する
    std::vector<VertexInfluence> influences(modelData.vertices.size());

    // JointごとのWeightを取得する
    for (const auto& [jointName, jointWeightData] : modelData.skinClusterData) {

        // Joint名から番号を取得する
        auto it = skeleton.jointMap.find(jointName);

        // 対応するJointがない場合
        if (it == skeleton.jointMap.end()) {
            assert(false && "Bone was not found in Skeleton");
            continue;
        }

        int32_t jointIndex = it->second;

        // 逆BindPose行列を保存する
        skinCluster.inverseBindPoseMatrices[jointIndex] = jointWeightData.inverseBindPoseMatrix;

        // 頂点ごとのWeightを設定する
        for (const VertexWeightData& vertexWeight : jointWeightData.vertexWeights) {

            // 範囲外のIndexを使用しない
            if (vertexWeight.vertexIndex >= influences.size()) {
                assert(false && "Invalid vertex index");
                continue;
            }

            VertexInfluence& influence = influences[vertexWeight.vertexIndex];

            // Weightの大きいJointを残す
            AddInfluence(influence, jointIndex, vertexWeight.weight);
        }
    }

    // Weightの合計を1にする
    for (VertexInfluence& influence : influences) {

        // Weightの合計を求める
        float totalWeight = 0.0f;

        for (float weight : influence.weights) {
            totalWeight += weight;
        }

        // Weightがない頂点はそのまま描画する
        if (totalWeight <= 0.0f) {
            continue;
        }

        // Weightを正規化する
        for (float& weight : influence.weights) {
            weight /= totalWeight;
        }
    }

    return influences;
}

/// <summary>
/// ComputeShader用リソースを作成する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
/// <param name="skinCluster">SkinCluster</param>
/// <param name="vertexCount">頂点数</param>
static void CreateComputeSkinningResources(
    DirectXCommon* dxCommon,
    SkinCluster& skinCluster,
    size_t vertexCount
) {
    assert(dxCommon != nullptr);
    assert(vertexCount > 0);
    assert(vertexCount <= (std::numeric_limits<UINT>::max)() / sizeof(VertexData));

    // 頂点データのサイズを確認する
    static_assert(sizeof(VertexData) == 36);

    // Skinning情報のサイズを確認する
    static_assert(sizeof(SkinningInformation) == 16);

    // デバイスを取得する
    ID3D12Device* device = dxCommon->GetDevice();

    // 頂点数を保存する
    skinCluster.vertexCount = static_cast<uint32_t>(vertexCount);

    // -------------------------------------
    // OutputVertexResource
    // -------------------------------------

    // 頂点バッファのサイズを求める
    size_t bufferSize = sizeof(VertexData) * vertexCount;

    // GPU側のHeapを使用する
    D3D12_HEAP_PROPERTIES heapProperties{};
    heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;
    heapProperties.CreationNodeMask = 1;
    heapProperties.VisibleNodeMask = 1;

    // リソースの設定
    D3D12_RESOURCE_DESC resourceDesc{};

    // Bufferを使用する
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;

    // Bufferのサイズ
    resourceDesc.Width = bufferSize;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;

    resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    // UAVとして使用できるようにする
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

    // Skinning後の頂点リソースを作成する
    HRESULT hr = device->CreateCommittedResource(
        &heapProperties,
        D3D12_HEAP_FLAG_NONE,
        &resourceDesc,
        D3D12_RESOURCE_STATE_COMMON,
        nullptr,
        IID_PPV_ARGS(skinCluster.outputVertexResource.GetAddressOf())
    );

    assert(SUCCEEDED(hr));

    // -------------------------------------
    // OutputVertexBufferView
    // -------------------------------------

    // GPU上のアドレスを設定する
    skinCluster.outputVertexBufferView.BufferLocation = skinCluster.outputVertexResource->GetGPUVirtualAddress();

    // バッファのサイズを設定する
    skinCluster.outputVertexBufferView.SizeInBytes = static_cast<UINT>(bufferSize);

    // 頂点1つのサイズを設定する
    skinCluster.outputVertexBufferView.StrideInBytes = sizeof(VertexData);

    // -------------------------------------
    // SkinningInformation
    // -------------------------------------

    // ConstantBuffer用リソースを作成する
    skinCluster.skinningInformationResource = dxCommon->CreateBufferResource(256);

    // GPUに書き込むデータ
    SkinningInformation* skinningInformationData = nullptr;

    // 書き込めるようにする
    hr = skinCluster.skinningInformationResource->Map(0, nullptr, reinterpret_cast<void**>(&skinningInformationData));

    assert(SUCCEEDED(hr));

    // 初期化する
    *skinningInformationData = {};

    // 頂点数を設定する
    skinningInformationData->numVertices = skinCluster.vertexCount;

    // Mapを解除する
    skinCluster.skinningInformationResource->Unmap(0, nullptr);
}

/// <summary>
/// SkinClusterを作成する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
/// <param name="skeleton">骨格</param>
/// <param name="modelData">モデルデータ</param>
/// <returns>生成したSkinCluster</returns>
SkinCluster CreateSkinCluster(DirectXCommon* dxCommon, const Skeleton& skeleton, const ModelData& modelData) {

    assert(dxCommon != nullptr);
    assert(!skeleton.joints.empty());
    assert(!modelData.vertices.empty());

    SkinCluster skinCluster{};

    // -------------------------------------
    // Influence
    // -------------------------------------

    // 逆BindPose行列の初期値を設定する
    skinCluster.inverseBindPoseMatrices.resize(skeleton.joints.size(), MakeIdentity4x4());

    // 頂点ごとのInfluenceを作成する
    std::vector<VertexInfluence> influences = CreateInfluences(skinCluster, skeleton, modelData);

    // Influence用リソースを作成する
    size_t influenceSize = sizeof(VertexInfluence) * influences.size();
    assert(influenceSize <= (std::numeric_limits<UINT>::max)());

    skinCluster.influenceResource = dxCommon->CreateBufferResource(influenceSize);
    assert(skinCluster.influenceResource != nullptr);

    // Influenceバッファビューを設定する
    skinCluster.influenceBufferView.BufferLocation = skinCluster.influenceResource->GetGPUVirtualAddress();
    skinCluster.influenceBufferView.SizeInBytes = static_cast<UINT>(influenceSize);
    skinCluster.influenceBufferView.StrideInBytes = sizeof(VertexInfluence);

    // InfluenceをGPUリソースへコピーする
    VertexInfluence* mappedInfluence = nullptr;
    HRESULT hr = skinCluster.influenceResource->Map(0, nullptr, reinterpret_cast<void**>(&mappedInfluence));
    assert(SUCCEEDED(hr));

    std::memcpy(mappedInfluence, influences.data(), influenceSize);
    skinCluster.influenceResource->Unmap(0, nullptr);

    // -------------------------------------
    // MatrixPalette
    // -------------------------------------

    // Joint数分のGPUリソースを作成する
    size_t paletteSize = sizeof(WellForGPU) * skeleton.joints.size();
    skinCluster.paletteResource = dxCommon->CreateBufferResource(paletteSize);
    assert(skinCluster.paletteResource != nullptr);

    // GPUに書き込む行列を取得する
    WellForGPU* mappedPalette = nullptr;
    hr = skinCluster.paletteResource->Map(0, nullptr, reinterpret_cast<void**>(&mappedPalette));
    assert(SUCCEEDED(hr));

    // spanで書き込み範囲を管理する
    skinCluster.mappedPalette = std::span<WellForGPU>(mappedPalette, skeleton.joints.size());

    // 初期姿勢のMatrixPaletteを設定する
    UpdateSkinCluster(skinCluster, skeleton);

    // ComputeShader用リソースを作成する
    CreateComputeSkinningResources(dxCommon, skinCluster, modelData.vertices.size());

    return skinCluster;
}

/// <summary>
/// SkinClusterの行列を更新する
/// </summary>
/// <param name="skinCluster">更新するSkinCluster</param>
/// <param name="skeleton">現在の骨格</param>
void UpdateSkinCluster(SkinCluster& skinCluster, const Skeleton& skeleton) {

    assert(skinCluster.mappedPalette.size() == skeleton.joints.size());
    assert(skinCluster.inverseBindPoseMatrices.size() == skeleton.joints.size());

    // すべてのJointの行列を更新する
    for (size_t i = 0; i < skeleton.joints.size(); ++i) {

        WellForGPU& well = skinCluster.mappedPalette[i];

        // 逆BindPoseと現在のJoint行列を掛ける
        well.skeletonSpaceMatrix = Multiply(skinCluster.inverseBindPoseMatrices[i], skeleton.joints[i].skeletonSpaceMatrix);

        // 法線用の逆行列を求める
        Matrix4x4 inverseMatrix = Inverse(well.skeletonSpaceMatrix);

        // 逆行列を転置する
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                well.skeletonSpaceInverseTransposeMatrix.m[y][x] = inverseMatrix.m[x][y];
            }
        }
    }
}

/// <summary>
/// Skinning用Bufferを設定する
/// </summary>
/// <param name="skinCluster">使用するSkinCluster</param>
/// <param name="commandList">コマンドリスト</param>
void BindSkinCluster(const SkinCluster& skinCluster, ID3D12GraphicsCommandList* commandList) {

    assert(commandList != nullptr);
    assert(skinCluster.paletteResource != nullptr);
    assert(skinCluster.influenceResource != nullptr);

    // slot1にInfluenceを設定する
    commandList->IASetVertexBuffers(1, 1, &skinCluster.influenceBufferView);

    // RootParameter[7]にMatrixPaletteを設定する
    commandList->SetGraphicsRootShaderResourceView(7, skinCluster.paletteResource->GetGPUVirtualAddress());
}

/// <summary>
/// SkinClusterを解放する
/// </summary>
/// <param name="skinCluster">解放するSkinCluster</param>
void FinalizeSkinCluster(SkinCluster& skinCluster) {

    // MatrixPaletteのMapを解除する
    if (skinCluster.paletteResource != nullptr && !skinCluster.mappedPalette.empty()) {
        skinCluster.paletteResource->Unmap(0, nullptr);
    }

    // GPUリソースとCPUデータを解放する
    skinCluster = {};
}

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
) {
    assert(commandList != nullptr);
    assert(skinCluster.outputVertexResource != nullptr);

    // ResourceBarrierを設定する
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;

    // 状態を変更するリソース
    barrier.Transition.pResource = skinCluster.outputVertexResource.Get();

    // 全Subresourceを対象にする
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    // 変更前と変更後の状態を設定する
    barrier.Transition.StateBefore = beforeState;
    barrier.Transition.StateAfter = afterState;

    // リソースの状態を変更する
    commandList->ResourceBarrier(1, &barrier);
}