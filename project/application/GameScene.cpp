#include "application/GameScene.h"
#include "application/SceneManager.h"

#include "engine/io/Input.h"
#include "engine/base/DirectXCommon.h"
#include "engine/2d/TextureManager.h"
#include "engine/2d/SpriteCommon.h"
#include "engine/3d/Object3dCommon.h"
#include "engine/3d/ModelManager.h"
#include "engine/3d/Model.h"
#include "engine/3d/ParticleManager.h"
#include "engine/3d/SkeletonDebugDraw.h"

#include <cassert>
#include <cmath>
#include <numbers>

#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

// =====================================
// コンストラクタ
// =====================================
GameScene::GameScene(
    Input* input,
    DirectXCommon* dxCommon,
    TextureManager* textureManager,
    Object3dCommon* object3dCommon,
    ModelManager* modelManager,
    ParticleManager* particleManager,
    SpriteCommon* spriteCommon
)
    : input_(input),
    dxCommon_(dxCommon),
    textureManager_(textureManager),
    object3dCommon_(object3dCommon),
    modelManager_(modelManager),
    particleManager_(particleManager),
    spriteCommon_(spriteCommon) {}

// =====================================
// 初期化
// =====================================
void GameScene::Initialize() {

    assert(input_ != nullptr);
    assert(dxCommon_ != nullptr);
    assert(textureManager_ != nullptr);
    assert(object3dCommon_ != nullptr);
    assert(modelManager_ != nullptr);
    assert(particleManager_ != nullptr);
    assert(spriteCommon_ != nullptr);

    // -------------------------------------
    // Camera
    // -------------------------------------

    debugCamera_.Initialize();
    camera_.Initialize();

    useDebugCamera_ = true;

    cameraPosition_ = { 0.0f, 0.0f, -50.0f };
    cameraRotation_ = { 0.0f, 0.0f, 0.0f };

    object3dCommon_->SetDefaultCamera(&camera_);

    // -------------------------------------
    // Particle
    // -------------------------------------

    AccelerationField accelerationField{};

    accelerationField.acceleration = { 15.0f, 0.0f, 0.0f };
    accelerationField.area.min = { -1.0f, -1.0f, -1.0f };
    accelerationField.area.max = { 1.0f, 1.0f, 1.0f };

    particleManager_->SetAccelerationField(accelerationField);

    // Emitter初期化
    emitter_ = {};

    emitter_.transform.scale = { 1.0f, 1.0f, 1.0f };
    emitter_.transform.rotate = { 0.0f, 0.0f, 0.0f };
    emitter_.transform.translate = { 0.0f, 2.0f, 0.0f };

    emitter_.count = 1;
    emitter_.frequency = 0.5f;
    emitter_.frequencyTime = 0.0f;

    useBillboard_ = false;
    useAccelerationField_ = false;

    particleUVTransform_ = {
        { 1.0f, 1.0f, 1.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f }
    };

    uint32_t particleTextureIndex = textureManager_->LoadTexture("resources/gradationLine.png");

    particleManager_->SetTextureHandle(
        textureManager_->GetGPUHandle(particleTextureIndex)
    );

    // -------------------------------------
    // Camera用GPUデータ
    // -------------------------------------

    cameraResource_ = dxCommon_->CreateBufferResource(256);

    cameraResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&cameraData_)
    );

    cameraData_->worldPosition = debugCamera_.GetWorldPosition();
    cameraData_->padding = 0.0f;

    // -------------------------------------
    // 平行光源
    // -------------------------------------

    directionalLightResource_ =
        dxCommon_->CreateBufferResource(sizeof(DirectionalLight));

    directionalLightResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&directionalLightData_)
    );

    directionalLightData_->color = { 1.0f, 1.0f, 1.0f, 1.0f };
    directionalLightData_->direction = { 0.0f, -1.0f, 0.0f };
    directionalLightData_->intensity = 1.0f;

    // -------------------------------------
    // 点光源
    // -------------------------------------

    pointLightResource_ =
        dxCommon_->CreateBufferResource(sizeof(PointLight));

    pointLightResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&pointLightData_)
    );

    pointLightData_->color = { 1.0f, 1.0f, 1.0f, 1.0f };
    pointLightData_->position = { 0.0f, 2.0f, 0.0f };

    pointLightData_->intensity = 1.0f;
    pointLightData_->radius = 10.0f;
    pointLightData_->decay = 1.0f;

    pointLightData_->padding[0] = 0.0f;
    pointLightData_->padding[1] = 0.0f;

    // -------------------------------------
    // スポットライト
    // -------------------------------------

    spotLightResource_ =
        dxCommon_->CreateBufferResource(sizeof(SpotLight));

    spotLightResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&spotLightData_)
    );

    spotLightData_->color = { 1.0f, 1.0f, 1.0f, 1.0f };
    spotLightData_->position = { 2.0f, 1.25f, 0.0f };
    spotLightData_->intensity = 4.0f;
    spotLightData_->direction = { -1.0f, -1.0f, 0.0f };
    spotLightData_->distance = 7.0f;
    spotLightData_->decay = 2.0f;

    spotLightData_->cosAngle = std::cos(std::numbers::pi_v<float> / 3.0f);

    spotLightData_->cosFalloffStart = std::cos(std::numbers::pi_v<float> / 6.0f);

    spotLightData_->padding[0] = 0.0f;
    spotLightData_->padding[1] = 0.0f;

    spotLightAngle_ = 60.0f;
    spotLightFalloffStartAngle_ = 30.0f;

    useDirectionalLight_ = true;
    usePointLight_ = true;

    directionalLightIntensity_ = 1.0f;
    pointLightIntensity_ = 1.0f;

    // -------------------------------------
    // simpleSkin
    // -------------------------------------

    // モデルを読み込む
    Model* simpleSkinModel = modelManager_->LoadModel("resources/simpleSkin", "simpleSkin.gltf");
    assert(simpleSkinModel != nullptr);

    // 環境マップの映り込みを設定する
    simpleSkinModel->SetEnvironmentCoefficient(0.0f);

    // オブジェクトを初期化する
    simpleSkinObject_.Initialize(object3dCommon_);
    simpleSkinObject_.SetModel(simpleSkinModel);

    // 左側に配置する
    simpleSkinObject_.SetPosition({ -3.0f, 0.0f, 0.0f });
    simpleSkinObject_.SetRotation({ 0.0f, 3.14f, 0.0f });
    simpleSkinObject_.SetScale({ 1.0f, 1.0f, 1.0f });

    // アニメーションを再生する
    simpleSkinObject_.PlayAnimation(true);

    // -------------------------------------
    // sneakWalk
    // -------------------------------------

    // モデルを読み込む
    Model* sneakWalkModel = modelManager_->LoadModel("resources/human", "sneakWalk.gltf");
    assert(sneakWalkModel != nullptr);

    // 環境マップの映り込みを設定する
    sneakWalkModel->SetEnvironmentCoefficient(0.3f);

    // オブジェクトを初期化する
    sneakWalkObject_.Initialize(object3dCommon_);
    sneakWalkObject_.SetModel(sneakWalkModel);

    // 中央に配置する
    sneakWalkObject_.SetPosition({ 0.0f, 0.0f, 0.0f });
    sneakWalkObject_.SetRotation({ 0.0f, 3.14f, 0.0f });
    sneakWalkObject_.SetScale({ 1.0f, 1.0f, 1.0f });

    // アニメーションを再生する
    sneakWalkObject_.PlayAnimation(true);

    // -------------------------------------
    // walk
    // -------------------------------------

    // モデルを読み込む
    Model* walkModel = modelManager_->LoadModel("resources/human", "walk.gltf");
    assert(walkModel != nullptr);

    // 環境マップの映り込みを設定する
    walkModel->SetEnvironmentCoefficient(0.6f);

    // オブジェクトを初期化する
    walkObject_.Initialize(object3dCommon_);
    walkObject_.SetModel(walkModel);

    // 右側に配置する
    walkObject_.SetPosition({ 3.0f, 0.0f, 0.0f });
    walkObject_.SetRotation({ 0.0f, 3.14f, 0.0f });
    walkObject_.SetScale({ 1.0f, 1.0f, 1.0f });

    // アニメーションを再生する
    walkObject_.PlayAnimation(true);

    // -------------------------------------
    // Skybox
    // -------------------------------------

    // Skyboxを初期化する
    skybox_.Initialize(dxCommon_, textureManager_, "resources/rostock_laage_airport_4k.dds");

    // 初期行列を設定する
    skybox_.Update(camera_.GetViewMatrix(), camera_.GetProjectionMatrix());
}

// =====================================
// 更新
// =====================================
void GameScene::Update() {

    // Tキーでタイトルへ戻る
    if (input_->PushKey(DIK_T)) {
        sceneManager_->ChangeScene(SceneType::Title);
        return;
    }

    bool isImGuiUsingMouse = false;

#ifdef USE_IMGUI
    isImGuiUsingMouse = ImGui::GetIO().WantCaptureMouse;
#endif

    // -------------------------------------
    // Camera
    // -------------------------------------

    if (useDebugCamera_) {

        if (!isImGuiUsingMouse) {
            debugCamera_.Update(input_);
        }

        camera_.SetViewMatrix(
            debugCamera_.GetViewMatrix()
        );

    }
    else {

        camera_.SetTranslate(cameraPosition_);
        camera_.SetRotate(cameraRotation_);
        camera_.Update();
    }

    // DebugCameraを使用している場合
    if (useDebugCamera_) {

        // DebugCameraの座標を設定する
        cameraData_->worldPosition = debugCamera_.GetWorldPosition();
    }
    else {

        // 通常Cameraの座標を設定する
        cameraData_->worldPosition = camera_.GetTranslate();
    }

    Matrix4x4 viewMatrix = camera_.GetViewMatrix();

    Matrix4x4 projectionMatrix = camera_.GetProjectionMatrix();

    // Skyboxを更新する
    skybox_.Update(viewMatrix, projectionMatrix);

    // -------------------------------------
    // Object
    // -------------------------------------

    // simpleSkinを更新する
    simpleSkinObject_.Update(viewMatrix, projectionMatrix);

    // sneakWalkを更新する
    sneakWalkObject_.Update(viewMatrix, projectionMatrix);

    // walkを更新する
    walkObject_.Update(viewMatrix, projectionMatrix);

    // -------------------------------------
    // Billboard
    // -------------------------------------

    Matrix4x4 backToFrontMatrix = MakeRotateYMatrix(std::numbers::pi_v<float>);

    Matrix4x4 cameraMatrix = MakeIdentity4x4();

    cameraMatrix.m[0][0] = viewMatrix.m[0][0];
    cameraMatrix.m[0][1] = viewMatrix.m[1][0];
    cameraMatrix.m[0][2] = viewMatrix.m[2][0];

    cameraMatrix.m[1][0] = viewMatrix.m[0][1];
    cameraMatrix.m[1][1] = viewMatrix.m[1][1];
    cameraMatrix.m[1][2] = viewMatrix.m[2][1];

    cameraMatrix.m[2][0] = viewMatrix.m[0][2];
    cameraMatrix.m[2][1] = viewMatrix.m[1][2];
    cameraMatrix.m[2][2] = viewMatrix.m[2][2];

    Matrix4x4 billboardMatrix = Multiply(backToFrontMatrix, cameraMatrix);

    billboardMatrix.m[3][0] = 0.0f;
    billboardMatrix.m[3][1] = 0.0f;
    billboardMatrix.m[3][2] = 0.0f;

    Matrix4x4 viewProjectionMatrix = Multiply(viewMatrix, projectionMatrix);

    // -------------------------------------
    // Skeleton
    // -------------------------------------

    // simpleSkinのSkeletonを描画する
    DrawSkeletonDebug(simpleSkinObject_, viewProjectionMatrix, 0.15f);

    // sneakWalkのSkeletonを描画する
    DrawSkeletonDebug(sneakWalkObject_, viewProjectionMatrix, 0.025f);

    // walkのSkeletonを描画する
    DrawSkeletonDebug(walkObject_, viewProjectionMatrix, 0.025f);

    // -------------------------------------
    // Particle
    // -------------------------------------

    emitter_.frequencyTime += kDeltaTime_;

    if (emitter_.frequency <= emitter_.frequencyTime) {

        particleManager_->Emit(emitter_);

        emitter_.frequencyTime -=
            emitter_.frequency;
    }

    particleManager_->Update(
        viewProjectionMatrix,
        billboardMatrix,
        kDeltaTime_,
        useBillboard_,
        useAccelerationField_
    );

    // UVを移動
    particleUVTransform_.translate.x +=
        0.2f * kDeltaTime_;

    if (particleUVTransform_.translate.x >= 1.0f) {
        particleUVTransform_.translate.x -= 1.0f;
    }

    Matrix4x4 particleUVMatrix =
        MakeScaleMatrix(particleUVTransform_.scale);

    particleUVMatrix =
        Multiply(
            particleUVMatrix,
            MakeRotateZMatrix(
                particleUVTransform_.rotate.z
            )
        );

    particleUVMatrix =
        Multiply(
            particleUVMatrix,
            MakeTranslateMatrix(
                particleUVTransform_.translate
            )
        );

    particleManager_->SetUVTransform(
        particleUVMatrix
    );

#ifdef USE_IMGUI

    ImGui::Begin("Material");

    // Blend
    const char* blendModeNames[] = {
        "kBlendModeNone",
        "kBlendModeNormal",
        "kBlendModeAdd",
        "kBlendModeSub",
        "kBlendModeMul",
        "kBlendModeScreen"
    };

    int blendModeIndex = static_cast<int>(blendMode_);

    if (
        ImGui::Combo(
            "Blend",
            &blendModeIndex,
            blendModeNames,
            kCountOfBlendMode
        )
        ) {
        blendMode_ =
            static_cast<BlendMode>(
                blendModeIndex
                );
    }

    // 平行光源
    ImGui::ColorEdit4(
        "Light Color",
        &directionalLightData_->color.x
    );

    if (
        ImGui::DragFloat3(
            "Light Direction",
            &directionalLightData_->direction.x,
            0.01f
        )
        ) {
        directionalLightData_->direction =
            Normalize(
                directionalLightData_->direction
            );
    }

    ImGui::DragFloat(
        "DirectionalLight Intensity",
        &directionalLightIntensity_,
        0.01f,
        0.0f,
        10.0f
    );

    ImGui::Checkbox(
        "DirectionalLight",
        &useDirectionalLight_
    );

    // 点光源
    ImGui::ColorEdit4(
        "PointLight Color",
        &pointLightData_->color.x
    );

    ImGui::DragFloat3(
        "PointLight Position",
        &pointLightData_->position.x,
        0.01f,
        -10.0f,
        10.0f
    );

    ImGui::DragFloat(
        "PointLight Intensity",
        &pointLightIntensity_,
        0.01f,
        0.0f,
        10.0f
    );

    ImGui::DragFloat(
        "PointLight Radius",
        &pointLightData_->radius,
        0.1f,
        0.1f,
        100.0f
    );

    ImGui::DragFloat(
        "PointLight Decay",
        &pointLightData_->decay,
        0.01f,
        0.1f,
        10.0f
    );

    ImGui::Checkbox(
        "PointLight",
        &usePointLight_
    );

    // スポットライト
    ImGui::ColorEdit4(
        "SpotLight Color",
        &spotLightData_->color.x
    );

    ImGui::DragFloat3(
        "SpotLight Position",
        &spotLightData_->position.x,
        0.01f,
        -20.0f,
        20.0f
    );

    if (
        ImGui::DragFloat3(
            "SpotLight Direction",
            &spotLightData_->direction.x,
            0.01f
        )
        ) {
        spotLightData_->direction =
            Normalize(
                spotLightData_->direction
            );
    }

    ImGui::DragFloat(
        "SpotLight Intensity",
        &spotLightData_->intensity,
        0.01f,
        0.0f,
        10.0f
    );

    ImGui::DragFloat(
        "SpotLight Distance",
        &spotLightData_->distance,
        0.1f,
        0.1f,
        100.0f
    );

    ImGui::DragFloat(
        "SpotLight Decay",
        &spotLightData_->decay,
        0.01f,
        0.1f,
        10.0f
    );

    ImGui::DragFloat(
        "SpotLight Angle",
        &spotLightAngle_,
        1.0f,
        1.0f,
        179.0f
    );

    ImGui::DragFloat(
        "SpotLight FalloffStart",
        &spotLightFalloffStartAngle_,
        1.0f,
        0.0f,
        spotLightAngle_ - 0.1f
    );

    spotLightData_->cosAngle =
        std::cos(
            spotLightAngle_ *
            std::numbers::pi_v<float> /
            180.0f
        );

    spotLightData_->cosFalloffStart =
        std::cos(
            spotLightFalloffStartAngle_ *
            std::numbers::pi_v<float> /
            180.0f
        );

    // -------------------------------------
    // EnvironmentMap
    // -------------------------------------

    ImGui::SeparatorText("Environment Map");

    // simpleSkinのMaterialを取得する
    Material* simpleSkinMaterial = simpleSkinObject_.GetModel()->GetMaterialData();

    // simpleSkinの映り込みを変更する
    ImGui::SliderFloat("SimpleSkin Environment", &simpleSkinMaterial->environmentCoefficient, 0.0f, 1.0f);

    // sneakWalkのMaterialを取得する
    Material* sneakWalkMaterial = sneakWalkObject_.GetModel()->GetMaterialData();

    // sneakWalkの映り込みを変更する
    ImGui::SliderFloat("SneakWalk Environment", &sneakWalkMaterial->environmentCoefficient, 0.0f, 1.0f);

    // walkのMaterialを取得する
    Material* walkMaterial = walkObject_.GetModel()->GetMaterialData();

    // walkの映り込みを変更する
    ImGui::SliderFloat("Walk Environment", &walkMaterial->environmentCoefficient, 0.0f, 1.0f);

    // Camera
    ImGui::SeparatorText("Camera");

    ImGui::Checkbox(
        "Use DebugCamera",
        &useDebugCamera_
    );

    if (!useDebugCamera_) {

        ImGui::DragFloat3(
            "Camera Position",
            &cameraPosition_.x,
            0.1f
        );

        ImGui::DragFloat3(
            "Camera Rotation",
            &cameraRotation_.x,
            0.01f
        );
    }

    ImGui::End();

#endif

    // ライト有効・無効
    directionalLightData_->intensity =
        useDirectionalLight_
        ? directionalLightIntensity_
        : 0.0f;

    pointLightData_->intensity =
        usePointLight_
        ? pointLightIntensity_
        : 0.0f;
}

/// <summary>
/// ゲームシーンを描画する
/// </summary>
void GameScene::Draw() {

    // -------------------------------------
    // Skybox
    // -------------------------------------

    // 背景を描画する
    skybox_.Draw();

    // -------------------------------------
    // Object3d共通設定
    // -------------------------------------

    // 3D描画設定に切り替える
    object3dCommon_->CommonDraw(blendMode_);

    // コマンドリストを取得する
    ID3D12GraphicsCommandList* commandList = dxCommon_->GetCommandList();

    // -------------------------------------
    // Lighting
    // -------------------------------------

    // 平行光源
    commandList->SetGraphicsRootConstantBufferView(3, directionalLightResource_->GetGPUVirtualAddress());

    // Camera
    commandList->SetGraphicsRootConstantBufferView(4, cameraResource_->GetGPUVirtualAddress());

    // 点光源
    commandList->SetGraphicsRootConstantBufferView(5, pointLightResource_->GetGPUVirtualAddress());

    // スポットライト
    commandList->SetGraphicsRootConstantBufferView(6, spotLightResource_->GetGPUVirtualAddress());

    // -------------------------------------
    // EnvironmentMap
    // -------------------------------------

    // Skyboxのテクスチャ番号を取得する
    uint32_t environmentTextureIndex = skybox_.GetTextureIndex();

    // CubemapのGPUハンドルを取得する
    D3D12_GPU_DESCRIPTOR_HANDLE environmentTextureHandle = textureManager_->GetGPUHandle(environmentTextureIndex);

    // 環境マップを設定する
    commandList->SetGraphicsRootDescriptorTable(8, environmentTextureHandle);

    // -------------------------------------
    // Object描画
    // -------------------------------------

    // simpleSkinを描画する
    simpleSkinObject_.Draw();

    // sneakWalkを描画する
    sneakWalkObject_.Draw();

    // walkを描画する
    walkObject_.Draw();

    // -------------------------------------
    // Particle
    // -------------------------------------

    // パーティクル描画
    //particleManager_->Draw();
}

// =====================================
// 終了
// =====================================
void GameScene::Finalize() {

    // Skyboxを解放する
    skybox_.Finalize();

    // simpleSkinを解放する
    simpleSkinObject_.Finalize();

    // sneakWalkを解放する
    sneakWalkObject_.Finalize();

    // walkを解放する
    walkObject_.Finalize();

    // GPU参照を解除
    cameraData_ = nullptr;
    directionalLightData_ = nullptr;
    pointLightData_ = nullptr;
    spotLightData_ = nullptr;

    // GPUリソースを解放
    cameraResource_.Reset();
    directionalLightResource_.Reset();
    pointLightResource_.Reset();
    spotLightResource_.Reset();
}