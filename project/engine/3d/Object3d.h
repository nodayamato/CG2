#pragma once

#include "engine/base/Math.h"
#include "engine/3d/Skeleton.h"
#include "engine/3d/SkinCluster.h"

#include <d3d12.h>
#include <wrl.h>

class Object3dCommon;
class Model;

// =====================================
// 3Dオブジェクトクラス
// =====================================
class Object3d {
public:

    // 初期化
    void Initialize(Object3dCommon* object3dCommon);

    // 共通Cameraを使用して更新
    void Update();

    // 更新
    void Update(
        const Matrix4x4& viewMatrix,
        const Matrix4x4& projectionMatrix
    );

    // WVPのConstantBufferを描画用に設定
    void BindTransformationMatrix();

    // 描画
    // Object3dCommon::CommonDraw() の後に呼ぶ
    void Draw();

    // 終了処理
    void Finalize();

    // ---------------------------------
    // Transform
    // ---------------------------------

    // 座標設定
    void SetPosition(const Vector3& position) {
        transform_.translate = position;
    }

    // 座標取得
    Vector3 GetPosition() const {
        return transform_.translate;
    }

    // 回転設定
    void SetRotation(const Vector3& rotation) {
        transform_.rotate = rotation;
    }

    // 回転取得
    Vector3 GetRotation() const {
        return transform_.rotate;
    }

    // 拡大率設定
    void SetScale(const Vector3& scale) {
        transform_.scale = scale;
    }

    // 拡大率取得
    Vector3 GetScale() const {
        return transform_.scale;
    }

    // Transformをまとめて設定
    void SetTransform(const Transform& transform) {
        transform_ = transform;
    }

    // Transform取得
    const Transform& GetTransform() const {
        return transform_;
    }

    // ---------------------------------
    // 行列
    // ---------------------------------

    // ワールド行列取得
    const Matrix4x4& GetWorldMatrix() const {
        return worldMatrix_;
    }

    // モデルのローカル行列を設定
    void SetModelLocalMatrix(
        const Matrix4x4& localMatrix
    ) {
        modelLocalMatrix_ = localMatrix;
    }

    // ---------------------------------
    // モデル
    // ---------------------------------

    // モデル設定
    void SetModel(Model* model);

    // モデル取得
    Model* GetModel() const {
        return model_;
    }

    // -------------------------------------
    // Animation
    // -------------------------------------

    /// <summary>
    /// Animationを再生する
    /// </summary>
    /// <param name="loop">ループ再生するか</param>
    void PlayAnimation(bool loop = true);

    /// <summary>
    /// Animationを停止する
    /// </summary>
    void StopAnimation();

    /// <summary>
    /// Animationの再生速度を設定する
    /// </summary>
    /// <param name="speed">再生速度</param>
    void SetAnimationSpeed(float speed) {
        animationSpeed_ = speed;
    }

    /// <summary>
    /// Animationの再生時間を取得する
    /// </summary>
    /// <returns>現在の再生時間</returns>
    float GetAnimationTime() const {
        return animationTime_;
    }

    /// <summary>
    /// Animationの再生状態を取得する
    /// </summary>
    /// <returns>再生中かどうか</returns>
    bool IsAnimationPlaying() const {
        return isAnimationPlaying_;
    }

    // -------------------------------------
    // Skeleton
    // -------------------------------------

    /// <summary>
    /// Skeletonを取得する
    /// </summary>
    /// <returns>ObjectのSkeleton</returns>
    const Skeleton& GetSkeleton() const {
        return skeleton_;
    }

    /// <summary>
    /// Object自身のワールド行列を取得する
    /// </summary>
    /// <returns>Object自身の行列</returns>
    const Matrix4x4& GetObjectWorldMatrix() const {
        return objectWorldMatrix_;
    }

    /// <summary>
    /// Jointのワールド行列を取得する
    /// </summary>
    /// <param name="jointIndex">Jointの番号</param>
    /// <returns>Jointのワールド行列</returns>
    Matrix4x4 GetJointWorldMatrix(int32_t jointIndex) const;

private:

    // WVP用リソース作成
    void CreateTransformationMatrixResource();

    /// <summary>
    /// Animationを更新する
    /// </summary>
    void UpdateAnimation();

private:

    // 共通描画処理（所有しない）
    Object3dCommon* object3dCommon_ = nullptr;

    // モデル（所有しない）
    Model* model_ = nullptr;

    // オブジェクトごとのTransform
    Transform transform_{
        {1.0f, 1.0f, 1.0f},
        {0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f}
    };

    // オブジェクトごとのワールド行列
    Matrix4x4 worldMatrix_{};

    // Object自身のワールド行列
    Matrix4x4 objectWorldMatrix_{};

    // モデルのローカル行列
    Matrix4x4 modelLocalMatrix_{};

    // Skeleton
    Skeleton skeleton_{};

    // ObjectごとのSkinCluster
    SkinCluster skinCluster_{};

    // -------------------------------------
    // Animation
    // -------------------------------------

    // 再生時間
    float animationTime_ = 0.0f;

    // 再生速度
    float animationSpeed_ = 1.0f;

    // 再生状態
    bool isAnimationPlaying_ = false;

    // ループ再生
    bool isAnimationLoop_ = true;

    // 1フレームの時間
    const float kAnimationDeltaTime_ = 1.0f / 60.0f;

    // WVP用GPUリソース
    Microsoft::WRL::ComPtr<ID3D12Resource>
        transformationMatrixResource_;

    // GPUに書き込むデータ
    TransformationMatrix* transformationMatrixData_ = nullptr;
};