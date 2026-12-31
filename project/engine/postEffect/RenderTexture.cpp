#include "engine/postEffect/RenderTexture.h"
#include "engine/base/DirectXCommon.h"
#include "engine/base/SrvManager.h"
#include "engine/base/WinApp.h"

#include <cassert>
#include <stdexcept>

/// <summary>
/// RenderTextureを初期化する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
/// <param name="srvManager">SRV管理クラス</param>
void RenderTexture::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager) {

    assert(dxCommon != nullptr);
    assert(srvManager != nullptr);

    // DirectX共通処理を保持する
    dxCommon_ = dxCommon;

    // Resourceを生成する
    CreateResource();

    // RTVとSRVを生成する
    CreateViews(srvManager);
}

/// <summary>
/// RenderTexture用Resourceを生成する
/// </summary>
void RenderTexture::CreateResource() {

    // -------------------------------------
    // Heap
    // -------------------------------------

    D3D12_HEAP_PROPERTIES heapProperties{};

    // GPU上にResourceを生成する
    heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;
    heapProperties.CreationNodeMask = 1;
    heapProperties.VisibleNodeMask = 1;

    // -------------------------------------
    // Resource
    // -------------------------------------

    D3D12_RESOURCE_DESC resourceDesc{};

    // 2Dテクスチャを設定する
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;

    // ウィンドウと同じ大きさにする
    resourceDesc.Width = WinApp::kClientWidth;
    resourceDesc.Height = WinApp::kClientHeight;

    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = kFormat;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;

    // 描画先として使用できるようにする
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    // -------------------------------------
    // ClearValue
    // -------------------------------------

    D3D12_CLEAR_VALUE clearValue{};

    // フォーマットを設定する
    clearValue.Format = kFormat;

    // クリア色を設定する
    clearValue.Color[0] = kClearColor[0];
    clearValue.Color[1] = kClearColor[1];
    clearValue.Color[2] = kClearColor[2];
    clearValue.Color[3] = kClearColor[3];

    // -------------------------------------
    // Resource生成
    // -------------------------------------

    // RenderTextureを生成する
    HRESULT hr = dxCommon_->GetDevice()->CreateCommittedResource(
        &heapProperties,
        D3D12_HEAP_FLAG_NONE,
        &resourceDesc,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        &clearValue,
        IID_PPV_ARGS(resource_.GetAddressOf())
    );

    // 生成結果を確認する
    if (FAILED(hr)) {
        throw std::runtime_error("RenderTexture Resource Create Failed");
    }

    // PIXで確認できるように名前を設定する
    resource_->SetName(L"RenderTexture");
}

/// <summary>
/// RTVとSRVを生成する
/// </summary>
/// <param name="srvManager">SRV管理クラス</param>
void RenderTexture::CreateViews(SrvManager* srvManager) {

    // -------------------------------------
    // RTV
    // -------------------------------------

    // RTVの設定
    D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
    rtvDesc.Format = kFormat;
    rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
    rtvDesc.Texture2D.MipSlice = 0;

    // RTVヒープの先頭を取得する
    rtvHandle_ = dxCommon_->GetRTVDescriptorHeap()->GetCPUDescriptorHandleForHeapStart();

    // バックバッファの次の番号を使用する
    rtvHandle_.ptr += static_cast<SIZE_T>(dxCommon_->GetDescriptorSizeRTV()) * DirectXCommon::kBackBufferCount;

    // RenderTexture用RTVを生成する
    dxCommon_->GetDevice()->CreateRenderTargetView(resource_.Get(), &rtvDesc, rtvHandle_);

    // -------------------------------------
    // SRV
    // -------------------------------------

    // SRVに空きがあるか確認する
    if (!srvManager->CanAllocate()) {
        throw std::runtime_error("RenderTexture SRV Allocate Failed");
    }

    // SRV番号を取得する
    srvIndex_ = srvManager->Allocate();

    // RenderTexture用SRVを生成する
    srvManager->CreateSRVForTexture2D(srvIndex_, resource_.Get(), kFormat, 1);

    // GPUハンドルを取得する
    srvGPUHandle_ = srvManager->GetGPUDescriptorHandle(srvIndex_);
}

/// <summary>
/// Resourceの状態を変更する
/// </summary>
/// <param name="before">変更前の状態</param>
/// <param name="after">変更後の状態</param>
void RenderTexture::TransitionResource(D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {

    // ResourceBarrierの設定
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;

    // 変更対象のResource
    barrier.Transition.pResource = resource_.Get();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    // 変更前と変更後の状態
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;

    // Resourceの状態を変更する
    dxCommon_->GetCommandList()->ResourceBarrier(1, &barrier);
}

/// <summary>
/// RenderTextureへの描画を開始する
/// </summary>
void RenderTexture::PreDraw() {

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    // RenderTextureを書き込み状態にする
    TransitionResource(
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_RENDER_TARGET
    );

    // -------------------------------------
    // RenderTarget
    // -------------------------------------

    // RenderTextureを描画先にする
    dxCommon_->SetRenderTarget(rtvHandle_, kClearColor, true);
}

/// <summary>
/// RenderTextureへの描画を終了する
/// </summary>
void RenderTexture::PostDraw() {

    // RenderTextureを読み込み状態にする
    TransitionResource(
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
    );
}

/// <summary>
/// RenderTextureを解放する
/// </summary>
void RenderTexture::Finalize() {

    // Resourceを解放する
    resource_.Reset();

    // DescriptorHandleを初期化する
    rtvHandle_ = {};
    srvGPUHandle_ = {};
    srvIndex_ = 0;

    // DirectX共通処理を解除する
    dxCommon_ = nullptr;
}