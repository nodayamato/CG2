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

    // Emitterと時間用Resourceを生成する
    CreateEmitterResources();

    // RootSignatureを生成する
    CreateRootSignatures();

    // PSOを生成する
    CreateComputePipeline();
    CreateGraphicsPipeline();

    // GPUでパーティクルを初期化する
    InitializeParticles();
}

/// <summary>
/// UAV用Resourceを生成する
/// </summary>
/// <param name="size">バッファサイズ</param>
/// <returns>生成したResource</returns>
ComPtr<ID3D12Resource> GPUParticle::CreateUAVResource(uint64_t size) {

    ComPtr<ID3D12Resource> resource;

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

    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resourceDesc.Width = size;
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
        IID_PPV_ARGS(resource.GetAddressOf())
    );

    CheckResult(hr, "GPUParticle UAV Resource Create Failed");

    return resource;
}

/// <summary>
/// パーティクル用Resourceを生成する
/// </summary>
void GPUParticle::CreateParticleResource() {

    //-------------------------------------
    // Particle
    //-------------------------------------

    // パーティクルの最大数分を確保する
    particleResource_ = CreateUAVResource(sizeof(ParticleCS) * kMaxParticles);

    // Resourceに名前を設定する
    particleResource_->SetName(L"GPUParticle Buffer");

    //-------------------------------------
    // FreeListIndex
    //-------------------------------------

    // 次に使用する空き番号を確保する
    freeListIndexResource_ = CreateUAVResource(sizeof(int32_t));

    // Resourceに名前を設定する
    freeListIndexResource_->SetName(L"GPUParticle FreeListIndex");

    //-------------------------------------
    // FreeList
    //-------------------------------------

    // 使用可能な番号を最大数分確保する
    freeListResource_ = CreateUAVResource(sizeof(uint32_t) * kMaxParticles);

    // Resourceに名前を設定する
    freeListResource_->SetName(L"GPUParticle FreeList");
}

/// <summary>
/// パーティクル用のSRVとUAVを生成する
/// </summary>
void GPUParticle::CreateViews() {

    // Deviceを取得する
    auto device = dxCommon_->GetDevice();

    //-------------------------------------
    // DescriptorHeap
    //-------------------------------------

    // DescriptorHeapの設定
    D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.NumDescriptors = 4;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

    // DescriptorHeapを生成する
    HRESULT hr = device->CreateDescriptorHeap(
        &heapDesc,
        IID_PPV_ARGS(descriptorHeap_.GetAddressOf())
    );

    CheckResult(hr, "GPUParticle DescriptorHeap");

    // Descriptorのサイズを取得する
    UINT descriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    // Heapの先頭を取得する
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle = descriptorHeap_->GetCPUDescriptorHandleForHeapStart();
    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = descriptorHeap_->GetGPUDescriptorHandleForHeapStart();

    //-------------------------------------
    // Particle SRV
    //-------------------------------------

    // SRVのハンドルを取得する
    particleSRVCPUHandle_ = cpuHandle;
    particleSRVGPUHandle_ = gpuHandle;

    // SRVの設定
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_UNKNOWN;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Buffer.FirstElement = 0;
    srvDesc.Buffer.NumElements = kMaxParticles;
    srvDesc.Buffer.StructureByteStride = sizeof(ParticleCS);

    // パーティクル用SRVを生成する
    device->CreateShaderResourceView(
        particleResource_.Get(),
        &srvDesc,
        particleSRVCPUHandle_
    );

    //-------------------------------------
    // Particle UAV
    //-------------------------------------

    // 次のDescriptorに移動する
    particleUAVCPUHandle_ = cpuHandle;
    particleUAVCPUHandle_.ptr += descriptorSize;

    particleUAVGPUHandle_ = gpuHandle;
    particleUAVGPUHandle_.ptr += descriptorSize;

    // UAVの設定
    D3D12_UNORDERED_ACCESS_VIEW_DESC particleUAVDesc{};
    particleUAVDesc.Format = DXGI_FORMAT_UNKNOWN;
    particleUAVDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
    particleUAVDesc.Buffer.FirstElement = 0;
    particleUAVDesc.Buffer.NumElements = kMaxParticles;
    particleUAVDesc.Buffer.StructureByteStride = sizeof(ParticleCS);

    // パーティクル用UAVを生成する
    device->CreateUnorderedAccessView(
        particleResource_.Get(),
        nullptr,
        &particleUAVDesc,
        particleUAVCPUHandle_
    );

    //-------------------------------------
    // FreeListIndex UAV
    //-------------------------------------

    // 次のDescriptorに移動する
    freeListIndexUAVCPUHandle_ = cpuHandle;
    freeListIndexUAVCPUHandle_.ptr += descriptorSize * 2;

    // UAVの設定
    D3D12_UNORDERED_ACCESS_VIEW_DESC freeListIndexUAVDesc{};
    freeListIndexUAVDesc.Format = DXGI_FORMAT_UNKNOWN;
    freeListIndexUAVDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
    freeListIndexUAVDesc.Buffer.FirstElement = 0;
    freeListIndexUAVDesc.Buffer.NumElements = 1;
    freeListIndexUAVDesc.Buffer.StructureByteStride = sizeof(int32_t);

    // FreeListIndex用UAVを生成する
    device->CreateUnorderedAccessView(
        freeListIndexResource_.Get(),
        nullptr,
        &freeListIndexUAVDesc,
        freeListIndexUAVCPUHandle_
    );

    //-------------------------------------
    // FreeList UAV
    //-------------------------------------

    // 次のDescriptorに移動する
    freeListUAVCPUHandle_ = cpuHandle;
    freeListUAVCPUHandle_.ptr += descriptorSize * 3;

    // UAVの設定
    D3D12_UNORDERED_ACCESS_VIEW_DESC freeListUAVDesc{};
    freeListUAVDesc.Format = DXGI_FORMAT_UNKNOWN;
    freeListUAVDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
    freeListUAVDesc.Buffer.FirstElement = 0;
    freeListUAVDesc.Buffer.NumElements = kMaxParticles;
    freeListUAVDesc.Buffer.StructureByteStride = sizeof(uint32_t);

    // FreeList用UAVを生成する
    device->CreateUnorderedAccessView(
        freeListResource_.Get(),
        nullptr,
        &freeListUAVDesc,
        freeListUAVCPUHandle_
    );
}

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

/// <summary>
/// Emitterと時間用Resourceを生成する
/// </summary>
void GPUParticle::CreateEmitterResources() {

    // -------------------------------------
    // Emitter
    // -------------------------------------

    // Emitter用Resourceを生成する
    emitterResource_ = dxCommon_->CreateBufferResource(256);

    HRESULT hr = emitterResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&emitterData_)
    );

    CheckResult(hr, "GPUParticle Emitter Map Failed");

    // 全要素を初期化する
    *emitterData_ = {};

    // 発生位置
    emitterData_->translate = { 0.0f, 0.0f, 0.0f };

    // 発生半径
    emitterData_->radius = 1.0f;

    // 1回の発生数
    emitterData_->count = 10;

    // 発生間隔
    emitterData_->frequency = 0.5f;

    // 経過時間
    emitterData_->frequencyTime = 0.0f;

    // 発生許可
    emitterData_->emit = 0;

    // -------------------------------------
    // PerFrame
    // -------------------------------------

    // 時間用Resourceを生成する
    perFrameResource_ = dxCommon_->CreateBufferResource(256);

    hr = perFrameResource_->Map(
        0,
        nullptr,
        reinterpret_cast<void**>(&perFrameData_)
    );

    CheckResult(hr, "GPUParticle PerFrame Map Failed");

    // 時間情報を初期化する
    *perFrameData_ = {};

    perFrameData_->time = 0.0f;
    perFrameData_->deltaTime = kDeltaTime;
}

/// <summary>
/// RootSignatureを生成する
/// </summary>
void GPUParticle::CreateRootSignatures() {

    ID3D12Device* device = dxCommon_->GetDevice();

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    D3D12_DESCRIPTOR_RANGE uavRange{};

    uavRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
    uavRange.BaseShaderRegister = 0;

    // Particle・FreeListIndex・FreeListの3個分
    uavRange.NumDescriptors = 3;
    uavRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER computeParameters[3]{};

    // ParticleとFreeList用UAV
    computeParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    computeParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    computeParameters[0].DescriptorTable.NumDescriptorRanges = 1;
    computeParameters[0].DescriptorTable.pDescriptorRanges = &uavRange;

    // Emitter用CBV (b0)
    computeParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    computeParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    computeParameters[1].Descriptor.ShaderRegister = 0;

    // PerFrame用CBV (b1)
    computeParameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    computeParameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    computeParameters[2].Descriptor.ShaderRegister = 1;

    D3D12_ROOT_SIGNATURE_DESC computeDesc{};

    computeDesc.NumParameters = _countof(computeParameters);
    computeDesc.pParameters = computeParameters;
    computeDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    // ComputeShader用RootSignatureを生成する
    computeRootSignature_ = CreateRootSignature(device, computeDesc);

    // -------------------------------------
    // GraphicsShader
    // -------------------------------------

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

/// <summary>
/// ComputeShader用PSOを生成する
/// </summary>
void GPUParticle::CreateComputePipeline() {

    ID3D12Device* device = dxCommon_->GetDevice();

    // -------------------------------------
    // InitializeParticle
    // -------------------------------------

    const wchar_t* initializePath = L"resources/shaders/particle/InitializeParticle.CS.hlsl";

    // 初期化用Shaderをコンパイルする
    auto initializeShader = dxCommon_->CompileShader(initializePath, L"cs_6_0");

    if (initializeShader == nullptr) {
        throw std::runtime_error("InitializeParticle Compile Failed");
    }

    D3D12_COMPUTE_PIPELINE_STATE_DESC pipelineDesc{};

    // RootSignatureを設定する
    pipelineDesc.pRootSignature = computeRootSignature_.Get();

    // 初期化用ComputeShader
    pipelineDesc.CS = {
        initializeShader->GetBufferPointer(),
        initializeShader->GetBufferSize()
    };

    // 初期化用PSOを生成する
    HRESULT hr = device->CreateComputePipelineState(
        &pipelineDesc,
        IID_PPV_ARGS(computePipelineState_.GetAddressOf())
    );

    CheckResult(hr, "InitializeParticle PSO Create Failed");

    // -------------------------------------
    // EmitParticle
    // -------------------------------------

    const wchar_t* emitPath = L"resources/shaders/particle/EmitParticle.CS.hlsl";

    // 発生用Shaderをコンパイルする
    auto emitShader = dxCommon_->CompileShader(emitPath, L"cs_6_0");

    if (emitShader == nullptr) {
        throw std::runtime_error("EmitParticle Compile Failed");
    }

    // 発生用ComputeShader
    pipelineDesc.CS = {
        emitShader->GetBufferPointer(),
        emitShader->GetBufferSize()
    };

    // 発生用PSOを生成する
    hr = device->CreateComputePipelineState(
        &pipelineDesc,
        IID_PPV_ARGS(emitPipelineState_.GetAddressOf())
    );

    CheckResult(hr, "EmitParticle PSO Create Failed");

    //-------------------------------------
    // 更新用ComputeShader
    //-------------------------------------

    // 更新用Shaderを読み込む
    auto updateShaderBlob = dxCommon_->CompileShader(
        L"resources/shaders/particle/UpdateParticle.CS.hlsl",
        L"cs_6_0"
    );

    // PipelineStateの設定
    D3D12_COMPUTE_PIPELINE_STATE_DESC updatePipelineDesc{};

    // RootSignatureを設定する
    updatePipelineDesc.pRootSignature = computeRootSignature_.Get();

    // ComputeShaderを設定する
    updatePipelineDesc.CS = {
        updateShaderBlob->GetBufferPointer(),
        updateShaderBlob->GetBufferSize()
    };

    // PipelineStateを生成する
    HRESULT updateHr = dxCommon_->GetDevice()->CreateComputePipelineState(
        &updatePipelineDesc,
        IID_PPV_ARGS(updatePipelineState_.GetAddressOf())
    );

    // 生成結果を確認する
    CheckResult(updateHr, "UpdateParticle PipelineState");
}

/// <summary>
/// 描画用PSOを生成する
/// </summary>
void GPUParticle::CreateGraphicsPipeline() {

    // -------------------------------------
    // Shader
    // -------------------------------------

    const wchar_t* vsPath = L"resources/shaders/particle/GPUParticle.VS.hlsl";
    const wchar_t* psPath = L"resources/shaders/particle/GPUParticle.PS.hlsl";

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

    // 加算合成
    renderTarget.BlendEnable = TRUE;
    renderTarget.SrcBlend = D3D12_BLEND_SRC_ALPHA;
    renderTarget.DestBlend = D3D12_BLEND_ONE;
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

    // Particleを書き込み状態にする
    TransitionResource(
        particleResource_.Get(),
        D3D12_RESOURCE_STATE_COMMON,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS
    );

    // FreeListIndexを書き込み状態にする
    TransitionResource(
        freeListIndexResource_.Get(),
        D3D12_RESOURCE_STATE_COMMON,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS
    );

    // FreeListを書き込み状態にする
    TransitionResource(
        freeListResource_.Get(),
        D3D12_RESOURCE_STATE_COMMON,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS
    );

    // -------------------------------------
    // DescriptorHeap
    // -------------------------------------

    ID3D12DescriptorHeap* heaps[] = { descriptorHeap_.Get() };

    // パーティクル用Heapを設定する
    commandList->SetDescriptorHeaps(1, heaps);

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // RootSignatureを設定する
    commandList->SetComputeRootSignature(computeRootSignature_.Get());

    // 初期化用PSOを設定する
    commandList->SetPipelineState(computePipelineState_.Get());

    // 3つのUAVを設定する
    commandList->SetComputeRootDescriptorTable(0, particleUAVGPUHandle_);

    // Emitter用CBVを設定する
    commandList->SetComputeRootConstantBufferView(1, emitterResource_->GetGPUVirtualAddress());

    // PerFrame用CBVを設定する
    commandList->SetComputeRootConstantBufferView(2, perFrameResource_->GetGPUVirtualAddress());

    // グループ数を計算する
    uint32_t groupCount = (kMaxParticles + kThreadCount - 1) / kThreadCount;

    // ParticleとFreeListを初期化する
    commandList->Dispatch(groupCount, 1, 1);

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    // Particleの状態を戻す
    TransitionResource(
        particleResource_.Get(),
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_COMMON
    );

    // FreeListIndexの状態を戻す
    TransitionResource(
        freeListIndexResource_.Get(),
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_COMMON
    );

    // FreeListの状態を戻す
    TransitionResource(
        freeListResource_.Get(),
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_COMMON
    );

    // -------------------------------------
    // DescriptorHeapを戻す
    // -------------------------------------

    ID3D12DescriptorHeap* commonHeaps[] = { dxCommon_->GetSRVDescriptorHeap() };

    // 通常描画用のHeapに戻す
    commandList->SetDescriptorHeaps(1, commonHeaps);
}

/// <summary>
/// Resourceの状態を変更する
/// </summary>
/// <param name="resource">変更するResource</param>
/// <param name="before">変更前の状態</param>
/// <param name="after">変更後の状態</param>
void GPUParticle::TransitionResource(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {

    D3D12_RESOURCE_BARRIER barrier{};

    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;

    // 変更対象のResource
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

    // 変更前と変更後の状態
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;

    // Resourceの状態を変更する
    dxCommon_->GetCommandList()->ResourceBarrier(1, &barrier);
}

/// <summary>
/// Emitterの発生間隔を更新する
/// </summary>
void GPUParticle::UpdateEmitter() {

    // 経過時間を加算する
    emitterData_->frequencyTime += perFrameData_->deltaTime;

    // 発生間隔を超えた場合
    if (emitterData_->frequencyTime >= emitterData_->frequency) {

        // 発生間隔分の時間を減らす
        emitterData_->frequencyTime -= emitterData_->frequency;

        // 発生を許可する
        emitterData_->emit = 1;
    }
    else {

        // 発生を許可しない
        emitterData_->emit = 0;
    }
}

/// <summary>
/// GPUパーティクルを更新する
/// </summary>
/// <param name="viewProjection">ビュー射影行列</param>
/// <param name="billboardMatrix">ビルボード行列</param>
void GPUParticle::Update(const Matrix4x4& viewProjection, const Matrix4x4& billboardMatrix) {

    // -------------------------------------
    // PerView
    // -------------------------------------

    // カメラ行列を更新する
    perViewData_->viewProjection = viewProjection;
    perViewData_->billboardMatrix = billboardMatrix;

    // -------------------------------------
    // PerFrame
    // -------------------------------------

    // 1フレームの経過時間
    perFrameData_->deltaTime = kDeltaTime;

    // 開始時からの経過時間
    perFrameData_->time += perFrameData_->deltaTime;

    // -------------------------------------
    // Emitter
    // -------------------------------------

    UpdateEmitter();
}

/// <summary>
/// パーティクルを発生させる
/// </summary>
void GPUParticle::EmitParticles() {

    // コマンドリストを取得する
    auto* commandList = dxCommon_->GetCommandList();

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    // パーティクルをUAVに変更する
    TransitionResource(
        particleResource_.Get(),
        D3D12_RESOURCE_STATE_COMMON,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS
    );

    // FreeListIndexをUAVに変更する
    TransitionResource(
        freeListIndexResource_.Get(),
        D3D12_RESOURCE_STATE_COMMON,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS
    );

    // FreeListをUAVに変更する
    TransitionResource(
        freeListResource_.Get(),
        D3D12_RESOURCE_STATE_COMMON,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS
    );

    // -------------------------------------
    // DescriptorHeap
    // -------------------------------------

    // パーティクル用Heapを設定する
    ID3D12DescriptorHeap* descriptorHeaps[] = { descriptorHeap_.Get() };
    commandList->SetDescriptorHeaps(1, descriptorHeaps);

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // RootSignatureを設定する
    commandList->SetComputeRootSignature(computeRootSignature_.Get());

    // 発生用PipelineStateを設定する
    commandList->SetPipelineState(emitPipelineState_.Get());

    // 3つのUAVを設定する
    commandList->SetComputeRootDescriptorTable(0, particleUAVGPUHandle_);

    // Emitterの情報を設定する
    commandList->SetComputeRootConstantBufferView(1, emitterResource_->GetGPUVirtualAddress());

    // フレーム情報を設定する
    commandList->SetComputeRootConstantBufferView(2, perFrameResource_->GetGPUVirtualAddress());

    // パーティクルを発生させる
    commandList->Dispatch(1, 1, 1);
}

/// <summary>
/// パーティクルを更新する
/// </summary>
void GPUParticle::UpdateParticles() {

    // コマンドリストを取得する
    auto* commandList = dxCommon_->GetCommandList();

    // -------------------------------------
    // UAV Barrier
    // -------------------------------------

    // UAV Barrierの設定
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;

    // すべてのUAVを対象にする
    barrier.UAV.pResource = nullptr;

    // 発生処理の完了を保証する
    commandList->ResourceBarrier(1, &barrier);

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // RootSignatureを設定する
    commandList->SetComputeRootSignature(computeRootSignature_.Get());

    // 更新用PipelineStateを設定する
    commandList->SetPipelineState(updatePipelineState_.Get());

    // 3つのUAVを設定する
    commandList->SetComputeRootDescriptorTable(0, particleUAVGPUHandle_);

    // Emitterの情報を設定する
    commandList->SetComputeRootConstantBufferView(1, emitterResource_->GetGPUVirtualAddress());

    // フレーム情報を設定する
    commandList->SetComputeRootConstantBufferView(2, perFrameResource_->GetGPUVirtualAddress());

    // グループ数を計算する
    uint32_t groupCount = (kMaxParticles + kThreadCount - 1) / kThreadCount;

    // 全パーティクルを更新する
    commandList->Dispatch(groupCount, 1, 1);

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    // パーティクルをSRVに変更する
    TransitionResource(
        particleResource_.Get(),
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE
    );

    // FreeListIndexをCOMMONに戻す
    TransitionResource(
        freeListIndexResource_.Get(),
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_COMMON
    );

    // FreeListをCOMMONに戻す
    TransitionResource(
        freeListResource_.Get(),
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_COMMON
    );
}

/// <summary>
/// GPUパーティクルを描画する
/// </summary>
void GPUParticle::Draw() {

    auto* commandList = dxCommon_->GetCommandList();

    // -------------------------------------
    // Particle発生
    // -------------------------------------

    // GPUでパーティクルを発生させる
    EmitParticles();

    // パーティクルを更新する
    UpdateParticles();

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

    // 1024個分を描画する
    commandList->DrawInstanced(6, kMaxParticles, 0, 0);

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    // 次のフレームに備えて状態を戻す
    TransitionResource(
        particleResource_.Get(),
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_COMMON
    );

    // -------------------------------------
    // DescriptorHeapを戻す
    // -------------------------------------

    ID3D12DescriptorHeap* commonHeaps[] = {
        dxCommon_->GetSRVDescriptorHeap()
    };

    // 通常描画用のHeapに戻す
    commandList->SetDescriptorHeaps(1, commonHeaps);
}

/// <summary>
/// GPUパーティクルを解放する
/// </summary>
void GPUParticle::Finalize() {

    // -------------------------------------
    // Map解除
    // -------------------------------------

    if (perViewResource_ != nullptr && perViewData_ != nullptr) {
        perViewResource_->Unmap(0, nullptr);
        perViewData_ = nullptr;
    }

    if (emitterResource_ != nullptr && emitterData_ != nullptr) {
        emitterResource_->Unmap(0, nullptr);
        emitterData_ = nullptr;
    }

    if (perFrameResource_ != nullptr && perFrameData_ != nullptr) {
        perFrameResource_->Unmap(0, nullptr);
        perFrameData_ = nullptr;
    }

    // -------------------------------------
    // Resource
    // -------------------------------------

    // パーティクル用Resourceを解放する
    particleResource_.Reset();
    vertexResource_.Reset();
    perViewResource_.Reset();
    emitterResource_.Reset();
    perFrameResource_.Reset();

    // FreeList用Resourceを解放する
    freeListIndexResource_.Reset();
    freeListResource_.Reset();

    // -------------------------------------
    // DescriptorHeap
    // -------------------------------------

    // DescriptorHeapを解放する
    descriptorHeap_.Reset();

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // ComputeShader用PSOを解放する
    computePipelineState_.Reset();
    emitPipelineState_.Reset();
    updatePipelineState_.Reset();

    // RootSignatureを解放する
    computeRootSignature_.Reset();

    // -------------------------------------
    // GraphicsShader
    // -------------------------------------

    // 描画用PSOを解放する
    graphicsPipelineState_.Reset();

    // RootSignatureを解放する
    graphicsRootSignature_.Reset();

    // -------------------------------------
    // 初期化
    // -------------------------------------

    // DescriptorHandleを初期化する
    particleSRVCPUHandle_ = {};
    particleSRVGPUHandle_ = {};
    particleUAVCPUHandle_ = {};
    particleUAVGPUHandle_ = {};
    freeListIndexUAVCPUHandle_ = {};
    freeListUAVCPUHandle_ = {};

    // VertexBufferViewを初期化する
    vertexBufferView_ = {};

    // DirectX共通処理を解除する
    dxCommon_ = nullptr;
}