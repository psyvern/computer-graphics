#pragma once

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/gtc/quaternion.hpp>
#include <memory>

class Transform {
  public:
    glm::vec3 position;
    glm::vec3 scale = glm::vec3(1);
    glm::quat rotation;
    Transform* parent = nullptr;

    glm::mat4 matrix() {
        auto t = glm::translate(glm::mat4(1), position);
        auto r = glm::mat4_cast(rotation);
        auto s = glm::scale(glm::mat4(1), scale);

        auto result = t * r * s;

        if (parent != nullptr)
            return parent->matrix() * result;

        return result;
    }
};
