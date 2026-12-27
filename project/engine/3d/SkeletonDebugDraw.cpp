#include "engine/3d/SkeletonDebugDraw.h"
#include "engine/3d/Object3d.h"

#ifdef USE_IMGUI

#include "externals/imgui/imgui.h"

#include <cmath>

/// <summary>
/// ワールド座標を画面座標に変換する
/// </summary>
/// <param name="position">ワールド座標</param>
/// <param name="matrix">ビュー射影行列</param>
/// <param name="screen">変換後の座標</param>
/// <returns>変換できたらtrue</returns>
static bool ProjectToScreen(const Vector3& position, const Matrix4x4& matrix, ImVec2& screen) {

    // 同次座標に変換する
    const float p[4] = { position.x, position.y, position.z, 1.0f };
    float v[4]{};

    // 行列を掛け合わせる
    for (int x = 0; x < 4; ++x) {
        for (int y = 0; y < 4; ++y) {
            v[x] += p[y] * matrix.m[y][x];
        }
    }

    Vector4 clip = { v[0], v[1], v[2], v[3] };

    // カメラの前方と奥行きを確認する
    if (clip.w <= 0.0001f || clip.z < 0.0f || clip.z > clip.w) {
        return false;
    }

    // 透視除算を行う
    float ndcX = clip.x / clip.w;
    float ndcY = clip.y / clip.w;

    // 画面の大きさを取得する
    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    // 画面座標へ変換する
    screen.x = viewport->Pos.x + (ndcX + 1.0f) * viewport->Size.x * 0.5f;
    screen.y = viewport->Pos.y + (1.0f - ndcY) * viewport->Size.y * 0.5f;

    return true;
}

/// <summary>
/// ワールド座標の線を描画する
/// </summary>
/// <param name="drawList">描画先</param>
/// <param name="start">始点</param>
/// <param name="end">終点</param>
/// <param name="matrix">ビュー射影行列</param>
/// <param name="color">線の色</param>
static void DrawWorldLine(ImDrawList* drawList, const Vector3& start, const Vector3& end, const Matrix4x4& matrix, ImU32 color) {

    ImVec2 screenStart, screenEnd;

    // 両端を画面座標に変換する
    if (ProjectToScreen(start, matrix, screenStart) && ProjectToScreen(end, matrix, screenEnd)) {

        // 線を描画する
        drawList->AddLine(screenStart, screenEnd, color, 1.5f);
    }
}

/// <summary>
/// 球の円周上の座標を求める
/// </summary>
/// <param name="center">球の中心</param>
/// <param name="radius">半径</param>
/// <param name="axis">円の向き</param>
/// <param name="angle">角度</param>
/// <returns>円周上の座標</returns>
static Vector3 CirclePoint(const Vector3& center, float radius, int axis, float angle) {

    // 円周上の座標を求める
    float c = std::cos(angle) * radius;
    float s = std::sin(angle) * radius;

    // YZ平面
    if (axis == 0) {
        return { center.x, center.y + c, center.z + s };
    }

    // XZ平面
    if (axis == 1) {
        return { center.x + c, center.y, center.z + s };
    }

    // XY平面
    return { center.x + c, center.y + s, center.z };
}

/// <summary>
/// Jointをワイヤー球で描画する
/// </summary>
/// <param name="drawList">描画先</param>
/// <param name="center">球の中心</param>
/// <param name="radius">半径</param>
/// <param name="matrix">ビュー射影行列</param>
/// <param name="color">球の色</param>
static void DrawJointSphere(ImDrawList* drawList, const Vector3& center, float radius, const Matrix4x4& matrix, ImU32 color) {

    constexpr int kSegments = 24;
    constexpr float kAngleStep = 6.283185307f / kSegments;

    // XYZの3方向に円を描く
    for (int axis = 0; axis < 3; ++axis) {

        for (int i = 0; i < kSegments; ++i) {

            // 円周上の始点と終点を求める
            Vector3 start = CirclePoint(center, radius, axis, i * kAngleStep);
            Vector3 end = CirclePoint(center, radius, axis, (i + 1) * kAngleStep);

            // 線を描画する
            DrawWorldLine(drawList, start, end, matrix, color);
        }
    }
}

#endif

/// <summary>
/// Skeletonをデバッグ描画する
/// </summary>
/// <param name="object">描画するObject</param>
/// <param name="viewProjectionMatrix">ビュー射影行列</param>
/// <param name="jointRadius">Jointの半径</param>
void DrawSkeletonDebug(const Object3d& object, const Matrix4x4& viewProjectionMatrix, float jointRadius) {

#ifdef USE_IMGUI

    // ImGuiが初期化されていない場合
    if (ImGui::GetCurrentContext() == nullptr) {
        return;
    }

    // Skeletonを取得する
    const Skeleton& skeleton = object.GetSkeleton();

    // 描画先を取得する
    ImDrawList* drawList = ImGui::GetForegroundDrawList();

    // 描画色を設定する
    const ImU32 boneColor = IM_COL32(255, 200, 70, 255);
    const ImU32 jointColor = IM_COL32(80, 230, 255, 255);

    // すべてのJointを描画する
    for (const Joint& joint : skeleton.joints) {

        // Jointのワールド行列を取得する
        Matrix4x4 world = object.GetJointWorldMatrix(joint.index);

        // Jointの座標を取得する
        Vector3 position = {
            world.m[3][0],
            world.m[3][1],
            world.m[3][2]
        };

        // 親Jointが存在する場合
        if (joint.parent.has_value()) {

            // 親Jointのワールド行列を取得する
            Matrix4x4 parent = object.GetJointWorldMatrix(*joint.parent);

            // 親Jointの座標を取得する
            Vector3 parentPosition = {
                parent.m[3][0],
                parent.m[3][1],
                parent.m[3][2]
            };

            // 親子間に線を描く
            DrawWorldLine(drawList, parentPosition, position, viewProjectionMatrix, boneColor);
        }

        // Jointを球で描画する
        DrawJointSphere(drawList, position, jointRadius, viewProjectionMatrix, jointColor);

        // -------------------------------------
        // Jointの回転を描画する
        // -------------------------------------

        // 軸の長さ
        float axisLength = jointRadius * 2.0f;

        // X軸の終点
        Vector3 xAxis = {
            position.x + world.m[0][0] * axisLength,
            position.y + world.m[0][1] * axisLength,
            position.z + world.m[0][2] * axisLength
        };

        // Y軸の終点
        Vector3 yAxis = {
            position.x + world.m[1][0] * axisLength,
            position.y + world.m[1][1] * axisLength,
            position.z + world.m[1][2] * axisLength
        };

        // Z軸の終点
        Vector3 zAxis = {
            position.x + world.m[2][0] * axisLength,
            position.y + world.m[2][1] * axisLength,
            position.z + world.m[2][2] * axisLength
        };

        // X軸を赤色で描画する
        DrawWorldLine(drawList, position, xAxis, viewProjectionMatrix, IM_COL32(255, 0, 0, 255));

        // Y軸を緑色で描画する
        DrawWorldLine(drawList, position, yAxis, viewProjectionMatrix, IM_COL32(0, 255, 0, 255));

        // Z軸を青色で描画する
        DrawWorldLine(drawList, position, zAxis, viewProjectionMatrix, IM_COL32(0, 0, 255, 255));
    }

#else

    // ImGui無効時は描画しない
    (void)object;
    (void)viewProjectionMatrix;
    (void)jointRadius;

#endif
}