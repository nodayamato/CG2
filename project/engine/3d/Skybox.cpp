#include "engine/3d/Skybox.h"
#include "engine/base/DirectXCommon.h"
#include "engine/base/Logger.h"
#include "engine/2d/TextureManager.h"

#include <cassert>
#include <cstring>
#include <stdexcept>

/// <summary>
/// Skyboxを初期化する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
/// <param name="textureManager">テクスチャ管理</param>
/// <param name="filePath">テクスチャのファイルパス</param>
void Skybox::Initialize(DirectXCommon* dxCommon, TextureManager* textureManager, const std::string& filePath) {

    assert(dxCommon != nullptr);
    assert(textureManager != nullptr);

    // 外部クラスを保持する
    dxCommon_ = dxCommon;
    textureManager_ = textureManager;

    // RootSignatureを生成する
    CreateRootSignature();

    // PSOを生成する
    CreateGraphicsPipeline();

    // 箱の頂点とIndexを生成する
    CreateMesh();

    // 定数バッファを生成する
    CreateConstantBuffer();

    // Cubemapを読み込む
    textureIndex_ = textureManager_->LoadTexture(filePath);
}

/// <summary>
/// RootSignatureを生成する
/// </summary>
void Skybox::CreateRootSignature() {

    // Deviceを取得する
    ID3D12Device* device = dxCommon_->GetDevice();

    assert(device != nullptr);

    // -------------------------------------
    // RootParameter
    // -------------------------------------

    D3D12_ROOT_PARAMETER rootParameters[2]{};

    // WVP・Color b0
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    rootParameters[0].Descriptor.ShaderRegister = 0;

    // -------------------------------------
    // Cubemap
    // -------------------------------------

    // DescriptorRangeを設定する
    D3D12_DESCRIPTOR_RANGE textureRange{};

    textureRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    textureRange.BaseShaderRegister = 0;
    textureRange.NumDescriptors = 1;
    textureRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    // Cubemap t0
    rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[1].DescriptorTable.pDescriptorRanges = &textureRange;
    rootParameters[1].DescriptorTable.NumDescriptorRanges = 1;

    // -------------------------------------
    // Sampler
    // -------------------------------------

    D3D12_STATIC_SAMPLER_DESC sampler{};

    // 線形補間を使用する
    sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;

    // テクスチャの端で補間する
    sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;

    sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    sampler.MaxAnisotropy = 1;
    sampler.MaxLOD = D3D12_FLOAT32_MAX;
    sampler.ShaderRegister = 0;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // -------------------------------------
    // RootSignature設定
    // -------------------------------------

    D3D12_ROOT_SIGNATURE_DESC desc{};

    desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    // RootParameterを設定する
    desc.pParameters = rootParameters;
    desc.NumParameters = _countof(rootParameters);

    // Samplerを設定する
    desc.pStaticSamplers = &sampler;
    desc.NumStaticSamplers = 1;

    // -------------------------------------
    // シリアライズ
    // -------------------------------------

    Microsoft::WRL::ComPtr<ID3DBlob> signatureBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> errorBlob;

    // RootSignatureをシリアライズする
    HRESULT hr = D3D12SerializeRootSignature(
        &desc,
        D3D_ROOT_SIGNATURE_VERSION_1,
        signatureBlob.GetAddressOf(),
        errorBlob.GetAddressOf()
    );

    // シリアライズに失敗した場合
    if (FAILED(hr)) {

        // エラー内容を出力する
        if (errorBlob != nullptr) {
            Logger::Log(static_cast<const char*>(errorBlob->GetBufferPointer()));
        }

        throw std::runtime_error("Skybox root signature serialization failed.");
    }

    // -------------------------------------
    // RootSignature生成
    // -------------------------------------

    hr = device->CreateRootSignature(
        0,
        signatureBlob->GetBufferPointer(),
        signatureBlob->GetBufferSize(),
        IID_PPV_ARGS(rootSignature_.GetAddressOf())
    );

    // 生成に失敗した場合
    if (FAILED(hr)) {
        throw std::runtime_error("Skybox root signature creation failed.");
    }
}

/// <summary>
/// PSOを生成する
/// </summary>
void Skybox::CreateGraphicsPipeline() {

    // Deviceを取得する
    ID3D12Device* device = dxCommon_->GetDevice();

    assert(device != nullptr);

    // -------------------------------------
    // Shader
    // -------------------------------------

    // VertexShaderを読み込む
    auto vertexShader = dxCommon_->CompileShader(
        L"resources/shaders/3d/Skybox.VS.hlsl",
        L"vs_6_0"
    );

    // PixelShaderを読み込む
    auto pixelShader = dxCommon_->CompileShader(
        L"resources/shaders/3d/Skybox.PS.hlsl",
        L"ps_6_0"
    );

    // シェーダーの読み込みを確認する
    if (vertexShader == nullptr || pixelShader == nullptr) {
        throw std::runtime_error("Skybox shader compilation failed.");
    }

    // -------------------------------------
    // InputLayout
    // -------------------------------------

    // 頂点座標だけを使用する
    D3D12_INPUT_ELEMENT_DESC inputElements[1]{};

    inputElements[0].SemanticName = "POSITION";
    inputElements[0].SemanticIndex = 0;
    inputElements[0].Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    inputElements[0].InputSlot = 0;
    inputElements[0].AlignedByteOffset = 0;
    inputElements[0].InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;

    // InputLayoutを設定する
    D3D12_INPUT_LAYOUT_DESC inputLayout{};

    inputLayout.pInputElementDescs = inputElements;
    inputLayout.NumElements = _countof(inputElements);

    // -------------------------------------
    // Rasterizer
    // -------------------------------------

    D3D12_RASTERIZER_DESC rasterizer{};

    // ポリゴンを塗りつぶす
    rasterizer.FillMode = D3D12_FILL_MODE_SOLID;

    // 箱の内側も描画する
    rasterizer.CullMode = D3D12_CULL_MODE_NONE;

    // 深度クリッピングを有効にする
    rasterizer.DepthClipEnable = TRUE;

    // -------------------------------------
    // DepthStencil
    // -------------------------------------

    D3D12_DEPTH_STENCIL_DESC depthStencil{};

    // 深度比較を有効にする
    depthStencil.DepthEnable = TRUE;

    // 深度を書き込まない
    depthStencil.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;

    // 最遠の深度でも描画する
    depthStencil.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;

    // Stencilを使用しない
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
    // BlendState
    // -------------------------------------

    D3D12_BLEND_DESC blend{};

    // 背景は不透明で描画する
    D3D12_RENDER_TARGET_BLEND_DESC& target = blend.RenderTarget[0];

    target.BlendEnable = FALSE;
    target.LogicOpEnable = FALSE;
    target.SrcBlend = D3D12_BLEND_ONE;
    target.DestBlend = D3D12_BLEND_ZERO;
    target.BlendOp = D3D12_BLEND_OP_ADD;
    target.SrcBlendAlpha = D3D12_BLEND_ONE;
    target.DestBlendAlpha = D3D12_BLEND_ZERO;
    target.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    target.LogicOp = D3D12_LOGIC_OP_NOOP;
    target.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    // -------------------------------------
    // PSO
    // -------------------------------------

    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};

    // RootSignatureを設定する
    desc.pRootSignature = rootSignature_.Get();

    // InputLayoutを設定する
    desc.InputLayout = inputLayout;

    // VertexShaderを設定する
    desc.VS = {
        vertexShader->GetBufferPointer(),
        vertexShader->GetBufferSize()
    };

    // PixelShaderを設定する
    desc.PS = {
        pixelShader->GetBufferPointer(),
        pixelShader->GetBufferSize()
    };

    // 描画設定
    desc.RasterizerState = rasterizer;
    desc.DepthStencilState = depthStencil;
    desc.BlendState = blend;

    // 描画先の設定
    desc.NumRenderTargets = 1;
    desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    desc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;

    // 三角形で描画する
    desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

    // サンプリングの設定
    desc.SampleDesc.Count = 1;
    desc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    // PSOを生成する
    HRESULT hr = device->CreateGraphicsPipelineState(
        &desc,
        IID_PPV_ARGS(pipelineState_.GetAddressOf())
    );

    // 生成に失敗した場合
    if (FAILED(hr)) {
        throw std::runtime_error("Skybox PSO creation failed.");
    }
}

/// <summary>
/// 箱の頂点とIndexを生成する
/// </summary>
void Skybox::CreateMesh() {

    // -------------------------------------
    // 頂点
    // -------------------------------------

    // 原点を中心とする箱の8頂点
    const SkyboxVertex vertices[] = {

        // 奥側
        { { -1.0f,  1.0f, -1.0f, 1.0f } },
        { { 1.0f,  1.0f, -1.0f, 1.0f } },
        { { -1.0f, -1.0f, -1.0f, 1.0f } },
        { { 1.0f, -1.0f, -1.0f, 1.0f } },

        // 手前側
        { { -1.0f,  1.0f,  1.0f, 1.0f } },
        { { 1.0f,  1.0f,  1.0f, 1.0f } },
        { { -1.0f, -1.0f,  1.0f, 1.0f } },
        { { 1.0f, -1.0f,  1.0f, 1.0f } }
    };

    // -------------------------------------
    // Index
    // -------------------------------------

    // 箱の内側を向く三角形を生成する
    const uint16_t indices[] = {

        // 右面 +X
        5, 1, 7,
        7, 1, 3,

        // 左面 -X
        0, 4, 2,
        2, 4, 6,

        // 上面 +Y
        0, 1, 4,
        4, 1, 5,

        // 下面 -Y
        6, 7, 2,
        2, 7, 3,

        // 前面 +Z
        4, 5, 6,
        6, 5, 7,

        // 背面 -Z
        1, 0, 3,
        3, 0, 2
    };

    // Index数を取得する
    indexCount_ = static_cast<uint32_t>(_countof(indices));

    // -------------------------------------
    // VertexBuffer
    // -------------------------------------

    // 頂点リソースを生成する
    vertexResource_ = dxCommon_->CreateBufferResource(sizeof(vertices));

    assert(vertexResource_ != nullptr);

    // 頂点リソースをMapする
    void* vertexData = nullptr;

    HRESULT hr = vertexResource_->Map(0, nullptr, &vertexData);

    if (FAILED(hr)) {
        throw std::runtime_error("Skybox vertex buffer mapping failed.");
    }

    // 頂点データをコピーする
    std::memcpy(vertexData, vertices, sizeof(vertices));

    // Mapを解除する
    vertexResource_->Unmap(0, nullptr);

    // VertexBufferViewを設定する
    vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
    vertexBufferView_.SizeInBytes = static_cast<UINT>(sizeof(vertices));
    vertexBufferView_.StrideInBytes = static_cast<UINT>(sizeof(SkyboxVertex));

    // -------------------------------------
    // IndexBuffer
    // -------------------------------------

    // Indexリソースを生成する
    indexResource_ = dxCommon_->CreateBufferResource(sizeof(indices));

    assert(indexResource_ != nullptr);

    // IndexリソースをMapする
    void* indexData = nullptr;

    hr = indexResource_->Map(0, nullptr, &indexData);

    if (FAILED(hr)) {
        throw std::runtime_error("Skybox index buffer mapping failed.");
    }

    // Indexデータをコピーする
    std::memcpy(indexData, indices, sizeof(indices));

    // Mapを解除する
    indexResource_->Unmap(0, nullptr);

    // IndexBufferViewを設定する
    indexBufferView_.BufferLocation = indexResource_->GetGPUVirtualAddress();
    indexBufferView_.SizeInBytes = static_cast<UINT>(sizeof(indices));
    indexBufferView_.Format = DXGI_FORMAT_R16_UINT;
}

/// <summary>
/// 定数バッファを生成する
/// </summary>
void Skybox::CreateConstantBuffer() {

    // 256バイト単位でバッファを確保する
    const size_t bufferSize = (sizeof(SkyboxConstants) + 255) & ~size_t(255);

    // 定数バッファを生成する
    constantResource_ = dxCommon_->CreateBufferResource(bufferSize);

    assert(constantResource_ != nullptr);

    // CPUから書き込めるようにする
    HRESULT hr = constantResource_->Map(0, nullptr, reinterpret_cast<void**>(&constantData_));

    if (FAILED(hr)) {
        throw std::runtime_error("Skybox constant buffer mapping failed.");
    }

    // WVPを初期化する
    constantData_->WVP = MakeIdentity4x4();

    // 背景色を初期化する
    constantData_->color = { 1.0f, 1.0f, 1.0f, 1.0f };
}

/// <summary>
/// Skyboxを更新する
/// </summary>
/// <param name="viewMatrix">ビュー行列</param>
/// <param name="projectionMatrix">射影行列</param>
void Skybox::Update(const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix) {

    assert(constantData_ != nullptr);

    // -------------------------------------
    // View
    // -------------------------------------

    // ビュー行列をコピーする
    Matrix4x4 view = viewMatrix;

    // カメラの移動成分を除去する
    view.m[3][0] = 0.0f;
    view.m[3][1] = 0.0f;
    view.m[3][2] = 0.0f;

    // -------------------------------------
    // World
    // -------------------------------------

    // 箱を大きくする
    Matrix4x4 world = MakeScaleMatrix({ 100.0f, 100.0f, 100.0f });

    // -------------------------------------
    // WVP
    // -------------------------------------

    // ワールドビュー射影行列を求める
    constantData_->WVP = Multiply(Multiply(world, view), projectionMatrix);
}

/// <summary>
/// Skyboxを描画する
/// </summary>
void Skybox::Draw() {

    assert(dxCommon_ != nullptr);
    assert(pipelineState_ != nullptr);
    assert(constantData_ != nullptr);

    // コマンドリストを取得する
    ID3D12GraphicsCommandList* commandList = dxCommon_->GetCommandList();

    assert(commandList != nullptr);

    // -------------------------------------
    // 描画設定
    // -------------------------------------

    // RootSignatureを設定する
    commandList->SetGraphicsRootSignature(rootSignature_.Get());

    // PSOを設定する
    commandList->SetPipelineState(pipelineState_.Get());

    // 三角形描画を設定する
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // -------------------------------------
    // Buffer
    // -------------------------------------

    // 頂点バッファを設定する
    commandList->IASetVertexBuffers(0, 1, &vertexBufferView_);

    // Indexバッファを設定する
    commandList->IASetIndexBuffer(&indexBufferView_);

    // -------------------------------------
    // 定数バッファ
    // -------------------------------------

    // WVPとColorを設定する
    commandList->SetGraphicsRootConstantBufferView(
        0,
        constantResource_->GetGPUVirtualAddress()
    );

    // -------------------------------------
    // Texture
    // -------------------------------------

    // Cubemapを設定する
    commandList->SetGraphicsRootDescriptorTable(
        1,
        textureManager_->GetGPUHandle(textureIndex_)
    );

    // -------------------------------------
    // 描画
    // -------------------------------------

    // 箱を描画する
    commandList->DrawIndexedInstanced(indexCount_, 1, 0, 0, 0);
}

/// <summary>
/// Skyboxの色を設定する
/// </summary>
/// <param name="color">背景色</param>
void Skybox::SetColor(const Vector4& color) {

    assert(constantData_ != nullptr);

    // 背景色を設定する
    constantData_->color = color;
}

/// <summary>
/// Skyboxを解放する
/// </summary>
void Skybox::Finalize() {

    // -------------------------------------
    // Map解除
    // -------------------------------------

    // 定数バッファのMapを解除する
    if (constantResource_ != nullptr && constantData_ != nullptr) {

        constantResource_->Unmap(0, nullptr);
        constantData_ = nullptr;
    }

    // -------------------------------------
    // リソース解放
    // -------------------------------------

    // GPUリソースを解放する
    vertexResource_.Reset();
    indexResource_.Reset();
    constantResource_.Reset();

    // PSOを解放する
    pipelineState_.Reset();

    // RootSignatureを解放する
    rootSignature_.Reset();

    // -------------------------------------
    // 初期化
    // -------------------------------------

    // BufferViewを初期化する
    vertexBufferView_ = {};
    indexBufferView_ = {};

    // Index数を初期化する
    indexCount_ = 0;

    // テクスチャ番号を初期化する
    textureIndex_ = 0;

    // -------------------------------------
    // 外部クラス
    // -------------------------------------

    // 外部クラスへの参照を解除する
    dxCommon_ = nullptr;
    textureManager_ = nullptr;
}