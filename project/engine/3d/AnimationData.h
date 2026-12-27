#pragma once

#include "engine/base/Math.h"

#include <vector>
#include <string>
#include <map>

// =====================================
// Keyframe
// =====================================
template <typename TValue>
struct Keyframe {

    // 時刻
    float time;

    // 変換情報
    TValue value;
};

using KeyframeVector3 = Keyframe<Vector3>;
using KeyframeQuaternion = Keyframe<Quaternion>;

// =====================================
// NodeAnimation
// =====================================
struct NodeAnimation {

    // 移動
    std::vector<KeyframeVector3> translate;

    // 回転
    std::vector<KeyframeQuaternion> rotate;

    // 拡縮
    std::vector<KeyframeVector3> scale;
};

// =====================================
// Animation
// =====================================
struct Animation {

    // Animationの長さ
    float duration = 0.0f;

    // NodeごとのAnimation
    std::map<std::string, NodeAnimation> nodeAnimations;
};