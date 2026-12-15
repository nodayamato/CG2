#include "PrimitiveObject.h"

#include "PrimitiveGenerator.h"
#include "ModelManager.h"
#include "Model.h"
#include "Object3dCommon.h"

#include <cassert>
#include <string>
#include <utility>

// =====================================
// 三角形を初期化
// =====================================
void PrimitiveObject::InitializeTriangle(
    Object3dCommon* object3dCommon,
    ModelManager* modelManager,
    uint32_t textureIndex,
    float width,
    float height
) {
    assert(object3dCommon != nullptr);
    assert(modelManager != nullptr);

    // 三角形の頂点を生成する
    ModelData modelData =
        PrimitiveGenerator::CreateTriangle(width, height);

    // Model名を作る
    std::string modelName =
        "primitive_triangle_" +
        std::to_string(reinterpret_cast<uintptr_t>(this));

    // Modelを登録する
    model_ =
        modelManager->RegisterGeneratedModel(
            modelName,
            std::move(modelData),
            textureIndex
        );

    assert(model_ != nullptr);

    // Object3dを初期化する
    object_.Initialize(object3dCommon);
    object_.SetModel(model_);
}

// =====================================
// 四角形を初期化
// =====================================
void PrimitiveObject::InitializeQuad(
    Object3dCommon* object3dCommon,
    ModelManager* modelManager,
    uint32_t textureIndex,
    float width,
    float height
) {
    assert(object3dCommon != nullptr);
    assert(modelManager != nullptr);

    // 四角形の頂点を生成する
    ModelData modelData =
        PrimitiveGenerator::CreateQuad(width, height);

    // Model名を作る
    std::string modelName =
        "primitive_quad_" +
        std::to_string(reinterpret_cast<uintptr_t>(this));

    // Modelを登録する
    model_ =
        modelManager->RegisterGeneratedModel(
            modelName,
            std::move(modelData),
            textureIndex
        );

    assert(model_ != nullptr);

    // Object3dを初期化する
    object_.Initialize(object3dCommon);
    object_.SetModel(model_);
}

// =====================================
// ひし形を初期化
// =====================================
void PrimitiveObject::InitializeDiamond(
    Object3dCommon* object3dCommon,
    ModelManager* modelManager,
    uint32_t textureIndex,
    float width,
    float height
) {
    assert(object3dCommon != nullptr);
    assert(modelManager != nullptr);

    // ひし形の頂点を生成する
    ModelData modelData =
        PrimitiveGenerator::CreateDiamond(width, height);

    // Model名を作る
    std::string modelName =
        "primitive_diamond_" +
        std::to_string(reinterpret_cast<uintptr_t>(this));

    // Modelを登録する
    model_ =
        modelManager->RegisterGeneratedModel(
            modelName,
            std::move(modelData),
            textureIndex
        );

    assert(model_ != nullptr);

    // Object3dを初期化する
    object_.Initialize(object3dCommon);
    object_.SetModel(model_);
}

// =====================================
// 円を初期化
// =====================================
void PrimitiveObject::InitializeCircle(
    Object3dCommon* object3dCommon,
    ModelManager* modelManager,
    uint32_t textureIndex,
    float radius,
    uint32_t division
) {
    assert(object3dCommon != nullptr);
    assert(modelManager != nullptr);

    // 円の頂点を生成する
    ModelData modelData =
        PrimitiveGenerator::CreateCircle(radius, division);

    // Model名を作る
    std::string modelName =
        "primitive_circle_" +
        std::to_string(reinterpret_cast<uintptr_t>(this));

    // Modelを登録する
    model_ =
        modelManager->RegisterGeneratedModel(
            modelName,
            std::move(modelData),
            textureIndex
        );

    assert(model_ != nullptr);

    // Object3dを初期化する
    object_.Initialize(object3dCommon);
    object_.SetModel(model_);
}

// =====================================
// 球を初期化
// =====================================
void PrimitiveObject::InitializeSphere(
    Object3dCommon* object3dCommon,
    ModelManager* modelManager,
    uint32_t textureIndex,
    float radius,
    uint32_t subdivision
) {
    assert(object3dCommon != nullptr);
    assert(modelManager != nullptr);

    // 球の頂点を生成する
    ModelData modelData =
        PrimitiveGenerator::CreateSphere(
            radius,
            subdivision
        );

    // Model名を作る
    std::string modelName =
        "primitive_sphere_" +
        std::to_string(reinterpret_cast<uintptr_t>(this));

    // Modelを登録する
    model_ =
        modelManager->RegisterGeneratedModel(
            modelName,
            std::move(modelData),
            textureIndex
        );

    assert(model_ != nullptr);

    // Object3dを初期化する
    object_.Initialize(object3dCommon);
    object_.SetModel(model_);
}

// =====================================
// 円柱を初期化
// =====================================
void PrimitiveObject::InitializeCylinder(
    Object3dCommon* object3dCommon,
    ModelManager* modelManager,
    uint32_t textureIndex,
    float radius,
    float height,
    uint32_t division
) {
    assert(object3dCommon != nullptr);
    assert(modelManager != nullptr);

    // 円柱の頂点を生成する
    ModelData modelData =
        PrimitiveGenerator::CreateCylinder(
            radius,
            height,
            division
        );

    // Model名を作る
    std::string modelName =
        "primitive_cylinder_" +
        std::to_string(reinterpret_cast<uintptr_t>(this));

    // Modelを登録する
    model_ =
        modelManager->RegisterGeneratedModel(
            modelName,
            std::move(modelData),
            textureIndex
        );

    assert(model_ != nullptr);

    // Object3dを初期化する
    object_.Initialize(object3dCommon);
    object_.SetModel(model_);
}

// =====================================
// Ringを初期化
// =====================================
void PrimitiveObject::InitializeRing(
    Object3dCommon* object3dCommon,
    ModelManager* modelManager,
    uint32_t textureIndex,
    float outerRadius,
    float innerRadius,
    uint32_t division
) {
    assert(object3dCommon != nullptr);
    assert(modelManager != nullptr);

    // Ringの頂点を生成
    ModelData modelData =
        PrimitiveGenerator::CreateRing(
            outerRadius,
            innerRadius,
            division
        );

    // Model名を作る
    std::string modelName =
        "primitive_ring_" +
        std::to_string(
            reinterpret_cast<uintptr_t>(this)
        );

    // Modelを登録
    model_ =
        modelManager->RegisterGeneratedModel(
            modelName,
            std::move(modelData),
            textureIndex
        );

    assert(model_ != nullptr);

    // Object3dを初期化
    object_.Initialize(object3dCommon);
    object_.SetModel(model_);
}

// =====================================
// 更新
// =====================================
void PrimitiveObject::Update() {

    object_.Update();
}

// =====================================
// 描画
// =====================================
void PrimitiveObject::Draw() {

    object_.Draw();
}

// =====================================
// 終了
// =====================================
void PrimitiveObject::Finalize() {

    object_.Finalize();

    model_ = nullptr;
}

// =====================================
// 位置設定
// =====================================
void PrimitiveObject::SetPosition(
    const Vector3& position
) {
    object_.SetPosition(position);
}

// =====================================
// 回転設定
// =====================================
void PrimitiveObject::SetRotation(
    const Vector3& rotation
) {
    object_.SetRotation(rotation);
}

// =====================================
// 大きさ設定
// =====================================
void PrimitiveObject::SetScale(
    const Vector3& scale
) {
    object_.SetScale(scale);
}

// =====================================
// Model取得
// =====================================
Model* PrimitiveObject::GetModel() const {

    return model_;
}