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

    // Vignette用Resourceを生成する
    CreateVignetteResource();

    // BoxFilter用Resourceを生成する
    CreateBoxFilterResource();

    // 通常描画にする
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

    // RenderTexture用SRV
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[0].DescriptorTable.NumDescriptorRanges = 1;
    rootParameters[0].DescriptorTable.pDescriptorRanges = &descriptorRange;

    // エフェクト用CBV
    rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[1].Descriptor.ShaderRegister = 0;

    // -------------------------------------
    // Sampler
    // -------------------------------------

    D3D12_STATIC_SAMPLER_DESC sampler{};

    // 線形補間を設定する
    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;

    // テクスチャの端で座標を固定する
    sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;

    // サンプリング範囲を設定する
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

    // 生成結果を確認する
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
    // VertexShader
    // -------------------------------------

    // 共通のVertexShaderを設定する
    const wchar_t* vsPath = L"resources/shaders/postEffect/Fullscreen.VS.hlsl";

    // VertexShaderをコンパイルする
    auto vertexShader = dxCommon_->CompileShader(vsPath, L"vs_6_0");

    // コンパイル結果を確認する
    if (vertexShader == nullptr) {
        throw std::runtime_error("PostEffect VertexShader Compile Failed");
    }

    // -------------------------------------
    // PixelShader
    // -------------------------------------

    // エフェクトごとのPixelShader
    const wchar_t* psPaths[] = {
        L"resources/shaders/postEffect/CopyImage.PS.hlsl",
        L"resources/shaders/postEffect/Grayscale.PS.hlsl",
        L"resources/shaders/postEffect/Sepia.PS.hlsl",
        L"resources/shaders/postEffect/Vignette.PS.hlsl",
        L"resources/shaders/postEffect/BoxFilter.PS.hlsl"
    };

    // エフェクト数を確認する
    static_assert(_countof(psPaths) == static_cast<std::size_t>(Mode::Count));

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

    // 共通のVertexShaderを設定する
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

    // サンプリングを設定する
    pipelineDesc.SampleDesc.Count = 1;
    pipelineDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    // -------------------------------------
    // エフェクトごとのPSO生成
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
/// Vignette用Resourceを生成する
/// </summary>
void PostEffect::CreateVignetteResource() {

    // 構造体のサイズを確認する
    static_assert(sizeof(VignetteParameter) == 16);

    // 定数バッファを生成する
    vignetteResource_ = dxCommon_->CreateBufferResource(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);

    // 生成結果を確認する
    if (vignetteResource_ == nullptr) {
        throw std::runtime_error("Vignette Resource Create Failed");
    }

    // 書き込み用ポインタ
    void* mappedData = nullptr;

    // CPUから読み込まないようにする
    D3D12_RANGE readRange{ 0, 0 };

    // ResourceをMapする
    HRESULT hr = vignetteResource_->Map(0, &readRange, &mappedData);

    // Mapの結果を確認する
    if (FAILED(hr)) {
        throw std::runtime_error("Vignette Map Failed");
    }

    // 書き込み用データを取得する
    vignetteData_ = static_cast<VignetteParameter*>(mappedData);

    // 初期値を設定する
    *vignetteData_ = VignetteParameter{};

    // Resourceに名前を設定する
    vignetteResource_->SetName(L"Vignette ConstantBuffer");
}

/// <summary>
/// BoxFilter用Resourceを生成する
/// </summary>
void PostEffect::CreateBoxFilterResource() {

    // 構造体のサイズを確認する
    static_assert(sizeof(BoxFilterParameter) == 16);

    // 定数バッファを生成する
    boxFilterResource_ = dxCommon_->CreateBufferResource(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);

    // 生成結果を確認する
    if (boxFilterResource_ == nullptr) {
        throw std::runtime_error("BoxFilter Resource Create Failed");
    }

    // 書き込み用ポインタ
    void* mappedData = nullptr;

    // CPUから読み込まないようにする
    D3D12_RANGE readRange{ 0, 0 };

    // ResourceをMapする
    HRESULT hr = boxFilterResource_->Map(0, &readRange, &mappedData);

    // Mapの結果を確認する
    if (FAILED(hr)) {
        throw std::runtime_error("BoxFilter Map Failed");
    }

    // 書き込み用データを取得する
    boxFilterData_ = static_cast<BoxFilterParameter*>(mappedData);

    // 初期値を設定する
    *boxFilterData_ = BoxFilterParameter{};

    // Resourceに名前を設定する
    boxFilterResource_->SetName(L"BoxFilter ConstantBuffer");
}

/// <summary>
/// ポストエフェクトを更新する
/// </summary>
void PostEffect::Update() {

#ifdef USE_IMGUI

    // -------------------------------------
    // ImGui
    // -------------------------------------

    if (ImGui::Begin("PostEffect")) {

        // エフェクトの名前
        const char* modeNames[] = {
            "CopyImage",
            "Grayscale",
            "Sepia",
            "Vignette",
            "BoxFilter"
        };

        // 現在のエフェクト番号
        int currentMode = static_cast<int>(mode_);

        // エフェクトを切り替える
        if (ImGui::Combo("Mode", &currentMode, modeNames, IM_ARRAYSIZE(modeNames))) {
            mode_ = static_cast<Mode>(currentMode);
        }

        // -------------------------------------
        // Vignette
        // -------------------------------------

        if (mode_ == Mode::Vignette) {

            ImGui::SeparatorText("Vignette");

            // 明るさの範囲を調整する
            ImGui::SliderFloat("Scale", &vignetteData_->scale, 1.0f, 64.0f);

            // 暗くなる強さを調整する
            ImGui::SliderFloat("Power", &vignetteData_->power, 0.1f, 4.0f);

            // 初期値に戻す
            if (ImGui::Button("Reset Vignette")) {
                *vignetteData_ = VignetteParameter{};
            }
        }

        // -------------------------------------
        // BoxFilter
        // -------------------------------------

        if (mode_ == Mode::BoxFilter) {

            ImGui::SeparatorText("BoxFilter");

            // カーネルの半径を調整する
            ImGui::SliderInt("K", &boxFilterData_->k, 1, 2);

            // カーネルのサイズを計算する
            int kernelSize = boxFilterData_->k * 2 + 1;

            // カーネルの取得数を計算する
            int sampleCount = kernelSize * kernelSize;

            // カーネルのサイズを表示する
            ImGui::Text("Kernel : %d x %d", kernelSize, kernelSize);

            // テクセルの取得数を表示する
            ImGui::Text("Sample Count : %d", sampleCount);

            // 初期値に戻す
            if (ImGui::Button("Reset BoxFilter")) {
                *boxFilterData_ = BoxFilterParameter{};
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

    // エフェクト番号を取得する
    std::size_t modeIndex = static_cast<std::size_t>(mode_);

    assert(modeIndex < pipelineStates_.size());

    // エフェクトに対応するPSOを設定する
    commandList->SetPipelineState(pipelineStates_[modeIndex].Get());

    // 三角形で描画する
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // -------------------------------------
    // Resource
    // -------------------------------------

    // RenderTextureを設定する
    commandList->SetGraphicsRootDescriptorTable(0, srvHandle);

    // エフェクトごとの定数バッファを設定する
    if (mode_ == Mode::BoxFilter) {

        // BoxFilter用定数バッファ
        commandList->SetGraphicsRootConstantBufferView(1, boxFilterResource_->GetGPUVirtualAddress());

    }
    else {

        // Vignette用定数バッファ
        commandList->SetGraphicsRootConstantBufferView(1, vignetteResource_->GetGPUVirtualAddress());
    }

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

    // Mapを解除する
    if (vignetteResource_ && vignetteData_ != nullptr) {
        vignetteResource_->Unmap(0, nullptr);
    }

    // 書き込み用ポインタを解除する
    vignetteData_ = nullptr;

    // 定数バッファを解放する
    vignetteResource_.Reset();

    // -------------------------------------
    // BoxFilter
    // -------------------------------------

    // Mapを解除する
    if (boxFilterResource_ && boxFilterData_ != nullptr) {
        boxFilterResource_->Unmap(0, nullptr);
    }

    // 書き込み用ポインタを解除する
    boxFilterData_ = nullptr;

    // 定数バッファを解放する
    boxFilterResource_.Reset();

    // -------------------------------------
    // Pipeline
    // -------------------------------------

    // PipelineStateを解放する
    for (auto& pipelineState : pipelineStates_) {
        pipelineState.Reset();
    }

    // RootSignatureを解放する
    rootSignature_.Reset();

    // エフェクトを初期化する
    mode_ = Mode::CopyImage;

    // DirectX共通処理を解除する
    dxCommon_ = nullptr;
}