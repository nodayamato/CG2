#include "engine/postEffect/PostEffect.h"
#include "engine/base/DirectXCommon.h"

#include "externals/DirectXTex/d3dx12.h"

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
    CreatePipelineState();
}

/// <summary>
/// RootSignatureを生成する
/// </summary>
void PostEffect::CreateRootSignature() {

    // -------------------------------------
    // DescriptorRange
    // -------------------------------------

    D3D12_DESCRIPTOR_RANGE descriptorRange{};

    // テクスチャ用SRV
    descriptorRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    descriptorRange.NumDescriptors = 1;
    descriptorRange.BaseShaderRegister = 0;
    descriptorRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    // -------------------------------------
    // RootParameter
    // -------------------------------------

    D3D12_ROOT_PARAMETER rootParameters[1]{};

    // PixelShaderでSRVを使用する
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[0].DescriptorTable.NumDescriptorRanges = 1;
    rootParameters[0].DescriptorTable.pDescriptorRanges = &descriptorRange;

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
void PostEffect::CreatePipelineState() {

    // -------------------------------------
    // Shader
    // -------------------------------------

    // Shaderのファイルパス
    const wchar_t* vsPath = L"resources/shaders/postEffect/CopyImage.VS.hlsl";
    const wchar_t* psPath = L"resources/shaders/postEffect/CopyImage.PS.hlsl";

    // Shaderをコンパイルする
    auto vertexShader = dxCommon_->CompileShader(vsPath, L"vs_6_0");
    auto pixelShader = dxCommon_->CompileShader(psPath, L"ps_6_0");

    // コンパイル結果を確認する
    if (vertexShader == nullptr || pixelShader == nullptr) {
        throw std::runtime_error("PostEffect Shader Compile Failed");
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

    // カリングをしない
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

    // RootSignature
    pipelineDesc.pRootSignature = rootSignature_.Get();

    // 頂点データを使用しない
    pipelineDesc.InputLayout.pInputElementDescs = nullptr;
    pipelineDesc.InputLayout.NumElements = 0;

    // VertexShader
    pipelineDesc.VS = {
        vertexShader->GetBufferPointer(),
        vertexShader->GetBufferSize()
    };

    // PixelShader
    pipelineDesc.PS = {
        pixelShader->GetBufferPointer(),
        pixelShader->GetBufferSize()
    };

    // 描画設定
    pipelineDesc.BlendState = blendDesc;
    pipelineDesc.RasterizerState = rasterizer;
    pipelineDesc.DepthStencilState = depthStencil;

    // RenderTarget
    pipelineDesc.NumRenderTargets = 1;
    pipelineDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    // 深度バッファを使用しない
    pipelineDesc.DSVFormat = DXGI_FORMAT_UNKNOWN;

    // 三角形で描画する
    pipelineDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

    // サンプリング設定
    pipelineDesc.SampleDesc.Count = 1;
    pipelineDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    // PipelineStateを生成する
    HRESULT hr = dxCommon_->GetDevice()->CreateGraphicsPipelineState(
        &pipelineDesc,
        IID_PPV_ARGS(pipelineState_.GetAddressOf())
    );

    if (FAILED(hr)) {
        throw std::runtime_error("PostEffect PipelineState Create Failed");
    }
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

    // PipelineStateを設定する
    commandList->SetPipelineState(pipelineState_.Get());

    // 三角形で描画する
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // RenderTextureを設定する
    commandList->SetGraphicsRootDescriptorTable(0, srvHandle);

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

    // PipelineStateを解放する
    pipelineState_.Reset();

    // RootSignatureを解放する
    rootSignature_.Reset();

    // DirectX共通処理を解除する
    dxCommon_ = nullptr;
}