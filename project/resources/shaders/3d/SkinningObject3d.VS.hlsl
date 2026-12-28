#include "Object3d.hlsli"

// =====================================
// 変換行列
// =====================================
struct TransformationMatrix
{

    // ワールドビュー射影行列
    row_major float4x4 WVP;

    // ワールド行列
    row_major float4x4 World;

    // ワールド逆転置行列
    row_major float4x4 WorldInverseTranspose;
};

// 変換行列を取得する
ConstantBuffer<TransformationMatrix> gTransformationMatrix : register(b0);

// =====================================
// MatrixPalette
// =====================================
struct Well
{

    // 頂点変換行列
    row_major float4x4 skeletonSpaceMatrix;

    // 法線変換行列
    row_major float4x4 skeletonSpaceInverseTransposeMatrix;
};

// Jointごとの変換行列を取得する
StructuredBuffer<Well> gMatrixPalette : register(t0);

// =====================================
// 頂点シェーダー入力
// =====================================
struct VertexShaderInput
{

    // -------------------------------------
    // 通常の頂点情報
    // -------------------------------------

    // 頂点座標
    float4 position : POSITION0;

    // UV座標
    float2 texcoord : TEXCOORD0;

    // 法線
    float3 normal : NORMAL0;

    // -------------------------------------
    // Skinning用頂点情報
    // -------------------------------------

    // Jointの影響度
    float4 weight : WEIGHT0;

    // Jointの番号
    int4 index : INDEX0;
};

// =====================================
// Skinning後の頂点情報
// =====================================
struct Skinned
{

    // 変形後の頂点座標
    float4 position;

    // 変形後の法線
    float3 normal;
};

/// <summary>
/// Jointの影響度から頂点を変形する
/// </summary>
/// <param name="input">入力頂点</param>
/// <returns>変形後の頂点情報</returns>
Skinned Skinning(VertexShaderInput input)
{

    Skinned skinned;

    // 頂点座標を初期化する
    skinned.position = float4(0.0f, 0.0f, 0.0f, 0.0f);

    // 法線を初期化する
    skinned.normal = float3(0.0f, 0.0f, 0.0f);

    // Weightの合計を求める
    float totalWeight = dot(input.weight, float4(1.0f, 1.0f, 1.0f, 1.0f));

    // Weightがない頂点は変形しない
    if (totalWeight <= 0.0f)
    {

        skinned.position = input.position;
        skinned.normal = input.normal;

        return skinned;
    }

    // -------------------------------------
    // Skinning
    // -------------------------------------

    // 最大4つのJointから影響を受ける
    [unroll]
    for (uint i = 0; i < 4; ++i)
    {

        // Weightがある場合
        if (input.weight[i] > 0.0f)
        {

            // Jointの変換行列を取得する
            Well well = gMatrixPalette[input.index[i]];

            // 頂点座標を変換する
            skinned.position += mul(input.position, well.skeletonSpaceMatrix) * input.weight[i];

            // 法線変換行列を取得する
            float3x3 normalMatrix = (float3x3) well.skeletonSpaceInverseTransposeMatrix;

            // 法線を変換する
            skinned.normal += mul(input.normal, normalMatrix) * input.weight[i];
        }
    }

    // 同次座標を1にする
    skinned.position.w = 1.0f;

    // 法線がゼロでない場合
    if (dot(skinned.normal, skinned.normal) > 0.000001f)
    {

        // 法線を正規化する
        skinned.normal = normalize(skinned.normal);
    }
    else
    {

        // 元の法線を使用する
        skinned.normal = input.normal;
    }

    return skinned;
}

/// <summary>
/// Skinning後の頂点を描画座標に変換する
/// </summary>
/// <param name="input">入力頂点</param>
/// <returns>ピクセルシェーダーに渡す頂点情報</returns>
VertexShaderOutput main(VertexShaderInput input)
{

    // Skinningを行う
    Skinned skinned = Skinning(input);

    VertexShaderOutput output;

    // 頂点を描画座標に変換する
    output.position = mul(skinned.position, gTransformationMatrix.WVP);

    // UV座標を渡す
    output.texcoord = input.texcoord;

    // ワールド逆転置行列を取得する
    float3x3 normalMatrix = (float3x3) gTransformationMatrix.WorldInverseTranspose;

    // 法線をワールド座標に変換する
    output.normal = normalize(mul(skinned.normal, normalMatrix));

    // ワールド座標を求める
    output.worldPosition = mul(skinned.position, gTransformationMatrix.World).xyz;

    return output;
}