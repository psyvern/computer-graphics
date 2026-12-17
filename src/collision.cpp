#define GLM_ENABLE_EXPERIMENTAL

#include "collision.hpp"
#include "types.h"
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/glm.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/matrix.hpp>
#include <optional>
#include <array>

using glm::vec3, glm::vec4, glm::quat, glm::mat4;

std::optional<Collision> Sphere::collide(CollisionEntity target) {
    auto difference = target.position - position;
    auto difference_length = glm::length(difference);
    auto max_difference = radius + target.radius;

    if (difference_length >= max_difference)
        return std::nullopt;

    if (difference_length > 1e-6) {
        difference /= difference_length;
    } else {
        const float speed_length = glm::length(target.speed);
        difference = speed_length > 1e-6
            ? target.speed / speed_length
            : vec3(0.0f, 1.0f, 0.0f);
    }

    auto collision_point = difference * max_difference + position;

    return std::optional<Collision>({
        .position = -target.position + collision_point,
        // .position = collision_point * 2.0f - target.position;
        .speed =
            -target.speed + glm::reflect(target.speed, difference) * bounciness,
    });
}

enum BoxFace {
    Right = 0,
    Left,
    Up,
    Down,
    Back,
    Front,
};

vec3 face_normal(BoxFace face) {
    switch (face) {
    case Right:
        return vec3(+1, 0, 0);
    case Left:
        return vec3(-1, 0, 0);
    case Up:
        return vec3(0, +1, 0);
    case Down:
        return vec3(0, -1, 0);
    case Back:
        return vec3(0, 0, +1);
    case Front:
        return vec3(0, 0, -1);
    }

    return vec3(0);
}

std::optional<Collision> Box::collide(CollisionEntity target) {
    // Normalize target position
    auto t = glm::translate(mat4(1), position);
    auto r = glm::toMat4(this->orientation);

    auto transform = t * r;
    auto position =
        glm::vec3(glm::inverse(transform) * vec4(target.position, 1));
    auto speed = glm::vec3(glm::inverse(r) * vec4(target.speed, 1));
    auto size = this->size / 2.0f;

    auto closest = glm::clamp(position, -size, size);
    if (glm::distance(position, closest) >= target.radius)
        return std::nullopt;

    std::array faces = {
        BoxFace::Right,
        BoxFace::Left,
        BoxFace::Up,
        BoxFace::Down,
        BoxFace::Back,
        BoxFace::Front,
    };

    auto min_distance = INFINITY;
    auto min_face = BoxFace::Right;

    for (auto face : faces) {
        auto normal = face_normal(face);
        auto distance = glm::dot(-normal, position - size * normal);

        if (distance < min_distance) {
            min_distance = distance;
            min_face = face;
        }
    };

    auto normal = face_normal(min_face);
    vec3 new_position = normal * (size + vec3(target.radius)) +
                        (vec3(1) - glm::abs(normal)) * position;
    auto new_speed = glm::reflect(speed, normal) * bounciness;

    return std::optional<Collision>(Collision{
        vec3(transform * vec4(new_position, 1)) - target.position,
        vec3(r * vec4(new_speed, 1)) - target.speed,
    });
}
