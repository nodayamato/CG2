#pragma once

#include "engine/base/Math.h"

class Object3d;

/// <summary>
/// Skeletonをデバッグ描画する
/// </summary>
/// <param name="object">描画するObject</param>
/// <param name="viewProjectionMatrix">ビュー射影行列</param>
/// <param name="jointRadius">Jointの半径</param>
void DrawSkeletonDebug(const Object3d& object, const Matrix4x4& viewProjectionMatrix, float jointRadius = 0.08f);