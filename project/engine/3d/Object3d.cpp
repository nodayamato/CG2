#include "engine/3d/Object3d.h"
#include "engine/3d/Object3dCommon.h"
#include "engine/base/DirectXCommon.h"
#include "engine/3d/Model.h"
#include "engine/3d/Camera.h"

#include <cassert>
#include <cstdint>
#include <cmath>
#include <algorithm>

/// <summary>
/// 指定した時刻のVector3を計算する
/// </summary>
/// <param name="keyframes">Keyframeの配列</param>
/// <param name="time">現在の再生時間</param>
/// <param name="defaultValue">Keyframeがない場合の値</param>
/// <returns>補間されたVector3</returns>
static Vector3 CalculateValue(const std::vector<KeyframeVector3>& keyframes, float time, const Vector3& defaultValue) {

    // Keyframeが存在しない場合
    if (keyframes.empty()) {
        return defaultValue;
    }

    // 最初のKeyframeより前の場合
    if (keyframes.size() == 1 || time <= keyframes.front().time) {
        return keyframes.front().value;
    }

    // -------------------------------------
    // Keyframe間を補間
    // -------------------------------------

    for (size_t index = 0; index + 1 < keyframes.size(); ++index) {

        const auto& start = keyframes[index];
        const auto& end = keyframes[index + 1];

        // 現在時刻がKeyframe間にあるか
        if (start.time <= time && time < end.time) {

            // 補間率を計算
            float t = (time - start.time) / (end.time - start.time);

            // 線形補間
            return Lerp(start.value, end.value, t);
        }
    }

    // 最後のKeyframeを返す
    return keyframes.back().value;
}

/// <summary>
/// 指定した時刻のクォータニオンを計算する
/// </summary>
/// <param name="keyframes">Keyframeの配列</param>
/// <param name="time">現在の再生時間</param>
/// <param name="defaultValue">Keyframeがない場合の値</param>
/// <returns>補間されたクォータニオン</returns>
static Quaternion CalculateValue(const std::vector<KeyframeQuaternion>& keyframes, float time, const Quaternion& defaultValue) {

    // Keyframeが存在しない場合
    if (keyframes.empty()) {
        return defaultValue;
    }

    // 最初のKeyframeより前の場合
    if (keyframes.size() == 1 || time <= keyframes.front().time) {
        return keyframes.front().value;
    }

    // -------------------------------------
    // Keyframe間を補間
    // -------------------------------------

    for (size_t index = 0; index + 1 < keyframes.size(); ++index) {

        const auto& start = keyframes[index];
        const auto& end = keyframes[index + 1];

        // 現在時刻がKeyframe間にあるか
        if (start.time <= time && time < end.time) {

            // 補間率を計算
            float t = (time - start.time) / (end.time - start.time);

            // 球面線形補間
            return Slerp(start.value, end.value, t);
        }
    }

    // 最後のKeyframeを返す
    return keyframes.back().value;
}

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

    // モデルのローカル行列初期化
    modelLocalMatrix_ = MakeIdentity4x4();

    // WVPリソース生成
    CreateTransformationMatrixResource();
}

/// <summary>
/// モデルを設定する
/// </summary>
/// <param name="model">設定するモデル</param>
void Object3d::SetModel(Model* model) {

    assert(model != nullptr);

    // モデルへのポインタを保持
    model_ = model;

    // モデルのローカル行列を取得
    modelLocalMatrix_ = model_->GetModelData().rootNode.localMatrix;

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

    DirectXCommon* dxCommon =
        object3dCommon_->GetDxCommon();

    assert(dxCommon != nullptr);

    // ConstantBufferは256バイト単位で確保
    const size_t bufferSize =
        (sizeof(TransformationMatrix) + 255) & ~size_t(255);

    transformationMatrixResource_ =
        dxCommon->CreateBufferResource(bufferSize);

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
    transformationMatrixData_->WVP =
        MakeIdentity4x4();

    transformationMatrixData_->World =
        MakeIdentity4x4();

    transformationMatrixData_->WorldInverseTranspose =
        MakeIdentity4x4();
}

// =====================================
// 共通Cameraを使用して更新
// =====================================
void Object3d::Update() {

    assert(object3dCommon_ != nullptr);

    // 共通Cameraを取得
    Camera* camera =
        object3dCommon_->GetDefaultCamera();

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

    // ---------------------------------
    // Transformからワールド行列を作成
    // ---------------------------------

    Matrix4x4 objectWorldMatrix =
        MakeAffineMatrix(
            transform_.scale,
            transform_.rotate,
            transform_.translate
        );

    // ---------------------------------
    // モデルのローカル行列を反映
    // ---------------------------------

    worldMatrix_ =
        Multiply(
            modelLocalMatrix_,
            objectWorldMatrix
        );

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

// =====================================
// 描画
// =====================================
void Object3d::Draw() {

    assert(object3dCommon_ != nullptr);
    assert(model_ != nullptr);

    // オブジェクトごとのWVPを設定
    BindTransformationMatrix();

    // 登録されているモデルを描画
    model_->Draw();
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

    animationTime_ = 0.0f;
    isAnimationLoop_ = loop;
    isAnimationPlaying_ = true;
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
    // NodeAnimationを取得
    // -------------------------------------

    auto it = animation.nodeAnimations.find(modelData.rootNode.name);

    // NodeAnimationが存在しない場合
    if (it == animation.nodeAnimations.end()) {
        return;
    }

    const NodeAnimation& nodeAnimation = it->second;

    // Nodeの初期Transformを取得
    QuaternionTransform transform = modelData.rootNode.transform;

    // -------------------------------------
    // Keyframeを補間
    // -------------------------------------

    // 移動
    transform.translate = CalculateValue(nodeAnimation.translate, animationTime_, transform.translate);

    // 回転
    transform.rotate = CalculateValue(nodeAnimation.rotate, animationTime_, transform.rotate);

    // 拡縮
    transform.scale = CalculateValue(nodeAnimation.scale, animationTime_, transform.scale);

    // -------------------------------------
    // ローカル行列を更新
    // -------------------------------------

    modelLocalMatrix_ = MakeAffineMatrix(transform);
}