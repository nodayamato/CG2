#include "engine/3d/ModelData.h"

#include <Windows.h>
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>
#include <stdexcept>

// Assimp
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

/// <summary>
/// AssimpのNodeを解析する
/// </summary>
/// <param name="node">解析するNode</param>
/// <returns>解析されたNode</returns>
Node ReadNode(aiNode* node) {

	Node result{};

	// -------------------------------------
	// Transformを取得
	// -------------------------------------

	aiVector3D scale;
	aiQuaternion rotate;
	aiVector3D translate;

	// Nodeの行列を拡縮・回転・移動に分解
	node->mTransformation.Decompose(scale, rotate, translate);

	// 拡縮
	result.transform.scale = { scale.x, scale.y, scale.z };

	// 回転
	result.transform.rotate = { rotate.x, -rotate.y, -rotate.z, rotate.w };

	// 移動
	result.transform.translate = { -translate.x, translate.y, translate.z };

	// ローカル行列を作成
	result.localMatrix = MakeAffineMatrix(result.transform);

	// -------------------------------------
	// Node情報
	// -------------------------------------

	// Node名を取得
	result.name = node->mName.C_Str();

	// 子Nodeの数だけ確保
	result.children.resize(node->mNumChildren);

	// 子Nodeを再帰的に解析
	for (uint32_t index = 0; index < node->mNumChildren; ++index) {
		result.children[index] = ReadNode(node->mChildren[index]);
	}

	return result;
}

/// <summary>
/// AssimpからAnimationを読み込む
/// </summary>
/// <param name="scene">読み込んだAssimpのシーン</param>
/// <returns>Animationデータ</returns>
static Animation ReadAnimation(const aiScene* scene) {

	Animation animation{};

	// Animationが存在しない場合
	if (!scene->HasAnimations()) {
		return animation;
	}

	// 最初のAnimationを取得
	const aiAnimation* animationAssimp = scene->mAnimations[0];

	// -------------------------------------
	// Animationの長さを取得
	// -------------------------------------

	double ticksPerSecond = animationAssimp->mTicksPerSecond;

	// Tick数が設定されていない場合
	if (ticksPerSecond <= 0.0) {
		ticksPerSecond = 25.0;
	}

	// Tickから秒に変換
	animation.duration = static_cast<float>(animationAssimp->mDuration / ticksPerSecond);

	// -------------------------------------
	// NodeAnimationを読み込む
	// -------------------------------------

	for (uint32_t index = 0; index < animationAssimp->mNumChannels; ++index) {

		const aiNodeAnim* nodeAnimationAssimp = animationAssimp->mChannels[index];

		NodeAnimation& nodeAnimation = animation.nodeAnimations[nodeAnimationAssimp->mNodeName.C_Str()];

		// -------------------------------------
		// 移動
		// -------------------------------------

		for (uint32_t i = 0; i < nodeAnimationAssimp->mNumPositionKeys; ++i) {

			const aiVectorKey& keyAssimp = nodeAnimationAssimp->mPositionKeys[i];

			KeyframeVector3 keyframe{};

			// 時刻を秒に変換
			keyframe.time = static_cast<float>(keyAssimp.mTime / ticksPerSecond);

			// 座標系を変換
			keyframe.value = {
				-keyAssimp.mValue.x,
				keyAssimp.mValue.y,
				keyAssimp.mValue.z
			};

			nodeAnimation.translate.push_back(keyframe);
		}

		// -------------------------------------
		// 回転
		// -------------------------------------

		for (uint32_t i = 0; i < nodeAnimationAssimp->mNumRotationKeys; ++i) {

			const aiQuatKey& keyAssimp = nodeAnimationAssimp->mRotationKeys[i];

			KeyframeQuaternion keyframe{};

			// 時刻を秒に変換
			keyframe.time = static_cast<float>(keyAssimp.mTime / ticksPerSecond);

			// 座標系を変換
			keyframe.value = {
				keyAssimp.mValue.x,
				-keyAssimp.mValue.y,
				-keyAssimp.mValue.z,
				keyAssimp.mValue.w
			};

			nodeAnimation.rotate.push_back(keyframe);
		}

		// -------------------------------------
		// 拡縮
		// -------------------------------------

		for (uint32_t i = 0; i < nodeAnimationAssimp->mNumScalingKeys; ++i) {

			const aiVectorKey& keyAssimp = nodeAnimationAssimp->mScalingKeys[i];

			KeyframeVector3 keyframe{};

			// 時刻を秒に変換
			keyframe.time = static_cast<float>(keyAssimp.mTime / ticksPerSecond);

			// 拡縮情報を取得
			keyframe.value = {
				keyAssimp.mValue.x,
				keyAssimp.mValue.y,
				keyAssimp.mValue.z
			};

			nodeAnimation.scale.push_back(keyframe);
		}
	}

	return animation;
}

/// <summary>
/// モデルファイルを読み込む
/// </summary>
/// <param name="directoryPath">モデルファイルがあるフォルダ</param>
/// <param name="filename">モデルファイル名</param>
/// <returns>読み込んだモデルデータ</returns>
ModelData LoadModelFile(const std::string& directoryPath, const std::string& filename) {

	// ------------------------------
	// 読み込んだモデルデータ
	// ------------------------------
	ModelData modelData{};

	// ------------------------------
	// Assimpを使ってファイルを読み込む
	// ------------------------------
	Assimp::Importer importer;

	std::string filePath =
		directoryPath + "/" + filename;

	const aiScene* scene =
		importer.ReadFile(
			filePath.c_str(),

			// 三角形の頂点順を反転する
			aiProcess_FlipWindingOrder |

			// UVのV方向を反転する
			aiProcess_FlipUVs |

			// 四角形などを三角形に変換する
			aiProcess_Triangulate
		);

	// ------------------------------
	// 読み込み確認
	// ------------------------------
	if (scene == nullptr) {

		std::string errorMessage =
			"Model Load Failed\n"
			"File: " + filePath +
			"\nReason: " + importer.GetErrorString();

		MessageBoxA(
			nullptr,
			errorMessage.c_str(),
			"Model Load Error",
			MB_OK | MB_ICONERROR
		);

		// モデルの読み込みに失敗した場合は例外を送出する
		throw std::runtime_error(errorMessage);
	}

	// Meshが存在することを確認
	assert(scene->HasMeshes());

	// -------------------------------------
	// Node・Animation読み込み
	// -------------------------------------

	// RootNodeを解析
	modelData.rootNode = ReadNode(scene->mRootNode);

	// Animationを読み込む
	modelData.animation = ReadAnimation(scene);

	// =====================================
	// Meshを解析する
	// =====================================

	for (uint32_t meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex) {

		// Meshを取得する
		aiMesh* mesh = scene->mMeshes[meshIndex];

		// 骨格付きMeshか確認する
		if (mesh->HasBones()) {
			modelData.hasSkin = true;
		}

		// 法線とUVが存在することを確認する
		assert(mesh->HasNormals());
		assert(mesh->HasTextureCoords(0));

		// -------------------------------------
		// Vertexを解析する
		// -------------------------------------

		// 現在の頂点数を取得する
		uint32_t vertexOffset = static_cast<uint32_t>(modelData.vertices.size());

		// Meshの頂点数だけ確保する
		modelData.vertices.resize(modelData.vertices.size() + mesh->mNumVertices);

		// すべての頂点を解析する
		for (uint32_t vertexIndex = 0; vertexIndex < mesh->mNumVertices; ++vertexIndex) {

			// 頂点情報を取得する
			const aiVector3D& position = mesh->mVertices[vertexIndex];
			const aiVector3D& normal = mesh->mNormals[vertexIndex];
			const aiVector3D& texcoord = mesh->mTextureCoords[0][vertexIndex];

			// 頂点データを取得する
			VertexData& vertex = modelData.vertices[vertexOffset + vertexIndex];

			// 頂点座標を設定する
			vertex.position = { -position.x, position.y, position.z, 1.0f };

			// 法線を設定する
			vertex.normal = { -normal.x, normal.y, normal.z };

			// UVを設定する
			vertex.texcoord = { texcoord.x, texcoord.y };
		}

		// -------------------------------------
		// Indexを解析する
		// -------------------------------------

		// すべてのFaceを解析する
		for (uint32_t faceIndex = 0; faceIndex < mesh->mNumFaces; ++faceIndex) {

			// Faceを取得する
			const aiFace& face = mesh->mFaces[faceIndex];

			// 三角形になっていることを確認する
			assert(face.mNumIndices == 3);

			// Faceが持つIndexを取得する
			for (uint32_t element = 0; element < face.mNumIndices; ++element) {

				// 頂点Indexを取得する
				uint32_t vertexIndex = face.mIndices[element];

				// 頂点Indexが範囲内か確認する
				assert(vertexIndex < mesh->mNumVertices);

				// Indexを追加する
				modelData.indices.push_back(vertexOffset + vertexIndex);
			}
		}

		// -------------------------------------
		// Skinning
		// -------------------------------------

		for (uint32_t boneIndex = 0; boneIndex < mesh->mNumBones; ++boneIndex) {

			// Boneを取得する
			const aiBone* bone = mesh->mBones[boneIndex];

			// Joint名からWeightデータを取得する
			JointWeightData& jointWeightData = modelData.skinClusterData[bone->mName.C_Str()];

			// Assimpの逆BindPose行列を取得する
			const aiMatrix4x4& offset = bone->mOffsetMatrix;

			// 行ベクトルと左手座標系に変換する
			jointWeightData.inverseBindPoseMatrix = { {
				{ offset.a1, -offset.b1, -offset.c1, -offset.d1 },
				{ -offset.a2, offset.b2, offset.c2, offset.d2 },
				{ -offset.a3, offset.b3, offset.c3, offset.d3 },
				{ -offset.a4, offset.b4, offset.c4, offset.d4 }
			} };

			// 頂点ごとのWeightを保存する
			for (uint32_t weightIndex = 0; weightIndex < bone->mNumWeights; ++weightIndex) {

				const aiVertexWeight& weight = bone->mWeights[weightIndex];

				assert(weight.mVertexId < mesh->mNumVertices);

				// MeshのOffsetを反映する
				jointWeightData.vertexWeights.push_back({ weight.mWeight, vertexOffset + weight.mVertexId });
			}
		}
	}

	// =====================================
	// Materialを解析する
	// =====================================

	for (
		uint32_t materialIndex = 0;
		materialIndex < scene->mNumMaterials;
		++materialIndex
		) {

		// ------------------------------
		// Material取得
		// ------------------------------
		aiMaterial* material = scene->mMaterials[materialIndex];

		// ------------------------------
		// DiffuseTextureがあるか確認
		// ------------------------------
		if (
			material->GetTextureCount(
				aiTextureType_DIFFUSE
			) != 0
			) {

			// Textureパス
			aiString textureFilePath;

			// 0番目のDiffuseTextureを取得
			material->GetTexture(
				aiTextureType_DIFFUSE,
				0,
				&textureFilePath
			);

			// ------------------------------
			// Textureパスを保存
			// ------------------------------
			modelData.material.textureFilePath =
				directoryPath +
				"/" +
				textureFilePath.C_Str();
		}
	}

	// 頂点が読み込めているか確認する
	assert(!modelData.vertices.empty());

	// Indexが読み込めているか確認する
	assert(!modelData.indices.empty());

	// 完成したModelDataを返す
	return modelData;
}