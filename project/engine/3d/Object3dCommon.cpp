#include "engine/3d/Object3dCommon.h"
#include "engine/base/DirectXCommon.h"
#include "engine/base/Logger.h"
#include "engine/3d/Model.h"
#include "engine/3d/SkinCluster.h"

#include <cassert>
#include <cstdint>
#include <cstddef>

/// <summary>
/// 3Dオブジェクト共通処理を初期化する
/// </summary>
/// <param name="dxCommon">DirectX共通処理</param>
void Object3dCommon::Initialize(DirectXCommon* dxCommon) {

    assert(dxCommon != nullptr);

    // DirectX共通処理を保持する
    dxCommon_ = dxCommon;

    // RootSignatureを作成する
    CreateRootSignature();

    // 描画用PSOを作成する
    CreateGraphicsPipeline();

    // ComputeShader用PSOを作成する
    CreateComputePipeline();
}

// =====================================
// RootSignature生成
// =====================================
void Object3dCommon::CreateRootSignature() {

    ID3D12Device* device = dxCommon_->GetDevice();
    assert(device != nullptr);

    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    // ---------------------------------
    // RootParameter
    // ---------------------------------

    D3D12_ROOT_PARAMETER rootParameters[9]{};

    // Material b0 (PS)
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[0].Descriptor.ShaderRegister = 0;

    // WVP b0 (VS)
    rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    rootParameters[1].Descriptor.ShaderRegister = 0;

    // Texture t0 (PS)
    D3D12_DESCRIPTOR_RANGE textureRange{};
    textureRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    textureRange.BaseShaderRegister = 0;
    textureRange.NumDescriptors = 1;
    textureRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    rootParameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rootParameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[2].DescriptorTable.pDescriptorRanges = &textureRange;
    rootParameters[2].DescriptorTable.NumDescriptorRanges = 1;

    // DirectionalLight b1 (PS)
    rootParameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[3].Descriptor.ShaderRegister = 1;

    // Camera b2 (PS)
    rootParameters[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[4].Descriptor.ShaderRegister = 2;

    // PointLight b3 (PS)
    rootParameters[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[5].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[5].Descriptor.ShaderRegister = 3;

    // SpotLight b4 (PS)
    rootParameters[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rootParameters[6].Descriptor.ShaderRegister = 4;

    // MatrixPalette t0 (VS)
    rootParameters[7].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    rootParameters[7].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    rootParameters[7].Descriptor.ShaderRegister = 0;
    rootParameters[7].Descriptor.RegisterSpace = 0;

    // EnvironmentTexture t1 (PS)
    // 環境マップ用のDescriptorRange
    D3D12_DESCRIPTOR_RANGE environmentTextureRange{};
    // SRVを使用する
    environmentTextureRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    // t1を使用する
    environmentTextureRange.BaseShaderRegister = 1;
    // テクスチャの数
    environmentTextureRange.NumDescriptors = 1;
    // Descriptorの位置
    environmentTextureRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
    // DescriptorTableを使用する
    rootParameters[8].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    // PixelShaderで使用する
    rootParameters[8].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    // DescriptorRangeを設定する
    rootParameters[8].DescriptorTable.pDescriptorRanges = &environmentTextureRange;
    rootParameters[8].DescriptorTable.NumDescriptorRanges = 1;

    // RootSignature設定
    desc.pParameters = rootParameters;
    desc.NumParameters = _countof(rootParameters);

    // ---------------------------------
    // Sampler
    // ---------------------------------

    D3D12_STATIC_SAMPLER_DESC sampler{};
    sampler.Filter =
        D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU =
        D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    sampler.AddressV =
        D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    sampler.AddressW =
        D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    sampler.ComparisonFunc =
        D3D12_COMPARISON_FUNC_NEVER;
    sampler.MaxLOD = D3D12_FLOAT32_MAX;
    sampler.ShaderRegister = 0;
    sampler.ShaderVisibility =
        D3D12_SHADER_VISIBILITY_PIXEL;

    desc.pStaticSamplers = &sampler;
    desc.NumStaticSamplers = 1;

    // ---------------------------------
    // シリアライズ
    // ---------------------------------

    Microsoft::WRL::ComPtr<ID3DBlob> signatureBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> errorBlob;

    HRESULT hr = D3D12SerializeRootSignature(
        &desc,
        D3D_ROOT_SIGNATURE_VERSION_1,
        signatureBlob.GetAddressOf(),
        errorBlob.GetAddressOf()
    );

    if (FAILED(hr)) {
        if (errorBlob != nullptr) {
            Logger::Log(
                static_cast<const char*>(
                    errorBlob->GetBufferPointer()
                    )
            );
        }
        assert(false);
        return;
    }

    hr = device->CreateRootSignature(
        0,
        signatureBlob->GetBufferPointer(),
        signatureBlob->GetBufferSize(),
        IID_PPV_ARGS(rootSignature_.GetAddressOf())
    );

    assert(SUCCEEDED(hr));
}

// =====================================
// PSO生成
// =====================================
void Object3dCommon::CreateGraphicsPipeline() {

    ID3D12Device* device = dxCommon_->GetDevice();
    assert(device != nullptr);

    // ---------------------------------
    // シェーダー
    // ---------------------------------

    auto vertexShader = dxCommon_->CompileShader(
        L"resources/shaders/3d/Object3d.VS.hlsl",
        L"vs_6_0"
    );

    auto pixelShader = dxCommon_->CompileShader(
        L"resources/shaders/3d/Object3d.PS.hlsl",
        L"ps_6_0"
    );

    // Skinning用頂点シェーダーを読み込む
    auto skinningVertexShader = dxCommon_->CompileShader(
        L"resources/shaders/3d/SkinningObject3d.VS.hlsl",
        L"vs_6_0"
    );

    // シェーダーの読み込みを確認する
    assert(vertexShader != nullptr);
    assert(pixelShader != nullptr);
    assert(skinningVertexShader != nullptr);

    // ---------------------------------
    // InputLayout
    // ---------------------------------

    D3D12_INPUT_ELEMENT_DESC inputElements[3]{};

    inputElements[0].SemanticName = "POSITION";
    inputElements[0].Format =
        DXGI_FORMAT_R32G32B32A32_FLOAT;
    inputElements[0].AlignedByteOffset =
        D3D12_APPEND_ALIGNED_ELEMENT;

    inputElements[1].SemanticName = "TEXCOORD";
    inputElements[1].Format =
        DXGI_FORMAT_R32G32_FLOAT;
    inputElements[1].AlignedByteOffset =
        D3D12_APPEND_ALIGNED_ELEMENT;

    inputElements[2].SemanticName = "NORMAL";
    inputElements[2].Format =
        DXGI_FORMAT_R32G32B32_FLOAT;
    inputElements[2].AlignedByteOffset =
        D3D12_APPEND_ALIGNED_ELEMENT;

    D3D12_INPUT_LAYOUT_DESC inputLayout{};
    inputLayout.pInputElementDescs = inputElements;
    inputLayout.NumElements = _countof(inputElements);

    // -------------------------------------
    // Skinning用InputLayout
    // -------------------------------------

    // Skinning用の頂点情報を確保する
    D3D12_INPUT_ELEMENT_DESC skinningInputElements[5]{};

    // 通常の頂点情報をコピーする
    for (uint32_t i = 0; i < 3; ++i) {
        skinningInputElements[i] = inputElements[i];
    }

    // Weightの設定
    skinningInputElements[3].SemanticName = "WEIGHT";
    skinningInputElements[3].SemanticIndex = 0;
    skinningInputElements[3].Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    skinningInputElements[3].InputSlot = 1;
    skinningInputElements[3].AlignedByteOffset = static_cast<UINT>(offsetof(VertexInfluence, weights));
    skinningInputElements[3].InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;

    // JointIndexの設定
    skinningInputElements[4].SemanticName = "INDEX";
    skinningInputElements[4].SemanticIndex = 0;
    skinningInputElements[4].Format = DXGI_FORMAT_R32G32B32A32_SINT;
    skinningInputElements[4].InputSlot = 1;
    skinningInputElements[4].AlignedByteOffset = static_cast<UINT>(offsetof(VertexInfluence, jointIndices));
    skinningInputElements[4].InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;

    // Skinning用InputLayoutを設定する
    D3D12_INPUT_LAYOUT_DESC skinningInputLayout{};
    skinningInputLayout.pInputElementDescs = skinningInputElements;
    skinningInputLayout.NumElements = _countof(skinningInputElements);

    // ---------------------------------
    // Rasterizer
    // ---------------------------------

    D3D12_RASTERIZER_DESC rasterizer{};
    rasterizer.CullMode = D3D12_CULL_MODE_BACK;
    rasterizer.FillMode = D3D12_FILL_MODE_SOLID;
    rasterizer.DepthClipEnable = TRUE;

    // ---------------------------------
    // DepthStencil
    // ---------------------------------

    D3D12_DEPTH_STENCIL_DESC depthStencil{};
    depthStencil.DepthEnable = TRUE;
    depthStencil.DepthWriteMask =
        D3D12_DEPTH_WRITE_MASK_ALL;
    depthStencil.DepthFunc =
        D3D12_COMPARISON_FUNC_LESS_EQUAL;

    // ---------------------------------
    // PSO共通設定
    // ---------------------------------

    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};

    psoDesc.pRootSignature = rootSignature_.Get();
    psoDesc.InputLayout = inputLayout;

    psoDesc.VS = {
        vertexShader->GetBufferPointer(),
        vertexShader->GetBufferSize()
    };

    psoDesc.PS = {
        pixelShader->GetBufferPointer(),
        pixelShader->GetBufferSize()
    };

    psoDesc.RasterizerState = rasterizer;
    psoDesc.DepthStencilState = depthStencil;

    psoDesc.NumRenderTargets = 1;
    psoDesc.RTVFormats[0] =
        DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    psoDesc.DSVFormat =
        DXGI_FORMAT_D24_UNORM_S8_UINT;

    psoDesc.PrimitiveTopologyType =
        D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

    psoDesc.SampleDesc.Count = 1;
    psoDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    // ---------------------------------
    // ブレンドモード別のPSO
    // ---------------------------------

    for (uint32_t i = 0; i < kCountOfBlendMode; ++i) {

        D3D12_BLEND_DESC blend{};
        D3D12_RENDER_TARGET_BLEND_DESC& target =
            blend.RenderTarget[0];

        target.RenderTargetWriteMask =
            D3D12_COLOR_WRITE_ENABLE_ALL;

        target.SrcBlendAlpha = D3D12_BLEND_ONE;
        target.DestBlendAlpha = D3D12_BLEND_ZERO;
        target.BlendOpAlpha = D3D12_BLEND_OP_ADD;

        target.BlendEnable =
            (i == kBlendModeNone) ? FALSE : TRUE;

        target.BlendOp = D3D12_BLEND_OP_ADD;

        switch (i) {
        case kBlendModeNone:
            break;

        case kBlendModeNormal:
            target.SrcBlend = D3D12_BLEND_SRC_ALPHA;
            target.DestBlend =
                D3D12_BLEND_INV_SRC_ALPHA;
            break;

        case kBlendModeAdd:
            target.SrcBlend = D3D12_BLEND_SRC_ALPHA;
            target.DestBlend = D3D12_BLEND_ONE;
            break;

        case kBlendModeSub:
            target.SrcBlend = D3D12_BLEND_SRC_ALPHA;
            target.DestBlend = D3D12_BLEND_ONE;
            target.BlendOp =
                D3D12_BLEND_OP_REV_SUBTRACT;
            break;

        case kBlendModeMul:
            target.SrcBlend = D3D12_BLEND_ZERO;
            target.DestBlend = D3D12_BLEND_SRC_COLOR;
            break;

        case kBlendModeScreen:
            target.SrcBlend =
                D3D12_BLEND_INV_DEST_COLOR;
            target.DestBlend = D3D12_BLEND_ONE;
            break;

        default:
            assert(false);
            break;
        }

        psoDesc.BlendState = blend;

        // -------------------------------------
        // 通常描画用PSO
        // -------------------------------------

        // 通常描画用PSOを生成する
        HRESULT hr = device->CreateGraphicsPipelineState(
            &psoDesc,
            IID_PPV_ARGS(graphicsPipelineStates_[i].GetAddressOf())
        );

        assert(SUCCEEDED(hr));

        // -------------------------------------
        // Skinning用PSO
        // -------------------------------------

        // 通常PSOの設定をコピーする
        D3D12_GRAPHICS_PIPELINE_STATE_DESC skinningDesc = psoDesc;

        // InputLayoutを変更する
        skinningDesc.InputLayout = skinningInputLayout;

        // 頂点シェーダーを変更する
        skinningDesc.VS = {
            skinningVertexShader->GetBufferPointer(),
            skinningVertexShader->GetBufferSize()
        };

        // Skinning用PSOを生成する
        hr = device->CreateGraphicsPipelineState(
            &skinningDesc,
            IID_PPV_ARGS(skinningPipelineStates_[i].GetAddressOf())
        );

        assert(SUCCEEDED(hr));
    }
}

/// <summary>
/// ComputeShader用のRootSignatureとPSOを作成する
/// </summary>
void Object3dCommon::CreateComputePipeline() {

    // デバイスを取得する
    ID3D12Device* device = dxCommon_->GetDevice();

    // -------------------------------------
    // RootParameter
    // -------------------------------------

    D3D12_ROOT_PARAMETER rootParameters[5]{};

    // MatrixPalette t0
    rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    rootParameters[0].Descriptor.ShaderRegister = 0;

    // InputVertices t1
    rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    rootParameters[1].Descriptor.ShaderRegister = 1;

    // Influences t2
    rootParameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    rootParameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    rootParameters[2].Descriptor.ShaderRegister = 2;

    // OutputVertices u0
    rootParameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
    rootParameters[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    rootParameters[3].Descriptor.ShaderRegister = 0;

    // SkinningInformation b0
    rootParameters[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParameters[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    rootParameters[4].Descriptor.ShaderRegister = 0;

    // -------------------------------------
    // RootSignature
    // -------------------------------------

    D3D12_ROOT_SIGNATURE_DESC rootSignatureDesc{};

    // RootParameterを設定する
    rootSignatureDesc.pParameters = rootParameters;
    rootSignatureDesc.NumParameters = _countof(rootParameters);
    rootSignatureDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    Microsoft::WRL::ComPtr<ID3DBlob> signatureBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> errorBlob;

    // RootSignatureをシリアライズする
    HRESULT hr = D3D12SerializeRootSignature(
        &rootSignatureDesc,
        D3D_ROOT_SIGNATURE_VERSION_1,
        signatureBlob.GetAddressOf(),
        errorBlob.GetAddressOf()
    );

    // エラーが発生した場合
    if (FAILED(hr)) {

        if (errorBlob != nullptr) {
            Logger::Log(static_cast<const char*>(errorBlob->GetBufferPointer()));
        }

        assert(false);
        return;
    }

    // RootSignatureを作成する
    hr = device->CreateRootSignature(
        0,
        signatureBlob->GetBufferPointer(),
        signatureBlob->GetBufferSize(),
        IID_PPV_ARGS(computeRootSignature_.GetAddressOf())
    );

    assert(SUCCEEDED(hr));

    // -------------------------------------
    // ComputeShader
    // -------------------------------------

    // ComputeShaderをコンパイルする
    auto computeShader = dxCommon_->CompileShader(L"resources/shaders/3d/Skinning.CS.hlsl", L"cs_6_0");

    assert(computeShader != nullptr);

    // -------------------------------------
    // ComputePipelineState
    // -------------------------------------

    D3D12_COMPUTE_PIPELINE_STATE_DESC pipelineStateDesc{};

    // RootSignatureを設定する
    pipelineStateDesc.pRootSignature = computeRootSignature_.Get();

    // ComputeShaderを設定する
    pipelineStateDesc.CS = {
        computeShader->GetBufferPointer(),
        computeShader->GetBufferSize()
    };

    // ComputeShader用PSOを作成する
    hr = device->CreateComputePipelineState(
        &pipelineStateDesc,
        IID_PPV_ARGS(computePipelineState_.GetAddressOf())
    );

    assert(SUCCEEDED(hr));
}

/// <summary>
/// 3D描画前の共通設定を行う
/// </summary>
/// <param name="blendMode">ブレンドモード</param>
void Object3dCommon::CommonDraw(BlendMode blendMode) {

    assert(dxCommon_ != nullptr);
    assert(blendMode >= kBlendModeNone && blendMode < kCountOfBlendMode);

    // コマンドリストを取得する
    ID3D12GraphicsCommandList* commandList = dxCommon_->GetCommandList();

    assert(commandList != nullptr);

    // RootSignatureを設定する
    commandList->SetGraphicsRootSignature(rootSignature_.Get());

    // 現在のブレンドモードを保存する
    activeBlendMode_ = blendMode;

    // 通常描画用PSOを設定する
    SetSkinningPipeline(false);

    // 三角形描画を設定する
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

/// <summary>
/// 描画用PSOを切り替える
/// </summary>
/// <param name="useSkinning">Skinningを使用するか</param>
void Object3dCommon::SetSkinningPipeline(bool useSkinning) {

    assert(dxCommon_ != nullptr);

    // コマンドリストを取得する
    ID3D12GraphicsCommandList* commandList = dxCommon_->GetCommandList();

    assert(commandList != nullptr);

    // Skinningを使用する場合
    if (useSkinning) {

        // PSOが生成されているか確認する
        assert(skinningPipelineStates_[activeBlendMode_] != nullptr);

        // Skinning用PSOを設定する
        commandList->SetPipelineState(skinningPipelineStates_[activeBlendMode_].Get());
    }
    else {

        // PSOが生成されているか確認する
        assert(graphicsPipelineStates_[activeBlendMode_] != nullptr);

        // 通常描画用PSOを設定する
        commandList->SetPipelineState(graphicsPipelineStates_[activeBlendMode_].Get());
    }
}

/// <summary>
/// ComputeShaderでSkinningを実行する
/// </summary>
/// <param name="skinCluster">SkinCluster</param>
/// <param name="model">モデル</param>
void Object3dCommon::DispatchSkinning(const SkinCluster& skinCluster, const Model& model) {

    assert(skinCluster.vertexCount > 0);
    assert(skinCluster.vertexCount == model.GetVertexCount());

    // コマンドリストを取得する
    ID3D12GraphicsCommandList* commandList = dxCommon_->GetCommandList();

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    // 頂点リソースを書き込み可能にする
    TransitionSkinningOutput(
        skinCluster,
        commandList,
        D3D12_RESOURCE_STATE_COMMON,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS
    );

    // -------------------------------------
    // ComputeShader設定
    // -------------------------------------

    // ComputeShader用RootSignatureを設定する
    commandList->SetComputeRootSignature(computeRootSignature_.Get());

    // ComputeShader用PSOを設定する
    commandList->SetPipelineState(computePipelineState_.Get());

    // -------------------------------------
    // Resource設定
    // -------------------------------------

    // MatrixPaletteを設定する
    commandList->SetComputeRootShaderResourceView(0, skinCluster.paletteResource->GetGPUVirtualAddress());

    // 変形前の頂点を設定する
    commandList->SetComputeRootShaderResourceView(1, model.GetVertexResource()->GetGPUVirtualAddress());

    // Influenceを設定する
    commandList->SetComputeRootShaderResourceView(2, skinCluster.influenceResource->GetGPUVirtualAddress());

    // 変形後の頂点を設定する
    commandList->SetComputeRootUnorderedAccessView(3, skinCluster.outputVertexResource->GetGPUVirtualAddress());

    // Skinning情報を設定する
    commandList->SetComputeRootConstantBufferView(4, skinCluster.skinningInformationResource->GetGPUVirtualAddress());

    // -------------------------------------
    // Dispatch
    // -------------------------------------

    // 1グループのスレッド数
    const uint32_t kThreadCount = 1024;

    // 必要なグループ数を求める
    uint32_t groupCount = (skinCluster.vertexCount - 1) / kThreadCount + 1;

    // Dispatch可能な範囲か確認する
    assert(groupCount <= D3D12_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION);

    // ComputeShaderを実行する
    commandList->Dispatch(groupCount, 1, 1);

    // -------------------------------------
    // ResourceBarrier
    // -------------------------------------

    // 計算結果を頂点バッファとして使用する
    TransitionSkinningOutput(
        skinCluster,
        commandList,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER
    );
}

/// <summary>
/// 終了処理を行う
/// </summary>
void Object3dCommon::Finalize() {

    // 通常描画用PSOを解放する
    for (auto& pipelineState : graphicsPipelineStates_) {
        pipelineState.Reset();
    }

    // Skinning用PSOを解放する
    for (auto& pipelineState : skinningPipelineStates_) {
        pipelineState.Reset();
    }

    // RootSignatureを解放する
    rootSignature_.Reset();

    // ComputeShader用PSOを解放する
    computePipelineState_.Reset();

    // ComputeShader用RootSignatureを解放する
    computeRootSignature_.Reset();

    // DirectXCommonへの参照を解除する
    dxCommon_ = nullptr;

    // Cameraへの参照を解除する
    defaultCamera_ = nullptr;
}