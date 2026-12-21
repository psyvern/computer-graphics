#pragma once

#include "types.h"
#include <glm/common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <optional>

class CollisionEntity {
  public:
    glm::vec3 position;
    glm::vec3 speed;
    glm::quat rotation;
    f32 radius;
};

template <glm::length_t L> struct Collision {
    glm::vec<L, f32> position;
    glm::vec<L, f32> speed;
};

class Collider {
  public:
    virtual std::optional<Collision<3>> collide(CollisionEntity target) = 0;
};

class Sphere : public Collider {
  public:
    glm::vec3 position;
    f32 radius;
    f32 bounciness;

    Sphere(glm::vec3 position, f32 radius, f32 bounciness)
        : position(position), radius(radius), bounciness(bounciness) {}

    std::optional<Collision<3>> collide(CollisionEntity target) override;
};

class Box : public Collider {
  public:
    glm::vec3 position;
    glm::vec3 size;
    glm::quat orientation;
    f32 bounciness;

    Box(glm::vec3 position,
        glm::vec3 size,
        glm::quat orientation,
        f32 bounciness)
        : position(position), size(glm::abs(size)), orientation(orientation),
          bounciness(bounciness) {}

    std::optional<Collision<3>> collide(CollisionEntity target) override;
};
