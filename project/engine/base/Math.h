#pragma once

// 2次元ベクトル
struct Vector2 {
	float x;
	float y;
};

// 3次元ベクトル
struct Vector3 {
	float x;
	float y;
	float z;
};

// 4次元ベクトル
struct Vector4 {
	float x;
	float y;
	float z;
	float w;
};

// 頂点データ
struct VertexData {
	Vector4 position;
	Vector2 texcoord;
	Vector3 normal;
};

// 4x4行列
struct Matrix4x4 {
	float m[4][4];
};

// マテリアル情報
struct Material {
	// 色
	Vector4 color;
	// ライティングの有効・無効
	int enableLighting;
	// 鏡面反射の鋭さ
	float shininess;
	// 16byte境界合わせ
	float padding[2];
	// UV座標変換行列
	Matrix4x4 uvTransform;
	// 環境マップの映り込みの強さ
	float environmentCoefficient = 0.0f;
	// 16byte境界合わせ
	float environmentPadding[3]{};
};

// GPUへ送るCamera情報
struct CameraForGPU {
	Vector3 worldPosition;
	// 16byte境界合わせ
	float padding;
};

// 平行光源
struct DirectionalLight
{
	// ライトの色
	Vector4 color;
	// ライトの向き
	Vector3 direction;
	// ライトの明るさ
	float intensity;
};

// 点光源
struct PointLight {
	// ライトの色
	Vector4 color;
	// ライトの位置
	Vector3 position;
	// ライトの明るさ
	float intensity;
	// ライトが届く最大距離
	float radius;
	// 減衰率
	float decay;
	// 16byte境界合わせ
	float padding[2];
};

// スポットライト
struct SpotLight {
	// ライトの色
	Vector4 color;
	// ライトの位置
	Vector3 position;
	// ライトの明るさ
	float intensity;
	// スポットライトの方向
	Vector3 direction;
	// ライトの届く最大距離
	float distance;
	// 減衰率
	float decay;
	// スポットライトの余弦
	float cosAngle;
	// 余弦の減衰開始角度
	float cosFalloffStart;
	// 16byte境界合わせ
	float padding[2];
};

// ワールド行列、ビュー行列、射影行列をまとめた構造体
struct TransformationMatrix {
	Matrix4x4 WVP;
	Matrix4x4 World;
	Matrix4x4 WorldInverseTranspose;
};

// =====================================
// Transform
// =====================================

// Euler角による変換情報
struct EulerTransform {
	Vector3 scale;
	Vector3 rotate;
	Vector3 translate;
};

// 既存のTransformとの互換性
using Transform = EulerTransform;

// Quaternion
struct Quaternion {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 1.0f;

	/// <summary>
	/// 単位Quaternionを作る
	/// </summary>
	Quaternion() = default;

	/// <summary>
	/// Quaternionを作る
	/// </summary>
	/// <param name="x">X成分</param>
	/// <param name="y">Y成分</param>
	/// <param name="z">Z成分</param>
	/// <param name="w">W成分</param>
	Quaternion(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
};

// Quaternionによる変換情報
struct QuaternionTransform {
	Vector3 scale = { 1.0f, 1.0f, 1.0f };
	Quaternion rotate{};
	Vector3 translate{};
};

// パーティクルの情報
struct Particle {
	Transform transform;
	Vector3 velocity;
	Vector4 color;
	float lifeTime;
	float currentTime;
};

// GPU用パーティクルデータ
struct ParticleForGPU {
	Matrix4x4 WVP;
	Matrix4x4 World;
	Vector4 color;
	// Dissolveの進み具合
	float dissolveThreshold;
	// アラインメント調整
	float padding[3];
};

// Vector3を正規化
Vector3 Normalize(const Vector3& vector);

// 4x4単位行列を作る
Matrix4x4 MakeIdentity4x4();

// 拡縮行列を作る
Matrix4x4 MakeScaleMatrix(const Vector3& scale);

// X軸回転行列を作る
Matrix4x4 MakeRotateXMatrix(float radian);

// Y軸回転行列を作る
Matrix4x4 MakeRotateYMatrix(float radian);

// Z軸回転行列を作る
Matrix4x4 MakeRotateZMatrix(float radian);

// 平行移動行列を作る
Matrix4x4 MakeTranslateMatrix(const Vector3& translate);

// アフィン変換行列を作成する
Matrix4x4 MakeAffineMatrix(const Vector3& scale, const Vector3& rotate, const Vector3& translate);

// 行列の掛け算
Matrix4x4 Multiply(const Matrix4x4& m1, const Matrix4x4& m2);

// 逆行列を求める
Matrix4x4 Inverse(const Matrix4x4& m);

// 透視投影行列を作成する
Matrix4x4 MakePerspectiveFovMatrix(float fovY, float aspectRatio, float nearClip, float farClip);

// 正射影行列を作成する
Matrix4x4 MakeOrthographicMatrix(float left, float top, float right, float bottom, float nearClip, float farClip);

// -------------------------------------
// Animation用計算
// -------------------------------------

/// <summary>
/// Vector3の線形補間
/// </summary>
/// <param name="v1">補間開始値</param>
/// <param name="v2">補間終了値</param>
/// <param name="t">補間率</param>
/// <returns>補間結果</returns>
Vector3 Lerp(const Vector3& v1, const Vector3& v2, float t);

/// <summary>
/// クォータニオンを正規化する
/// </summary>
/// <param name="q">正規化するクォータニオン</param>
/// <returns>正規化されたクォータニオン</returns>
Quaternion Normalize(const Quaternion& q);

/// <summary>
/// クォータニオンの球面線形補間
/// </summary>
/// <param name="q1">補間開始値</param>
/// <param name="q2">補間終了値</param>
/// <param name="t">補間率</param>
/// <returns>補間結果</returns>
Quaternion Slerp(const Quaternion& q1, const Quaternion& q2, float t);

/// <summary>
/// クォータニオンから回転行列を作成する
/// </summary>
/// <param name="q">回転情報</param>
/// <returns>回転行列</returns>
Matrix4x4 MakeRotateMatrix(const Quaternion& q);

/// <summary>
/// クォータニオンを使ったアフィン変換行列を作成する
/// </summary>
/// <param name="transform">変換情報</param>
/// <returns>アフィン変換行列</returns>
Matrix4x4 MakeAffineMatrix(const QuaternionTransform& transform);