#pragma once
#include <array>
#include <algorithm>
#include <cmath>

namespace ModelMath
{
    using Vec4 = std::array<float, 4>;
    using Mat4 = std::array<float, 16>;

    inline Mat4 Identity()
    {
        return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    }

    inline Mat4 Multiply(const Mat4& a, const Mat4& b)
    {
        Mat4 result{};
        for (int column = 0; column < 4; ++column)
        {
            for (int row = 0; row < 4; ++row)
            {
                for (int k = 0; k < 4; ++k)
                {
                    result[column * 4 + row] += a[k * 4 + row] * b[column * 4 + k];
                }
            }
        }
        return result;
    }

    inline Vec4 Normalize(Vec4 q)
    {
        float length = 0;
        for (float v : q)
        {
            length += v * v;
        }
        if (length < 1e-12f)
        {
            return {0, 0, 0, 1};
        }
        for (auto& v : q)
        {
            v /= std::sqrt(length);
        }
        return q;
    }

    inline Vec4 Slerp(Vec4 a, Vec4 b, float t)
    {
        a = Normalize(a);
        b = Normalize(b);
        float dot = 0;
        for (int i = 0; i < 4; ++i)
        {
            dot += a[i] * b[i];
        }
        if (dot < 0)
        {
            dot = -dot;
            for (auto& value : b)
            {
                value = -value;
            }
        }
        const float angle = std::acos(std::clamp(dot, -1.0f, 1.0f));
        const float wa = angle < 0.001f ? 1 - t : std::sin((1 - t) * angle) / std::sin(angle);
        const float wb = angle < 0.001f ? t : std::sin(t * angle) / std::sin(angle);
        Vec4 result{};
        for (int i = 0; i < 4; ++i)
        {
            result[i] = a[i] * wa + b[i] * wb;
        }
        return Normalize(result);
    }

    inline Mat4 Compose(Vec4 translation, Vec4 rotation, Vec4 scale)
    {
        const auto q = Normalize(rotation);
        const float x = q[0];
        const float y = q[1];
        const float z = q[2];
        const float w = q[3];
        return {(1 - 2 * y * y - 2 * z * z) * scale[0],
                (2 * x * y + 2 * z * w) * scale[0],
                (2 * x * z - 2 * y * w) * scale[0],
                0,
                (2 * x * y - 2 * z * w) * scale[1],
                (1 - 2 * x * x - 2 * z * z) * scale[1],
                (2 * y * z + 2 * x * w) * scale[1],
                0,
                (2 * x * z + 2 * y * w) * scale[2],
                (2 * y * z - 2 * x * w) * scale[2],
                (1 - 2 * x * x - 2 * y * y) * scale[2],
                0,
                translation[0],
                translation[1],
                translation[2],
                1};
    }
} // namespace ModelMath
