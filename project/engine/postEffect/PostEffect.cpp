#include "engine/postEffect/PostEffect.h"

#include "engine/base/DirectXCommon.h"
#include "engine/base/SrvManager.h"
#include "engine/2d/TextureManager.h"
#include "engine/3d/Camera.h"

#include "externals/DirectXTex/d3dx12.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

#include <cassert>
#include <filesystem>
#include <stdexcept>

/// <summary>
/// ポストエフェクトを初期化する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
/// <param name="srvManager">SRV管理クラス</param>
/// <param name="textureManager">テクスチャ管理クラス</param>
void PostEffect::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager, TextureManager* textureManager) {

    assert(dxCommon != nullptr);
    assert(srvManager != nullptr);
    assert(textureManager != nullptr);

    // DirectX共通処理を保持する
    dxCommon_ = dxCommon;

    // RootSignatureを生成する
    CreateRootSignature();

    // PipelineStateを生成する
    CreatePipelineStates();

    // Resourceを生成する
    CreateResources();

    // 深度テクスチャ用SRVを生成する
    CreateDepthSRV(srvManager);

    // Dissolve用マスクを読み込む
    LoadDissolveMask(textureManager);

    // 通常描画に設定する
    mode_ = Mode::CopyImage;

    // 自動再生を停止する
    isDissolvePlaying_ = false;
}

/// <summary>
/// RootSignatureを生成する
/// </summary>
void PostEffect::CreateRootSignature() {

    // -------------------------------------
    // DescriptorRange
    // -------------------------------------

    D3D12_DESCRIPTOR_RANGE descriptorRanges[2]{};

    // 描画テクスチャ用SRV
    descriptorRanges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    descriptorRanges[0].NumDescriptors = 1;
    descriptorRanges[0].BaseShaderRegister = 0;
    descriptorRanges[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    // 深度・マスクテクスチャ用SRV
    descriptorRanges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    descriptorRanges[1].NumDescriptors = 1;
    descriptorRanges[1].BaseShaderRegister = 1;
    descriptorRanges[1].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    // -------------------------------------
    // RootParameter
    // -------------------------------------

    D3D12_ROOT_PARAMETER rootParameters[3]{};

    // 描画テクスチャ
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[0].DescriptorTable.NumDescriptorRanges = 1;
    rootParameters[0].DescriptorTable.pDescriptorRanges = &descriptorRanges[0];

    // エフェクトのパラメータ
    rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[1].Descriptor.ShaderRegister = 0;

    // 深度・マスクテクスチャ
    rootParameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rootParameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[2].DescriptorTable.NumDescriptorRanges = 1;
    rootParameters[2].DescriptorTable.pDescriptorRanges = &descriptorRanges[1];

    // -------------------------------------
    // Sampler
    // -------------------------------------

    D3D12_STATIC_SAMPLER_DESC samplers[2]{};

    // 線形補間を使用する
    samplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;

    // テクスチャの端で座標を固定する
    samplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;

    samplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samplers[0].MaxAnisotropy = 1;
    samplers[0].MinLOD = 0.0f;
    samplers[0].MaxLOD = D3D12_FLOAT32_MAX;
    samplers[0].ShaderRegister = 0;
    samplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // 深度用のSamplerを設定する
    samplers[1] = samplers[0];
    samplers[1].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samplers[1].ShaderRegister = 1;

    // -------------------------------------
    // RootSignature
    // -------------------------------------

    D3D12_ROOT_SIGNATURE_DESC rootDesc{};

    rootDesc.NumParameters = _countof(rootParameters);
    rootDesc.pParameters = rootParameters;
    rootDesc.NumStaticSamplers = _countof(samplers);
    rootDesc.pStaticSamplers = samplers;
    rootDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    // Blobを用意する
    Microsoft::WRL::ComPtr<ID3DBlob> signatureBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> errorBlob;

    // RootSignatureをシリアライズする
    HRESULT hr = D3D12SerializeRootSignature(
        &rootDesc,
        D3D_ROOT_SIGNATURE_VERSION_1,
        signatureBlob.GetAddressOf(),
        errorBlob.GetAddressOf()
    );

    if (FAILED(hr)) {
        throw std::runtime_error("PostEffect RootSignature Serialize Failed");
    }

    // RootSignatureを生成する
    hr = dxCommon_->GetDevice()->CreateRootSignature(
        0,
        signatureBlob->GetBufferPointer(),
        signatureBlob->GetBufferSize(),
        IID_PPV_ARGS(rootSignature_.GetAddressOf())
    );

    if (FAILED(hr)) {
        throw std::runtime_error("PostEffect RootSignature Create Failed");
    }
}

/// <summary>
/// PipelineStateを生成する
/// </summary>
void PostEffect::CreatePipelineStates() {

    // -------------------------------------
    // Shader
    // -------------------------------------

    // 共通のVertexShader
    const wchar_t* vsPath = L"resources/shaders/postEffect/Fullscreen.VS.hlsl";

    // 各エフェクトのPixelShader
    const wchar_t* psPaths[] = {
        L"resources/shaders/postEffect/CopyImage.PS.hlsl",
        L"resources/shaders/postEffect/Grayscale.PS.hlsl",
        L"resources/shaders/postEffect/Sepia.PS.hlsl",
        L"resources/shaders/postEffect/Vignette.PS.hlsl",
        L"resources/shaders/postEffect/BoxFilter.PS.hlsl",
        L"resources/shaders/postEffect/GaussianFilter.PS.hlsl",
        L"resources/shaders/postEffect/LuminanceBasedOutline.PS.hlsl",
        L"resources/shaders/postEffect/DepthBasedOutline.PS.hlsl",
        L"resources/shaders/postEffect/RadialBlur.PS.hlsl",
        L"resources/shaders/postEffect/Dissolve.PS.hlsl"
    };

    // エフェクトの数を確認する
    static_assert(_countof(psPaths) == static_cast<std::size_t>(Mode::Count));

    // VertexShaderをコンパイルする
    auto vertexShader = dxCommon_->CompileShader(vsPath, L"vs_6_0");

    if (vertexShader == nullptr) {
        throw std::runtime_error("PostEffect VertexShader Compile Failed");
    }

    // -------------------------------------
    // BlendState
    // -------------------------------------

    D3D12_BLEND_DESC blendDesc = CD3DX12_BLEND_DESC(D3D12_DEFAULT);

    // ブレンドを無効にする
    blendDesc.RenderTarget[0].BlendEnable = FALSE;

    // -------------------------------------
    // RasterizerState
    // -------------------------------------

    D3D12_RASTERIZER_DESC rasterizerDesc = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);

    // カリングを無効にする
    rasterizerDesc.CullMode = D3D12_CULL_MODE_NONE;

    // -------------------------------------
    // DepthStencilState
    // -------------------------------------

    D3D12_DEPTH_STENCIL_DESC depthStencilDesc = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);

    // 深度テストを無効にする
    depthStencilDesc.DepthEnable = FALSE;
    depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    depthStencilDesc.StencilEnable = FALSE;

    // -------------------------------------
    // PipelineState
    // -------------------------------------

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineDesc{};

    // RootSignature
    pipelineDesc.pRootSignature = rootSignature_.Get();

    // 頂点データを使用しない
    pipelineDesc.InputLayout.pInputElementDescs = nullptr;
    pipelineDesc.InputLayout.NumElements = 0;

    // VertexShaderを設定する
    pipelineDesc.VS = {
        vertexShader->GetBufferPointer(),
        vertexShader->GetBufferSize()
    };

    // 各Stateを設定する
    pipelineDesc.BlendState = blendDesc;
    pipelineDesc.RasterizerState = rasterizerDesc;
    pipelineDesc.DepthStencilState = depthStencilDesc;

    // RenderTargetを設定する
    pipelineDesc.NumRenderTargets = 1;
    pipelineDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    // 深度バッファを使用しない
    pipelineDesc.DSVFormat = DXGI_FORMAT_UNKNOWN;

    // 三角形を使用する
    pipelineDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

    // サンプリングを設定する
    pipelineDesc.SampleDesc.Count = 1;
    pipelineDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    // 各エフェクトのPipelineStateを生成する
    for (std::size_t i = 0; i < pipelineStates_.size(); ++i) {

        // PixelShaderをコンパイルする
        auto pixelShader = dxCommon_->CompileShader(psPaths[i], L"ps_6_0");

        if (pixelShader == nullptr) {
            throw std::runtime_error("PostEffect PixelShader Compile Failed");
        }

        // PixelShaderを設定する
        pipelineDesc.PS = {
            pixelShader->GetBufferPointer(),
            pixelShader->GetBufferSize()
        };

        // PipelineStateを生成する
        HRESULT hr = dxCommon_->GetDevice()->CreateGraphicsPipelineState(
            &pipelineDesc,
            IID_PPV_ARGS(pipelineStates_[i].GetAddressOf())
        );

        if (FAILED(hr)) {
            throw std::runtime_error("PostEffect PipelineState Create Failed");
        }
    }
}

/// <summary>
/// パラメータ用Resourceを生成する
/// </summary>
/// <typeparam name="T">パラメータの型</typeparam>
/// <param name="resource">Resource</param>
/// <param name="data">パラメータ</param>
/// <param name="name">Resourceの名前</param>
template<typename T>
void PostEffect::CreateParameterResource(Microsoft::WRL::ComPtr<ID3D12Resource>& resource, T*& data, const wchar_t* name) {

    // ConstantBufferのアライメント
    constexpr std::size_t alignment = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;

    // 256バイト単位に調整する
    constexpr std::size_t size = (sizeof(T) + alignment - 1) / alignment * alignment;

    // Resourceを生成する
    resource = dxCommon_->CreateBufferResource(size);

    if (resource == nullptr) {
        throw std::runtime_error("PostEffect Resource Create Failed");
    }

    // -------------------------------------
    // Map
    // -------------------------------------

    void* mappedData = nullptr;

    // CPUから読み込まない
    D3D12_RANGE readRange{ 0, 0 };

    // ResourceをMapする
    HRESULT hr = resource->Map(0, &readRange, &mappedData);

    if (FAILED(hr)) {
        throw std::runtime_error("PostEffect Resource Map Failed");
    }

    // パラメータを取得する
    data = static_cast<T*>(mappedData);

    // 初期値を設定する
    *data = T{};

    // Resourceに名前を設定する
    resource->SetName(name);
}

/// <summary>
/// 各エフェクトのResourceを生成する
/// </summary>
void PostEffect::CreateResources() {

    // パラメータのサイズを確認する
    static_assert(sizeof(VignetteParameter) == 16);
    static_assert(sizeof(BoxFilterParameter) == 16);
    static_assert(sizeof(GaussianFilterParameter) == 16);
    static_assert(sizeof(LuminanceOutlineParameter) == 16);
    static_assert(sizeof(DepthOutlineParameter) == 80);
    static_assert(sizeof(RadialBlurParameter) == 16);
    static_assert(sizeof(DissolveParameter) == 32);

    // Vignette
    CreateParameterResource(vignetteResource_, vignetteData_, L"Vignette Parameter");

    // BoxFilter
    CreateParameterResource(boxFilterResource_, boxFilterData_, L"BoxFilter Parameter");

    // GaussianFilter
    CreateParameterResource(gaussianFilterResource_, gaussianFilterData_, L"GaussianFilter Parameter");

    // LuminanceBasedOutline
    CreateParameterResource(luminanceOutlineResource_, luminanceOutlineData_, L"LuminanceOutline Parameter");

    // DepthBasedOutline
    CreateParameterResource(depthOutlineResource_, depthOutlineData_, L"DepthOutline Parameter");

    // RadialBlur
    CreateParameterResource(radialBlurResource_, radialBlurData_, L"RadialBlur Parameter");

    // Dissolve
    CreateParameterResource(dissolveResource_, dissolveData_, L"Dissolve Parameter");
}

/// <summary>
/// 深度テクスチャ用SRVを生成する
/// </summary>
/// <param name="srvManager">SRV管理クラス</param>
void PostEffect::CreateDepthSRV(SrvManager* srvManager) {

    // SRVを確保できるか確認する
    if (!srvManager->CanAllocate()) {
        throw std::runtime_error("PostEffect Depth SRV Allocate Failed");
    }

    // 深度Resourceを取得する
    ID3D12Resource* depthResource = dxCommon_->GetDepthStencilResource();

    if (depthResource == nullptr) {
        throw std::runtime_error("Depth Resource Not Found");
    }

    // SRV番号を確保する
    depthSrvIndex_ = srvManager->Allocate();

    // 深度テクスチャ用SRVを生成する
    srvManager->CreateSRVForTexture2D(
        depthSrvIndex_,
        depthResource,
        DXGI_FORMAT_R24_UNORM_X8_TYPELESS,
        1
    );

    // GPUハンドルを取得する
    depthSrvGPUHandle_ = srvManager->GetGPUDescriptorHandle(depthSrvIndex_);
}

/// <summary>
/// 深度Resourceの状態を変更する
/// </summary>
/// <param name="before">変更前の状態</param>
/// <param name="after">変更後の状態</param>
void PostEffect::TransitionDepthResource(D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {

    D3D12_RESOURCE_BARRIER barrier{};

    // ResourceBarrierを設定する
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;

    // 深度Resourceを設定する
    barrier.Transition.pResource = dxCommon_->GetDepthStencilResource();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    // Resourceの状態を設定する
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;

    // Resourceの状態を変更する
    dxCommon_->GetCommandList()->ResourceBarrier(1, &barrier);
}

/// <summary>
/// Dissolve用マスクを読み込む
/// </summary>
/// <param name="textureManager">テクスチャ管理クラス</param>
void PostEffect::LoadDissolveMask(TextureManager* textureManager) {

    // マスク画像のパス
    const char* filePath = "resources/noise0.png";

    // ファイルが存在するか確認する
    if (!std::filesystem::exists(filePath)) {
        dissolveMaskGPUHandle_ = {};
        return;
    }

    // マスクテクスチャを読み込む
    uint32_t textureIndex = textureManager->LoadTexture(filePath);

    // GPUハンドルを取得する
    dissolveMaskGPUHandle_ = textureManager->GetGPUHandle(textureIndex);
}

/// <summary>
/// ポストエフェクトを更新する
/// </summary>
/// <param name="deltaTime">経過時間</param>
void PostEffect::Update(float deltaTime) {

    // -------------------------------------
    // Dissolveの自動再生
    // -------------------------------------

    if (mode_ == Mode::Dissolve && isDissolvePlaying_) {

        // 閾値を増加させる
        dissolveData_->threshold += dissolveSpeed_ * deltaTime;

        // 完全に消えたら停止する
        if (dissolveData_->threshold >= 1.0f) {
            dissolveData_->threshold = 1.0f;
            isDissolvePlaying_ = false;
        }
    }

#ifdef USE_IMGUI

    if (ImGui::Begin("PostEffect")) {

        // -------------------------------------
        // エフェクト切り替え
        // -------------------------------------

        const char* modeNames[] = {
            "CopyImage",
            "Grayscale",
            "Sepia",
            "Vignette",
            "BoxFilter",
            "GaussianFilter",
            "LuminanceBasedOutline",
            "DepthBasedOutline",
            "RadialBlur",
            "Dissolve"
        };

        // エフェクトの数を確認する
        static_assert(IM_ARRAYSIZE(modeNames) == static_cast<int>(Mode::Count));

        // 現在のエフェクトを取得する
        int currentMode = static_cast<int>(mode_);

        // エフェクトを変更する
        if (ImGui::Combo("Mode", &currentMode, modeNames, IM_ARRAYSIZE(modeNames))) {
            SetMode(static_cast<Mode>(currentMode));
        }

        ImGui::Separator();

        // -------------------------------------
        // Vignette
        // -------------------------------------

        if (mode_ == Mode::Vignette) {

            // 周辺減光の範囲
            ImGui::SliderFloat("Scale", &vignetteData_->scale, 1.0f, 64.0f);

            // 周辺減光の強さ
            ImGui::SliderFloat("Power", &vignetteData_->power, 0.1f, 4.0f);

            if (ImGui::Button("Reset")) {
                *vignetteData_ = VignetteParameter{};
            }
        }

        // -------------------------------------
        // BoxFilter
        // -------------------------------------

        if (mode_ == Mode::BoxFilter) {

            // サンプリング範囲
            ImGui::SliderInt("K", &boxFilterData_->k, 1, 2);

            // Kernelのサイズを計算する
            int kernelSize = boxFilterData_->k * 2 + 1;

            ImGui::Text("Kernel : %d x %d", kernelSize, kernelSize);
            ImGui::Text("Samples : %d", kernelSize * kernelSize);

            if (ImGui::Button("Reset")) {
                *boxFilterData_ = BoxFilterParameter{};
            }
        }

        // -------------------------------------
        // GaussianFilter
        // -------------------------------------

        if (mode_ == Mode::GaussianFilter) {

            // ぼかしの強さ
            ImGui::SliderFloat("Sigma", &gaussianFilterData_->sigma, 0.1f, 5.0f);

            ImGui::Text("Kernel : 3 x 3");
            ImGui::Text("Samples : 9");

            if (ImGui::Button("Reset")) {
                *gaussianFilterData_ = GaussianFilterParameter{};
            }
        }

        // -------------------------------------
        // LuminanceBasedOutline
        // -------------------------------------

        if (mode_ == Mode::LuminanceBasedOutline) {

            // 輪郭の強さ
            ImGui::SliderFloat("Strength", &luminanceOutlineData_->strength, 0.0f, 20.0f);

            // 輪郭のみ表示する
            bool showEdge = luminanceOutlineData_->showEdge != 0;

            if (ImGui::Checkbox("Show Edge", &showEdge)) {
                luminanceOutlineData_->showEdge = showEdge ? 1 : 0;
            }

            if (ImGui::Button("Reset")) {
                *luminanceOutlineData_ = LuminanceOutlineParameter{};
            }
        }

        // -------------------------------------
        // DepthBasedOutline
        // -------------------------------------

        if (mode_ == Mode::DepthBasedOutline) {

            // 輪郭の強さ
            ImGui::SliderFloat("Strength", &depthOutlineData_->strength, 0.0f, 10.0f);

            // 輪郭のみ表示する
            bool showEdge = depthOutlineData_->showEdge != 0;

            if (ImGui::Checkbox("Show Edge", &showEdge)) {
                depthOutlineData_->showEdge = showEdge ? 1 : 0;
            }

            if (ImGui::Button("Reset")) {
                *depthOutlineData_ = DepthOutlineParameter{};
            }
        }

        // -------------------------------------
        // RadialBlur
        // -------------------------------------

        if (mode_ == Mode::RadialBlur) {

            // ぼかしの中心座標
            ImGui::SliderFloat2("Center", radialBlurData_->center, 0.0f, 1.0f);

            // ぼかしの幅
            ImGui::SliderFloat("Blur Width", &radialBlurData_->blurWidth, 0.0f, 0.1f, "%.3f");

            // サンプリング回数
            ImGui::SliderInt("Sample Count", &radialBlurData_->numSamples, 1, 32);

            if (ImGui::Button("Reset")) {
                *radialBlurData_ = RadialBlurParameter{};
            }
        }

        // -------------------------------------
        // Dissolve
        // -------------------------------------

        if (mode_ == Mode::Dissolve) {

            // マスク画像の読み込みを確認する
            if (dissolveMaskGPUHandle_.ptr == 0) {
                ImGui::Text("noise0.png not found");
            }

            // 消える範囲
            ImGui::SliderFloat("Threshold", &dissolveData_->threshold, 0.0f, 1.0f);

            // 境界の色
            ImGui::ColorEdit3("Edge Color", dissolveData_->edgeColor);

            // 境界の検出範囲
            ImGui::SliderFloat("Edge Range", &dissolveData_->edgeRange, 0.0f, 0.2f, "%.3f");

            ImGui::Separator();

            // 消える速度
            ImGui::SliderFloat("Speed", &dissolveSpeed_, 0.01f, 2.0f);

            // 自動再生を開始する
            if (ImGui::Button("Play")) {
                dissolveData_->threshold = 0.0f;
                isDissolvePlaying_ = true;
            }

            ImGui::SameLine();

            // 自動再生を停止する
            if (ImGui::Button("Stop")) {
                isDissolvePlaying_ = false;
            }

            ImGui::SameLine();

            // 初期値に戻す
            if (ImGui::Button("Reset")) {
                *dissolveData_ = DissolveParameter{};
                dissolveSpeed_ = 0.25f;
                isDissolvePlaying_ = false;
            }
        }
    }

    ImGui::End();

#endif
}

/// <summary>
/// ポストエフェクトを描画する
/// </summary>
/// <param name="srvHandle">描画するテクスチャ</param>
/// <param name="camera">カメラ</param>
void PostEffect::Draw(D3D12_GPU_DESCRIPTOR_HANDLE srvHandle, Camera* camera) {

    // CommandListを取得する
    auto* commandList = dxCommon_->GetCommandList();

    // 描画するエフェクト
    Mode drawMode = mode_;

    // カメラがない場合は通常描画にする
    if (drawMode == Mode::DepthBasedOutline && camera == nullptr) {
        drawMode = Mode::CopyImage;
    }

    // マスクがない場合は通常描画にする
    if (drawMode == Mode::Dissolve && dissolveMaskGPUHandle_.ptr == 0) {
        drawMode = Mode::CopyImage;
    }

    // 深度を使用するか確認する
    bool useDepth = drawMode == Mode::DepthBasedOutline;

    // -------------------------------------
    // DepthBasedOutline
    // -------------------------------------

    if (useDepth) {

        // 射影行列の逆行列を計算する
        depthOutlineData_->projectionInverse = Inverse(camera->GetProjectionMatrix());

        // 深度Resourceを読み込み状態にする
        TransitionDepthResource(
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
        );
    }

    // -------------------------------------
    // 描画設定
    // -------------------------------------

    // DescriptorHeapを設定する
    ID3D12DescriptorHeap* heaps[] = {
        dxCommon_->GetSRVDescriptorHeap()
    };

    commandList->SetDescriptorHeaps(1, heaps);

    // RootSignatureを設定する
    commandList->SetGraphicsRootSignature(rootSignature_.Get());

    // PipelineStateを設定する
    commandList->SetPipelineState(pipelineStates_[static_cast<std::size_t>(drawMode)].Get());

    // 三角形を使用する
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // 描画テクスチャを設定する
    commandList->SetGraphicsRootDescriptorTable(0, srvHandle);

    // -------------------------------------
    // ConstantBuffer
    // -------------------------------------

    // 使用するResource
    ID3D12Resource* parameterResource = vignetteResource_.Get();

    // エフェクトに対応するResourceを取得する
    switch (drawMode) {

    case Mode::Vignette:
        parameterResource = vignetteResource_.Get();
        break;

    case Mode::BoxFilter:
        parameterResource = boxFilterResource_.Get();
        break;

    case Mode::GaussianFilter:
        parameterResource = gaussianFilterResource_.Get();
        break;

    case Mode::LuminanceBasedOutline:
        parameterResource = luminanceOutlineResource_.Get();
        break;

    case Mode::DepthBasedOutline:
        parameterResource = depthOutlineResource_.Get();
        break;

    case Mode::RadialBlur:
        parameterResource = radialBlurResource_.Get();
        break;

    case Mode::Dissolve:
        parameterResource = dissolveResource_.Get();
        break;

    default:
        break;
    }

    // ConstantBufferを設定する
    commandList->SetGraphicsRootConstantBufferView(1, parameterResource->GetGPUVirtualAddress());

    // -------------------------------------
    // 深度・マスクテクスチャ
    // -------------------------------------

    // 深度テクスチャを設定する
    if (useDepth) {
        commandList->SetGraphicsRootDescriptorTable(2, depthSrvGPUHandle_);
    }

    // Dissolve用マスクを設定する
    else if (drawMode == Mode::Dissolve) {
        commandList->SetGraphicsRootDescriptorTable(2, dissolveMaskGPUHandle_);
    }

    // 使用しない場合は描画テクスチャを設定する
    else {
        commandList->SetGraphicsRootDescriptorTable(2, srvHandle);
    }

    // -------------------------------------
    // 描画
    // -------------------------------------

    // 画面全体を覆う三角形を描画する
    commandList->DrawInstanced(3, 1, 0, 0);

    // 深度Resourceを書き込み状態に戻す
    if (useDepth) {
        TransitionDepthResource(
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            D3D12_RESOURCE_STATE_DEPTH_WRITE
        );
    }
}

/// <summary>
/// パラメータ用Resourceを解放する
/// </summary>
/// <typeparam name="T">パラメータの型</typeparam>
/// <param name="resource">Resource</param>
/// <param name="data">パラメータ</param>
template<typename T>
void PostEffect::ReleaseParameterResource(Microsoft::WRL::ComPtr<ID3D12Resource>& resource, T*& data) {

    // ResourceをUnmapする
    if (resource != nullptr && data != nullptr) {
        resource->Unmap(0, nullptr);
    }

    // ポインタを初期化する
    data = nullptr;

    // Resourceを解放する
    resource.Reset();
}

/// <summary>
/// 終了処理を行う
/// </summary>
void PostEffect::Finalize() {

    // -------------------------------------
    // Resource解放
    // -------------------------------------

    ReleaseParameterResource(vignetteResource_, vignetteData_);
    ReleaseParameterResource(boxFilterResource_, boxFilterData_);
    ReleaseParameterResource(gaussianFilterResource_, gaussianFilterData_);
    ReleaseParameterResource(luminanceOutlineResource_, luminanceOutlineData_);
    ReleaseParameterResource(depthOutlineResource_, depthOutlineData_);
    ReleaseParameterResource(radialBlurResource_, radialBlurData_);
    ReleaseParameterResource(dissolveResource_, dissolveData_);

    // -------------------------------------
    // PipelineState解放
    // -------------------------------------

    for (auto& pipelineState : pipelineStates_) {
        pipelineState.Reset();
    }

    // RootSignatureを解放する
    rootSignature_.Reset();

    // 深度テクスチャ情報を初期化する
    depthSrvIndex_ = 0;
    depthSrvGPUHandle_ = {};

    // マスクテクスチャ情報を初期化する
    dissolveMaskGPUHandle_ = {};

    // 自動再生を停止する
    isDissolvePlaying_ = false;

    // 初期状態に戻す
    mode_ = Mode::CopyImage;
    dxCommon_ = nullptr;
}