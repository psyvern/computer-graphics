#include "types.h"
#include <glm/common.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/glm.hpp>
#include <glm/matrix.hpp>
#include <optional>

using glm::vec3, glm::vec4, glm::quat, glm::mat4;

class CollisionEntity {
  public:
    vec3 position;
    vec3 speed;
    quat rotation;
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
    vec3 position;
    f32 radius;
    f32 bounciness;

    Sphere(vec3 position, f32 radius, f32 bounciness)
        : position(position), radius(radius), bounciness(bounciness) {}

    std::optional<Collision<3>> collide(CollisionEntity target) override;
};

class Box : public Collider {
  public:
    vec3 position;
    vec3 size;
    quat orientation;
    f32 bounciness;

    Box(vec3 position, vec3 size, quat orientation, f32 bounciness)
        : position(position), size(glm::abs(size)), orientation(orientation),
          bounciness(bounciness) {}

    std::optional<Collision<3>> collide(CollisionEntity target) override;
};

class Box2 : public Collider {
  public:
    vec3 position;
    vec3 size;
    quat orientation;
    f32 bounciness;

    Box2(vec3 position, vec3 size, quat orientation, f32 bounciness)
        : position(position), size(glm::abs(size)), orientation(orientation),
          bounciness(bounciness) {}

    std::optional<Collision<3>> collide(CollisionEntity target) override;
};
