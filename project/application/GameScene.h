#pragma once

#include "application/BaseScene.h"

#include "engine/base/Math.h"
#include "engine/base/BlendMode.h"
#include "engine/3d/ParticleSystem.h"
#include "engine/3d/Object3d.h"
#include "engine/3d/Camera.h"
#include "engine/3d/DebugCamera.h"
#include "engine/2d/Sprite.h"
#include "engine/3d/Skybox.h"

#include <d3d12.h>
#include <wrl.h>

class Input;
class DirectXCommon;
class TextureManager;
class Object3dCommon;
class ModelManager;
class ParticleManager;
class SpriteCommon;
class Model;

// =====================================
// ゲームシーン
// =====================================
class GameScene final : public BaseScene {
public:

    // =====================================
    // コンストラクタ
    // =====================================
    GameScene(
        Input* input,
        DirectXCommon* dxCommon,
        TextureManager* textureManager,
        Object3dCommon* object3dCommon,
        ModelManager* modelManager,
        ParticleManager* particleManager,
        SpriteCommon* spriteCommon
    );

    // =====================================
    // 初期化
    // =====================================
    void Initialize() override;

    // =====================================
    // 更新
    // =====================================
    void Update() override;

    // =====================================
    // 描画
    // =====================================
    void Draw() override;

    // =====================================
    // 終了
    // =====================================
    void Finalize() override;

private:

    // -------------------------------------
    // 外部クラス
    // -------------------------------------

    Input* input_ = nullptr;
    DirectXCommon* dxCommon_ = nullptr;
    TextureManager* textureManager_ = nullptr;
    Object3dCommon* object3dCommon_ = nullptr;
    ModelManager* modelManager_ = nullptr;
    ParticleManager* particleManager_ = nullptr;
    SpriteCommon* spriteCommon_ = nullptr;

    // -------------------------------------
    // Camera
    // -------------------------------------

    DebugCamera debugCamera_;
    Camera camera_;

    bool useDebugCamera_ = true;

    Vector3 cameraPosition_{};
    Vector3 cameraRotation_{};

    // -------------------------------------
    // Object
    // -------------------------------------

    // 背景
    Skybox skybox_;

    // simpleSkinモデル
    Object3d simpleSkinObject_;

    // sneakWalkモデル
    Object3d sneakWalkObject_;

    // walkモデル
    Object3d walkObject_;

    // -------------------------------------
    // Particle
    // -------------------------------------

    Emitter emitter_{};

    bool useBillboard_ = true;
    bool useAccelerationField_ = true;

    Transform particleUVTransform_{};

    const float kDeltaTime_ = 1.0f / 60.0f;

    // -------------------------------------
    // Blend
    // -------------------------------------

    BlendMode blendMode_ = kBlendModeNormal;

    // -------------------------------------
    // Camera用GPUデータ
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> cameraResource_;
    CameraForGPU* cameraData_ = nullptr;

    // -------------------------------------
    // 平行光源
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource_;
    DirectionalLight* directionalLightData_ = nullptr;

    bool useDirectionalLight_ = true;
    float directionalLightIntensity_ = 1.0f;

    // -------------------------------------
    // 点光源
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> pointLightResource_;
    PointLight* pointLightData_ = nullptr;

    bool usePointLight_ = true;
    float pointLightIntensity_ = 1.0f;

    // -------------------------------------
    // スポットライト
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3D12Resource> spotLightResource_;
    SpotLight* spotLightData_ = nullptr;

    float spotLightAngle_ = 60.0f;
    float spotLightFalloffStartAngle_ = 30.0f;
};