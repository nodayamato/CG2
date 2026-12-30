#include "engine/3d/GPUParticle.h"
#include "engine/base/DirectXCommon.h"

#include <cassert>
#include <cstring>
#include <stdexcept>

using Microsoft::WRL::ComPtr;

namespace {

    /// <summary>
    /// DirectXの処理結果を確認する
    /// </summary>
    /// <param name="hr">処理結果</param>
    /// <param name="message">エラーメッセージ</param>
    void CheckResult(HRESULT hr, const char* message) {
        if (FAILED(hr)) {
            throw std::runtime_error(message);
        }
    }

    /// <summary>
    /// RootSignatureを生成する
    /// </summary>
    /// <param name="device">デバイス</param>
    /// <param name="desc">RootSignatureの設定</param>
    /// <returns>生成したRootSignature</returns>
    ComPtr<ID3D12RootSignature> CreateRootSignature(
        ID3D12Device* device,
        const D3D12_ROOT_SIGNATURE_DESC& desc) {

        ComPtr<ID3DBlob> signatureBlob;
        ComPtr<ID3DBlob> errorBlob;
        ComPtr<ID3D12RootSignature> rootSignature;

        // RootSignatureをシリアライズする
        HRESULT hr = D3D12SerializeRootSignature(
            &desc,
            D3D_ROOT_SIGNATURE_VERSION_1,
            signatureBlob.GetAddressOf(),
            errorBlob.GetAddressOf()
        );

        CheckResult(hr, "GPUParticle RootSignature Serialize Failed");

        // RootSignatureを生成する
        hr = device->CreateRootSignature(
            0,
            signatureBlob->GetBufferPointer(),
            signatureBlob->GetBufferSize(),
            IID_PPV_ARGS(rootSignature.GetAddressOf())
        );

        CheckResult(hr, "GPUParticle RootSignature Create Failed");

        return rootSignature;
    }
}

// =====================================
// 初期化
// =====================================

/// <summary>
/// GPUパーティクルを初期化する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
void GPUParticle::Initialize(DirectXCommon* dxCommon) {

    assert(dxCommon != nullptr);

    // DirectX共通処理を保持する
    dxCommon_ = dxCommon;

    // GPUリソースを生成する
    CreateParticleResource();
    CreateViews();

    // 頂点とカメラ用Resourceを生成する
    CreateVertexResource();
    CreatePerViewResource();

    // RootSignatureを生成する
    CreateRootSignatures();

    // PSOを生成する
    CreateComputePipeline();
    CreateGraphicsPipeline();

    // GPUでパーティクルを初期化する
    InitializeParticles();
}

// =====================================
// Resource生成
// =====================================

/// <summary>
/// パーティクル用Resourceを生成する
/// </summary>
void GPUParticle::CreateParticleResource() {

    // -------------------------------------
    // Heap
    // -------------------------------------

    D3D12_HEAP_PROPERTIES heapProperties{};

    // GPU上にResourceを作成する
    heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;
    heapProperties.CreationNodeMask = 1;
    heapProperties.VisibleNodeMask = 1;

    // -------------------------------------
    // Resource
    // -------------------------------------

    D3D12_RESOURCE_DESC resourceDesc{};

    // バッファとして生成する
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;

    // 1024個分の領域を確保する
    resourceDesc.Width = sizeof(ParticleCS) * kMaxParticles;

    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    // GPUから書き込めるようにする
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

    // Resourceを生成する
    HRESULT hr = dxCommon_->GetDevice()->CreateCommittedResource(
        &heapProperties,
        D3D12_HEAP_FLAG_NONE,
        &resourceDesc,
        D3D12_RESOURCE_STATE_COMMON,
        nullptr,
        IID_PPV_ARGS(particleResource_.GetAddressOf())
    );

    CheckResult(hr, "GPUParticle Resource Create Failed");

    // PIXで確認しやすい名前を設定する
    particleResource_->SetName(L"GPUParticle Buffer");
}

// =====================================
// View生成
// =====================================

/// <summary>
/// SRVとUAVを生成する
/// </summary>
void GPUParticle::CreateViews() {

    ID3D12Device* device = dxCommon_->GetDevice();

    // -------------------------------------
    // DescriptorHeap
    // -------------------------------------

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};

    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;

    // SRVとUAVの2個分
    heapDesc.NumDescriptors = 2;

    // Shaderから参照できるようにする
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

    HRESULT hr = device->CreateDescriptorHeap(
        &heapDesc,
        IID_PPV_ARGS(descriptorHeap_.GetAddressOf())
    );

    CheckResult(hr, "GPUParticle DescriptorHeap Create Failed");

    // ディスクリプタ1個分のサイズを取得する
    UINT descriptorSize = dxCommon_->GetDescriptorSizeSRV();

    // -------------------------------------
    // SRV
    // -------------------------------------

    // 先頭のハンドルを取得する
    particleSRVCPUHandle_ = descriptorHeap_->GetCPUDescriptorHandleForHeapStart();
    particleSRVGPUHandle_ = descriptorHeap_->GetGPUDescriptorHandleForHeapStart();

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};

    srvDesc.Format = DXGI_FORMAT_UNKNOWN;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;

    // StructuredBufferの設定
    srvDesc.Buffer.FirstElement = 0;
    srvDesc.Buffer.NumElements = kMaxParticles;
    srvDesc.Buffer.StructureByteStride = sizeof(ParticleCS);
    srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;

    // 読み取り用SRVを生成する
    device->CreateShaderResourceView(
        particleResource_.Get(),
        &srvDesc,
        particleSRVCPUHandle_
    );

    // -------------------------------------
    // UAV
    // -------------------------------------

    // 2番目のハンドルを取得する
    particleUAVCPUHandle_ = particleSRVCPUHandle_;
    particleUAVCPUHandle_.ptr += descriptorSize;

    particleUAVGPUHandle_ = particleSRVGPUHandle_;
    particleUAVGPUHandle_.ptr += descriptorSize;

    D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc{};

    uavDesc.Format = DXGI_FORMAT_UNKNOWN;
    uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;

    // RWStructuredBufferの設定
    uavDesc.Buffer.FirstElement = 0;
    uavDesc.Buffer.NumElements = kMaxParticles;
    uavDesc.Buffer.StructureByteStride = sizeof(ParticleCS);
    uavDesc.Buffer.CounterOffsetInBytes = 0;
    uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_NONE;

    // 書き込み用UAVを生成する
    device->CreateUnorderedAccessView(
        particleResource_.Get(),
        nullptr,
        &uavDesc,
        particleUAVCPUHandle_
    );
}

// =====================================
// 頂点生成
// =====================================

/// <summary>
/// パーティクル用の頂点を生成する
/// </summary>
void GPUParticle::CreateVertexResource() {

    // 四角形を2枚の三角形で作る
    const ParticleVertex vertices[] = {
        { { -1.0f,  1.0f, 0.0f, 1.0f },{ 0.0f, 0.0f } },
        { { 1.0f,  1.0f, 0.0f, 1.0f },{ 1.0f, 0.0f } },
        { { -1.0f, -1.0f, 0.0f, 1.0f },{ 0.0f, 1.0f } },

        { { -1.0f, -1.0f, 0.0f, 1.0f },{ 0.0f, 1.0f } },
        { { 1.0f,  1.0f, 0.0f, 1.0f },{ 1.0f, 0.0f } },
        { { 1.0f, -1.0f, 0.0f, 1.0f },{ 1.0f, 1.0f } }
    };

    // 頂点用Resourceを生成する
    vertexResource_ = dxCommon_->CreateBufferResource(sizeof(vertices));

    // 頂点データを書き込む
    void* vertexData = nullptr;

    HRESULT hr = vertexResource_->Map(0, nullptr, &vertexData);

    CheckResult(hr, "GPUParticle Vertex Map Failed");

    std::memcpy(vertexData, vertices, sizeof(vertices));

    vertexResource_->Unmap(0, nullptr);

    // VertexBufferViewを設定する
    vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
    vertexBufferView_.SizeInBytes = sizeof(vertices);
    vertexBufferView_.StrideInBytes = sizeof(ParticleVertex);
}

// =====================================
// PerView生成
// =====================================

/// <summary>
/// カメラ用Resourceを生成する
/// </summary>
void GPUParticle::CreatePerViewResource() {

    // 定数バッファを生成する
    perViewResource_ = dxCommon_->CreateBufferResource(256);

    // CPUから行列を書き込めるようにする
    HRESULT hr = perViewResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&perViewData_)
    );

    CheckResult(hr, "GPUParticle PerView Map Failed");

    // 行列を初期化する
    perViewData_->viewProjection = MakeIdentity4x4();
    perViewData_->billboardMatrix = MakeIdentity4x4();
}

// =====================================
// RootSignature
// =====================================

/// <summary>
/// RootSignatureを生成する
/// </summary>
void GPUParticle::CreateRootSignatures() {

    ID3D12Device* device = dxCommon_->GetDevice();

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // UAV用DescriptorRange
    D3D12_DESCRIPTOR_RANGE uavRange{};

    uavRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
    uavRange.BaseShaderRegister = 0;
    uavRange.NumDescriptors = 1;
    uavRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER computeParameters[1]{};

    // Particle用UAV (u0)
    computeParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    computeParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    computeParameters[0].DescriptorTable.NumDescriptorRanges = 1;
    computeParameters[0].DescriptorTable.pDescriptorRanges = &uavRange;

    D3D12_ROOT_SIGNATURE_DESC computeDesc{};

    computeDesc.NumParameters = _countof(computeParameters);
    computeDesc.pParameters = computeParameters;
    computeDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    // ComputeShader用RootSignatureを生成する
    computeRootSignature_ = CreateRootSignature(device, computeDesc);

    // -------------------------------------
    // GraphicsShader
    // -------------------------------------

    // SRV用DescriptorRange
    D3D12_DESCRIPTOR_RANGE srvRange{};

    srvRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    srvRange.BaseShaderRegister = 0;
    srvRange.NumDescriptors = 1;
    srvRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER graphicsParameters[2]{};

    // Particle用SRV (t0)
    graphicsParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    graphicsParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    graphicsParameters[0].DescriptorTable.NumDescriptorRanges = 1;
    graphicsParameters[0].DescriptorTable.pDescriptorRanges = &srvRange;

    // PerView用CBV (b0)
    graphicsParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    graphicsParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    graphicsParameters[1].Descriptor.ShaderRegister = 0;

    D3D12_ROOT_SIGNATURE_DESC graphicsDesc{};

    graphicsDesc.NumParameters = _countof(graphicsParameters);
    graphicsDesc.pParameters = graphicsParameters;
    graphicsDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    // GraphicsShader用RootSignatureを生成する
    graphicsRootSignature_ = CreateRootSignature(device, graphicsDesc);
}

// =====================================
// ComputePipeline
// =====================================

/// <summary>
/// ComputeShader用PSOを生成する
/// </summary>
void GPUParticle::CreateComputePipeline() {

    const wchar_t* shaderPath = L"resources/shaders/3d/InitializeParticle.CS.hlsl";

    // ComputeShaderをコンパイルする
    auto computeShader = dxCommon_->CompileShader(shaderPath, L"cs_6_0");

    if (computeShader == nullptr) {
        throw std::runtime_error("InitializeParticle Compile Failed");
    }

    D3D12_COMPUTE_PIPELINE_STATE_DESC pipelineDesc{};

    // RootSignatureを設定する
    pipelineDesc.pRootSignature = computeRootSignature_.Get();

    // ComputeShaderを設定する
    pipelineDesc.CS = {
        computeShader->GetBufferPointer(),
        computeShader->GetBufferSize()
    };

    // ComputePipelineを生成する
    HRESULT hr = dxCommon_->GetDevice()->CreateComputePipelineState(
        &pipelineDesc,
        IID_PPV_ARGS(computePipelineState_.GetAddressOf())
    );

    CheckResult(hr, "GPUParticle ComputePipeline Create Failed");
}

// =====================================
// GraphicsPipeline
// =====================================

/// <summary>
/// 描画用PSOを生成する
/// </summary>
void GPUParticle::CreateGraphicsPipeline() {

    // -------------------------------------
    // Shader
    // -------------------------------------

    const wchar_t* vsPath = L"resources/shaders/3d/GPUParticle.VS.hlsl";
    const wchar_t* psPath = L"resources/shaders/3d/GPUParticle.PS.hlsl";

    // Shaderをコンパイルする
    auto vertexShader = dxCommon_->CompileShader(vsPath, L"vs_6_0");
    auto pixelShader = dxCommon_->CompileShader(psPath, L"ps_6_0");

    if (vertexShader == nullptr || pixelShader == nullptr) {
        throw std::runtime_error("GPUParticle Shader Compile Failed");
    }

    // -------------------------------------
    // InputLayout
    // -------------------------------------

    D3D12_INPUT_ELEMENT_DESC inputElements[2]{};

    // 頂点座標
    inputElements[0].SemanticName = "POSITION";
    inputElements[0].Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    inputElements[0].AlignedByteOffset = 0;

    // UV座標
    inputElements[1].SemanticName = "TEXCOORD";
    inputElements[1].Format = DXGI_FORMAT_R32G32_FLOAT;
    inputElements[1].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;

    // -------------------------------------
    // Rasterizer
    // -------------------------------------

    D3D12_RASTERIZER_DESC rasterizer{};

    rasterizer.FillMode = D3D12_FILL_MODE_SOLID;

    // 表裏の両方を描画する
    rasterizer.CullMode = D3D12_CULL_MODE_NONE;

    rasterizer.DepthClipEnable = TRUE;

    // -------------------------------------
    // DepthStencil
    // -------------------------------------

    D3D12_DEPTH_STENCIL_DESC depthStencil{};

    // 深度テストを有効にする
    depthStencil.DepthEnable = TRUE;

    // 深度は書き込まない
    depthStencil.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    depthStencil.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;

    // ステンシルは使用しない
    depthStencil.StencilEnable = FALSE;
    depthStencil.StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK;
    depthStencil.StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK;

    depthStencil.FrontFace = {
        D3D12_STENCIL_OP_KEEP,
        D3D12_STENCIL_OP_KEEP,
        D3D12_STENCIL_OP_KEEP,
        D3D12_COMPARISON_FUNC_ALWAYS
    };

    depthStencil.BackFace = depthStencil.FrontFace;

    // -------------------------------------
    // Blend
    // -------------------------------------

    D3D12_BLEND_DESC blendDesc{};

    auto& renderTarget = blendDesc.RenderTarget[0];

    // 通常のアルファブレンド
    renderTarget.BlendEnable = TRUE;
    renderTarget.SrcBlend = D3D12_BLEND_SRC_ALPHA;
    renderTarget.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    renderTarget.BlendOp = D3D12_BLEND_OP_ADD;

    renderTarget.SrcBlendAlpha = D3D12_BLEND_ONE;
    renderTarget.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    renderTarget.BlendOpAlpha = D3D12_BLEND_OP_ADD;

    renderTarget.LogicOp = D3D12_LOGIC_OP_NOOP;
    renderTarget.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    // -------------------------------------
    // PSO
    // -------------------------------------

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineDesc{};

    // RootSignature
    pipelineDesc.pRootSignature = graphicsRootSignature_.Get();

    // InputLayout
    pipelineDesc.InputLayout = {
        inputElements,
        _countof(inputElements)
    };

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
    pipelineDesc.RasterizerState = rasterizer;
    pipelineDesc.DepthStencilState = depthStencil;
    pipelineDesc.BlendState = blendDesc;

    // RenderTarget
    pipelineDesc.NumRenderTargets = 1;
    pipelineDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    pipelineDesc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;

    // 三角形で描画する
    pipelineDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

    pipelineDesc.SampleDesc.Count = 1;
    pipelineDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    // GraphicsPipelineを生成する
    HRESULT hr = dxCommon_->GetDevice()->CreateGraphicsPipelineState(
        &pipelineDesc,
        IID_PPV_ARGS(graphicsPipelineState_.GetAddressOf())
    );

    CheckResult(hr, "GPUParticle GraphicsPipeline Create Failed");
}

/// <summary>
/// GPUでパーティクルを初期化する
/// </summary>
void GPUParticle::InitializeParticles() {

    auto* commandList = dxCommon_->GetCommandList();

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    D3D12_RESOURCE_BARRIER barrier{};

    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = particleResource_.Get();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    // 書き込み可能な状態に変更する
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;

    commandList->ResourceBarrier(1, &barrier);

    // -------------------------------------
    // DescriptorHeap
    // -------------------------------------

    ID3D12DescriptorHeap* heaps[] = {
        descriptorHeap_.Get()
    };

    commandList->SetDescriptorHeaps(1, heaps);

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // RootSignatureを設定する
    commandList->SetComputeRootSignature(computeRootSignature_.Get());

    // PSOを設定する
    commandList->SetPipelineState(computePipelineState_.Get());

    // 書き込み用UAVを設定する
    commandList->SetComputeRootDescriptorTable(0, particleUAVGPUHandle_);

    // グループ数を計算する
    uint32_t groupCount = (kMaxParticles + kThreadCount - 1) / kThreadCount;

    // GPUで1024個を初期化する
    commandList->Dispatch(groupCount, 1, 1);

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    // 読み取り可能な状態に変更する
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;

    commandList->ResourceBarrier(1, &barrier);

    // -------------------------------------
    // DescriptorHeapを戻す
    // -------------------------------------

    ID3D12DescriptorHeap* commonHeaps[] = {
        dxCommon_->GetSRVDescriptorHeap()
    };

    // 通常描画用のHeapに戻す
    commandList->SetDescriptorHeaps(1, commonHeaps);
}

// =====================================
// 更新
// =====================================

/// <summary>
/// カメラ行列を更新する
/// </summary>
/// <param name="viewProjection">ビュー射影行列</param>
/// <param name="billboardMatrix">ビルボード行列</param>
void GPUParticle::Update(const Matrix4x4& viewProjection, const Matrix4x4& billboardMatrix) {

    // ビュー射影行列を設定する
    perViewData_->viewProjection = viewProjection;

    // ビルボード行列を設定する
    perViewData_->billboardMatrix = billboardMatrix;
}

// =====================================
// 描画
// =====================================

/// <summary>
/// GPUパーティクルを描画する
/// </summary>
void GPUParticle::Draw() {

    auto* commandList = dxCommon_->GetCommandList();

    // -------------------------------------
    // DescriptorHeap
    // -------------------------------------

    ID3D12DescriptorHeap* heaps[] = {
        descriptorHeap_.Get()
    };

    commandList->SetDescriptorHeaps(1, heaps);

    // -------------------------------------
    // 描画設定
    // -------------------------------------

    commandList->SetGraphicsRootSignature(graphicsRootSignature_.Get());
    commandList->SetPipelineState(graphicsPipelineState_.Get());

    // 三角形で描画する
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // 頂点を設定する
    commandList->IASetVertexBuffers(0, 1, &vertexBufferView_);

    // Particle用SRVを設定する
    commandList->SetGraphicsRootDescriptorTable(0, particleSRVGPUHandle_);

    // カメラ用CBVを設定する
    commandList->SetGraphicsRootConstantBufferView(1, perViewResource_->GetGPUVirtualAddress());

    // 1024個のパーティクルを描画する
    commandList->DrawInstanced(6, kMaxParticles, 0, 0);

    // -------------------------------------
    // DescriptorHeapを戻す
    // -------------------------------------

    ID3D12DescriptorHeap* commonHeaps[] = {
        dxCommon_->GetSRVDescriptorHeap()
    };

    // 通常描画用のHeapに戻す
    commandList->SetDescriptorHeaps(1, commonHeaps);
}

// =====================================
// 終了
// =====================================

/// <summary>
/// GPUパーティクルを解放する
/// </summary>
void GPUParticle::Finalize() {

    // Mapを解除する
    if (perViewResource_ != nullptr && perViewData_ != nullptr) {

        perViewResource_->Unmap(0, nullptr);
        perViewData_ = nullptr;
    }

    // Resourceを解放する
    particleResource_.Reset();
    vertexResource_.Reset();
    perViewResource_.Reset();

    // DescriptorHeapを解放する
    descriptorHeap_.Reset();

    // ComputeShader関連を解放する
    computePipelineState_.Reset();
    computeRootSignature_.Reset();

    // GraphicsShader関連を解放する
    graphicsPipelineState_.Reset();
    graphicsRootSignature_.Reset();

    // ハンドルを初期化する
    particleSRVCPUHandle_ = {};
    particleSRVGPUHandle_ = {};
    particleUAVCPUHandle_ = {};
    particleUAVGPUHandle_ = {};

    vertexBufferView_ = {};

    dxCommon_ = nullptr;
}