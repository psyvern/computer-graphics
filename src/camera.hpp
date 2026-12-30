#pragma once

#include <glm/ext/matrix_transform.hpp>
#include <glm/glm.hpp>
#include <string>

#include "car.hpp"
#include "config.hpp"

class Camera {
  private:
    glm::vec3 position;
    glm::vec3 target;
    glm::vec3 up;
    glm::quat orientation;
    f32 distance;

  public:
    glm::mat4 viewMatrix() const { return glm::lookAt(position, target, up); };

    void update(const Car& car);

    void loadParams(const std::string& path);

    const glm::vec3& getPosition() const { return position; }

    config::Camera config;
};
