#pragma once

#include "types.h"
#include <format>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vector_relational.hpp>

namespace std {

template <glm::length_t L, typename T, glm::qualifier Q>
struct formatter<glm::vec<L, T, Q>> : formatter<T> {
    template <typename FormatContext>
    auto format(const glm::vec<L, T, Q>& v, FormatContext& ctx) const {
        auto out = ctx.out();
        *out++ = '(';
        for (glm::length_t i = 0; i < L; ++i) {
            if (i > 0) {
                *out++ = ',';
                *out++ = ' ';
            }
            ctx.advance_to(out);
            out = formatter<T>::format(v[i], ctx);
        }
        *out++ = ')';
        return out;
    }
};

template <typename T, glm::qualifier Q>
struct formatter<glm::qua<T, Q>> : formatter<T> {
    template <typename FormatContext>
    auto format(const glm::qua<T, Q>& v, FormatContext& ctx) const {
        auto out = ctx.out();
        *out++ = '(';
        for (glm::length_t i = 0; i < 4; ++i) {
            if (i > 0) {
                *out++ = ',';
                *out++ = ' ';
            }
            ctx.advance_to(out);
            out = formatter<T>::format(v[i], ctx);
        }
        *out++ = ')';
        return out;
    }
};

} // namespace std

template <glm::length_t L, typename T, glm::qualifier Q>
glm::vec<L, T, Q> min_length(glm::vec<L, T, Q> v, T min) {
    auto length = glm::length(v);
    if (min > length)
        return v / length * min;

    return v;
}

template <glm::length_t L, typename T, glm::qualifier Q>
glm::vec<L, T, Q> max_length(glm::vec<L, T, Q> v, T max) {
    auto length = glm::length(v);
    if (length > max)
        return v / length * max;

    return v;
}

template <glm::length_t L, typename T, glm::qualifier Q>
glm::vec<L, T, Q> clamp_length(glm::vec<L, T, Q> v, T min, T max) {
    auto length = glm::length(v);
    if (min > length)
        return v / length * min;
    if (length > max)
        return v / length * max;

    return v;
}

// Returns if every component of `pos` is between the respective components of
// `min` and `max`
template <glm::length_t L, typename T, glm::qualifier Q>
bool is_between(
    glm::vec<L, T, Q> pos,
    glm::vec<L, T, Q> min,
    glm::vec<L, T, Q> max
) {
    for (glm::length_t i = 0; i < L; i++) {
        auto val = pos[i];
        if (!(min[i] <= val && val <= max[i])) {
            return false;
        }
    }

    return true;
}

template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
class Plane {
  public:
    glm::vec<L, T, Q> origin;
    glm::vec<L, T, Q> normal;

    T distance(glm::vec<L, T, Q> point) {
        return glm::dot(normal, point - origin);
    }
};

using Plane3 = Plane<3, f32>;