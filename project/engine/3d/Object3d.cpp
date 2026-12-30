#include "engine/3d/Object3d.h"
#include "engine/3d/Object3dCommon.h"
#include "engine/base/DirectXCommon.h"
#include "engine/3d/Model.h"
#include "engine/3d/Camera.h"

#include <cassert>
#include <cstdint>
#include <cmath>
#include <algorithm>

// =====================================
// 初期化
// =====================================
void Object3d::Initialize(
    Object3dCommon* object3dCommon
) {
    assert(object3dCommon != nullptr);
    assert(object3dCommon->GetDxCommon() != nullptr);

    // 共通描画クラスを保持
    object3dCommon_ = object3dCommon;

    // Transform初期化
    transform_.scale = { 1.0f, 1.0f, 1.0f };
    transform_.rotate = { 0.0f, 0.0f, 0.0f };
    transform_.translate = { 0.0f, 0.0f, 0.0f };

    // ワールド行列初期化
    worldMatrix_ = MakeIdentity4x4();

    // Object自身の行列初期化
    objectWorldMatrix_ = MakeIdentity4x4();

    // モデルのローカル行列初期化
    modelLocalMatrix_ = MakeIdentity4x4();

    // Skeleton初期化
    skeleton_ = {};

    // Animation初期化
    animationTime_ = 0.0f;
    isAnimationPlaying_ = false;
    isAnimationLoop_ = true;

    // WVPリソース生成
    CreateTransformationMatrixResource();
}

/// <summary>
/// モデルを設定する
/// </summary>
/// <param name="model">設定するモデル</param>
void Object3d::SetModel(Model* model) {

    assert(model != nullptr);
    assert(object3dCommon_ != nullptr);

    // 以前のSkinClusterを解放する
    FinalizeSkinCluster(skinCluster_);

    // モデルへのポインタを保持
    model_ = model;

    // モデルデータを取得
    const ModelData& modelData = model_->GetModelData();

    // モデルのローカル行列を取得
    modelLocalMatrix_ = modelData.rootNode.localMatrix;

    // Skeletonを作成する
    skeleton_ = CreateSkeleton(modelData.rootNode);

    // 骨格付きモデルのSkinClusterを作成する
    if (modelData.hasSkin) {
        skinCluster_ = CreateSkinCluster(object3dCommon_->GetDxCommon(), skeleton_, modelData);
    }

    // -------------------------------------
    // Animation初期化
    // -------------------------------------

    animationTime_ = 0.0f;
    isAnimationPlaying_ = false;
}

// =====================================
// WVP用リソース生成
// =====================================
void Object3d::CreateTransformationMatrixResource() {

    DirectXCommon* dxCommon = object3dCommon_->GetDxCommon();

    assert(dxCommon != nullptr);

    // ConstantBufferは256バイト単位で確保
    const size_t bufferSize = (sizeof(TransformationMatrix) + 255) & ~size_t(255);

    transformationMatrixResource_ = dxCommon->CreateBufferResource(bufferSize);

    assert(transformationMatrixResource_ != nullptr);

    // CPUから書き込めるようにMap
    HRESULT hr =
        transformationMatrixResource_->Map(
            0,
            nullptr,
            reinterpret_cast<void**>(
                &transformationMatrixData_
                )
        );

    assert(SUCCEEDED(hr));

    // 初期値
    transformationMatrixData_->WVP = MakeIdentity4x4();

    transformationMatrixData_->World = MakeIdentity4x4();

    transformationMatrixData_->WorldInverseTranspose = MakeIdentity4x4();
}

// =====================================
// 共通Cameraを使用して更新
// =====================================
void Object3d::Update() {

    assert(object3dCommon_ != nullptr);

    // 共通Cameraを取得
    Camera* camera = object3dCommon_->GetDefaultCamera();

    assert(camera != nullptr);

    // CameraからView・Projectionを取得し、
    // 既存の行列更新処理を呼び出す
    Update(
        camera->GetViewMatrix(),
        camera->GetProjectionMatrix()
    );
}

/// <summary>
/// オブジェクトを更新する
/// </summary>
/// <param name="viewMatrix">ビュー行列</param>
/// <param name="projectionMatrix">射影行列</param>
void Object3d::Update(
    const Matrix4x4& viewMatrix,
    const Matrix4x4& projectionMatrix
) {
    assert(transformationMatrixData_ != nullptr);

    // Animation更新
    UpdateAnimation();

    // Skeletonの更新後にMatrixPaletteを更新する
    if (skinCluster_.paletteResource != nullptr) {
        UpdateSkinCluster(skinCluster_, skeleton_);
    }

    // -------------------------------------
    // Transformからワールド行列を作成
    // -------------------------------------

    objectWorldMatrix_ = MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);

    // -------------------------------------
    // モデルのローカル行列を反映
    // -------------------------------------

    // 骨格付きモデルの場合
    if (model_ != nullptr && model_->GetModelData().hasSkin) {

        // RootNode行列を重ねない
        worldMatrix_ = objectWorldMatrix_;
    }
    else {

        // 通常モデルのRootNode行列を反映する
        worldMatrix_ = Multiply(modelLocalMatrix_, objectWorldMatrix_);
    }

    // ---------------------------------
    // ViewProjection行列
    // ---------------------------------

    Matrix4x4 viewProjectionMatrix =
        Multiply(
            viewMatrix,
            projectionMatrix
        );

    // ---------------------------------
    // WVP行列
    // ---------------------------------

    Matrix4x4 worldViewProjectionMatrix =
        Multiply(
            worldMatrix_,
            viewProjectionMatrix
        );

    // ---------------------------------
    // ワールド逆転置行列
    // ---------------------------------

    Matrix4x4 worldInverseMatrix =
        Inverse(worldMatrix_);

    Matrix4x4 worldInverseTranspose =
        MakeIdentity4x4();

    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {

            worldInverseTranspose.m[y][x] =
                worldInverseMatrix.m[x][y];
        }
    }

    // ---------------------------------
    // GPUへ転送する行列を更新
    // ---------------------------------

    transformationMatrixData_->WVP =
        worldViewProjectionMatrix;

    transformationMatrixData_->World =
        worldMatrix_;

    transformationMatrixData_->WorldInverseTranspose =
        worldInverseTranspose;
}

// =====================================
// 描画用のWVPを設定
// =====================================
void Object3d::BindTransformationMatrix() {

    assert(object3dCommon_ != nullptr);
    assert(transformationMatrixResource_ != nullptr);

    DirectXCommon* dxCommon =
        object3dCommon_->GetDxCommon();

    ID3D12GraphicsCommandList* commandList =
        dxCommon->GetCommandList();

    assert(commandList != nullptr);

    // RootParameter[1] にWVPを設定
    // Object3dCommonのRootSignatureに対応
    commandList->SetGraphicsRootConstantBufferView(
        1,
        transformationMatrixResource_->GetGPUVirtualAddress()
    );
}

/// <summary>
/// オブジェクトを描画する
/// </summary>
void Object3d::Draw() {

    assert(object3dCommon_ != nullptr);
    assert(model_ != nullptr);

    // コマンドリストを取得する
    ID3D12GraphicsCommandList* commandList = object3dCommon_->GetDxCommon()->GetCommandList();

    // Skinningの有無を確認する
    bool useSkinning = skinCluster_.paletteResource != nullptr;

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // 骨格付きモデルの場合
    if (useSkinning) {

        // ComputeShaderでSkinningを実行する
        object3dCommon_->DispatchSkinning(skinCluster_, *model_);
    }

    // -------------------------------------
    // GraphicsPipeline
    // -------------------------------------

    // 通常描画用PSOに切り替える
    object3dCommon_->SetSkinningPipeline(false);

    // WVPを設定する
    BindTransformationMatrix();

    // -------------------------------------
    // Model描画
    // -------------------------------------

    // 骨格付きモデルの場合
    if (useSkinning) {

        // Skinning後の頂点を使用して描画する
        model_->Draw(&skinCluster_.outputVertexBufferView);

        // 次回のSkinningに備えて状態を戻す
        TransitionSkinningOutput(
            skinCluster_,
            commandList,
            D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER,
            D3D12_RESOURCE_STATE_COMMON
        );
    }
    else {

        // 通常のモデルを描画する
        model_->Draw();
    }
}

// =====================================
// 終了処理
// =====================================
void Object3d::Finalize() {

    // GPUへの書き込みを終了
    if (transformationMatrixResource_ != nullptr &&
        transformationMatrixData_ != nullptr) {

        transformationMatrixResource_->Unmap(
            0,
            nullptr
        );

        transformationMatrixData_ = nullptr;
    }

    // WVPリソース解放
    transformationMatrixResource_.Reset();

    // SkinClusterを解放する
    FinalizeSkinCluster(skinCluster_);

    // Skeletonを解放する
    skeleton_ = {};

    // Animationを初期化する
    animationTime_ = 0.0f;
    isAnimationPlaying_ = false;

    // 所有していないポインタを解除
    model_ = nullptr;
    object3dCommon_ = nullptr;
}

/// <summary>
/// Animationを再生する
/// </summary>
/// <param name="loop">ループ再生するか</param>
void Object3d::PlayAnimation(bool loop) {

    // モデルが存在しない場合
    if (model_ == nullptr) {
        return;
    }

    const Animation& animation = model_->GetModelData().animation;

    // Animationが存在しない場合
    if (animation.duration <= 0.0f) {
        return;
    }

    // -------------------------------------
    // 再生設定
    // -------------------------------------

    // Skeletonを初期姿勢に戻す
    skeleton_ = CreateSkeleton(model_->GetModelData().rootNode);

    // 再生設定
    animationTime_ = 0.0f;
    isAnimationLoop_ = loop;
    isAnimationPlaying_ = true;

    // 開始時刻の姿勢を適用する
    ApplyAnimation(skeleton_, animation, animationTime_);

    // Skeletonの行列を更新する
    UpdateSkeleton(skeleton_);

    // MatrixPaletteを更新する
    if (skinCluster_.paletteResource != nullptr) {
        UpdateSkinCluster(skinCluster_, skeleton_);
    }

    // RootNodeの行列を反映する
    modelLocalMatrix_ = skeleton_.joints[skeleton_.root].localMatrix;
}

/// <summary>
/// Animationを停止する
/// </summary>
void Object3d::StopAnimation() {

    isAnimationPlaying_ = false;
}

/// <summary>
/// Animationを更新する
/// </summary>
void Object3d::UpdateAnimation() {

    // モデルが存在しない、または停止中の場合
    if (model_ == nullptr || !isAnimationPlaying_) {
        return;
    }

    const ModelData& modelData = model_->GetModelData();
    const Animation& animation = modelData.animation;

    // Animationが存在しない場合
    if (animation.duration <= 0.0f) {
        return;
    }

    // -------------------------------------
    // 再生時間を更新
    // -------------------------------------

    animationTime_ += kAnimationDeltaTime_ * animationSpeed_;

    // ループ再生
    if (isAnimationLoop_) {

        animationTime_ = std::fmod(animationTime_, animation.duration);

        if (animationTime_ < 0.0f) {
            animationTime_ += animation.duration;
        }

    }
    else {

        // Animationの最後まで再生した場合
        if (animationTime_ >= animation.duration) {

            animationTime_ = animation.duration;
            isAnimationPlaying_ = false;
        }

        animationTime_ = (std::max)(animationTime_, 0.0f);
    }

    // -------------------------------------
    // Skeletonの更新
    // -------------------------------------

    // すべてのJointにAnimationを適用する
    ApplyAnimation(skeleton_, animation, animationTime_);

    // Skeletonの行列を更新する
    UpdateSkeleton(skeleton_);

    // RootNodeの行列を反映する
    modelLocalMatrix_ = skeleton_.joints[skeleton_.root].localMatrix;
}

/// <summary>
/// Jointのワールド行列を取得する
/// </summary>
/// <param name="jointIndex">Jointの番号</param>
/// <returns>Jointのワールド行列</returns>
Matrix4x4 Object3d::GetJointWorldMatrix(int32_t jointIndex) const {

    assert(jointIndex >= 0 && static_cast<size_t>(jointIndex) < skeleton_.joints.size());

    // Jointのワールド行列を求める
    return Multiply(skeleton_.joints[jointIndex].skeletonSpaceMatrix, objectWorldMatrix_);
}