#include "Game.h"
#include "SceneManager.h"
#include "TitleScene.h"
#include "GameScene.h"

#pragma warning(push)
#pragma warning(disable:4023)

#include <Windows.h>

#include "engine/audio/Audio.h"
#include "engine/io/Input.h"
#include "engine/3d/ParticleManager.h"
#include "engine/base/WinApp.h"
#include "engine/base/DirectXCommon.h"
#include "engine/base/Logger.h"
#include "engine/2d/SpriteCommon.h"
#include "engine/2d/TextureManager.h"
#include "engine/3d/Object3dCommon.h"
#include "engine/3d/ModelManager.h"
#include "engine/base/SrvManager.h"
#include "engine/base/ImGuiManager.h"
#include "engine/base/D3DResourceLeakChecker.h"
#include "engine/postEffect/RenderTexture.h"
#include "engine/postEffect/PostEffect.h"

#include <wrl.h>
#include <memory>

#include <d3d12.h>
#include <dbghelp.h>
#include <strsafe.h>

#pragma warning(pop)

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "Dbghelp.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "dinput8.lib")

// =====================================
// クラッシュダンプ
// =====================================
static LONG WINAPI ExportDump(EXCEPTION_POINTERS* exception) {
    SYSTEMTIME time;
    GetLocalTime(&time);

    wchar_t filePath[MAX_PATH] = { 0 };
    CreateDirectory(L"./Dumps", nullptr);

    StringCchPrintf(
        filePath,
        MAX_PATH,
        L"./Dumps/%04d-%02d%02d-%02d%02d%02d.dmp",
        time.wYear,
        time.wMonth,
        time.wDay,
        time.wHour,
        time.wMinute,
        time.wSecond
    );

    HANDLE dumpFileHandle = CreateFile(
        filePath,
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_WRITE | FILE_SHARE_READ,
        0,
        CREATE_ALWAYS,
        0,
        0
    );

    DWORD processId = GetCurrentProcessId();
    DWORD threadId = GetCurrentThreadId();

    MINIDUMP_EXCEPTION_INFORMATION minidumpInformation{};
    minidumpInformation.ThreadId = threadId;
    minidumpInformation.ExceptionPointers = exception;
    minidumpInformation.ClientPointers = TRUE;

    MiniDumpWriteDump(
        GetCurrentProcess(),
        processId,
        dumpFileHandle,
        MiniDumpNormal,
        &minidumpInformation,
        nullptr,
        nullptr
    );

    CloseHandle(dumpFileHandle);

    return EXCEPTION_EXECUTE_HANDLER;
}

// =====================================
// Gameクラスの内部データ
// =====================================
struct Game::Impl {
    D3DResourceLeakChecker leakChecker;
    Audio audio;

    std::unique_ptr<Input> input;

    WinApp winApp;

#ifdef _DEBUG
    Microsoft::WRL::ComPtr<ID3D12Debug1> debugController;
#endif

    DirectXCommon dxCommon;
    SrvManager srvManager;
    ImGuiManager imguiManager;

    // -------------------------------------
    // PostEffect
    // -------------------------------------

    // オフスクリーン描画
    RenderTexture renderTexture;

    // ポストエフェクト
    PostEffect postEffect;

    ParticleManager particleManager;

    TextureManager textureManager;

    Object3dCommon object3dCommon;
    ModelManager modelManager;

    SpriteCommon spriteCommon;

    bool isSpriteTextureUploadReleased = false;

    // シーン管理
    SceneManager sceneManager;

    // ゲーム全体
    void Initialize();
    void Update();
    void Draw();
    void Finalize();
};

// =====================================
// 初期化
// =====================================
void Game::Impl::Initialize() {
    CoInitializeEx(0, COINIT_MULTITHREADED);
    SetUnhandledExceptionFilter(ExportDump);

    input = std::make_unique<Input>();

    winApp.Initialize();

#ifdef _DEBUG
    if (SUCCEEDED(D3D12GetDebugInterface(
        IID_PPV_ARGS(debugController.GetAddressOf())
    ))) {
        debugController->EnableDebugLayer();
        debugController->SetEnableGPUBasedValidation(TRUE);
    }
#endif

    Logger::Initialize();

    dxCommon.Initialize(&winApp);
    srvManager.Initialize(&dxCommon);

    imguiManager.Initialize(
        &winApp,
        &dxCommon,
        &srvManager
    );

    ID3D12Device* device = dxCommon.GetDevice();

    input->Initialize(
        winApp.GetHInstance(),
        winApp.GetHwnd()
    );

#ifdef _DEBUG
    Microsoft::WRL::ComPtr<ID3D12InfoQueue> infoQueue;

    if (SUCCEEDED(device->QueryInterface(
        IID_PPV_ARGS(infoQueue.GetAddressOf())
    ))) {
        infoQueue->SetBreakOnSeverity(
            D3D12_MESSAGE_SEVERITY_CORRUPTION,
            true
        );

        infoQueue->SetBreakOnSeverity(
            D3D12_MESSAGE_SEVERITY_ERROR,
            true
        );

        infoQueue->SetBreakOnSeverity(
            D3D12_MESSAGE_SEVERITY_WARNING,
            true
        );

        D3D12_MESSAGE_ID denyIds[] = {
            D3D12_MESSAGE_ID_RESOURCE_BARRIER_MISMATCHING_COMMAND_LIST_TYPE
        };

        D3D12_MESSAGE_SEVERITY severities[] = {
            D3D12_MESSAGE_SEVERITY_INFO
        };

        D3D12_INFO_QUEUE_FILTER filter{};

        filter.DenyList.NumIDs = _countof(denyIds);
        filter.DenyList.pIDList = denyIds;

        filter.DenyList.NumSeverities = _countof(severities);
        filter.DenyList.pSeverityList = severities;

        infoQueue->PushStorageFilter(&filter);
        infoQueue.Reset();
    }
#endif

    // 音声
    audio.Initialize();

    // Particle
    particleManager.Initialize(
        &dxCommon,
        &srvManager
    );

    // TextureManager
    textureManager.Initialize(
        &dxCommon,
        &srvManager
    );

    // Object3dCommon
    object3dCommon.Initialize(
        &dxCommon
    );

    // ModelManager
    modelManager.Initialize(
        &dxCommon,
        &textureManager
    );

    // SpriteCommon
    spriteCommon.Initialize(
        &dxCommon
    );

    // ------------------------------------
    // シーン登録
    // ------------------------------------

    // タイトルシーン
    sceneManager.RegisterScene(
        SceneType::Title,
        std::make_unique<TitleScene>(input.get())
    );

    // ゲームプレイシーン
    sceneManager.RegisterScene(
        SceneType::Game,
        std::make_unique<GameScene>(
            input.get(),
            &dxCommon,
            &textureManager,
            &object3dCommon,
            &modelManager,
            &particleManager,
            &spriteCommon
        )
    );

    // 最初はタイトルシーン
    sceneManager.Initialize(SceneType::Title);

    // -------------------------------------
    // PostEffect
    // -------------------------------------

    // RenderTextureを初期化する
    renderTexture.Initialize(&dxCommon, &srvManager);

    // ポストエフェクトの初期化
    postEffect.Initialize(&dxCommon, &srvManager, &textureManager);
}

// =====================================
// 更新
// =====================================
void Game::Impl::Update() {

    // ウィンドウメッセージ処理
    if (winApp.ProcessMessage()) {
        return;
    }

    // ImGui開始
    imguiManager.Begin();

    // 入力更新
    input->Update();

    // 現在のシーンを更新
    sceneManager.Update();

    // ポストエフェクトを更新する
    postEffect.Update();

    // ImGui終了
    imguiManager.End();
}

/// <summary>
/// 描画処理
/// </summary>
void Game::Impl::Draw() {

    // 終了要求を確認する
    if (winApp.IsEndRequested()) {
        return;
    }

    // -------------------------------------
    // OffscreenRendering
    // -------------------------------------

    // RenderTextureへの描画を開始する
    renderTexture.PreDraw();

    // 現在のシーンを描画する
    sceneManager.Draw();

    // RenderTextureへの描画を終了する
    renderTexture.PostDraw();

    // -------------------------------------
    // PostEffect
    // -------------------------------------

    // バックバッファへの描画を開始する
    dxCommon.PreDraw(false);

    // 使用中のカメラを取得する
    Camera* camera = object3dCommon.GetDefaultCamera();

    // ポストエフェクトを描画する
    postEffect.Draw(renderTexture.GetSRVGPUHandle(), camera);

    // -------------------------------------
    // ImGui
    // -------------------------------------

    // ImGuiを描画する
    imguiManager.Draw();

    // -------------------------------------
    // 描画終了
    // -------------------------------------

    // 描画を終了する
    dxCommon.PostDraw();

    // 転送用Resourceを解放する
    if (!isSpriteTextureUploadReleased) {
        textureManager.ReleaseUploadResources();
        isSpriteTextureUploadReleased = true;
    }
}

// =====================================
// 終了処理
// =====================================
void Game::Impl::Finalize() {

    // Scene終了
    sceneManager.Finalize();

    // ParticleManager終了
    particleManager.Finalize();

    // ModelManager終了
    modelManager.Finalize();

    // Object3dCommon終了
    object3dCommon.Finalize();

    // TextureManager終了
    textureManager.Finalize();

    // ImGui終了
    imguiManager.Finalize();

    // -------------------------------------
    // PostEffect
    // -------------------------------------

    // PostEffectを解放する
    postEffect.Finalize();

    // RenderTextureを解放する
    renderTexture.Finalize();

    // SRV終了
    srvManager.Finalize();

    // DirectX終了
    dxCommon.Finalize();

#ifdef _DEBUG
    debugController.Reset();
#endif

    // Window終了
    winApp.Finalize();

    // Input終了
    input.reset();

    // Audio終了
    audio.Finalize();

    Logger::Finalize();

    CoUninitialize();
}

// =====================================
// Gameクラス本体
// =====================================
Game::Game()
    : impl_(std::make_unique<Impl>()) {}

Game::~Game() = default;

void Game::Initialize() {
    impl_->Initialize();
}

void Game::Update() {
    impl_->Update();
}

void Game::Draw() {
    impl_->Draw();
}

void Game::Finalize() {
    impl_->Finalize();
}

bool Game::IsEndRequested() const {
    return impl_->winApp.IsEndRequested();
}