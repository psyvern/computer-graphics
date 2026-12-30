#pragma once

#include <glm/ext/matrix_transform.hpp>
#include <glm/glm.hpp>

#include "car.hpp"
#include "config.hpp"

class Camera {
  private:
    glm::vec3 position;
    glm::vec3 target;
    f32 distance;

  public:
    glm::mat4 viewMatrix() const { return glm::lookAt(position, target, up); };

    void update(const Car& car);

    const glm::vec3& getPosition() const { return position; }

    glm::vec3 up;
    glm::quat orientation;
    config::Camera config;
};
