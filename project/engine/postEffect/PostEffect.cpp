#include "engine/postEffect/PostEffect.h"
#include "engine/base/DirectXCommon.h"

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
void PostEffect::Initialize(DirectXCommon* dxCommon) {

    assert(dxCommon != nullptr);

    // DirectX共通処理を保持する
    dxCommon_ = dxCommon;

    // RootSignatureを生成する
    CreateRootSignature();

    // PipelineStateを生成する
    CreatePipelineStates();

    // Vignette用リソースを生成する
    CreateVignetteResource();

    // BoxFilter用リソースを生成する
    CreateBoxFilterResource();

    // GaussianFilter用リソースを生成する
    CreateGaussianFilterResource();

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

    D3D12_DESCRIPTOR_RANGE descriptorRange{};

    // テクスチャ用SRVを設定する
    descriptorRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    descriptorRange.NumDescriptors = 1;
    descriptorRange.BaseShaderRegister = 0;
    descriptorRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    // -------------------------------------
    // RootParameter
    // -------------------------------------

    D3D12_ROOT_PARAMETER rootParameters[2]{};

    // PixelShader用のSRV
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[0].DescriptorTable.NumDescriptorRanges = 1;
    rootParameters[0].DescriptorTable.pDescriptorRanges = &descriptorRange;

    // PixelShader用のConstantBuffer
    rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[1].Descriptor.ShaderRegister = 0;

    // -------------------------------------
    // Sampler
    // -------------------------------------

    D3D12_STATIC_SAMPLER_DESC sampler{};

    // 線形補間を使用する
    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;

    // テクスチャの端で座標を固定する
    sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;

    // サンプリング設定
    sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    sampler.MaxAnisotropy = 1;
    sampler.MinLOD = 0.0f;
    sampler.MaxLOD = D3D12_FLOAT32_MAX;

    // s0を使用する
    sampler.ShaderRegister = 0;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // -------------------------------------
    // RootSignature
    // -------------------------------------

    D3D12_ROOT_SIGNATURE_DESC rootDesc{};

    // RootParameterを設定する
    rootDesc.NumParameters = _countof(rootParameters);
    rootDesc.pParameters = rootParameters;

    // Samplerを設定する
    rootDesc.NumStaticSamplers = 1;
    rootDesc.pStaticSamplers = &sampler;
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

    // PixelShaderのファイルパス
    const wchar_t* psPaths[] = {
        L"resources/shaders/postEffect/CopyImage.PS.hlsl",
        L"resources/shaders/postEffect/Grayscale.PS.hlsl",
        L"resources/shaders/postEffect/Sepia.PS.hlsl",
        L"resources/shaders/postEffect/Vignette.PS.hlsl",
        L"resources/shaders/postEffect/BoxFilter.PS.hlsl",
        L"resources/shaders/postEffect/GaussianFilter.PS.hlsl"
    };

    // Shaderの数を確認する
    static_assert(_countof(psPaths) == static_cast<std::size_t>(Mode::Count));

    // VertexShaderをコンパイルする
    auto vertexShader = dxCommon_->CompileShader(vsPath, L"vs_6_0");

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
/// Vignette用リソースを生成する
/// </summary>
void PostEffect::CreateVignetteResource() {

    // 構造体のサイズを確認する
    static_assert(sizeof(VignetteParameter) == 16);

    // ConstantBufferを生成する
    vignetteResource_ = dxCommon_->CreateBufferResource(
        D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT
    );

    if (vignetteResource_ == nullptr) {
        throw std::runtime_error("Vignette Resource Create Failed");
    }

    // 書き込み先を取得する
    void* mappedData = nullptr;
    D3D12_RANGE readRange{ 0, 0 };

    HRESULT hr = vignetteResource_->Map(0, &readRange, &mappedData);

    if (FAILED(hr)) {
        throw std::runtime_error("Vignette Resource Map Failed");
    }

    // データを取得する
    vignetteData_ = static_cast<VignetteParameter*>(mappedData);

    // 初期値を設定する
    *vignetteData_ = VignetteParameter{};

    // リソース名を設定する
    vignetteResource_->SetName(L"Vignette ConstantBuffer");
}

/// <summary>
/// BoxFilter用リソースを生成する
/// </summary>
void PostEffect::CreateBoxFilterResource() {

    // 構造体のサイズを確認する
    static_assert(sizeof(BoxFilterParameter) == 16);

    // ConstantBufferを生成する
    boxFilterResource_ = dxCommon_->CreateBufferResource(
        D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT
    );

    if (boxFilterResource_ == nullptr) {
        throw std::runtime_error("BoxFilter Resource Create Failed");
    }

    // 書き込み先を取得する
    void* mappedData = nullptr;
    D3D12_RANGE readRange{ 0, 0 };

    HRESULT hr = boxFilterResource_->Map(0, &readRange, &mappedData);

    if (FAILED(hr)) {
        throw std::runtime_error("BoxFilter Resource Map Failed");
    }

    // データを取得する
    boxFilterData_ = static_cast<BoxFilterParameter*>(mappedData);

    // 初期値を設定する
    *boxFilterData_ = BoxFilterParameter{};

    // リソース名を設定する
    boxFilterResource_->SetName(L"BoxFilter ConstantBuffer");
}

/// <summary>
/// GaussianFilter用リソースを生成する
/// </summary>
void PostEffect::CreateGaussianFilterResource() {

    // 構造体のサイズを確認する
    static_assert(sizeof(GaussianFilterParameter) == 16);

    // ConstantBufferを生成する
    gaussianFilterResource_ = dxCommon_->CreateBufferResource(
        D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT
    );

    if (gaussianFilterResource_ == nullptr) {
        throw std::runtime_error("GaussianFilter Resource Create Failed");
    }

    // 書き込み先を取得する
    void* mappedData = nullptr;
    D3D12_RANGE readRange{ 0, 0 };

    HRESULT hr = gaussianFilterResource_->Map(0, &readRange, &mappedData);

    if (FAILED(hr)) {
        throw std::runtime_error("GaussianFilter Resource Map Failed");
    }

    // データを取得する
    gaussianFilterData_ = static_cast<GaussianFilterParameter*>(mappedData);

    // 初期値を設定する
    *gaussianFilterData_ = GaussianFilterParameter{};

    // リソース名を設定する
    gaussianFilterResource_->SetName(L"GaussianFilter ConstantBuffer");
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
            "GaussianFilter"
        };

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
    }

    ImGui::End();

#endif
}

/// <summary>
/// 画面全体に描画する
/// </summary>
/// <param name="srvHandle">RenderTextureのSRV</param>
void PostEffect::Draw(D3D12_GPU_DESCRIPTOR_HANDLE srvHandle) {

    // コマンドリストを取得する
    auto* commandList = dxCommon_->GetCommandList();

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

    // エフェクトの番号を取得する
    std::size_t index = static_cast<std::size_t>(mode_);

    // PipelineStateを設定する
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

    // BoxFilter用リソース
    if (mode_ == Mode::BoxFilter) {
        parameterResource = boxFilterResource_.Get();
    }

    // GaussianFilter用リソース
    if (mode_ == Mode::GaussianFilter) {
        parameterResource = gaussianFilterResource_.Get();
    }

    // ConstantBufferを設定する
    commandList->SetGraphicsRootConstantBufferView(1, parameterResource->GetGPUVirtualAddress());

    // -------------------------------------
    // Draw
    // -------------------------------------

    // 三角形1枚で画面全体を描画する
    commandList->DrawInstanced(3, 1, 0, 0);
}

/// <summary>
/// ポストエフェクトを解放する
/// </summary>
void PostEffect::Finalize() {

    // -------------------------------------
    // Vignette
    // -------------------------------------

    // マッピングを解除する
    if (vignetteResource_ && vignetteData_) {
        vignetteResource_->Unmap(0, nullptr);
    }

    vignetteData_ = nullptr;
    vignetteResource_.Reset();

    // -------------------------------------
    // BoxFilter
    // -------------------------------------

    // マッピングを解除する
    if (boxFilterResource_ && boxFilterData_) {
        boxFilterResource_->Unmap(0, nullptr);
    }

    boxFilterData_ = nullptr;
    boxFilterResource_.Reset();

    // -------------------------------------
    // GaussianFilter
    // -------------------------------------

    // マッピングを解除する
    if (gaussianFilterResource_ && gaussianFilterData_) {
        gaussianFilterResource_->Unmap(0, nullptr);
    }

    gaussianFilterData_ = nullptr;
    gaussianFilterResource_.Reset();

    // -------------------------------------
    // Pipeline
    // -------------------------------------

    // PipelineStateを解放する
    for (auto& pipelineState : pipelineStates_) {
        pipelineState.Reset();
    }

    // RootSignatureを解放する
    rootSignature_.Reset();

    // エフェクトを初期状態に戻す
    mode_ = Mode::CopyImage;

    // DirectX共通処理を解除する
    dxCommon_ = nullptr;
}