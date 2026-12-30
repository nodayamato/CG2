// =====================================
// 頂点情報
// =====================================
struct Vertex
{
    // 頂点座標
    float4 position;

    // UV座標
    float2 texcoord;

    // 法線
    float3 normal;
};

// =====================================
// 頂点ごとの影響情報
// =====================================
struct VertexInfluence
{
    // Jointの影響度
    float4 weight;

    // Jointの番号
    int4 index;
};

// =====================================
// Joint行列
// =====================================
struct Well
{
    // 頂点変換行列
    row_major float4x4 skeletonSpaceMatrix;

    // 法線変換行列
    row_major float4x4 skeletonSpaceInverseTransposeMatrix;
};

// =====================================
// Skinning情報
// =====================================
struct SkinningInformation
{
    // 頂点数
    uint numVertices;
};

// -------------------------------------
// Resource
// -------------------------------------

// Jointごとの変換行列
StructuredBuffer<Well> gMatrixPalette : register(t0);

// 変形前の頂点データ
StructuredBuffer<Vertex> gInputVertices : register(t1);

// 頂点ごとの影響情報
StructuredBuffer<VertexInfluence> gInfluences : register(t2);

// 変形後の頂点データ
RWStructuredBuffer<Vertex> gOutputVertices : register(u0);

// Skinning情報
ConstantBuffer<SkinningInformation> gSkinningInformation : register(b0);

/// <summary>
/// Skinningを計算する
/// </summary>
/// <param name="input">変形前の頂点</param>
/// <param name="influence">Jointの影響情報</param>
/// <returns>変形後の頂点</returns>
Vertex Skinning(Vertex input, VertexInfluence influence)
{
    Vertex skinned;

    // UV座標はそのまま使用する
    skinned.texcoord = input.texcoord;

    // 頂点座標を初期化する
    skinned.position = float4(0.0f, 0.0f, 0.0f, 0.0f);

    // 法線を初期化する
    skinned.normal = float3(0.0f, 0.0f, 0.0f);

    // Weightの合計を求める
    float totalWeight = dot(influence.weight, float4(1.0f, 1.0f, 1.0f, 1.0f));

    // Weightがない頂点は変形しない
    if (totalWeight <= 0.0f)
    {
        return input;
    }

    // -------------------------------------
    // Skinning計算
    // -------------------------------------

    // 最大4つのJointから影響を受ける
    [unroll]
    for (uint i = 0; i < 4; ++i)
    {
        // Weightがある場合
        if (influence.weight[i] > 0.0f)
        {
            // Joint行列を取得する
            Well well = gMatrixPalette[influence.index[i]];

            // 頂点座標を変換する
            skinned.position += mul(input.position, well.skeletonSpaceMatrix) * influence.weight[i];

            // 法線変換行列を取得する
            float3x3 normalMatrix = (float3x3) well.skeletonSpaceInverseTransposeMatrix;

            // 法線を変換する
            skinned.normal += mul(input.normal, normalMatrix) * influence.weight[i];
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
/// 頂点ごとのSkinningを実行する
/// </summary>
/// <param name="DTid">スレッドの番号</param>
[numthreads(1024, 1, 1)]
void main(uint3 DTid : SV_DispatchThreadID)
{
    // 頂点番号を取得する
    uint vertexIndex = DTid.x;

    // 頂点数を超えた場合
    if (vertexIndex >= gSkinningInformation.numVertices)
    {
        return;
    }

    // 変形前の頂点を取得する
    Vertex input = gInputVertices[vertexIndex];

    // Jointの影響情報を取得する
    VertexInfluence influence = gInfluences[vertexIndex];

    // Skinningを計算する
    Vertex skinned = Skinning(input, influence);

    // 計算結果を書き込む
    gOutputVertices[vertexIndex] = skinned;
}