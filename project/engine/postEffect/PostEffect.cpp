#include "engine/postEffect/PostEffect.h"
#include "engine/base/DirectXCommon.h"
#include "engine/base/SrvManager.h"
#include "engine/3d/Camera.h"

#include "externals/DirectXTex/d3dx12.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

#include <cassert>
#include <stdexcept>

/// <summary>
/// ポストエフェクトを初期化する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
/// <param name="srvManager">SRV管理クラス</param>
void PostEffect::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager) {

    assert(dxCommon != nullptr);
    assert(srvManager != nullptr);

    // DirectX共通処理を保持する
    dxCommon_ = dxCommon;

    // RootSignatureを生成する
    CreateRootSignature();

    // PipelineStateを生成する
    CreatePipelineStates();

    // 各エフェクトのリソースを生成する
    CreateResources();

    // Depth用SRVを生成する
    CreateDepthSRV(srvManager);

    // 初期エフェクトを設定する
    mode_ = Mode::CopyImage;
}

/// <summary>
/// RootSignatureを生成する
/// </summary>
void PostEffect::CreateRootSignature() {

    // -------------------------------------
    // DescriptorRange
    // -------------------------------------

    D3D12_DESCRIPTOR_RANGE descriptorRanges[2]{};

    // RenderTexture用SRV
    descriptorRanges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    descriptorRanges[0].NumDescriptors = 1;
    descriptorRanges[0].BaseShaderRegister = 0;
    descriptorRanges[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    // DepthTexture用SRV
    descriptorRanges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    descriptorRanges[1].NumDescriptors = 1;
    descriptorRanges[1].BaseShaderRegister = 1;
    descriptorRanges[1].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    // -------------------------------------
    // RootParameter
    // -------------------------------------

    D3D12_ROOT_PARAMETER rootParameters[3]{};

    // RenderTexture用SRV
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[0].DescriptorTable.NumDescriptorRanges = 1;
    rootParameters[0].DescriptorTable.pDescriptorRanges = &descriptorRanges[0];

    // ConstantBuffer
    rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[1].Descriptor.ShaderRegister = 0;

    // DepthTexture用SRV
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

    // サンプリング設定
    samplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samplers[0].MaxAnisotropy = 1;
    samplers[0].MinLOD = 0.0f;
    samplers[0].MaxLOD = D3D12_FLOAT32_MAX;

    // s0を使用する
    samplers[0].ShaderRegister = 0;
    samplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // PointSamplerを設定する
    samplers[1] = samplers[0];
    samplers[1].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samplers[1].ShaderRegister = 1;

    // -------------------------------------
    // RootSignature
    // -------------------------------------

    D3D12_ROOT_SIGNATURE_DESC rootDesc{};

    // RootParameterを設定する
    rootDesc.NumParameters = _countof(rootParameters);
    rootDesc.pParameters = rootParameters;

    // Samplerを設定する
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

    // シリアライズ結果を確認する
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

    // 生成結果を確認する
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

    // 共通VertexShader
    const wchar_t* vsPath = L"resources/shaders/postEffect/Fullscreen.VS.hlsl";

    // 各PixelShaderのファイルパス
    const wchar_t* psPaths[] = {
        L"resources/shaders/postEffect/CopyImage.PS.hlsl",
        L"resources/shaders/postEffect/Grayscale.PS.hlsl",
        L"resources/shaders/postEffect/Sepia.PS.hlsl",
        L"resources/shaders/postEffect/Vignette.PS.hlsl",
        L"resources/shaders/postEffect/BoxFilter.PS.hlsl",
        L"resources/shaders/postEffect/GaussianFilter.PS.hlsl",
        L"resources/shaders/postEffect/LuminanceBasedOutline.PS.hlsl",
        L"resources/shaders/postEffect/DepthBasedOutline.PS.hlsl",
        L"resources/shaders/postEffect/RadialBlur.PS.hlsl"
    };

    // Shaderの数を確認する
    static_assert(_countof(psPaths) == static_cast<std::size_t>(Mode::Count));

    // VertexShaderをコンパイルする
    auto vertexShader = dxCommon_->CompileShader(vsPath, L"vs_6_0");

    // コンパイル結果を確認する
    if (vertexShader == nullptr) {
        throw std::runtime_error("PostEffect VertexShader Compile Failed");
    }

    // -------------------------------------
    // Blend
    // -------------------------------------

    D3D12_BLEND_DESC blendDesc = CD3DX12_BLEND_DESC(D3D12_DEFAULT);

    // ブレンドを使用しない
    blendDesc.RenderTarget[0].BlendEnable = FALSE;

    // -------------------------------------
    // Rasterizer
    // -------------------------------------

    D3D12_RASTERIZER_DESC rasterizer = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);

    // カリングを使用しない
    rasterizer.CullMode = D3D12_CULL_MODE_NONE;

    // -------------------------------------
    // DepthStencil
    // -------------------------------------

    D3D12_DEPTH_STENCIL_DESC depthStencil = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);

    // 深度テストを使用しない
    depthStencil.DepthEnable = FALSE;
    depthStencil.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    depthStencil.StencilEnable = FALSE;

    // -------------------------------------
    // PipelineState
    // -------------------------------------

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineDesc{};

    // RootSignatureを設定する
    pipelineDesc.pRootSignature = rootSignature_.Get();

    // 頂点データを使用しない
    pipelineDesc.InputLayout.pInputElementDescs = nullptr;
    pipelineDesc.InputLayout.NumElements = 0;

    // VertexShaderを設定する
    pipelineDesc.VS = {
        vertexShader->GetBufferPointer(),
        vertexShader->GetBufferSize()
    };

    // 描画設定
    pipelineDesc.BlendState = blendDesc;
    pipelineDesc.RasterizerState = rasterizer;
    pipelineDesc.DepthStencilState = depthStencil;

    // RenderTargetを設定する
    pipelineDesc.NumRenderTargets = 1;
    pipelineDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    // 深度バッファを使用しない
    pipelineDesc.DSVFormat = DXGI_FORMAT_UNKNOWN;

    // 三角形で描画する
    pipelineDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

    // サンプリング設定
    pipelineDesc.SampleDesc.Count = 1;
    pipelineDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    // -------------------------------------
    // 各エフェクトの生成
    // -------------------------------------

    for (std::size_t i = 0; i < pipelineStates_.size(); ++i) {

        // PixelShaderをコンパイルする
        auto pixelShader = dxCommon_->CompileShader(psPaths[i], L"ps_6_0");

        // コンパイル結果を確認する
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

        // 生成結果を確認する
        if (FAILED(hr)) {
            throw std::runtime_error("PostEffect PipelineState Create Failed");
        }
    }
}

/// <summary>
/// ConstantBufferを生成する
/// </summary>
/// <typeparam name="T">設定データの型</typeparam>
/// <param name="resource">生成するリソース</param>
/// <param name="data">書き込み先</param>
/// <param name="name">リソース名</param>
template<typename T>
void PostEffect::CreateParameterResource(
    Microsoft::WRL::ComPtr<ID3D12Resource>& resource,
    T*& data,
    const wchar_t* name
) {

    // ConstantBufferのサイズを計算する
    constexpr std::size_t alignment = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;
    constexpr std::size_t size = (sizeof(T) + alignment - 1) / alignment * alignment;

    // ConstantBufferを生成する
    resource = dxCommon_->CreateBufferResource(size);

    // 生成結果を確認する
    if (resource == nullptr) {
        throw std::runtime_error("PostEffect ConstantBuffer Create Failed");
    }

    // 書き込み先を取得する
    void* mappedData = nullptr;
    D3D12_RANGE readRange{ 0, 0 };

    HRESULT hr = resource->Map(0, &readRange, &mappedData);

    // マッピング結果を確認する
    if (FAILED(hr)) {
        throw std::runtime_error("PostEffect ConstantBuffer Map Failed");
    }

    // データを取得する
    data = static_cast<T*>(mappedData);

    // 初期値を設定する
    *data = T{};

    // リソース名を設定する
    resource->SetName(name);
}

/// <summary>
/// 各エフェクトのリソースを生成する
/// </summary>
void PostEffect::CreateResources() {

    // -------------------------------------
    // サイズ確認
    // -------------------------------------

    // 構造体のサイズを確認する
    static_assert(sizeof(VignetteParameter) == 16);
    static_assert(sizeof(BoxFilterParameter) == 16);
    static_assert(sizeof(GaussianFilterParameter) == 16);
    static_assert(sizeof(LuminanceOutlineParameter) == 16);
    static_assert(sizeof(DepthOutlineParameter) == 80);
    static_assert(sizeof(RadialBlurParameter) == 16);

    // -------------------------------------
    // Resource生成
    // -------------------------------------

    // Vignette
    CreateParameterResource(vignetteResource_, vignetteData_, L"Vignette ConstantBuffer");

    // BoxFilter
    CreateParameterResource(boxFilterResource_, boxFilterData_, L"BoxFilter ConstantBuffer");

    // GaussianFilter
    CreateParameterResource(gaussianFilterResource_, gaussianFilterData_, L"GaussianFilter ConstantBuffer");

    // LuminanceBasedOutline
    CreateParameterResource(luminanceOutlineResource_, luminanceOutlineData_, L"LuminanceOutline ConstantBuffer");

    // DepthBasedOutline
    CreateParameterResource(depthOutlineResource_, depthOutlineData_, L"DepthOutline ConstantBuffer");

    // RadialBlur
    CreateParameterResource(radialBlurResource_, radialBlurData_, L"RadialBlur ConstantBuffer");
}

/// <summary>
/// 深度テクスチャ用SRVを生成する
/// </summary>
/// <param name="srvManager">SRV管理クラス</param>
void PostEffect::CreateDepthSRV(SrvManager* srvManager) {

    // SRVに空きがあるか確認する
    if (!srvManager->CanAllocate()) {
        throw std::runtime_error("Depth SRV Allocate Failed");
    }

    // DepthBufferを取得する
    ID3D12Resource* depthResource = dxCommon_->GetDepthStencilResource();

    // DepthBufferを確認する
    if (depthResource == nullptr) {
        throw std::runtime_error("DepthBuffer Not Found");
    }

    // SRV番号を取得する
    depthSrvIndex_ = srvManager->Allocate();

    // DepthTexture用SRVを生成する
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
/// DepthBufferの状態を変更する
/// </summary>
/// <param name="before">変更前の状態</param>
/// <param name="after">変更後の状態</param>
void PostEffect::TransitionDepthResource(
    D3D12_RESOURCE_STATES before,
    D3D12_RESOURCE_STATES after
) {

    // ResourceBarrierを設定する
    D3D12_RESOURCE_BARRIER barrier{};

    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;

    // DepthBufferを設定する
    barrier.Transition.pResource = dxCommon_->GetDepthStencilResource();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    // 変更前と変更後の状態を設定する
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;

    // Resourceの状態を変更する
    dxCommon_->GetCommandList()->ResourceBarrier(1, &barrier);
}

/// <summary>
/// ポストエフェクトを更新する
/// </summary>
void PostEffect::Update() {

#ifdef USE_IMGUI

    if (ImGui::Begin("PostEffect")) {

        // -------------------------------------
        // エフェクトの切り替え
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
            "RadialBlur"
        };

        // エフェクトの数を確認する
        static_assert(IM_ARRAYSIZE(modeNames) == static_cast<int>(Mode::Count));

        // 現在のエフェクトを取得する
        int mode = static_cast<int>(mode_);

        // エフェクトを切り替える
        if (ImGui::Combo("Mode", &mode, modeNames, IM_ARRAYSIZE(modeNames))) {
            SetMode(static_cast<Mode>(mode));
        }

        // -------------------------------------
        // Vignette
        // -------------------------------------

        if (mode_ == Mode::Vignette) {

            ImGui::Separator();

            // Vignetteの範囲を変更する
            ImGui::SliderFloat("Scale", &vignetteData_->scale, 1.0f, 64.0f);

            // Vignetteの強さを変更する
            ImGui::SliderFloat("Power", &vignetteData_->power, 0.1f, 4.0f);

            // 初期値に戻す
            if (ImGui::Button("Reset")) {
                *vignetteData_ = VignetteParameter{};
            }
        }

        // -------------------------------------
        // BoxFilter
        // -------------------------------------

        if (mode_ == Mode::BoxFilter) {

            ImGui::Separator();

            // Kernelの範囲を変更する
            ImGui::SliderInt("K", &boxFilterData_->k, 1, 2);

            // Kernelのサイズを計算する
            int kernelSize = boxFilterData_->k * 2 + 1;

            // サンプリング回数を計算する
            int sampleCount = kernelSize * kernelSize;

            // Kernelの情報を表示する
            ImGui::Text("Kernel Size : %d x %d", kernelSize, kernelSize);
            ImGui::Text("Sample Count : %d", sampleCount);

            // 初期値に戻す
            if (ImGui::Button("Reset")) {
                *boxFilterData_ = BoxFilterParameter{};
            }
        }

        // -------------------------------------
        // GaussianFilter
        // -------------------------------------

        if (mode_ == Mode::GaussianFilter) {

            ImGui::Separator();

            // 標準偏差を変更する
            ImGui::SliderFloat("Sigma", &gaussianFilterData_->sigma, 0.1f, 5.0f);

            // Kernelの情報を表示する
            ImGui::Text("Kernel Size : 3 x 3");
            ImGui::Text("Sample Count : 9");

            // 初期値に戻す
            if (ImGui::Button("Reset")) {
                *gaussianFilterData_ = GaussianFilterParameter{};
            }
        }

        // -------------------------------------
        // LuminanceBasedOutline
        // -------------------------------------

        if (mode_ == Mode::LuminanceBasedOutline) {

            ImGui::Separator();

            // Outlineの強さを変更する
            ImGui::SliderFloat("Strength", &luminanceOutlineData_->strength, 0.0f, 20.0f);

            // エッジ検出表示を取得する
            bool showEdge = luminanceOutlineData_->showEdge != 0;

            // エッジ検出表示を切り替える
            if (ImGui::Checkbox("Show Edge", &showEdge)) {
                luminanceOutlineData_->showEdge = showEdge ? 1 : 0;
            }

            // 初期値に戻す
            if (ImGui::Button("Reset")) {
                *luminanceOutlineData_ = LuminanceOutlineParameter{};
            }
        }

        // -------------------------------------
        // DepthBasedOutline
        // -------------------------------------

        if (mode_ == Mode::DepthBasedOutline) {

            ImGui::Separator();

            // Outlineの強さを変更する
            ImGui::SliderFloat("Strength", &depthOutlineData_->strength, 0.0f, 10.0f);

            // エッジ検出表示を取得する
            bool showEdge = depthOutlineData_->showEdge != 0;

            // エッジ検出表示を切り替える
            if (ImGui::Checkbox("Show Edge", &showEdge)) {
                depthOutlineData_->showEdge = showEdge ? 1 : 0;
            }

            // 初期値に戻す
            if (ImGui::Button("Reset")) {
                *depthOutlineData_ = DepthOutlineParameter{};
            }
        }

        // -------------------------------------
        // RadialBlur
        // -------------------------------------

        if (mode_ == Mode::RadialBlur) {

            ImGui::Separator();

            // ぼかしの中心座標を変更する
            ImGui::SliderFloat2("Center", radialBlurData_->center, 0.0f, 1.0f);

            // ぼかしの幅を変更する
            ImGui::SliderFloat("Blur Width", &radialBlurData_->blurWidth, 0.0f, 0.1f, "%.3f");

            // サンプリング回数を変更する
            ImGui::SliderInt("Sample Count", &radialBlurData_->numSamples, 1, 32);

            // 初期値に戻す
            if (ImGui::Button("Reset")) {
                *radialBlurData_ = RadialBlurParameter{};
            }
        }
    }

    ImGui::End();

#endif
}

/// <summary>
/// 画面全体に描画する
/// </summary>
/// <param name="srvHandle">RenderTextureのSRV</param>
/// <param name="camera">使用中のカメラ</param>
void PostEffect::Draw(D3D12_GPU_DESCRIPTOR_HANDLE srvHandle, Camera* camera) {

    // コマンドリストを取得する
    auto* commandList = dxCommon_->GetCommandList();

    // -------------------------------------
    // エフェクト
    // -------------------------------------

    // 使用するエフェクトを取得する
    Mode drawMode = mode_;

    // カメラがない場合は通常描画にする
    if (drawMode == Mode::DepthBasedOutline && camera == nullptr) {
        drawMode = Mode::CopyImage;
    }

    // Depthを使用するか確認する
    bool useDepth = drawMode == Mode::DepthBasedOutline;

    // -------------------------------------
    // DepthBuffer
    // -------------------------------------

    if (useDepth) {

        // 射影行列の逆行列を取得する
        depthOutlineData_->projectionInverse = Inverse(camera->GetProjectionMatrix());

        // DepthBufferを読み込み状態にする
        TransitionDepthResource(
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
        );
    }

    // -------------------------------------
    // DescriptorHeap
    // -------------------------------------

    // SRVヒープを設定する
    ID3D12DescriptorHeap* heaps[] = { dxCommon_->GetSRVDescriptorHeap() };
    commandList->SetDescriptorHeaps(1, heaps);

    // -------------------------------------
    // Pipeline
    // -------------------------------------

    // RootSignatureを設定する
    commandList->SetGraphicsRootSignature(rootSignature_.Get());

    // PipelineStateを設定する
    std::size_t index = static_cast<std::size_t>(drawMode);
    commandList->SetPipelineState(pipelineStates_[index].Get());

    // 三角形で描画する
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // RenderTextureを設定する
    commandList->SetGraphicsRootDescriptorTable(0, srvHandle);

    // -------------------------------------
    // ConstantBuffer
    // -------------------------------------

    // 使用するリソースを取得する
    ID3D12Resource* parameterResource = vignetteResource_.Get();

    switch (drawMode) {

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

    default:
        break;
    }

    // ConstantBufferを設定する
    commandList->SetGraphicsRootConstantBufferView(1, parameterResource->GetGPUVirtualAddress());

    // -------------------------------------
    // Depth SRV
    // -------------------------------------

    if (useDepth) {

        // DepthTextureを設定する
        commandList->SetGraphicsRootDescriptorTable(2, depthSrvGPUHandle_);
    }

    // -------------------------------------
    // Draw
    // -------------------------------------

    // 三角形1枚で画面全体を描画する
    commandList->DrawInstanced(3, 1, 0, 0);

    // -------------------------------------
    // DepthBuffer
    // -------------------------------------

    if (useDepth) {

        // DepthBufferを書き込み状態に戻す
        TransitionDepthResource(
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            D3D12_RESOURCE_STATE_DEPTH_WRITE
        );
    }
}

/// <summary>
/// ConstantBufferを解放する
/// </summary>
/// <typeparam name="T">設定データの型</typeparam>
/// <param name="resource">解放するリソース</param>
/// <param name="data">書き込み先</param>
template<typename T>
void PostEffect::ReleaseParameterResource(
    Microsoft::WRL::ComPtr<ID3D12Resource>& resource,
    T*& data
) {

    // マッピングを解除する
    if (resource && data) {
        resource->Unmap(0, nullptr);
    }

    // データを解除する
    data = nullptr;

    // リソースを解放する
    resource.Reset();
}

/// <summary>
/// ポストエフェクトを解放する
/// </summary>
void PostEffect::Finalize() {

    // -------------------------------------
    // ConstantBuffer
    // -------------------------------------

    // 各エフェクトのリソースを解放する
    ReleaseParameterResource(vignetteResource_, vignetteData_);
    ReleaseParameterResource(boxFilterResource_, boxFilterData_);
    ReleaseParameterResource(gaussianFilterResource_, gaussianFilterData_);
    ReleaseParameterResource(luminanceOutlineResource_, luminanceOutlineData_);
    ReleaseParameterResource(depthOutlineResource_, depthOutlineData_);
    ReleaseParameterResource(radialBlurResource_, radialBlurData_);

    // -------------------------------------
    // Pipeline
    // -------------------------------------

    // PipelineStateを解放する
    for (auto& pipelineState : pipelineStates_) {
        pipelineState.Reset();
    }

    // RootSignatureを解放する
    rootSignature_.Reset();

    // -------------------------------------
    // Depth SRV
    // -------------------------------------

    // ハンドルを初期化する
    depthSrvGPUHandle_ = {};
    depthSrvIndex_ = 0;

    // エフェクトを初期状態に戻す
    mode_ = Mode::CopyImage;

    // DirectX共通処理を解除する
    dxCommon_ = nullptr;
}