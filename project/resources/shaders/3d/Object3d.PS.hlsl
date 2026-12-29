#include "../3d/Object3d.hlsli"

// マテリアル
struct Material
{
    // 色
    float32_t4 color;
    // ライティングの有効・無効
    int32_t enableLighting;
    // 鏡面反射の鋭さ
    float32_t shininess;
    // 16byte境界合わせ
    float32_t2 padding;
    // UV座標変換行列
    float32_t4x4 uvTransform;
    // 環境マップの映り込みの強さ
    float32_t environmentCoefficient;
    // 16byte境界合わせ
    float32_t3 environmentPadding;
};

ConstantBuffer<Material> gMaterial : register(b0);

// 平行光源
struct DirectionalLight
{
    // ライトの色
    float32_t4 color;
    // ライトの向き
    float32_t3 direction;
    // ライトの明るさ
    float intensity;
};

ConstantBuffer<DirectionalLight> gDirectionalLight : register(b1);

// カメラ
struct Camera
{
    float32_t3 worldPosition;
    float32_t padding;
};

ConstantBuffer<Camera> gCamera : register(b2);

// 点光源
struct PointLight
{
    // ライトの色
    float32_t4 color;
    // ライトの位置
    float32_t3 position;
    // ライトの明るさ
    float intensity;
    // ライトが届く最大距離
    float radius;
    // 減衰率
    float decay;
};

ConstantBuffer<PointLight> gPointLight : register(b3);

// スポットライト
struct SpotLight
{
    // ライトの色
    float32_t4 color;
    // ライトの位置
    float32_t3 position;
    // ライトの明るさ
    float intensity;
    // スポットライトの方向
    float32_t3 direction;
    // ライトが届く最大距離
    float distance;
    // 減衰率
    float decay;
    // スポットライトの余弦
    float cosAngle;
    // スポットライトの減衰開始角度の余弦
    float cosFalloffStart;
};

ConstantBuffer<SpotLight> gSpotLight : register(b4);

// -------------------------------------
// Texture
// -------------------------------------

// モデルのテクスチャ
Texture2D<float32_t4> gTexture : register(t0);

// 環境マップ用のCubemap
TextureCube<float32_t4> gEnvironmentTexture : register(t1);

// Sampler
SamplerState gSampler : register(s0);

// PixelShaderの出力
struct PixelShaderOutput
{
    float32_t4 color : SV_TARGET0;
};

PixelShaderOutput main(VertexShaderOutput input)
{
    PixelShaderOutput output;

    // UV座標を変換する
    float32_t4 transformedUV =
        mul(
            float32_t4(
                input.texcoord,
                0.0f,
                1.0f
            ),
            gMaterial.uvTransform);

    // 変換後のUVでTextureを読む
    float32_t4 textureColor = gTexture.Sample(gSampler, transformedUV.xy);

    // 完全に透明なPixelを破棄
    if (textureColor.a == 0.0f)
    {
        discard;
    }

    // Lightingを有効にしている場合
    if (gMaterial.enableLighting != 0)
    {
        // 法線
        float32_t3 normal = normalize(input.normal);
        // Cameraへの方向
        float32_t3 toEye = normalize(gCamera.worldPosition - input.worldPosition);
        
        // ----------------------
        // DirectionalLight
        // ----------------------
        
        // ライト方向
        float32_t3 directionalLightDirection = -gDirectionalLight.direction;
        // N・L
        float NdotLDirectional = dot(normal, directionalLightDirection);
        // Half Lambert
        float cosDirectional = pow(NdotLDirectional * 0.5f + 0.5f, 2.0f);
        // HalfVector
        float32_t3 halfVectorDirectional = normalize(directionalLightDirection + toEye);
        // N・H
        float NDotHDirectional = dot(normal, halfVectorDirectional);
        // Specular
        float specularPowDirectional = pow(saturate(NDotHDirectional), gMaterial.shininess);
        // 拡散反射
        float32_t3 diffuseDirectionalLight = gMaterial.color.rgb * textureColor.rgb * gDirectionalLight.color.rgb * cosDirectional * gDirectionalLight.intensity;
        // 鏡面反射
        float32_t3 specularDirectionalLight = gDirectionalLight.color.rgb * gDirectionalLight.intensity * specularPowDirectional * float32_t3(1.0f, 1.0f, 1.0f);

        // ----------------------
        // PointLight
        // ----------------------

        // PointLightまでの距離
        float distance = length(gPointLight.position - input.worldPosition);
        // 逆二乗による減衰
        float32_t factor = pow(saturate(-distance / gPointLight.radius + 1.0f), gPointLight.decay);
        // 物体表面からPointLightへの向き
        float32_t3 pointLightDirection = normalize(gPointLight.position - input.worldPosition);
        // N・L
        float NdotLPoint = dot(normal, pointLightDirection);
        // Half Lambert
        float cosPoint = pow(NdotLPoint * 0.5f + 0.5f, 2.0f);
        // HalfVector
        float32_t3 halfVectorPoint = normalize(pointLightDirection + toEye);
        // N・H
        float NDotHPoint = dot(normal, halfVectorPoint);
        // 鏡面反射強度
        float specularPowPoint = pow(saturate(NDotHPoint), gMaterial.shininess);
        // 拡散反射
        float32_t3 diffusePointLight = gMaterial.color.rgb * textureColor.rgb * gPointLight.color.rgb * cosPoint * factor * gPointLight.intensity;
        // 鏡面反射
        float32_t3 specularPointLight = gPointLight.color.rgb * gPointLight.intensity * factor * specularPowPoint * float32_t3(1.0f, 1.0f, 1.0f);
        
        // ----------------------
        // SpotLight
        // ----------------------
        
        // 物体表面からSpotLightへの向き
        float32_t3 spotLightDirectionOnSurface = normalize(input.worldPosition - gSpotLight.position);
        // 物体表面からSpotLightへの向き(Diffuse / Specular計算用)
        float32_t3 toSpotLight = normalize(gSpotLight.position - input.worldPosition);
        // SpotLightまでの距離
        float32_t spotDistance = length(gSpotLight.position - input.worldPosition);
        // 減衰率
        float32_t attenuationFactor = pow(saturate(-spotDistance / gSpotLight.distance + 1.0f), gSpotLight.decay);
        // 物体表面からSpotLightへの向きとSpotLightの方向の内積
        float32_t cosAngle = dot(spotLightDirectionOnSurface, gSpotLight.direction);
        // スポットライトの角度による減衰
        float32_t falloffFactor = saturate((cosAngle - gSpotLight.cosAngle) / (gSpotLight.cosFalloffStart - gSpotLight.cosAngle));
        // N・L
        float NdotLSpot = dot(normal, toSpotLight);
        // Half Lambert
        float cosSpot = saturate(NdotLSpot);
        // HalfVector
        float32_t3 halfVectorSpot = normalize(toSpotLight + toEye);
        // N・H
        float NDotHSpot = dot(normal, halfVectorSpot);
        // 鏡面反射強度
        float specularPowSpot = pow(saturate(NDotHSpot), gMaterial.shininess);
        // 拡散反射
        float32_t3 diffuseSpotLight = gMaterial.color.rgb * textureColor.rgb * gSpotLight.color.rgb * gSpotLight.intensity * attenuationFactor * falloffFactor * cosSpot;
        // 鏡面反射
        float32_t3 specularSpotLight = gSpotLight.color.rgb * gSpotLight.intensity * attenuationFactor * falloffFactor * specularPowSpot * float32_t3(1.0f, 1.0f, 1.0f);
        
        // -------------------------------------
        // 全部の光源の合計
        // -------------------------------------

        // 各光源の色を合計する
        output.color.rgb = diffuseDirectionalLight + specularDirectionalLight + diffusePointLight + specularPointLight + diffuseSpotLight + specularSpotLight;

        output.color.a = gMaterial.color.a * textureColor.a;

        // -------------------------------------
        // 環境マッピング
        // -------------------------------------

        // 映り込みが有効な場合
        if (gMaterial.environmentCoefficient > 0.0f)
        {
            // カメラからモデルへの方向を求める
            float32_t3 cameraToPosition = normalize(input.worldPosition - gCamera.worldPosition);

            // 法線を使って反射方向を求める
            float32_t3 reflectedVector = reflect(cameraToPosition, normal);

            // 反射方向からCubemapの色を取得する
            float32_t4 environmentColor = gEnvironmentTexture.Sample(gSampler, reflectedVector);

            // 映り込みの色を加算する
            output.color.rgb += environmentColor.rgb * gMaterial.environmentCoefficient;
        }
    }
    else
    {
        output.color = gMaterial.color * textureColor;
    }

    // 最終的に完全透明なら破棄
    if (output.color.a == 0.0f)
    {
        discard;
    }

    return output;
}