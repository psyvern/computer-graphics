#include <format>
#include <glm/ext/scalar_constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <print>
#define GLM_ENABLE_EXPERIMENTAL

#include "collision.hpp"
#include "glm_ext.hpp"
#include "types.h"
#include <cmath>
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

using glm::vec2, glm::vec3, glm::vec4, glm::quat, glm::mat4;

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

    std::array<BoxFace, 4> adjacent() {
        switch (value) {
        case Right:
            return { Up, Back, Down, Front };
        case Left:
            return { Down, Front, Up, Back };
        case Up:
            return { Back, Right, Front, Left };
        case Down:
            return { Front, Left, Back, Right };
        case Back:
            return { Right, Up, Left, Down };
        case Front:
            return { Left, Down, Right, Up };
        }
    }

    BoxFace cross(BoxFace other) {
        auto result = glm::cross(this->normal(), other.normal());
        return try_from(result, *this);
    }

    vec2 swizzle(vec3 vec) {
        switch (value) {
        case Right:
        case Left:
            return vec2(vec.y, vec.z);
        case Up:
        case Down:
            return vec2(vec.z, vec.x);
        case Back:
        case Front:
            return vec2(vec.x, vec.y);
        }
    }

    vec3 unswizzle(vec2 vec) {
        switch (value) {
        case Right:
        case Left:
            return vec3(0, vec.x, vec.y);
        case Up:
        case Down:
            return vec3(vec.y, 0, vec.x);
        case Back:
        case Front:
            return vec3(vec.x, vec.y, 0);
        }
    }

    static BoxFace try_from(vec3 normal, BoxFace def = Right) {
        for (auto face : values()) {
            if (normal == face.normal())
                return face;
        }

        return def;
    }
};

constexpr BoxFace operator-(BoxFace self) {
    switch (self.value) {
    case BoxFace::Right:
        return BoxFace::Left;
    case BoxFace::Left:
        return BoxFace::Right;
    case BoxFace::Up:
        return BoxFace::Down;
    case BoxFace::Down:
        return BoxFace::Up;
    case BoxFace::Back:
        return BoxFace::Front;
    case BoxFace::Front:
        return BoxFace::Back;
    }
}

constexpr vec3 operator*(BoxFace face, vec3 vec) { return face.normal() * vec; }

template <> struct std::formatter<BoxFace> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

    auto format(const BoxFace& v, std::format_context& ctx) const {
        std::string text;

        switch (v.value) {
        case BoxFace::Right:
            text = "right";
            break;
        case BoxFace::Left:
            text = "left";
            break;
        case BoxFace::Up:
            text = "up";
            break;
        case BoxFace::Down:
            text = "down";
            break;
        case BoxFace::Back:
            text = "back";
            break;
        case BoxFace::Front:
            text = "front";
            break;
        }

        return std::format_to(ctx.out(), "{}", text);
    }
};

std::optional<Collision<3>> Box::collide(CollisionEntity target) {
    // Normalize target position
    auto t = glm::translate(mat4(1), position);
    auto r = glm::toMat4(this->orientation);

    auto transform = t * r;
    auto position =
        glm::vec3(glm::inverse(transform) * vec4(target.position, 1));
    auto speed = glm::vec3(glm::inverse(r) * vec4(target.speed, 1));
    auto size = this->size / 2.0f;

    auto next_position = position + speed;

    for (auto face : BoxFace::values()) {
        auto normal = face.normal();
        auto normal2 = normal * target.radius;
        auto plane = Plane3(size * normal, normal);

        auto distance1 = plane.distance(position - normal2);
        if (distance1 >= 0) {
            auto distance2 = plane.distance(next_position - normal2);
            if (distance2 <= 0) {
                // std::println("hit? = {}", static_cast<int>(face));
                auto u = distance1 / (distance1 - distance2);
                auto collision_point = position + speed * u - normal2;
                // std::println("{}", final);
                auto on_box =
                    glm::clamp(collision_point, vec3(-size), vec3(size));
                // std::println("{}", on_box);
                auto distance = glm::distance(collision_point, on_box);
                // std::println("{} vs. {}", target.radius, distance);

                if (distance < target.radius) {
                    auto new_speed = (speed * -normal) * bounciness +
                                     (speed * (vec3(1) - glm::abs(normal)));

                    return std::optional<Collision<3>>({
                        vec3(transform * vec4(collision_point + normal2, 1)),
                        vec3(r * vec4(new_speed, 1)),
                    });
                }
            }
        }
    }

    // return std::nullopt;

    auto closest = glm::clamp(position, -size, size);
    if (glm::distance(position, closest) >= target.radius)
        return std::nullopt;

    auto min_distance = INFINITY;
    BoxFace min_face = BoxFace::Right;

    for (auto face : BoxFace::values()) {
        auto normal = face.normal();
        auto distance = glm::dot(-normal, position - size * normal);

        if (distance < min_distance) {
            min_distance = distance;
            min_face = face;
        }
    };

    auto normal = min_face.normal();
    vec3 new_position = normal * (size + vec3(target.radius)) +
                        (vec3(1) - glm::abs(normal)) * position;
    auto new_speed = glm::reflect(speed, normal) * bounciness;

    auto forward = target.rotation * vec3(0, 0, -1);
    auto new_forward = glm::reflect(forward, normal);
    if (fabs(glm::dot(forward, normal)) > 1.0f / sqrtf(2)) {
        new_forward = -new_forward;
    }

    return std::optional<Collision<3>>({
        vec3(transform * vec4(new_position, 1)),
        vec3(r * vec4(new_speed, 1)),
    });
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
        auto normal = face.normal();
        auto origin = outer * normal;
        auto plane = Plane3(origin, normal);

        auto distance1 = plane.distance(position);
        if (distance1 >= 0) {
            auto distance2 = plane.distance(next_position);
            if (distance2 <= 0) {
                auto u = distance1 / (distance1 - distance2);
                auto collision_point = face.swizzle(position + speed * u);
                auto origin_2 = face.swizzle(origin);
                auto inner_2 = face.swizzle(inner);
                auto outer_2 = face.swizzle(outer);

                // Check if point is on rounded face
                if (is_between(
                        collision_point, origin_2 - outer_2, origin_2 + outer_2
                    )) {
                    // Check if point is on flat part of face
                    if (is_between(
                            collision_point,
                            origin_2 - inner_2,
                            origin_2 + inner_2
                        )) {
                        return std::optional<Collision<3>>({
                            face.unswizzle(collision_point) + origin,
                            normal,
                        });
                    }

                    std::array<vec2, 4> directions = {
                        vec2(+1, 0),
                        vec2(-1, 0),
                        vec2(0, +1),
                        vec2(0, -1),
                    };

                    // Check for cylinders at adjacent edges
                    for (auto direction : face.adjacent()) {
                        auto other = face.cross(direction);
                        auto b1 = -other * inner + direction * inner;
                        auto b2 = other * inner + direction * outer;

                        if (is_between(
                                collision_point,
                                face.swizzle(glm::min(b1, b2)),
                                face.swizzle(glm::max(b1, b2))
                            )) {
                            auto position_2 = other.swizzle(position);
                            vec2 origin_2 =
                                other.swizzle(direction * inner + face * inner);
                            vec2 speed_2 = other.swizzle(speed);

                            if (auto boi = point_sphere_collision(
                                    position_2 - origin_2, speed_2, radius
                                )) {
                                return std::optional<Collision<3>>({
                                    other.unswizzle(boi->position + origin_2) +
                                        other * position,
                                    other.unswizzle(boi->speed),
                                });
                            }
                        }
                    }

                    return std::nullopt;
                }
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

        auto face = min_face;
        auto normal = face.normal();
        auto origin = outer * normal;
        auto collision_point = face.swizzle(position);
        auto origin_2 = face.swizzle(origin);
        auto inner_2 = face.swizzle(inner);
        auto outer_2 = face.swizzle(outer);

        // Check if point is on rounded face
        if (is_between(
                collision_point, origin_2 - outer_2, origin_2 + outer_2
            )) {
            // Check if point is on flat part of face
            if (is_between(
                    collision_point, origin_2 - inner_2, origin_2 + inner_2
                )) {
                return std::optional<Collision<3>>({
                    face.unswizzle(collision_point) + origin,
                    normal,
                });
            }

            // Check for cylinders at adjacent edges
            for (auto direction : face.adjacent()) {
                auto other = face.cross(direction);
                auto b1 = -other * inner + direction * inner;
                auto b2 = other * inner + direction * outer;

                if (is_between(
                        collision_point,
                        face.swizzle(glm::min(b1, b2)),
                        face.swizzle(glm::max(b1, b2))
                    )) {
                    auto position_2 = other.swizzle(position);
                    vec2 origin_2 =
                        other.swizzle(direction * inner + face * inner);
                    vec2 speed_2 = other.swizzle(speed);

                    if (auto boi = point_sphere_collision(
                            position_2 - origin_2, speed_2, radius
                        )) {
                        return std::optional<Collision<3>>({
                            other.unswizzle(boi->position + origin_2) +
                                other * position,
                            other.unswizzle(boi->speed),
                        });
                    }
                }
            }

            return std::nullopt;
        }
    }

    return std::nullopt;
}

std::optional<Collision<3>> Box2::collide(CollisionEntity target) {
    // Change frame of reference, so that the problem becomes an
    // intersection between a point and a rounded box

    // Normalize target position
    auto t = glm::translate(mat4(1), position);
    auto r = glm::toMat4(this->orientation);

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

        std::println("n = {}", normal);

        // auto new_speed = glm::reflect(speed, normal) * bounciness;
        auto new_speed = (speed * -normal) * bounciness +
                         (speed * (vec3(1) - glm::abs(normal)));

        // std::println(
        //     "p = {}\nsb = {}\nsa = {}",
        //     vec3(transform * vec4(collision_point, 1)),
        //     new_speed,
        //     vec3(glm::inverse(r) * vec4(new_speed, 1))
        // );

        return std::optional<Collision<3>>({
            vec3(transform * vec4(collision_point, 1)),
            vec3(r * vec4(new_speed, 1)),
        });
    }

    return std::nullopt;
}
