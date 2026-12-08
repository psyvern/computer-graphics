#pragma once

#include "types.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vector_relational.hpp>

using glm::vec, glm::qua, glm::length_t, glm::qualifier;

template <length_t L, typename T, qualifier Q>
struct std::formatter<vec<L, T, Q>> : std::formatter<T> {
    template <typename FormatContext>
    auto format(const vec<L, T, Q>& v, FormatContext& ctx) const {
        auto out = ctx.out();
        *out++ = '(';
        for (glm::length_t i = 0; i < L; ++i) {
            if (i > 0) {
                *out++ = ',';
                *out++ = ' ';
            }
            ctx.advance_to(out);
            out = std::formatter<T>::format(v[i], ctx);
        }
        *out++ = ')';
        return out;
    }
};

template <typename T, qualifier Q>
struct std::formatter<qua<T, Q>> : std::formatter<T> {
    template <typename FormatContext>
    auto format(const qua<T, Q>& v, FormatContext& ctx) const {
        auto out = ctx.out();
        *out++ = '(';
        for (glm::length_t i = 0; i < 4; ++i) {
            if (i > 0) {
                *out++ = ',';
                *out++ = ' ';
            }
            ctx.advance_to(out);
            out = std::formatter<T>::format(v[i], ctx);
        }
        *out++ = ')';
        return out;
    }
};

template <length_t L, typename T, qualifier Q>
vec<L, T, Q> min_length(vec<L, T, Q> v, T min) {
    auto length = glm::length(v);
    if (min > length)
        return v / length * min;

    return v;
}

template <length_t L, typename T, qualifier Q>
vec<L, T, Q> max_length(vec<L, T, Q> v, T max) {
    auto length = glm::length(v);
    if (length > max)
        return v / length * max;

    return v;
}

template <length_t L, typename T, qualifier Q>
vec<L, T, Q> clamp_length(vec<L, T, Q> v, T min, T max) {
    auto length = glm::length(v);
    if (min > length)
        return v / length * min;
    if (length > max)
        return v / length * max;

    return v;
}

// Returns if every component of `pos` is between the respective components of
// `min` and `max`
template <length_t L, typename T, qualifier Q>
bool is_between(vec<L, T, Q> pos, vec<L, T, Q> min, vec<L, T, Q> max) {
    for (length_t i = 0; i < L; i++) {
        auto val = pos[i];
        if (!(min[i] <= val && val <= max[i])) {
            return false;
        }
    }

    return true;
}

template <length_t L, typename T, qualifier Q = glm::defaultp> class Plane {
  public:
    vec<L, T, Q> origin;
    vec<L, T, Q> normal;

    T distance(vec<L, T, Q> point) { return glm::dot(normal, point - origin); }
};

using Plane3 = Plane<3, f32>;
