#pragma once

#include "Object3d.h"

#include <cstdint>

class Object3dCommon;
class ModelManager;
class Model;

// =====================================
// プリミティブオブジェクト
// =====================================
class PrimitiveObject {
public:

    // =====================================
    // 三角形を初期化
    // =====================================
    void InitializeTriangle(
        Object3dCommon* object3dCommon,
        ModelManager* modelManager,
        uint32_t textureIndex,
        float width,
        float height
    );

    // =====================================
    // 四角形を初期化
    // =====================================
    void InitializeQuad(
        Object3dCommon* object3dCommon,
        ModelManager* modelManager,
        uint32_t textureIndex,
        float width,
        float height
    );

    // =====================================
    // ひし形を初期化
    // =====================================
    void InitializeDiamond(
        Object3dCommon* object3dCommon,
        ModelManager* modelManager,
        uint32_t textureIndex,
        float width,
        float height
    );

    // =====================================
    // 円を初期化
    // =====================================
    void InitializeCircle(
        Object3dCommon* object3dCommon,
        ModelManager* modelManager,
        uint32_t textureIndex,
        float radius,
        uint32_t division
    );

    // =====================================
    // 球を初期化
    // =====================================
    void InitializeSphere(
        Object3dCommon* object3dCommon,
        ModelManager* modelManager,
        uint32_t textureIndex,
        float radius,
        uint32_t subdivision
    );

    // =====================================
    // 円柱を初期化
    // =====================================
    void InitializeCylinder(
        Object3dCommon* object3dCommon,
        ModelManager* modelManager,
        uint32_t textureIndex,
        float radius,
        float height,
        uint32_t division
    );

    // =====================================
    // リングを初期化
    // =====================================
    void InitializeRing(
        Object3dCommon* object3dCommon,
        ModelManager* modelManager,
        uint32_t textureIndex,
        float outerRadius,
        float innerRadius,
        uint32_t division
    );

    // =====================================
    // 更新
    // =====================================
    void Update();

    // =====================================
    // 描画
    // =====================================
    void Draw();

    // =====================================
    // 終了
    // =====================================
    void Finalize();

    // =====================================
    // 位置設定
    // =====================================
    void SetPosition(const Vector3& position);

    // =====================================
    // 回転設定
    // =====================================
    void SetRotation(const Vector3& rotation);

    // =====================================
    // 大きさ設定
    // =====================================
    void SetScale(const Vector3& scale);

    // =====================================
    // Model取得
    // =====================================
    Model* GetModel() const;

private:

    // Model
    Model* model_ = nullptr;

    // 描画オブジェクト
    Object3d object_;
};