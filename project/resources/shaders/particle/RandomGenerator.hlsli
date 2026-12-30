#ifndef RANDOM_GENERATOR_HLSLI
#define RANDOM_GENERATOR_HLSLI

// =====================================
// 乱数生成
// =====================================

class RandomGenerator
{
    // 乱数の種
    uint seed;

    // =====================================
    // 整数の乱数を生成する
    // =====================================

    uint GenerateUint()
    {
        // Xorshiftで乱数を生成する
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;

        return seed;
    }

    // =====================================
    // 1次元の乱数を生成する
    // =====================================

    float Generate1d()
    {
        // 整数の乱数を取得する
        uint value = GenerateUint();

        // 0以上1未満の値に変換する
        return float(value >> 8) / 16777216.0f;
    }

    // =====================================
    // 3次元の乱数を生成する
    // =====================================

    float3 Generate3d()
    {
        // 各成分の乱数を生成する
        float x = Generate1d();
        float y = Generate1d();
        float z = Generate1d();

        return float3(x, y, z);
    }
};

#endif