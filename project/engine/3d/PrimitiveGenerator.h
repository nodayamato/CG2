#pragma once

#include "ModelData.h"

// =====================================
// プリミティブ形状生成クラス(形の頂点を作る担当)
// =====================================
class PrimitiveGenerator {
public:

    // --------------------------------
    // 2D形状
    // --------------------------------

	// 三角形
    static ModelData CreateTriangle(
        float width,
        float height
    );

	// 四角形
    static ModelData CreateQuad(
        float width,
        float height
    );

	// ひし形
    static ModelData CreateDiamond(
        float width,
        float height
    );

    // 円
    static ModelData CreateCircle(
        float radius,
        uint32_t division
    );

    // --------------------------------
    // 3D形状
    // --------------------------------

	// 球
    static ModelData CreateSphere(
        float radius,
        uint32_t subdivision
    );

	// 円柱
    static ModelData CreateCylinder(
        float radius,
        float height,
        uint32_t division
    );

	// リング
    static ModelData CreateRing(
        float outerRadius,
        float innerRadius,
        uint32_t division
    );
};