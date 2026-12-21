#include "collision.hpp"
#include "glm_ext.hpp"
#include "types.h"
#include <array>
#include <glm/common.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/norm.hpp>
#include <glm/matrix.hpp>
#include <optional>

using glm::vec, glm::vec2, glm::vec3, glm::vec4, glm::quat, glm::mat4,
    glm::length_t;

template <length_t L>
std::optional<Collision<L>> point_sphere_collision(
    vec<L, f32> position,
    vec<L, f32> speed,
    f32 radius
) {
    // http://paulbourke.net/geometry/circlesphere/index.html#linesphere
    auto a = glm::length2(speed);
    auto b = glm::dot(speed, position);
    auto c = glm::length2(position) - powf(radius, 2);

    auto root = b * b - a * c;

    if (root > 0) {
        auto u1 = (-b - sqrt(root)) / a;
        auto u2 = (-b + sqrt(root)) / a;
        auto u1inside = 0 <= u1 && u1 <= 1;
        auto u2inside = 0 <= u2 && u2 <= 1;

        f32 u;
        if (u1inside && u2inside) {
            u = fmin(u1, u2);
        } else if (u1inside) {
            u = u1;
        } else if (u2inside) {
            u = u2;
        } else if (u1 <= 0 && 1 <= u2) {
            u = u1;
        } else {
            return std::nullopt;
        }

        auto collision_point = position + speed * u;

        return std::optional<Collision<L>>({
            collision_point,
            glm::normalize(collision_point),
        });
    }

    if (glm::length2(position) < radius * radius) {
        return std::optional(
            Collision<L>{
                glm::normalize(position) * radius,
                glm::normalize(position),
            }
        );
    }

    return std::nullopt;
}

std::optional<Collision<3>> Sphere::collide(CollisionEntity target) {
    // Change frame of reference, so that the problem becomes an
    // intersection between a point and a sphere
    auto position = target.position - this->position;
    auto speed = target.speed;
    auto radius = target.radius + this->radius;

    if (auto collision = point_sphere_collision(position, speed, radius)) {
        return std::optional<Collision<3>>({
            collision->position + this->position,
            glm::reflect(speed, collision->speed) * bounciness,
        });
    }

    return std::nullopt;
}

class BoxFace {
  public:
    enum Value : u8 {
        Right,
        Left,
        Up,
        Down,
        Back,
        Front,
    };

    Value value;

    constexpr BoxFace(Value value) : value(value) {}

    static std::array<BoxFace, 6> values() {
        return { Right, Left, Up, Down, Back, Front };
    }

    vec3 normal() {
        switch (value) {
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
    }

    vec3 swap(vec3 v) {
        switch (value) {
        case Right:
            return { v.z, v.y, v.x };
        case Left:
            return { v.z, v.y, v.x };
        case Up:
            return { v.x, v.z, v.y };
        case Down:
            return { v.x, v.z, v.y };
        case Back:
            return { v.x, v.y, v.z };
        case Front:
            return { v.x, v.y, v.z };
        }
    }

    vec3 rotate(vec3 v) {
        switch (value) {
        case Right:
            return { -v.z, +v.y, +v.x };
        case Left:
            return { +v.z, +v.y, -v.x };
        case Up:
            return { +v.x, -v.z, +v.y };
        case Down:
            return { +v.x, +v.z, -v.y };
        case Back:
            return { +v.x, +v.y, +v.z };
        case Front:
            return { +v.x, +v.y, -v.z };
        }
    }

    vec3 unrotate(vec3 v) {
        switch (value) {
        case Right:
            return { +v.z, +v.y, -v.x };
        case Left:
            return { -v.z, +v.y, +v.x };
        case Up:
            return { +v.x, +v.z, -v.y };
        case Down:
            return { +v.x, -v.z, +v.y };
        case Back:
            return { +v.x, +v.y, +v.z };
        case Front:
            return { +v.x, +v.y, -v.z };
        }
    }
};

// Collision between a point and and the face of an axis-aligned rounded box
// centered at origin, including its rounded edges and vertices
std::optional<Collision<3>> point_rounded_box_face_collision(
    vec3 inner,
    vec2 collision_point,
    vec3 position,
    vec3 speed,
    f32 radius
) {
    auto outer = inner + vec3(radius);
    BoxFace face = BoxFace::Back;

    auto inner_2 = vec2(inner);
    auto outer_2 = vec2(outer);

    // Check if point is on rounded face
    if (is_between(collision_point, -outer_2, +outer_2)) {
        // Check if point is on flat part of face
        if (is_between(collision_point, -inner_2, +inner_2)) {
            return std::optional(
                Collision(vec3(collision_point, outer.z), vec3(0, 0, 1))
            );
        }

        // Check for cylinders fourths at adjacent edges
        for (vec2 direction :
            { vec2(+1, 0), vec2(-1, 0), vec2(0, +1), vec2(0, -1) }) {
            auto cross = vec2(1) - glm::abs(direction);
            auto origin = direction * inner_2;
            auto b1 = -cross * inner_2;
            auto b2 = cross * inner_2 + direction * radius;

            auto swizzle = [](bool horizontal, vec3 v) {
                return horizontal ? vec2(v.z, v.x) : vec2(v.y, v.z);
            };

            auto unswizzle = [](bool horizontal, vec2 v) {
                return horizontal ? vec3(v.y, 0, v.x) : vec3(0, v.x, v.y);
            };

            auto horizontal = direction.x != 0;

            if (is_between(
                    collision_point - origin, glm::min(b1, b2), glm::max(b1, b2)
                )) {
                auto position_2 = swizzle(horizontal, position);
                auto speed_2 = swizzle(horizontal, speed);
                auto origin_2 = swizzle(horizontal, vec3(direction, 1) * inner);

                if (auto collision = point_sphere_collision(
                        position_2 - origin_2, speed_2, radius
                    )) {
                    return std::optional(Collision(
                        unswizzle(horizontal, collision->position + origin_2) +
                            vec3(cross, 0) * position,
                        unswizzle(horizontal, collision->speed)
                    ));
                }
            }
        }

        // Check for sphere eighths at adjacent vertices
        for (f32 x : { -1, +1 }) {
            for (f32 y : { -1, +1 }) {
                auto origin = inner * vec3(x, y, 1);

                if (auto collision = point_sphere_collision(
                        position - origin, speed, radius
                    )) {
                    return std::optional(Collision(
                        collision->position + origin, collision->speed
                    ));
                }
            }
        }
    }

    return std::nullopt;
}

std::optional<Collision<3>> point_rounded_box_collision(
    vec3 position,
    vec3 speed,
    vec3 inner,
    f32 radius
) {
    auto outer = inner + vec3(radius);
    auto next_position = position + speed;

    for (auto face : BoxFace::values()) {
        auto normal = vec3(0, 0, 1);

        auto position1 = face.rotate(position);
        auto next_position1 = face.rotate(next_position);
        auto speed1 = face.rotate(speed);
        auto inner1 = face.swap(inner);
        auto outer1 = face.swap(outer);

        auto d1 = (position1 - outer1).z;
        auto d2 = (next_position1 - outer1).z;
        if (d1 >= 0 && d2 <= 0) {
            auto u = d1 / (d1 - d2);
            auto collision_point = vec2(position1 + speed1 * u);

            if (auto collision = point_rounded_box_face_collision(
                    inner1, collision_point, position1, speed1, radius
                )) {
                return std::optional(Collision(
                    face.unrotate(collision->position),
                    face.unrotate(collision->speed)
                ));
            }
        }
    }

    if (is_between(position, -outer, outer)) {
        f32 min_distance = INFINITY;
        BoxFace min_face = BoxFace::Right;

        for (auto face : BoxFace::values()) {
            auto normal = face.normal();
            auto origin = outer * normal;
            auto plane = Plane3(origin, normal);

            auto distance = fabs(plane.distance(position));
            if (distance < min_distance) {
                min_distance = distance;
                min_face = face;
            }
        }

        auto position1 = min_face.rotate(position);
        auto speed1 = min_face.rotate(speed);
        auto inner1 = glm::abs(min_face.rotate(inner));

        if (auto collision = point_rounded_box_face_collision(
                inner1, vec2(position1), position1, speed1, radius
            )) {
            return std::optional(Collision(
                min_face.unrotate(collision->position),
                min_face.unrotate(collision->speed)
            ));
        }
    }

    return std::nullopt;
}

std::optional<Collision<3>> Box::collide(CollisionEntity target) {
    // Change frame of reference, so that the problem becomes an
    // intersection between a point and a rounded box

    auto t = glm::translate(mat4(1), position);
    auto r = glm::mat4_cast(orientation);

    auto transform = t * r;
    auto position =
        glm::vec3(glm::inverse(transform) * vec4(target.position, 1));
    auto speed = glm::vec3(glm::inverse(r) * vec4(target.speed, 1));
    auto inner = this->size / 2.0f;

    auto next_position = position + speed;

    if (auto collision = point_rounded_box_collision(
            position, speed, inner, target.radius
        )) {
        auto collision_point = collision->position;
        auto normal = collision->speed;

        // Like glm::reflect, but keeping the parallel component
        auto new_speed =
            speed - (1.0f + bounciness) * glm::dot(speed, normal) * normal;

        return std::optional<Collision<3>>({
            vec3(transform * vec4(collision_point, 1)),
            vec3(r * vec4(new_speed, 1)),
        });
    }

    return std::nullopt;
}
