#include "Skeleton.h"
#include <cstddef>

/// <summary>
/// 指定した時刻のVector3を計算する
/// </summary>
/// <param name="keyframes">Keyframeの配列</param>
/// <param name="time">現在の再生時間</param>
/// <param name="defaultValue">Keyframeがない場合の値</param>
/// <returns>補間されたVector3</returns>
static Vector3 CalculateValue(const std::vector<KeyframeVector3>& keyframes, float time, const Vector3& defaultValue) {

    // Keyframeが存在しない場合
    if (keyframes.empty()) {
        return defaultValue;
    }

    // 最初のKeyframeより前の場合
    if (keyframes.size() == 1 || time <= keyframes.front().time) {
        return keyframes.front().value;
    }

    // -------------------------------------
    // Keyframe間を補間
    // -------------------------------------

    for (size_t index = 0; index + 1 < keyframes.size(); ++index) {

        const auto& start = keyframes[index];
        const auto& end = keyframes[index + 1];

        // 現在時刻がKeyframe間にあるか
        if (start.time <= time && time < end.time) {

            // 補間率を計算
            float t = (time - start.time) / (end.time - start.time);

            // 線形補間
            return Lerp(start.value, end.value, t);
        }
    }

    // 最後のKeyframeを返す
    return keyframes.back().value;
}

/// <summary>
/// 指定した時刻のクォータニオンを計算する
/// </summary>
/// <param name="keyframes">Keyframeの配列</param>
/// <param name="time">現在の再生時間</param>
/// <param name="defaultValue">Keyframeがない場合の値</param>
/// <returns>補間されたクォータニオン</returns>
static Quaternion CalculateValue(const std::vector<KeyframeQuaternion>& keyframes, float time, const Quaternion& defaultValue) {

    // Keyframeが存在しない場合
    if (keyframes.empty()) {
        return defaultValue;
    }

    // 最初のKeyframeより前の場合
    if (keyframes.size() == 1 || time <= keyframes.front().time) {
        return keyframes.front().value;
    }

    // -------------------------------------
    // Keyframe間を補間
    // -------------------------------------

    for (size_t index = 0; index + 1 < keyframes.size(); ++index) {

        const auto& start = keyframes[index];
        const auto& end = keyframes[index + 1];

        // 現在時刻がKeyframe間にあるか
        if (start.time <= time && time < end.time) {

            // 補間率を計算
            float t = (time - start.time) / (end.time - start.time);

            // 球面線形補間
            return Slerp(start.value, end.value, t);
        }
    }

    // 最後のKeyframeを返す
    return keyframes.back().value;
}

/// <summary>
/// NodeからJointを再帰的に作る
/// </summary>
/// <param name="node">変換するNode</param>
/// <param name="parent">親Jointの番号</param>
/// <param name="joints">Jointの配列</param>
/// <returns>作成したJointの番号</returns>
int32_t CreateJoint(
    const Node& node,
    std::optional<int32_t> parent,
    std::vector<Joint>& joints
) {
    Joint joint{};

    // -------------------------------------
    // Jointの作成
    // -------------------------------------

    joint.name = node.name;
    joint.transform = node.transform;
    joint.localMatrix = node.localMatrix;
    joint.skeletonSpaceMatrix = MakeIdentity4x4();

    // 自身と親の番号を設定する
    joint.index = static_cast<int32_t>(joints.size());
    joint.parent = parent;

    // 親を先に配列へ追加する
    int32_t index = joint.index;
    joints.push_back(joint);

    // -------------------------------------
    // 子Jointの作成
    // -------------------------------------

    for (const Node& child : node.children) {

        // 子Jointを再帰的に作成する
        int32_t childIndex = CreateJoint(child, index, joints);

        // 自身の子Jointとして登録する
        joints[index].children.push_back(childIndex);
    }

    return index;
}

/// <summary>
/// RootNodeからSkeletonを作る
/// </summary>
/// <param name="rootNode">ルートNode</param>
/// <returns>作成したSkeleton</returns>
Skeleton CreateSkeleton(const Node& rootNode) {

    Skeleton skeleton{};

    // RootJointからすべてのJointを作る
    skeleton.root = CreateJoint(rootNode, std::nullopt, skeleton.joints);

    // 名前からJointの番号を検索できるようにする
    for (const Joint& joint : skeleton.joints) {
        skeleton.jointMap.emplace(joint.name, joint.index);
    }

    // 初期姿勢の行列を更新する
    UpdateSkeleton(skeleton);

    return skeleton;
}

/// <summary>
/// Skeletonの変換行列を更新する
/// </summary>
/// <param name="skeleton">更新するSkeleton</param>
void UpdateSkeleton(Skeleton& skeleton) {

    // 親Jointから順番に更新する
    for (Joint& joint : skeleton.joints) {

        const auto& transform = joint.transform;

        // Transformからローカル行列を作る
        joint.localMatrix = MakeAffineMatrix(transform);

        // 親Jointが存在する場合
        if (joint.parent.has_value()) {

            const Joint& parent = skeleton.joints[*joint.parent];

            // 親の変換行列を反映する
            joint.skeletonSpaceMatrix = Multiply(joint.localMatrix, parent.skeletonSpaceMatrix);
        }
        else {

            // RootJointの場合
            joint.skeletonSpaceMatrix = joint.localMatrix;
        }
    }
}

/// <summary>
/// Skeletonにアニメーションを適用する
/// </summary>
/// <param name="skeleton">適用するSkeleton</param>
/// <param name="animation">アニメーションデータ</param>
/// <param name="animationTime">再生時間</param>
void ApplyAnimation(Skeleton& skeleton, const Animation& animation, float animationTime) {

    // すべてのJointを確認する
    for (Joint& joint : skeleton.joints) {

        // Joint名からアニメーションを探す
        auto it = animation.nodeAnimations.find(joint.name);

        // アニメーションがないJointはそのまま
        if (it == animation.nodeAnimations.end()) {
            continue;
        }

        const NodeAnimation& nodeAnimation = it->second;

        // 移動を適用する
        joint.transform.translate = CalculateValue(
            nodeAnimation.translate,
            animationTime,
            joint.transform.translate
        );

        // 回転を適用する
        joint.transform.rotate = CalculateValue(
            nodeAnimation.rotate,
            animationTime,
            joint.transform.rotate
        );

        // 拡縮を適用する
        joint.transform.scale = CalculateValue(
            nodeAnimation.scale,
            animationTime,
            joint.transform.scale
        );
    }
}