#include "PrimitiveGenerator.h"

#include <cassert>
#include <cmath>
#include <numbers>

// =====================================
// 三角形
// =====================================
ModelData PrimitiveGenerator::CreateTriangle(
    float width,
    float height
) {
    assert(width > 0.0f);
    assert(height > 0.0f);

    ModelData modelData{};

    const float halfWidth =
        width * 0.5f;

    const float halfHeight =
        height * 0.5f;

    modelData.vertices.resize(3);

    // ---------------------------------
    // 左下
    // ---------------------------------
    modelData.vertices[0].position = {
        -halfWidth,
        -halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[0].texcoord = {
        0.0f,
        1.0f
    };

    modelData.vertices[0].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // ---------------------------------
    // 上
    // ---------------------------------
    modelData.vertices[1].position = {
        0.0f,
        halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[1].texcoord = {
        0.5f,
        0.0f
    };

    modelData.vertices[1].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // ---------------------------------
    // 右下
    // ---------------------------------
    modelData.vertices[2].position = {
        halfWidth,
        -halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[2].texcoord = {
        1.0f,
        1.0f
    };

    modelData.vertices[2].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    return modelData;
}

// =====================================
// 四角形
// =====================================
ModelData PrimitiveGenerator::CreateQuad(
    float width,
    float height
) {
    assert(width > 0.0f);
    assert(height > 0.0f);

    ModelData modelData{};

    const float halfWidth =
        width * 0.5f;

    const float halfHeight =
        height * 0.5f;

    modelData.vertices.resize(6);

    // -------------------------------------
    // 1枚目の三角形
    // -------------------------------------

    // 左下
    modelData.vertices[0].position = {
        -halfWidth,
        -halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[0].texcoord = {
        0.0f,
        1.0f
    };

    modelData.vertices[0].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // 左上
    modelData.vertices[1].position = {
        -halfWidth,
        halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[1].texcoord = {
        0.0f,
        0.0f
    };

    modelData.vertices[1].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // 右下
    modelData.vertices[2].position = {
        halfWidth,
        -halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[2].texcoord = {
        1.0f,
        1.0f
    };

    modelData.vertices[2].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // -------------------------------------
    // 2枚目の三角形
    // -------------------------------------

    // 左上
    modelData.vertices[3].position = {
        -halfWidth,
        halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[3].texcoord = {
        0.0f,
        0.0f
    };

    modelData.vertices[3].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // 右上
    modelData.vertices[4].position = {
        halfWidth,
        halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[4].texcoord = {
        1.0f,
        0.0f
    };

    modelData.vertices[4].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // 右下
    modelData.vertices[5].position = {
        halfWidth,
        -halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[5].texcoord = {
        1.0f,
        1.0f
    };

    modelData.vertices[5].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    return modelData;
}

// =====================================
// ひし形
// =====================================
ModelData PrimitiveGenerator::CreateDiamond(
    float width,
    float height
) {
    assert(width > 0.0f);
    assert(height > 0.0f);

    ModelData modelData{};

    const float halfWidth =
        width * 0.5f;

    const float halfHeight =
        height * 0.5f;

    modelData.vertices.resize(6);

    // -------------------------------------
    // 左側
    // -------------------------------------

    // 左
    modelData.vertices[0].position = {
        -halfWidth,
        0.0f,
        0.0f,
        1.0f
    };

    modelData.vertices[0].texcoord = {
        0.0f,
        0.5f
    };

    modelData.vertices[0].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // 上
    modelData.vertices[1].position = {
        0.0f,
        halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[1].texcoord = {
        0.5f,
        0.0f
    };

    modelData.vertices[1].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // 下
    modelData.vertices[2].position = {
        0.0f,
        -halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[2].texcoord = {
        0.5f,
        1.0f
    };

    modelData.vertices[2].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // -------------------------------------
    // 右側
    // -------------------------------------

    // 上
    modelData.vertices[3].position = {
        0.0f,
        halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[3].texcoord = {
        0.5f,
        0.0f
    };

    modelData.vertices[3].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // 右
    modelData.vertices[4].position = {
        halfWidth,
        0.0f,
        0.0f,
        1.0f
    };

    modelData.vertices[4].texcoord = {
        1.0f,
        0.5f
    };

    modelData.vertices[4].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    // 下
    modelData.vertices[5].position = {
        0.0f,
        -halfHeight,
        0.0f,
        1.0f
    };

    modelData.vertices[5].texcoord = {
        0.5f,
        1.0f
    };

    modelData.vertices[5].normal = {
        0.0f,
        0.0f,
        -1.0f
    };

    return modelData;
}

// =====================================
// 円
// =====================================
ModelData PrimitiveGenerator::CreateCircle(
    float radius,
    uint32_t division
) {
    assert(radius > 0.0f);
    assert(division >= 3);

    ModelData modelData{};

    modelData.vertices.resize(
        division * 3
    );

    const float angleStep =
        2.0f *
        std::numbers::pi_v<float> /
        static_cast<float>(division);

    for (
        uint32_t i = 0;
        i < division;
        ++i
        ) {

        float angle =
            angleStep *
            static_cast<float>(i);

        float nextAngle =
            angleStep *
            static_cast<float>(i + 1);

        Vector4 center = {
            0.0f,
            0.0f,
            0.0f,
            1.0f
        };

        Vector4 current = {
            std::cos(angle) * radius,
            std::sin(angle) * radius,
            0.0f,
            1.0f
        };

        Vector4 next = {
            std::cos(nextAngle) * radius,
            std::sin(nextAngle) * radius,
            0.0f,
            1.0f
        };

        uint32_t start =
            i * 3;

        // 中心
        modelData.vertices[start + 0] = {
            .position = center,
            .texcoord = {
                0.5f,
                0.5f
            },
            .normal = {
                0.0f,
                0.0f,
                -1.0f
            }
        };

        // 次の頂点
        modelData.vertices[start + 1] = {
            .position = next,
            .texcoord = {
                0.5f +
                std::cos(nextAngle) * 0.5f,

                0.5f -
                std::sin(nextAngle) * 0.5f
            },
            .normal = {
                0.0f,
                0.0f,
                -1.0f
            }
        };

        // 現在の頂点
        modelData.vertices[start + 2] = {
            .position = current,
            .texcoord = {
                0.5f +
                std::cos(angle) * 0.5f,

                0.5f -
                std::sin(angle) * 0.5f
            },
            .normal = {
                0.0f,
                0.0f,
                -1.0f
            }
        };
    }

    return modelData;
}

// =====================================
// 球
// =====================================
ModelData PrimitiveGenerator::CreateSphere(
    float radius,
    uint32_t subdivision
) {
    assert(radius > 0.0f);
    assert(subdivision >= 3);

    ModelData modelData{};

    const float lonEvery =
        std::numbers::pi_v<float> *
        2.0f /
        static_cast<float>(subdivision);

    const float latEvery =
        std::numbers::pi_v<float> /
        static_cast<float>(subdivision);

    modelData.vertices.resize(
        subdivision *
        subdivision *
        6
    );

    for (
        uint32_t latIndex = 0;
        latIndex < subdivision;
        ++latIndex
        ) {

        float lat =
            -std::numbers::pi_v<float> /
            2.0f +
            latEvery *
            static_cast<float>(latIndex);

        float nextLat = lat + latEvery;

        for (
            uint32_t lonIndex = 0;
            lonIndex < subdivision;
            ++lonIndex
            ) {

            float lon =
                lonEvery *
                static_cast<float>(lonIndex);

            float nextLon =
                lon + lonEvery;

            uint32_t start =
                (
                    latIndex *
                    subdivision +
                    lonIndex
                    ) * 6;

            // ---------------------------------
            // 球面上の4点
            // ---------------------------------

            Vector4 a = {
                std::cos(lat) *
                std::cos(lon) *
                radius,

                std::sin(lat) *
                radius,

                std::cos(lat) *
                std::sin(lon) *
                radius,

                1.0f
            };

            Vector4 b = {
                std::cos(nextLat) *
                std::cos(lon) *
                radius,

                std::sin(nextLat) *
                radius,

                std::cos(nextLat) *
                std::sin(lon) *
                radius,

                1.0f
            };

            Vector4 c = {
                std::cos(lat) *
                std::cos(nextLon) *
                radius,

                std::sin(lat) *
                radius,

                std::cos(lat) *
                std::sin(nextLon) *
                radius,

                1.0f
            };

            Vector4 d = {
                std::cos(nextLat) *
                std::cos(nextLon) *
                radius,

                std::sin(nextLat) *
                radius,

                std::cos(nextLat) *
                std::sin(nextLon) *
                radius,

                1.0f
            };

            // ---------------------------------
            // 法線
            // 半径は含めず単位球方向
            // ---------------------------------

            Vector3 normalA = {
                std::cos(lat) *
                std::cos(lon),

                std::sin(lat),

                std::cos(lat) *
                std::sin(lon)
            };

            Vector3 normalB = {
                std::cos(nextLat) *
                std::cos(lon),

                std::sin(nextLat),

                std::cos(nextLat) *
                std::sin(lon)
            };

            Vector3 normalC = {
                std::cos(lat) *
                std::cos(nextLon),

                std::sin(lat),

                std::cos(lat) *
                std::sin(nextLon)
            };

            Vector3 normalD = {
                std::cos(nextLat) *
                std::cos(nextLon),

                std::sin(nextLat),

                std::cos(nextLat) *
                std::sin(nextLon)
            };

            // ---------------------------------
            // UV
            // ---------------------------------

            float u0 =
                static_cast<float>(
                    lonIndex
                    ) /
                static_cast<float>(
                    subdivision
                    );

            float u1 =
                static_cast<float>(
                    lonIndex + 1
                    ) /
                static_cast<float>(
                    subdivision
                    );

            float v0 =
                1.0f -
                static_cast<float>(
                    latIndex
                    ) /
                static_cast<float>(
                    subdivision
                    );

            float v1 =
                1.0f -
                static_cast<float>(
                    latIndex + 1
                    ) /
                static_cast<float>(
                    subdivision
                    );

            // ---------------------------------
            // 1枚目
            // ---------------------------------

            modelData.vertices[start + 0] = {
                .position = a,
                .texcoord = { u0, v0 },
                .normal = normalA
            };

            modelData.vertices[start + 1] = {
                .position = b,
                .texcoord = { u0, v1 },
                .normal = normalB
            };

            modelData.vertices[start + 2] = {
                .position = c,
                .texcoord = { u1, v0 },
                .normal = normalC
            };

            // ---------------------------------
            // 2枚目
            // ---------------------------------

            modelData.vertices[start + 3] = {
                .position = c,
                .texcoord = { u1, v0 },
                .normal = normalC
            };

            modelData.vertices[start + 4] = {
                .position = b,
                .texcoord = { u0, v1 },
                .normal = normalB
            };

            modelData.vertices[start + 5] = {
                .position = d,
                .texcoord = { u1, v1 },
                .normal = normalD
            };
        }
    }

    return modelData;
}

// =====================================
// 円柱
// =====================================
ModelData PrimitiveGenerator::CreateCylinder(
    float radius,
    float height,
    uint32_t division
) {
    assert(radius > 0.0f);
    assert(height > 0.0f);
    assert(division >= 3);

    ModelData modelData{};

    const float halfHeight =
        height * 0.5f;

    const float angleStep =
        2.0f *
        std::numbers::pi_v<float> /
        static_cast<float>(division);

    // 1分割につき
    //
    // 側面 6頂点
    // 上面 3頂点
    // 下面 3頂点
    //
    // 合計12頂点
    modelData.vertices.resize(
        division * 12
    );

    for (
        uint32_t i = 0;
        i < division;
        ++i
        ) {

        float angle =
            angleStep *
            static_cast<float>(i);

        float nextAngle =
            angleStep *
            static_cast<float>(i + 1);

        float cosA =
            std::cos(angle);

        float sinA =
            std::sin(angle);

        float cosB =
            std::cos(nextAngle);

        float sinB =
            std::sin(nextAngle);

        // =====================================
        // 円周上の座標
        // =====================================

        Vector4 bottomA = {
            cosA * radius,
            -halfHeight,
            sinA * radius,
            1.0f
        };

        Vector4 topA = {
            cosA * radius,
            halfHeight,
            sinA * radius,
            1.0f
        };

        Vector4 bottomB = {
            cosB * radius,
            -halfHeight,
            sinB * radius,
            1.0f
        };

        Vector4 topB = {
            cosB * radius,
            halfHeight,
            sinB * radius,
            1.0f
        };

        Vector3 normalA = {
            cosA,
            0.0f,
            sinA
        };

        Vector3 normalB = {
            cosB,
            0.0f,
            sinB
        };

        uint32_t start =
            i * 12;

        // =====================================
        // 側面
        // =====================================

        float u0 =
            static_cast<float>(i) /
            static_cast<float>(division);

        float u1 =
            static_cast<float>(i + 1) /
            static_cast<float>(division);

        // 1枚目
        modelData.vertices[start + 0] = {
            .position = bottomA,
            .texcoord = {
                u0,
                1.0f
            },
            .normal = normalA
        };

        modelData.vertices[start + 1] = {
            .position = topA,
            .texcoord = {
                u0,
                0.0f
            },
            .normal = normalA
        };

        modelData.vertices[start + 2] = {
            .position = bottomB,
            .texcoord = {
                u1,
                1.0f
            },
            .normal = normalB
        };

        // 2枚目
        modelData.vertices[start + 3] = {
            .position = bottomB,
            .texcoord = {
                u1,
                1.0f
            },
            .normal = normalB
        };

        modelData.vertices[start + 4] = {
            .position = topA,
            .texcoord = {
                u0,
                0.0f
            },
            .normal = normalA
        };

        modelData.vertices[start + 5] = {
            .position = topB,
            .texcoord = {
                u1,
                0.0f
            },
            .normal = normalB
        };

        // =====================================
        // 上面
        // =====================================

        Vector4 topCenter = {
            0.0f,
            halfHeight,
            0.0f,
            1.0f
        };

        modelData.vertices[start + 6] = {
            .position = topCenter,
            .texcoord = {
                0.5f,
                0.5f
            },
            .normal = {
                0.0f,
                1.0f,
                0.0f
            }
        };

        modelData.vertices[start + 7] = {
            .position = topB,
            .texcoord = {
                0.5f + cosB * 0.5f,
                0.5f - sinB * 0.5f
            },
            .normal = {
                0.0f,
                1.0f,
                0.0f
            }
        };

        modelData.vertices[start + 8] = {
            .position = topA,
            .texcoord = {
                0.5f + cosA * 0.5f,
                0.5f - sinA * 0.5f
            },
            .normal = {
                0.0f,
                1.0f,
                0.0f
            }
        };

        // =====================================
        // 下面
        // =====================================

        Vector4 bottomCenter = {
            0.0f,
            -halfHeight,
            0.0f,
            1.0f
        };

        modelData.vertices[start + 9] = {
            .position = bottomCenter,
            .texcoord = {
                0.5f,
                0.5f
            },
            .normal = {
                0.0f,
                -1.0f,
                0.0f
            }
        };

        modelData.vertices[start + 10] = {
            .position = bottomA,
            .texcoord = {
                0.5f + cosA * 0.5f,
                0.5f - sinA * 0.5f
            },
            .normal = {
                0.0f,
                -1.0f,
                0.0f
            }
        };

        modelData.vertices[start + 11] = {
            .position = bottomB,
            .texcoord = {
                0.5f + cosB * 0.5f,
                0.5f - sinB * 0.5f
            },
            .normal = {
                0.0f,
                -1.0f,
                0.0f
            }
        };
    }

    return modelData;
}

// =====================================
// リング
// =====================================
ModelData PrimitiveGenerator::CreateRing(
    float outerRadius,
    float innerRadius,
    uint32_t division
) {
    assert(outerRadius > 0.0f);
    assert(innerRadius > 0.0f);
    assert(outerRadius > innerRadius);
    assert(division >= 3);

    ModelData modelData{};

    // 1分割につき三角形2枚
    modelData.vertices.resize(division * 6);

    // 1分割あたりの角度
    const float radianPerDivide =
        2.0f * std::numbers::pi_v<float> /
        static_cast<float>(division);

    // -------------------------------------
    // Ringを1周作る
    // -------------------------------------
    for (uint32_t index = 0; index < division; ++index) {

        // 現在の角度
        float radian =
            static_cast<float>(index) *
            radianPerDivide;

        // 次の角度
        float nextRadian =
            static_cast<float>(index + 1) *
            radianPerDivide;

        // 現在のsinとcos
        float sinValue = std::sin(radian);
        float cosValue = std::cos(radian);

        // 次のsinとcos
        float sinNext = std::sin(nextRadian);
        float cosNext = std::cos(nextRadian);

        // UVのU座標
        float u =
            static_cast<float>(index) /
            static_cast<float>(division);

        float uNext =
            static_cast<float>(index + 1) /
            static_cast<float>(division);

        // 頂点の開始位置
        uint32_t start = index * 6;

        // -------------------------------------
        // Ringの4頂点
        // -------------------------------------

        // 外側の現在位置
        Vector4 outer0 = {
            -sinValue * outerRadius,
            cosValue * outerRadius,
            0.0f,
            1.0f
        };

        // 外側の次の位置
        Vector4 outer1 = {
            -sinNext * outerRadius,
            cosNext * outerRadius,
            0.0f,
            1.0f
        };

        // 内側の現在位置
        Vector4 inner0 = {
            -sinValue * innerRadius,
            cosValue * innerRadius,
            0.0f,
            1.0f
        };

        // 内側の次の位置
        Vector4 inner1 = {
            -sinNext * innerRadius,
            cosNext * innerRadius,
            0.0f,
            1.0f
        };

        // 正面向きの法線
        Vector3 normal = {
            0.0f,
            0.0f,
            -1.0f
        };

        // -------------------------------------
        // 1枚目の三角形
        // -------------------------------------

        modelData.vertices[start + 0] = {
            .position = outer0,
            .texcoord = { u, 0.0f },
            .normal = normal
        };

        modelData.vertices[start + 1] = {
            .position = outer1,
            .texcoord = { uNext, 0.0f },
            .normal = normal
        };

        modelData.vertices[start + 2] = {
            .position = inner0,
            .texcoord = { u, 1.0f },
            .normal = normal
        };

        // -------------------------------------
        // 2枚目の三角形
        // -------------------------------------

        modelData.vertices[start + 3] = {
            .position = inner0,
            .texcoord = { u, 1.0f },
            .normal = normal
        };

        modelData.vertices[start + 4] = {
            .position = outer1,
            .texcoord = { uNext, 0.0f },
            .normal = normal
        };

        modelData.vertices[start + 5] = {
            .position = inner1,
            .texcoord = { uNext, 1.0f },
            .normal = normal
        };
    }

    return modelData;
}