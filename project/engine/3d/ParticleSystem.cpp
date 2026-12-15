#include "engine/3d/ParticleSystem.h"

#include <numbers>

// -----------------
// AABBとPointの衝突判定
// -----------------
bool IsCollision(
	const AABB& aabb,
	const Vector3& point) {

	if (point.x < aabb.min.x ||
		point.x > aabb.max.x) {

		return false;
	}

	if (point.y < aabb.min.y ||
		point.y > aabb.max.y) {

		return false;
	}

	if (point.z < aabb.min.z ||
		point.z > aabb.max.z) {

		return false;
	}

	return true;
}

// -----------------
// AccelerationField設定
// -----------------
void ParticleSystem::SetAccelerationField(
	const AccelerationField& field) {

	accelerationField_ = field;
}

// -----------------
// 初期化
// -----------------
void ParticleSystem::Initialize() {

	// 乱数生成器を初期化
	std::random_device seedGenerator;
	randomEngine_.seed(seedGenerator());

	// Particleを初期化
	particles_.clear();

	// 描画数を初期化
	numInstance_ = 0;
}

// -----------------
// Particle追加
// -----------------
void ParticleSystem::AddParticles(uint32_t count) {

	for (uint32_t index = 0; index < count; ++index) {

		particles_.push_back(
			MakeNewParticle(
				{ 0.0f, 0.0f, 0.0f }
			)
		);
	}
}

// -----------------
// EmitterからParticle生成
// -----------------
void ParticleSystem::Emit(const Emitter& emitter) {

	for (uint32_t count = 0; count < emitter.count; ++count) {

		particles_.push_back(
			MakeNewParticle(
				emitter.transform.translate
			)
		);
	}
}

// -----------------
// Particle生成
// -----------------
Particle ParticleSystem::MakeNewParticle(const Vector3& translate) {

	// -------------------------------------
	// ランダム値
	// -------------------------------------

	// Z回転をランダムにする
	std::uniform_real_distribution<float> distRotate(
		-std::numbers::pi_v<float>,
		std::numbers::pi_v<float>
	);

	// 縦方向の大きさをランダムにする
	std::uniform_real_distribution<float> distScale(0.4f, 1.5f);

	Particle particle{};

	// -------------------------------------
	// Scale
	// -------------------------------------

	// Ringを細長い楕円にする
	particle.transform.scale = {
		0.35f,
		distScale(randomEngine_),
		1.0f
	};

	// -------------------------------------
	// Rotate
	// -------------------------------------

	// Z軸をランダムに回転する
	particle.transform.rotate = {
		0.0f,
		0.0f,
		distRotate(randomEngine_)
	};

	// -------------------------------------
	// Position
	// -------------------------------------

	// Emitterの位置に発生させる
	particle.transform.translate = translate;

	// -------------------------------------
	// Velocity
	// -------------------------------------

	// 動かさない
	particle.velocity = {
		0.0f,
		0.0f,
		0.0f
	};

	// -------------------------------------
	// Color
	// -------------------------------------

	// 白色
	particle.color = {
		1.0f,
		1.0f,
		1.0f,
		1.0f
	};

	// -------------------------------------
	// LifeTime
	// -------------------------------------

	// 1秒で消える
	particle.lifeTime = 1.0f;

	// 経過時間
	particle.currentTime = 0.0f;

	return particle;
}

// -----------------
// 更新
// -----------------
void ParticleSystem::Update(
	const Matrix4x4& viewProjectionMatrix,
	const Matrix4x4& billboardMatrix,
	ParticleForGPU* instancingData,
	float deltaTime,
	bool useBillboard,
	bool useAccelerationField) {

	// -----------------
	// 描画数リセット
	// -----------------
	numInstance_ = 0;

	// -----------------
	// Particle更新
	// -----------------
	for (std::list<Particle>::iterator particleIterator = particles_.begin(); particleIterator != particles_.end();) {

		// -----------------
		// 寿命切れなら削除
		// -----------------
		if (particleIterator->lifeTime <=
			particleIterator->currentTime) {

			particleIterator =
				particles_.erase(
					particleIterator
				);

			continue;
		}

		// -----------------
		// 経過時間
		// -----------------
		particleIterator->currentTime += deltaTime;

		// -----------------
		// Field
		// -----------------
		if (useAccelerationField && IsCollision(
			accelerationField_.area,
			particleIterator->
			transform.translate)) {

			particleIterator->velocity.x +=
				accelerationField_.acceleration.x *
				deltaTime;

			particleIterator->velocity.y +=
				accelerationField_.acceleration.y *
				deltaTime;

			particleIterator->velocity.z +=
				accelerationField_.acceleration.z *
				deltaTime;
		}

		// -----------------
		// 位置更新
		// -----------------
		particleIterator->transform.translate.x +=
			particleIterator->velocity.x *
			deltaTime;

		particleIterator->transform.translate.y +=
			particleIterator->velocity.y *
			deltaTime;

		particleIterator->transform.translate.z +=
			particleIterator->velocity.z *
			deltaTime;

		// -----------------
		// GPU最大数以内だけ描画データ作成
		// -----------------
		if (numInstance_ <
			kNumMaxInstance) {

			Matrix4x4 worldMatrix{};

			// -----------------
			// Billboardあり
			// -----------------
			if (useBillboard) {

				Matrix4x4 scaleMatrix =
					MakeScaleMatrix(
						particleIterator->transform.scale
					);

				// Z回転
				Matrix4x4 rotateMatrix =
					MakeRotateZMatrix(
						particleIterator->transform.rotate.z
					);

				Matrix4x4 translateMatrix =
					MakeTranslateMatrix(
						particleIterator->transform.translate
					);

				// Scale → Z回転 → Billboard → Translate
				worldMatrix =
					Multiply(
						Multiply(
							Multiply(
								scaleMatrix,
								rotateMatrix
							),
							billboardMatrix
						),
						translateMatrix
					);
			}

			// -----------------
			// Billboardなし
			// -----------------
			else {

				worldMatrix =
					MakeAffineMatrix(
						particleIterator->
						transform.scale,

						particleIterator->
						transform.rotate,

						particleIterator->
						transform.translate
					);
			}

			// -----------------
			// WVP
			// -----------------
			Matrix4x4
				worldViewProjectionMatrix =
				Multiply(
					worldMatrix,
					viewProjectionMatrix
				);

			// -----------------
			// GPUへ送る
			// -----------------
			instancingData[numInstance_].WVP =
				worldViewProjectionMatrix;

			instancingData[numInstance_].World =
				worldMatrix;

			instancingData[numInstance_].color =
				particleIterator->color;

			// -----------------
			// Alpha
			// -----------------
			float alpha =
				1.0f -
				(
					particleIterator->
					currentTime /

					particleIterator->
					lifeTime
					);

			instancingData[numInstance_].
				color.w = alpha;

			// -----------------
			// Dissolve
			// -----------------
			float dissolve =
				particleIterator->
				currentTime /

				particleIterator->
				lifeTime;

			instancingData[numInstance_].
				dissolveThreshold =
				dissolve;

			// -----------------
			// 描画数を増やす
			// -----------------
			++numInstance_;
		}

		// -----------------
		// 次のParticleへ
		// -----------------
		++particleIterator;
	}
}